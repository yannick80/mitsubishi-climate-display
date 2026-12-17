#pragma once
// Setup on the display: Wi-Fi and air conditioner, step by step. One page (ui/setup.yaml)
// whose parts are shown in turn; this is the logic behind it.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "esphome/components/wifi_setup/wifi_setup.h"
#include "places.h"
#include "ui.h"
#include "esphome/components/mhi_aircon/protocol.h"

namespace ui {

/// On-screen keyboard with every ASCII character (QWERTZ in German, QWERTY in English):
/// the keyboard of LVGL lacks ^ ` | ~, and Wi-Fi passwords may contain them.
class Keyboard {
 public:
  enum Layout { LETTERS, SYMBOLS, NUMBERS };
  std::function<void()> on_ok;

  void create(lv_obj_t *matrix, lv_obj_t *area) {
    matrix_ = matrix, area_ = area;
    lv_obj_add_event_cb(matrix, [](lv_event_t *e) { static_cast<Keyboard *>(lv_event_get_user_data(e))->pressed_(); },
                        LV_EVENT_VALUE_CHANGED, this);
    show(LETTERS);
  }
  void show(Layout layout) {
    layout_ = layout;
    shift_ = 0;
    draw_();
  }

 protected:
  static constexpr const char *SHIFT = "\U000F0636", *BACK = "\U000F0B5C", *OK = "OK", *SPACE_DE = "Leerzeichen",
                              *SPACE_EN = "Space", *TO_SYMBOLS = "#+=", *TO_LETTERS = "abc";
  static bool space_(const std::string &key) { return key == SPACE_DE || key == SPACE_EN; }

  void draw_() {
    static const char *const LOWER[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
                                        "q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "\n",
                                        "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
                                        SHIFT, "y", "x", "c", "v", "b", "n", "m", BACK, "\n",
                                        TO_SYMBOLS, "-", SPACE_DE, ".", OK, nullptr};
    static const char *const UPPER[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
                                        "Q", "W", "E", "R", "T", "Z", "U", "I", "O", "P", "\n",
                                        "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
                                        SHIFT, "Y", "X", "C", "V", "B", "N", "M", BACK, "\n",
                                        TO_SYMBOLS, "-", SPACE_DE, ".", OK, nullptr};
    static const char *const SIGNS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
                                        "!", "\"", "#", "$", "%", "&", "/", "(", ")", "=", "\n",
                                        "?", "*", "+", "~", "'", "`", "^", "<", ">", "|", "\n",
                                        "{", "}", "[", "]", "\\", ";", ":", ",", "_", "@", BACK, "\n",
                                        TO_LETTERS, "-", SPACE_DE, ".", OK, nullptr};
    static const char *const LOWER_EN[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
                                           "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
                                           "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
                                           SHIFT, "z", "x", "c", "v", "b", "n", "m", BACK, "\n",
                                           TO_SYMBOLS, "-", SPACE_EN, ".", OK, nullptr};
    static const char *const UPPER_EN[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
                                           "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
                                           "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
                                           SHIFT, "Z", "X", "C", "V", "B", "N", "M", BACK, "\n",
                                           TO_SYMBOLS, "-", SPACE_EN, ".", OK, nullptr};
    static const char *const SIGNS_EN[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
                                           "!", "\"", "#", "$", "%", "&", "/", "(", ")", "=", "\n",
                                           "?", "*", "+", "~", "'", "`", "^", "<", ">", "|", "\n",
                                           "{", "}", "[", "]", "\\", ";", ":", ",", "_", "@", BACK, "\n",
                                           TO_LETTERS, "-", SPACE_EN, ".", OK, nullptr};
    static const char *const DIGITS[] = {"1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", "\n",
                                         "-", "0", ".", "\n", BACK, OK, nullptr};
    const bool en = mhi::english();
    const char *const *map = layout_ == NUMBERS ? DIGITS
                             : layout_ == SYMBOLS ? (en ? SIGNS_EN : SIGNS)
                             : shift_ ? (en ? UPPER_EN : UPPER)
                                      : (en ? LOWER_EN : LOWER);
    lv_buttonmatrix_set_map(matrix_, map);
    uint32_t button = 0;
    for (const char *const *t = map; *t; t++) {
      const std::string key = *t;
      if (key == "\n") continue;
      const bool command = key == SHIFT || key == OK || key == TO_SYMBOLS || key == TO_LETTERS;
      lv_buttonmatrix_clear_button_ctrl(matrix_, button, LV_BUTTONMATRIX_CTRL_CHECKED);
      // Letters react to the touch itself, what changes the page to the release.
      if (key != BACK) lv_buttonmatrix_set_button_ctrl(matrix_, button, LV_BUTTONMATRIX_CTRL_NO_REPEAT);
      if (command) lv_buttonmatrix_set_button_ctrl(matrix_, button, LV_BUTTONMATRIX_CTRL_CLICK_TRIG);
      if (key == OK || (key == SHIFT && shift_)) lv_buttonmatrix_set_button_ctrl(matrix_, button, LV_BUTTONMATRIX_CTRL_CHECKED);
      const bool wide = layout_ != NUMBERS;
      lv_buttonmatrix_set_button_width(matrix_, button,
                                       !wide ? 1 : space_(key) ? 8 : key == OK ? 5 : command && key != SHIFT ? 4
                                       : (key == SHIFT || (key == BACK && layout_ == LETTERS)) ? 3 : 2);
      button++;
    }
  }

  void pressed_() {
    const uint32_t id = lv_buttonmatrix_get_selected_button(matrix_);
    if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
    const char *text = lv_buttonmatrix_get_button_text(matrix_, id);
    if (!text) return;
    const std::string key = text;  // the map may change below
    if (key == OK) {
      if (on_ok) on_ok();
    } else if (key == SHIFT) {
      shift_ = (shift_ + 1) % 3;  // one letter, all letters, off
      draw_();
    } else if (key == TO_SYMBOLS || key == TO_LETTERS) {
      show(key == TO_SYMBOLS ? SYMBOLS : LETTERS);
    } else if (key == BACK) {
      lv_textarea_delete_char(area_);
    } else {
      lv_textarea_add_text(area_, space_(key) ? " " : key.c_str());
      if (shift_ == 1 && lv_obj_is_valid(matrix_) && key[0] >= 'A' && key[0] <= 'Z') {
        shift_ = 0;
        draw_();
      }
    }
  }

  lv_obj_t *matrix_ = nullptr, *area_ = nullptr;
  Layout layout_ = LETTERS;
  int shift_ = 0;
};

class Setup {
 public:
  enum Step { CLOSED, HOME, WIFI_LIST, WIFI_NAME, WIFI_PASSWORD, WIFI_RESULT, UNIT_LIST, UNIT_IP, UNIT_RESULT, DISPLAY, PLACE_COUNTRY, PLACE_CITY, PLACE_LAT, PLACE_LON };

  // ---- set once by ui/setup.yaml
  esphome::wifi_setup::WifiSetup *wifi = nullptr;
  esphome::mhi_aircon::MhiAircon *ac = nullptr;
  lv_obj_t *title, *home, *home_wifi, *home_unit;
  lv_obj_t *home_wifi_title, *home_unit_title, *home_language_title, *home_language, *home_help;
  std::function<void(mhi::Language)> set_language;  // stores it

  // ---- display: night hours and brightness (globals of ui/setup.yaml, kept across restarts)
  int *night_from = nullptr, *night_to = nullptr, *bri_day = nullptr, *bri_night = nullptr;
  int def_night_from = 22, def_night_to = 6, def_bri_day = 90, def_bri_night = 35;  // "Standardwerte"
  lv_obj_t *display, *home_display_title, *home_display;
  lv_obj_t *night_title, *night_hint, *night_until, *roll_from, *roll_to;
  lv_obj_t *bri_title, *day_label, *day_slider, *day_pct, *night_label, *night_slider, *night_pct, *defaults_text;
  std::function<void()> display_changed;     // the stored values apply now (backlight)
  std::function<void(int)> show_brightness;  // a slider is dragged: this level for now

  // ---- the sun: night from sunset to sunrise, brightness glides with it
  bool *by_sun = nullptr;                    // night by the sun instead of the hours
  bool def_by_sun = false;
  float *latitude = nullptr, *longitude = nullptr;  // NAN: none chosen, the timezone's city counts
  uint32_t *place_city = nullptr;            // places::hash of the chosen city, 0: typed coordinates
  std::string timezone;                      // "Europe/Berlin": its city until one is chosen
  lv_obj_t *mode_hours, *mode_sun, *sun_times, *place_row, *place_title, *place;
  std::function<float()> sun_elevation;      // degrees above the horizon now; NAN without time
  std::function<std::string()> sun_times_text;  // next sunset and sunrise, for the page
  std::function<void()> place_changed;       // hand the place to the sun calculation
  static constexpr float SUNSET = -0.833f;   // the sun's upper edge on the horizon
  static constexpr float RAMP = 6.0f;        // day level from +6°, night level from -6°

  bool chosen_place() const { return latitude && !std::isnan(*latitude) && !std::isnan(*longitude); }
  const places::City *timezone_city() const { return places::for_timezone(timezone); }
  bool has_place() const { return chosen_place() || timezone_city(); }
  /// The place for the sun: the chosen one, else the city of the timezone; NAN without either.
  float place_lat() const { return chosen_place() ? *latitude : timezone_city() ? timezone_city()->lat : NAN; }
  float place_lon() const { return chosen_place() ? *longitude : timezone_city() ? timezone_city()->lon : NAN; }
  float elevation() const { return has_place() && sun_elevation ? sun_elevation() : NAN; }
  bool night_by_sun() const { return by_sun && *by_sun && has_place(); }

  /// Night: by the sun when chosen and a place is set, else the hours from..to (from > to spans
  /// midnight, from == to: never). No time: day.
  bool is_night(bool time_valid, int hour) const {
    if (night_by_sun()) {
      const float e = elevation();
      if (!std::isnan(e)) return e < SUNSET;
    }
    if (!night_from || !time_valid || *night_from == *night_to) return false;
    return *night_from > *night_to ? hour >= *night_from || hour < *night_to : hour >= *night_from && hour < *night_to;
  }
  /// Backlight 0–1: with a place it glides with the sun between the night level (-6° and
  /// lower) and the day level (+6° and higher), as on the kids display; else by the night.
  float level(bool time_valid, int hour) const {
    if (!bri_day) return 0.9f;
    const float day = *bri_day / 100.0f, night = *bri_night / 100.0f, e = elevation();
    if (!std::isnan(e)) {
      if (e >= RAMP) return day;
      if (e <= -RAMP) return night;
      return night + (day - night) * (e + RAMP) / (2 * RAMP);
    }
    return is_night(time_valid, hour) ? night : day;
  }
  void set_night_by_sun(bool sun) {
    if (!by_sun) return;
    *by_sun = sun;
    sync_display_();
    changed_();
  }
  /// "Ort": country, then the nearest larger city (the chosen one's country right away)
  void edit_place() {
    const places::City *c = place_city ? places::by_hash(*place_city) : nullptr;
    if (!c && !chosen_place()) c = timezone_city();
    if (c) {
      country_ = c->country;
      return go(PLACE_CITY);
    }
    go(PLACE_COUNTRY);
  }
  void set_night(bool from, int hour) {
    if (!night_from) return;
    (from ? *night_from : *night_to) = hour;
    changed_();
  }
  /// While dragging: the number and the level itself; on release: stored.
  void drag_brightness(bool night, int pct) {
    text(night ? night_pct : day_pct, std::to_string(pct) + " %");
    if (show_brightness) show_brightness(pct);
  }
  void set_brightness(bool night, int pct) {
    if (!bri_day) return;
    (night ? *bri_night : *bri_day) = pct;
    changed_();
  }
  void defaults() {
    if (!night_from) return;
    *night_from = def_night_from, *night_to = def_night_to, *bri_day = def_bri_day, *bri_night = def_bri_night;
    if (by_sun) *by_sun = def_by_sun;  // the place stays
    sync_display_();
    changed_();
  }
  lv_obj_t *list, *rows, *list_hint, *list_manual;
  lv_obj_t *input, *input_hint, *input_note, *area, *keys;
  lv_obj_t *result, *result_icon, *result_title, *result_text, *result_button;
  const lv_font_t *icons = nullptr, *normal = nullptr, *small = nullptr;
  std::function<void()> leave;  // to the overview

  void create() {
    if (ready_) return;
    ready_ = true;
    keyboard_.create(keys, area);
    keyboard_.on_ok = [this]() { submit(); };
    lv_obj_set_state(area, LV_STATE_FOCUSED, true);  // shows the cursor
    lv_obj_add_event_cb(area, [](lv_event_t *e) { static_cast<Setup *>(lv_event_get_user_data(e))->count_(); },
                        LV_EVENT_VALUE_CHANGED, this);
  }

  bool is_open() const { return step_ != CLOSED; }
  bool complete() const { return wifi && wifi->configured() && ac->configured(); }
  Step step() const { return step_; }

  void open() {
    create();
    go(HOME);
  }
  void close() {
    if (!is_open()) return;
    stop_();
    clear_input_();
    step_ = CLOSED;
  }

  void back() {
    switch (step_) {
      case HOME: leave(); return;
      case WIFI_NAME:
      case WIFI_PASSWORD: go(WIFI_LIST); return;
      case WIFI_RESULT:
        if (wifi->trial() == esphome::wifi_setup::WifiSetup::Trial::FAILED) return retry_();
        go(HOME);
        return;
      case UNIT_IP: go(UNIT_LIST); return;
      case PLACE_COUNTRY: go(DISPLAY); return;
      case PLACE_CITY:
      case PLACE_LAT: go(PLACE_COUNTRY); return;
      case PLACE_LON: edit_coordinates_(); return;
      case UNIT_RESULT:
        if (ac->trial() == esphome::mhi_aircon::MhiAircon::Trial::FAILED) return retry_();
        go(HOME);
        return;
      default: go(HOME);
    }
  }

  /// Deutsch ⇄ English, from the start page
  void toggle_language() {
    const auto next = mhi::english() ? mhi::GERMAN : mhi::ENGLISH;
    mhi::language = next;
    if (set_language) set_language(next);
    go(step_);
  }

  /// "Anderes Netz" / "IP-Adresse" below the list
  void manual() {
    if (step_ == WIFI_LIST) {
      ssid_.clear();
      open_network_ = false;
      ask_(WIFI_NAME);
    } else if (step_ == UNIT_LIST) {
      id_.clear();
      ip_ = ac->configured_host();
      ask_(UNIT_IP);
      lv_textarea_set_text(area, ip_.c_str());  // usually only a digit changes
      count_();
    } else if (step_ == PLACE_COUNTRY || step_ == PLACE_CITY) {
      edit_coordinates_();
    }
  }

  /// "OK" on the keyboard
  void submit() {
    const std::string s = lv_textarea_get_text(area);
    if (step_ == WIFI_NAME) {
      if (s.empty() || s.size() > 32) return complain_(tr("1 bis 32 Zeichen"));
      ssid_ = s;
      ask_(WIFI_PASSWORD);
    } else if (step_ == WIFI_PASSWORD) {
      if (s.empty() && !hidden_()) return complain_(tr("Passwort fehlt"));
      if (!s.empty() && s.size() < 8) return complain_(tr("Mindestens 8 Zeichen"));
      wifi->try_out(ssid_, s);
      go(WIFI_RESULT);
    } else if (step_ == UNIT_IP) {
      if (!mhi::valid_ip(s)) return complain_(tr("Vier Zahlen, z. B. 192.168.1.100"));
      ip_ = s;
      ac->try_out(id_, ip_);
      go(UNIT_RESULT);
    } else if (step_ == PLACE_LAT) {
      if (s.empty()) {  // none chosen: the timezone's city again
        *latitude = NAN, *longitude = NAN;
        if (place_city) *place_city = 0;
        return place_done_();
      }
      float v;
      if (!number_(s, v) || v < -90 || v > 90) return complain_(tr("Zwischen −90 und 90"));
      lat_ = v;
      ask_(PLACE_LON);
      if (has_place()) lv_textarea_set_text(area, coordinate_(*longitude).c_str());
      count_();
    } else if (step_ == PLACE_LON) {
      float v;
      if (!number_(s, v) || v < -180 || v > 180) return complain_(tr("Zwischen −180 und 180"));
      *latitude = lat_, *longitude = v;
      if (place_city) *place_city = 0;
      place_done_();
    }
  }

  void result_action() {
    if (step_ == WIFI_RESULT) {
      if (wifi->trial() == esphome::wifi_setup::WifiSetup::Trial::OK) return go(ac->configured() ? HOME : UNIT_LIST);
      if (wifi->trial() == esphome::wifi_setup::WifiSetup::Trial::FAILED) return retry_();
      go(WIFI_LIST);
    } else if (step_ == UNIT_RESULT) {
      if (ac->trial() == esphome::mhi_aircon::MhiAircon::Trial::OK) return leave();
      if (ac->trial() == esphome::mhi_aircon::MhiAircon::Trial::FAILED) return retry_();
      go(UNIT_LIST);
    }
  }

  void go(Step step) {
    stop_();
    if (step == HOME || step == WIFI_LIST || step == UNIT_LIST) clear_input_();
    step_ = step;
    hide(home, step != HOME);
    hide(list, step != WIFI_LIST && step != UNIT_LIST && step != PLACE_COUNTRY && step != PLACE_CITY);
    hide(input, step != WIFI_NAME && step != WIFI_PASSWORD && step != UNIT_IP && step != PLACE_LAT && step != PLACE_LON);
    hide(result, step != WIFI_RESULT && step != UNIT_RESULT);
    hide(display, step != DISPLAY);
    if (step == DISPLAY) sync_display_();
    if (step == WIFI_LIST || step == UNIT_LIST) {
      lv_obj_clean(rows);
      since_ = esphome::millis();
      text(list_manual, tr(step == WIFI_LIST ? "Anderes Netz …" : "IP-Adresse eingeben …"));
      if (step == WIFI_LIST) wifi->start_search();
      if (step == UNIT_LIST) ac->start_search();
    }
    if (step == PLACE_COUNTRY || step == PLACE_CITY) show_places_();
    text(title, tr(step == HOME ? "Einrichtung" : step == DISPLAY ? "Anzeige" : step >= PLACE_COUNTRY ? "Ort" : step <= WIFI_RESULT ? "WLAN" : "Klimaanlage"));
    tick();
  }

  /// A few times per second while the page is open.
  void tick() {
    if (step_ == HOME) {
      text(home_wifi_title, tr("WLAN"));
      text(home_unit_title, tr("Klimaanlage"));
      text(home_language_title, tr("Sprache · Language"));
      text(home_display_title, tr("Anzeige"));
      text(home_display, display_summary_());
      text(home_language, mhi::english() ? "English" : "Deutsch");
      text(home_help, tr("Das Display sucht die Klimaanlage (WLAN-Modul WF-RAC) im WLAN; findet es sie nicht, gibst "
                         "du ihre IP-Adresse ein. Neue Angaben gelten erst, wenn die Verbindung damit klappt."));
      text(home_wifi, wifi->connected()    ? wifi->ssid() + " · " + wifi->ip()
                      : wifi->configured() ? wifi->ssid() + tr(" · nicht verbunden")
                                           : std::string(tr("Noch nicht eingerichtet")));
      color(home_wifi, wifi->connected() ? ENV : WARN);
      text(home_unit, ac->online()       ? tr("Verbunden · ") + ac->configured_host()
                      : ac->configured() ? ac->configured_host() + " · " + (ac->error().empty() ? tr("verbinde …") : ac->error())
                                         : std::string(tr("Noch nicht eingerichtet")));
      color(home_unit, ac->online() ? ENV : WARN);
    } else if (step_ == DISPLAY) {
      text(night_title, tr("Nachtmodus"));
      text(night_hint, tr("dunkel, wenn niemand tippt"));
      text(night_until, tr("bis"));
      text(bri_title, tr("Helligkeit"));
      text(day_label, tr("Tag"));
      text(night_label, tr("Nacht"));
      text(defaults_text, tr("Standardwerte"));
      const bool sun = by_sun && *by_sun;
      text(lv_obj_get_child(mode_hours, 0), tr("Uhrzeit"));
      text(lv_obj_get_child(mode_sun, 0), tr("Sonne"));
      background(mode_hours, sun ? 0x2A2A2D : 0x42A5F5);
      background(mode_sun, sun ? 0x42A5F5 : 0x2A2A2D);
      color(lv_obj_get_child(mode_hours, 0), sun ? MUTED : 0x0E0E10);
      color(lv_obj_get_child(mode_sun, 0), sun ? 0x0E0E10 : MUTED);
      hide(roll_from, sun);
      hide(roll_to, sun);
      hide(night_until, sun);
      hide(sun_times, !sun);
      if (sun) text(sun_times, !has_place() ? std::string(tr("Erst den Ort eingeben"))
                               : sun_times_text ? sun_times_text() : std::string());
      text(place_title, tr("Ort"));
      text(place, has_place() ? place_text_() : std::string(tr("nicht gesetzt")));
      color(place, has_place() || !sun ? MUTED : WARN);
    } else if (step_ == WIFI_LIST) {
      show_networks_();
    } else if (step_ == UNIT_LIST) {
      show_devices_();
    } else if (step_ == WIFI_RESULT) {
      using Trial = esphome::wifi_setup::WifiSetup::Trial;
      const Trial t = wifi->trial();
      show_result_(t == Trial::RUNNING, t == Trial::OK, tr(t == Trial::OK ? "WLAN verbunden" : "Keine Verbindung"),
                   t == Trial::OK ? ssid_ + " · " + wifi->ip() : t == Trial::RUNNING ? ssid_ : wifi->trial_error(),
                   tr(ac->configured() ? "Fertig" : "Weiter"));
    } else if (step_ == UNIT_RESULT) {
      using Trial = esphome::mhi_aircon::MhiAircon::Trial;
      const Trial t = ac->trial();
      show_result_(t == Trial::RUNNING, t == Trial::OK, tr(t == Trial::OK ? "Klimaanlage verbunden" : "Keine Verbindung"),
                   t == Trial::FAILED ? ac->trial_error() : t == Trial::OK ? ip_ + " · " + mac_(ac->configured_id()) : ip_,
                   tr("Fertig"));
    }
  }

  /// A row of the list was tapped.
  void pick(size_t i) {
    if (step_ == PLACE_COUNTRY && i < shown_.size()) {
      country_ = shown_[i];
      return go(PLACE_CITY);
    }
    if (step_ == PLACE_CITY && i < shown_.size()) {
      const auto &c = places::CITIES[shown_[i]];
      *latitude = c.lat, *longitude = c.lon;
      if (place_city) *place_city = places::hash(c.name);
      return place_done_();
    }
    if (step_ == WIFI_LIST && i < wifi->networks().size()) {
      const auto n = wifi->networks()[i];
      ssid_ = n.ssid;
      open_network_ = !n.locked;
      from_list_ = true;
      if (n.locked) return ask_(WIFI_PASSWORD);
      wifi->try_out(ssid_, "");
      go(WIFI_RESULT);
    } else if (step_ == UNIT_LIST && i < ac->found().size()) {
      const auto d = ac->found()[i];
      id_ = d.id;
      ip_ = d.ip;
      ac->try_out(id_, ip_);
      go(UNIT_RESULT);
    }
  }

 protected:
  bool hidden_() const { return !from_list_; }

  void changed_() {
    if (display_changed) display_changed();
  }
  void place_done_() {
    if (place_changed) place_changed();
    changed_();
    go(DISPLAY);
  }
  /// "50.11" or "-8.5": the number keyboard writes a point
  static bool number_(const std::string &s, float &out) {
    if (s.empty() || s == "-" || s == ".") return false;
    char *end = nullptr;
    out = strtof(s.c_str(), &end);
    return end && *end == 0 && !std::isnan(out);
  }
  static std::string coordinate_(float v) {
    char b[16];
    snprintf(b, sizeof(b), "%.4f", v);
    std::string s = b;  // without trailing zeros
    while (s.size() > 1 && s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s;
  }
  /// "50,11° N · 8,68° O"
  static std::string coordinates_(float lat, float lon) {
    return num(std::fabs(lat), 2) + "° " + (lat >= 0 ? "N" : "S") + " · " + num(std::fabs(lon), 2) + "° " +
           (lon >= 0 ? tr("O") : "W");
  }
  /// "Frankfurt am Main", "Berlin (Zeitzone)" or the typed coordinates
  std::string place_text_() const {
    if (chosen_place()) {
      const places::City *c = place_city ? places::by_hash(*place_city) : nullptr;
      return c ? std::string(c->name) : coordinates_(*latitude, *longitude);
    }
    if (const places::City *c = timezone_city()) return c->name + std::string(tr(" (Zeitzone)"));
    return tr("nicht gesetzt");
  }
  void edit_coordinates_() {
    ask_(PLACE_LAT);
    if (chosen_place()) lv_textarea_set_text(area, coordinate_(*latitude).c_str());
    count_();
  }
  /// The country or city list; rows as for networks and modules.
  void show_places_() {
    lv_obj_clean(rows);
    lv_obj_scroll_to_y(rows, 0, LV_ANIM_OFF);
    shown_.clear();
    const places::City *current = place_city && *place_city ? places::by_hash(*place_city) : nullptr;
    if (!current && !chosen_place()) current = timezone_city();
    uint32_t row = 0, mark = 0;
    if (step_ == PLACE_COUNTRY) {
      for (int i = 0; i < places::PINNED; i++) shown_.push_back(i);
      std::vector<int> rest;
      for (int i = places::PINNED; i < places::COUNTRY_COUNT; i++) rest.push_back(i);
      std::sort(rest.begin(), rest.end(), [](int a, int b) {
        return std::string(tr(places::COUNTRIES[a])) < std::string(tr(places::COUNTRIES[b]));
      });
      shown_.insert(shown_.end(), rest.begin(), rest.end());
      for (int k : shown_) {
        int n = 0;
        for (const auto &c : places::CITIES) n += c.country == k;
        if (current && current->country == k) mark = row;
        row_(row++, tr(places::COUNTRIES[k]), std::to_string(n) + tr(" Städte"), "\U000F0142");
      }
      text(list_hint, tr("Land wählen"));
    } else {
      for (int i = 0; i < places::CITY_COUNT; i++) {
        const auto &c = places::CITIES[i];
        if (c.country != country_) continue;
        shown_.push_back(i);
        const bool here = current == &c;
        if (here) mark = row;
        row_(row++, c.name, here ? tr("bisher") : "", "\U000F0142");
      }
      text(list_hint, tr("Nächstgelegene größere Stadt"));
    }
    text(list_manual, tr("Koordinaten eingeben …"));
    lv_obj_update_layout(rows);
    if (mark) lv_obj_scroll_to_view(lv_obj_get_child(rows, (int32_t) mark), LV_ANIM_OFF);
  }
  void sync_display_() {
    if (!night_from) return;
    lv_roller_set_selected(roll_from, (uint32_t) *night_from, LV_ANIM_OFF);
    lv_roller_set_selected(roll_to, (uint32_t) *night_to, LV_ANIM_OFF);
    lv_slider_set_value(day_slider, *bri_day, LV_ANIM_OFF);
    lv_slider_set_value(night_slider, *bri_night, LV_ANIM_OFF);
    text(day_pct, std::to_string(*bri_day) + " %");
    text(night_pct, std::to_string(*bri_night) + " %");
  }
  /// "Nacht 22–6 Uhr · 90 % / 35 %"
  std::string display_summary_() const {
    if (!night_from) return "";
    const std::string levels = std::to_string(*bri_day) + " % / " + std::to_string(*bri_night) + " %";
    if (by_sun && *by_sun) return (has_place() ? tr("Nacht nach der Sonne · ") : tr("Sonne, Ort fehlt · ")) + levels;
    if (*night_from == *night_to) return tr("Kein Nachtmodus · ") + levels;
    return tr("Nacht ") + std::to_string(*night_from) + "–" + std::to_string(*night_to) + tr(" Uhr") + " · " + levels;
  }

  void stop_() {
    if (step_ == WIFI_LIST) wifi->stop_search();
    if (step_ == UNIT_LIST) ac->stop_search();
    // Left before the end: the connection before comes back.
    if (step_ == WIFI_RESULT) wifi->cancel_trial();
    if (step_ == UNIT_RESULT) ac->cancel_trial();
  }

  void clear_input_() { lv_textarea_set_text(area, ""); }

  /// What was typed is still there: one wrong character out of 16 must not mean all again.
  void retry_() {
    const bool wlan = step_ == WIFI_RESULT;
    if (wlan && open_network_) return go(WIFI_LIST);
    show_input_(wlan ? WIFI_PASSWORD : UNIT_IP);
  }

  void ask_(Step step) {
    if (step == WIFI_NAME) from_list_ = false;
    clear_input_();
    show_input_(step);
  }

  void show_input_(Step step) {
    go(step);
    lv_textarea_set_max_length(area, step == WIFI_NAME ? 32 : step == WIFI_PASSWORD ? 63 : 15);
    text(input_hint, step == WIFI_NAME       ? std::string(tr("Name des WLANs (SSID)"))
                     : step == WIFI_PASSWORD ? tr("Passwort für „") + ssid_ + tr("“")
                     : step == PLACE_LAT     ? std::string(tr("Breitengrad, z. B. 50.11 (Süden mit Minus)"))
                     : step == PLACE_LON     ? std::string(tr("Längengrad, z. B. 8.68 (Westen mit Minus)"))
                                             : std::string(tr("IP-Adresse der Klimaanlage (WLAN-Modul)")));
    keyboard_.show(step == WIFI_NAME || step == WIFI_PASSWORD ? Keyboard::LETTERS : Keyboard::NUMBERS);
    count_();
  }

  void count_() {
    const size_t n = std::string(lv_textarea_get_text(area)).size();
    color(input_note, MUTED);
    text(input_note, step_ == UNIT_IP                             ? std::string(tr("In der App: Gerät → Info, oder im Router"))
                     : step_ == PLACE_LAT && !n                    ? std::string(tr("Leer lassen: Ort der Zeitzone"))
                     : step_ == PLACE_LAT || step_ == PLACE_LON    ? std::string(tr("Google Maps: lange auf den Ort tippen"))
                     : step_ == WIFI_PASSWORD && !from_list_ && !n ? std::string(tr("Leer lassen, wenn es offen ist"))
                     : step_ == WIFI_PASSWORD                      ? std::to_string(n) + tr(" Zeichen")
                                                                   : std::string());
  }
  void complain_(const std::string &why) {
    text(input_note, why);
    color(input_note, WARN);
  }

  void show_result_(bool running, bool ok, const std::string &head, const std::string &detail, const char *next) {
    text(result_icon, running ? "\U000F051F" : ok ? "\U000F05E0" : "\U000F0028");
    color(result_icon, running ? MUTED : ok ? ENV : BAD);
    text(result_title, running ? std::string(tr("Verbinde …")) : head);
    text(result_text, detail);
    text(result_button, tr(running ? "Abbrechen" : ok ? next : "Eingabe ändern"));
  }

  /// Row `i` of the list, created when needed: name, small line below, icon on the right.
  void row_(uint32_t i, const std::string &name, const std::string &sub, const char *icon) {
    lv_obj_t *row;
    if (i < lv_obj_get_child_count(rows)) {
      row = lv_obj_get_child(rows, (int32_t) i);
    } else {
      row = lv_obj_create(rows);
      lv_obj_remove_style_all(row);
      lv_obj_set_size(row, 456, 54);
      lv_obj_set_y(row, (int32_t) i * 62);
      lv_obj_set_style_bg_color(row, lv_color_hex(CARD), LV_PART_MAIN);
      lv_obj_set_style_bg_color(row, lv_color_hex(0x44444A), (lv_style_selector_t) LV_PART_MAIN | (lv_style_selector_t) LV_STATE_PRESSED);
      lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_PART_MAIN);
      lv_obj_set_style_radius(row, 12, LV_PART_MAIN);
      lv_obj_set_scrollable(row, false);
      lv_obj_set_clickable(row, true);
      lv_obj_t *a = lv_label_create(row), *b = lv_label_create(row), *c = lv_label_create(row);
      lv_obj_set_style_text_color(row, lv_color_hex(TEXT), LV_PART_MAIN);  // inherited by the labels
      lv_obj_set_style_text_font(a, normal, LV_PART_MAIN);
      lv_obj_set_width(a, 370);
      lv_label_set_long_mode(a, LV_LABEL_LONG_MODE_DOTS);
      lv_obj_set_height(a, 24);
      lv_obj_align(a, LV_ALIGN_TOP_LEFT, 14, 6);
      lv_obj_set_style_text_font(b, small, LV_PART_MAIN);
      lv_obj_set_style_text_color(b, lv_color_hex(MUTED), LV_PART_MAIN);
      lv_obj_align(b, LV_ALIGN_TOP_LEFT, 14, 30);
      lv_obj_set_style_text_font(c, icons, LV_PART_MAIN);
      lv_obj_align(c, LV_ALIGN_RIGHT_MID, -14, 0);
      lv_obj_add_event_cb(row, [](lv_event_t *e) {
        auto *o = (lv_obj_t *) lv_event_get_current_target(e);
        // Not here: the next step empties this list while LVGL still works with the row.
        auto *self = static_cast<Setup *>(lv_event_get_user_data(e));
        self->picked_ = lv_obj_get_index(o);
        lv_async_call([](void *s) {
          auto *me = static_cast<Setup *>(s);
          if (me->picked_ >= 0) me->pick((size_t) me->picked_);
          me->picked_ = -1;
        }, self);
      }, LV_EVENT_CLICKED, this);
    }
    set_row_(row, 0, name);
    set_row_(row, 1, sub);
    // without a second line the name sits in the middle
    lv_obj_t *first = lv_obj_get_child(row, 0);
    if (sub.empty()) lv_obj_align(first, LV_ALIGN_LEFT_MID, 14, 0);
    else lv_obj_align(first, LV_ALIGN_TOP_LEFT, 14, 6);
    set_row_(row, 2, icon);
  }
  static void set_row_(lv_obj_t *row, int32_t i, const std::string &s) {
    lv_obj_t *label = lv_obj_get_child(row, i);
    if (s != lv_label_get_text(label)) lv_label_set_text(label, s.c_str());
  }

  void show_networks_() {
    static const char *const OPEN[] = {"\U000F091F", "\U000F0922", "\U000F0925", "\U000F0928"};
    static const char *const LOCKED[] = {"\U000F0921", "\U000F0924", "\U000F0927", "\U000F092A"};
    const auto &found = wifi->networks();
    const std::string current = wifi->connected() ? wifi->ssid() : "";
    for (uint32_t i = 0; i < found.size(); i++) {
      const int level = found[i].rssi > -60 ? 3 : found[i].rssi > -70 ? 2 : found[i].rssi > -80 ? 1 : 0;
      static const char *const WORDS[] = {"sehr schwach", "schwach", "gut", "sehr gut"};
      const std::string sub = std::string(found[i].ssid == current ? tr("verbunden · ") : "") + tr("Empfang ") +
                              tr(WORDS[level]) + (found[i].locked ? "" : tr(" · offen"));
      row_(i, found[i].ssid, sub, (found[i].locked ? LOCKED : OPEN)[level]);
    }
    text(list_hint, tr(found.empty() ? "Suche WLANs …" : "Nur Netze mit 2,4 GHz"));
  }

  /// "a0b1c2d3e4f5" → "a0:b1:c2:d3:e4:f5"
  static std::string mac_(const std::string &id) {
    if (id.size() != 12) return id;
    std::string o;
    for (size_t i = 0; i < 12; i += 2) o += (i ? ":" : "") + id.substr(i, 2);
    return o;
  }

  void show_devices_() {
    const auto &found = ac->found();
    for (uint32_t i = 0; i < found.size(); i++)
      row_(i, found[i].ip, tr("Modul ") + mac_(found[i].id) + (found[i].id == ac->configured_id() ? tr(" · bisher") : ""),
           "\U000F0142");
    const bool late = esphome::millis() - since_ > 15000;
    text(list_hint, tr(!wifi->connected()  ? "Zuerst das WLAN einrichten"
                       : found.size() == 1 ? "Gefunden – antippen"
                       : !found.empty()    ? "Welche Klimaanlage? Die App zeigt das Ende der Nummer."
                       : !late             ? "Suche Klimaanlagen im WLAN …"
                                           : "Nichts gefunden. Ist sie im selben WLAN?"));
  }

  Keyboard keyboard_;
  bool ready_ = false, open_network_ = false, from_list_ = false;
  Step step_ = CLOSED;
  std::string ssid_, id_, ip_;
  float lat_ = NAN;
  int country_ = places::DE;
  std::vector<int> shown_;  // what the rows of a place list stand for
  uint32_t since_ = 0;
  int32_t picked_ = -1;
};
inline Setup setup;

}  // namespace ui
