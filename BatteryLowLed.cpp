#include "BatteryLowLed.h"

#include "BatteryMonitor.h"
#include "config.h"

namespace
{
enum class LedMode
{
    Off,
    Solid,
    Blink,
};

LedMode mode_ = LedMode::Off;
bool outputOn_ = false;
uint32_t lastToggleMs_ = 0;
uint32_t lastSampleMs_ = 0;
uint8_t percent_ = 100;

void applyOutput(bool on)
{
    outputOn_ = on;
    digitalWrite(Config::Pins::BatteryLowLed, on ? HIGH : LOW);
}

LedMode modeForPercent(uint8_t percent)
{
    if (percent > Config::BatteryLowWarnPercent)
    {
        return LedMode::Off;
    }

    if (percent > Config::BatteryLowCriticalPercent)
    {
        return LedMode::Solid;
    }

    return LedMode::Blink;
}
} // namespace

void BatteryLowLed::begin()
{
    pinMode(Config::Pins::BatteryLowLed, OUTPUT);
    lastToggleMs_ = millis();
    lastSampleMs_ = 0;
    mode_ = LedMode::Off;
    applyOutput(false);
}

void BatteryLowLed::loop()
{
    const uint32_t now = millis();

    if (now - lastSampleMs_ >= Config::BatteryLowSampleIntervalMs)
    {
        lastSampleMs_ = now;
        if (BatteryMonitor::isAvailable())
        {
            percent_ = BatteryMonitor::readPercent();
            mode_ = modeForPercent(percent_);
        }
        else
        {
            mode_ = LedMode::Off;
        }
    }

    switch (mode_)
    {
    case LedMode::Off:
        applyOutput(false);
        return;

    case LedMode::Solid:
        applyOutput(true);
        return;

    case LedMode::Blink:
        if (now - lastToggleMs_ < Config::BatteryLowBlinkHalfPeriodMs)
        {
            return;
        }

        lastToggleMs_ = now;
        applyOutput(!outputOn_);
        return;
    }
}
