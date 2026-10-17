#include "data.h"

DataManager Data;

bool DataManager::fail(const char* message) {
    error = message;
    Serial.printf("Schedule storage: %s\n", message);
    return false;
}

bool DataManager::begin() {
    ready = false;
    schedules.clear();
    if (!prefs.begin("data_store", false)) return fail("Cannot open schedule storage");
    ready = loadSchedules();
    return ready;
}

bool DataManager::makeSchedule(const String& time, uint16_t duration, bool enabled, ScheduleItem& item) {
    uint16_t minutes;
    if (!Validation::timeOfDay(time.c_str(), minutes) || !Validation::duration(duration)) {
        return fail("Invalid time or duration");
    }
    char normalized[6];
    snprintf(normalized, sizeof(normalized), "%02u:%02u", minutes / 60, minutes % 60);
    item = {normalized, duration, enabled};
    return true;
}

bool DataManager::parseSchedule(const String& data, ScheduleItem& item) {
    int first = data.indexOf(',');
    int second = data.indexOf(',', first + 1);
    if (first < 0 || second < 0 || data.indexOf(',', second + 1) >= 0) return fail("Corrupt saved schedule");
    uint32_t duration;
    String enabled = data.substring(second + 1);
    if ((enabled != "0" && enabled != "1") ||
        !Validation::unsignedNumber(data.substring(first + 1, second).c_str(), Validation::MAX_DURATION, duration)) {
        return fail("Corrupt saved schedule");
    }
    return makeSchedule(data.substring(0, first), duration, enabled == "1", item);
}

bool DataManager::loadSchedules() {
    std::vector<ScheduleItem> loaded;
    if (prefs.isKey("schedules_v1")) {
        String saved = prefs.getString("schedules_v1", "");
        if (!saved.startsWith("v1\n") || saved.length() > 1024) return fail("Invalid schedule snapshot");
        int start = 3;
        while (start < static_cast<int>(saved.length())) {
            int end = saved.indexOf('\n', start);
            ScheduleItem item;
            if (end < 0 || loaded.size() >= Validation::MAX_SCHEDULES) return fail("Invalid schedule snapshot");
            if (!parseSchedule(saved.substring(start, end), item)) return false;
            loaded.push_back(item);
            start = end + 1;
        }
    } else {
        int count = prefs.getInt("count", 0);
        if (count < 0 || count > static_cast<int>(Validation::MAX_SCHEDULES)) return fail("Invalid legacy schedule count");
        for (int i = 0; i < count; ++i) {
            ScheduleItem item;
            String key = "s" + String(i);
            if (!parseSchedule(prefs.getString(key.c_str(), ""), item)) return false;
            loaded.push_back(item);
        }
    }
    schedules = loaded;
    error = "";
    return true;
}

bool DataManager::saveSchedules(const std::vector<ScheduleItem>& next) {
    if (!ready) return fail("Storage unavailable; saved data has not been overwritten");
    if (next.size() > Validation::MAX_SCHEDULES) return fail("Maximum 32 schedules");
    String snapshot = "v1\n";
    for (const auto& item : next) {
        snapshot += item.timeOfDay + "," + String(item.duration) + "," + (item.enabled ? "1\n" : "0\n");
    }
    // One NVS value commits the whole list; legacy keys remain available for recovery.
    if (prefs.putString("schedules_v1", snapshot) != snapshot.length()) return fail("Failed to save schedules");
    schedules = next;
    ++revision;
    error = "";
    return true;
}

bool DataManager::addSchedule(String timeOfDay, uint16_t duration, bool enabled) {
    ScheduleItem item;
    if (!makeSchedule(timeOfDay, duration, enabled, item)) return false;
    auto next = schedules;
    next.push_back(item);
    return saveSchedules(next);
}

bool DataManager::updateSchedule(int index, String timeOfDay, uint16_t duration, bool enabled) {
    if (!isValidScheduleIndex(index)) return fail("Schedule no longer exists");
    ScheduleItem item;
    if (!makeSchedule(timeOfDay, duration, enabled, item)) return false;
    auto next = schedules;
    next[index] = item;
    return saveSchedules(next);
}

bool DataManager::removeSchedule(int index) {
    if (!isValidScheduleIndex(index)) return fail("Schedule no longer exists");
    auto next = schedules;
    next.erase(next.begin() + index);
    return saveSchedules(next);
}

ScheduleItem DataManager::getSchedule(int index) const {
    if (!isValidScheduleIndex(index)) {
        Serial.println("Invalid schedule read");
        return {"00:00", 0, false};
    }
    return schedules[index];
}

int DataManager::getScheduleCount() const { return static_cast<int>(schedules.size()); }

bool DataManager::isValidScheduleIndex(int index) const {
    return index >= 0 && index < getScheduleCount();
}

void DataManager::printAllSchedules() const {
    for (int i = 0; i < getScheduleCount(); ++i) {
        const auto& item = schedules[i];
        Serial.printf("[%d] %s, %u minutes, %s\n", i, item.timeOfDay.c_str(), item.duration, item.enabled ? "enabled" : "disabled");
    }
}
