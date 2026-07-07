#pragma once

#include "config.h"

#include <Arduino.h>

class Storage;

// Receives MP3 files over USB serial while the microSD stays in the box.
class SerialSync
{
public:
    explicit SerialSync(Storage &storage);

    void loop();
    bool isActive() const;
    bool isBusy() const;

    SerialSync(const SerialSync &) = delete;
    SerialSync &operator=(const SerialSync &) = delete;

private:
    enum class State
    {
        Idle,
        Command,
        Receiving,
    };

    void processLine(const String &line);
    void receiveFilePayload();
    void sendLine(const char *message) const;

    Storage &storage_;
    State state_ = State::Idle;
    String lineBuffer_;
    String currentFilename_;
    size_t expectedBytes_ = 0;
    size_t receivedBytes_ = 0;
    size_t chunkCollected_ = 0;
    size_t chunkTarget_ = 0;
    uint32_t receiveDeadlineMs_ = 0;
    uint8_t chunkBuffer_[256];
};
