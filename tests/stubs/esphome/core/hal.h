// Host-test stand-in for ESPHome's hal.h: a clock the test moves by hand, and
// pins that report what the driver does with them.
#pragma once
#include <cstdint>
namespace esphome {
inline uint32_t fake_micros = 0;
inline uint32_t micros() { return fake_micros; }
inline void delayMicroseconds(uint32_t us) { fake_micros += us; }

namespace gpio {
enum Flags { FLAG_INPUT, FLAG_OUTPUT };
}  // namespace gpio

class GPIOPin {
 public:
  virtual ~GPIOPin() = default;
  virtual void setup() {}
  virtual void pin_mode(gpio::Flags flags) = 0;
  virtual void digital_write(bool high) = 0;
};
}  // namespace esphome
