#pragma once
#include <Arduino.h>
using gpio_num_t = int;
inline int gpio_set_level(gpio_num_t, uint32_t level) {
    FakeMotor::enabled = level != 0;
    return 0;
}
