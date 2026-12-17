#pragma once
// The two things the client needs from the platform: one blocking HTTP(S) POST,
// and the list of WF-RAC modules from mDNS. transport_esp.cpp on the ESP32
// (esp_http_client, ESP-IDF mdns), transport_posix.cpp on a desktop (plain HTTP
// only, no mDNS: enough for the simulated air conditioner).
#include <cstdint>
#include <string>
#include <vector>

namespace mhi {

struct HttpAnswer {
  int status = 0;     // 0: no answer at all, see `error`
  std::string body;
  std::string error;  // German, for the display
};

/// POST `body` as JSON. With `tls`: HTTPS without checking the certificate (the
/// module's is self-signed and names no address). Closes the connection after.
HttpAnswer http_post(const std::string &host, uint16_t port, bool tls, const std::string &path,
                     const std::string &body, uint32_t timeout_ms);

struct Found {
  std::string id;  // the module's MAC without colons = airconId
  std::string ip;
};
/// Asks mDNS for `_beaver._tcp` (takes `wait_ms`). Empty where there is no mDNS.
std::vector<Found> find_modules(uint32_t wait_ms);

}  // namespace mhi
