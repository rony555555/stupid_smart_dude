#pragma once
#include <stdint.h>
#include "validation.h"

namespace Control {
enum class Phase { Idle, Preparing, MovingOut, Active, Returning, Settling, Fault };
enum class Result { Started, Extended, Unchanged, Cancelled, Busy, Invalid, Fault };
enum class Action { None, Enable, Outward, Stop, Homeward, Disable };

class Timer {
public:
    Phase phase = Phase::Idle;
    uint32_t revision = 0;

    uint32_t remainingMs(uint32_t now) const {
        if (phase == Phase::Preparing || phase == Phase::MovingOut) return durationMs;
        if (phase != Phase::Active || reached(now, deadline)) return 0;
        return deadline - now;
    }

    Result start(uint32_t minutes, uint32_t now) {
        if (!Validation::duration(minutes)) return Result::Invalid;
        if (phase == Phase::Fault) return Result::Fault;
        uint32_t requested = minutes * 60000UL;
        if (phase == Phase::Active) {
            if (reached(now, deadline)) return Result::Busy;
            if (requested <= remainingMs(now)) return Result::Unchanged;
            deadline = now + requested;
            ++revision;
            return Result::Extended;
        }
        if (phase != Phase::Idle) return Result::Busy;
        durationMs = requested;
        phase = Phase::Preparing;
        pending = Action::Enable;
        deadline = now + 1000;
        ++revision;
        return Result::Started;
    }

    Result cancel(uint32_t now) {
        if (phase == Phase::Fault) return Result::Fault;
        if (phase == Phase::Idle) return Result::Unchanged;
        if (phase != Phase::Active) return Result::Busy;
        phase = Phase::Returning;
        deadline = now + 1400;
        pending = Action::Homeward;
        ++revision;
        return Result::Cancelled;
    }

    Action tick(uint32_t now) {
        if (pending != Action::None) {
            Action action = pending;
            pending = Action::None;
            return action;
        }
        if (phase == Phase::Idle || phase == Phase::Fault || !reached(now, deadline)) return Action::None;
        ++revision;
        switch (phase) {
            case Phase::Preparing:
                phase = Phase::MovingOut;
                deadline = now + 1300;
                return Action::Outward;
            case Phase::MovingOut:
                phase = Phase::Active;
                deadline = now + durationMs;
                return Action::Stop;
            case Phase::Active:
                phase = Phase::Returning;
                deadline = now + 1400;
                return Action::Homeward;
            case Phase::Returning:
                phase = Phase::Settling;
                deadline = now + 1020;
                return Action::Stop;
            case Phase::Settling:
                phase = Phase::Idle;
                return Action::Disable;
            default:
                return Action::None;
        }
    }

    void fail() {
        phase = Phase::Fault;
        pending = Action::None;
        ++revision;
    }

    const char* state() const {
        switch (phase) {
            case Phase::Idle: return "idle";
            case Phase::Preparing: return "preparing";
            case Phase::MovingOut: return "moving";
            case Phase::Active: return "active";
            case Phase::Returning: return "returning";
            case Phase::Settling: return "settling";
            default: return "fault";
        }
    }

private:
    uint32_t deadline = 0;
    uint32_t durationMs = 0;
    Action pending = Action::None;
    static bool reached(uint32_t now, uint32_t target) {
        return static_cast<int32_t>(now - target) >= 0;
    }
};

// A civil-minute high-water mark suppresses repeats after backward clock changes.
class ScheduleClock {
public:
    bool advance(int year, int dayOfYear, int minuteOfDay) {
        int64_t value = minute(year, dayOfYear, minuteOfDay);
        if (last < 0) {
            last = value;
            return false;
        }
        if (value <= last) return false;
        last = value;
        return true;
    }
    bool isFuture(int year, int dayOfYear, int minuteOfDay) const {
        return minute(year, dayOfYear, minuteOfDay) > last;
    }
private:
    int64_t last = -1;
    static int64_t minute(int year, int dayOfYear, int minuteOfDay) {
        return (static_cast<int64_t>(year) * 366 + dayOfYear) * 1440 + minuteOfDay;
    }
};
}
