#include "WifiSwitch.h"

#include "WebInterface.h"
#include "config.h"

#include <WiFi.h>

namespace
{
uint8_t rawState_ = HIGH;
uint8_t stableState_ = HIGH;
uint32_t lastRawChangeMs_ = 0;
bool initialized_ = false;

bool switchRequestsWifi(uint8_t level)
{
    return level == Config::WifiSwitchEnableLevel;
}

void activateWifi(WebInterface &web)
{
    if (web.isActive())
    {
        return;
    }

    if (!web.begin())
    {
        return;
    }

    Serial.println("[WiFi] Activation");
    Serial.println(WiFi.softAPIP());
}

void deactivateWifi(WebInterface &web)
{
    const bool wasRunning = web.isActive() || web.isSuspendedForPlayback();
    web.disable();
    WiFi.mode(WIFI_OFF);

    if (wasRunning)
    {
        Serial.println("[WiFi] Désactivation");
    }
}

void applyStableState(WebInterface &web, uint8_t state)
{
    if (!switchRequestsWifi(state))
    {
        deactivateWifi(web);
        return;
    }

    if (web.isSuspendedForPlayback())
    {
        return;
    }

    activateWifi(web);
}
} // namespace

void WifiSwitch::begin()
{
    pinMode(Config::Pins::WifiSwitch, INPUT_PULLUP);

    rawState_ = digitalRead(Config::Pins::WifiSwitch);
    stableState_ = rawState_;
    lastRawChangeMs_ = millis();
    initialized_ = true;
}

void WifiSwitch::applyInitialState(WebInterface &web)
{
    applyStableState(web, stableState_);
}

void WifiSwitch::loop(WebInterface &web)
{
    if (!initialized_)
    {
        return;
    }

    const uint8_t currentState = digitalRead(Config::Pins::WifiSwitch);
    const uint32_t now = millis();

    if (currentState != rawState_)
    {
        rawState_ = currentState;
        lastRawChangeMs_ = now;
    }

    if (stableState_ == rawState_ || now - lastRawChangeMs_ < Config::WifiSwitchDebounceMs)
    {
        return;
    }

    stableState_ = rawState_;
    applyStableState(web, stableState_);
}

bool WifiSwitch::isEnabled()
{
    return initialized_ && switchRequestsWifi(stableState_);
}
