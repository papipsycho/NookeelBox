#pragma once

#include "config.h"

#include <Arduino.h>
#include <WebServer.h>

class AudioPlayer;
class Settings;
class Storage;

class WebInterface
{
public:
    WebInterface(Storage &storage, AudioPlayer &audio, Settings &settings);

    bool begin();
    void loop();
    bool isUploadSessionActive() const;
    bool restartAccessPoint();

    WebInterface(const WebInterface &) = delete;
    WebInterface &operator=(const WebInterface &) = delete;

private:
    void handleRoot();
    void handlePlay();
    void handlePlayStatus();
    void handleDelete();
    void handleUploadData();
    void handleUploadFinished();
    void handleSettings();
    void handleSettingsSave();
    void handleLogo();
    void logUploadEvent(const String &message);
    void sendResultPage(const String &title, const String &message, bool error);
    String escapeHtml(const String &value) const;
    String fileDisplayName(const String &path) const;

    Storage &storage_;
    AudioPlayer &audio_;
    Settings &settings_;
    WebServer server_{Config::WebServerPort};

    bool currentUploadStarted_ = false;
    bool uploadSessionActive_ = false;
    size_t uploadTotalCount_ = 0;
    size_t uploadSuccessCount_ = 0;
    size_t uploadFailureCount_ = 0;
    String uploadError_;
};
