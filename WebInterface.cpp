#include "WebInterface.h"

#include "AudioPlayer.h"
#include "BatteryMonitor.h"
#include "HardwareTest.h"
#include "Log.h"
#include "Settings.h"
#include "StatusLed.h"
#include "Storage.h"
#include "WebAssets.h"
#include "logo_png.h"

#include "PowerMode.h"

#include <WiFi.h>

WebInterface::WebInterface(Storage &storage, AudioPlayer &audio, Settings &settings)
    : storage_(storage), audio_(audio), settings_(settings)
{
}

namespace
{
void configureAccessPointRadio()
{
    WiFi.setSleep(WIFI_PS_NONE);
    WiFi.setTxPower(WIFI_POWER_13dBm);
}

String batteryBadgeHtml()
{
    String html = "<span id='battery-badge' class='battery";
    if (BatteryMonitor::isAvailable())
    {
        if (PowerMode::isUsbCableConnected())
        {
            html += " charging";
        }
        else if (BatteryMonitor::percent() < Config::BatteryLowLedPercent)
        {
            html += " low";
        }
    }

    html += "' aria-label='Battery level'>";
    if (BatteryMonitor::isAvailable())
    {
        html += BatteryMonitor::percent();
        html += "%";
    }
    else
    {
        html += "--%";
    }

    html += "</span>";
    return html;
}
} // namespace

void WebInterface::configureRoutesOnce()
{
    if (routesConfigured_)
    {
        return;
    }

    server_.on("/", HTTP_GET, [this]() {
        handleRoot();
    });

    server_.on("/delete", HTTP_POST, [this]() {
        handleDelete();
    });

    server_.on("/play", HTTP_POST, [this]() {
        handlePlay();
    });

    server_.on("/play/status", HTTP_GET, [this]() {
        handlePlayStatus();
    });

    server_.on("/settings", HTTP_GET, [this]() {
        handleSettings();
    });

    server_.on("/settings/battery", HTTP_GET, [this]() {
        handleSettingsBattery();
    });

    server_.on("/api/battery", HTTP_GET, [this]() {
        handleBatteryApi();
    });

    server_.on("/settings/logs", HTTP_GET, [this]() {
        handleSettingsLogs();
    });

    server_.on("/settings", HTTP_POST, [this]() {
        handleSettingsSave();
    });

    server_.on("/settings/hwtest", HTTP_POST, [this]() {
        handleHardwareTest();
    });

    server_.on("/logo.png", HTTP_GET, [this]() {
        handleLogo();
    });

    server_.on(
        "/upload",
        HTTP_POST,
        [this]() {
            handleUploadFinished();
        },
        [this]() {
            handleUploadData();
        });

    server_.onNotFound([this]() {
        server_.send(404, "text/plain; charset=utf-8", "Page not found");
    });

    routesConfigured_ = true;
}

bool WebInterface::waitForAccessPointIp()
{
    const uint32_t deadline = millis() + Config::WifiApReadyTimeoutMs;
    while (millis() < deadline)
    {
        if (WiFi.softAPIP() != IPAddress(0, 0, 0, 0))
        {
            return true;
        }

        yield();
        delay(20);
    }

    return WiFi.softAPIP() != IPAddress(0, 0, 0, 0);
}

bool WebInterface::startAccessPoint()
{
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP);
    configureAccessPointRadio();

    if (!WiFi.softAP(
            settings_.wifiSsid().c_str(),
            settings_.wifiPassword().c_str(),
            Config::WifiApChannel,
            0,
            Config::WifiApMaxConnections))
    {
        return false;
    }

    return waitForAccessPointIp();
}

bool WebInterface::begin()
{
    if (active_)
    {
        return true;
    }

    Log::write(storage_, "Web", String("Starting access point ") + settings_.wifiSsid() + "...");

    configureRoutesOnce();

    if (!startAccessPoint())
    {
        Log::write(storage_, "Web", "ERROR: unable to create the access point.");
        active_ = false;
        return false;
    }

    if (!serverListening_)
    {
        server_.begin();
        serverListening_ = true;
    }

    Log::write(
        storage_,
        "Web",
        String("Interface available at http://") + WiFi.softAPIP().toString() + "/");
    active_ = true;
    lastHealthCheckMs_ = millis();
    return true;
}

void WebInterface::disable()
{
    if (!active_)
    {
        suspendedForPlayback_ = false;
        return;
    }

    if (serverListening_)
    {
        server_.stop();
        serverListening_ = false;
    }

    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    active_ = false;
    suspendedForPlayback_ = false;

    Log::write(storage_, "Web", "Access point stopped.");
}

void WebInterface::suspendForPlayback()
{
    if (!active_ || suspendedForPlayback_)
    {
        return;
    }

    suspendedForPlayback_ = true;

    if (serverListening_)
    {
        server_.stop();
        serverListening_ = false;
    }

    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
    active_ = false;

    Log::write(storage_, "Web", "Wi-Fi paused during MP3 playback.");
}

bool WebInterface::resumeIfSuspended()
{
    if (!suspendedForPlayback_)
    {
        return isActive();
    }

    suspendedForPlayback_ = false;
    if (begin())
    {
        Log::write(storage_, "Web", "Wi-Fi resumed after MP3 playback.");
        return true;
    }

    return false;
}

bool WebInterface::isSuspendedForPlayback() const
{
    return suspendedForPlayback_;
}

bool WebInterface::isActive() const
{
    return active_;
}

bool WebInterface::isAccessPointHealthy() const
{
    if (!active_)
    {
        return true;
    }

    if (WiFi.getMode() != WIFI_AP)
    {
        return false;
    }

    return WiFi.softAPIP() != IPAddress(0, 0, 0, 0);
}

void WebInterface::maintain()
{
    if (!active_ || suspendedForPlayback_)
    {
        return;
    }

    const uint32_t now = millis();
    if (now - lastHealthCheckMs_ < Config::WifiHealthCheckIntervalMs)
    {
        return;
    }

    lastHealthCheckMs_ = now;

    if (isAccessPointHealthy())
    {
        return;
    }

    if (now - lastRecoveryAttemptMs_ < 10000UL)
    {
        return;
    }

    lastRecoveryAttemptMs_ = now;
    Log::write(storage_, "Web", "Wi-Fi access point unhealthy — restarting.");
    restartAccessPoint();
}

bool WebInterface::restartAccessPoint()
{
    if (serverListening_)
    {
        server_.stop();
        serverListening_ = false;
    }

    WiFi.softAPdisconnect(true);
    delay(100);

    if (!startAccessPoint())
    {
        Log::write(storage_, "Web", "ERROR: unable to restart the access point.");
        active_ = false;
        StatusLed::setState(StatusLedState::WifiError);
        return false;
    }

    server_.begin();
    serverListening_ = true;
    active_ = true;
    lastHealthCheckMs_ = millis();

    StatusLed::setState(StatusLedState::Ready);
    Log::write(
        storage_,
        "Web",
        String("Access point restarted as ") + settings_.wifiSsid() +
            " at http://" + WiFi.softAPIP().toString() + "/");
    return true;
}

void WebInterface::loop()
{
    if (!active_)
    {
        return;
    }

    const bool uploadBusy = uploadSessionActive_ || storage_.isBusy() || currentUploadStarted_;
    const int burstCount = uploadBusy ? Config::UploadLoopBurstCount : 1;

    for (int iteration = 0; iteration < burstCount; ++iteration)
    {
        WiFiClient client = server_.client();
        if (client && client.connected())
        {
            client.setTimeout(Config::WebClientUploadTimeoutMs);
        }

        server_.handleClient();
        if (!uploadBusy)
        {
            break;
        }

        yield();
    }
}

bool WebInterface::isUploadSessionActive() const
{
    return uploadSessionActive_ || storage_.isBusy() || currentUploadStarted_;
}

void WebInterface::handleLogo()
{
    const String logoPath = String(Config::Directories::Config) + "/" + Config::LogoFilename;
    if (storage_.serveFile(server_, logoPath, "image/png", Config::MaxLogoFileSize, "no-store"))
    {
        Log::write(storage_, "Web", String("Serving logo from SD: ") + logoPath);
        return;
    }

    server_.sendHeader("Cache-Control", "no-store");
    server_.setContentLength(LogoPngSize);
    server_.send(200, "image/png", "");

    WiFiClient client = server_.client();
    constexpr size_t chunkSize = 512;
    for (size_t offset = 0; offset < LogoPngSize; offset += chunkSize)
    {
        const size_t length = min(chunkSize, LogoPngSize - offset);
        uint8_t buffer[chunkSize];
        memcpy_P(buffer, LogoPng + offset, length);
        client.write(buffer, length);
    }

    Log::write(storage_, "Web", "Serving embedded logo from firmware.");
}

void WebInterface::handleRoot()
{
    if (!storage_.isBusy())
    {
        storage_.refreshMp3List();
    }

    const int fileCount = storage_.count();

    server_.sendHeader("Cache-Control", "no-store");
    server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server_.send(200, "text/html; charset=utf-8", "");

    server_.sendContent(
        "<!doctype html><html lang='en'><head><meta charset='utf-8'>"
        "<meta name='viewport' content='width=device-width,initial-scale=1'>"
        "<title>NookeelBox</title><link rel='icon' href='/logo.png' type='image/png'><style>"
        "body{font-family:system-ui,sans-serif;max-width:760px;margin:40px auto;padding:0 18px;background:#f6f4ef;color:#242424}"
        "main{background:white;padding:24px;border-radius:16px;box-shadow:0 4px 24px #0001}");
    server_.sendContent(FPSTR(WebAssets::NavStyles));
    server_.sendContent(
        "h1{margin-top:0}form.upload{display:flex;gap:10px;flex-wrap:wrap;padding:18px;background:#f0eee8;border-radius:10px}"
        "ul{list-style:none;padding:0}li{display:flex;align-items:center;justify-content:space-between;gap:12px;padding:12px 4px;border-bottom:1px solid #ddd}"
        ".actions{display:flex;gap:7px}.actions form{margin:0}button{border:0;border-radius:8px;padding:9px 13px;cursor:pointer;background:#252525;color:white}"
        "button.play{background:#18794e}"
        "button.play.playing{background:#0f5c3a}"
        "button.delete{background:#b42318}.empty{color:#666}"
        "#play-status{min-height:1.4em;margin:4px 0 0;font-size:14px;color:#18794e}"
        "#play-status.error{color:#b42318}</style></head><body><main>"
        "<nav>");
    server_.sendContent(FPSTR(WebAssets::NavBrand));
    server_.sendContent(FPSTR(WebAssets::NavEndOpen));
    server_.sendContent(batteryBadgeHtml());
    server_.sendContent(FPSTR(WebAssets::NavSettingsLink));
    server_.sendContent(FPSTR(WebAssets::NavEndClose));
    server_.sendContent(
        "</nav><p>Manage audio files on your NookeelBox. You can upload up to ");
    server_.sendContent(String(Config::MaxUploadBatchSize));
    server_.sendContent(" files at once.</p>"
        "<form class='upload' action='/upload' method='post' enctype='multipart/form-data'>"
        "<input type='file' name='mp3' accept='.mp3,audio/mpeg' multiple required>"
        "<button type='submit'>Upload files</button></form>");

    String heading;
    heading.reserve(48);
    heading = "<div id='play-status' role='status' aria-live='polite'></div><h2>MP3 files (";
    heading += fileCount;
    heading += ")</h2><ul>";
    server_.sendContent(heading);

    if (fileCount == 0)
    {
        server_.sendContent("<li class='empty'>No MP3 files found.</li>");
    }
    else
    {
        for (int index = 0; index < fileCount; ++index)
        {
            const String path = storage_.file(index);
            const String safePath = escapeHtml(path);
            const String displayName = escapeHtml(fileDisplayName(path));

            String row;
            row.reserve(safePath.length() + displayName.length() + 180);
            row += "<li><span>";
            row += displayName;
            row += "</span><div class='actions'><button class='play' type='button' data-file=\"";
            row += safePath;
            row += "\" data-label=\"";
            row += displayName;
            row += "\">Play</button>";
            row += "<form action='/delete' method='post' onsubmit=\"return confirm('Delete this file?')\">";
            row += "<input type='hidden' name='file' value=\"";
            row += safePath;
            row += "\"><button class='delete' type='submit'>Delete</button></form></div></li>";
            server_.sendContent(row);
        }
    }

    server_.sendContent(
        "</ul><script>"
        "var playPoll=null;"
        "function stopPlayPoll(){if(playPoll){clearInterval(playPoll);playPoll=null;}}"
        "function resetPlayBtn(b){b.classList.remove('playing');b.textContent='Play';}"
        "document.querySelectorAll('button.play').forEach(function(btn){"
        "btn.addEventListener('click',function(){"
        "var file=btn.getAttribute('data-file');"
        "var label=btn.getAttribute('data-label')||file;"
        "var status=document.getElementById('play-status');"
        "stopPlayPoll();"
        "document.querySelectorAll('button.play').forEach(function(b){resetPlayBtn(b);});"
        "btn.disabled=true;btn.textContent='...';"
        "status.textContent='';status.className='';"
        "fetch('/play',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},"
        "body:'file='+encodeURIComponent(file)})"
        ".then(function(r){return r.json();})"
        ".then(function(data){"
        "btn.disabled=false;"
        "if(data.ok){btn.classList.add('playing');btn.textContent='Playing';"
        "status.textContent='Playing '+label;"
        "playPoll=setInterval(function(){"
        "fetch('/play/status').then(function(r){return r.json();}).then(function(d){"
        "if(!d.playing){stopPlayPoll();resetPlayBtn(btn);status.textContent='';status.className='';}"
        "}).catch(function(){});},500);}"
        "else{btn.textContent='Play';"
        "status.textContent=data.error||'Unable to play';status.className='error';}})"
        ".catch(function(){btn.disabled=false;btn.textContent='Play';"
        "status.textContent='Network error';status.className='error';});"
        "});});</script>");
    server_.sendContent(FPSTR(WebAssets::BatteryRefreshScript));
    server_.sendContent("</main></body></html>");
    server_.sendContent("");
}

void WebInterface::handlePlay()
{
    if (!server_.hasArg("file"))
    {
        server_.send(400, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"No file was specified.\"}");
        return;
    }

    const String path = server_.arg("file");
    if (storage_.isBusy() || !storage_.contains(path))
    {
        server_.send(
            400,
            "application/json; charset=utf-8",
            "{\"ok\":false,\"error\":\"The file is missing or the SD card is busy.\"}");
        return;
    }

    if (audio_.isPlaying())
    {
        server_.send(
            409,
            "application/json; charset=utf-8",
            "{\"ok\":false,\"error\":\"Another MP3 is still playing.\"}");
        return;
    }

    if (!audio_.play(path.c_str()))
    {
        if (!BatteryMonitor::allowPlayback())
        {
            server_.send(
                503,
                "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"Battery too low for playback.\"}");
            return;
        }

        server_.send(
            400,
            "application/json; charset=utf-8",
            "{\"ok\":false,\"error\":\"The audio player could not open this MP3.\"}");
        return;
    }

    Log::write(storage_, "Web", String("Play requested from web UI: ") + path);
    server_.send(200, "application/json; charset=utf-8", "{\"ok\":true}");
}

void WebInterface::handlePlayStatus()
{
    if (audio_.isPlaying())
    {
        server_.send(200, "application/json; charset=utf-8", "{\"playing\":true}");
        return;
    }

    server_.send(200, "application/json; charset=utf-8", "{\"playing\":false}");
}

void WebInterface::handleDelete()
{
    if (!server_.hasArg("file"))
    {
        sendResultPage("Unable to delete", "No file was specified.", true);
        return;
    }

    const String path = server_.arg("file");
    audio_.stop();

    if (!storage_.removeFile(path))
    {
        sendResultPage("Unable to delete", "The file is missing or its path is invalid.", true);
        return;
    }

    Log::write(storage_, "Web", String("Deleted from web UI: ") + path);
    sendResultPage("File deleted", fileDisplayName(path) + " was deleted.", false);
}

void WebInterface::logUploadEvent(const String &message)
{
    Log::write(storage_, "Web", message);
}

void WebInterface::handleUploadData()
{
    HTTPUpload &upload = server_.upload();

    switch (upload.status)
    {
    case UPLOAD_FILE_START:
        uploadSessionActive_ = true;
        audio_.stop();
        {
            WiFiClient client = server_.client();
            if (client && client.connected())
            {
                client.setTimeout(Config::WebClientUploadTimeoutMs);
            }
        }
        if (uploadTotalCount_ >= Config::MaxUploadBatchSize)
        {
            ++uploadFailureCount_;
            if (uploadError_.length() == 0)
            {
                uploadError_ = "Maximum of ";
                uploadError_ += Config::MaxUploadBatchSize;
                uploadError_ += " files per upload. Send fewer files at once.";
            }
            logUploadEvent(
                "Upload rejected (batch limit): " + String(upload.filename));
            break;
        }
        ++uploadTotalCount_;
        currentUploadStarted_ = storage_.beginUpload(upload.filename);
        if (!currentUploadStarted_)
        {
            ++uploadFailureCount_;
            if (uploadError_.length() == 0)
            {
                uploadError_ = "At least one filename is invalid or already exists.";
            }
            logUploadEvent("Upload rejected: " + String(upload.filename));
        }
        break;

    case UPLOAD_FILE_WRITE:
        if (currentUploadStarted_ && !storage_.writeUpload(upload.buf, upload.currentSize))
        {
            storage_.cancelUpload();
            currentUploadStarted_ = false;
            ++uploadFailureCount_;
            if (uploadError_.length() == 0)
            {
                uploadError_ = "An SD card write error occurred.";
            }
            logUploadEvent("Upload write error: " + String(upload.filename));
        }
        break;

    case UPLOAD_FILE_END:
        if (currentUploadStarted_)
        {
            if (storage_.finishUpload())
            {
                ++uploadSuccessCount_;
            }
            else
            {
                ++uploadFailureCount_;
                if (uploadError_.length() == 0)
                {
                    uploadError_ = "The file could not be saved to the SD card.";
                }
                logUploadEvent("Upload save failed: " + String(upload.filename));
            }

            currentUploadStarted_ = false;
        }
        break;

    case UPLOAD_FILE_ABORTED:
        if (currentUploadStarted_)
        {
            storage_.cancelUpload();
            ++uploadFailureCount_;
        }
        currentUploadStarted_ = false;
        if (uploadError_.length() == 0)
        {
            uploadError_ = "The upload was interrupted. Try again closer to the device.";
        }
        logUploadEvent(
            "Upload interrupted: " +
            String(upload.filename.length() > 0 ? upload.filename : "unknown file"));
        break;

    default:
        break;
    }
}

void WebInterface::handleUploadFinished()
{
    storage_.flushPendingLogs();

    if (uploadSuccessCount_ > 0 && !storage_.refreshMp3List())
    {
        Log::write(storage_, "Storage", "Upload finished but MP3 list refresh failed.");
    }

    if (uploadTotalCount_ == 0)
    {
        logUploadEvent("Upload failed: no file was received.");
        sendResultPage("Upload failed", "No file was received.", true);
    }
    else if (uploadFailureCount_ == 0)
    {
        String message = String(uploadSuccessCount_);
        message += uploadSuccessCount_ > 1 ? " files were added." : " file was added.";
        logUploadEvent("Upload complete: " + message);
        sendResultPage("Upload complete", message, false);
    }
    else
    {
        String message = String(uploadSuccessCount_);
        message += " file(s) added, ";
        message += String(uploadFailureCount_);
        message += " rejected. ";
        message += uploadError_.length() > 0 ? uploadError_ : "Some uploads failed.";
        logUploadEvent("Partial upload: " + message);
        sendResultPage("Partial upload", message, true);
    }

    currentUploadStarted_ = false;
    uploadSessionActive_ = false;
    uploadTotalCount_ = 0;
    uploadSuccessCount_ = 0;
    uploadFailureCount_ = 0;
    uploadError_ = String();
}

void WebInterface::handleSettings()
{
    storage_.flushPendingLogs();

    String logs;
    storage_.readLog(logs, Config::MaxLogDisplaySize);

    String page;
    page.reserve(2400 + settings_.wifiSsid().length() + logs.length());
    page = "<!doctype html><html lang='en'><head><meta charset='utf-8'>";
    page += "<meta name='viewport' content='width=device-width,initial-scale=1'><title>NookeelBox settings</title>";
    page += "<link rel='icon' href='/logo.png' type='image/png'>";
    page += "<style>body{font-family:system-ui,sans-serif;max-width:620px;margin:40px auto;padding:0 18px;background:#f6f4ef;color:#242424}";
    page += "main{background:white;padding:24px;border-radius:16px;box-shadow:0 4px 24px #0001}";
    page += FPSTR(WebAssets::NavStyles);
    page += "label{display:block;margin:18px 0 6px}";
    page += "input{box-sizing:border-box;width:100%;padding:11px;border:1px solid #aaa;border-radius:8px}";
    page += "input[type=range]{padding:0}button{margin-top:20px;border:0;border-radius:8px;padding:10px 15px;background:#252525;color:white;cursor:pointer}";
    page += "small{color:#666}.back{display:inline-block;margin-top:20px}";
    page += "h2{margin-top:32px}pre.log{background:#1e1e1e;color:#d4d4d4;padding:14px;border-radius:8px;overflow-x:auto;font-size:13px;line-height:1.5;max-height:320px;overflow-y:auto;white-space:pre-wrap;word-break:break-word}";
    page += ".log-empty{color:#666;font-style:italic}.volume-row{display:flex;align-items:center;gap:12px}";
    page += ".volume-row output{min-width:3.5em;font-weight:600}.hw-form{margin-top:12px}</style></head><body><main><nav>";
    page += FPSTR(WebAssets::NavBrand);
    page += FPSTR(WebAssets::NavEndOpen);
    page += batteryBadgeHtml();
    page += "<a class='settings' href='/'>Files</a>";
    page += FPSTR(WebAssets::NavEndClose);
    page += "</nav><h1>Settings</h1>";
    page += "<form action='/settings' method='post'><h2>Wi-Fi</h2>";
    page += "<p>Wi-Fi changes are applied immediately after saving.</p>";
    page += "<label for='ssid'>Network name (SSID)</label><input id='ssid' name='ssid' maxlength='32' required value=\"";
    page += escapeHtml(settings_.wifiSsid());
    page += "\"><label for='password'>New password</label><input id='password' name='password' type='password' minlength='8' maxlength='63' placeholder='Leave blank to keep the current password'>";
    page += "<small>Use between 8 and 63 characters.</small>";
    page += "<h2>Volume</h2><p>Applies immediately to the next sound played.</p>";
    page += "<label for='gain'>Speaker volume</label><div class='volume-row'><input id='gain' name='gain' type='range' min='0' max='";
    page += String(static_cast<int>(Config::AudioGainMax * 100.0F));
    page += "' step='5' value='";
    page += String(static_cast<int>(settings_.audioGain() * 100.0F));
    page += "'><output id='gain-value' for='gain'>";
    page += String(static_cast<int>(settings_.audioGain() * 100.0F));
    page += "%</output></div>";
    page += "<small>0% is silent, 100% is normal, ";
    page += String(static_cast<int>(Config::AudioGainMax * 100.0F));
    page += "% is maximum.</small><br><button type='submit'>Save settings</button></form>";
    page += "<script>var g=document.getElementById('gain'),o=document.getElementById('gain-value');";
    page += "if(g&&o){g.oninput=function(){o.textContent=g.value+'%';}};</script>";
    page += "<h2>Battery</h2><p><small>LiPo voltage via the GPIO divider. Updates every 5 seconds.</small></p>";
    page += "<p id='battery-status' class='battery-detail'>";
    page += escapeHtml(BatteryMonitor::formatStatus(PowerMode::isUsbCableConnected()));
    page += "</p>";
    page += "<style>.battery-detail{font-size:1.35rem;font-weight:600;margin:8px 0 0}</style>";
    page += "<h2>Hardware test</h2>";
    page += "<p>Checks the SD card, tilt sensor, I2S beep, and Wi-Fi access point.</p>";
    page += "<p><small>Tilt the sensor within 5 seconds after clicking Run. A short beep is played.</small></p>";
    page += "<form class='hw-form' action='/settings/hwtest' method='post'>";
    page += "<button type='submit'>Run hardware test</button></form>";
    page += "<h2>Logs</h2><p><small>Updates automatically every 3 seconds.</small></p>";
    page += "<pre id='log-view' class='log'>";
    if (logs.length() == 0)
    {
        page += "No log entries yet.";
    }
    else
    {
        page += escapeHtml(logs);
    }
    page += "</pre>";
    page += "<script>(function(){var v=document.getElementById('log-view');";
    page += "function refreshLogs(){fetch('/settings/logs').then(function(r){return r.text();})";
    page += ".then(function(t){if(!v)return;v.textContent=t.length>0?t:'No log entries yet.';";
    page += "v.scrollTop=v.scrollHeight;}).catch(function(){});}";
    page += "refreshLogs();setInterval(refreshLogs,3000);})();</script>";
    page += FPSTR(WebAssets::BatteryRefreshScript);
    page += "<a class='back' href='/'>Back to files</a></main></body></html>";
    server_.send(200, "text/html; charset=utf-8", page);
}

void WebInterface::handleSettingsBattery()
{
    handleBatteryApi();
}

void WebInterface::handleBatteryApi()
{
    if (!BatteryMonitor::isAvailable())
    {
        server_.send(200, "application/json; charset=utf-8", "{\"ok\":false}");
        return;
    }

    const bool usbConnected = PowerMode::isUsbCableConnected();
    const uint8_t percent = BatteryMonitor::percent();
    const uint32_t voltageMv = BatteryMonitor::voltageMillivolts();
    const bool reliable = BatteryMonitor::isMeasurementReliable();

    char voltageText[12];
    snprintf(
        voltageText,
        sizeof(voltageText),
        "%lu.%02lu",
        voltageMv / 1000UL,
        (voltageMv % 1000UL) / 10UL);

    String json;
    json.reserve(220);
    json = "{\"ok\":true,\"percent\":";
    json += percent;
    json += ",\"voltage\":\"";
    json += voltageText;
    json += "\",\"state\":\"";
    json += BatteryMonitor::stateLabel();
    json += "\",\"reliable\":";
    json += reliable ? "true" : "false";
    json += ",\"charging\":";
    json += usbConnected ? "true" : "false";
    json += ",\"label\":\"";
    json += BatteryMonitor::formatDetailLine(usbConnected);
    json += "\"}";

    server_.send(200, "application/json; charset=utf-8", json);
}

void WebInterface::handleSettingsLogs()
{
    storage_.flushPendingLogs();

    String logs;
    storage_.readLog(logs, Config::MaxLogDisplaySize);
    server_.send(200, "text/plain; charset=utf-8", logs);
}

void WebInterface::handleSettingsSave()
{
    if (!server_.hasArg("ssid") || !server_.hasArg("password") || !server_.hasArg("gain"))
    {
        Log::write(storage_, "Settings", "Save rejected: incomplete form.");
        sendResultPage("Unable to save settings", "The form is incomplete.", true);
        return;
    }

    const String ssid = server_.arg("ssid");
    String password = server_.arg("password");
    if (password.length() == 0)
    {
        password = settings_.wifiPassword();
    }

    const bool wifiWillChange =
        ssid != settings_.wifiSsid() || password != settings_.wifiPassword();

    const int gainPercent = server_.arg("gain").toInt();
    const float gain = static_cast<float>(gainPercent) / 100.0F;

    audio_.stop();
    if (!settings_.updateWifiCredentials(ssid, password))
    {
        Log::write(
            storage_,
            "Settings",
            "Save rejected: invalid SSID or password length for SSID \"" + ssid + "\".");
        sendResultPage(
            "Unable to save settings",
            "The SSID must contain 1 to 32 characters and the password 8 to 63 characters.",
            true);
        return;
    }

    if (!settings_.updateAudioGain(gain))
    {
        Log::write(storage_, "Settings", "Save rejected: invalid volume level.");
        sendResultPage(
            "Unable to save settings",
            "The volume must be between 0% and 200%.",
            true);
        return;
    }

    if (!audio_.setGain(settings_.audioGain()))
    {
        Log::write(storage_, "Settings", "WARNING: volume saved but audio gain could not be applied.");
    }

    if (wifiWillChange && !restartAccessPoint())
    {
        sendResultPage(
            "Settings partially saved",
            "Wi-Fi credentials were saved on the SD card, but the access point could not be restarted. Power-cycle the NookeelBox.",
            true);
        return;
    }

    Log::write(storage_, "Settings", "Settings saved from web interface.");

    if (wifiWillChange)
    {
        sendResultPage(
            "Settings saved",
            "Wi-Fi updated. Reconnect using the new password. On your phone, you may need to forget the old network first.",
            false);
        return;
    }

    sendResultPage(
        "Settings saved",
        "Volume updated.",
        false);
}

void WebInterface::handleHardwareTest()
{
    HardwareTestItem items[HardwareTestItemCount];
    const int passedCount = HardwareTest::runWebDiagnostics(storage_, settings_, audio_, items);
    const bool allPassed = passedCount == HardwareTestItemCount;

    Log::write(
        storage_,
        "HardwareTest",
        String("Web diagnostics: ") + passedCount + "/" + HardwareTestItemCount +
            (allPassed ? " OK" : " - check wiring"));

    String page;
    page.reserve(1800);
    page = "<!doctype html><html lang='en'><head><meta charset='utf-8'>";
    page += "<meta name='viewport' content='width=device-width,initial-scale=1'><title>Hardware test</title>";
    page += "<link rel='icon' href='/logo.png' type='image/png'>";
    page += "<style>body{font-family:system-ui,sans-serif;max-width:620px;margin:40px auto;padding:0 18px;background:#f6f4ef;color:#242424}";
    page += "main{background:white;padding:24px;border-radius:16px;box-shadow:0 4px 24px #0001}";
    page += FPSTR(WebAssets::NavStyles);
    page += "h1{margin-top:0}.hw-results{list-style:none;padding:0;margin:20px 0 0}";
    page += ".hw-results li{padding:14px;border-radius:10px;margin-bottom:10px;border:1px solid #ddd}";
    page += ".hw-results li.ok{background:#edfbf3;border-color:#86d4a8}";
    page += ".hw-results li.fail{background:#fef3f2;border-color:#f2b8b5}";
    page += ".hw-results li.skip{background:#f8f4e8;border-color:#d9c78a}";
    page += ".hw-results strong{display:block;margin-bottom:4px}";
    page += ".hw-results small{color:#555;line-height:1.4}";
    page += allPassed ? ".hw-summary{color:#18794e}" : ".hw-summary{color:#b42318}";
    page += "button{border:0;border-radius:8px;padding:10px 15px;background:#252525;color:white;cursor:pointer}";
    page += "a{display:inline-block;margin-top:16px;color:#333;margin-right:16px}</style></head><body><main><nav>";
    page += FPSTR(WebAssets::NavBrand);
    page += "<a class='settings' href='/settings'>Settings</a></nav><h1>Hardware test</h1>";
    page += "<ul class='hw-results'>";

    for (int index = 0; index < HardwareTestItemCount; ++index)
    {
        const char *cssClass = items[index].skipped ? "skip" : (items[index].passed ? "ok" : "fail");
        const char *label = HardwareTest::verdictLabel(items[index]);
        page += "<li class='";
        page += cssClass;
        page += "'><strong>";
        page += escapeHtml(items[index].name);
        page += " — ";
        page += label;
        page += "</strong><small>";
        page += escapeHtml(items[index].detail);
        page += "</small></li>";
    }

    page += "</ul><p class='hw-summary'>Result: ";
    page += passedCount;
    page += "/";
    page += HardwareTestItemCount;
    page += allPassed ? " — all checks passed." : " — check the wiring.";
    page += "</p><a href='/settings'>Back to settings</a>";
    page += "<form action='/settings/hwtest' method='post' style='display:inline;margin-left:16px'>";
    page += "<button type='submit'>Run again</button></form></main></body></html>";

    server_.send(200, "text/html; charset=utf-8", page);
}

void WebInterface::sendResultPage(const String &title, const String &message, bool error)
{
    String page;
    page.reserve(700 + title.length() + message.length());
    page = "<!doctype html><html lang='en'><head><meta charset='utf-8'>";
    page += "<meta name='viewport' content='width=device-width,initial-scale=1'><title>";
    page += escapeHtml(title);
    page += "</title><link rel='icon' href='/logo.png' type='image/png'>";
    page += "<style>body{font-family:system-ui,sans-serif;max-width:600px;margin:50px auto;padding:20px;background:#f6f4ef}";
    page += "main{padding:24px;border-radius:14px;background:white;box-shadow:0 4px 24px #0001}";
    page += FPSTR(WebAssets::NavStyles);
    page += error ? "h1{color:#b42318}" : "h1{color:#18794e}";
    page += "a{display:inline-block;margin-top:12px;color:#333}</style></head><body><main><nav>";
    page += FPSTR(WebAssets::NavBrand);
    page += "</nav><h1>";
    page += escapeHtml(title);
    page += "</h1><p>";
    page += escapeHtml(message);
    page += "</p><a href='/'>Back to files</a></main></body></html>";

    server_.send(error ? 400 : 200, "text/html; charset=utf-8", page);
}

String WebInterface::escapeHtml(const String &value) const
{
    String escaped;
    escaped.reserve(value.length() + 16);

    for (size_t index = 0; index < value.length(); ++index)
    {
        switch (value[index])
        {
        case '&':
            escaped += "&amp;";
            break;
        case '<':
            escaped += "&lt;";
            break;
        case '>':
            escaped += "&gt;";
            break;
        case '"':
            escaped += "&quot;";
            break;
        case '\'':
            escaped += "&#39;";
            break;
        default:
            escaped += value[index];
            break;
        }
    }

    return escaped;
}

String WebInterface::fileDisplayName(const String &path) const
{
    String prefix = Config::Directories::Mp3;
    prefix += '/';

    if (path.startsWith(prefix))
    {
        return path.substring(prefix.length());
    }

    return path;
}
