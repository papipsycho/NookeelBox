#include "PowerMode.h"

#include "config.h"

#if __has_include(<driver/usb_serial_jtag.h>)
#include <driver/usb_serial_jtag.h>
#define POWERMODE_HAS_USB_SERIAL_JTAG 1
#endif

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

// Détection matérielle de la présence du câble USB via le contrôleur USB-Serial/JTAG
// intégré (ESP32-C3/C6/S3/H2). Fonctionne sans aucun GPIO ni pont diviseur dédié :
// renvoie vrai dès que le câble est branché, même sans moniteur série ouvert.
bool isUsbSerialJtagPresent()
{
#ifdef POWERMODE_HAS_USB_SERIAL_JTAG
    return usb_serial_jtag_is_connected();
#else
    return false;
#endif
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
    return isChargerUsbPresent() || isVbusPresent() || isUsbSerialJtagPresent();
}

bool PowerMode::isSerialMonitorOpen()
{
    // Sur ESP32-C3 (USB CDC), operator bool / isConnected peut rester vrai tant
    // que le câble USB est branché. On exige câble + CDC "connected", et on
    // évite de traiter le simple branchement USB comme un Serial Monitor.
#if defined(ARDUINO_USB_CDC_ON_BOOT) && (ARDUINO_USB_CDC_ON_BOOT == 1) && defined(HWCDC_SERIAL_IS_DEFINED)
    if (!HWCDCSerial.isPlugged())
    {
        return false;
    }

    // isConnected = terminal réellement ouvert (plus strict que le câble seul).
    return HWCDCSerial.isConnected();
#else
    return static_cast<bool>(Serial);
#endif
}
