# NookeelBox

NookeelBox is a sound box built around an **ESP32-C3 SuperMini**. Tilting the SW-520 sensor plays a random MP3 from a microSD card through a MAX98357A amplifier. A local web interface lets you upload, play, and delete audio files, and change Wi-Fi and volume settings.

## Hardware

- 1 × ESP32-C3 SuperMini
- 1 × 3.3 V microSD card reader (SPI)
- 1 × MAX98357A I2S amplifier (3 W Class D)
- 1 × **3 W 4 Ω** mini speaker (matched to the MAX98357A)
- 1 × SW-520 tilt module with LM393 comparator
- 1 × microSD card formatted as FAT32
- A stable 5 V power supply
- Jumper wires

Connect all grounds together.

## Wiring

### microSD — SPI

| microSD | ESP32-C3 SuperMini |
|---|---|
| CS | GPIO10 |
| MOSI | GPIO7 |
| MISO | GPIO2 |
| CLK/SCK | GPIO3 |
| 3V3 | 3V3 |
| GND | GND |

The SD reader must run at **3.3 V**. Do not connect 5 V directly to the SPI lines.

### MAX98357A — I2S

| MAX98357A | ESP32-C3 SuperMini |
|---|---|
| DIN | GPIO4 |
| BCLK | GPIO5 |
| LRC/WS | GPIO6 |
| VIN | 5V |
| GND | GND |

Connect a **3 W 4 Ω** speaker to `SPK+` and `SPK-`. Do not tie either speaker terminal to ground.

The MAX98357A is rated for **3 W into 4 Ω** (about 2.3 W into 8 Ω). A 4 Ω speaker is the best match for this amp; 8 Ω works but plays quieter at the same gain setting.

**GAIN pin (hardware volume, optional):**

| Wiring | Gain |
|---|---|
| 100 kΩ to GND | 15 dB (loudest) |
| Direct to GND | 12 dB |
| Floating (default) | 9 dB |
| Direct to VIN | 6 dB |

### SW-520 — LM393 module

| SW-520 | ESP32-C3 SuperMini |
|---|---|
| DO | GPIO1 |
| VCC | 3V3 |
| GND | GND |

By default the sensor is active at `LOW`. If it behaves backwards, change `Config::Sw520ActiveLevel` to `HIGH` in `config.h`.

### Status LED

The ESP32-C3 SuperMini **onboard LED** (GPIO8) shows boot health:

| LED pattern | Meaning |
|---|---|
| **Solid on** | SD + audio OK (battery mode), or SD + Wi-Fi OK (USB plugged) |
| **Slow blink** | Boot in progress, or SD/audio error |
| **Fast blink** | USB plugged but Wi-Fi failed |
| **3 low beeps** | Wi-Fi failed at boot (if audio is available) |

Logs also record the ESP32 **reset reason** at boot (`power-on`, `brownout`, `panic/crash`, `software reset`, etc.). After an abnormal reset, the log also includes the **last activity** captured before the crash (e.g. `tilt:play /MP3/foo.mp3`).

### Power and Wi-Fi

The LiPo battery powers the box all the time. **Wi-Fi is only enabled when USB-C is plugged in** (charger or PC) to save battery. On battery alone, tilt-to-play still works.

**USB detection wiring (required):**

The ESP32-C3 cannot tell by itself whether USB-C is plugged in. Use a signal from your **TP4056** charger board (already on the LiPo module):

| TP4056 pin | When USB is plugged | Wire to |
|---|---|---|
| **CHRG** | LOW while charging | GPIO0 (default in `config.h`) |
| **STDBY** | LOW when full but still on USB | Optional second GPIO |

With only **CHRG** wired, Wi-Fi turns on while charging. If you also wire **STDBY**, Wi-Fi stays on when the battery is full but USB is still connected.

Alternate: connect **USB 5V/VBUS** to a GPIO through a **100 kΩ / 100 kΩ** divider and set `UsbPowerDetect` in `config.h` (set `UsbChrgDetect = 255` if you use this instead).

| USB-C | LiPo | Wi-Fi | Tilt play |
|---|---|---|---|
| Unplugged | Yes | Off | Yes |
| Plugged | Yes (charging) | On | Yes |

Set `ForceWifiOn = true` only for bench testing. Set `AllowWifiOnUsbHost = true` only if you want Wi-Fi when a PC opens the serial port (development).

## microSD card

1. Format the card as FAT32.
2. Insert it into the reader before powering on.
3. On first boot the firmware creates `/MP3`, `/CONFIG`, and `/LOG`.
4. Add MP3 files via the web UI or the USB dev workflow below.

Only `.mp3` files in `/MP3` are indexed. Hidden files and subfolders are ignored.

## Arduino setup

- Arduino IDE 2.x
- ESP32 core 3.3.x (`esp32 by Espressif Systems`)
- [ESP8266Audio](https://github.com/earlephilhower/ESP8266Audio) library
- SD library from the ESP32 core

1. Install the ESP32 board package.
2. Install **ESP8266Audio** from the Library Manager.
3. Select **ESP32C3 Dev Module** (or your board).
4. Select the serial port and upload.

The sketch uses a large share of the default app partition because of the embedded logo. If the build runs out of space, choose a partition scheme with more application storage.

## Usage

### Tilt trigger

Each stable tilt activation:

1. Picks a random file from `/MP3`.
2. Plays it through the MAX98357A.
3. Ignores further tilts until playback ends.
4. Requires the sensor to return to the inactive state before it can trigger again.

### Web interface

Default access point:

| Setting | Value |
|---|---|
| Wi-Fi network | `NookeelBox` |
| Password | `meuhmeuh` |
| URL | `http://192.168.4.1/` |

Connect a phone or laptop to the NookeelBox Wi-Fi, then open the URL in a browser.

The web UI lets you:

- Upload up to 50 MP3 files per batch
- Play and delete files
- Open **Settings** (Wi-Fi, volume, logs)

Existing files are never overwritten silently — delete a file first, then upload again.

### Settings

- **Wi-Fi** — SSID (1–32 chars) and password (8–63 chars). Applied immediately after saving.
- **Volume** — Speaker gain from 0% to 200%. Saved to `/CONFIG/audio.cfg`.
- **Hardware test** — Runs SD, tilt sensor, I2S beep, and Wi-Fi checks and shows results on screen.
- **Logs** — Recent events from `/LOG/nookeelbox.log`.

Config files on the SD card:

| File | Purpose |
|---|---|
| `/CONFIG/wifi.cfg` | Wi-Fi credentials |
| `/CONFIG/audio.cfg` | Volume gain |
| `/CONFIG/logo.png` | Optional SD logo (firmware embed is preferred) |

### Factory reset (Wi-Fi)

**Option A — BOOT button:** Triple-press **BOOT** quickly while the box is running. Wi-Fi resets to `NookeelBox` / `meuhmeuh` and the device reboots.

**Option B — SD card:** Remove the card, delete `/CONFIG/wifi.cfg`, reinsert, and reboot.

### Wiring test at boot

Hold the tilt sensor in its active position during power-on to run the interactive wiring test (SD, sensor, I2S beep, Wi-Fi). When the test finishes, **NookeelBox continues starting** and the normal Wi-Fi access point (`NookeelBox`) comes up automatically.

## Developer workflow

### Logo

1. Place a **64×64 PNG** at `sd_card/CONFIG/logo.png` (transparent background works well).
2. Run `python tools/embed_logo.py` to regenerate `logo_png.cpp`.
3. Upload the sketch.

**Automatic embed before compile (one-time setup):**

```powershell
powershell -ExecutionPolicy Bypass -File tools\install_prebuild_hook.ps1
```

After that, each Arduino upload embeds the logo automatically.

### Push MP3s over USB (SD stays in the box)

Useful for copying dev files from `sd_card/MP3/` without removing the card.

**Requirements:** Python 3, [pyserial](https://pypi.org/project/pyserial/)

```powershell
python -m pip install pyserial
python tools\push_to_box.py --port COM3
```

Close the Arduino Serial Monitor first — only one program can use the COM port.

After a fresh firmware upload, wait a few seconds or use `--wait 0` if the box is already running:

```powershell
python tools\push_to_box.py --port COM3 --wait 0
```

You should see `STORED 733645` (or your file size) when the transfer succeeds. Then test **Play** in the web UI.

For day-to-day use, uploading MP3s over **Wi-Fi** is usually simpler.

## Project layout

| File | Role |
|---|---|
| `NookeelBox.ino` | Main setup and loop |
| `config.h` | Pins, limits, defaults |
| `Storage.h/.cpp` | SD card access, MP3 index, uploads, logs |
| `Settings.h/.cpp` | Wi-Fi and volume persistence |
| `AudioPlayer.h/.cpp` | ESP8266Audio / I2S playback |
| `TiltTrigger.h/.cpp` | SW-520 debounce and random play |
| `WebInterface.h/.cpp` | Wi-Fi AP and HTTP UI |
| `WebAssets.h/.cpp` | Nav HTML/CSS and SVG logo fallback |
| `SerialSync.h/.cpp` | USB serial MP3 transfer |
| `BootReset.h/.cpp` | Triple-press BOOT factory Wi-Fi reset |
| `BootDiag.h/.cpp` | ESP32 reset reason logging at boot |
| `PowerMode.h/.cpp` | USB plug detection (TP4056 GPIO) and Wi-Fi power management |
| `StatusLed.h/.cpp` | Onboard LED status patterns (GPIO8) |
| `HardwareTest.h/.cpp` | Interactive wiring test at boot |
| `Log.h/.cpp` | Serial and SD logging |
| `logo_png.h/.cpp` | Embedded logo (generated) |
| `tools/embed_logo.py` | Regenerate embedded logo from PNG |
| `tools/push_to_box.py` | Push `sd_card/MP3/` files over USB |
| `tools/arduino_prebuild.py` | Arduino pre-build hook entry point |
| `sd_card/CONFIG/logo.png` | Source image for logo embedding |
| `sd_card/MP3/` | Source MP3s for USB push during development |
| `3ds/freecad/` | FreeCAD enclosure model and component STEP files |

## Troubleshooting

| Problem | Things to check |
|---|---|
| SD not detected | FAT32 format, 3.3 V power, SPI wiring |
| No sound | MP3s in `/MP3`, I2S wiring, 5 V on MAX98357A, 3 W 4 Ω speaker on SPK+/SPK- |
| Sound too quiet | 4 Ω speaker (not 8 Ω), GAIN pin wiring, volume in Settings |
| Playback ends instantly | Corrupt MP3 — re-upload via web or `push_to_box.py`; check logs for file size |
| Sensor inverted | `Config::Sw520ActiveLevel` in `config.h` |
| Wi-Fi not found | Serial monitor at 115200 baud for boot messages |
| Upload rejected | `.mp3` extension, valid filename, no duplicate name |
| `push_to_box.py` access denied | Close Serial Monitor; retry after a few seconds |
| Forgot Wi-Fi password | Triple-press BOOT or delete `wifi.cfg` on SD |
| LED off or flickering, no Wi-Fi | Weak power — use LiPo or a solid 5V supply; check logs for `brownout` reset |
| Works on PC USB only | Charger cable may be charge-only, or supply too weak for Wi-Fi |

Serial logs are also available under **Settings → Logs** in the web UI.
