import esphome.codegen as cg
import esphome.config_validation as cv

from esphome.components import cover, uart, switch, text_sensor
from esphome.const import CONF_ID

from . import GarageDoorCover

CONF_STATE_TEXT_SENSOR = "state_text_sensor"
CONF_VENTING_SWITCH = "venting_switch"
CONF_LIGHT_SWITCH = "light_switch"

GarageDoorVentingSwitch = cg.esphome_ns.namespace("garage_door").class_(
    "GarageDoorVentingSwitch", switch.Switch
)
GarageDoorLightSwitch = cg.esphome_ns.namespace("garage_door").class_(
    "GarageDoorLightSwitch", switch.Switch
)

CONFIG_SCHEMA = (
    cover.cover_schema(GarageDoorCover)
    .extend(
        {
            cv.Required(uart.CONF_UART_ID): cv.use_id(uart.UARTComponent),

            cv.Optional(CONF_STATE_TEXT_SENSOR): text_sensor.text_sensor_schema(),

            cv.Optional(CONF_VENTING_SWITCH): switch.switch_schema(GarageDoorVentingSwitch),
            cv.Optional(CONF_LIGHT_SWITCH): switch.switch_schema(GarageDoorLightSwitch),
        }
    )
    .extend(uart.UART_DEVICE_SCHEMA)
)

async def to_code(config):
    # Create + register the cover (new 2025.x style)
    var = await cover.new_cover(config)
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)

    # Optional text sensor
    if CONF_STATE_TEXT_SENSOR in config:
        ts = await text_sensor.new_text_sensor(config[CONF_STATE_TEXT_SENSOR])
        cg.add(var.set_state_text_sensor(ts))

    # Optional switches
    if CONF_VENTING_SWITCH in config:
        vs = await switch.new_switch(config[CONF_VENTING_SWITCH])
        cg.add(vs.set_parent(var))
        cg.add(var.set_venting_switch(vs))

    if CONF_LIGHT_SWITCH in config:
        ls = await switch.new_switch(config[CONF_LIGHT_SWITCH])
        cg.add(ls.set_parent(var))
        cg.add(var.set_light_switch(ls))
