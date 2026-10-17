#pragma once
#include <Arduino.h>

namespace Motor {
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
