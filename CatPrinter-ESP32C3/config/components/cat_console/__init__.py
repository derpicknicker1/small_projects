import esphome.codegen as cg
from esphome.components import ble_client, esp32_ble_tracker, font, logger
import esphome.config_validation as cv
from esphome.const import CONF_ID

from ..cat_printer import CatPrinter

DEPENDENCIES = ["cat_printer", "esp32_ble_tracker", "logger"]

CONF_PRINTER_ID = "printer_id"
CONF_FONTS = ["font_small", "font_medium", "font_large"]

cat_console_ns = cg.esphome_ns.namespace("cat_console")
CatConsole = cat_console_ns.class_(
    "CatConsole", cg.Component, esp32_ble_tracker.ESPBTDeviceListener
)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(CatConsole),
            cv.Required(CONF_PRINTER_ID): cv.use_id(CatPrinter),
            cv.Required(ble_client.CONF_BLE_CLIENT_ID): cv.use_id(ble_client.BLEClient),
            **{cv.Required(key): cv.use_id(font.Font) for key in CONF_FONTS},
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(esp32_ble_tracker.ESP_BLE_DEVICE_SCHEMA)
)


async def to_code(config):
    # Standardpuffer (65 Byte) schneidet eingefügte Zeilen ab
    logger.request_console(1024)
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await esp32_ble_tracker.register_ble_device(var, config)
    cg.add(var.set_printer(await cg.get_variable(config[CONF_PRINTER_ID])))
    cg.add(var.set_client(await cg.get_variable(config[ble_client.CONF_BLE_CLIENT_ID])))
    fonts = [await cg.get_variable(config[key]) for key in CONF_FONTS]
    cg.add(var.set_fonts(*fonts))
