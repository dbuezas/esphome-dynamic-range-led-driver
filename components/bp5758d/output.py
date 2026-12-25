"""One BP5758D/BP5768 channel."""

import esphome.codegen as cg
from esphome.components import output
import esphome.config_validation as cv
from esphome.const import CONF_CHANNEL, CONF_CURRENT, CONF_ID, CONF_PLATFORM
import esphome.final_validate as fv

from . import BP5758D, bp5758d_ns

DEPENDENCIES = ["bp5758d"]

Channel = bp5758d_ns.class_("Channel", output.FloatOutput)

CONF_BP5758D_ID = "bp5758d_id"

CONFIG_SCHEMA = output.FLOAT_OUTPUT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_BP5758D_ID): cv.use_id(BP5758D),
        cv.Required(CONF_ID): cv.declare_id(Channel),
        cv.Required(CONF_CHANNEL): cv.int_range(min=1, max=5),
        cv.Optional(CONF_CURRENT, default=10): cv.int_range(min=0, max=90),
    }
)


def _final_validate(config):
    same = [
        o
        for o in fv.full_config.get().get("output", [])
        if o[CONF_PLATFORM] == "bp5758d"
        and o[CONF_BP5758D_ID].id == config[CONF_BP5758D_ID].id
        and o[CONF_CHANNEL] == config[CONF_CHANNEL]
    ]
    if len(same) > 1:
        raise cv.Invalid(f"Channel {config[CONF_CHANNEL]} is used by more than one output")
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    chip = await cg.get_variable(config[CONF_BP5758D_ID])
    # Numbered from 1 in the config, as OUT1-OUT5 on the chip; from 0 in the code.
    var = cg.new_Pvariable(config[CONF_ID], chip, config[CONF_CHANNEL] - 1, config[CONF_CURRENT])
    await output.register_output(var, config)
