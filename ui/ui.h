#pragma once
// Texts and small LVGL helpers of the display. Texts are written in German and go
// through tr() (components/mhi_aircon/i18n.h) for English.
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

#include "esphome/components/lvgl/lvgl_esphome.h"
#include "esphome/components/mhi_aircon/i18n.h"
#include "esphome/components/mhi_aircon/mhi_aircon.h"

namespace ui {

using mhi::tr;

constexpr uint32_t TEXT = 0xF2F2F2, MUTED = 0x8A8A8F, DIM = 0x4A4A4F, CARD = 0x1C1C1F, CARD_ON = 0x3A3A40;
constexpr uint32_t WARM = 0xFFC107, COLD = 0x42A5F5, AUTO = 0x66BB6A, AIR = 0xB0BEC5, DRY = 0x4DD0E1;
constexpr uint32_t WANTED = 0xFFB300, BAD = 0xEF5350, ENV = 0x4CAF50, WARN = 0xFFB300;

/// 25.7 → "25,7" (German) or "25.7" (English), NAN → "–"
inline std::string num(float v, int digits = 1) {
  if (std::isnan(v)) return "–";
  char b[24];
  snprintf(b, sizeof(b), "%.*f", digits, std::fabs(v));
  std::string s = b;
  const size_t dot = s.find('.');
  if (dot != std::string::npos) s[dot] = mhi::decimal_point();
  const bool zero = s.find_first_not_of("0,.") == std::string::npos;
  return v < 0 && !zero ? "−" + s : s;
}
inline std::string temp(float v) { return std::isnan(v) ? "–" : num(v) + " °C"; }

inline void text(lv_obj_t *label, const std::string &s) {
  if (s != lv_label_get_text(label)) lv_label_set_text(label, s.c_str());
}
inline void color(lv_obj_t *o, uint32_t c) {
  if (!lv_color_eq(lv_obj_get_style_text_color(o, LV_PART_MAIN), lv_color_hex(c)))
    lv_obj_set_style_text_color(o, lv_color_hex(c), LV_PART_MAIN);
}
inline void background(lv_obj_t *o, uint32_t c) {
  if (!lv_color_eq(lv_obj_get_style_bg_color(o, LV_PART_MAIN), lv_color_hex(c)))
    lv_obj_set_style_bg_color(o, lv_color_hex(c), LV_PART_MAIN);
}
inline void border(lv_obj_t *o, uint32_t c) {
  if (!lv_color_eq(lv_obj_get_style_border_color(o, LV_PART_MAIN), lv_color_hex(c)))
    lv_obj_set_style_border_color(o, lv_color_hex(c), LV_PART_MAIN);
}
inline void hide(lv_obj_t *o, bool hidden) {
  if (lv_obj_is_hidden(o) != hidden) lv_obj_set_hidden(o, hidden);
}

// ---- operating modes, in the order of the app
struct ModeInfo {
  mhi::Mode mode;
  const char *name;   // menu (German, through tr())
  const char *label;  // under the icon of the main page, like HEAT on the remote
  const char *icon;
  uint32_t color;
};
inline const ModeInfo MODES[] = {
    {mhi::Mode::AUTO, "Auto", "AUTO", "\U000F1B17", AUTO},           // thermostat-auto
    {mhi::Mode::COOL, "Kühlen", "KÜHLEN", "\U000F0717", COLD},       // snowflake
    {mhi::Mode::HEAT, "Heizen", "HEIZEN", "\U000F0599", WARM},       // weather-sunny
    {mhi::Mode::FAN, "Lüften", "LÜFTEN", "\U000F0210", AIR},         // fan
    {mhi::Mode::DRY, "Entfeuchten", "ENTFEUCHTEN", "\U000F058E", DRY},  // water-percent
};
inline const ModeInfo &mode_info(mhi::Mode m) {
  for (const auto &i : MODES)
    if (i.mode == m) return i;
  return MODES[0];
}

inline std::string fan_name(int f) { return f == 0 ? tr("Auto") : tr("Stufe ") + std::to_string(f); }
inline std::string vane_ud_name(int v) {
  static const char *const N[] = {"Schwenken", "Oben", "Oben-Mitte", "Mitte-Unten", "Unten"};
  return v >= 0 && v <= 4 ? tr(N[v]) : "–";
}
inline std::string vane_lr_name(int v) {
  // Positions 6 and 7 split the air to both sides (pywfrac: left_right, right_left).
  static const char *const N[] = {"Schwenken",   "Ganz links",  "Halb links",   "Mitte",
                                  "Halb rechts", "Ganz rechts", "Links-Rechts", "Rechts-Links"};
  return v >= 0 && v <= 7 ? tr(N[v]) : "–";
}

/// "M05 – …": a few codes from MHI's manuals, else only the code.
inline std::string error_text(const std::string &code) {
  if (code == "00" || code.empty()) return "";
  return tr("Störung ") + code;
}

}  // namespace ui
