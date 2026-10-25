#pragma once

#ifdef USE_BK72XX

#include "esphome/components/output/float_output.h"
#include "esphome/core/component.h"

namespace esphome::bk72xx_stretch_pwm {

// PWM on the BK7231N's hardware timers, with a stretched period at the dim end.
//
// libretiny_pwm uses 10-bit duty steps: at 1 kHz the shortest pulse is about
// 1 us, and the dim end jumps in 1 us steps. This component sets the timer
// registers directly, in 26 MHz ticks (26000 steps per period at 1 kHz).
//
// Below min_pulse, it keeps the pulse at min_pulse and makes the period longer
// instead, down to min_frequency (as esp8266_stretch_pwm). Each channel has
// its own period register, so each pin stretches on its own.
//
// New values are latched by the hardware at the end of the running period. If
// the previous update is still waiting, loop() sends the latest value again.
class BK72xxStretchPWM final : public output::FloatOutput, public Component {
 public:
  void set_pin(uint8_t gpio, bool inverted) {
    this->gpio_ = gpio;
    this->inverted_ = inverted;
  }
  void set_channel(uint8_t channel) { this->channel_ = channel; }
  void set_frequency(float frequency) { this->frequency_ = frequency; }
  // Can be changed at runtime, for example from a template number.
  void set_min_pulse(float us);
  void set_min_frequency(float frequency);
  void update_frequency(float frequency) override;

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }

 protected:
  void write_state(float state) override;
  // Sends high/period to the timer. False if the timer was still busy.
  bool apply_();

  uint8_t gpio_{0};
  bool inverted_{false};
  uint8_t channel_{0};
  float frequency_{1000.0};     // keep in sync with output.py
  float min_pulse_us_{1.0};     // keep in sync with output.py
  float min_frequency_{250.0};  // keep in sync with output.py
  float last_output_{0.0};
  bool ready_{false};
  bool running_{false};
  bool pending_{false};
  // In 26 MHz ticks.
  uint32_t high_{0};
  uint32_t period_{0};
};

}  // namespace esphome::bk72xx_stretch_pwm

#endif
