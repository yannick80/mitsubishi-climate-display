// Desktop: plain HTTP over BSD sockets, for the simulated air conditioner and the
// preview. HTTPS is not offered here: the client then falls back to HTTP.
#ifndef ESP_PLATFORM
#include <arpa/inet.h>
#include "i18n.h"
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>

#include "transport.h"

namespace mhi {

static long long now_ms() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

HttpAnswer http_post(const std::string &host, uint16_t port, bool tls, const std::string &path,
                     const std::string &body, uint32_t timeout_ms) {
  HttpAnswer a;
  if (tls) {
    a.error = tr("HTTPS gibt es hier nicht");
    return a;
  }
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
    a.error = tr("ungültige Adresse");
    return a;
  }
  const int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) {
    a.error = tr("kein Socket");
    return a;
  }
  const long long deadline = now_ms() + timeout_ms;
  auto wait = [&](short events) {
    pollfd p{fd, events, 0};
    const long long left = deadline - now_ms();
    return left > 0 && poll(&p, 1, (int) left) == 1;
  };
  fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
  if (connect(fd, (sockaddr *) &addr, sizeof(addr)) != 0 && errno != EINPROGRESS) {
    a.error = tr("Verbindung abgelehnt");
    close(fd);
    return a;
  }
  int err = 0;
  socklen_t len = sizeof(err);
  if (!wait(POLLOUT) || getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) != 0 || err != 0) {
    a.error = err ? tr("Verbindung abgelehnt") : tr("keine Antwort");
    close(fd);
    return a;
  }
  const std::string req = "POST " + path + " HTTP/1.1\r\nHost: " + host + ":" + std::to_string(port) +
                          "\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(body.size()) +
                          "\r\nConnection: close\r\n\r\n" + body;
  size_t sent = 0;
  while (sent < req.size()) {
    if (!wait(POLLOUT)) break;
    const ssize_t n = send(fd, req.data() + sent, req.size() - sent, 0);
    if (n <= 0) break;
    sent += (size_t) n;
  }
  std::string raw;
  char buf[1024];
  while (sent == req.size() && wait(POLLIN)) {
    const ssize_t n = recv(fd, buf, sizeof(buf), 0);
    if (n <= 0) break;
    raw.append(buf, (size_t) n);
  }
  close(fd);
  const size_t head = raw.find("\r\n\r\n");
  if (raw.compare(0, 5, "HTTP/") != 0 || head == std::string::npos) {
    a.error = tr("keine Antwort");
    return a;
  }
  a.status = atoi(raw.c_str() + raw.find(' ') + 1);
  a.body = raw.substr(head + 4);
  return a;
}

std::vector<Found> find_modules(uint32_t) { return {}; }

}  // namespace mhi
#endif
