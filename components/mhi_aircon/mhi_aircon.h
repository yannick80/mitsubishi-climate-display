#pragma once
#include <string>
#include <vector>

#include "client.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "protocol.h"

namespace esphome::mhi_aircon {

/// Glue between ESPHome and the portable client: which unit (kept in the flash),
/// commands from the display, what to show.
class MhiAircon : public Component {
 public:
  void set_port(uint16_t port) { this->port_ = port; }
  void set_poll_ms(uint32_t ms) { this->client_.poll_ms = ms; }
  void set_timezone(const std::string &tz) { this->timezone_ = tz; }

  void setup() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override { this->client_.stop(); }
  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }

  // ---- what to show
  bool configured() const { return this->demo_ || this->settings_.host[0] != 0; }
  bool online() const { return this->demo_ || this->snap_.online; }
  bool has_state() const { return this->demo_ || this->snap_.has_state; }
  const mhi::State &state() const { return this->snap_.state; }
  /// The settings as the user wants them: sent or about to be, else as the unit reports.
  const mhi::Settings &shown() const { return this->has_wanted_ ? this->wanted_ : this->snap_.state.s; }
  /// A command is on its way (shown in another colour until the unit took it).
  bool pending() const { return this->has_wanted_; }
  bool waiting_lock() const { return this->snap_.waiting_lock; }
  std::string error() const { return this->snap_.error; }
  std::string host() const { return this->snap_.host; }
  std::string aircon_id() const { return this->snap_.id.empty() ? this->settings_.id : this->snap_.id; }
  std::string firmware() const;
  /// A short note for the user, e.g. a command that did not go through. "" = none
  std::string notice() const;

  // ---- commands; collected for a moment, then sent together
  void set_power(bool on);
  void set_mode(mhi::Mode mode);
  void step_setpoint(int direction);
  void set_fan(int fan);
  void next_fan();
  void set_vane_ud(int v);
  void set_vane_lr(int v);
  void set_entrust(bool on);

  // ---- setup on the display: which unit
  enum class Trial { NONE, RUNNING, OK, FAILED };
  std::string configured_host() const { return this->settings_.host; }
  std::string configured_id() const { return this->settings_.id; }
  void start_search() { this->client_.search(true); }
  void stop_search() { this->client_.search(false); }
  const std::vector<mhi::Found> &found() const { return this->demo_found_.empty() ? this->snap_.found : this->demo_found_; }
  /// Connects to `ip`; it replaces the stored unit only if an air conditioner answers.
  void try_out(const std::string &id, const std::string &ip);
  void cancel_trial();
  Trial trial() const { return this->trial_; }
  const std::string &trial_error() const { return this->trial_error_; }

  /// Made-up data for the desktop preview; the network stays off.
  void demo(const mhi::State &s) {
    this->demo_ = true;
    this->snap_.state = s;
    this->snap_.has_state = true;
    this->snap_.online = true;
    this->has_wanted_ = false;
  }
  void demo_found(const std::vector<mhi::Found> &f) { this->demo_found_ = f; }

 protected:
  /// As stored in the flash; texts end with 0.
  struct Stored {
    char host[16];
    char id[13];
  };
  mhi::Settings &change_();
  void show_notice_(const std::string &text);
  void use_target_();
  void end_trial_(const std::string &error);

  mhi::Client client_;
  mhi::Client::Snapshot snap_;
  uint32_t snap_at_{0};
  uint16_t port_{mhi::PORT};
  std::string timezone_{"Europe/Berlin"};
  ESPPreferenceObject stored_pref_, operator_pref_;
  Stored settings_{};
  bool network_{false};

  mhi::Settings wanted_;
  bool has_wanted_{false}, staged_{false};
  uint32_t staged_at_{0}, sent_{0}, sent_at_{0};
  std::string notice_;
  uint32_t notice_at_{0};

  Trial trial_{Trial::NONE};
  std::string trial_error_, trial_host_, trial_id_;
  uint32_t trial_since_{0};

  bool demo_{false};
  std::vector<mhi::Found> demo_found_;
};

}  // namespace esphome::mhi_aircon
