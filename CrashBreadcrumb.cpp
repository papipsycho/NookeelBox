#include "CrashBreadcrumb.h"

namespace
{
constexpr uint32_t Magic = 0xB00C0001UL;

struct RTC_DATA_ATTR Snapshot
{
    uint32_t magic = 0;
    uint32_t uptimeMs = 0;
    uint32_t freeHeap = 0;
    char phase[64] = {};
};

Snapshot snapshot_;

void writeSnapshot(const char *phase)
{
    snapshot_.magic = Magic;
    snapshot_.uptimeMs = millis();
    snapshot_.freeHeap = ESP.getFreeHeap();

    if (phase == nullptr)
    {
        snapshot_.phase[0] = '\0';
        return;
    }

    strncpy(snapshot_.phase, phase, sizeof(snapshot_.phase) - 1);
    snapshot_.phase[sizeof(snapshot_.phase) - 1] = '\0';
}
} // namespace

void CrashBreadcrumb::beginBoot()
{
    writeSnapshot("boot");
}

void CrashBreadcrumb::setPhase(const char *phase)
{
    writeSnapshot(phase);
}

void CrashBreadcrumb::setPhase(const String &phase)
{
    writeSnapshot(phase.c_str());
}

bool CrashBreadcrumb::hasPreviousSnapshot()
{
    return snapshot_.magic == Magic && snapshot_.phase[0] != '\0';
}

String CrashBreadcrumb::formatPreviousSnapshot()
{
    if (!hasPreviousSnapshot())
    {
        return String();
    }

    const uint32_t totalSeconds = snapshot_.uptimeMs / 1000UL;
    const uint32_t hours = totalSeconds / 3600UL;
    const uint32_t minutes = (totalSeconds % 3600UL) / 60UL;
    const uint32_t seconds = totalSeconds % 60UL;

    char uptime[16];
    snprintf(uptime, sizeof(uptime), "%02lu:%02lu:%02lu", hours, minutes, seconds);

    String message = snapshot_.phase;
    message += " @ ";
    message += uptime;
    message += ", heap ";
    message += snapshot_.freeHeap;
    message += " B";
    return message;
}
