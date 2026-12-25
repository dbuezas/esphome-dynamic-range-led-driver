#include "bp5758d.h"
#include <algorithm>
#include "esphome/core/log.h"

namespace esphome::bp5758d {

static const char *const TAG = "bp5758d";

static const uint8_t HALF_CLOCK_US = 2;

// First byte of a write: bit 7 always set, bits 4-5 the channels in use, bits
// 0-3 the register to start at.
static const uint8_t MODEL = 0b10000000;
static const uint8_t SLEEP = 0b00000000;
static const uint8_t USE_COLOURS = 0b00010000;  // OUT1-OUT3
static const uint8_t USE_WHITES = 0b00100000;   // OUT4-OUT5

// Registers: 0 = channel enables, 1-5 = currents, 6-15 = levels, two per
// channel with 5 bits each, low bits first.
static const uint8_t REG_ENABLE = 0;
static const uint8_t REG_CURRENT = 1;
static const uint8_t REG_LEVEL = 6;
static const uint8_t REG_COUNT = 16;

static const uint8_t FIRST_WHITE = 3;

static uint8_t low_bits(uint16_t level) { return level & 0x1F; }
static uint8_t high_bits(uint16_t level) { return (level >> 5) & 0x1F; }

// The chip counts bit 6 of a current as 30 mA, not 64.
static uint8_t current_register(uint8_t ma) { return ma < 64 ? ma : ma + 34; }

void BP5758D::setup() {
  for (auto *pin : {this->data_, this->clock_}) {
    pin->setup();
    this->set_pin_(pin, false);
  }
}

void BP5758D::dump_config() {
  ESP_LOGCONFIG(TAG, "BP5758D (from esphome-dynamic-range-led-driver):");
  LOG_PIN("  Data Pin: ", this->data_);
  LOG_PIN("  Clock Pin: ", this->clock_);
}

void BP5758D::set_channel(uint8_t channel, uint16_t level, uint8_t current) {
  this->current_[channel] = current;
  if (this->level_[channel] == level)
    return;
  this->level_[channel] = level;
  this->pending_ = true;
}

bool BP5758D::lit_(uint8_t first, uint8_t last) const {
  return std::any_of(this->level_ + first, this->level_ + last, [](uint16_t level) { return level > 0; });
}

uint8_t BP5758D::header_(uint8_t first_register) const {
  const bool colours = this->lit_(0, FIRST_WHITE);
  const bool whites = this->lit_(FIRST_WHITE, CHANNELS);
  uint8_t use = USE_COLOURS | USE_WHITES;
  if (colours != whites)
    use = colours ? USE_COLOURS : USE_WHITES;
  return MODEL | use | first_register;
}

void BP5758D::loop() {
  if (!this->pending_)
    return;
  this->pending_ = false;

  uint8_t bytes[1 + REG_COUNT]{this->header_(REG_ENABLE)};
  if (this->all_off()) {
    // Everything to 0, then sleep.
    this->send_(bytes, sizeof(bytes));
    bytes[0] = MODEL | SLEEP;
    this->send_(bytes, sizeof(bytes));
    return;
  }

  uint8_t *registers = bytes + 1;
  registers[REG_ENABLE] = 0b11111;
  for (uint8_t i = 0; i < CHANNELS; i++) {
    const uint16_t level = this->level_[i];
    registers[REG_CURRENT + i] = level > 0 ? current_register(this->current_[i]) : 0;
    registers[REG_LEVEL + 2 * i] = low_bits(level);
    registers[REG_LEVEL + 2 * i + 1] = high_bits(level);
  }
  this->send_(bytes, sizeof(bytes));
}

void BP5758D::write_level_now(uint8_t channel, uint16_t level) {
  // Before header_(), which looks at the levels.
  this->level_[channel] = std::max<uint16_t>(level, 1);
  const uint8_t bytes[] = {this->header_(REG_LEVEL + 2 * channel), low_bits(level), high_bits(level)};
  this->send_(bytes, sizeof(bytes));
}

void BP5758D::set_pin_(GPIOPin *pin, bool high) {
  pin->digital_write(high);
  delayMicroseconds(HALF_CLOCK_US);
}

void BP5758D::send_(const uint8_t *bytes, size_t count) {
  // Start: data falls while the clock is high. Stop: data rises while it is.
  this->set_pin_(this->data_, false);
  this->set_pin_(this->clock_, false);
  for (size_t i = 0; i < count; i++)
    this->send_byte_(bytes[i]);
  this->set_pin_(this->clock_, true);
  this->set_pin_(this->data_, true);
}

void BP5758D::send_byte_(uint8_t byte) {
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

}  // namespace esphome::bp5758d
