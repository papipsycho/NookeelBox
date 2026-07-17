#pragma once

#include <Arduino.h>
#include <FS.h>
#include <SPI.h>
#include <WebServer.h>

#include <vector>

class Storage
{
public:
    Storage() = default;

    bool begin();
    // Continue background MP3 indexing. Pass false while audio (or other SD I/O) is active.
    void loop(bool allowBackgroundScan = true);
    // Close the scan directory handle so tilt / playback can use the SD safely.
    void pauseBackgroundScan();

    int count();
    String file(int index);
    String randomFile();
    bool contains(const String &path) const;
    bool isBusy() const;
    bool isReady() const;
    bool isMp3IndexComplete() const;

    bool beginUpload(const String &filename);
    bool writeUpload(const uint8_t *data, size_t length);
    bool finishUpload();
    void cancelUpload();
    bool refreshMp3List();
    bool removeFile(const String &path);
    size_t managedFileSize(const String &path) const;

    bool readConfigFile(const String &filename, String &content);
    bool writeConfigFile(const String &filename, const String &content);
    bool removeConfigFile(const String &filename);
    bool serveFile(
        WebServer &server,
        const String &path,
        const char *contentType,
        size_t maxBytes = 0,
        const char *cacheControl = "public, max-age=86400") const;

    bool appendLog(const char *category, const String &message);
    bool readLog(String &content, size_t maxBytes);
    void deferLog(const char *category, const String &message);
    void flushPendingLogs();
    void shutdown();

    Storage(const Storage &) = delete;
    Storage &operator=(const Storage &) = delete;

private:
    bool ensureDirectory(const char *path);
    bool scanMp3Directory();
    bool pollMp3Scan(uint8_t maxNewFiles);
    bool ensureMp3ScanDirOpen();
    void closeMp3ScanDir();
    void finishMp3Scan();
    bool isValidMp3Name(const String &name) const;
    bool isManagedMp3Path(const String &path) const;
    String sanitizeUploadFilename(const String &filename) const;
    String mp3PathFromEntryName(const String &entryName) const;
    bool isValidConfigFilename(const String &name) const;
    String configPath(const String &filename) const;
    String logPath() const;
    void note(const String &message);
    void trimLogIfNeeded(const String &path);

    struct PendingLogEntry
    {
        String category;
        String message;
    };

    SPIClass spi_{FSPI};
    std::vector<String> files_;
    std::vector<PendingLogEntry> pendingLogs_;
    File uploadFile_;
    File scanDir_;
    String uploadPath_;
    size_t uploadBytesSinceFlush_ = 0;
    size_t scanEntriesProcessed_ = 0;
    bool ready_ = false;
    bool scanInProgress_ = false;
};
