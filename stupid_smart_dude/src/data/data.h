#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <vector>
#include "../control/validation.h"

struct ScheduleItem {
    String timeOfDay;
    uint16_t duration;
    bool enabled;
};

class DataManager {
public:
    bool begin();
    bool addSchedule(String timeOfDay, uint16_t duration, bool enabled);
    bool updateSchedule(int index, String timeOfDay, uint16_t duration, bool enabled);
    bool removeSchedule(int index);
    ScheduleItem getSchedule(int index) const;
    int getScheduleCount() const;
    bool isValidScheduleIndex(int index) const;
    bool isReady() const { return ready; }
    uint32_t getRevision() const { return revision; }
    const String& getError() const { return error; }
    void printAllSchedules() const;

private:
    Preferences prefs;
    std::vector<ScheduleItem> schedules;
    bool ready = false;
    uint32_t revision = 0;
    String error;
    bool fail(const char* message);
    bool loadSchedules();
    bool saveSchedules(const std::vector<ScheduleItem>& next);
    bool parseSchedule(const String& data, ScheduleItem& item);
    bool makeSchedule(const String& time, uint16_t duration, bool enabled, ScheduleItem& item);
};

extern DataManager Data;
