#include "BatteryMonitor.h"

#include "config.h"

namespace
{
bool available_ = false;
uint32_t filteredMv_ = 0;

uint32_t readRawMillivolts()
{
    using namespace Config::Pins;

    if (BatteryAdc == GpioDisabled)
    {
        return 0;
    }

    uint32_t total = 0;
    for (uint8_t sample = 0; sample < Config::Pins::BatteryAdcSampleCount; ++sample)
    {
        total += analogReadMilliVolts(BatteryAdc);
        delay(2);
    }

    return total / Config::Pins::BatteryAdcSampleCount;
}
} // namespace

void BatteryMonitor::begin()
{
    using namespace Config::Pins;

    if (BatteryAdc == GpioDisabled)
    {
        available_ = false;
        return;
    }

    analogSetPinAttenuation(BatteryAdc, ADC_11db);
    filteredMv_ = readRawMillivolts() * Config::Pins::BatteryDividerRatio;
    available_ = filteredMv_ > 500;
}

bool BatteryMonitor::isAvailable()
{
    return available_;
}

uint32_t BatteryMonitor::readVoltageMillivolts()
{
    if (!available_)
    {
        return 0;
    }

    const uint32_t sampleMv = readRawMillivolts() * Config::Pins::BatteryDividerRatio;
    if (filteredMv_ == 0)
    {
        filteredMv_ = sampleMv;
    }
    else
    {
        filteredMv_ = (filteredMv_ * 3U + sampleMv) / 4U;
    }

    return filteredMv_;
}

uint8_t BatteryMonitor::readPercent()
{
    const uint32_t voltageMv = readVoltageMillivolts();
    if (voltageMv == 0)
    {
        return 0;
    }

    if (voltageMv <= Config::Pins::BatteryVoltageMinMv)
    {
        return 0;
    }

    if (voltageMv >= Config::Pins::BatteryVoltageMaxMv)
    {
        return 100;
    }

    const uint32_t range = Config::Pins::BatteryVoltageMaxMv - Config::Pins::BatteryVoltageMinMv;
    const uint32_t offset = voltageMv - Config::Pins::BatteryVoltageMinMv;
    return static_cast<uint8_t>((offset * 100U) / range);
}

String BatteryMonitor::formatStatus(bool usbConnected)
{
    if (!available_)
    {
        return "Battery monitor not configured.";
    }

    const uint32_t voltageMv = readVoltageMillivolts();
    const uint8_t percent = readPercent();

    char voltageText[12];
    snprintf(
        voltageText,
        sizeof(voltageText),
        "%lu.%02lu",
        voltageMv / 1000UL,
        (voltageMv % 1000UL) / 10UL);

    String status = String(percent);
    status += "% (";
    status += voltageText;
    status += " V)";

    if (usbConnected)
    {
        status += " — USB connected";
    }
    else
    {
        status += " — on battery";
    }

    return status;
}
