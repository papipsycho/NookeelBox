#pragma once

#include <Arduino.h>

// This file intentionally contains project constants only.
namespace Config
{
namespace Pins
{
constexpr uint8_t SdCs = 10;
constexpr uint8_t SdMosi = 7;
constexpr uint8_t SdMiso = 2;
constexpr uint8_t SdClock = 3;

constexpr uint8_t I2sData = 4;
constexpr uint8_t I2sBitClock = 5;
constexpr uint8_t I2sWordSelect = 6;

constexpr uint8_t Sw520 = 1;
constexpr uint8_t Boot = 9;
constexpr uint8_t StatusLed = 8;
// GPIO20 -> 1 kΩ -> LED anode, cathode -> GND.
constexpr uint8_t BatteryLowLed = 20;
// SS12D00 center pin; INPUT_PULLUP — LOW = closed = Wi-Fi on.
constexpr uint8_t WifiSwitch = 21;

constexpr uint8_t GpioDisabled = 255;

// Preferred: TP4056 charger IC on the LiPo board (no VBUS divider needed).
// CHRG is LOW while USB is charging; STDBY is LOW when full but still on USB.
// Wire one or both open-drain pins to a free GPIO (internal pull-up is enough).
constexpr uint8_t UsbChrgDetect = GpioDisabled;
constexpr uint8_t UsbStdbyDetect = GpioDisabled;

// LiPo voltage via 100k/100k divider: BAT+ -> 100k -> GPIO -> 100k -> GND.
constexpr uint8_t BatteryAdc = 0;
constexpr float BatteryDividerRatio = 2.0F;
constexpr uint32_t BatteryVoltageMinMv = 3000;
constexpr uint32_t BatteryVoltageMaxMv = 4200;
constexpr uint8_t BatteryAdcSampleCount = 8;

// Alternate: VBUS/5V via a 100k/100k divider when no TP4056 signal is available.
constexpr uint8_t UsbPowerDetect = GpioDisabled;
constexpr uint8_t UsbPowerActiveLevel = HIGH;
} // namespace Pins

constexpr uint8_t StatusLedActiveLevel = LOW;
constexpr uint8_t WifiSwitchEnableLevel = LOW;
constexpr uint32_t WifiSwitchDebounceMs = 50;
constexpr uint8_t BatteryLowWarnPercent = 20;
constexpr uint8_t BatteryLowCriticalPercent = 10;
constexpr uint32_t BatteryLowBlinkHalfPeriodMs = 500;
constexpr uint32_t BatteryLowSampleIntervalMs = 2000;

// Temporary: log battery runtime to SD every minute. Set false when test is done.
constexpr bool BatteryRunTestLogEnabled = true;
constexpr uint32_t BatteryRunTestLogIntervalMs = 60000UL;

// Temporary: log hardware test results to SD every minute. Set false when done.
constexpr bool HardwareTestLogEnabled = true;
constexpr uint32_t HardwareTestLogIntervalMs = 60000UL;

// Pause Wi-Fi during tilt-triggered MP3 playback (saves power, avoids brownout/crash).
constexpr bool SuspendWifiDuringTiltPlayback = true;

namespace Directories
{
constexpr char Mp3[] = "/MP3";
constexpr char Config[] = "/CONFIG";
constexpr char Log[] = "/LOG";
} // namespace Directories

constexpr uint32_t SerialBaudRate = 115200;
constexpr uint32_t SdSpiFrequency = 4000000;
constexpr float AudioGain = 1.0F;
constexpr float DefaultAudioGain = 1.0F;
constexpr float AudioGainMin = 0.0F;
constexpr float AudioGainMax = 2.0F;
constexpr uint8_t Sw520ActiveLevel = LOW;
constexpr uint32_t Sw520DebounceMs = 80;
constexpr uint8_t BootActiveLevel = LOW;
constexpr uint32_t BootDebounceMs = 50;
constexpr uint32_t BootClickWindowMs = 700;
constexpr uint8_t BootFactoryResetClicks = 3;

constexpr char DefaultWifiApSsid[] = "NookeelBox";
constexpr char DefaultWifiApPassword[] = "meuhmeuh";
constexpr char WifiConfigFilename[] = "wifi.cfg";
constexpr char AudioConfigFilename[] = "audio.cfg";
constexpr char LogoFilename[] = "logo.png";
constexpr char LogFilename[] = "nookeelbox.log";
constexpr size_t MaxLogoFileSize = 16384;
constexpr size_t MaxLogFileSize = 8192;
constexpr size_t MaxLogDisplaySize = 4096;
constexpr uint16_t WebServerPort = 80;
constexpr uint32_t WebClientUploadTimeoutMs = 120000;
constexpr size_t UploadWriteChunkSize = 512;
constexpr uint8_t UploadLoopBurstCount = 24;
constexpr size_t WifiSsidMaxLength = 32;
constexpr size_t WifiPasswordMinLength = 8;
constexpr size_t WifiPasswordMaxLength = 63;
constexpr size_t MaxMp3FilenameLength = 120;
constexpr size_t MaxUploadBatchSize = 50;
constexpr size_t MaxConfigFilenameLength = 64;
constexpr size_t MaxConfigFileSize = 512;
} // namespace Config
