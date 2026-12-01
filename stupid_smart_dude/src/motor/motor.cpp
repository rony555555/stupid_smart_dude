#include "motor.h"
#include <driver/gpio.h>
#include <esp_timer.h>

namespace Motor {
  static uint8_t  s_servoPin = 255;
  static uint8_t  s_enablePin = 255;
  static uint16_t s_minUs = 500, s_midUs = 1500, s_maxUs = 2500;
  static uint16_t s_freq = 50;
  static uint8_t  s_res = 14;
  static bool     s_attached = false;
  static esp_timer_handle_t s_cutoff = nullptr;
  static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
  static int64_t s_motionDeadline = 0;
  static Fault s_fault = Fault::None;

  static void failLocked(Fault reason) {
    gpio_set_level(static_cast<gpio_num_t>(s_enablePin), 0);
    s_motionDeadline = 0;
    if (s_fault == Fault::None) s_fault = reason;
  }

  static void checkDeadlineLocked() {
    if (s_motionDeadline && esp_timer_get_time() >= s_motionDeadline) {
      failLocked(Fault::MovementTimeout);
    }
  }

  // Runs on ESP-IDF's timer task, not the Arduino loop. Never log or call PWM here.
  static void cutoff(void*) {
    portENTER_CRITICAL(&s_lock);
    checkDeadlineLocked();
    portEXIT_CRITICAL(&s_lock);
  }

  static void fail(Fault reason) {
    portENTER_CRITICAL(&s_lock);
    failLocked(reason);
    portEXIT_CRITICAL(&s_lock);
  }

  Fault fault() {
    portENTER_CRITICAL(&s_lock);
    checkDeadlineLocked();
    Fault result = s_fault;
    portEXIT_CRITICAL(&s_lock);
    return result;
  }

  const char* error() {
    switch (fault()) {
      case Fault::MovementTimeout:
        return "Motor movement exceeded 2 seconds; power disabled. Check hardware and reboot before restarting.";
      case Fault::SafetyTimer:
        return "Motor safety timer failed; power disabled. Reboot required.";
      case Fault::Pwm:
        return "Motor PWM failed; power disabled. Check hardware and reboot before restarting.";
      default: return "";
    }
  }

  static bool disarm() {
    portENTER_CRITICAL(&s_lock);
    checkDeadlineLocked();
    s_motionDeadline = 0;
    portEXIT_CRITICAL(&s_lock);
    if (s_cutoff) {
      esp_err_t result = esp_timer_stop(s_cutoff);
      if (result != ESP_OK && result != ESP_ERR_INVALID_STATE) fail(Fault::SafetyTimer);
    }
    return fault() == Fault::None;
  }

  static bool arm() {
    bool start = false;
    portENTER_CRITICAL(&s_lock);
    checkDeadlineLocked();
    if (s_fault == Fault::None && !s_motionDeadline) {
      s_motionDeadline = esp_timer_get_time() + MAX_MOVEMENT_US;
      start = true;
    }
    portEXIT_CRITICAL(&s_lock);
    // Further movement commands cannot extend an already-running cutoff.
    if (start && (!s_cutoff || esp_timer_start_once(s_cutoff, MAX_MOVEMENT_US) != ESP_OK)) {
      fail(Fault::SafetyTimer);
    }
    return fault() == Fault::None;
  }

  static uint32_t usToDuty(uint32_t us) {
    uint32_t maxDuty = (1UL << s_res) - 1;
    return (us * maxDuty) / 20000UL; // 20ms period for 50Hz
  }

  bool init(uint8_t servoPin, uint8_t enablePin,
            uint16_t minUs, uint16_t midUs, uint16_t maxUs,
            uint16_t freq, uint8_t resolutionBits) {
    s_servoPin = servoPin;
    s_enablePin = enablePin;
    s_minUs = minUs;
    s_midUs = midUs;
    s_maxUs = maxUs;
    s_freq = freq;
    s_res = resolutionBits;

    pinMode(s_enablePin, OUTPUT);
    digitalWrite(s_enablePin, LOW);   // disabled by default

    // don't attach yet; attach only on enable()
    s_attached = false;
    esp_timer_create_args_t args{};
    args.callback = cutoff;
    args.dispatch_method = ESP_TIMER_TASK;
    args.name = "motor-cutoff";
    if (s_cutoff || esp_timer_create(&args, &s_cutoff) != ESP_OK) {
      fail(Fault::SafetyTimer);
      Serial.println(error());
      return false;
    }
    return true;
  }

  bool enable() {
    if (fault() != Fault::None) return false;
    if (!s_attached) {
      s_attached = ledcAttach(s_servoPin, s_freq, s_res);
    }
    if (!writeUs(s_midUs)) return false;
    portENTER_CRITICAL(&s_lock);
    bool ok = s_fault == Fault::None;
    if (ok) gpio_set_level(static_cast<gpio_num_t>(s_enablePin), 1);
    portEXIT_CRITICAL(&s_lock);
    return ok;
  }

  void disable() {
    portENTER_CRITICAL(&s_lock);
    gpio_set_level(static_cast<gpio_num_t>(s_enablePin), 0);
    portEXIT_CRITICAL(&s_lock);
    disarm();
    if (s_attached) {
      if (!ledcWrite(s_servoPin, usToDuty(s_midUs))) {
        fail(Fault::Pwm);
        Serial.println(error());
      }
      ledcDetach(s_servoPin);
      s_attached = false;
    }
  }

  bool writeUs(uint16_t us) {
    if (fault() != Fault::None) return false;
    if (us != s_midUs && !arm()) return false;
    if (!s_attached || !ledcWrite(s_servoPin, usToDuty(us))) {
      fail(Fault::Pwm);
      disable();
      Serial.println(error());
      return false;
    }
    // Only cancel protection after the neutral PWM write has completed.
    if (us == s_midUs) return disarm();
    return fault() == Fault::None;
  }

  bool cw()   { return writeUs(s_minUs); }
  bool ccw()  { return writeUs(s_maxUs); }
  bool stop() { return writeUs(s_midUs); }
}
