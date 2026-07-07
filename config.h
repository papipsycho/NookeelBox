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
} // namespace Pins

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
