#include "AudioPlayer.h"
#include "BatteryLowLed.h"
#include "BatteryMonitor.h"
#include "BatteryRunTest.h"
#include "BootReset.h"
#include "BootDiag.h"
#include "HardwareTest.h"
#include "HardwareTestSchedule.h"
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

namespace
{
void applyStatusLed(bool sdReady, bool audioReady, bool wifiExpected, bool webReady)
{
    if (sdReady && audioReady && (!wifiExpected || webReady))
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
    WifiSwitch::begin();
    BatteryMonitor::begin();
    BatteryLowLed::begin();
    StatusLed::begin();
    StatusLed::setState(StatusLedState::Booting);
    StatusLed::wait(150);

    pinMode(Config::Pins::Sw520, INPUT_PULLUP);
    const bool runWiringTest = digitalRead(Config::Pins::Sw520) == Config::Sw520ActiveLevel;

    if (!storage.begin())
    {
        Serial.println("[NookeelBox] ERROR: SD card failed to start. Logs and MP3 files are unavailable.");
    }

    if (runWiringTest)
    {
        HardwareTest::runInteractive(storage);
    }

    BootDiag::logResetReason(storage);
    if (BatteryMonitor::isAvailable())
    {
        Log::write(
            storage,
            "Battery",
            BatteryMonitor::formatStatus(PowerMode::isUsbCableConnected()));
    }
    else if (Config::Pins::BatteryAdc != Config::Pins::GpioDisabled)
    {
        Log::write(storage, "Battery", "Voltage divider wired but reading looks invalid — check GPIO and resistors.");
    }
    StatusLed::wait(100);

    settings.begin();
    const bool audioReady = audio.begin(settings.audioGain());
    tiltTrigger.begin();
    bootReset.begin();

    WifiSwitch::applyInitialState(web);
    const bool wifiExpected = WifiSwitch::isEnabled();
    const bool webReady = web.isActive();

    const bool sdReady = storage.isReady();
    g_sdReady = sdReady;
    g_audioReady = audioReady;
    applyStatusLed(sdReady, audioReady, wifiExpected, webReady);
    logStartupStatus(sdReady, audioReady, wifiExpected, webReady);
    BatteryRunTest::begin(storage);
    HardwareTestSchedule::begin(storage);

    Log::write(storage, "NookeelBox", "NookeelBox started.");
    Log::write(storage, "NookeelBox", "Tip: close the Wi-Fi switch (GPIO21 LOW) to enable the access point.");
    Log::write(storage, "NookeelBox", "Tip: triple-press BOOT quickly to restore default Wi-Fi.");

    if (webReady)
    {
        HardwareTest::writeStartupReport(storage, settings, audioReady);
    }
}

void loop()
{
    StatusLed::loop();
    BatteryLowLed::loop();
    audio.loop();

    if (!audio.isPlaying() && WifiSwitch::isEnabled())
    {
        web.resumeIfSuspended();
    }

    serialSync.loop();
    if (serialSync.isBusy())
    {
        return;
    }

    storage.flushPendingLogs();
    WifiSwitch::loop(web);
    BatteryRunTest::loop(storage, web.isActive());
    HardwareTestSchedule::loop(storage, settings, audio, serialSync, g_audioReady);

    applyStatusLed(
        g_sdReady,
        g_audioReady,
        WifiSwitch::isEnabled(),
        web.isActive());

    if (web.isUploadSessionActive())
    {
        web.loop();
        return;
    }

    web.loop();
    tiltTrigger.loop();
    bootReset.loop();
}
