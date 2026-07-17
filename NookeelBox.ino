#include "AudioPlayer.h"
#include "BatteryLowLed.h"
#include "BatteryMonitor.h"
#include "BootReset.h"
#include "BootDiag.h"
#include "HardwareTest.h"
#include "Log.h"
#include "PowerMode.h"
#include "SerialSync.h"
#include "Settings.h"
#include "StatusLed.h"
#include "Storage.h"
#include "TiltTrigger.h"
#include "WebInterface.h"
#include "WifiSwitch.h"
#include "config.h"

Storage storage;
Settings settings(storage);
AudioPlayer audio(storage);
WebInterface web(storage, audio, settings);
TiltTrigger tiltTrigger(storage, audio, web);
BootReset bootReset(storage, settings);
SerialSync serialSync(storage);

bool g_sdReady = false;
bool g_audioReady = false;
bool g_debugBoot = false;

namespace
{
bool waitForSerialMonitor(uint32_t timeoutMs)
{
    const uint32_t deadline = millis() + timeoutMs;
    while (!PowerMode::isSerialMonitorOpen() && millis() < deadline)
    {
        delay(10);
    }

    return PowerMode::isSerialMonitorOpen();
}

void applyStatusLed(bool sdReady, bool audioReady, bool wifiExpected, bool webReady)
{
    if (BatteryMonitor::isAvailable() && !BatteryMonitor::allowPlayback())
    {
        StatusLed::setState(StatusLedState::BatteryLow);
        return;
    }

    if (sdReady && audioReady && storage.count() > 0 && (!wifiExpected || webReady))
    {
        StatusLed::setState(StatusLedState::Ready);
        return;
    }

    if (wifiExpected && !webReady)
    {
        StatusLed::setState(StatusLedState::WifiError);
        return;
    }

    StatusLed::setState(StatusLedState::HardwareError);
}

void logStartupStatus(bool sdReady, bool audioReady, bool wifiExpected, bool webReady)
{
    if (!wifiExpected && sdReady && audioReady)
    {
        Log::write(
            storage,
            "NookeelBox",
            "Battery mode — tilt to play. Close the Wi-Fi switch to enable the access point.");
        return;
    }

    if (sdReady && webReady && audioReady)
    {
        Log::write(storage, "NookeelBox", "System ready — LED solid on.");
        return;
    }

    if (sdReady && webReady)
    {
        Log::write(
            storage,
            "NookeelBox",
            "Wi-Fi ready — LED solid on. Audio is unavailable.");
        return;
    }

    if (wifiExpected && !webReady)
    {
        Log::write(
            storage,
            "NookeelBox",
            "Wi-Fi failed — LED fast blink. Triple-press BOOT or delete /CONFIG/wifi.cfg on SD.");
        return;
    }

    if (!sdReady)
    {
        Log::write(storage, "NookeelBox", "SD card failed — LED slow blink.");
        return;
    }

    Log::write(storage, "NookeelBox", "Audio failed — LED slow blink.");
}
} // namespace

void setup()
{
    Serial.begin(Config::SerialBaudRate);
    PowerMode::begin();

    // Serial Monitor ouvert → boot debug (logs détaillés, PAS le hardware test).
    // Hardware test = commande série "TEST" uniquement (sinon démarrage trop lent).
    const uint32_t monitorWaitMs = PowerMode::isUsbCableConnected()
                                       ? Config::SerialMonitorUsbWaitMs
                                       : Config::SerialMonitorFastProbeMs;
    g_debugBoot = waitForSerialMonitor(monitorWaitMs);
    if (g_debugBoot)
    {
        delay(100);
    }

    WifiSwitch::begin(storage);
    BatteryMonitor::begin();
    BatteryLowLed::begin();
    StatusLed::begin();
    StatusLed::setState(StatusLedState::Booting);
    if (g_debugBoot)
    {
        StatusLed::wait(150);
    }

    pinMode(Config::Pins::Sw520, INPUT_PULLUP);
    const bool runWiringTest =
        g_debugBoot && digitalRead(Config::Pins::Sw520) == Config::Sw520ActiveLevel;

    if (!storage.begin())
    {
        if (g_debugBoot)
        {
            Serial.println("[NookeelBox] ERROR: SD card failed to start. Logs and MP3 files are unavailable.");
        }
    }

    if (runWiringTest)
    {
        HardwareTest::runInteractive(storage);
    }

    BatteryMonitor::loop(false, storage);

    if (g_debugBoot)
    {
        BootDiag::logResetReason(storage);
        if (BatteryMonitor::isAvailable())
        {
            Log::write(
                storage,
                "Battery",
                BatteryMonitor::formatStatus(PowerMode::isUsbCableConnected()));
        }
        else if (Config::BatteryAdcPin != Config::GpioDisabled)
        {
            Log::write(
                storage,
                "Battery",
                "Voltage divider wired but reading looks invalid — check GPIO and resistors.");
        }
        StatusLed::wait(100);
    }

    settings.begin();
    const bool audioReady = audio.begin(settings.audioGain());
    tiltTrigger.begin();
    bootReset.begin();

    WifiSwitch::applyInitialState(web, storage);
    const bool wifiExpected = WifiSwitch::isEnabled();
    const bool webReady = web.isActive();

    const bool sdReady = storage.isReady();
    g_sdReady = sdReady;
    g_audioReady = audioReady;
    applyStatusLed(sdReady, audioReady, wifiExpected, webReady);

    if (g_debugBoot)
    {
        logStartupStatus(sdReady, audioReady, wifiExpected, webReady);
        Log::write(storage, "NookeelBox", "Debug boot — Serial Monitor detected.");
        Log::write(storage, "NookeelBox", "NookeelBox started.");
        Log::write(storage, "NookeelBox", "Tip: type TEST in Serial Monitor to run the hardware test.");
        Log::write(storage, "NookeelBox", "Tip: close the Wi-Fi switch (GPIO21 to 3V3) to enable the access point.");
        Log::write(storage, "NookeelBox", "Tip: triple-press BOOT quickly to restore default Wi-Fi.");
    }
    else
    {
        Log::write(storage, "NookeelBox", "Fast boot — ready.");
    }
}

void loop()
{
    StatusLed::loop();
    BatteryLowLed::loop(
        g_sdReady && g_audioReady && storage.count() > 0 && BatteryMonitor::allowPlayback());
    audio.loop();

    // Tilt en priorité : libérer la SD du scan, puis lire le SW-520 avant tout
    // travail SD long (sinon la LED du module clignote mais le son est raté).
    storage.pauseBackgroundScan();
    if (!serialSync.isBusy())
    {
        tiltTrigger.loop();
        bootReset.loop();
    }

    BatteryMonitor::loop(audio.isPlaying(), storage);
    serialSync.loop();

    if (!audio.isPlaying() && !serialSync.isBusy())
    {
        storage.flushPendingLogs();
        storage.loop(true);
    }

    WifiSwitch::loop(web, storage);

    if (!audio.isPlaying() && WifiSwitch::isEnabled())
    {
        web.resumeIfSuspended();
    }

    applyStatusLed(
        g_sdReady,
        g_audioReady,
        WifiSwitch::isEnabled(),
        web.isActive());

    if (web.isActive())
    {
        web.loop();
    }
}
