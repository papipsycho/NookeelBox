#pragma once

#include "config.h"

#include <Arduino.h>

enum class StatusLedState
{
    Booting,
    Ready,
    WifiError,
    HardwareError,
    BatteryLow,
};

class StatusLed
{
public:
    static void begin();
    static void setState(StatusLedState state);
    static void loop();
    static void wait(uint32_t durationMs);

    StatusLed() = delete;

private:
    static void applyOutput(bool on);

    static StatusLedState state_;
    static bool outputOn_;
    static uint32_t lastToggleMs_;
};
