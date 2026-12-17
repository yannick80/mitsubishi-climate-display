#pragma once
// Wi-Fi chosen on the display: list of networks, trying one out, keeping it.
// ESPHome stores the network itself (wifi: without ssid), also across updates.
#include <atomic>
#include <string>
#include <vector>

#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#ifdef USE_WIFI
#include <esp_event.h>

#include "esphome/components/wifi/wifi_component.h"
#endif

namespace esphome::wifi_setup {

struct Network {
  std::string ssid;
  int rssi;
  bool locked;
};

class WifiSetup : public Component
#ifdef USE_WIFI
    ,
                  public wifi::WiFiScanResultsListener
#endif
{
 public:
  enum class Trial { NONE, RUNNING, OK, FAILED };

  void setup() override;
  void loop() override;
  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }

  bool configured() const;
  bool connected() const;
  std::string ssid() const;  // of the network in use
  std::string ip() const;

  /// Scans again and again while the list is open. Networks keep their place in
  /// the list, so that none moves under the finger.
  void start_search();
  void stop_search() { this->searching_ = false; }
  const std::vector<Network> &networks() const { return this->networks_; }

  /// Joins a network. It is stored only if that works; otherwise back to the old one.
  void try_out(const std::string &ssid, const std::string &password);
  void cancel_trial();
  Trial trial() const { return this->trial_; }
  const std::string &trial_error() const { return this->trial_error_; }

#ifdef USE_WIFI
  void on_wifi_scan_results(const wifi::wifi_scan_vector_t<wifi::WiFiScanResult> &results) override;
#endif

 protected:
  void end_trial_(const std::string &error);

  bool searching_{false};
  uint32_t scanned_at_{0};
  std::vector<Network> networks_;

  Trial trial_{Trial::NONE};
  std::string trial_error_, trial_ssid_, trial_password_;
  uint32_t trial_since_{0};
#ifdef USE_WIFI
  static void on_disconnect(void *self, esp_event_base_t base, int32_t id, void *data);
  // Set by the event task. ESPHome only logs why a connection failed.
  std::atomic<int> drops_{0}, rejected_{0};
  std::atomic<bool> not_found_{false};
  bool was_connected_{false};
  bool had_network_{false};
  wifi::WiFiAP old_;
#else
  std::string demo_ssid_;
#endif
};

}  // namespace esphome::wifi_setup
