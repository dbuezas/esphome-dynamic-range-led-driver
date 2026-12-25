#pragma once

#include <cstddef>
#include <cstdint>
#include "esphome/components/output/float_output.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"

namespace esphome::bp1658cj {

// Driver for the BP1658CJ: 5 channels with a 10-bit level each, over a
// two-wire bus. Channels 0-2 (colours) share one current setting, 3-4 (whites)
// another; both 0-15.
class BP1658CJ : public Component {
 public:
  static const uint8_t CHANNELS = 5;

  BP1658CJ(GPIOPin *data, GPIOPin *clock) : data_(data), clock_(clock) {}

  void setup() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }
  // Send every register, if a level changed.
  void loop() override;

  // Level 0-1023 of one channel, for the next send.
  void set_level(uint8_t channel, uint16_t level);
  // Also for dynamic_range, while the light is on. A new current alone does
  // not cause a send; it goes out with the next level change.
  void set_max_power_color_channels(uint8_t current) { this->colour_current_ = current; }
  void set_max_power_white_channels(uint8_t current) { this->white_current_ = current; }

 protected:
  void send_(const uint8_t *bytes, size_t count);
  void send_byte_(uint8_t byte);
  void set_pin_(GPIOPin *pin, bool high);

  GPIOPin *data_;
  GPIOPin *clock_;
  uint16_t level_[CHANNELS]{};
  uint8_t colour_current_{0};
  uint8_t white_current_{0};
  bool pending_{true};  // the chip may still hold what it had before a reset
};

class Channel : public output::FloatOutput {
 public:
  Channel(BP1658CJ *chip, uint8_t channel) : chip_(chip), channel_(channel) {}

 protected:
  void write_state(float state) override {
    this->chip_->set_level(this->channel_, static_cast<uint16_t>(state * 1023));
  }

  BP1658CJ *chip_;
  uint8_t channel_;
};

}  // namespace esphome::bp1658cj
