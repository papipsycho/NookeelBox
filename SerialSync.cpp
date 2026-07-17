#include "SerialSync.h"

#include "HardwareTest.h"
#include "Log.h"
#include "Storage.h"
#include "config.h"

namespace
{
constexpr char kSyncToken[] = "NOOKEELBOX_SYNC";
constexpr char kTestToken[] = "TEST";
constexpr char kFilePrefix[] = "FILE ";
constexpr char kQuitToken[] = "QUIT";
constexpr char kAckToken[] = "ACK";
constexpr size_t kSerialChunkSize = 256;

bool equalsIgnoreCase(const String &value, const char *token)
{
    return value.equalsIgnoreCase(token);
}
} // namespace

SerialSync::SerialSync(Storage &storage)
    : storage_(storage)
{
}

bool SerialSync::isActive() const
{
    return state_ != State::Idle;
}

bool SerialSync::isBusy() const
{
    return state_ == State::Receiving;
}

void SerialSync::loop()
{
    if (state_ == State::Receiving)
    {
        receiveFilePayload();
        return;
    }

    while (Serial.available() > 0)
    {
        const char character = static_cast<char>(Serial.read());
        if (character == '\r')
        {
            continue;
        }

        if (character != '\n')
        {
            if (lineBuffer_.length() < 120)
            {
                lineBuffer_ += character;
            }
            continue;
        }

        const String line = lineBuffer_;
        lineBuffer_ = String();
        processLine(line);
    }
}

void SerialSync::processLine(const String &line)
{
    String trimmed = line;
    trimmed.trim();
    if (trimmed.length() == 0)
    {
        return;
    }

    if (state_ == State::Idle)
    {
        if (equalsIgnoreCase(trimmed, kTestToken))
        {
            Log::write(storage_, "HardwareTest", "Serial command TEST — starting wiring test.");
            sendLine("TEST START");
            HardwareTest::runInteractive(storage_);
            Log::write(storage_, "HardwareTest", "Serial command TEST — finished.");
            sendLine("TEST DONE");
            return;
        }

        if (trimmed != kSyncToken)
        {
            return;
        }

        if (!storage_.isReady())
        {
            sendLine("ERR SD not ready");
            return;
        }

        state_ = State::Command;
        Log::write(storage_, "USB", "Serial sync session started.");
        sendLine("READY");
        return;
    }

    if (state_ != State::Command)
    {
        return;
    }

    if (trimmed == kQuitToken)
    {
        storage_.refreshMp3List();
        state_ = State::Idle;
        Log::write(storage_, "USB", "Serial sync session finished.");
        storage_.flushPendingLogs();
        sendLine("BYE");
        return;
    }

    if (!trimmed.startsWith(kFilePrefix))
    {
        sendLine("ERR Unknown command");
        return;
    }

    const int firstSpace = trimmed.indexOf(' ', strlen(kFilePrefix));
    if (firstSpace < 0)
    {
        sendLine("ERR Bad FILE command");
        return;
    }

    currentFilename_ = trimmed.substring(strlen(kFilePrefix), firstSpace);
    expectedBytes_ = static_cast<size_t>(trimmed.substring(firstSpace + 1).toInt());
    receivedBytes_ = 0;
    chunkCollected_ = 0;
    chunkTarget_ = 0;

    if (expectedBytes_ == 0 || currentFilename_.length() == 0)
    {
        sendLine("ERR Bad FILE command");
        return;
    }

    if (!storage_.beginUpload(currentFilename_))
    {
        const String existingPath = String(Config::Directories::Mp3) + "/" + currentFilename_;
        if (storage_.contains(existingPath))
        {
            storage_.removeFile(existingPath);
        }

        if (!storage_.beginUpload(currentFilename_))
        {
            sendLine("ERR Unable to start upload");
            return;
        }
    }

    const size_t remaining = expectedBytes_ - receivedBytes_;
    chunkTarget_ = remaining < kSerialChunkSize ? remaining : kSerialChunkSize;
    receiveDeadlineMs_ = millis() + 300000;
    state_ = State::Receiving;
    Log::write(
        storage_,
        "USB",
        String("Receiving ") + currentFilename_ + " (" + expectedBytes_ + " bytes)...");
    sendLine("OK");
}

void SerialSync::receiveFilePayload()
{
    while (chunkCollected_ < chunkTarget_ && Serial.available() > 0)
    {
        chunkBuffer_[chunkCollected_++] = static_cast<uint8_t>(Serial.read());
    }

    if (chunkCollected_ < chunkTarget_)
    {
        if (millis() > receiveDeadlineMs_)
        {
            storage_.cancelUpload();
            state_ = State::Command;
            sendLine("ERR Timeout");
        }

        return;
    }

    if (!storage_.writeUpload(chunkBuffer_, chunkTarget_))
    {
        storage_.cancelUpload();
        state_ = State::Command;
        sendLine("ERR Write failed");
        return;
    }

    receivedBytes_ += chunkTarget_;
    chunkCollected_ = 0;
    sendLine(kAckToken);

    if (receivedBytes_ >= expectedBytes_)
    {
        if (!storage_.finishUpload())
        {
            storage_.cancelUpload();
            state_ = State::Command;
            sendLine("ERR Finish failed");
            return;
        }

        storage_.flushPendingLogs();
        state_ = State::Command;
        Log::write(
            storage_,
            "USB",
            String("Stored ") + currentFilename_ + " (" + receivedBytes_ + " bytes).");
        const String storedMessage = String("STORED ") + receivedBytes_;
        sendLine(storedMessage.c_str());
        return;
    }

    const size_t remaining = expectedBytes_ - receivedBytes_;
    chunkTarget_ = remaining < kSerialChunkSize ? remaining : kSerialChunkSize;
}

void SerialSync::sendLine(const char *message) const
{
    Serial.println(message);
    Serial.flush();
}
