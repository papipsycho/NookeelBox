#pragma once

#include <Arduino.h>

namespace PowerMode
{
void begin();

// USB presence for battery status only. Wi-Fi is controlled by WifiSwitch (GPIO21).
bool isUsbCableConnected();
} // namespace PowerMode
