#!/usr/bin/env python3
"""Push sd_card/MP3 files to NookeelBox over USB serial (SD card stays in the box)."""

from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    serial = None

ROOT = Path(__file__).resolve().parent.parent
MP3_DIR = ROOT / "sd_card" / "MP3"
CHUNK_SIZE = 256
BOOT_WAIT_SECONDS = 8
PORT_RETRY_SECONDS = 60
PORT_RETRY_INTERVAL = 2.0


def find_port(explicit_port: str | None) -> str:
    if explicit_port:
        return explicit_port

    for port in list_ports.comports():
        description = (port.description or "").lower()
        if "usb" in description or "serial" in description or "jtag" in description:
            return port.device

    ports = [port.device for port in list_ports.comports()]
    if len(ports) == 1:
        return ports[0]

    raise RuntimeError(
        "Unable to detect the serial port. Use --port COM3 or set NOOKEELBOX_PORT."
    )


def open_serial_port(port: str, retry_seconds: float) -> serial.Serial:
    deadline = time.time() + retry_seconds
    last_error: Exception | None = None

    while time.time() < deadline:
        try:
            connection = serial.Serial(port, 115200, timeout=1)
            return connection
        except serial.SerialException as error:
            last_error = error
            time.sleep(PORT_RETRY_INTERVAL)

    message = (
        f"Could not open {port}. Close the Arduino Serial Monitor and any tool using that port, "
        f"then run: python tools\\push_to_box.py --port {port}"
    )
    if last_error is not None:
        raise RuntimeError(message) from last_error
    raise RuntimeError(message)


def expect_line(
    connection: serial.Serial,
    expected: str,
    timeout: float = 10.0,
    allowed_errors: tuple[str, ...] = (),
) -> str:
    deadline = time.time() + timeout
    while time.time() < deadline:
        raw = connection.readline()
        if not raw:
            continue
        line = raw.decode("utf-8", errors="ignore").strip()
        if not line or line.startswith("["):
            continue
        if line == expected:
            return line
        if any(line.startswith(error) for error in allowed_errors):
            return line
        raise RuntimeError(f"Expected '{expected}', got '{line}'")
    raise TimeoutError(f"Timed out waiting for '{expected}'")


def drain_serial(connection: serial.Serial, timeout: float = 0.3) -> None:
    deadline = time.time() + timeout
    while time.time() < deadline:
        if connection.in_waiting == 0:
            time.sleep(0.02)
            continue
        line = connection.readline()
        if not line:
            break


def wait_for_ack(connection: serial.Serial, timeout: float = 60.0) -> None:
    expect_line(connection, "ACK", timeout=timeout)


def push_file(connection: serial.Serial, file_path: Path) -> None:
    data = file_path.read_bytes()
    command = f"FILE {file_path.name} {len(data)}\n".encode("ascii")
    connection.write(command)
    connection.flush()
    response = expect_line(connection, "OK", timeout=15.0, allowed_errors=("ERR Unable to start upload",))
    if response.startswith("ERR"):
        print(f"[NookeelBox] Skipped {file_path.name} (already on SD or rejected).")
        return

    drain_serial(connection)

    offset = 0
    while offset < len(data):
        chunk = data[offset : offset + CHUNK_SIZE]
        connection.write(chunk)
        connection.flush()
        wait_for_ack(connection)
        offset += len(chunk)

    stored_line = expect_line(connection, f"STORED {len(data)}", timeout=180.0)
    if not stored_line.startswith("STORED "):
        raise RuntimeError(f"Unexpected store response: {stored_line}")

    print(f"[NookeelBox] Stored {file_path.name} ({len(data)} bytes)")


def main() -> int:
    if serial is None:
        print("Install pyserial first: python -m pip install pyserial", file=sys.stderr)
        return 1

    parser = argparse.ArgumentParser(description="Push MP3 files to NookeelBox over USB.")
    parser.add_argument("--port", default=None, help="Serial port, e.g. COM3")
    parser.add_argument("--wait", type=float, default=BOOT_WAIT_SECONDS, help="Boot wait seconds")
    parser.add_argument(
        "--retry",
        type=float,
        default=PORT_RETRY_SECONDS,
        help="Seconds to retry opening the serial port",
    )
    args = parser.parse_args()

    mp3_files = sorted(MP3_DIR.glob("*.mp3"))
    if not mp3_files:
        print(f"No MP3 files found in {MP3_DIR}")
        return 0

    port = find_port(args.port)
    print(f"[NookeelBox] Waiting {args.wait:.0f}s for reboot on {port}...")
    time.sleep(args.wait)

    print(f"[NookeelBox] Opening {port} (close Serial Monitor if this hangs)...")
    connection = open_serial_port(port, args.retry)
    try:
        connection.reset_input_buffer()
        connection.write(b"NOOKEELBOX_SYNC\n")
        connection.flush()
        expect_line(connection, "READY", timeout=20.0)

        for file_path in mp3_files:
            push_file(connection, file_path)

        connection.write(b"QUIT\n")
        connection.flush()
        expect_line(connection, "BYE", timeout=20.0)
    finally:
        connection.close()

    print(f"[NookeelBox] USB sync complete ({len(mp3_files)} file(s)).")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as error:
        print(f"[NookeelBox] USB sync error: {error}", file=sys.stderr)
        raise SystemExit(1)
