#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "../control/timer.h"

namespace Activity {
constexpr size_t CAPACITY = 100;
enum class Level { Info, Warning, Error };

struct Event {
    uint32_t id = 0;
    int64_t epoch = 0;
    uint64_t uptimeSeconds = 0;
    Level level = Level::Info;
    bool notify = false;
    char message[160]{};
};

class History {
public:
    bool add(int64_t epoch, uint64_t uptimeSeconds, Level level, bool notify, const char* message) {
        if (!message || !*message || strlen(message) >= sizeof(Event::message) || latest == UINT32_MAX) return false;
        Event& event = events[head];
        event.id = ++latest;
        event.epoch = epoch;
        event.uptimeSeconds = uptimeSeconds;
        event.level = level;
        event.notify = notify;
        strcpy(event.message, message);
        head = (head + 1) % CAPACITY;
        if (count < CAPACITY) ++count;
        return true;
    }
    size_t size() const { return count; }
    uint32_t latestId() const { return latest; }
    const Event* newest(size_t offset) const {
        if (offset >= count) return nullptr;
        return &events[(head + CAPACITY - 1 - offset) % CAPACITY];
    }
private:
    Event events[CAPACITY]{};
    size_t head = 0;
    size_t count = 0;
    uint32_t latest = 0;
};

class Completion {
public:
    void command(Control::Result result) {
        if (result == Control::Result::Started) cancelled = false;
        if (result == Control::Result::Cancelled) cancelled = true;
    }
    bool normal(Control::Phase before, Control::Phase after) const {
        return !cancelled && before == Control::Phase::Settling && after == Control::Phase::Idle;
    }
private:
    bool cancelled = false;
};
}
