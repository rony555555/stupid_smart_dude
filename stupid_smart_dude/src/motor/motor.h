#pragma once
#include <Arduino.h>

namespace Motor {
  constexpr uint32_t MAX_MOVEMENT_US = 2000000;
  enum class Fault { None, Pwm, SafetyTimer, MovementTimeout };

  Fault fault();
  const char* error();

  bool init(uint8_t servoPin, uint8_t enablePin,
            uint16_t minUs = 1000, uint16_t midUs = 1500, uint16_t maxUs = 2000,
            uint16_t freq = 50, uint8_t resolutionBits = 14);

  bool enable();     // EN=HIGH + attach PWM + stop
  void disable();    // stop + detach PWM + EN=LOW

  bool cw();         // write MIN pulse
  bool ccw();        // write MAX pulse
  bool stop();       // write MID pulse

  bool writeUs(uint16_t us); // direct pulse write (requires enabled)
}
