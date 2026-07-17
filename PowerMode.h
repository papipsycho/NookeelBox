#pragma once

#include <Arduino.h>

namespace PowerMode
{
void begin();

// USB presence for battery status only. Wi-Fi is controlled by WifiSwitch (GPIO21).
bool isUsbCableConnected();

// True when USB-CDC is open in a host app (Serial Monitor, terminal…).
bool isSerialMonitorOpen();
} // namespace PowerMode
