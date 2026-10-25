"""PWM for BK72xx (LibreTiny) with full timer resolution and a stretched period at the dim end.

A drop-in replacement for libretiny_pwm on BK7231N: change `platform: libretiny_pwm`
to `platform: bk72xx_stretch_pwm`. Plus min_pulse and min_frequency for the dim end
(see bk72xx_stretch_pwm.h).
"""

from esphome import pins
import esphome.codegen as cg
from esphome.components import output
import esphome.config_validation as cv
from esphome.components.libretiny import get_libretiny_family
from esphome.components.libretiny.const import FAMILY_BK7231N
from esphome.const import CONF_FREQUENCY, CONF_ID, CONF_NUMBER, CONF_PIN

CODEOWNERS = ["@dbuezas"]
DEPENDENCIES = ["bk72xx"]

ns = cg.esphome_ns.namespace("bk72xx_stretch_pwm")
BK72xxStretchPWM = ns.class_("BK72xxStretchPWM", output.FloatOutput, cg.Component)

CONF_MIN_PULSE = "min_pulse"
CONF_MIN_FREQUENCY = "min_frequency"
DEFAULT_FREQUENCY = 1000.0  # also the C++ default
DEFAULT_MIN_PULSE_US = 1.0  # also the C++ default
DEFAULT_MIN_FREQUENCY = 250.0  # also the C++ default

# The 6 PWM channels of the BK7231N, by GPIO number.
PWM_PINS = [6, 7, 8, 9, 24, 26]


def valid_pwm_pin(value):
    cv.one_of(*PWM_PINS)(value[CONF_NUMBER])
    return value


def _check(config):
    if config[CONF_MIN_FREQUENCY] > config[CONF_FREQUENCY]:
        raise cv.Invalid(f"{CONF_MIN_FREQUENCY} must not be above {CONF_FREQUENCY}")
    # The period counter runs at 26 MHz; 32 bits, but stay sane.
    if config[CONF_MIN_FREQUENCY] < 1:
        raise cv.Invalid(f"{CONF_MIN_FREQUENCY} must be at least 1 Hz")
    return config


CONFIG_SCHEMA = cv.All(
    output.FLOAT_OUTPUT_SCHEMA.extend(
        {
            cv.Required(CONF_ID): cv.declare_id(BK72xxStretchPWM),
            cv.Required(CONF_PIN): cv.All(pins.internal_gpio_output_pin_schema, valid_pwm_pin),
            cv.Optional(CONF_FREQUENCY, default=DEFAULT_FREQUENCY): cv.frequency,
            # The shortest pulse to make; below it the period gets longer instead.
            cv.Optional(CONF_MIN_PULSE, default="1us"): cv.positive_time_period_nanoseconds,
            # How far the period may get longer at the dim end.
            cv.Optional(CONF_MIN_FREQUENCY, default=DEFAULT_MIN_FREQUENCY): cv.frequency,
        }
    ).extend(cv.COMPONENT_SCHEMA),
    _check,
)


def _final_validate(config):
    # It talks to the BK7231N's PWM driver directly; other Beken chips have a
    # different driver and register layout.
    family = get_libretiny_family()
    if family != FAMILY_BK7231N:
        raise cv.Invalid(f"bk72xx_stretch_pwm only supports the BK7231N, not the {family}")
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await output.register_output(var, config)
    pin = config[CONF_PIN]
    cg.add(var.set_pin(pin[CONF_NUMBER], pin.get("inverted", False)))
    channel = PWM_PINS.index(pin[CONF_NUMBER])
    cg.add(var.set_channel(channel))
    if config[CONF_FREQUENCY] != DEFAULT_FREQUENCY:
        cg.add(var.set_frequency(config[CONF_FREQUENCY]))
    min_pulse_us = config[CONF_MIN_PULSE].total_nanoseconds / 1000
    if min_pulse_us != DEFAULT_MIN_PULSE_US:
        cg.add(var.set_min_pulse(float(min_pulse_us)))
    if config[CONF_MIN_FREQUENCY] != DEFAULT_MIN_FREQUENCY:
        cg.add(var.set_min_frequency(config[CONF_MIN_FREQUENCY]))
