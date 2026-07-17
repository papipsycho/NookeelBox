#include "Storage.h"

#include "Log.h"
#include "config.h"

#include <SD.h>
#include <esp_system.h>

#include <algorithm>

bool Storage::begin()
{
    files_.clear();
    ready_ = false;
    scanInProgress_ = false;
    scanEntriesProcessed_ = 0;

    note("Initializing SD card...");

    spi_.begin(
        Config::Pins::SdClock,
        Config::Pins::SdMiso,
        Config::Pins::SdMosi,
        Config::Pins::SdCs);

    if (!SD.begin(Config::Pins::SdCs, spi_, Config::SdSpiFrequency))
    {
        note("ERROR: SD card not detected.");
        return false;
    }

    if (!ensureDirectory(Config::Directories::Mp3) ||
        !ensureDirectory(Config::Directories::Config) ||
        !ensureDirectory(Config::Directories::Log))
    {
        return false;
    }

    // SD utilisable tout de suite : on indexe un premier lot, le reste en fond.
    ready_ = true;
    scanInProgress_ = true;
    scanEntriesProcessed_ = 0;
    pollMp3Scan(Config::Mp3ScanBootChunk);

    note(String("SD card ready, ") + count() + " MP3 file(s) indexed (scan continues in background).");
    return true;
}

void Storage::loop(bool allowBackgroundScan)
{
    if (!allowBackgroundScan || !ready_ || !scanInProgress_ || uploadFile_)
    {
        if (!allowBackgroundScan)
        {
            pauseBackgroundScan();
        }
        return;
    }

    pollMp3Scan(Config::Mp3ScanLoopChunk);
}

void Storage::pauseBackgroundScan()
{
    closeMp3ScanDir();
}

void Storage::closeMp3ScanDir()
{
    if (scanDir_)
    {
        scanDir_.close();
    }
}

void Storage::note(const String &message)
{
    if (!ready_)
    {
        Serial.printf("[Storage] %s\n", message.c_str());
        return;
    }

    Log::write(*this, "Storage", message);
}

void Storage::deferLog(const char *category, const String &message)
{
    if (category == nullptr)
    {
        return;
    }

    PendingLogEntry entry;
    entry.category = category;
    entry.message = message;
    pendingLogs_.push_back(entry);
}

void Storage::flushPendingLogs()
{
    if (pendingLogs_.empty() || !ready_ || uploadFile_)
    {
        return;
    }

    std::vector<PendingLogEntry> remaining;
    remaining.reserve(pendingLogs_.size());

    for (const PendingLogEntry &entry : pendingLogs_)
    {
        if (appendLog(entry.category.c_str(), entry.message))
        {
            continue;
        }

        remaining.push_back(entry);
    }

    pendingLogs_.swap(remaining);
}

void Storage::shutdown()
{
    flushPendingLogs();

    if (uploadFile_)
    {
        cancelUpload();
    }

    files_.clear();
    ready_ = false;
    scanInProgress_ = false;
    scanEntriesProcessed_ = 0;
    closeMp3ScanDir();
    SD.end();
}

bool Storage::ensureDirectory(const char *path)
{
    if (SD.exists(path))
    {
        File entry = SD.open(path);
        const bool isDirectory = entry && entry.isDirectory();
        entry.close();

        if (!isDirectory)
        {
            note(String("ERROR: ") + path + " exists but is not a directory.");
        }

        return isDirectory;
    }

    note(String("Creating directory ") + path + "...");
    if (!SD.mkdir(path))
    {
        note(String("ERROR: unable to create ") + path + ".");
        return false;
    }

    return true;
}

bool Storage::scanMp3Directory()
{
    files_.clear();
    scanEntriesProcessed_ = 0;
    scanInProgress_ = true;

    // Full blocking scan (uploads / refresh) — process until done.
    while (scanInProgress_)
    {
        if (!pollMp3Scan(32))
        {
            return false;
        }
    }

    return true;
}

bool Storage::ensureMp3ScanDirOpen()
{
    if (scanDir_)
    {
        return true;
    }

    scanDir_ = SD.open(Config::Directories::Mp3);
    if (!scanDir_ || !scanDir_.isDirectory())
    {
        note(String("ERROR: unable to open ") + Config::Directories::Mp3 + ".");
        closeMp3ScanDir();
        scanInProgress_ = false;
        return false;
    }

    // Reprise après pause : sauter les entrées déjà vues (une seule fois).
    for (size_t index = 0; index < scanEntriesProcessed_; ++index)
    {
        File skipped = scanDir_.openNextFile();
        if (!skipped)
        {
            finishMp3Scan();
            return false;
        }
        skipped.close();
    }

    return true;
}

bool Storage::pollMp3Scan(uint8_t maxNewFiles)
{
    if (!scanInProgress_)
    {
        return true;
    }

    if (!ensureMp3ScanDirOpen())
    {
        return false;
    }

    uint8_t added = 0;
    // Budget court pour ne pas rater les bascules SW-520.
    const uint32_t deadlineMs = millis() + 5UL;

    while (added < maxNewFiles && millis() < deadlineMs)
    {
        File entry = scanDir_.openNextFile();
        if (!entry)
        {
            finishMp3Scan();
            return true;
        }

        ++scanEntriesProcessed_;

        if (!entry.isDirectory())
        {
            const char *rawName = entry.name();
            if (rawName != nullptr)
            {
                const String fullPath = mp3PathFromEntryName(rawName);
                if (fullPath.length() > 0 && !contains(fullPath))
                {
                    files_.push_back(fullPath);
                    ++added;
                }
            }
        }

        entry.close();
    }

    return true;
}

void Storage::finishMp3Scan()
{
    closeMp3ScanDir();
    scanInProgress_ = false;
    std::sort(files_.begin(), files_.end(), [](const String &left, const String &right) {
        return left.compareTo(right) < 0;
    });

    if (ready_)
    {
        Log::write(*this, "Storage", String("MP3 index complete, ") + count() + " file(s).");
    }
}

bool Storage::isMp3IndexComplete() const
{
    return ready_ && !scanInProgress_;
}

int Storage::count()
{
    return static_cast<int>(files_.size());
}

String Storage::file(int index)
{
    if (index < 0 || index >= count())
    {
        return String();
    }

    return files_[static_cast<size_t>(index)];
}

String Storage::randomFile()
{
    if (files_.empty())
    {
        return String();
    }

    const size_t index = static_cast<size_t>(esp_random()) % files_.size();
    return files_[index];
}

bool Storage::contains(const String &path) const
{
    return std::find(files_.begin(), files_.end(), path) != files_.end();
}

bool Storage::isBusy() const
{
    return static_cast<bool>(uploadFile_);
}

bool Storage::isReady() const
{
    return ready_;
}

bool Storage::beginUpload(const String &filename)
{
    if (!ready_ || uploadFile_)
    {
        return false;
    }

    const String sanitizedFilename = sanitizeUploadFilename(filename);
    if (!isValidMp3Name(sanitizedFilename))
    {
        note("MP3 filename rejected: " + filename);
        return false;
    }

    uploadPath_ = Config::Directories::Mp3;
    uploadPath_ += '/';
    uploadPath_ += sanitizedFilename;

    // Never overwrite an existing file without an explicit deletion.
    if (SD.exists(uploadPath_))
    {
        note("File already exists: " + uploadPath_);
        uploadPath_ = String();
        return false;
    }

    uploadFile_ = SD.open(uploadPath_, FILE_WRITE);
    if (!uploadFile_)
    {
        note("Unable to create: " + uploadPath_);
        uploadPath_ = String();
        return false;
    }

    note("Receiving " + uploadPath_);
    uploadBytesSinceFlush_ = 0;
    return true;
}

bool Storage::writeUpload(const uint8_t *data, size_t length)
{
    if (!uploadFile_ || data == nullptr || length == 0)
    {
        return false;
    }

    size_t offset = 0;
    while (offset < length)
    {
        const size_t remaining = length - offset;
        const size_t chunkSize =
            remaining > Config::UploadWriteChunkSize ? Config::UploadWriteChunkSize : remaining;
        const size_t written = uploadFile_.write(data + offset, chunkSize);
        if (written != chunkSize)
        {
            note("SD write failed at byte " + String(static_cast<unsigned>(offset)));
            return false;
        }

        offset += written;
        uploadBytesSinceFlush_ += written;
        if (uploadBytesSinceFlush_ >= 32768)
        {
            uploadFile_.flush();
            uploadBytesSinceFlush_ = 0;
        }

        yield();
    }

    return true;
}

bool Storage::finishUpload()
{
    if (!uploadFile_)
    {
        return false;
    }

    uploadFile_.flush();
    uploadFile_.close();
    note("File received: " + uploadPath_);
    uploadPath_ = String();
    uploadBytesSinceFlush_ = 0;

    return true;
}

bool Storage::refreshMp3List()
{
    if (!ready_ || uploadFile_)
    {
        return false;
    }

    if (!scanMp3Directory())
    {
        return false;
    }

    return true;
}

void Storage::cancelUpload()
{
    if (uploadFile_)
    {
        uploadFile_.close();
    }

    if (uploadPath_.length() > 0)
    {
        const String cancelledPath = uploadPath_;
        SD.remove(uploadPath_);
        note("Upload cancelled: " + cancelledPath);
        uploadPath_ = String();
    }

    uploadBytesSinceFlush_ = 0;
}

bool Storage::removeFile(const String &path)
{
    if (!ready_ || uploadFile_ || !isManagedMp3Path(path))
    {
        return false;
    }

    if (!SD.exists(path) || !SD.remove(path))
    {
        note("Unable to delete: " + path);
        return false;
    }

    note("File deleted: " + path);
    return scanMp3Directory();
}

size_t Storage::managedFileSize(const String &path) const
{
    if (!ready_ || !isManagedMp3Path(path) || !SD.exists(path))
    {
        return 0;
    }

    File file = SD.open(path, FILE_READ);
    if (!file)
    {
        return 0;
    }

    const size_t fileSize = file.size();
    file.close();
    return fileSize;
}

bool Storage::readConfigFile(const String &filename, String &content)
{
    content = String();
    if (!ready_ || uploadFile_ || !isValidConfigFilename(filename))
    {
        return false;
    }

    const String path = configPath(filename);
    const String backupPath = path + ".bak";

    // Recover the previous complete file after an interrupted write.
    if (!SD.exists(path) && SD.exists(backupPath))
    {
        SD.rename(backupPath, path);
    }

    File configFile = SD.open(path, FILE_READ);
    if (!configFile)
    {
        return false;
    }

    if (configFile.size() > Config::MaxConfigFileSize)
    {
        configFile.close();
        note("Config file is too large: " + path);
        return false;
    }

    content.reserve(configFile.size());
    while (configFile.available())
    {
        if (content.length() >= Config::MaxConfigFileSize)
        {
            configFile.close();
            content = String();
            note("Config file is too large: " + path);
            return false;
        }

        const int value = configFile.read();
        if (value >= 0)
        {
            content += static_cast<char>(value);
        }
    }

    configFile.close();
    if (SD.exists(backupPath))
    {
        SD.remove(backupPath);
    }
    return true;
}

bool Storage::removeConfigFile(const String &filename)
{
    if (!ready_ || uploadFile_ || !isValidConfigFilename(filename))
    {
        return false;
    }

    const String path = configPath(filename);
    const String backupPath = path + ".bak";

    if (SD.exists(backupPath))
    {
        SD.remove(backupPath);
    }

    if (!SD.exists(path))
    {
        return true;
    }

    if (!SD.remove(path))
    {
        note("Unable to delete config: " + path);
        return false;
    }

    note("Config file deleted: " + path);
    return true;
}

bool Storage::serveFile(
    WebServer &server,
    const String &path,
    const char *contentType,
    size_t maxBytes,
    const char *cacheControl) const
{
    if (!ready_ || uploadFile_ || contentType == nullptr || path.length() == 0)
    {
        return false;
    }

    if (!SD.exists(path))
    {
        return false;
    }

    File file = SD.open(path, FILE_READ);
    if (!file)
    {
        return false;
    }

    const size_t fileSize = file.size();
    if (maxBytes > 0 && fileSize > maxBytes)
    {
        file.close();
        return false;
    }

    if (cacheControl != nullptr)
    {
        server.sendHeader("Cache-Control", cacheControl);
    }

    server.streamFile(file, contentType);
    file.close();
    return true;
}

void Storage::trimLogIfNeeded(const String &path)
{
    if (!SD.exists(path))
    {
        return;
    }

    File sizeCheck = SD.open(path, FILE_READ);
    if (!sizeCheck)
    {
        return;
    }

    const size_t fileSize = sizeCheck.size();
    sizeCheck.close();

    if (fileSize <= Config::MaxLogFileSize)
    {
        return;
    }

    File input = SD.open(path, FILE_READ);
    if (!input)
    {
        return;
    }

    input.seek(fileSize - static_cast<uint32_t>(Config::MaxLogFileSize / 2));
    while (input.available() && input.read() != '\n')
    {
    }

    const String temporaryPath = path + ".tmp";
    if (SD.exists(temporaryPath))
    {
        SD.remove(temporaryPath);
    }

    File output = SD.open(temporaryPath, FILE_WRITE);
    if (!output)
    {
        input.close();
        return;
    }

    while (input.available())
    {
        const int value = input.read();
        if (value >= 0)
        {
            output.write(static_cast<uint8_t>(value));
        }
    }

    input.close();
    output.flush();
    output.close();

    SD.remove(path);
    SD.rename(temporaryPath, path);
}

bool Storage::appendLog(const char *category, const String &message)
{
    if (!ready_ || category == nullptr)
    {
        return false;
    }

    const unsigned long totalSeconds = millis() / 1000UL;
    const unsigned long hours = totalSeconds / 3600UL;
    const unsigned long minutes = (totalSeconds % 3600UL) / 60UL;
    const unsigned long seconds = totalSeconds % 60UL;

    char timestamp[12];
    snprintf(timestamp, sizeof(timestamp), "%02lu:%02lu:%02lu", hours, minutes, seconds);

    String line;
    line.reserve(strlen(category) + message.length() + 24);
    line = '[';
    line += timestamp;
    line += "] [";
    line += category;
    line += "] ";
    line += message;
    line += '\n';

    const String path = logPath();
    trimLogIfNeeded(path);

    File logFile = SD.open(path, FILE_APPEND);
    if (!logFile)
    {
        logFile = SD.open(path, FILE_WRITE);
    }

    if (!logFile)
    {
        return false;
    }

    logFile.print(line);
    // Pas de flush() à chaque ligne : sur microSD ça coûte facilement 1–3 s
    // et retarde le démarrage audio après un tilt.
    logFile.close();

    return true;
}

bool Storage::readLog(String &content, size_t maxBytes)
{
    content = String();
    if (!ready_ || maxBytes == 0)
    {
        return false;
    }

    const String path = logPath();
    if (!SD.exists(path))
    {
        return true;
    }

    File logFile = SD.open(path, FILE_READ);
    if (!logFile)
    {
        return false;
    }

    const size_t fileSize = logFile.size();
    if (fileSize > maxBytes)
    {
        logFile.seek(fileSize - static_cast<uint32_t>(maxBytes));
        while (logFile.available() && logFile.read() != '\n')
        {
        }
    }

    content.reserve(std::min(fileSize, maxBytes));
    while (logFile.available() && content.length() < maxBytes)
    {
        const int value = logFile.read();
        if (value >= 0)
        {
            content += static_cast<char>(value);
        }
    }

    logFile.close();
    return true;
}

bool Storage::writeConfigFile(const String &filename, const String &content)
{
    if (!ready_ || uploadFile_ || !isValidConfigFilename(filename) ||
        content.length() > Config::MaxConfigFileSize)
    {
        return false;
    }

    const String path = configPath(filename);
    const String temporaryPath = path + ".tmp";
    const String backupPath = path + ".bak";

    if (SD.exists(temporaryPath))
    {
        SD.remove(temporaryPath);
    }

    File temporaryFile = SD.open(temporaryPath, FILE_WRITE);
    if (!temporaryFile)
    {
        return false;
    }

    const size_t bytesWritten = temporaryFile.write(
        reinterpret_cast<const uint8_t *>(content.c_str()), content.length());
    temporaryFile.flush();
    temporaryFile.close();

    if (bytesWritten != content.length())
    {
        SD.remove(temporaryPath);
        return false;
    }

    if (SD.exists(backupPath))
    {
        SD.remove(backupPath);
    }

    const bool hadPreviousFile = SD.exists(path);
    if (hadPreviousFile && !SD.rename(path, backupPath))
    {
        SD.remove(temporaryPath);
        return false;
    }

    if (!SD.rename(temporaryPath, path))
    {
        if (hadPreviousFile)
        {
            SD.rename(backupPath, path);
        }
        return false;
    }

    if (SD.exists(backupPath))
    {
        SD.remove(backupPath);
    }
    return true;
}

bool Storage::isValidMp3Name(const String &name) const
{
    if (name.length() == 0 || name.length() > Config::MaxMp3FilenameLength ||
        name.startsWith(".") || name.indexOf('/') >= 0 || name.indexOf('\\') >= 0)
    {
        return false;
    }

    for (size_t index = 0; index < name.length(); ++index)
    {
        const char character = name[index];
        if (static_cast<uint8_t>(character) < 32 ||
            character == ':' || character == '*' || character == '?' ||
            character == '"' || character == '<' || character == '>' || character == '|')
        {
            return false;
        }
    }

    String lowerName = name;
    lowerName.toLowerCase();
    return lowerName.endsWith(".mp3");
}

bool Storage::isManagedMp3Path(const String &path) const
{
    String prefix = Config::Directories::Mp3;
    prefix += '/';

    if (!path.startsWith(prefix))
    {
        return false;
    }

    return isValidMp3Name(path.substring(prefix.length()));
}

String Storage::sanitizeUploadFilename(const String &filename) const
{
    const int slashIndex = filename.lastIndexOf('/');
    const int backslashIndex = filename.lastIndexOf('\\');
    const int splitIndex = slashIndex > backslashIndex ? slashIndex : backslashIndex;

    if (splitIndex >= 0 && splitIndex + 1 < static_cast<int>(filename.length()))
    {
        return filename.substring(splitIndex + 1);
    }

    return filename;
}

String Storage::mp3PathFromEntryName(const String &entryName) const
{
    const String fileName = sanitizeUploadFilename(entryName);
    if (fileName.length() == 0 || fileName.startsWith(".") || !isValidMp3Name(fileName))
    {
        return String();
    }

    String fullPath = Config::Directories::Mp3;
    fullPath += '/';
    fullPath += fileName;
    return fullPath;
}

bool Storage::isValidConfigFilename(const String &name) const
{
    if (name.length() == 0 || name.length() > Config::MaxConfigFilenameLength ||
        name.startsWith(".") || name.indexOf('/') >= 0 || name.indexOf('\\') >= 0)
    {
        return false;
    }

    for (size_t index = 0; index < name.length(); ++index)
    {
        const char character = name[index];
        const bool accepted =
            (character >= 'a' && character <= 'z') ||
            (character >= 'A' && character <= 'Z') ||
            (character >= '0' && character <= '9') ||
            character == '.' || character == '_' || character == '-';

        if (!accepted)
        {
            return false;
        }
    }
    return true;
}

String Storage::configPath(const String &filename) const
{
    String path = Config::Directories::Config;
    path += '/';
    path += filename;
    return path;
}

String Storage::logPath() const
{
    String path = Config::Directories::Log;
    path += '/';
    path += Config::LogFilename;
    return path;
}
