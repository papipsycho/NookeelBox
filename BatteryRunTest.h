#pragma once

#include <Arduino.h>

class Storage;

// Temporary helper: periodic SD logs to measure battery runtime. Remove when done.
namespace BatteryRunTest
{
void begin(Storage &storage);
void loop(Storage &storage, bool wifiActive);
} // namespace BatteryRunTest
