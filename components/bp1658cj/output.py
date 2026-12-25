"""One BP1658CJ channel."""

import esphome.codegen as cg
from esphome.components import output
import esphome.config_validation as cv
from esphome.const import CONF_CHANNEL, CONF_ID, CONF_PLATFORM
import esphome.final_validate as fv

from . import BP1658CJ, bp1658cj_ns

DEPENDENCIES = ["bp1658cj"]

Channel = bp1658cj_ns.class_("Channel", output.FloatOutput)

CONF_BP1658CJ_ID = "bp1658cj_id"

CONFIG_SCHEMA = output.FLOAT_OUTPUT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_BP1658CJ_ID): cv.use_id(BP1658CJ),
        cv.Required(CONF_ID): cv.declare_id(Channel),
        cv.Required(CONF_CHANNEL): cv.int_range(min=0, max=4),
    }
)


def _final_validate(config):
    same = [
        o
        for o in fv.full_config.get().get("output", [])
        if o[CONF_PLATFORM] == "bp1658cj"
        and o[CONF_BP1658CJ_ID].id == config[CONF_BP1658CJ_ID].id
        and o[CONF_CHANNEL] == config[CONF_CHANNEL]
    ]
    if len(same) > 1:
        raise cv.Invalid(f"Channel {config[CONF_CHANNEL]} is used by more than one output")
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    chip = await cg.get_variable(config[CONF_BP1658CJ_ID])
    var = cg.new_Pvariable(config[CONF_ID], chip, config[CONF_CHANNEL])
    await output.register_output(var, config)
