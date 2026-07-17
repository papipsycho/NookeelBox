#include "AudioPlayer.h"

#include "BatteryMonitor.h"
#include "CrashBreadcrumb.h"
#include "Log.h"
#include "Storage.h"
#include "config.h"

#include <AudioFileSourceSD.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

#include <math.h>
#include <new>

AudioPlayer::AudioPlayer(Storage &storage)
    : storage_(storage)
{
}

AudioPlayer::~AudioPlayer()
{
    stopPlayback();
    delete decoder_;
    delete output_;
}

bool AudioPlayer::begin(float gain)
{
    if (initialized_)
    {
        return setGain(gain);
    }

    if (gain < Config::AudioGainMin || gain > Config::AudioGainMax)
    {
        gain = Config::DefaultAudioGain;
    }

    gain_ = gain;

    Log::write(storage_, "Audio", "Initializing MAX98357A...");

    output_ = new (std::nothrow) AudioOutputI2S();
    decoder_ = new (std::nothrow) AudioGeneratorMP3();

    if (output_ == nullptr || decoder_ == nullptr)
    {
        Log::write(storage_, "Audio", "ERROR: insufficient memory.");
        delete decoder_;
        delete output_;
        decoder_ = nullptr;
        output_ = nullptr;
        return false;
    }

    if (!output_->SetPinout(
            Config::Pins::I2sBitClock,
            Config::Pins::I2sWordSelect,
            Config::Pins::I2sData) ||
        !output_->SetGain(gain_))
    {
        Log::write(storage_, "Audio", "ERROR: unable to configure I2S.");
        delete decoder_;
        delete output_;
        decoder_ = nullptr;
        output_ = nullptr;
        return false;
    }

    initialized_ = true;
    Log::write(storage_, "Audio", String("I2S interface ready, gain ") + gain_ + ".");
    return true;
}

bool AudioPlayer::setGain(float gain)
{
    if (gain < Config::AudioGainMin || gain > Config::AudioGainMax)
    {
        return false;
    }

    gain_ = gain;
    if (output_ == nullptr)
    {
        return true;
    }

    if (!output_->SetGain(gain_))
    {
        return false;
    }

    Log::write(storage_, "Audio", String("Gain set to ") + gain_ + ".");
    return true;
}

float AudioPlayer::gain() const
{
    return gain_;
}

bool AudioPlayer::play(const char *filename)
{
    if (!initialized_ || decoder_ == nullptr || output_ == nullptr)
    {
        Log::write(storage_, "Audio", "ERROR: player is not initialized.");
        return false;
    }

    if (playbackLocked_)
    {
        Log::write(storage_, "Audio", "Playback ignored: another MP3 is still playing.");
        return false;
    }

    if (!BatteryMonitor::allowPlayback())
    {
        Log::write(storage_, "Audio", "low battery: playback disabled");
        return false;
    }

    if (filename == nullptr || filename[0] == '\0')
    {
        Log::write(storage_, "Audio", "ERROR: empty filename.");
        return false;
    }

    stopPlayback();

    // Pas de Log::write ici : ouvrir/flush la SD avant le decode ajoute plusieurs
    // secondes de latence. Serial + defer, puis log SD plus tard.
    Serial.printf("[Audio] Playing %s\n", filename);
    CrashBreadcrumb::setPhase(String("audio:start ") + filename);
    source_ = new (std::nothrow) AudioFileSourceSD(filename);

    if (source_ == nullptr || !source_->isOpen())
    {
        Serial.printf("[Audio] ERROR: unable to open %s\n", filename);
        storage_.deferLog("Audio", String("ERROR: unable to open ") + filename + ".");
        releaseSource();
        return false;
    }

    if (!decoder_->begin(source_, output_))
    {
        Serial.printf("[Audio] ERROR: unable to decode %s\n", filename);
        storage_.deferLog("Audio", String("ERROR: unable to decode ") + filename + ".");
        releaseSource();
        return false;
    }

    playStartedMs_ = millis();
    playbackLocked_ = true;
    CrashBreadcrumb::setPhase(String("audio:decode ") + filename);
    storage_.deferLog("Audio", String("Playing ") + filename + "...");
    return true;
}

bool AudioPlayer::playErrorBeeps()
{
    if (!initialized_ || playbackLocked_ || output_ == nullptr)
    {
        return false;
    }

    constexpr int sampleRate = 22050;
    constexpr float frequency = 320.0F;
    constexpr int beepMs = 160;
    constexpr int gapMs = 90;
    constexpr int beepCount = 3;
    int16_t samples[2];

    for (int beep = 0; beep < beepCount; ++beep)
    {
        const int totalSamples = sampleRate * beepMs / 1000;
        for (int index = 0; index < totalSamples; ++index)
        {
            const float timeSeconds = static_cast<float>(index) / static_cast<float>(sampleRate);
            const int16_t amplitude = static_cast<int16_t>(
                8000.0F * sinf(2.0F * static_cast<float>(M_PI) * frequency * timeSeconds));
            samples[0] = amplitude;
            samples[1] = amplitude;

            if (!output_->ConsumeSample(samples))
            {
                return false;
            }
        }

        if (beep + 1 < beepCount)
        {
            delay(gapMs);
        }
    }

    return true;
}

void AudioPlayer::stop()
{
    const bool wasPlaying = playbackLocked_;
    stopPlayback();
    playbackLocked_ = false;

    if (wasPlaying)
    {
        Log::write(storage_, "Audio", "Playback stopped.");
    }
}

void AudioPlayer::loop()
{
    if (!playbackLocked_)
    {
        return;
    }

    yield();
    CrashBreadcrumb::setPhase("audio:decoding");

    if (!decoder_->loop())
    {
        // At normal end-of-file, ESP8266Audio leaves the generator active.
        // stop() closes the source and cleanly releases I2S.
        if (decoder_->isRunning())
        {
            decoder_->stop();
        }

        const uint32_t durationMs = millis() - playStartedMs_;
        releaseSource();
        playbackLocked_ = false;
        storage_.flushPendingLogs();

        if (durationMs < 500)
        {
            Log::write(
                storage_,
                "Audio",
                String("ERROR: playback stopped after ") + durationMs +
                    " ms (file is probably corrupt). Re-upload this MP3.");
        }
        else
        {
            Log::write(storage_, "Audio", "Playback finished.");
        }

        CrashBreadcrumb::setPhase("idle");
    }
}

bool AudioPlayer::isPlaying() const
{
    return playbackLocked_;
}

void AudioPlayer::stopPlayback()
{
    if (decoder_ != nullptr && decoder_->isRunning())
    {
        decoder_->stop();
    }

    releaseSource();
    playbackLocked_ = false;
}

void AudioPlayer::releaseSource()
{
    if (source_ != nullptr)
    {
        source_->close();
        delete source_;
        source_ = nullptr;
    }
}
