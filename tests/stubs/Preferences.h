#pragma once
#include "Arduino.h"
#include <map>

namespace FakeNvs {
inline std::map<std::string, std::string> values;
inline bool failOpen = false;
inline bool failWrite = false;
inline void reset() { values.clear(); failOpen = false; failWrite = false; }
}

class Preferences {
public:
    bool begin(const char*, bool) { return !FakeNvs::failOpen; }
    bool isKey(const char* key) { return FakeNvs::values.count(key) != 0; }
    int getInt(const char* key, int fallback) {
        auto it = FakeNvs::values.find(key);
        return it == FakeNvs::values.end() ? fallback : std::stoi(it->second);
    }
    String getString(const char* key, const char* fallback) {
        auto it = FakeNvs::values.find(key);
        return it == FakeNvs::values.end() ? String(fallback) : String(it->second);
    }
    size_t putString(const char* key, const String& value) {
        if (FakeNvs::failWrite) return 0;
        FakeNvs::values[key] = value.c_str();
        return value.length();
    }
};
