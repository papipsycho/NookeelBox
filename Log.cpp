#include "Log.h"

#include "Storage.h"

namespace
{
void printLine(const char *category, const String &message)
{
    const unsigned long totalSeconds = millis() / 1000UL;
    const unsigned long hours = totalSeconds / 3600UL;
    const unsigned long minutes = (totalSeconds % 3600UL) / 60UL;
    const unsigned long seconds = totalSeconds % 60UL;

    Serial.printf("[%02lu:%02lu:%02lu] [%s] %s\n", hours, minutes, seconds, category, message.c_str());
}
} // namespace

void Log::write(Storage &storage, const char *category, const String &message)
{
    if (category == nullptr)
    {
        return;
    }

    printLine(category, message);

    if (storage.isBusy())
    {
        storage.deferLog(category, message);
        return;
    }

    if (!storage.isReady())
    {
        return;
    }

    if (!storage.appendLog(category, message))
    {
        Serial.println("[Log] WARNING: unable to save log entry to SD.");
    }
}
