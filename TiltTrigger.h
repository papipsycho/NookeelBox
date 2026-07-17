#pragma once

#include <Arduino.h>

class AudioPlayer;
class Storage;
class WebInterface;

// Converts a debounced SW520 activation into random audio playback.
class TiltTrigger
{
public:
    TiltTrigger(Storage &storage, AudioPlayer &audio, WebInterface &web);

    void begin();
    void loop();

    TiltTrigger(const TiltTrigger &) = delete;
    TiltTrigger &operator=(const TiltTrigger &) = delete;

private:
    void handleActivation(uint32_t now);

    Storage &storage_;
    AudioPlayer &audio_;
    WebInterface &web_;

    uint8_t rawState_ = HIGH;
    uint8_t stableState_ = HIGH;
    uint32_t lastRawChangeMs_ = 0;
    uint32_t lastTriggerMs_ = 0;
    bool initialized_ = false;
    bool armed_ = false;
};
