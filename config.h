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
// SS12D00 center pin; INPUT_PULLDOWN — HIGH (to 3V3) = Wi-Fi on.
// GPIO21 cannot reliably sense GND on ESP32-C3 (UART0 TX conflict); use 3V3.
constexpr uint8_t WifiSwitch = 21;

constexpr uint8_t GpioDisabled = 255;

// Preferred: TP4056 charger IC on the LiPo board (no VBUS divider needed).
// CHRG is LOW while USB is charging; STDBY is LOW when full but still on USB.
// Wire one or both open-drain pins to a free GPIO (internal pull-up is enough).
constexpr uint8_t UsbChrgDetect = GpioDisabled;
constexpr uint8_t UsbStdbyDetect = GpioDisabled;

// Alternate: VBUS/5V via a 100k/100k divider when no TP4056 signal is available.
constexpr uint8_t UsbPowerDetect = GpioDisabled;
constexpr uint8_t UsbPowerActiveLevel = HIGH;
} // namespace Pins

constexpr uint8_t GpioDisabled = 255;

// --- Mesure batterie LiPo (pont diviseur 100 kΩ / 100 kΩ sur GPIO0 par défaut) ---
constexpr uint8_t BatteryAdcPin = 0;
// Facteur du pont : V_cellule = V_gpio × ratio (2.0 pour diviseur 100k/100k).
constexpr float BatteryDividerRatio = 2.0F;
// Calibration : mesurer V_cellule au multimètre au repos, diviser par la valeur lue ici.
constexpr float BatteryCalibration = 1.0F;
constexpr uint8_t BatteryAdcSampleCount = 10;
// Lissage : poids (%) du nouvel échantillon dans la moyenne glissante (EMA).
// Plus la valeur est basse, plus l'affichage est stable (mais réagit lentement).
constexpr uint8_t BatteryEmaWeightPercent = 15;
// Zone morte : le % affiché ne change que si le nouveau % s'en écarte d'au moins ça.
constexpr uint8_t BatteryPercentDeadband = 2;
// Délai après fin MP3 avant nouvelle mesure au repos (remontée du rail).
constexpr uint32_t BatterySettleAfterPlaybackMs = 400;
// R_interne estimée (mΩ) pour compensation sous charge si besoin.
constexpr uint32_t BatteryInternalResistanceMohm = 200;
constexpr uint32_t BatteryPlaybackCurrentMa = 500;
// Seuil lecture MP3 (avec hystérésis BatteryHysteresisMv pour réautoriser).
constexpr uint32_t BatteryLowPlaybackMv = 3600;
constexpr uint32_t BatteryCriticalMv = 3450;
// En dessous de ce seuil, la mesure est jugée aberrante (pont non câblé, GPIO
// flottant…) et NE déclenche jamais d'arrêt : une LiPo qui alimente réellement
// la carte ne descend pas si bas. Évite les deep sleep intempestifs.
constexpr uint32_t BatterySensorFaultMv = 2500;
// Nombre de lectures critiques consécutives requises avant l'arrêt (anti-rebond).
constexpr uint8_t BatteryCriticalConfirmCount = 5;
constexpr uint32_t BatteryHysteresisMv = 100;
constexpr uint32_t BatteryLogIntervalMs = 60000UL;

constexpr uint8_t StatusLedActiveLevel = LOW;
constexpr uint8_t WifiSwitchEnableLevel = HIGH;
constexpr uint8_t WifiSwitchDebounceMs = 50;
// LED GPIO20 — allumée fixe quand la boîte est prête (tilt → son).
// ≥ BatteryFullLedPercent : clignotement rapide (pleine)
// ≤ BatteryLowLedPercent : clignotement lent (faible)
// Sinon (prête) : fixe. Éteinte tant que pas prête.
constexpr uint8_t BatteryLowLedPercent = 21;
constexpr uint8_t BatteryFullLedPercent = 100;
constexpr uint32_t BatteryLowBlinkSlowHalfMs = 500;
constexpr uint32_t BatteryLowBlinkFastHalfMs = 100;
constexpr uint32_t BatteryLowSampleIntervalMs = 2000;
// Si Wi-Fi ON : double clignotement toutes les 30 s (par-dessus le mode batterie).
constexpr uint32_t BatteryWifiHintIntervalMs = 30000UL;
constexpr uint32_t BatteryWifiHintBlinkHalfMs = 80;
constexpr uint8_t BatteryWifiHintBlinkCount = 2;

// Disabled: battery runtime tick log (was used for endurance debug).
constexpr bool BatteryRunTestLogEnabled = false;
constexpr uint32_t BatteryRunTestLogIntervalMs = 60000UL;

// Pause Wi-Fi during tilt-triggered MP3 playback (saves power, avoids brownout/crash).
constexpr bool SuspendWifiDuringTiltPlayback = false;

constexpr uint8_t WifiApChannel = 1;
constexpr uint8_t WifiApMaxConnections = 4;
constexpr uint32_t WifiApReadyTimeoutMs = 3000;
constexpr uint32_t WifiHealthCheckIntervalMs = 3000;

namespace Directories
{
constexpr char Mp3[] = "/MP3";
constexpr char Config[] = "/CONFIG";
constexpr char Log[] = "/LOG";
} // namespace Directories

constexpr uint32_t SerialBaudRate = 115200;
// Fast boot by default. Short probe only — do not wait seconds on every USB plug.
constexpr uint32_t SerialMonitorFastProbeMs = 200UL;
constexpr uint32_t SerialMonitorUsbWaitMs = 400UL;
constexpr uint32_t SdSpiFrequency = 1000000;
// Indexation MP3 non bloquante : premier lot au boot, reste en loop().
constexpr uint8_t Mp3ScanBootChunk = 6;
constexpr uint8_t Mp3ScanLoopChunk = 4;
constexpr float AudioGain = 1.0F;
constexpr float DefaultAudioGain = 1.0F;
constexpr float AudioGainMin = 0.0F;
constexpr float AudioGainMax = 2.0F;
constexpr uint8_t Sw520ActiveLevel = LOW;
// Anti-rebond du capteur (millisecondes, pas secondes).
constexpr uint32_t Sw520DebounceMs = 25;
// Délai mini entre deux lectures déclenchées par tilt (ms).
constexpr uint32_t Sw520RetriggerMs = 350;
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
