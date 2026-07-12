#include "HardwareTestSchedule.h"

#include "AudioPlayer.h"
#include "CrashBreadcrumb.h"
#include "HardwareTest.h"
#include "Log.h"
#include "SerialSync.h"
#include "Settings.h"
#include "Storage.h"
#include "config.h"

namespace
{
uint32_t lastRunMs_ = 0;
uint32_t tickCount_ = 0;
} // namespace

void HardwareTestSchedule::begin(Storage &storage)
{
    if (!Config::HardwareTestLogEnabled)
    {
        return;
    }

    lastRunMs_ = millis();
    tickCount_ = 0;

    Log::write(
        storage,
        "HardwareTest",
        String("Periodic hardware test started — every ") +
            (Config::HardwareTestLogIntervalMs / 1000UL) +
            " s.");
}

void HardwareTestSchedule::loop(
    Storage &storage,
    Settings &settings,
    AudioPlayer &audio,
    SerialSync &serialSync,
    bool audioReady)
{
    if (!Config::HardwareTestLogEnabled)
    {
        return;
    }

    if (!storage.isReady() || storage.isBusy() || audio.isPlaying() || serialSync.isBusy())
    {
        return;
    }

    const uint32_t now = millis();
    if (now - lastRunMs_ < Config::HardwareTestLogIntervalMs)
    {
        return;
    }

    lastRunMs_ = now;
    ++tickCount_;

    CrashBreadcrumb::setPhase("hwtest-periodic");
    HardwareTest::writePeriodicReport(storage, settings, audioReady, tickCount_);
    CrashBreadcrumb::setPhase("idle");
}
