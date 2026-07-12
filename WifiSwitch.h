#pragma once

#include <Arduino.h>

class Settings;
class WebInterface;

namespace WifiSwitch
{
void begin();

// Apply switch position once at boot (after settings are loaded).
void applyInitialState(WebInterface &web);

// Handle switch position changes only (debounced).
void loop(WebInterface &web);

// LOW = switch closed = Wi-Fi requested.
bool isEnabled();
} // namespace WifiSwitch
