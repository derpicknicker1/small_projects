import esphome.codegen as cg
from esphome.components import ble_client
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_SPEED

DEPENDENCIES = ["ble_client"]
AUTO_LOAD = ["display"]

CONF_ENERGY = "energy"
CONF_FEED = "feed"
CONF_MAX_ROWS = "max_rows"
CONF_NEW_MODEL = "new_model"

cat_printer_ns = cg.esphome_ns.namespace("cat_printer")
CatPrinter = cat_printer_ns.class_("CatPrinter", cg.Component, ble_client.BLEClientNode)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(CatPrinter),
            # Heizenergie = Schwärzung
            cv.Optional(CONF_ENERGY, default=0x4000): cv.hex_int_range(min=0, max=0xFFFF),
            cv.Optional(CONF_SPEED, default=32): cv.int_range(min=1, max=255),
            cv.Optional(CONF_FEED, default=80): cv.int_range(min=0, max=800),
            cv.Optional(CONF_MAX_ROWS, default=800): cv.int_range(min=50, max=2000),
            # nur GB03: zusätzliches 0x12 vor dem Startbefehl
            cv.Optional(CONF_NEW_MODEL, default=False): cv.boolean,
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(ble_client.BLE_CLIENT_SCHEMA)
)


async def to_code(config):
    cg.add_library("wjtje/qr-code-generator-library", "1.7.0")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await ble_client.register_ble_node(var, config)
    cg.add(var.set_energy(config[CONF_ENERGY]))
    cg.add(var.set_speed(config[CONF_SPEED]))
    cg.add(var.set_feed(config[CONF_FEED]))
    cg.add(var.set_max_rows(config[CONF_MAX_ROWS]))
    cg.add(var.set_new_model(config[CONF_NEW_MODEL]))
