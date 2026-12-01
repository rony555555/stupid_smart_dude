#pragma once
#include <Arduino.h>

using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
constexpr esp_err_t ESP_FAIL = -1;
constexpr esp_err_t ESP_ERR_INVALID_STATE = 1;
constexpr int ESP_TIMER_TASK = 0;

struct esp_timer_create_args_t {
    void (*callback)(void*) = nullptr;
    void* arg = nullptr;
    int dispatch_method = ESP_TIMER_TASK;
    const char* name = nullptr;
};
struct FakeTimer {
    esp_timer_create_args_t args;
    bool active = false;
    int64_t deadline = 0;
};
using esp_timer_handle_t = FakeTimer*;

namespace FakeMotor {
inline FakeTimer timer;
inline bool createOk = true;
inline bool startOk = true;
inline bool stopOk = true;
inline void dispatch() {
    if (timer.active && now >= timer.deadline) {
        timer.active = false;
        timer.args.callback(timer.args.arg);
    }
}
}

inline int64_t esp_timer_get_time() { return FakeMotor::now; }
inline esp_err_t esp_timer_create(const esp_timer_create_args_t* args, esp_timer_handle_t* handle) {
    if (!FakeMotor::createOk) return ESP_FAIL;
    FakeMotor::timer.args = *args;
    *handle = &FakeMotor::timer;
    return ESP_OK;
}
inline esp_err_t esp_timer_start_once(esp_timer_handle_t timer, uint64_t timeout) {
    if (!FakeMotor::startOk) return ESP_FAIL;
    if (timer->active) return ESP_ERR_INVALID_STATE;
    timer->active = true;
    timer->deadline = FakeMotor::now + timeout;
    return ESP_OK;
}
inline esp_err_t esp_timer_stop(esp_timer_handle_t timer) {
    if (!FakeMotor::stopOk) return ESP_FAIL;
    if (!timer->active) return ESP_ERR_INVALID_STATE;
    timer->active = false;
    return ESP_OK;
}
