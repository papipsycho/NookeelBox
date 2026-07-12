#pragma once

#include <Arduino.h>

namespace BatteryMonitor
{
void begin();
bool isAvailable();
uint32_t readVoltageMillivolts();
uint8_t readPercent();
String formatStatus(bool usbConnected);
} // namespace BatteryMonitor
