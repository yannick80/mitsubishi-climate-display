#pragma once
// Drives the real user interface against tests/fake_aircon.py: setup by IP,
// then the keys of the main page and the menu. Prints ok/FAILED, then ALL DONE.
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "esphome/core/hal.h"

namespace ui_test {

inline int failures = 0;
inline void check(bool ok, const std::string &what) {
  printf("%s %s\n", ok ? "ok    " : "FAILED", what.c_str());
  fflush(stdout);
  if (!ok) failures++;
}
inline std::string label(lv_obj_t *o) { return lv_label_get_text(o); }
inline uint32_t text_color(lv_obj_t *o) {
  return lv_color_to_u32(lv_obj_get_style_text_color(o, LV_PART_MAIN)) & 0xFFFFFF;
}
inline void click(lv_obj_t *o) { lv_obj_send_event(o, LV_EVENT_CLICKED, nullptr); }

struct Step {
  const char *name;
  std::function<bool()> ready;  // wait for this …
  std::function<void()> then;   // … then do this
  uint32_t timeout_ms;
};

inline std::vector<Step> steps;
inline size_t at = 0;
inline uint32_t since = 0;

inline void loop() {
  if (steps.empty()) return;
  const uint32_t now = esphome::millis();
  if (since == 0) since = now;
  if (at >= steps.size()) {
    printf(failures ? "%d FAILED\n" : "ALL DONE\n", failures);
    fflush(stdout);
    exit(failures ? 1 : 0);
  }
  Step &s = steps[at];
  if (s.ready()) {
    s.then();
    at++;
    since = now;
  } else if (now - since > s.timeout_ms) {
    check(false, std::string("timeout: ") + s.name);
    printf("%d FAILED\n", failures + 0);
    fflush(stdout);
    exit(1);
  }
}

}  // namespace ui_test
