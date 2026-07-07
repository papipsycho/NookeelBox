#include "TiltTrigger.h"

#include "AudioPlayer.h"
#include "Log.h"
#include "Storage.h"
#include "config.h"

TiltTrigger::TiltTrigger(Storage &storage, AudioPlayer &audio)
    : storage_(storage), audio_(audio)
{
}

void TiltTrigger::begin()
{
    pinMode(Config::Pins::Sw520, INPUT_PULLUP);

    rawState_ = digitalRead(Config::Pins::Sw520);
    stableState_ = rawState_;
    lastRawChangeMs_ = millis();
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

        // Playback is requested only on the active edge. Returning to the
        // inactive state automatically rearms the sensor.
        if (stableState_ == Config::Sw520ActiveLevel)
        {
            handleActivation();
        }
    }
}

void TiltTrigger::handleActivation()
{
    if (storage_.isBusy())
    {
        Log::write(storage_, "SW520", "Activation ignored: SD upload in progress.");
        return;
    }

    if (audio_.isPlaying())
    {
        Log::write(storage_, "SW520", "Activation ignored: audio is already playing.");
        return;
    }

    const String filename = storage_.randomFile();
    if (filename.length() == 0)
    {
        Log::write(storage_, "SW520", "No MP3 file is available.");
        return;
    }

    Log::write(storage_, "SW520", String("Selected file: ") + filename);
    audio_.play(filename.c_str());
}
