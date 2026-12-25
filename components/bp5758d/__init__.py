"""My own BP5758D/BP5768 driver. It replaces ESPHome's built-in one of the same name.

Same configuration and same bytes on the wire. The difference: what dynamic_range and
bp5758d_dither need from the driver is public here, so an ESPHome update that reorders the
built-in driver cannot break them. Uses only ESPHome's component, pin and output APIs.
"""

from esphome import pins
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_CLOCK_PIN, CONF_DATA_PIN, CONF_ID

CODEOWNERS = ["@dbuezas"]
AUTO_LOAD = ["output"]
MULTI_CONF = True

# How dynamic_range and bp5758d_dither tell this driver from the built-in one.
DYNAMIC_RANGE_DRIVER = True

bp5758d_ns = cg.esphome_ns.namespace("bp5758d")
BP5758D = bp5758d_ns.class_("BP5758D", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(BP5758D),
        cv.Required(CONF_DATA_PIN): pins.gpio_output_pin_schema,
        cv.Required(CONF_CLOCK_PIN): pins.gpio_output_pin_schema,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    data = await cg.gpio_pin_expression(config[CONF_DATA_PIN])
    clock = await cg.gpio_pin_expression(config[CONF_CLOCK_PIN])
    var = cg.new_Pvariable(config[CONF_ID], data, clock)
    await cg.register_component(var, config)
