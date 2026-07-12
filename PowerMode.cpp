#include "PowerMode.h"

#include "config.h"

namespace
{
void configureInputPin(uint8_t pin, bool activeLow)
{
    pinMode(pin, activeLow ? INPUT_PULLUP : INPUT_PULLDOWN);
}

bool isChargerUsbPresent()
{
    using namespace Config::Pins;

    bool charging = false;
    if (UsbChrgDetect != GpioDisabled)
    {
        charging = digitalRead(UsbChrgDetect) == LOW;
    }

    bool standby = false;
    if (UsbStdbyDetect != GpioDisabled)
    {
        standby = digitalRead(UsbStdbyDetect) == LOW;
    }

    return charging || standby;
}

bool isVbusPresent()
{
    using namespace Config::Pins;

    if (UsbPowerDetect == GpioDisabled)
    {
        return false;
    }

    return digitalRead(UsbPowerDetect) == UsbPowerActiveLevel;
}
} // namespace

void PowerMode::begin()
{
    using namespace Config::Pins;

    if (UsbChrgDetect != GpioDisabled)
    {
        configureInputPin(UsbChrgDetect, true);
    }

    if (UsbStdbyDetect != GpioDisabled)
    {
        configureInputPin(UsbStdbyDetect, true);
    }

    if (UsbPowerDetect != GpioDisabled)
    {
        configureInputPin(UsbPowerDetect, UsbPowerActiveLevel != HIGH);
    }
}

bool PowerMode::isUsbCableConnected()
{
    return isChargerUsbPresent() || isVbusPresent();
}
