#pragma once

#include <cstddef>
#include <cstdint>
#include "esphome/components/output/float_output.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"

namespace esphome::bp5758d {

// Driver for the BP5758D and BP5768: 5 channels, each with a current (mA) and
// a 10-bit level, over a two-wire bus.
//
// Normally the chip gets all its registers (17 bytes, about 1 ms) once per
// main loop pass, if a level changed. For dithering that is too slow, so one
// level can also go out alone and at once, see write_level_now().
class BP5758D : public Component {
 public:
  static const uint8_t CHANNELS = 5;

  BP5758D(GPIOPin *data, GPIOPin *clock) : data_(data), clock_(clock) {}

  void setup() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }
  // Send every register, if a level changed.
  void loop() override;

  // Level 0-1023 and current in mA of one channel (0-4), for the next send. A
  // new current alone does not cause a send.
  void set_channel(uint8_t channel, uint16_t level, uint8_t current);

  // For bp5758d_dither. Send one level now, in 3 bytes. The driver's copy
  // becomes the same, so the next full send agrees; but at least 1, because
  // at 0 a full send turns the channel's current off, or all channels at 0
  // put the chip to sleep, and this short write undoes neither.
  void write_level_now(uint8_t channel, uint16_t level);
  // Whether the next loop() sends.
  bool send_pending() const { return this->pending_; }
  // Send every register in the next loop(), changed or not.
  void resend() { this->pending_ = true; }
  // Whether every level is 0: the chip sleeps, or will after the next send.
  bool all_off() const { return !this->lit_(0, CHANNELS); }

 protected:
  // Whether any channel in [first, last) has a level above 0.
  bool lit_(uint8_t first, uint8_t last) const;
  // The first byte of a write: which channels are in use, and the register
  // it starts at.
  uint8_t header_(uint8_t first_register) const;
  void send_(const uint8_t *bytes, size_t count);
  void send_byte_(uint8_t byte);
  void set_pin_(GPIOPin *pin, bool high);

  GPIOPin *data_;
  GPIOPin *clock_;
  uint16_t level_[CHANNELS]{};
  uint8_t current_[CHANNELS]{};
  bool pending_{true};  // the chip may still hold what it had before a reset
};

class Channel : public output::FloatOutput {
 public:
  Channel(BP5758D *chip, uint8_t channel, uint8_t current) : chip_(chip), channel_(channel), current_(current) {}

  // For dynamic_range. In mA; takes effect with the next level.
  void set_current(uint8_t current) { this->current_ = current; }

  BP5758D *chip() const { return this->chip_; }
  uint8_t channel() const { return this->channel_; }

 protected:
  void write_state(float state) override {
    this->chip_->set_channel(this->channel_, static_cast<uint16_t>(state * 1023), this->current_);
  }

  BP5758D *chip_;
  uint8_t channel_;
  uint8_t current_;
};

}  // namespace esphome::bp5758d
