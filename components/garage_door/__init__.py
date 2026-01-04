import esphome.codegen as cg
from esphome.components import uart, cover

garage_door_ns = cg.esphome_ns.namespace("garage_door")

# Single class = Cover + Component + UARTDevice
GarageDoorCover = garage_door_ns.class_(
    "GarageDoorCover",
    cover.Cover,
    cg.Component,
    uart.UARTDevice,
)
