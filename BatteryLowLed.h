#pragma once

#include <Arduino.h>

namespace BatteryLowLed
{
void begin();
// readyToPlay = SD + audio OK (tilt peut déclencher un son).
void loop(bool readyToPlay);
} // namespace BatteryLowLed
