#include "StatusLed.h"

StatusLedState StatusLed::state_ = StatusLedState::Booting;
bool StatusLed::outputOn_ = false;
uint32_t StatusLed::lastToggleMs_ = 0;

void StatusLed::begin()
{
    pinMode(Config::Pins::StatusLed, OUTPUT);
    state_ = StatusLedState::Booting;
    outputOn_ = false;
    lastToggleMs_ = millis();
    applyOutput(false);
}

void StatusLed::setState(StatusLedState state)
{
    state_ = state;
    lastToggleMs_ = millis();

    if (state_ == StatusLedState::Ready)
    {
        applyOutput(true);
        return;
    }

    if (state_ == StatusLedState::Booting)
    {
        applyOutput(false);
    }
}

void StatusLed::applyOutput(bool on)
{
    const uint8_t onLevel = Config::StatusLedActiveLevel;
    const uint8_t offLevel = onLevel == LOW ? HIGH : LOW;
    outputOn_ = on;
    digitalWrite(Config::Pins::StatusLed, on ? onLevel : offLevel);
}

void StatusLed::loop()
{
    if (state_ == StatusLedState::Ready)
    {
        return;
    }

    const uint32_t now = millis();
    uint32_t halfPeriodMs = 0;

    switch (state_)
    {
    case StatusLedState::Booting:
        halfPeriodMs = 400;
        break;
    case StatusLedState::WifiError:
        halfPeriodMs = 120;
        break;
    case StatusLedState::HardwareError:
        halfPeriodMs = 250;
        break;
    case StatusLedState::BatteryLow:
        halfPeriodMs = 180;
        break;
    default:
        return;
    }

    if (now - lastToggleMs_ < halfPeriodMs)
    {
        return;
    }

    lastToggleMs_ = now;
    applyOutput(!outputOn_);
}

void StatusLed::wait(uint32_t durationMs)
{
    const uint32_t deadline = millis() + durationMs;
    while (millis() < deadline)
    {
        loop();
        delay(10);
    }
}
