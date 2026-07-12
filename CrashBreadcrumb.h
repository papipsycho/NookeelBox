#pragma once

#include <Arduino.h>

namespace CrashBreadcrumb
{
void beginBoot();
void setPhase(const char *phase);
void setPhase(const String &phase);
bool hasPreviousSnapshot();
String formatPreviousSnapshot();
} // namespace CrashBreadcrumb
