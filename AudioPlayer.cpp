#include "AudioPlayer.h"

#include "Log.h"
#include "Storage.h"
#include "config.h"

#include <AudioFileSourceSD.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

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

    if (filename == nullptr || filename[0] == '\0')
    {
        Log::write(storage_, "Audio", "ERROR: empty filename.");
        return false;
    }

    stopPlayback();

    Log::write(storage_, "Audio", String("Playing ") + filename + "...");
    source_ = new (std::nothrow) AudioFileSourceSD(filename);

    if (source_ == nullptr || !source_->isOpen())
    {
        Log::write(storage_, "Audio", String("ERROR: unable to open ") + filename + ".");
        releaseSource();
        return false;
    }

    const size_t fileSize = storage_.managedFileSize(filename);
    Log::write(storage_, "Audio", String("SD file size: ") + fileSize + " bytes.");

    if (!decoder_->begin(source_, output_))
    {
        Log::write(storage_, "Audio", String("ERROR: unable to decode ") + filename + ".");
        releaseSource();
        return false;
    }

    playStartedMs_ = millis();
    return true;
}

void AudioPlayer::stop()
{
    const bool wasPlaying = isPlaying();
    stopPlayback();

    if (wasPlaying)
    {
        Log::write(storage_, "Audio", "Playback stopped.");
    }
}

void AudioPlayer::loop()
{
    if (!isPlaying())
    {
        return;
    }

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
    }
}

bool AudioPlayer::isPlaying()
{
    return decoder_ != nullptr && decoder_->isRunning();
}

void AudioPlayer::stopPlayback()
{
    if (decoder_ != nullptr && decoder_->isRunning())
    {
        decoder_->stop();
    }

    releaseSource();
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
