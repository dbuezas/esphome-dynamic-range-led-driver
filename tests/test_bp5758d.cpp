// Host test for the bp5758d driver: a simulated chip listens to the two pins
// and decodes what the driver sends, as in the BP5758D datasheet.
#include <cstdio>
#include <vector>
#include "bp5758d/bp5758d.h"

using namespace esphome;
using namespace esphome::bp5758d;
using Write = std::vector<uint8_t>;

static int failures = 0;
#define CHECK(cond, ...) \
  do { \
    if (!(cond)) { \
      failures++; \
      printf("FAIL line %d: ", __LINE__); \
      printf(__VA_ARGS__); \
      printf("\n"); \
    } \
  } while (0)

struct Bus {
  bool data{true}, clock{true}, released{false};
  int bits{0}, byte{0};
  std::vector<Write> writes;

  void set_data(bool high) {
    if (this->clock && this->data && !high) {  // start
      this->writes.emplace_back();
      this->bits = this->byte = 0;
    }
    this->data = high;
  }
  void set_clock(bool high) {
    if (high && !this->clock && !this->writes.empty()) {
      if (this->bits == 8) {
        CHECK(this->released, "data line not released for the acknowledge");
        this->writes.back().push_back(this->byte);
        this->bits = this->byte = 0;
      } else {
        this->byte = this->byte << 1 | this->data;
        this->bits++;
      }
    }
    this->clock = high;
  }
} bus;

struct DataPin : GPIOPin {
  void pin_mode(gpio::Flags flags) override { bus.released = flags == gpio::FLAG_INPUT; }
  void digital_write(bool high) override { bus.set_data(high); }
} data_pin;
struct ClockPin : GPIOPin {
  void pin_mode(gpio::Flags) override {}
  void digital_write(bool high) override { bus.set_clock(high); }
} clock_pin;

static std::vector<Write> sent(BP5758D &chip) {
  bus.writes.clear();
  chip.loop();
  return bus.writes;
}

static void check_writes(const char *what, const std::vector<Write> &got, const std::vector<Write> &want) {
  CHECK(got == want, "%s: not the expected bytes", what);
  if (got == want)
    return;
  for (const auto &w : got) {
    printf("  got:");
    for (uint8_t b : w)
      printf(" %02x", b);
    printf("\n");
  }
}

int main() {
  BP5758D chip(&data_pin, &clock_pin);
  chip.setup();
  Channel red(&chip, 2, 16), warm(&chip, 3, 64);
  const Write zeros(16, 0);
  auto with_header = [](uint8_t header, Write rest) {
    rest.insert(rest.begin(), header);
    return rest;
  };

  // At boot the chip is cleared and put to sleep; then nothing more is sent.
  // The clock is still low from setup(), so the clearing write has no start
  // condition and the chip only sees the sleep. ESPHome's driver does the same.
  CHECK(chip.all_off(), "not off at boot");
  check_writes("boot", sent(chip), {with_header(0x80, zeros)});
  check_writes("nothing changed", sent(chip), {});

  // Colours only. Level 1023 = 1F 1F; only the lit channel gets current.
  red.set_level(1.0f);
  CHECK(chip.send_pending(), "no send pending after a change");
  check_writes("red", sent(chip), {{0x90, 0x1F, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0x1F, 0x1F, 0, 0, 0, 0}});
  // Colours and whites. Level 511 = 1F 0F; 64 mA is written as 98.
  warm.set_level(0.5f);
  check_writes("red + warm", sent(chip), {{0xB0, 0x1F, 0, 0, 16, 98, 0, 0, 0, 0, 0, 0x1F, 0x1F, 0x1F, 0x0F, 0, 0}});
  red.set_level(0.0f);
  check_writes("warm", sent(chip), {{0xA0, 0x1F, 0, 0, 0, 98, 0, 0, 0, 0, 0, 0, 0, 0x1F, 0x0F, 0, 0}});

  // A new current goes out with the next level, not alone.
  warm.set_current(5);
  warm.set_level(0.5f);
  check_writes("same level", sent(chip), {});
  warm.set_level(1.0f);
  check_writes("new current", sent(chip), {{0xA0, 0x1F, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0x1F, 0x1F, 0, 0}});

  // One level at once: channel 3's level registers start at 12.
  bus.writes.clear();
  chip.write_level_now(3, 33);
  check_writes("level now", bus.writes, {{0xAC, 1, 1}});
  CHECK(!chip.send_pending(), "a direct write made the driver send");
  chip.resend();
  check_writes("resend", sent(chip), {{0xA0, 0x1F, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0}});
  // A direct 0 stays 1 in the driver's copy: the channel is still on.
  chip.write_level_now(3, 0);
  CHECK(!chip.all_off(), "a direct 0 counts as off");

  warm.set_level(0.0f);
  check_writes("off", sent(chip), {with_header(0xB0, zeros), with_header(0x80, zeros)});

  printf(failures ? "%d failures\n" : "all passed\n", failures);
  return failures != 0;
}
