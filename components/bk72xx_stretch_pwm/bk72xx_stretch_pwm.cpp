#ifdef USE_BK72XX

#include "bk72xx_stretch_pwm.h"
#include "esphome/core/log.h"

#include <Arduino.h>
#include <cmath>

// The BK7231N PWM driver of the Beken SDK (pwm_pub.h, pwm_bk7231n.c). Declared
// here, because the SDK headers do not mix well with ESPHome's C++.
// Beken SDK 3.0.70+ (LibreTiny 1.14+) has a new BK7231N driver: sddev_control()
// no longer drives PWM (every command fails), pwm_update_param_enable() is gone.
// LibreTiny picks the driver the same way (CFG_BDK_USE_NEW_PWM_DRIVER).
#if defined(CFG_BDK_VERSION) && CFG_BDK_VERSION >= 30070
#define BK72XX_STRETCH_PWM_NEW_DRIVER 1
#else
#define BK72XX_STRETCH_PWM_NEW_DRIVER 0
#endif

extern "C" {
#if BK72XX_STRETCH_PWM_NEW_DRIVER
struct bk_pwm_param_t {  // pwm_param_st
  uint8_t init_level;    // 1: high for t1, then low
  uint8_t status;
  uint8_t chan;
  uint8_t is_active;
  uint32_t t1;  // high time
  uint32_t t4;  // period - 1
};
uint8_t pwm_init_param(bk_pwm_param_t *param);
uint8_t pwm_start(uint8_t chan);
uint8_t pwm_update_param(bk_pwm_param_t *param);
uint8_t pwm_stop(uint8_t chan);
#else
struct bk_pwm_param_t {
  uint8_t channel;
  uint8_t cfg;  // BK7231N: bit 0-2 mode, bit 3 enable, bit 4 interrupt, bit 5-6 clock
  uint32_t end_value;
  uint32_t duty_cycle1;
  uint32_t duty_cycle2;
  uint32_t duty_cycle3;
  void (*p_Int_Handler)(uint8_t);
};
uint32_t sddev_control(char *dev_name, uint32_t cmd, void *param);
int pwm_update_param(bk_pwm_param_t *param);
int pwm_update_param_enable(uint8_t channel);
#endif
}

namespace esphome::bk72xx_stretch_pwm {

static const char *const TAG = "bk72xx_stretch_pwm";

static const float TICKS_PER_US = 26.0f;

#if BK72XX_STRETCH_PWM_NEW_DRIVER
static_assert(sizeof(bk_pwm_param_t) == 12, "pwm_param_st layout changed");
#else
static_assert(sizeof(bk_pwm_param_t) == 24, "pwm_param_t layout changed");

// pwm_pub.h
static const uint32_t PWM_CMD_MAGIC = 0xe230000;
static const uint32_t CMD_PWM_UNIT_ENABLE = PWM_CMD_MAGIC + 1;
static const uint32_t CMD_PWM_UNIT_DISABLE = PWM_CMD_MAGIC + 2;
static const uint32_t CMD_PWM_INIT_PARAM = PWM_CMD_MAGIC + 6;
static const uint32_t CMD_PWM_INIT_LEVL_SET_LOW = PWM_CMD_MAGIC + 15;
static const uint32_t CMD_PWM_INIT_LEVL_SET_HIGH = PWM_CMD_MAGIC + 16;
static const uint8_t CFG_PWM_26M = 0x01 /* PWM mode */ | 0x08 /* enable */ | (0x01 << 5) /* 26 MHz */;

static uint32_t pwm_cmd(uint32_t cmd, void *param) {
  return sddev_control(const_cast<char *>("pwm"), cmd, param);
}
#endif

void BK72xxStretchPWM::setup() {
  // The pin turns into a PWM pin only when the channel first starts. Until
  // then, drive it to the off level, so the LED driver input does not float.
  pinMode(this->gpio_, OUTPUT);
  digitalWrite(this->gpio_, this->inverted_ ? HIGH : LOW);
  this->ready_ = true;
  this->turn_off();
}

void BK72xxStretchPWM::dump_config() {
  ESP_LOGCONFIG(TAG,
                "BK72xx stretch PWM:\n"
                "  Pin: P%u (PWM%u)%s\n"
                "  Frequency: %.1f Hz (down to %.1f Hz at the dim end)\n"
                "  Minimum pulse: %.3f us\n"
                "  Steps per period: %.0f",
                this->gpio_, this->channel_, this->inverted_ ? ", inverted" : "", this->frequency_,
                this->min_frequency_, this->min_pulse_us_, TICKS_PER_US * 1e6f / this->frequency_);
  LOG_FLOAT_OUTPUT(this);
}

void BK72xxStretchPWM::set_min_pulse(float us) {
  this->min_pulse_us_ = us;
  if (this->ready_)
    this->write_state(this->last_output_);
}

void BK72xxStretchPWM::set_min_frequency(float frequency) {
  this->min_frequency_ = frequency;
  if (this->ready_)
    this->write_state(this->last_output_);
}

void BK72xxStretchPWM::update_frequency(float frequency) {
  this->frequency_ = frequency;
  if (this->ready_)
    this->write_state(this->last_output_);
}

void BK72xxStretchPWM::write_state(float state) {
  this->last_output_ = state;
  if (!this->ready_)
    return;

  auto ticks = [](float t) { return static_cast<uint32_t>(roundf(t)); };
  uint32_t period = ticks(TICKS_PER_US * 1e6f / this->frequency_);
  const float exact_on = period * state;
  const uint32_t min_on = std::max<uint32_t>(1, ticks(TICKS_PER_US * this->min_pulse_us_));
  uint32_t on;
  if (exact_on > 0 && exact_on < min_on) {
    // Too short to make: keep the shortest pulse and stretch the period, as
    // far as min_frequency allows. Below that, the nearest of the shortest
    // pulse at the longest period, or off.
    const uint32_t longest = ticks(TICKS_PER_US * 1e6f / this->min_frequency_);
    const float stretched = min_on / state;
    if (stretched <= longest) {
      on = min_on;
      period = ticks(stretched);
    } else {
      on = state * longest >= min_on / 2.0f ? min_on : 0;
      period = longest;
    }
  } else {
    on = std::min(ticks(exact_on), period);
  }
  this->high_ = this->inverted_ ? period - on : on;
  this->period_ = period;
  this->pending_ = !this->apply_();
}

void BK72xxStretchPWM::loop() {
  if (this->pending_)
    this->pending_ = !this->apply_();
}

#if BK72XX_STRETCH_PWM_NEW_DRIVER
bool BK72xxStretchPWM::apply_() {
  bk_pwm_param_t p{};
  p.chan = this->channel_;
  p.init_level = 1;
  // The SDK counts from 0 to t4 (libretiny_pwm: 26 * period_us - 1).
  p.t4 = this->period_ - 1;
  p.t1 = std::min(this->high_, p.t4);

  if (this->high_ == 0) {
    if (this->running_) {
      pwm_stop(this->channel_);  // also sets the pin's idle level to low
      this->running_ = false;
    }
    return true;
  }
  if (!this->running_) {
    if (pwm_init_param(&p) != 0)
      return false;
    pwm_start(this->channel_);
    this->running_ = true;
    return true;
  }
  // Running: the driver keeps the latest T1/T4 and loads them in its interrupt
  // at the period end.
  return pwm_update_param(&p) == 0;
}
#else
bool BK72xxStretchPWM::apply_() {
  bk_pwm_param_t p{};
  p.channel = this->channel_;
  p.cfg = CFG_PWM_26M;
  // The SDK counts from 0 to end_value (libretiny_pwm: 26 * period_us - 1).
  p.end_value = this->period_ - 1;
  p.duty_cycle1 = std::min(this->high_, p.end_value);
  uint32_t channel = this->channel_;

  if (this->high_ == 0) {
    if (this->running_) {
      pwm_cmd(CMD_PWM_INIT_LEVL_SET_LOW, &channel);
      pwm_cmd(CMD_PWM_UNIT_DISABLE, &channel);
      this->running_ = false;
    }
    return true;
  }
  if (!this->running_) {
    pwm_cmd(CMD_PWM_INIT_PARAM, &p);
    pwm_cmd(CMD_PWM_INIT_LEVL_SET_HIGH, &channel);
    pwm_cmd(CMD_PWM_UNIT_ENABLE, &channel);
    this->running_ = true;
    return true;
  }
  // Running: new T1 (high time) and T4 (period), latched at the period end.
  if (pwm_update_param(&p) != 0)
    return false;
  pwm_update_param_enable(this->channel_);
  return true;
}

#endif

}  // namespace esphome::bk72xx_stretch_pwm

#endif
