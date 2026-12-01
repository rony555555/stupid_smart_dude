#pragma once
#include "../stubs/Arduino.h"
#include <mutex>

using portMUX_TYPE = std::mutex;
#define portMUX_INITIALIZER_UNLOCKED {}
#define portENTER_CRITICAL(mux) (mux)->lock()
#define portEXIT_CRITICAL(mux) (mux)->unlock()

constexpr int OUTPUT = 1;
constexpr int LOW = 0;

namespace FakeMotor {
inline int64_t now = 0;
inline bool enabled = false;
inline bool attached = false;
inline bool attachOk = true;
inline bool writeOk = true;
inline uint32_t lastDuty = 0;
inline void (*duringWrite)() = nullptr;
}

inline void pinMode(uint8_t, int) {}
inline void digitalWrite(uint8_t, int level) { FakeMotor::enabled = level != 0; }
inline bool ledcAttach(uint8_t, uint32_t, uint8_t) {
    FakeMotor::attached = FakeMotor::attachOk;
    return FakeMotor::attachOk;
}
inline bool ledcWrite(uint8_t, uint32_t duty) {
    if (FakeMotor::duringWrite) {
        auto callback = FakeMotor::duringWrite;
        FakeMotor::duringWrite = nullptr;
        callback();
    }
    if (!FakeMotor::writeOk) return false;
    FakeMotor::lastDuty = duty;
    return true;
}
inline bool ledcDetach(uint8_t) {
    FakeMotor::attached = false;
    return true;
}
