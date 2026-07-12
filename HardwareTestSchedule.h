#pragma once

#include <Arduino.h>

class AudioPlayer;
class SerialSync;
class Settings;
class Storage;

// Temporary helper: periodic hardware checks logged to SD. Remove when done.
namespace HardwareTestSchedule
{
void begin(Storage &storage);
void loop(
    Storage &storage,
    Settings &settings,
    AudioPlayer &audio,
    SerialSync &serialSync,
    bool audioReady);
} // namespace HardwareTestSchedule
