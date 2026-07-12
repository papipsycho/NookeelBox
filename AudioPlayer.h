#pragma once

#include "config.h"

#include <Arduino.h>

class AudioFileSourceSD;
class AudioGeneratorMP3;
class AudioOutputI2S;
class Storage;

class AudioPlayer
{
public:
    explicit AudioPlayer(Storage &storage);
    ~AudioPlayer();

    bool begin(float gain);
    bool setGain(float gain);
    float gain() const;
    bool play(const char *filename);
    bool playErrorBeeps();
    void stop();
    void loop();
    bool isPlaying() const;

    AudioPlayer(const AudioPlayer &) = delete;
    AudioPlayer &operator=(const AudioPlayer &) = delete;

private:
    void stopPlayback();
    void releaseSource();

    Storage &storage_;
    float gain_ = Config::DefaultAudioGain;
    AudioGeneratorMP3 *decoder_ = nullptr;
    AudioFileSourceSD *source_ = nullptr;
    AudioOutputI2S *output_ = nullptr;
    bool initialized_ = false;
    bool playbackLocked_ = false;
    uint32_t playStartedMs_ = 0;
};
