#pragma once

#include <Arduino.h>

class Storage;

namespace BootDiag
{
const char *resetReasonLabel();
void logResetReason(Storage &storage);
} // namespace BootDiag
