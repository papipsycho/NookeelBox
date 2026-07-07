#include "AudioPlayer.h"
#include "BootReset.h"
#include "HardwareTest.h"
#include "Log.h"
#include "SerialSync.h"
#include "Settings.h"
#include "Storage.h"
#include "TiltTrigger.h"
#include "WebInterface.h"
#include "config.h"

Storage storage;
Settings settings(storage);
AudioPlayer audio(storage);
WebInterface web(storage, audio, settings);
TiltTrigger tiltTrigger(storage, audio);
BootReset bootReset(storage, settings);
SerialSync serialSync(storage);

void setup()
{
    Serial.begin(Config::SerialBaudRate);
    delay(300);

    pinMode(Config::Pins::Sw520, INPUT_PULLUP);
    if (digitalRead(Config::Pins::Sw520) == Config::Sw520ActiveLevel)
    {
        HardwareTest::runInteractive();
    }

    if (!storage.begin())
    {
        Serial.println("[NookeelBox] ERROR: SD card failed to start. Logs and MP3 files are unavailable.");
    }

    settings.begin();
    audio.begin(settings.audioGain());
    web.begin();
    tiltTrigger.begin();
    bootReset.begin();

    Log::write(storage, "NookeelBox", "NookeelBox started.");
    Log::write(storage, "NookeelBox", "Tip: hold the tilt sensor active at boot to run the wiring test.");
    Log::write(storage, "NookeelBox", "Tip: triple-press BOOT quickly to restore default Wi-Fi.");
    Log::write(storage, "NookeelBox", "Tip: run tools/push_to_box.py after upload to copy MP3s over USB.");
}

void loop()
{
    serialSync.loop();
    if (serialSync.isBusy())
    {
        return;
    }

    if (web.isUploadSessionActive())
    {
        web.loop();
        return;
    }

    audio.loop();
    web.loop();
    tiltTrigger.loop();
    bootReset.loop();
}
