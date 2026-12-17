// The network client from the command line, without ESPHome:
//   AC_HOST=127.0.0.1 AC_PORT=16443 AC_SECONDS=5 AC_SET="power=1,mode=heat,setpoint=22.5" ./livecheck
// The desktop transport speaks plain HTTP only: meant for tests/fake_aircon.py.
// AC_SET writes to the device: never against the real air conditioner without asking.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <thread>

#include "../components/mhi_aircon/client.h"

using namespace mhi;

static const char *env(const char *name, const char *fallback) {
  const char *v = getenv(name);
  return v && *v ? v : fallback;
}

static const char *MODES[] = {"auto", "kühlen", "heizen", "lüften", "entfeuchten"};

int main() {
  Client c;
  c.poll_ms = 1000;
  c.gap_ms = 200;
  c.timeout_ms = 3000;
  c.lost_ms = 3000;
  c.unix_time = []() { return (long long) time(nullptr); };
  c.log = [](bool warn, const std::string &s) { printf("%s%s\n", warn ? "WARN " : "", s.c_str()); };
  c.identity("klima-display-test", "7f0c2d1e-0b8a-4f6e-9a3b-5c4d3e2f1a0b", "Europe/Berlin");
  Client::Target t;
  t.host = env("AC_HOST", "127.0.0.1");
  t.port = (uint16_t) atoi(env("AC_PORT", "51443"));
  t.id = env("AC_ID", "");
  c.set_target(t);
  c.start();
  const int seconds = atoi(env("AC_SECONDS", "4"));
  std::string set = env("AC_SET", "");
  std::string set2 = env("AC_SET2", "");  // a second command, 3 s after the first is done
  int second_at = -1;
  uint32_t sent = 0;
  for (int i = 0; i < seconds * 4; i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
    const auto s = c.snapshot();
    if (i == second_at) {
      set = set2;
      set2.clear();
      sent = 0;
    }
    if (!set.empty() && !sent && s.has_state) {
      Settings w = s.state.s;
      size_t at = 0;
      while (at < set.size()) {
        size_t end = set.find(',', at);
        if (end == std::string::npos) end = set.size();
        const std::string kv = set.substr(at, end - at);
        const std::string k = kv.substr(0, kv.find('=')), v = kv.substr(kv.find('=') + 1);
        if (k == "power") w.power = v == "1";
        if (k == "setpoint") w.setpoint = (float) atof(v.c_str());
        if (k == "fan") w.fan = atoi(v.c_str());
        if (k == "ud") w.vane_ud = atoi(v.c_str());
        if (k == "lr") w.vane_lr = atoi(v.c_str());
        if (k == "3d") w.entrust = v == "1";
        if (k == "mode")
          for (int m = 0; m < 5; m++)
            if (v == MODES[m] || (v == "heat" && m == 2) || (v == "cool" && m == 1)) w.mode = (Mode) m;
        at = end + 1;
      }
      sent = c.send(w);
      printf("sent #%u\n", sent);
    }
    if (sent && s.done == sent) {
      printf("command #%u %s%s\n", sent, s.done_ok ? "ok" : "nicht übernommen: ", s.done_error.c_str());
      sent = (uint32_t) -1;
      if (!set2.empty()) second_at = i + 12;
    }
    if (s.waiting_lock) printf("waiting for the lock\n");
    if (i % 4 == 3 && s.has_state) {
      const auto &st = s.state;
      printf("state %s %s Soll=%.1f Lüfter=%d UD=%d LR=%d 3D=%d innen=%.2f außen=%.1f kWh=%.2f Fehler=%s online=%d\n",
             st.s.power ? "an" : "aus", MODES[(int) st.s.mode], st.s.setpoint, st.s.fan, st.s.vane_ud,
             st.s.vane_lr, st.s.entrust, st.indoor, st.outdoor, st.energy, st.error.c_str(), s.online);
    } else if (i % 4 == 3) {
      printf("no state online=%d error=%s\n", s.online, s.error.c_str());
    }
  }
  const auto s = c.snapshot();
  printf("end online=%d id=%s scheme=%s firmware=%s %s/%s accounts=%d\n", s.online, s.id.c_str(), s.scheme.c_str(),
         s.firm_type.c_str(), s.wireless.c_str(), s.mcu.c_str(), s.accounts);
  c.stop();
  return 0;
}
