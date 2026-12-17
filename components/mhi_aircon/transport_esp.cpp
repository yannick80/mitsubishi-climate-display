// ESP32: esp_http_client (mbedTLS) and ESP-IDF mdns. Runs in the client's own task.
#ifdef ESP_PLATFORM
#include <esp_http_client.h>
#include "i18n.h"

#include <cstdio>

#include "esphome/core/defines.h"
#include "transport.h"
#ifdef USE_MDNS
#include <mdns.h>
#endif

namespace mhi {

HttpAnswer http_post(const std::string &host, uint16_t port, bool tls, const std::string &path,
                     const std::string &body, uint32_t timeout_ms) {
  HttpAnswer a;
  const std::string url = std::string(tls ? "https://" : "http://") + host + ":" + std::to_string(port) + path;
  esp_http_client_config_t cfg = {};
  cfg.url = url.c_str();
  cfg.method = HTTP_METHOD_POST;
  cfg.timeout_ms = (int) timeout_ms;
  cfg.disable_auto_redirect = true;
  cfg.keep_alive_enable = false;
  cfg.buffer_size = 1024;
  cfg.buffer_size_tx = 1024;
  // The module's certificate is self-signed and names no address: nothing to check
  // it against (CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY, set by __init__.py).
  cfg.skip_cert_common_name_check = true;
  cfg.transport_type = tls ? HTTP_TRANSPORT_OVER_SSL : HTTP_TRANSPORT_OVER_TCP;
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (c == nullptr) {
    a.error = tr("kein Speicher");
    return a;
  }
  esp_http_client_set_header(c, "Content-Type", "application/json");
  esp_http_client_set_header(c, "Connection", "close");
  esp_err_t err = esp_http_client_open(c, (int) body.size());
  if (err != ESP_OK) {
    a.error = tls ? tr("keine HTTPS-Verbindung") : tr("keine Verbindung");
    esp_http_client_cleanup(c);
    return a;
  }
  if (esp_http_client_write(c, body.data(), (int) body.size()) != (int) body.size()) {
    a.error = tr("Senden fehlgeschlagen");
  } else if (esp_http_client_fetch_headers(c) < 0) {
    a.error = tr("keine Antwort");
  } else {
    a.status = esp_http_client_get_status_code(c);
    char buf[512];
    for (;;) {
      const int n = esp_http_client_read(c, buf, sizeof(buf));
      if (n <= 0) break;
      a.body.append(buf, (size_t) n);
      if (a.body.size() > 8192) break;  // the answers are about 600 bytes
    }
  }
  esp_http_client_close(c);
  esp_http_client_cleanup(c);
  return a;
}

std::vector<Found> find_modules(uint32_t wait_ms) {
  std::vector<Found> list;
#ifdef USE_MDNS
  mdns_result_t *results = nullptr;
  if (mdns_query_ptr("_beaver", "_tcp", wait_ms, 16, &results) != ESP_OK) return list;
  for (mdns_result_t *r = results; r; r = r->next) {
    if (!r->instance_name) continue;
    for (mdns_ip_addr_t *a = r->addr; a; a = a->next) {
      if (a->addr.type != ESP_IPADDR_TYPE_V4) continue;
      char ip[16];
      snprintf(ip, sizeof(ip), IPSTR, IP2STR(&a->addr.u_addr.ip4));
      bool known = false;
      for (const auto &f : list) known |= f.id == r->instance_name;
      if (!known) list.push_back({r->instance_name, ip});
      break;
    }
  }
  mdns_query_results_free(results);
#endif
  return list;
}

}  // namespace mhi
#endif
