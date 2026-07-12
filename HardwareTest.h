#pragma once

#include <Arduino.h>

class AudioPlayer;
class Settings;
class Storage;

struct HardwareTestItem
{
    const char *name;
    bool passed;
    bool skipped;
    String detail;
};

constexpr int HardwareTestItemCount = 4;

class HardwareTest
{
public:
    // Full wiring check for assembly. Requires Storage to be mounted first.
    static void runInteractive(Storage &storage);

    // Runs diagnostics without disrupting the active access point.
    static int runWebDiagnostics(
        Storage &storage,
        Settings &settings,
        AudioPlayer &audio,
        HardwareTestItem items[HardwareTestItemCount]);

    // Prints boot diagnostics to Serial and saves them to the SD log.
    static void writeStartupReport(Storage &storage, Settings &settings, bool audioReady);

    // Quick non-interactive check for periodic logging (no beep, no tilt wait).
    static void writePeriodicReport(
        Storage &storage,
        Settings &settings,
        bool audioReady,
        uint32_t tick);

    static const char *verdictLabel(const HardwareTestItem &item);

private:
    static int collectBootItems(
        Storage &storage,
        Settings &settings,
        bool audioReady,
        HardwareTestItem items[HardwareTestItemCount]);
    static int collectPeriodicItems(
        Storage &storage,
        Settings &settings,
        bool audioReady,
        HardwareTestItem items[HardwareTestItemCount]);
    static void logItemsToStorage(Storage &storage, const HardwareTestItem items[HardwareTestItemCount]);
    static String formatResultSummary(int passedCount, int skippedCount, int totalCount, uint32_t tick = 0);
    static bool testSdCardViaStorage(Storage &storage, String &detail);
    static bool testSw520(String &detail, uint32_t timeoutMs, bool promptUser);
    static bool testAudio(String &detail, float gain);
    static bool testWifi(String &detail);
    static bool testWifiAp(String &detail, const String &ssid);
    static void printLine(const char *label, bool passed, const String &detail);
    static void printHeader(const char *title);
    static void printFooter(int passedCount, int totalCount, bool interactive);
};
