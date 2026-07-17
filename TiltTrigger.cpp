#include "TiltTrigger.h"

#include "AudioPlayer.h"
#include "BatteryMonitor.h"
#include "CrashBreadcrumb.h"
#include "Log.h"
#include "StatusLed.h"
#include "Storage.h"
#include "WebInterface.h"
#include "WifiSwitch.h"
#include "config.h"

namespace
{
const char *levelName(uint8_t level)
{
    return level == HIGH ? "HIGH" : "LOW";
}

void serialTrace(const String &message)
{
    Serial.print("[SW520] ");
    Serial.println(message);
}
} // namespace

TiltTrigger::TiltTrigger(Storage &storage, AudioPlayer &audio, WebInterface &web)
    : storage_(storage), audio_(audio), web_(web)
{
}

void TiltTrigger::begin()
{
    pinMode(Config::Pins::Sw520, INPUT_PULLUP);

    rawState_ = digitalRead(Config::Pins::Sw520);
    stableState_ = rawState_;
    lastRawChangeMs_ = millis();
    lastTriggerMs_ = 0;
    armed_ = stableState_ != Config::Sw520ActiveLevel;
    initialized_ = true;

    const String msg = String("Ready, gpio=") + levelName(stableState_) +
                       ", activeLevel=" + levelName(Config::Sw520ActiveLevel) +
                       ", armed=" + (armed_ ? "yes" : "no") +
                       ", debounce=" + Config::Sw520DebounceMs + "ms";
    serialTrace(msg);
    Log::write(storage_, "SW520", msg);
}

void TiltTrigger::loop()
{
    if (!initialized_)
    {
        return;
    }

    const uint8_t currentState = digitalRead(Config::Pins::Sw520);
    const uint32_t now = millis();

    if (currentState != rawState_)
    {
        rawState_ = currentState;
        lastRawChangeMs_ = now;
    }

    if (stableState_ != rawState_ && now - lastRawChangeMs_ >= Config::Sw520DebounceMs)
    {
        stableState_ = rawState_;

        if (stableState_ == Config::Sw520ActiveLevel)
        {
            handleActivation(now);
        }
        else
        {
            armed_ = true;
            storage_.deferLog("SW520", "Released — re-armed for next tilt.");
        }
    }
}

void TiltTrigger::handleActivation(uint32_t now)
{
    serialTrace(String("Activated (GPIO1 ") + levelName(stableState_) + ")");

    auto reject = [&](const String &reason) {
        serialTrace(reason);
        storage_.deferLog("SW520", reason);
    };

    if (!armed_)
    {
        reject("No playback: not re-armed yet — release the tilt sensor first, then tilt again.");
        return;
    }

    if (now - lastTriggerMs_ < Config::Sw520RetriggerMs)
    {
        reject(String("No playback: cooldown (") + Config::Sw520RetriggerMs + " ms).");
        return;
    }

    armed_ = false;
    lastTriggerMs_ = now;

    if (storage_.isBusy())
    {
        reject("No playback: SD card busy (upload in progress).");
        return;
    }

    if (audio_.isPlaying())
    {
        reject("No playback: audio is still playing.");
        return;
    }

    if (!BatteryMonitor::allowPlayback())
    {
        reject("No playback: battery too low (playback disabled).");
        StatusLed::setState(StatusLedState::BatteryLow);
        if (BatteryMonitor::shouldSignalLowBattery())
        {
            audio_.playErrorBeeps();
        }
        return;
    }

    if (!storage_.isReady())
    {
        reject("No playback: SD card not ready.");
        return;
    }

    const int mp3Count = storage_.count();
    if (mp3Count <= 0)
    {
        reject("No playback: no MP3 indexed yet (scan still running or /MP3 empty).");
        return;
    }

    const String filename = storage_.randomFile();
    if (filename.length() == 0)
    {
        reject(String("No playback: randomFile empty despite count=") + mp3Count + ".");
        return;
    }

    // Jouer D'ABORD — aucun log SD avant le decode.
    serialTrace(String("Playing ") + filename + " NOW");

    if (Config::SuspendWifiDuringTiltPlayback && WifiSwitch::isEnabled())
    {
        web_.suspendForPlayback();
    }

    CrashBreadcrumb::setPhase(String("tilt:play ") + filename);
    const bool started = audio_.play(filename.c_str());

    storage_.deferLog(
        "SW520",
        started ? String("Playing ") + filename + " (" + mp3Count + " MP3 available)."
                : String("No playback: audio.play() failed for ") + filename);

    if (!started)
    {
        serialTrace("No playback: audio.play() failed to start.");
        if (Config::SuspendWifiDuringTiltPlayback && WifiSwitch::isEnabled())
        {
            web_.resumeIfSuspended();
        }
    }
}
