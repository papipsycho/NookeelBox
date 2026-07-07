#include "Settings.h"

#include "Log.h"
#include "Storage.h"
#include "config.h"

Settings::Settings(Storage &storage)
    : storage_(storage)
{
}

bool Settings::begin()
{
    wifiSsid_ = Config::DefaultWifiApSsid;
    wifiPassword_ = Config::DefaultWifiApPassword;
    audioGain_ = Config::DefaultAudioGain;

    String content;
    if (!storage_.readConfigFile(Config::WifiConfigFilename, content))
    {
        Log::write(storage_, "Settings", "No Wi-Fi config found; using defaults.");
        if (!saveWifi())
        {
            Log::write(storage_, "Settings", "WARNING: unable to save default Wi-Fi config.");
        }
    }
    else
    {
        const String storedSsid = readValue(content, "ssid");
        const String storedPassword = readValue(content, "password");

        if (!isValidSsid(storedSsid) || !isValidPassword(storedPassword))
        {
            Log::write(storage_, "Settings", "ERROR: invalid Wi-Fi config; using defaults.");
        }
        else
        {
            wifiSsid_ = storedSsid;
            wifiPassword_ = storedPassword;
            Log::write(storage_, "Settings", String("Wi-Fi configuration loaded for SSID: ") + wifiSsid_);
        }
    }

    if (!loadAudio())
    {
        Log::write(storage_, "Settings", "ERROR: unable to load audio settings.");
        return false;
    }

    return true;
}

bool Settings::updateWifiCredentials(const String &ssid, const String &password)
{
    if (!isValidSsid(ssid) || !isValidPassword(password))
    {
        return false;
    }

    const String previousSsid = wifiSsid_;
    const String previousPassword = wifiPassword_;
    wifiSsid_ = ssid;
    wifiPassword_ = password;

    if (!saveWifi())
    {
        wifiSsid_ = previousSsid;
        wifiPassword_ = previousPassword;
        Log::write(storage_, "Settings", "ERROR: unable to save Wi-Fi credentials.");
        return false;
    }

    Log::write(storage_, "Settings", String("Wi-Fi credentials saved for SSID: ") + wifiSsid_);
    return true;
}

bool Settings::updateAudioGain(float gain)
{
    if (!isValidGain(gain))
    {
        return false;
    }

    const float previousGain = audioGain_;
    audioGain_ = gain;

    if (!saveAudio())
    {
        audioGain_ = previousGain;
        Log::write(storage_, "Settings", "ERROR: unable to save audio gain.");
        return false;
    }

    Log::write(storage_, "Settings", String("Audio gain saved: ") + audioGain_);
    return true;
}

bool Settings::resetWifiToDefaults()
{
    storage_.removeConfigFile(Config::WifiConfigFilename);

    wifiSsid_ = Config::DefaultWifiApSsid;
    wifiPassword_ = Config::DefaultWifiApPassword;

    if (!saveWifi())
    {
        Log::write(storage_, "Settings", "ERROR: unable to restore default Wi-Fi config.");
        return false;
    }

    Log::write(storage_, "Settings", "Wi-Fi restored to factory defaults.");
    return true;
}

const String &Settings::wifiSsid() const
{
    return wifiSsid_;
}

const String &Settings::wifiPassword() const
{
    return wifiPassword_;
}

float Settings::audioGain() const
{
    return audioGain_;
}

bool Settings::saveWifi()
{
    String content;
    content.reserve(wifiSsid_.length() + wifiPassword_.length() + 18);
    content = "ssid=";
    content += wifiSsid_;
    content += "\npassword=";
    content += wifiPassword_;
    content += '\n';

    return storage_.writeConfigFile(Config::WifiConfigFilename, content);
}

bool Settings::saveAudio()
{
    String content;
    content.reserve(16);
    content = "gain=";
    content += String(audioGain_, 2);
    content += '\n';

    return storage_.writeConfigFile(Config::AudioConfigFilename, content);
}

bool Settings::loadAudio()
{
    audioGain_ = Config::DefaultAudioGain;

    String content;
    if (!storage_.readConfigFile(Config::AudioConfigFilename, content))
    {
        Log::write(storage_, "Settings", "No audio config found; using default gain.");
        return saveAudio();
    }

    const String gainValue = readValue(content, "gain");
    if (!parseGain(gainValue, audioGain_))
    {
        Log::write(storage_, "Settings", "ERROR: invalid audio gain; using default.");
        audioGain_ = Config::DefaultAudioGain;
        return saveAudio();
    }

    Log::write(storage_, "Settings", String("Audio gain loaded: ") + audioGain_);
    return true;
}

bool Settings::isValidSsid(const String &ssid) const
{
    if (ssid.length() == 0 || ssid.length() > Config::WifiSsidMaxLength)
    {
        return false;
    }

    return ssid.indexOf('\n') < 0 && ssid.indexOf('\r') < 0;
}

bool Settings::isValidPassword(const String &password) const
{
    if (password.length() < Config::WifiPasswordMinLength ||
        password.length() > Config::WifiPasswordMaxLength)
    {
        return false;
    }

    return password.indexOf('\n') < 0 && password.indexOf('\r') < 0;
}

bool Settings::isValidGain(float gain) const
{
    return gain >= Config::AudioGainMin && gain <= Config::AudioGainMax;
}

bool Settings::parseGain(const String &value, float &gain) const
{
    if (value.length() == 0)
    {
        return false;
    }

    const float parsedGain = value.toFloat();
    if (!isValidGain(parsedGain))
    {
        return false;
    }

    gain = parsedGain;
    return true;
}

String Settings::readValue(const String &content, const String &key) const
{
    const String prefix = key + '=';
    int lineStart = 0;

    while (lineStart < static_cast<int>(content.length()))
    {
        int lineEnd = content.indexOf('\n', lineStart);
        if (lineEnd < 0)
        {
            lineEnd = content.length();
        }

        String line = content.substring(lineStart, lineEnd);
        if (line.endsWith("\r"))
        {
            line.remove(line.length() - 1);
        }

        if (line.startsWith(prefix))
        {
            return line.substring(prefix.length());
        }

        lineStart = lineEnd + 1;
    }

    return String();
}
