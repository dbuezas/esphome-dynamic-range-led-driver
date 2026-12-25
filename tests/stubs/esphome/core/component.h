// Host-test stand-in for ESPHome's Component: loop control only. The test
// calls loop() itself, as often as the real main loop would.
#pragma once
namespace esphome {
namespace setup_priority {
const float HARDWARE = 800.0f;
}  // namespace setup_priority

class Component {
 public:
  virtual ~Component() = default;
  virtual void setup() {}
  virtual void loop() {}
  virtual void dump_config() {}
  virtual float get_setup_priority() const { return 0; }
  void enable_loop() { this->loop_enabled_ = true; }
  void disable_loop() { this->loop_enabled_ = false; }
  bool loop_enabled_{true};
};
}  // namespace esphome
