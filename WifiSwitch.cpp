#include "WifiSwitch.h"

#include "Log.h"
#include "Storage.h"
#include "WebInterface.h"
#include "config.h"

#include <WiFi.h>
#include <driver/gpio.h>

namespace
{
uint8_t rawState_ = LOW;
uint8_t stableState_ = LOW;
uint32_t lastRawChangeMs_ = 0;
uint32_t lastActivateAttemptMs_ = 0;
bool initialized_ = false;

bool switchRequestsWifi(uint8_t level)
{
    return level == Config::WifiSwitchEnableLevel;
}

void configureSwitchPin()
{
    // Libère U0TXD sur GPIO21, puis entrée avec pull-down :
    // ouvert = LOW (Wi-Fi OFF), relié à 3V3 = HIGH (Wi-Fi ON).
#if defined(ARDUINO_USB_CDC_ON_BOOT) && (ARDUINO_USB_CDC_ON_BOOT == 1)
    Serial0.end();
#endif
    gpio_reset_pin(static_cast<gpio_num_t>(Config::Pins::WifiSwitch));
    pinMode(Config::Pins::WifiSwitch, INPUT_PULLDOWN);
}

void activateWifi(WebInterface &web, Storage &storage)
{
    if (web.isActive())
    {
        Log::write(storage, "WiFi", "Already on");
        return;
    }

    if (!web.begin())
    {
        Log::write(storage, "WiFi", "Activation FAILED");
        return;
    }

    configureSwitchPin();

    Log::write(
        storage,
        "WiFi",
        String("Activation — http://") + WiFi.softAPIP().toString());
}

void deactivateWifi(WebInterface &web, Storage &storage)
{
    const bool wasRunning = web.isActive() || web.isSuspendedForPlayback();
    web.disable();
    WiFi.mode(WIFI_OFF);
    configureSwitchPin();

    if (wasRunning)
    {
        Log::write(storage, "WiFi", "Désactivation");
    }
    else
    {
        Log::write(storage, "WiFi", "Already off");
    }
}

void applyStableState(WebInterface &web, Storage &storage, uint8_t state)
{
    const bool wantWifi = switchRequestsWifi(state);
    Log::write(
        storage,
        "WiFi",
        String("Switch ") + (wantWifi ? "ON" : "OFF") +
            " (GPIO21 " + (state == HIGH ? "HIGH" : "LOW") + ")");

    if (!wantWifi)
    {
        deactivateWifi(web, storage);
        return;
    }

    if (web.isSuspendedForPlayback())
    {
        return;
    }

    activateWifi(web, storage);
}
} // namespace

void WifiSwitch::begin(Storage &storage)
{
    configureSwitchPin();

    rawState_ = digitalRead(Config::Pins::WifiSwitch);
    stableState_ = rawState_;
    lastRawChangeMs_ = millis();
    initialized_ = true;

    Log::write(
        storage,
        "WiFi",
        String("Switch ") + (switchRequestsWifi(stableState_) ? "ON" : "OFF") +
            " (GPIO21 " + (stableState_ == HIGH ? "HIGH" : "LOW") + ")");
}

void WifiSwitch::applyInitialState(WebInterface &web, Storage &storage)
{
    applyStableState(web, storage, stableState_);
}

void WifiSwitch::loop(WebInterface &web, Storage &storage)
{
    if (!initialized_)
    {
        return;
    }

    static uint32_t lastPinRefreshMs = 0;
    const uint32_t now = millis();
    if (now - lastPinRefreshMs >= 1000UL)
    {
        lastPinRefreshMs = now;
        configureSwitchPin();
    }

    const uint8_t currentState = digitalRead(Config::Pins::WifiSwitch);

    if (currentState != rawState_)
    {
        rawState_ = currentState;
        lastRawChangeMs_ = now;
        Log::write(
            storage,
            "WiFi",
            String("GPIO21 changed -> ") + (currentState == HIGH ? "HIGH" : "LOW"));
    }

    if (stableState_ != rawState_ && now - lastRawChangeMs_ >= Config::WifiSwitchDebounceMs)
    {
        stableState_ = rawState_;
        applyStableState(web, storage, stableState_);
    }

    if (switchRequestsWifi(stableState_) && !web.isSuspendedForPlayback())
    {
        if (!web.isActive())
        {
            if (now - lastActivateAttemptMs_ >= 5000UL)
            {
                lastActivateAttemptMs_ = now;
                activateWifi(web, storage);
            }
        }
        else
        {
            web.maintain();
        }
    }
}

bool WifiSwitch::isEnabled()
{
    return initialized_ && switchRequestsWifi(stableState_);
}
