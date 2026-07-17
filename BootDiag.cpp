#include "BootDiag.h"

#include "BatteryMonitor.h"
#include "CrashBreadcrumb.h"
#include "Log.h"
#include "Storage.h"

#include <esp_system.h>

namespace
{
bool isAbnormalReset(esp_reset_reason_t reason)
{
    switch (reason)
    {
    case ESP_RST_PANIC:
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
    case ESP_RST_BROWNOUT:
        return true;
    default:
        return false;
    }
}

const char *labelForReason(esp_reset_reason_t reason)
{
    switch (reason)
    {
    case ESP_RST_POWERON:
        return "power-on";
    case ESP_RST_EXT:
        return "external reset pin";
    case ESP_RST_SW:
        return "software reset";
    case ESP_RST_PANIC:
        return "panic/crash";
    case ESP_RST_INT_WDT:
        return "interrupt watchdog";
    case ESP_RST_TASK_WDT:
        return "task watchdog";
    case ESP_RST_WDT:
        return "other watchdog";
    case ESP_RST_DEEPSLEEP:
        return "deep sleep wake";
    case ESP_RST_BROWNOUT:
        return "brownout (low power)";
    case ESP_RST_SDIO:
        return "SDIO reset";
    default:
        return "unknown";
    }
}
} // namespace

const char *BootDiag::resetReasonLabel()
{
    return labelForReason(esp_reset_reason());
}

void BootDiag::logResetReason(Storage &storage)
{
    const esp_reset_reason_t reason = esp_reset_reason();
    const String message =
        String("Boot after ") + labelForReason(reason) + " (code " + static_cast<int>(reason) + ").";

    Serial.printf("[NookeelBox] %s\n", message.c_str());

    if (storage.isReady())
    {
        Log::write(storage, "NookeelBox", message);

        if (isAbnormalReset(reason) && CrashBreadcrumb::hasPreviousSnapshot())
        {
            Log::write(
                storage,
                "NookeelBox",
                String("Last activity before reset: ") + CrashBreadcrumb::formatPreviousSnapshot());
        }

        if (reason == ESP_RST_BROWNOUT && BatteryMonitor::isAvailable())
        {
            Log::write(
                storage,
                "BootDiag",
                String("Brownout reset — battery at boot: ") +
                    BatteryMonitor::voltageMillivolts() + " mV (" +
                    BatteryMonitor::percent() + "%, " + BatteryMonitor::stateLabel() + ").");
        }
    }

    if (reason == ESP_RST_POWERON)
    {
        CrashBreadcrumb::setPhase("power-on");
    }

    CrashBreadcrumb::beginBoot();
}
