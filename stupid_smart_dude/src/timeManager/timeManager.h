#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <time.h>

class TimeManager {
public:
    bool begin();
    bool configureTimezone(const String& timezone);
    void loop();
    bool isTimeValid() const;
    time_t getTime() const;
    time_t getLastSyncEpoch() const;
    const String& getTimezone() const { return tzString; }
    const String& getError() const { return error; }

private:
    Preferences prefs;
    String tzString;
    String error;
    bool started = false;
    bool ready = false;
    bool timeoutReported = false;
    uint32_t startMs = 0;
};

extern TimeManager Time;
