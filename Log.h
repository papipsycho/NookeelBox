#pragma once

#include <Arduino.h>

class Storage;

namespace Log
{
void write(Storage &storage, const char *category, const String &message);
} // namespace Log
