#include "BatteryMonitor.h"

#include "Log.h"
#include "PowerMode.h"
#include "Storage.h"
#include "config.h"

#include <SD.h>
#include <esp_sleep.h>

namespace
{
struct BatteryCurvePoint
{
    uint16_t millivolts;
    uint8_t percent;
};

// Courbe LiPo 1S au repos (tension cellule → capacité restante estimée).
// Modifier ces points si votre cellule se comporte différemment.
static const BatteryCurvePoint kBatteryCurve[] PROGMEM = {
    {4200, 100},
    {4060, 90},
    {3980, 80},
    {3920, 70},
    {3870, 60},
    {3820, 50},
    {3790, 40},
    {3770, 37},
    {3740, 36},
    {3680, 10},
    {3600, 7},
    {3530, 5},
    {3400, 3},
    {3300, 1},
    {3000, 0},
};

constexpr size_t kBatteryCurveCount = sizeof(kBatteryCurve) / sizeof(kBatteryCurve[0]);

bool available_ = false;
bool allowPlayback_ = true;
bool criticalShutdownStarted_ = false;
bool wasAudioPlaying_ = false;
uint32_t playbackEndedMs_ = 0;
uint32_t lastReliableMv_ = 0;
uint8_t lastReliablePercent_ = 0;
float smoothedMv_ = 0.0F;
bool smoothingInitialized_ = false;
uint8_t criticalStreak_ = 0;
BatteryMonitor::BatteryState currentState_ = BatteryMonitor::BatteryState::Normal;
uint32_t lastLogMs_ = 0;

uint16_t curveMillivolts(size_t index)
{
    return pgm_read_word(&kBatteryCurve[index].millivolts);
}

uint8_t curvePercent(size_t index)
{
    return pgm_read_byte(&kBatteryCurve[index].percent);
}

uint32_t readAdcPinMillivolts()
{
    if (Config::BatteryAdcPin == Config::GpioDisabled)
    {
        return 0;
    }

    uint32_t total = 0;
    for (uint8_t sample = 0; sample < Config::BatteryAdcSampleCount; ++sample)
    {
        total += analogReadMilliVolts(Config::BatteryAdcPin);
        yield();
    }

    const float scaled =
        (static_cast<float>(total) / static_cast<float>(Config::BatteryAdcSampleCount)) *
        Config::BatteryDividerRatio * Config::BatteryCalibration;

    return static_cast<uint32_t>(scaled);
}

uint8_t percentFromRestMillivolts(uint32_t millivolts)
{
    if (millivolts >= curveMillivolts(0))
    {
        return 100;
    }

    if (millivolts <= curveMillivolts(kBatteryCurveCount - 1))
    {
        return 0;
    }

    for (size_t index = 0; index < kBatteryCurveCount - 1; ++index)
    {
        const uint16_t highMv = curveMillivolts(index);
        const uint16_t lowMv = curveMillivolts(index + 1);

        if (millivolts > highMv || millivolts < lowMv)
        {
            continue;
        }

        const uint8_t highPercent = curvePercent(index);
        const uint8_t lowPercent = curvePercent(index + 1);
        const uint32_t span = highMv - lowMv;
        const uint32_t offset = millivolts - lowMv;

        return static_cast<uint8_t>(
            lowPercent + ((highPercent - lowPercent) * offset) / span);
    }

    return 0;
}

uint32_t compensateLoadedMillivolts(uint32_t loadedMv)
{
    const uint32_t deltaMv =
        (Config::BatteryPlaybackCurrentMa * Config::BatteryInternalResistanceMohm) / 1000U;
    return loadedMv + deltaMv;
}

void updatePlaybackGate(uint32_t restMillivolts)
{
    if (allowPlayback_)
    {
        if (restMillivolts < Config::BatteryLowPlaybackMv)
        {
            allowPlayback_ = false;
        }
        return;
    }

    if (restMillivolts >= Config::BatteryLowPlaybackMv + Config::BatteryHysteresisMv)
    {
        allowPlayback_ = true;
    }
}

BatteryMonitor::BatteryState stateFromMillivolts(uint32_t restMillivolts)
{
    if (restMillivolts <= Config::BatteryCriticalMv)
    {
        return BatteryMonitor::BatteryState::Critical;
    }

    if (restMillivolts < Config::BatteryLowPlaybackMv)
    {
        return BatteryMonitor::BatteryState::Low;
    }

    return BatteryMonitor::BatteryState::Normal;
}

void logPeriodicSample(Storage &storage)
{
    const uint32_t now = millis();
    if (now - lastLogMs_ < Config::BatteryLogIntervalMs)
    {
        return;
    }

    lastLogMs_ = now;

    char voltageText[12];
    snprintf(
        voltageText,
        sizeof(voltageText),
        "%lu.%02lu",
        lastReliableMv_ / 1000UL,
        (lastReliableMv_ % 1000UL) / 10UL);

    String message = String(voltageText);
    message += " V, ";
    message += lastReliablePercent_;
    message += "%, state ";
    message += BatteryMonitor::stateLabel();
    message += BatteryMonitor::isMeasurementReliable() ? ", sample at rest" : ", last reliable sample";

    Log::write(storage, "Battery", message);
}

void enterCriticalShutdown(Storage &storage)
{
    if (criticalShutdownStarted_)
    {
        return;
    }

    criticalShutdownStarted_ = true;

    Log::write(
        storage,
        "Battery",
        String("Critical battery (") + lastReliableMv_ +
            " mV) — flushing logs and entering deep sleep.");

    storage.flushPendingLogs();
    storage.shutdown();

    esp_deep_sleep_start();
}

uint32_t applySmoothing(uint32_t rawMillivolts)
{
    if (!smoothingInitialized_)
    {
        smoothedMv_ = static_cast<float>(rawMillivolts);
        smoothingInitialized_ = true;
    }
    else
    {
        const float alpha = static_cast<float>(Config::BatteryEmaWeightPercent) / 100.0F;
        smoothedMv_ += alpha * (static_cast<float>(rawMillivolts) - smoothedMv_);
    }

    return static_cast<uint32_t>(smoothedMv_ + 0.5F);
}

void captureReliableSample(uint32_t rawMillivolts)
{
    const uint32_t restMillivolts = applySmoothing(rawMillivolts);
    lastReliableMv_ = restMillivolts;

    // Zone morte : on ne met à jour le % affiché que si l'écart est significatif,
    // pour éviter les oscillations ±1/2 % dues au bruit résiduel de l'ADC.
    const uint8_t candidatePercent = percentFromRestMillivolts(restMillivolts);
    const int delta = static_cast<int>(candidatePercent) - static_cast<int>(lastReliablePercent_);
    if (delta >= Config::BatteryPercentDeadband || delta <= -Config::BatteryPercentDeadband ||
        candidatePercent == 100 || candidatePercent == 0)
    {
        lastReliablePercent_ = candidatePercent;
    }

    updatePlaybackGate(restMillivolts);
    currentState_ = stateFromMillivolts(restMillivolts);
}

// Décide d'un arrêt critique de façon défensive :
//  - jamais tant que l'USB est branché (interdiction absolue de couper l'USB),
//  - jamais sur une mesure aberrante (pont non câblé / GPIO flottant),
//  - seulement après plusieurs lectures critiques consécutives (anti-rebond).
bool shouldEnterCriticalShutdown()
{
    if (PowerMode::isUsbCableConnected())
    {
        criticalStreak_ = 0;
        return false;
    }

    if (lastReliableMv_ < Config::BatterySensorFaultMv)
    {
        criticalStreak_ = 0;
        return false;
    }

    if (currentState_ != BatteryMonitor::BatteryState::Critical)
    {
        criticalStreak_ = 0;
        return false;
    }

    if (criticalStreak_ < 255)
    {
        ++criticalStreak_;
    }

    return criticalStreak_ >= Config::BatteryCriticalConfirmCount;
}
} // namespace

void BatteryMonitor::begin()
{
    available_ = false;
    allowPlayback_ = true;
    criticalShutdownStarted_ = false;
    wasAudioPlaying_ = false;
    playbackEndedMs_ = 0;
    lastReliableMv_ = 0;
    lastReliablePercent_ = 0;
    smoothedMv_ = 0.0F;
    smoothingInitialized_ = false;
    criticalStreak_ = 0;
    currentState_ = BatteryState::Normal;
    lastLogMs_ = 0;

    if (Config::BatteryAdcPin == Config::GpioDisabled)
    {
        return;
    }

    analogSetPinAttenuation(Config::BatteryAdcPin, ADC_11db);

    const uint32_t initialMv = readAdcPinMillivolts();
    available_ = initialMv > 500;

    if (available_)
    {
        captureReliableSample(initialMv);
    }
}

void BatteryMonitor::loop(bool audioPlaying, Storage &storage)
{
    if (!available_ || criticalShutdownStarted_)
    {
        return;
    }

    if (audioPlaying)
    {
        wasAudioPlaying_ = true;
        return;
    }

    if (wasAudioPlaying_)
    {
        wasAudioPlaying_ = false;
        playbackEndedMs_ = millis();
    }

    const uint32_t now = millis();
    if (playbackEndedMs_ != 0 && now - playbackEndedMs_ < Config::BatterySettleAfterPlaybackMs)
    {
        return;
    }

    playbackEndedMs_ = 0;
    captureReliableSample(readAdcPinMillivolts());

    if (shouldEnterCriticalShutdown())
    {
        enterCriticalShutdown(storage);
        return;
    }

    if (storage.isReady())
    {
        logPeriodicSample(storage);
    }
}

bool BatteryMonitor::isAvailable()
{
    return available_;
}

bool BatteryMonitor::isMeasurementReliable()
{
    return available_ && !wasAudioPlaying_ && playbackEndedMs_ == 0;
}

bool BatteryMonitor::allowPlayback()
{
    if (!available_)
    {
        return true;
    }

    return allowPlayback_ && currentState_ != BatteryState::Critical;
}

bool BatteryMonitor::shouldSignalLowBattery()
{
    return available_ && currentState_ == BatteryState::Low;
}

BatteryMonitor::BatteryState BatteryMonitor::state()
{
    return currentState_;
}

uint32_t BatteryMonitor::voltageMillivolts()
{
    return lastReliableMv_;
}

uint32_t BatteryMonitor::instantaneousMillivolts()
{
    if (!available_)
    {
        return 0;
    }

    const uint32_t loadedMv = readAdcPinMillivolts();
    if (isMeasurementReliable())
    {
        return loadedMv;
    }

    return compensateLoadedMillivolts(loadedMv);
}

uint8_t BatteryMonitor::percent()
{
    return lastReliablePercent_;
}

const char *BatteryMonitor::stateLabel()
{
    switch (currentState_)
    {
    case BatteryState::Normal:
        return "normal";
    case BatteryState::Low:
        return "low";
    case BatteryState::Critical:
        return "critical";
    default:
        return "unknown";
    }
}

String BatteryMonitor::formatStatus(bool usbConnected)
{
    if (!available_)
    {
        return "Battery monitor not configured.";
    }

    char voltageText[12];
    snprintf(
        voltageText,
        sizeof(voltageText),
        "%lu.%02lu",
        lastReliableMv_ / 1000UL,
        (lastReliableMv_ % 1000UL) / 10UL);

    String status = String(lastReliablePercent_);
    status += "% (";
    status += voltageText;
    status += " V, ";
    status += stateLabel();
    status += ")";

    if (!isMeasurementReliable())
    {
        status += " — last rest sample";
    }

    if (usbConnected)
    {
        status += " — USB connected";
    }
    else
    {
        status += " — on battery";
    }

    return status;
}

String BatteryMonitor::formatDetailLine(bool usbConnected)
{
    return formatStatus(usbConnected);
}
