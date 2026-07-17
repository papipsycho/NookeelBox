#pragma once

#include <Arduino.h>

class Storage;
class WebInterface;

namespace WifiSwitch
{
void begin(Storage &storage);

// Apply switch position once at boot (after settings are loaded).
void applyInitialState(WebInterface &web, Storage &storage);

// Handle switch position changes only (debounced).
void loop(WebInterface &web, Storage &storage);

// LOW = open = Wi-Fi off; HIGH (to 3V3) = Wi-Fi on.
bool isEnabled();
} // namespace WifiSwitch
