#include "HardwareTest.h"

#include "AudioPlayer.h"
#include "BatteryMonitor.h"
#include "Log.h"
#include "Settings.h"
#include "Storage.h"
#include "config.h"

#include <AudioOutputI2S.h>
#include <SD.h>
#include <WiFi.h>

#include <math.h>

#include <cstring>

namespace
{
constexpr char HwTestFilePath[] = "/CONFIG/hwtest.tmp";
constexpr char HwTestConfigFilename[] = "hwtest.tmp";
constexpr char HwTestPayload[] = "nookeelbox-hwtest";
constexpr uint32_t Sw520InteractiveTimeoutMs = 8000;
constexpr uint32_t Sw520WebTimeoutMs = 5000;

String max98357PinHelp()
{
    String pins = "MAX98357A: DIN=GPIO";
    pins += Config::Pins::I2sData;
    pins += ", BCLK=GPIO";
    pins += Config::Pins::I2sBitClock;
    pins += ", LRC=GPIO";
    pins += Config::Pins::I2sWordSelect;
    pins += ", VIN=5V, GND=GND, speaker on SPK+/SPK- (3W 4ohm).";
    return pins;
}

const char *verdictLabel(const HardwareTestItem &item)
{
    if (item.skipped)
    {
        return "SKIP";
    }

    return item.passed ? "OK" : "FAIL";
}

void initItem(HardwareTestItem &item, const char *name)
{
    item.name = name;
    item.passed = false;
    item.skipped = false;
    item.detail = String();
}

void waitForSerial(uint32_t timeoutMs = 3000)
{
    const uint32_t deadline = millis() + timeoutMs;
    while (!Serial && millis() < deadline)
    {
        delay(10);
    }
    delay(200);
}
} // namespace

void HardwareTest::printHeader(const char *title)
{
    Serial.println();
    Serial.println("========================================");
    Serial.print("   NookeelBox - ");
    Serial.println(title);
    Serial.println("========================================");
    Serial.println();
}

void HardwareTest::printLine(const char *label, bool passed, const String &detail)
{
    Serial.print("  ");
    Serial.print(label);
    Serial.print(" ... ");
    Serial.println(passed ? "OK" : "FAIL");
    if (detail.length() > 0)
    {
        Serial.print("    ");
        Serial.println(detail);
    }
}

void HardwareTest::printFooter(int passedCount, int totalCount, bool interactive)
{
    Serial.println();
    Serial.println("----------------------------------------");
    Serial.print("RESULT: ");
    Serial.print(passedCount);
    Serial.print('/');
    Serial.print(totalCount);
    Serial.println(passedCount == totalCount ? " OK" : " - Check the wiring");
    Serial.println("========================================");
    Serial.println();
    if (interactive)
    {
        Serial.println("Wiring test finished. Starting NookeelBox...");
        Serial.println("You can release the tilt sensor now.");
        Serial.println();
    }
}

bool HardwareTest::testSdCardViaStorage(Storage &storage, String &detail)
{
    detail = String();

    if (!storage.isReady())
    {
        detail = "SD card not mounted. Check CS=10, MOSI=7, MISO=2, SCK=3, 3.3V, GND.";
        return false;
    }

    if (!storage.writeConfigFile(HwTestConfigFilename, HwTestPayload))
    {
        detail = "Unable to write to the SD card.";
        return false;
    }

    String readBack;
    if (!storage.readConfigFile(HwTestConfigFilename, readBack) || readBack != HwTestPayload)
    {
        storage.removeConfigFile(HwTestConfigFilename);
        detail = "Read content does not match written data.";
        return false;
    }

    storage.removeConfigFile(HwTestConfigFilename);

    if (!storage.isBusy())
    {
        storage.refreshMp3List();
    }

    const uint64_t cardSizeMb = SD.cardSize() / (1024ULL * 1024ULL);
    detail = "Read/write OK, ";
    detail += cardSizeMb;
    detail += " MB detected, ";
    detail += storage.count();
    detail += " MP3 file(s). SPI pins: CS=10, MOSI=7, MISO=2, SCK=3.";
    return true;
}

bool HardwareTest::testBattery(String &detail)
{
    detail = String();

    if (!BatteryMonitor::isAvailable())
    {
        detail = "Battery ADC not configured or reading invalid.";
        return false;
    }

    const uint32_t millivolts = BatteryMonitor::voltageMillivolts();
    const uint8_t percent = BatteryMonitor::percent();

    char voltageText[12];
    snprintf(
        voltageText,
        sizeof(voltageText),
        "%lu.%02lu",
        millivolts / 1000UL,
        (millivolts % 1000UL) / 10UL);

    detail = String(voltageText);
    detail += " V, ";
    detail += percent;
    detail += "%, state ";
    detail += BatteryMonitor::stateLabel();
    detail += ". Playback ";
    detail += BatteryMonitor::allowPlayback() ? "allowed" : "disabled";

    if (BatteryMonitor::state() == BatteryMonitor::BatteryState::Critical)
    {
        return false;
    }

    return BatteryMonitor::allowPlayback();
}

bool HardwareTest::testSw520(String &detail, uint32_t timeoutMs, bool promptUser)
{
    pinMode(Config::Pins::Sw520, INPUT_PULLUP);

    const uint8_t initialState = digitalRead(Config::Pins::Sw520);

    if (promptUser)
    {
        Serial.println();
        Serial.print("  >> Tilt the SW-520 sensor within ");
        Serial.print(timeoutMs / 1000);
        Serial.println(" seconds...");
        Serial.println();
    }

    const uint32_t deadline = millis() + timeoutMs;
    bool stateChanged = false;

    while (millis() < deadline)
    {
        if (digitalRead(Config::Pins::Sw520) != initialState)
        {
            stateChanged = true;
            break;
        }
        delay(20);
    }

    const uint8_t finalState = digitalRead(Config::Pins::Sw520);
    detail = "GPIO1: ";
    detail += initialState == HIGH ? "HIGH" : "LOW";
    detail += " -> ";
    detail += finalState == HIGH ? "HIGH" : "LOW";
    detail += ", pins DO=1, VCC=3.3V, GND.";

    if (!stateChanged)
    {
        detail += " No state change detected.";
        return false;
    }

    return true;
}

bool HardwareTest::testAudio(String &detail, float gain)
{
    AudioOutputI2S *output = new (std::nothrow) AudioOutputI2S();
    if (output == nullptr)
    {
        detail = "Insufficient memory for the audio test. ";
        detail += max98357PinHelp();
        return false;
    }

    if (!output->SetPinout(
            Config::Pins::I2sBitClock,
            Config::Pins::I2sWordSelect,
            Config::Pins::I2sData) ||
        !output->SetGain(gain))
    {
        delete output;
        detail = "Unable to configure I2S. ";
        detail += max98357PinHelp();
        return false;
    }

    constexpr int sampleRate = 22050;
    constexpr float frequency = 440.0F;
    constexpr int durationMs = 450;
    const int totalSamples = sampleRate * durationMs / 1000;
    int16_t samples[2];

    for (int index = 0; index < totalSamples; ++index)
    {
        const float timeSeconds = static_cast<float>(index) / static_cast<float>(sampleRate);
        const int16_t amplitude = static_cast<int16_t>(
            10000.0F * sinf(2.0F * static_cast<float>(M_PI) * frequency * timeSeconds));
        samples[0] = amplitude;
        samples[1] = amplitude;

        if (!output->ConsumeSample(samples))
        {
            delete output;
            detail = "Failed to send I2S data to the MAX98357A. ";
            detail += max98357PinHelp();
            return false;
        }

        if (index % 256 == 0)
        {
            yield();
        }
    }

    delete output;
    detail = "Beep sent over I2S. ";
    detail += max98357PinHelp();
    return true;
}

bool HardwareTest::testWifi(String &detail)
{
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP);

    constexpr char testSsid[] = "NookeelBox-TEST";
    if (!WiFi.softAP(testSsid, Config::DefaultWifiApPassword))
    {
        WiFi.mode(WIFI_OFF);
        detail = "Unable to create the Wi-Fi access point.";
        return false;
    }

    const IPAddress ip = WiFi.softAPIP();
    detail = "SSID ";
    detail += testSsid;
    detail += ", IP ";
    detail += ip.toString();
    detail += ". Temporary test network only.";

    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    return true;
}

bool HardwareTest::testWifiAp(String &detail, const String &ssid)
{
    detail = String();

    const wifi_mode_t mode = WiFi.getMode();
    if (mode != WIFI_AP && mode != WIFI_AP_STA)
    {
        detail = "Wi-Fi is not in access-point mode.";
        return false;
    }

    const IPAddress ip = WiFi.softAPIP();
    if (ip == IPAddress(0, 0, 0, 0))
    {
        detail = "Access point has no IP address.";
        return false;
    }

    detail = "SSID ";
    detail += ssid;
    detail += ", IP ";
    detail += ip.toString();
    detail += ", ";
    detail += WiFi.softAPgetStationNum();
    detail += " client(s) connected.";
    return true;
}

int HardwareTest::runWebDiagnostics(
    Storage &storage,
    Settings &settings,
    AudioPlayer &audio,
    HardwareTestItem items[HardwareTestItemCount])
{
    audio.stop();

    String detail;
    int passedCount = 0;

    items[0].name = "microSD card";
    items[0].passed = testSdCardViaStorage(storage, detail);
    items[0].skipped = false;
    items[0].detail = detail;
    if (items[0].passed)
    {
        ++passedCount;
    }

    items[1].name = "SW-520 sensor";
    items[1].passed = testSw520(detail, Sw520WebTimeoutMs, false);
    items[1].skipped = false;
    items[1].detail = detail;
    if (items[1].passed)
    {
        ++passedCount;
    }

    items[2].name = "I2S audio";
    items[2].passed = testAudio(detail, settings.audioGain());
    items[2].skipped = false;
    items[2].detail = detail;
    if (items[2].passed)
    {
        ++passedCount;
    }

    items[3].name = "Wi-Fi access point";
    items[3].passed = testWifiAp(detail, settings.wifiSsid());
    items[3].skipped = false;
    items[3].detail = detail;
    if (items[3].passed)
    {
        ++passedCount;
    }

    items[4].name = "Battery";
    items[4].passed = testBattery(detail);
    items[4].skipped = false;
    items[4].detail = detail;
    if (items[4].passed)
    {
        ++passedCount;
    }

    return passedCount;
}

int HardwareTest::collectBootItems(
    Storage &storage,
    Settings &settings,
    bool audioReady,
    HardwareTestItem items[HardwareTestItemCount])
{
    String detail;
    int passedCount = 0;

    initItem(items[0], "microSD card");
    items[0].passed = testSdCardViaStorage(storage, detail);
    items[0].detail = detail;
    if (items[0].passed)
    {
        ++passedCount;
    }

    pinMode(Config::Pins::Sw520, INPUT_PULLUP);
    const uint8_t sensorState = digitalRead(Config::Pins::Sw520);
    initItem(items[1], "SW-520 sensor");
    items[1].skipped = true;
    items[1].detail = "GPIO1 is ";
    items[1].detail += sensorState == HIGH ? "HIGH" : "LOW";
    items[1].detail += ". Wiring not verified here — hold tilt at boot or use Settings hardware test.";

    initItem(items[2], "I2S audio");
    if (!audioReady)
    {
        items[2].passed = false;
        items[2].detail = "Audio player failed to start. ";
        items[2].detail += max98357PinHelp();
    }
    else
    {
        items[2].skipped = true;
        items[2].detail = "I2S driver ready only. Amplifier wiring not verified — use Settings hardware test for beep.";
        items[2].detail += " ";
        items[2].detail += max98357PinHelp();
    }

    initItem(items[3], "Wi-Fi access point");
    items[3].passed = testWifiAp(detail, settings.wifiSsid());
    items[3].detail = detail;
    if (items[3].passed)
    {
        ++passedCount;
    }

    initItem(items[4], "Battery");
    items[4].passed = testBattery(detail);
    items[4].detail = detail;
    if (items[4].passed)
    {
        ++passedCount;
    }

    return passedCount;
}

void HardwareTest::logItemsToStorage(Storage &storage, const HardwareTestItem items[HardwareTestItemCount])
{
    for (int index = 0; index < HardwareTestItemCount; ++index)
    {
        Log::write(
            storage,
            "HardwareTest",
            String(items[index].name) + " ... " + HardwareTest::verdictLabel(items[index]));
        if (items[index].detail.length() > 0)
        {
            Log::write(storage, "HardwareTest", String("  ") + items[index].detail);
        }
    }
}

String HardwareTest::formatResultSummary(int passedCount, int skippedCount, int totalCount, uint32_t tick)
{
    const int verifiedCount = totalCount - skippedCount;
    String summary;
    if (tick > 0)
    {
        summary = "RESULT #";
        summary += tick;
        summary += ": ";
    }
    else
    {
        summary = "RESULT: ";
    }

    summary += passedCount;
    summary += "/";
    summary += verifiedCount;
    summary += " verified";

    if (skippedCount > 0)
    {
        summary += ", ";
        summary += skippedCount;
        summary += " skipped";
    }

    if (passedCount == verifiedCount && verifiedCount > 0)
    {
        summary += " OK";
    }
    else if (passedCount < verifiedCount)
    {
        summary += " - check the wiring";
    }

    return summary;
}

const char *HardwareTest::verdictLabel(const HardwareTestItem &item)
{
    return ::verdictLabel(item);
}

void HardwareTest::writeStartupReport(Storage &storage, Settings &settings, bool audioReady)
{
    HardwareTestItem items[HardwareTestItemCount];
    const int passedCount = collectBootItems(storage, settings, audioReady, items);
    int skippedCount = 0;
    for (int index = 0; index < HardwareTestItemCount; ++index)
    {
        if (items[index].skipped)
        {
            ++skippedCount;
        }
    }

    printHeader("Boot hardware check");
    for (int index = 0; index < HardwareTestItemCount; ++index)
    {
        printLine(items[index].name, items[index].skipped ? false : items[index].passed, items[index].detail);
    }
    logItemsToStorage(storage, items);
    printFooter(passedCount, HardwareTestItemCount - skippedCount, false);
    Log::write(storage, "HardwareTest", formatResultSummary(passedCount, skippedCount, HardwareTestItemCount));

    Serial.flush();
}

void HardwareTest::runInteractive(Storage &storage)
{
    waitForSerial();
    printHeader("Wiring test");

    int passedCount = 0;
    constexpr int totalCount = HardwareTestItemCount;
    String detail;
    bool passed = false;

    Serial.println("[1/5] microSD card");
    passed = testSdCardViaStorage(storage, detail);
    if (passed)
    {
        ++passedCount;
    }
    printLine("microSD card", passed, detail);
    Serial.println();

    Serial.println("[2/5] SW-520 sensor");
    passed = testSw520(detail, Sw520InteractiveTimeoutMs, true);
    if (passed)
    {
        ++passedCount;
    }
    printLine("SW-520 sensor", passed, detail);
    Serial.println();

    Serial.println("[3/5] MAX98357A audio (I2S)");
    passed = testAudio(detail, Config::AudioGain);
    if (passed)
    {
        ++passedCount;
    }
    printLine("I2S audio", passed, detail);
    Serial.println();

    Serial.println("[4/5] Wi-Fi");
    passed = testWifi(detail);
    if (passed)
    {
        ++passedCount;
    }
    printLine("Wi-Fi", passed, detail);
    Serial.println();

    Serial.println("[5/5] Battery");
    passed = testBattery(detail);
    if (passed)
    {
        ++passedCount;
    }
    printLine("Battery", passed, detail);

    printFooter(passedCount, totalCount, true);

    WiFi.mode(WIFI_OFF);
    WiFi.softAPdisconnect(true);
}
