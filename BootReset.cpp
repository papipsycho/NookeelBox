#include "BootReset.h"

#include "Log.h"
#include "Settings.h"
#include "Storage.h"
#include "config.h"

BootReset::BootReset(Storage &storage, Settings &settings)
    : storage_(storage), settings_(settings)
{
}

void BootReset::begin()
{
    pinMode(Config::Pins::Boot, INPUT_PULLUP);

    rawState_ = digitalRead(Config::Pins::Boot);
    stableState_ = rawState_;
    lastRawChangeMs_ = millis();
    initialized_ = true;

    Log::write(
        storage_,
        "Boot",
        String("Factory reset ready: press BOOT ") +
            Config::BootFactoryResetClicks +
            " times quickly to restore Wi-Fi defaults.");
}

void BootReset::loop()
{
    if (!initialized_)
    {
        return;
    }

    const uint8_t currentState = digitalRead(Config::Pins::Boot);
    const uint32_t now = millis();

    if (currentState != rawState_)
    {
        rawState_ = currentState;
        lastRawChangeMs_ = now;
    }

    if (stableState_ == rawState_ || now - lastRawChangeMs_ < Config::BootDebounceMs)
    {
        return;
    }

    const uint8_t previousState = stableState_;
    stableState_ = rawState_;

    if (stableState_ != Config::BootActiveLevel || previousState == Config::BootActiveLevel)
    {
        return;
    }

    if (clickCount_ > 0 && now - lastClickMs_ > Config::BootClickWindowMs)
    {
        clickCount_ = 0;
    }

    clickCount_++;
    lastClickMs_ = now;

    if (clickCount_ < Config::BootFactoryResetClicks)
    {
        return;
    }

    clickCount_ = 0;
    handleFactoryReset();
}

void BootReset::handleFactoryReset()
{
    Log::write(storage_, "Boot", "BOOT triple-press detected: restoring Wi-Fi defaults.");

    if (!settings_.resetWifiToDefaults())
    {
        Log::write(storage_, "Boot", "ERROR: factory Wi-Fi reset failed.");
        return;
    }

    Log::write(storage_, "Boot", "Restarting to apply default Wi-Fi credentials...");
    delay(250);
    ESP.restart();
}
