#include <WiFi.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <Adafruit_NeoPixel.h>
#include <esp_system.h>
#include <esp_timer.h>
#include "src/data/data.h"
#include "src/timeManager/timeManager.h"
#include "src/motor/motor.h"
#include "src/control/timer.h"
#include "src/web/web.h"
#include "src/web/form.h"
#include "src/activity/history.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

constexpr uint8_t SERVO_PIN = 17;
constexpr uint8_t SERVO_EN_PIN = 20;
constexpr uint16_t SERVO_MIN_US = 1350;
constexpr uint16_t SERVO_MID_US = 1500;
constexpr uint16_t SERVO_MAX_US = 1650;
constexpr char HOSTNAME[] = "stupid-smart-dude";

Control::Timer dudeTimer;
Control::ScheduleClock scheduleClock;
Adafruit_NeoPixel pixel(1, 48, NEO_GRB + NEO_KHZ800);
String bootId;
bool configured = false;
bool otaStarted = false;
bool webStarted = false;
bool mdnsStarted = false;
String deviceError;
Activity::History activity;
Activity::Completion completion;

void recordEvent(const String& message, Activity::Level level = Activity::Level::Info, bool notify = false) {
    if (!activity.add(Time.getTime(), esp_timer_get_time() / 1000000ULL, level, notify, message.c_str())) {
        Serial.println("Activity event rejected: invalid message or event ID exhausted");
        deviceError = "Activity history could not record an event; check serial log";
    }
}

void recordTimerCommand(Control::Result result, uint32_t duration, bool scheduled) {
    completion.command(result);
    String source = scheduled ? "Scheduled timer" : "Manual timer";
    if (result == Control::Result::Started) recordEvent(source + " started: " + String(duration) + " minutes; preparing motor.");
    if (result == Control::Result::Extended) recordEvent(source + " extended to " + String(duration) + " minutes remaining.");
    if (result == Control::Result::Cancelled) recordEvent("Timer cancelled manually; return movement requested.");
    if (scheduled && result == Control::Result::Unchanged) recordEvent("Scheduled timer left unchanged: existing remaining time is longer.");
}

String historyJson() {
    String response;
    if (!response.reserve(256 + activity.size() * 400)) return "";
    response = "{\"bootId\":" + jsonString(bootId) + ",\"latestId\":" + String(activity.latestId()) + ",\"events\":[";
    for (size_t i = 0; i < activity.size(); ++i) {
        const auto& event = *activity.newest(i);
        if (i) response += ',';
        char timestamp[32] = "";
        if (event.epoch) {
            time_t epoch = event.epoch;
            struct tm local;
            localtime_r(&epoch, &local);
            strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &local);
        }
        const char* level = event.level == Activity::Level::Error ? "error" :
            event.level == Activity::Level::Warning ? "warning" : "info";
        response += "{\"id\":" + String(event.id) + ",\"time\":" + jsonString(timestamp);
        response += ",\"uptimeSeconds\":" + String(static_cast<unsigned long long>(event.uptimeSeconds));
        response += ",\"level\":" + jsonString(level) + ",\"notify\":" + (event.notify ? "true" : "false");
        response += ",\"message\":" + jsonString(event.message) + "}";
    }
    return response + "]}";
}

String version(uint32_t revision) {
    return bootId + "-" + String(revision);
}

void reportMotorFault() {
    Motor::disable();
    dudeTimer.fail();
    deviceError = Motor::error();
    Serial.println(deviceError);
    recordEvent(deviceError, Activity::Level::Error, true);
}

void serviceDudeTimer() {
    if (dudeTimer.phase == Control::Phase::Fault) return;
    if (Motor::fault() != Motor::Fault::None) {
        reportMotorFault();
        return;
    }
    Control::Phase before = dudeTimer.phase;
    Control::Action action = dudeTimer.tick(millis());
    bool ok = true;
    switch (action) {
        case Control::Action::Enable: ok = Motor::enable(); break;
        case Control::Action::Outward: ok = Motor::ccw(); break;
        case Control::Action::Stop: ok = Motor::stop(); break;
        case Control::Action::Homeward: ok = Motor::cw(); break;
        case Control::Action::Disable: Motor::disable(); break;
        default: break;
    }
    if (!ok || Motor::fault() != Motor::Fault::None) {
        reportMotorFault();
        return;
    }
    if (before == Control::Phase::MovingOut && dudeTimer.phase == Control::Phase::Active) {
        recordEvent("Outward movement finished; countdown is active.");
    }
    if (before == Control::Phase::Active && dudeTimer.phase == Control::Phase::Returning) {
        recordEvent("Countdown elapsed; programmed return movement started.");
    }
    if (action == Control::Action::Disable && ok) {
        bool normal = completion.normal(before, dudeTimer.phase);
        recordEvent(normal ? "Timer completed; programmed return sequence finished." :
                             "Cancelled timer: programmed return sequence finished.",
                    Activity::Level::Info, normal);
    }
    if (action != Control::Action::None) Serial.printf("Timer state: %s\n", dudeTimer.state());
}

String nextSchedule(time_t now) {
    if (!now || !Data.isReady()) return "null";
    time_t next = 0;
    int nextIndex = -1;
    for (int i = 0; i < Data.getScheduleCount(); ++i) {
        ScheduleItem item = Data.getSchedule(i);
        if (!item.enabled) continue;
        uint16_t minute;
        if (!Validation::timeOfDay(item.timeOfDay.c_str(), minute)) continue;
        for (int day = 0; day < 3; ++day) {
            struct tm local;
            localtime_r(&now, &local);
            local.tm_mday += day;
            local.tm_hour = minute / 60;
            local.tm_min = minute % 60;
            local.tm_sec = 0;
            local.tm_isdst = -1;
            time_t candidate = mktime(&local);
            if (candidate <= now || local.tm_hour != minute / 60 || local.tm_min != minute % 60 ||
                !scheduleClock.isFuture(local.tm_year, local.tm_yday, minute)) continue;
            if (!next || candidate < next) {
                next = candidate;
                nextIndex = i;
            }
            break;
        }
    }
    if (nextIndex < 0) return "null";
    struct tm local;
    localtime_r(&next, &local);
    char display[32];
    strftime(display, sizeof(display), "%a %d %b, %H:%M", &local);
    return "{\"label\":" + jsonString(display) + ",\"duration\":" +
        String(Data.getSchedule(nextIndex).duration) + "}";
}

String statusJson() {
    time_t now = Time.getTime();
    char clock[32] = "";
    char endsAt[24] = "";
    if (now) {
        struct tm local;
        localtime_r(&now, &local);
        strftime(clock, sizeof(clock), "%Y-%m-%d %H:%M:%S", &local);
        if (dudeTimer.phase == Control::Phase::Active) {
            time_t end = now + (dudeTimer.remainingMs(millis()) + 999) / 1000;
            localtime_r(&end, &local);
            strftime(endsAt, sizeof(endsAt), "%H:%M:%S", &local);
        }
    }
    String response;
    response.reserve(4096);
    response = "{\"state\":" + jsonString(dudeTimer.state());
    response += ",\"timerRevision\":" + jsonString(version(dudeTimer.revision));
    response += ",\"scheduleRevision\":" + jsonString(version(Data.getRevision()));
    response += ",\"bootId\":" + jsonString(bootId);
    response += ",\"activityLatestId\":" + String(activity.latestId());
    response += ",\"remainingSeconds\":" + String((dudeTimer.remainingMs(millis()) + 999) / 1000);
    response += ",\"epoch\":" + String(static_cast<long long>(now));
    response += ",\"clock\":" + jsonString(clock);
    response += ",\"endsAt\":" + jsonString(endsAt);
    response += ",\"timezone\":" + jsonString(Time.getTimezone());
    response += ",\"lastSync\":" + String(static_cast<long long>(Time.getLastSyncEpoch()));
    response += ",\"timeError\":" + jsonString(Time.getError());
    response += ",\"storageReady\":" + String(Data.isReady() ? "true" : "false");
    response += ",\"storageError\":" + jsonString(Data.getError());
    response += ",\"deviceError\":" + jsonString(deviceError);
    response += ",\"ip\":" + jsonString(WiFi.localIP().toString());
    response += ",\"rssi\":" + String(WiFi.RSSI());
    response += ",\"uptimeSeconds\":" + String(millis() / 1000);
    response += ",\"otaReady\":" + String(otaStarted ? "true" : "false");
    response += ",\"nextSchedule\":" + nextSchedule(now);
    response += ",\"schedules\":[";
    for (int i = 0; i < Data.getScheduleCount(); ++i) {
        ScheduleItem item = Data.getSchedule(i);
        if (i) response += ',';
        response += "{\"index\":" + String(i) + ",\"time\":" + jsonString(item.timeOfDay);
        response += ",\"duration\":" + String(item.duration);
        response += ",\"enabled\":" + String(item.enabled ? "true" : "false") + "}";
    }
    return response + "]}";
}

void handleApi(WebRequest& request) {
    if (!request.post) {
        if (strcmp(request.path, "/api/status") == 0) request.response = statusJson();
        else if (strcmp(request.path, "/api/history") == 0) {
            request.response = historyJson();
            if (request.response.isEmpty()) webError(request, "503 Service Unavailable", "Not enough memory to read activity history");
        }
        else webError(request, "404 Not Found", "Unknown API route");
        return;
    }
    Form form;
    if (!form.parse(request.body) || !form.get("revision")) {
        webError(request, "400 Bad Request", "Invalid fields or missing revision");
        return;
    }
    bool start = strcmp(request.path, "/api/timer/start") == 0;
    bool cancel = strcmp(request.path, "/api/timer/cancel") == 0;
    bool add = strcmp(request.path, "/api/schedules/add") == 0;
    bool update = strcmp(request.path, "/api/schedules/update") == 0;
    bool remove = strcmp(request.path, "/api/schedules/delete") == 0;
    if (!start && !cancel && !add && !update && !remove) {
        webError(request, "404 Not Found", "Unknown API route");
        return;
    }
    String current = version(start || cancel ? dudeTimer.revision : Data.getRevision());
    if (current != form.get("revision")) {
        webError(request, "409 Conflict", "Device state changed. Refresh and review before trying again.");
        return;
    }
    uint32_t duration = 0;
    if ((start || add || update) &&
        (!Validation::unsignedNumber(form.get("duration"), Validation::MAX_DURATION, duration) ||
         !Validation::duration(duration))) {
        webError(request, "400 Bad Request", "Duration must be a whole number from 1 to 120");
        return;
    }
    if (start || cancel) {
        if (form.size() != (start ? 2U : 1U)) {
            webError(request, "400 Bad Request", "Unexpected fields");
            return;
        }
        serviceDudeTimer();
        Control::Result result = start ? dudeTimer.start(duration, millis()) : dudeTimer.cancel(millis());
        recordTimerCommand(result, duration, false);
        serviceDudeTimer();
        if (result == Control::Result::Fault || dudeTimer.phase == Control::Phase::Fault) {
            webError(request, "503 Service Unavailable", "Motor fault; check hardware before restarting");
        } else if (result == Control::Result::Busy) {
            webError(request, "409 Conflict", "Motor is moving. Wait until it finishes before sending another command.");
        } else {
            const char* outcome = result == Control::Result::Unchanged ? "unchanged" :
                result == Control::Result::Extended ? "extended" :
                result == Control::Result::Cancelled ? "cancelled" : "started";
            request.response = "{\"result\":" + jsonString(outcome) + "}";
        }
        return;
    }
    if (!Data.isReady()) {
        webError(request, "503 Service Unavailable", Data.getError());
        return;
    }
    if (form.size() != (add ? 4U : update ? 5U : 2U)) {
        webError(request, "400 Bad Request", "Unexpected fields");
        return;
    }
    uint32_t index = 0;
    if ((update || remove) && (!Validation::unsignedNumber(form.get("index"), Validation::MAX_SCHEDULES - 1, index) ||
                              !Data.isValidScheduleIndex(index))) {
        webError(request, "400 Bad Request", "Invalid schedule index");
        return;
    }
    bool saved;
    bool recoveringStorage = !Data.getError().isEmpty();
    String scheduleTime = remove ? Data.getSchedule(index).timeOfDay : String(form.get("time"));
    if (remove) {
        saved = Data.removeSchedule(index);
    } else {
        uint16_t minute;
        const char* time = form.get("time");
        const char* enabled = form.get("enabled");
        if (!Validation::timeOfDay(time, minute) || !enabled || (strcmp(enabled, "0") && strcmp(enabled, "1"))) {
            webError(request, "400 Bad Request", "Use a valid HH:MM time and enabled=0 or enabled=1");
            return;
        }
        if (add && Data.getScheduleCount() >= static_cast<int>(Validation::MAX_SCHEDULES)) {
            webError(request, "400 Bad Request", "Maximum 32 schedules");
            return;
        }
        saved = add ? Data.addSchedule(time, duration, enabled[0] == '1') :
            Data.updateSchedule(index, time, duration, enabled[0] == '1');
    }
    if (saved) {
        String change = remove ? "deleted" : add ? "added" : "updated";
        String description = "Routine " + scheduleTime + " " + change;
        if (!remove) description += ": " + String(duration) + " minutes, " + (strcmp(form.get("enabled"), "1") == 0 ? "enabled" : "disabled");
        recordEvent(description + "; saved to device flash.");
        if (recoveringStorage) recordEvent("Schedule storage recovered; save succeeded.");
        request.response = "{\"result\":\"saved\"}";
    } else {
        recordEvent("Schedule save failed: " + Data.getError(), Activity::Level::Error, true);
        webError(request, "500 Internal Server Error", Data.getError());
    }
}

void serviceActivityHealth() {
    static bool paused = false;
    static time_t lastSync = 0;
    static bool scanned = false;
    static uint32_t scheduleRevision = 0;
    static bool hasEnabledSchedules = false;
    if (!scanned || scheduleRevision != Data.getRevision()) {
        hasEnabledSchedules = false;
        for (int i = 0; i < Data.getScheduleCount(); ++i) {
            if (Data.getSchedule(i).enabled) { hasEnabledSchedules = true; break; }
        }
        scanned = true;
        scheduleRevision = Data.getRevision();
    }
    bool nowPaused = Data.isReady() && hasEnabledSchedules && !Time.isTimeValid();
    if (nowPaused != paused) {
        recordEvent(nowPaused ? "Daily schedules paused: waiting for a valid device clock." :
                    Time.isTimeValid() ? "Device clock is valid; daily scheduling is available." :
                    "Clock-related scheduling pause cleared: no enabled routines.",
                    nowPaused ? Activity::Level::Warning : Activity::Level::Info, nowPaused);
        paused = nowPaused;
    }
    time_t sync = Time.getLastSyncEpoch();
    if (sync && sync != lastSync) {
        recordEvent("Device clock synchronized with NTP.");
        lastSync = sync;
    }
}

void checkAndRunSchedules() {
    time_t now = Time.getTime();
    if (!now || !Data.isReady()) return;
    struct tm local;
    localtime_r(&now, &local);
    int minute = local.tm_hour * 60 + local.tm_min;
    if (!scheduleClock.advance(local.tm_year, local.tm_yday, minute)) return;
    uint16_t duration = 0;
    for (int i = 0; i < Data.getScheduleCount(); ++i) {
        ScheduleItem item = Data.getSchedule(i);
        uint16_t scheduled;
        if (item.enabled && Validation::timeOfDay(item.timeOfDay.c_str(), scheduled) && scheduled == minute) {
            if (item.duration > duration) duration = item.duration;
        }
    }
    if (duration) {
        serviceDudeTimer();
        Control::Result result = dudeTimer.start(duration, millis());
        recordTimerCommand(result, duration, true);
        Serial.printf("Scheduled timer: %u minutes, result %u\n", duration, static_cast<unsigned>(result));
        if (result == Control::Result::Busy || result == Control::Result::Fault) {
            recordEvent("Daily schedule skipped: motor is moving or faulted.", Activity::Level::Warning, true);
        }
    }
}

void maintainWiFi() {
    static uint32_t lastAttempt = 0;
    static bool connected = false;
    bool online = WiFi.status() == WL_CONNECTED;
    if (online && !connected) {
        recordEvent("Device connected to home Wi-Fi.");
        Serial.println("Web app: https://stupid-smart-dude.local");
        Serial.print("Device IP (HTTPS by IP requires a matching certificate): ");
        Serial.println(WiFi.localIP());
        mdnsStarted = MDNS.begin(HOSTNAME);
        if (mdnsStarted) {
            MDNS.addService("https", "tcp", 443);
            MDNS.enableArduino(3232, true);
        } else Serial.println("mDNS failed; access by printed IP requires that IP in the TLS certificate");
    }
    if (!online && connected) {
        recordEvent("Device lost its Wi-Fi connection.", Activity::Level::Warning);
        if (mdnsStarted) {
            MDNS.end();
            mdnsStarted = false;
        }
    }
    connected = online;
    if (online || millis() - lastAttempt < 10000) return;
    lastAttempt = millis();
    Serial.println("Retrying Wi-Fi using DHCP");
    WiFi.reconnect();
}

void serviceOTA() {
    bool allowed = WiFi.status() == WL_CONNECTED && dudeTimer.phase == Control::Phase::Idle;
    if (!allowed) {
        if (otaStarted) ArduinoOTA.end();
        otaStarted = false;
        return;
    }
    if (!otaStarted) {
        ArduinoOTA.begin();
        otaStarted = true;
    }
    ArduinoOTA.handle();
}

void serviceLed() {
    if (dudeTimer.phase != Control::Phase::Idle && dudeTimer.phase != Control::Phase::Fault) return;
    static uint32_t lastBlink = 0;
    static bool lit = false;
    uint32_t now = millis();
    if (lit && now - lastBlink >= 80) {
        pixel.clear();
        pixel.show();
        lit = false;
    }
    if (!lit && now - lastBlink >= 5000) {
        pixel.setPixelColor(0, Time.isTimeValid() ? pixel.Color(0, 5, 0) : pixel.Color(8, 2, 0));
        pixel.show();
        lastBlink = now;
        lit = true;
    }
}

void setup() {
    Serial.begin(115200);
    bool motorReady = Motor::init(SERVO_PIN, SERVO_EN_PIN, SERVO_MIN_US, SERVO_MID_US, SERVO_MAX_US);
    pixel.begin();
    pixel.setBrightness(100);
    pixel.clear();
    pixel.show();
    char identifier[33];
    snprintf(identifier, sizeof(identifier), "%08lx%08lx%08lx%08lx",
             static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()),
             static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()));
    bootId = identifier;
    configured = strlen(APP_ACCESS_KEY) >= 24 && strlen(APP_ACCESS_KEY) <= 96 &&
        strlen(OTA_PASSWORD) >= 16 && strcmp(APP_ACCESS_KEY, OTA_PASSWORD) != 0 &&
        !String(APP_ACCESS_KEY).startsWith("REPLACE_") && !String(OTA_PASSWORD).startsWith("REPLACE_") &&
        !String(WIFI_SSID).startsWith("YOUR_") && strlen(WIFI_SSID) > 0;
    if (!configured) {
        Serial.println("SETUP REQUIRED: configure secrets.h with Wi-Fi, a 24+ character app key and a separate 16+ character OTA password. Motor remains disabled.");
        return;
    }
    recordEvent("Device booted; activity history starts here. Interrupted timers are not resumed.");
    if (!motorReady) reportMotorFault();
    if (!Data.begin()) recordEvent("Schedule load failed: " + Data.getError(), Activity::Level::Error, true);
    else recordEvent("Loaded " + String(Data.getScheduleCount()) + " saved daily routines.");
    Data.printAllSchedules();
    if (!Time.begin()) recordEvent("Clock setup failed: " + Time.getError(), Activity::Level::Error);
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(HOSTNAME);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    ArduinoOTA.setHostname(HOSTNAME);
    ArduinoOTA.setMdnsEnabled(false);
    ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.onStart([]() {
        Motor::disable();
        Serial.println("OTA update started; schedules pause during upload");
        recordEvent("Firmware update started; scheduling is paused during upload.", Activity::Level::Warning, true);
    });
    ArduinoOTA.onEnd([]() { Serial.println("OTA complete; rebooting without resuming timers"); });
    ArduinoOTA.onError([](ota_error_t error) {
        Serial.printf("OTA error: %u\n", static_cast<unsigned>(error));
        recordEvent("Firmware update failed, error " + String(static_cast<unsigned>(error)) + "; device loop will resume.", Activity::Level::Error);
    });
    webStarted = Web.begin(APP_ACCESS_KEY, handleApi);
    if (!webStarted) deviceError = "Web server failed to start; check serial log";
}

void loop() {
    if (!configured) {
        delay(100);
        return;
    }
    serviceDudeTimer();
    maintainWiFi();
    Time.loop();
    serviceActivityHealth();
    checkAndRunSchedules();
    serviceDudeTimer();
    Web.loop();
    serviceOTA();
    serviceLed();
    delay(2);
}
