#include "HardwareTest.h"

#include "config.h"

#include <AudioOutputI2S.h>
#include <SD.h>
#include <SPI.h>
#include <WiFi.h>

#include <math.h>

#include <cstring>

namespace
{
constexpr char HwTestFilePath[] = "/CONFIG/hwtest.tmp";
constexpr uint32_t Sw520TestTimeoutMs = 8000;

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

void HardwareTest::printHeader()
{
  Serial.println();
  Serial.println("========================================");
  Serial.println("   NookeelBox - Wiring test");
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

void HardwareTest::printFooter(int passedCount, int totalCount)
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
  Serial.println("Restart without tilting the sensor to launch NookeelBox.");
  Serial.println();
}

bool HardwareTest::testSdCard(String &detail)
{
  detail = String();

  SPIClass spi(FSPI);
  spi.begin(
      Config::Pins::SdClock,
      Config::Pins::SdMiso,
      Config::Pins::SdMosi,
      Config::Pins::SdCs);

  if (!SD.begin(Config::Pins::SdCs, spi, Config::SdSpiFrequency))
  {
    detail = "SD card not found. Check CS=10, MOSI=7, MISO=2, SCK=3, 3.3V, GND.";
    return false;
  }

  if (!SD.exists(Config::Directories::Config))
  {
    if (!SD.mkdir(Config::Directories::Config))
    {
      detail = "Unable to create /CONFIG on the SD card.";
      return false;
    }
  }

  File testFile = SD.open(HwTestFilePath, FILE_WRITE);
  if (!testFile)
  {
    detail = "Unable to write to the SD card.";
    return false;
  }

  static const char testPayload[] = "nookeelbox-hwtest";
  if (testFile.write(reinterpret_cast<const uint8_t *>(testPayload), sizeof(testPayload) - 1) !=
      sizeof(testPayload) - 1)
  {
    testFile.close();
    SD.remove(HwTestFilePath);
    detail = "SD card write error.";
    return false;
  }

  testFile.flush();
  testFile.close();

  testFile = SD.open(HwTestFilePath, FILE_READ);
  if (!testFile)
  {
    SD.remove(HwTestFilePath);
    detail = "Unable to read back after write.";
    return false;
  }

  char buffer[24] = {};
  const size_t bytesRead = testFile.readBytes(buffer, sizeof(testPayload) - 1);
  testFile.close();
  SD.remove(HwTestFilePath);

  if (bytesRead != sizeof(testPayload) - 1 || strcmp(buffer, testPayload) != 0)
  {
    detail = "Read content does not match written data.";
    return false;
  }

  const uint64_t cardSizeMb = SD.cardSize() / (1024ULL * 1024ULL);
  detail = "Read/write OK, ";
  detail += cardSizeMb;
  detail += " MB detected. SPI pins: CS=10, MOSI=7, MISO=2, SCK=3.";
  return true;
}

bool HardwareTest::testSw520(String &detail)
{
  pinMode(Config::Pins::Sw520, INPUT_PULLUP);

  const uint8_t initialState = digitalRead(Config::Pins::Sw520);

  Serial.println();
  Serial.println("  >> Tilt the SW-520 sensor within 8 seconds...");
  Serial.println();

  const uint32_t deadline = millis() + Sw520TestTimeoutMs;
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

bool HardwareTest::testAudio(String &detail)
{
  AudioOutputI2S *output = new (std::nothrow) AudioOutputI2S();
  if (output == nullptr)
  {
    detail = "Insufficient memory for the audio test.";
    return false;
  }

  if (!output->SetPinout(
          Config::Pins::I2sBitClock,
          Config::Pins::I2sWordSelect,
          Config::Pins::I2sData) ||
      !output->SetGain(Config::AudioGain))
  {
    delete output;
    detail = "Unable to configure I2S. Check BCLK=5, LRC=6, DIN=4.";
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
      detail = "Failed to send I2S data to the MAX98357A.";
      return false;
    }

    if (index % 256 == 0)
    {
      yield();
    }
  }

  delete output;
  detail = "Beep sent over I2S. Do you hear a sound? Pins BCLK=5, LRC=6, DIN=4, VIN=5V.";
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
  detail += ". The test Wi-Fi network stops after this diagnostic.";

  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  return true;
}

void HardwareTest::runInteractive()
{
  waitForSerial();
  printHeader();

  int passedCount = 0;
  constexpr int totalCount = 4;
  String detail;
  bool passed = false;

  Serial.println("[1/4] microSD card");
  passed = testSdCard(detail);
  if (passed)
  {
    ++passedCount;
  }
  printLine("microSD card", passed, detail);
  Serial.println();

  Serial.println("[2/4] SW-520 sensor");
  passed = testSw520(detail);
  if (passed)
  {
    ++passedCount;
  }
  printLine("SW-520 sensor", passed, detail);
  Serial.println();

  Serial.println("[3/4] MAX98357A audio (I2S)");
  passed = testAudio(detail);
  if (passed)
  {
    ++passedCount;
  }
  printLine("I2S audio", passed, detail);
  Serial.println();

  Serial.println("[4/4] Wi-Fi");
  passed = testWifi(detail);
  if (passed)
  {
    ++passedCount;
  }
  printLine("Wi-Fi", passed, detail);

  printFooter(passedCount, totalCount);

  while (true)
  {
    delay(1000);
  }
}
