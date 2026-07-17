#include "BatteryRunTest.h"

#include "BatteryMonitor.h"
#include "CrashBreadcrumb.h"
#include "Log.h"
#include "Storage.h"
#include "config.h"

namespace
{
uint32_t lastLogMs_ = 0;
uint32_t tickCount_ = 0;

String formatUptime(uint32_t totalSeconds)
{
    const uint32_t hours = totalSeconds / 3600UL;
    const uint32_t minutes = (totalSeconds % 3600UL) / 60UL;
    const uint32_t seconds = totalSeconds % 60UL;

    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%02lu:%02lu:%02lu", hours, minutes, seconds);
    return String(buffer);
}
} // namespace

void BatteryRunTest::begin(Storage &storage)
{
    if (!Config::BatteryRunTestLogEnabled)
    {
        return;
    }

    lastLogMs_ = millis();
    tickCount_ = 0;

    Log::write(
        storage,
        "BatteryTest",
        String("Runtime test started — logging every ") +
            (Config::BatteryRunTestLogIntervalMs / 1000UL) +
            " s until power loss.");
}

void BatteryRunTest::loop(Storage &storage, bool wifiActive)
{
    if (!Config::BatteryRunTestLogEnabled)
    {
        return;
    }

    const uint32_t now = millis();
    if (now - lastLogMs_ < Config::BatteryRunTestLogIntervalMs)
    {
        return;
    }

    lastLogMs_ = now;
    ++tickCount_;

    const uint32_t uptimeSeconds = now / 1000UL;
    String message = "tick ";
    message += tickCount_;
    message += " — uptime ";
    message += formatUptime(uptimeSeconds);
    message += ", heap ";
    message += ESP.getFreeHeap();
    message += " B, Wi-Fi ";
    message += wifiActive ? "on" : "off";

    if (BatteryMonitor::isAvailable())
    {
        message += ", battery ";
        message += BatteryMonitor::percent();
        message += "% (";
        const uint32_t voltageMv = BatteryMonitor::voltageMillivolts();
        message += voltageMv / 1000UL;
        message += ".";
        message += (voltageMv % 1000UL) / 10UL;
        message += " V, ";
        message += BatteryMonitor::stateLabel();
        message += ")";
    }

    CrashBreadcrumb::setPhase("battery-test");
    Log::write(storage, "BatteryTest", message);
}
