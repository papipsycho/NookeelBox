#pragma once

#include "config.h"

#include <Arduino.h>

class Settings;
class Storage;

// Detects a rapid triple-press on the BOOT button to restore Wi-Fi defaults.
class BootReset
{
public:
    BootReset(Storage &storage, Settings &settings);

    void begin();
    void loop();

    BootReset(const BootReset &) = delete;
    BootReset &operator=(const BootReset &) = delete;

private:
    void handleFactoryReset();

    Storage &storage_;
    Settings &settings_;

    uint8_t rawState_ = HIGH;
    uint8_t stableState_ = HIGH;
    uint32_t lastRawChangeMs_ = 0;
    uint8_t clickCount_ = 0;
    uint32_t lastClickMs_ = 0;
    bool initialized_ = false;
};
