#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace Validation {
constexpr uint16_t MAX_DURATION = 120;
constexpr size_t MAX_SCHEDULES = 32;

inline bool unsignedNumber(const char* text, uint32_t max, uint32_t& result) {
    if (!text || !*text) return false;
    uint32_t value = 0;
    for (const char* p = text; *p; ++p) {
        if (*p < '0' || *p > '9') return false;
        uint32_t digit = static_cast<uint32_t>(*p - '0');
        if (digit > max || value > (max - digit) / 10) return false;
        value = value * 10 + digit;
    }
    result = value;
    return true;
}

inline bool duration(uint32_t minutes) {
    return minutes >= 1 && minutes <= MAX_DURATION;
}

inline bool timeOfDay(const char* text, uint16_t& minutes) {
    if (!text) return false;
    size_t size = strlen(text);
    if (size != 4 && size != 5) return false;
    size_t colon = size - 3;
    if (text[colon] != ':') return false;
    char hours[3] = {text[0], colon == 2 ? text[1] : '\0', '\0'};
    uint32_t h, m;
    if (!unsignedNumber(hours, 23, h) || !unsignedNumber(text + colon + 1, 59, m)) return false;
    minutes = static_cast<uint16_t>(h * 60 + m);
    return true;
}
}
