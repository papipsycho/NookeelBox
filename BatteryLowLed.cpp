#include "BatteryLowLed.h"

#include "BatteryMonitor.h"
#include "WifiSwitch.h"
#include "config.h"

namespace
{
enum class LedMode
{
    Off,
    Solid,
    BlinkSlow,
    BlinkFast,
};

LedMode mode_ = LedMode::Off;
bool outputOn_ = false;
bool readyToPlay_ = false;
uint32_t lastToggleMs_ = 0;
uint32_t lastSampleMs_ = 0;

uint32_t lastWifiHintMs_ = 0;
bool wifiHintActive_ = false;
uint8_t wifiHintEdgesLeft_ = 0;

void applyOutput(bool on)
{
    outputOn_ = on;
    digitalWrite(Config::Pins::BatteryLowLed, on ? HIGH : LOW);
}

// Allumée fixe = boîte prête (tilt → son). Les clignotements signalent
// batterie faible / pleine par-dessus cet état.
LedMode modeForState()
{
    if (!readyToPlay_)
    {
        return LedMode::Off;
    }

    if (!BatteryMonitor::isAvailable())
    {
        return LedMode::Solid;
    }

    const uint8_t percent = BatteryMonitor::percent();

    if (percent >= Config::BatteryFullLedPercent)
    {
        return LedMode::BlinkFast;
    }

    if (percent <= Config::BatteryLowLedPercent)
    {
        return LedMode::BlinkSlow;
    }

    return LedMode::Solid;
}

uint32_t blinkHalfPeriodMs(LedMode mode)
{
    if (mode == LedMode::BlinkFast)
    {
        return Config::BatteryLowBlinkFastHalfMs;
    }

    return Config::BatteryLowBlinkSlowHalfMs;
}

void startWifiHint(uint32_t now)
{
    wifiHintActive_ = true;
    wifiHintEdgesLeft_ = static_cast<uint8_t>(Config::BatteryWifiHintBlinkCount * 2);
    lastToggleMs_ = now;
    applyOutput(true);
    --wifiHintEdgesLeft_;
}

void serviceWifiHint(uint32_t now)
{
    if (now - lastToggleMs_ < Config::BatteryWifiHintBlinkHalfMs)
    {
        return;
    }

    lastToggleMs_ = now;

    if (wifiHintEdgesLeft_ == 0)
    {
        wifiHintActive_ = false;
        lastWifiHintMs_ = now;
        if (mode_ == LedMode::Solid)
        {
            applyOutput(true);
        }
        else if (mode_ == LedMode::Off)
        {
            applyOutput(false);
        }
        return;
    }

    applyOutput(!outputOn_);
    --wifiHintEdgesLeft_;
}
} // namespace

void BatteryLowLed::begin()
{
    pinMode(Config::Pins::BatteryLowLed, OUTPUT);
    lastToggleMs_ = millis();
    lastSampleMs_ = 0;
    lastWifiHintMs_ = millis();
    wifiHintActive_ = false;
    wifiHintEdgesLeft_ = 0;
    readyToPlay_ = false;
    mode_ = LedMode::Off;
    applyOutput(false);
}

void BatteryLowLed::loop(bool readyToPlay)
{
    const uint32_t now = millis();
    const bool readinessChanged = (readyToPlay != readyToPlay_);
    readyToPlay_ = readyToPlay;

    if (readinessChanged || now - lastSampleMs_ >= Config::BatteryLowSampleIntervalMs)
    {
        lastSampleMs_ = now;
        mode_ = modeForState();
    }

    if (!wifiHintActive_ && readyToPlay_ && WifiSwitch::isEnabled() &&
        now - lastWifiHintMs_ >= Config::BatteryWifiHintIntervalMs)
    {
        startWifiHint(now);
    }

    if (wifiHintActive_)
    {
        serviceWifiHint(now);
        return;
    }

    switch (mode_)
    {
    case LedMode::Off:
        applyOutput(false);
        return;

    case LedMode::Solid:
        applyOutput(true);
        return;

    case LedMode::BlinkSlow:
    case LedMode::BlinkFast:
        if (now - lastToggleMs_ < blinkHalfPeriodMs(mode_))
        {
            return;
        }

        lastToggleMs_ = now;
        applyOutput(!outputOn_);
        return;
    }
}
