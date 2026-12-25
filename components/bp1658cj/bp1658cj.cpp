#include "bp1658cj.h"
#include "esphome/core/log.h"

namespace esphome::bp1658cj {

static const char *const TAG = "bp1658cj";

static const uint8_t HALF_CLOCK_US = 2;

// First byte of a write: bit 7 always set, bits 4-5 the channels in use. With
// none in use the chip sleeps.
static const uint8_t MODEL = 0b10000000;
static const uint8_t SLEEP = 0b00000000;
static const uint8_t USE_COLOURS = 0b00010000;  // OUT1-OUT3
static const uint8_t USE_WHITES = 0b00100000;   // OUT4-OUT5

void BP1658CJ::setup() {
  for (auto *pin : {this->data_, this->clock_}) {
    pin->setup();
    pin->digital_write(false);
  }
}

void BP1658CJ::dump_config() {
  ESP_LOGCONFIG(TAG, "BP1658CJ (from esphome-dynamic-range-led-driver):");
  LOG_PIN("  Data Pin: ", this->data_);
  LOG_PIN("  Clock Pin: ", this->clock_);
}

void BP1658CJ::set_level(uint8_t channel, uint16_t level) {
  if (this->level_[channel] == level)
    return;
  this->level_[channel] = level;
  this->pending_ = true;
}

void BP1658CJ::loop() {
  if (!this->pending_)
    return;
  this->pending_ = false;

  const bool colours = this->level_[0] > 0 || this->level_[1] > 0 || this->level_[2] > 0;
  const bool whites = this->level_[3] > 0 || this->level_[4] > 0;
  uint8_t use = USE_COLOURS | USE_WHITES;
  if (colours != whites)
    use = colours ? USE_COLOURS : USE_WHITES;

  // Then the two currents in one byte, and two bytes per level with 5 bits
  // each, low bits first.
  uint8_t bytes[2 + 2 * CHANNELS];
  bytes[0] = MODEL | use;
  bytes[1] = (colours ? this->colour_current_ << 4 : 0) | (whites ? this->white_current_ : 0);
  for (uint8_t i = 0; i < CHANNELS; i++) {
    bytes[2 + 2 * i] = this->level_[i] & 0x1F;
    bytes[3 + 2 * i] = (this->level_[i] >> 5) & 0x1F;
  }
  this->send_(bytes, sizeof(bytes));
  if (!colours && !whites) {
    bytes[0] = MODEL | SLEEP;
    this->send_(bytes, sizeof(bytes));
  }
}

void BP1658CJ::set_pin_(GPIOPin *pin, bool high) {
  pin->digital_write(high);
  delayMicroseconds(HALF_CLOCK_US);
}

void BP1658CJ::send_(const uint8_t *bytes, size_t count) {
  // Start: data falls while the clock is high. Stop: data rises while it is.
  this->set_pin_(this->data_, false);
  this->set_pin_(this->clock_, false);
  for (size_t i = 0; i < count; i++)
    this->send_byte_(bytes[i]);
  this->set_pin_(this->clock_, true);
  this->set_pin_(this->data_, true);
}

void BP1658CJ::send_byte_(uint8_t byte) {
  for (int bit = 7; bit >= 0; bit--) {
    this->set_pin_(this->data_, (byte >> bit) & 1);
    this->set_pin_(this->clock_, true);
    this->set_pin_(this->clock_, false);
  }
  // Let go of the data line for the chip's acknowledge, which is not read.
  this->data_->pin_mode(gpio::FLAG_INPUT);
  this->set_pin_(this->clock_, true);
  this->set_pin_(this->clock_, false);
  this->data_->pin_mode(gpio::FLAG_OUTPUT);
}

}  // namespace esphome::bp1658cj
