#include "timeManager.h"
#include <WiFi.h>
#include <atomic>
#include <esp_sntp.h>

TimeManager Time;
static std::atomic<time_t> lastSync{0};

bool TimeManager::configureTimezone(const String& timezone) {
    if (!ready || timezone.isEmpty() || timezone.length() > 80) {
        Serial.println("Timezone update rejected: storage unavailable or invalid timezone length");
        return false;
    }
    if (timezone != tzString && prefs.putString("tz", timezone) != timezone.length()) {
        error = "Cannot save timezone";
        Serial.println(error);
        return false;
    }
    tzString = timezone;
    setenv("TZ", tzString.c_str(), 1);
    tzset();
    return true;
}

bool TimeManager::begin() {
    if (!prefs.begin("time_store", false)) {
        error = "Cannot open timezone storage";
        Serial.println(error);
        return false;
    }
    tzString = prefs.getString("tz", "");
    if (tzString.isEmpty()) {
        tzString = "IST-2IDT,M3.4.4/26,M10.5.0";
        if (prefs.putString("tz", tzString) != tzString.length()) {
            error = "Cannot save timezone";
            Serial.println(error);
            return false;
        }
    }
    setenv("TZ", tzString.c_str(), 1);
    tzset();
    sntp_set_time_sync_notification_cb([](struct timeval* tv) {
        if (tv->tv_sec >= 978307200) lastSync.store(tv->tv_sec);
    });
    ready = true;
    return true;
}

void TimeManager::loop() {
    if (!ready) return;
    if (!started && WiFi.status() == WL_CONNECTED) {
        configTzTime(tzString.c_str(), "pool.ntp.org", "time.nist.gov");
        sntp_set_sync_interval(6UL * 3600UL * 1000UL);
        startMs = millis();
        started = true;
        Serial.println("NTP synchronization started");
    }
    if (started && !isTimeValid() && !timeoutReported && millis() - startMs >= 12000) {
        error = "Waiting for NTP; daily schedules are paused";
        Serial.println(error);
        timeoutReported = true;
    }
    if (isTimeValid()) error = "";
}

bool TimeManager::isTimeValid() const { return lastSync.load() != 0; }
time_t TimeManager::getTime() const { return isTimeValid() ? time(nullptr) : 0; }
time_t TimeManager::getLastSyncEpoch() const { return lastSync.load(); }
