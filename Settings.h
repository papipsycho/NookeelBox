#pragma once

#include "config.h"

#include <Arduino.h>

class Storage;

class Settings
{
public:
    explicit Settings(Storage &storage);

    bool begin();
    bool updateWifiCredentials(const String &ssid, const String &password);
    bool updateAudioGain(float gain);
    bool resetWifiToDefaults();

    const String &wifiSsid() const;
    const String &wifiPassword() const;
    float audioGain() const;

    Settings(const Settings &) = delete;
    Settings &operator=(const Settings &) = delete;

private:
    bool saveWifi();
    bool saveAudio();
    bool loadAudio();
    bool isValidSsid(const String &ssid) const;
    bool isValidPassword(const String &password) const;
    bool isValidGain(float gain) const;
    bool parseGain(const String &value, float &gain) const;
    String readValue(const String &content, const String &key) const;

    Storage &storage_;
    String wifiSsid_;
    String wifiPassword_;
    float audioGain_ = Config::DefaultAudioGain;
};
