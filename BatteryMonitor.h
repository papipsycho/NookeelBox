#pragma once

#include <Arduino.h>

class AudioPlayer;
class Storage;

namespace BatteryMonitor
{
enum class BatteryState
{
    Normal,
    Low,
    Critical,
};

void begin();
void loop(bool audioPlaying, Storage &storage);

bool isAvailable();
bool isMeasurementReliable();
bool allowPlayback();
bool shouldSignalLowBattery();

BatteryState state();
uint32_t voltageMillivolts();
uint32_t instantaneousMillivolts();
uint8_t percent();

const char *stateLabel();
String formatStatus(bool usbConnected);
String formatDetailLine(bool usbConnected);
} // namespace BatteryMonitor
