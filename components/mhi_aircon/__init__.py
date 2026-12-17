"""ESPHome component: a Mitsubishi Heavy air conditioner with the WF-RAC Wi-Fi module,
directly over its local API (HTTPS on port 51443). Which unit is chosen on the display."""

import esphome.codegen as cg
from esphome.components import socket
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_PORT, CONF_TIMEZONE
from esphome.core import CORE

DEPENDENCIES = []
MULTI_CONF = False

CONF_POLL_INTERVAL = "poll_interval"

ns = cg.esphome_ns.namespace("mhi_aircon")
MhiAircon = ns.class_("MhiAircon", cg.Component)

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(MhiAircon),
            cv.Optional(CONF_PORT, default=51443): cv.port,  # another only for the simulation
            # Reads are free; 10 s keeps the module free for Home Assistant and the app.
            cv.Optional(CONF_POLL_INTERVAL, default="10s"): cv.All(
                cv.positive_time_period_milliseconds, cv.Range(min=cv.TimePeriod(seconds=3))
            ),
            # Sent to the module when the display registers (the app does the same).
            cv.Optional(CONF_TIMEZONE, default="Europe/Berlin"): cv.string,
        }
    ).extend(cv.COMPONENT_SCHEMA),
    socket.consume_sockets(1, "mhi_aircon"),
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_port(config[CONF_PORT]))
    cg.add(var.set_poll_ms(config[CONF_POLL_INTERVAL].total_milliseconds))
    cg.add(var.set_timezone(config[CONF_TIMEZONE]))
    if CORE.is_esp32:
        from esphome.components import esp32

        esp32.request_http_client()  # esp_http_client with esp-tls and mbedTLS
        esp32.include_builtin_idf_component("tcp_transport")
        # The module's certificate is self-signed: nothing to check it against.
        esp32.add_idf_sdkconfig_option("CONFIG_ESP_TLS_INSECURE", True)
        esp32.add_idf_sdkconfig_option("CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY", True)
        # TLS buffers in the PSRAM: the internal RAM belongs to Wi-Fi and the display.
        esp32.add_idf_sdkconfig_option("CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC", True)
