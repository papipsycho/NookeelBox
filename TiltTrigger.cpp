#include "TiltTrigger.h"

#include "AudioPlayer.h"
#include "CrashBreadcrumb.h"
#include "Log.h"
#include "Storage.h"
#include "WebInterface.h"
#include "WifiSwitch.h"
#include "config.h"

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
    armed_ = stableState_ != Config::Sw520ActiveLevel;
    initialized_ = true;

    Log::write(
        storage_,
        "SW520",
        String("Ready, initial state: ") + (stableState_ == HIGH ? "HIGH" : "LOW") + ".");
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
            if (armed_)
            {
                handleActivation();
            }
        }
        else
        {
            armed_ = true;
        }
    }
}

void TiltTrigger::handleActivation()
{
    if (storage_.isBusy())
    {
        Log::write(storage_, "SW520", "Activation ignored: SD upload in progress.");
        armed_ = false;
        return;
    }

    if (audio_.isPlaying())
    {
        Log::write(storage_, "SW520", "Activation ignored: audio is still playing.");
        armed_ = false;
        return;
    }

    const String filename = storage_.randomFile();
    if (filename.length() == 0)
    {
        Log::write(storage_, "SW520", "No MP3 file is available.");
        armed_ = false;
        return;
    }

    Log::write(storage_, "SW520", String("Selected file: ") + filename);

    if (Config::SuspendWifiDuringTiltPlayback && WifiSwitch::isEnabled())
    {
        web_.suspendForPlayback();
    }

    CrashBreadcrumb::setPhase(String("tilt:play ") + filename);
    if (!audio_.play(filename.c_str()))
    {
        Log::write(storage_, "SW520", "Activation ignored: unable to start playback.");
        if (Config::SuspendWifiDuringTiltPlayback && WifiSwitch::isEnabled())
        {
            web_.resumeIfSuspended();
        }
    }

    armed_ = false;
}
