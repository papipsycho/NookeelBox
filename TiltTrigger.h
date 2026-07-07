#pragma once

#include <Arduino.h>

class AudioPlayer;
class Storage;

// Converts a debounced SW520 activation into random audio playback.
class TiltTrigger
{
public:
    TiltTrigger(Storage &storage, AudioPlayer &audio);

    void begin();
    void loop();

    TiltTrigger(const TiltTrigger &) = delete;
    TiltTrigger &operator=(const TiltTrigger &) = delete;

private:
    void handleActivation();

    Storage &storage_;
    AudioPlayer &audio_;

    uint8_t rawState_ = HIGH;
    uint8_t stableState_ = HIGH;
    uint32_t lastRawChangeMs_ = 0;
    bool initialized_ = false;
};
