"""ESPHome component: choose the Wi-Fi on the display. Without `wifi:` (desktop preview) it is simulated."""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.core import CORE

MULTI_CONF = False

ns = cg.esphome_ns.namespace("wifi_setup")
WifiSetup = ns.class_("WifiSetup", cg.Component)

CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(WifiSetup)}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    if "wifi" in CORE.config:
        from esphome.components import wifi

        wifi.request_wifi_scan_results()
        wifi.request_wifi_scan_results_listener()
