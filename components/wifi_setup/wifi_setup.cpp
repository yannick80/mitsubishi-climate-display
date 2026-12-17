#include "wifi_setup.h"
#include "esphome/components/mhi_aircon/i18n.h"

#include <algorithm>
#include <cstring>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#ifdef USE_WIFI
#include <esp_wifi.h>

#include "esphome/components/wifi/scan_list.h"
#endif

namespace esphome::wifi_setup {

static const char *const TAG = "wifi_setup";
static const uint32_t SCAN_EVERY_MS = 8000;
static const uint32_t TRIAL_MS = 45000;

void WifiSetup::cancel_trial() {
  if (this->trial_ == Trial::RUNNING) this->end_trial_(mhi::tr("abgebrochen"));
  this->trial_ = Trial::NONE;
}

#ifdef USE_WIFI

void WifiSetup::setup() {
  wifi::global_wifi_component->add_scan_results_listener(this);
  esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &WifiSetup::on_disconnect, this, nullptr);
}

void WifiSetup::on_disconnect(void *self, esp_event_base_t, int32_t, void *data) {
  auto *w = static_cast<WifiSetup *>(self);
  switch (static_cast<wifi_event_sta_disconnected_t *>(data)->reason) {
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
      w->rejected_++;
      break;
    case WIFI_REASON_NO_AP_FOUND:
      w->not_found_ = true;
      break;
    default:
      break;
  }
  w->drops_++;
}

bool WifiSetup::configured() const { return wifi::global_wifi_component->has_sta(); }
bool WifiSetup::connected() const { return wifi::global_wifi_component->is_connected(); }

std::string WifiSetup::ssid() const {
  if (this->connected()) {
    char buf[wifi::SSID_BUFFER_SIZE];
    return wifi::global_wifi_component->wifi_ssid_to(buf);
  }
  return this->configured() ? std::string(wifi::global_wifi_component->get_sta().get_ssid().c_str()) : "";
}

std::string WifiSetup::ip() const {
  if (!this->connected()) return "";
  for (const auto &ip : wifi::global_wifi_component->get_ip_addresses()) {
    if (!ip.is_set() || !ip.is_ip4()) continue;
    char buf[network::IP_ADDRESS_BUFFER_SIZE];
    ip.str_to(buf);
    return buf;
  }
  return "";
}

void WifiSetup::start_search() {
  this->cancel_trial();
  this->networks_.clear();
  this->searching_ = true;
  this->scanned_at_ = 0;
  this->on_wifi_scan_results(wifi::global_wifi_component->get_scan_result());  // what is known already
}

void WifiSetup::on_wifi_scan_results(const wifi::wifi_scan_vector_t<wifi::WiFiScanResult> &results) {
  if (!this->searching_) return;
  std::vector<Network> fresh;
  for (const auto &r : results) {
    bool locked = false;
    if (!wifi::should_show_scan_entry(results, r, locked)) continue;
    const Network n{std::string(r.get_ssid().c_str()), r.get_rssi(), locked};
    if (n.ssid.empty()) continue;
    const auto known = std::find_if(this->networks_.begin(), this->networks_.end(),
                                    [&](const Network &k) { return k.ssid == n.ssid; });
    if (known != this->networks_.end()) {
      *known = n;
    } else {
      fresh.push_back(n);
    }
  }
  std::sort(fresh.begin(), fresh.end(), [](const Network &a, const Network &b) { return a.rssi > b.rssi; });
  for (const auto &n : fresh)
    if (this->networks_.size() < 25) this->networks_.push_back(n);
}

void WifiSetup::try_out(const std::string &ssid, const std::string &password) {
  this->cancel_trial();
  this->searching_ = false;
  auto *w = wifi::global_wifi_component;
  if (w->is_connected() && this->ssid() == ssid && password == w->get_sta().get_password().c_str()) {
    this->trial_ = Trial::OK;  // nothing new
    return;
  }
  this->trial_ssid_ = ssid;
  this->trial_password_ = password;
  this->trial_error_.clear();
  this->had_network_ = w->has_sta();
  if (this->had_network_) this->old_ = w->get_sta();
  this->was_connected_ = w->is_connected();
  this->drops_ = 0;
  this->rejected_ = 0;
  this->not_found_ = false;
  this->trial_since_ = millis();
  this->trial_ = Trial::RUNNING;
  wifi::WiFiAP sta{};
  sta.set_ssid(ssid.c_str());
  sta.set_password(password.c_str());
  w->set_sta(sta);
  w->start_connecting(sta);
}

void WifiSetup::loop() {
  const uint32_t now = millis();
  auto *w = wifi::global_wifi_component;
  if (this->searching_ && (this->scanned_at_ == 0 || now - this->scanned_at_ >= SCAN_EVERY_MS)) {
    this->scanned_at_ = now | 1;
    // Straight to the driver: ESPHome's own scan would drop the connection. Its event
    // handler collects the results. While it is connecting this fails; then it scans itself.
    wifi_scan_config_t config{};
    config.show_hidden = false;
    config.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    config.scan_time.active.min = 100;
    config.scan_time.active.max = 300;
    config.coex_background_scan = w->is_connected();
    const esp_err_t err = esp_wifi_scan_start(&config, false);
    if (err != ESP_OK) ESP_LOGD(TAG, "No scan now: %s", esp_err_to_name(err));
  }

  if (this->trial_ != Trial::RUNNING) return;
  // With the same name as before (new password) the old connection must be gone first.
  if (now - this->trial_since_ > 300 && w->is_connected() && this->ssid() == this->trial_ssid_ && (!this->was_connected_ || this->drops_ > 0)) {
    w->save_wifi_sta(this->trial_ssid_, this->trial_password_);
    this->trial_password_.clear();
    this->trial_ = Trial::OK;
    ESP_LOGI(TAG, "Wi-Fi stored");
  } else if (this->rejected_ >= 2) {  // once can be bad luck
    this->end_trial_(mhi::tr("Passwort abgelehnt"));
  } else if (now - this->trial_since_ > TRIAL_MS) {
    this->end_trial_(this->not_found_ ? mhi::tr("Netz nicht gefunden (nur 2,4 GHz)") : mhi::tr("keine Verbindung"));
  }
}

void WifiSetup::end_trial_(const std::string &error) {
  ESP_LOGW(TAG, "Wi-Fi not usable: %s", error.c_str());
  this->trial_ = Trial::FAILED;
  this->trial_error_ = error;
  this->trial_password_.clear();
  auto *w = wifi::global_wifi_component;
  if (this->had_network_) {
    w->set_sta(this->old_);
    w->start_connecting(this->old_);
  } else {
    w->clear_sta();
    esp_wifi_disconnect();
  }
}

#else  // ---------------------------------------- desktop preview, made up

void WifiSetup::setup() {}
bool WifiSetup::configured() const { return !this->demo_ssid_.empty(); }
bool WifiSetup::connected() const { return this->configured(); }
std::string WifiSetup::ssid() const { return this->demo_ssid_; }
std::string WifiSetup::ip() const { return this->configured() ? "192.168.1.20" : ""; }

void WifiSetup::start_search() {
  this->cancel_trial();
  this->networks_ = {{"Mein WLAN", -52, true},   {"Gäste", -55, true},      {"FRITZ!Box 7590 AB", -67, true},
                     {"Werkstatt", -72, false},  {"Nachbar", -80, true},    {"Ein ziemlich langer Netzname 123", -84, true},
                     {"Drucker-Direct", -88, true}};
  this->searching_ = true;
}

void WifiSetup::try_out(const std::string &ssid, const std::string &password) {
  this->searching_ = false;
  this->trial_ssid_ = ssid;
  this->trial_password_ = password;
  this->trial_since_ = millis();
  this->trial_ = Trial::RUNNING;
}

void WifiSetup::loop() {
  if (this->trial_ != Trial::RUNNING || millis() - this->trial_since_ < 1500) return;
  if (this->trial_password_ == "falsches") {
    this->end_trial_(mhi::tr("Passwort abgelehnt"));
  } else {
    this->demo_ssid_ = this->trial_ssid_;
    this->trial_ = Trial::OK;
  }
}

void WifiSetup::end_trial_(const std::string &error) {
  this->trial_ = Trial::FAILED;
  this->trial_error_ = error;
}

#endif

}  // namespace esphome::wifi_setup
