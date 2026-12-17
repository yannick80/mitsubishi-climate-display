#include "mhi_aircon.h"
#include "i18n.h"

#include <cstring>
#include <ctime>

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#ifdef USE_NETWORK
#include "esphome/components/network/util.h"
#endif

namespace esphome::mhi_aircon {

using mhi::tr;

static const char *const TAG = "mhi_aircon";
static const uint32_t STAGE_MS = 1000;      // taps within this time go out as one command
static const uint32_t NOTICE_MS = 6000;
static const uint32_t TRIAL_MS = 30000;     // TLS handshakes and the gap between requests
static const uint32_t SENT_MAX_MS = 90000;  // a command plus one wait for the write lock

static void copy(char *to, size_t n, const std::string &from) {
  memset(to, 0, n);
  strncpy(to, from.c_str(), n - 1);
}

void MhiAircon::setup() {
  this->stored_pref_ = global_preferences->make_preference<Stored>(fnv1_hash("mhi_aircon_unit"));
  if (!this->stored_pref_.load(&this->settings_)) this->settings_ = {};
  this->settings_.host[sizeof(this->settings_.host) - 1] = 0;
  this->settings_.id[sizeof(this->settings_.id) - 1] = 0;

  // Who this display is towards the unit: made once, kept across updates.
  struct Operator {
    char uuid[37];
  } op{};
  this->operator_pref_ = global_preferences->make_preference<Operator>(fnv1_hash("mhi_aircon_operator"));
  if (!this->operator_pref_.load(&op) || strlen(op.uuid) != 36) {
    uint8_t r[16];
    random_bytes(r, sizeof(r));
    r[6] = (r[6] & 0x0F) | 0x40;  // version 4
    r[8] = (r[8] & 0x3F) | 0x80;
    snprintf(op.uuid, sizeof(op.uuid), "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", r[0],
             r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9], r[10], r[11], r[12], r[13], r[14], r[15]);
    this->operator_pref_.save(&op);
    global_preferences->sync();
  }
  op.uuid[36] = 0;
  const std::string uuid = op.uuid;
  this->client_.identity("klima-display-" + uuid.substr(0, 8), uuid, this->timezone_);
  // The module takes its clock from every request: nothing goes out before SNTP.
  this->client_.unix_time = []() {
    const time_t t = ::time(nullptr);
    return t > 1700000000 ? (long long) t : 0LL;
  };
  this->client_.log = [](bool warn, const std::string &s) {
    if (warn)
      ESP_LOGW(TAG, "%s", s.c_str());
    else
      ESP_LOGI(TAG, "%s", s.c_str());
  };
  this->client_.start();
}

void MhiAircon::dump_config() {
  ESP_LOGCONFIG(TAG, "MHI air conditioner (WF-RAC):");
  ESP_LOGCONFIG(TAG, "  Unit: %s", this->settings_.host[0] ? this->settings_.host : "not set up yet");
  ESP_LOGCONFIG(TAG, "  Poll: %" PRIu32 " ms", this->client_.poll_ms);
}

void MhiAircon::use_target_() {
  mhi::Client::Target t;
  if (this->network_) {
    t.host = this->trial_ == Trial::RUNNING ? this->trial_host_ : this->settings_.host;
    t.id = this->trial_ == Trial::RUNNING ? this->trial_id_ : this->settings_.id;
  }
  t.port = this->port_;
  this->client_.set_target(t);
}

void MhiAircon::loop() {
  if (this->demo_) return;
  const uint32_t now = millis();
#ifdef USE_NETWORK
  const bool net = network::is_connected();
#else
  const bool net = true;
#endif
  if (net != this->network_) {
    this->network_ = net;
    if (!net && this->trial_ == Trial::RUNNING) this->end_trial_(tr("kein WLAN"));
    this->use_target_();
  }
  if (now - this->snap_at_ >= 200) {  // the worker's view, a few times per second
    this->snap_at_ = now;
    const uint32_t done_before = this->snap_.done;
    this->snap_ = this->client_.snapshot();
    // Found again under another address (mDNS): keep it.
    if (this->trial_ == Trial::NONE && this->settings_.host[0] && !this->snap_.host.empty() &&
        this->snap_.host != this->settings_.host && this->snap_.id == this->settings_.id) {
      ESP_LOGI(TAG, "Unit moved to %s", this->snap_.host.c_str());
      copy(this->settings_.host, sizeof(this->settings_.host), this->snap_.host);
      this->stored_pref_.save(&this->settings_);
      global_preferences->sync();
    }
    if (this->sent_ && this->snap_.done >= this->sent_ && this->snap_.done != done_before) {
      if (!this->snap_.done_ok) this->show_notice_(tr("Nicht übernommen: ") + this->snap_.done_error);
      if (!this->staged_) this->has_wanted_ = false;
      this->sent_ = 0;
    }
  }
  if (this->sent_ && now - this->sent_at_ > SENT_MAX_MS) {  // never heard back
    this->sent_ = 0;
    if (!this->staged_) this->has_wanted_ = false;
    this->show_notice_(tr("Nicht übernommen"));
  }
  if (this->staged_ && now - this->staged_at_ >= STAGE_MS) {
    this->staged_ = false;
    if (!this->snap_.online || !this->snap_.has_state) {
      this->has_wanted_ = false;
      this->show_notice_(tr("Nicht verbunden"));
    } else if (this->wanted_ == this->snap_.state.s && !this->sent_) {
      this->has_wanted_ = false;  // tapped back to where it was
    } else {
      this->sent_ = this->client_.send(this->wanted_);
      this->sent_at_ = now;
    }
  }
  if (this->trial_ == Trial::RUNNING) {
    if (this->snap_.online && this->snap_.has_state && this->snap_.host == this->trial_host_) {
      copy(this->settings_.host, sizeof(this->settings_.host), this->trial_host_);
      copy(this->settings_.id, sizeof(this->settings_.id), this->snap_.id);
      this->stored_pref_.save(&this->settings_);
      global_preferences->sync();
      this->trial_ = Trial::OK;
      ESP_LOGI(TAG, "Unit set up: %s (%s)", this->settings_.host, this->settings_.id);
    } else if (now - this->trial_since_ > TRIAL_MS) {
      this->end_trial_(this->snap_.error.empty() ? tr("keine Antwort") : this->snap_.error);
    }
  }
}

std::string MhiAircon::firmware() const {
  if (this->snap_.firm_type.empty()) return "";
  return this->snap_.firm_type + " " + this->snap_.wireless + "/" + this->snap_.mcu;
}

std::string MhiAircon::notice() const {
  if (this->snap_.waiting_lock) return tr("Gesperrt, gleich neuer Versuch");
  if (!this->notice_.empty() && millis() - this->notice_at_ < NOTICE_MS) return this->notice_;
  return "";
}

void MhiAircon::show_notice_(const std::string &text) {
  ESP_LOGW(TAG, "%s", text.c_str());
  this->notice_ = text;
  this->notice_at_ = millis();
}

// ---------------------------------------------------------------- commands --

mhi::Settings &MhiAircon::change_() {
  if (!this->has_wanted_) this->wanted_ = this->snap_.state.s;
  this->has_wanted_ = true;
  this->staged_ = true;
  this->staged_at_ = millis();
  return this->wanted_;
}

void MhiAircon::set_power(bool on) {
  if (!this->online() || !this->has_state()) return this->show_notice_(tr("Nicht verbunden"));
  this->change_().power = on;
}

void MhiAircon::set_mode(mhi::Mode mode) {
  if (!this->online() || !this->has_state()) return this->show_notice_(tr("Nicht verbunden"));
  this->change_().mode = mode;
}

void MhiAircon::step_setpoint(int direction) {
  if (!this->online() || !this->has_state()) return this->show_notice_(tr("Nicht verbunden"));
  const float now = this->shown().setpoint;
  const float next = now + (direction > 0 ? mhi::SETPOINT_STEP : -mhi::SETPOINT_STEP);
  if (next > mhi::SETPOINT_MAX + 0.01f) return this->show_notice_(tr("Höchstens 30 °C"));
  if (next < mhi::SETPOINT_MIN - 0.01f) return this->show_notice_(tr("Mindestens 18 °C"));
  this->change_().setpoint = next;
}

void MhiAircon::set_fan(int fan) {
  if (!this->online() || !this->has_state()) return this->show_notice_(tr("Nicht verbunden"));
  this->change_().fan = fan;
}

void MhiAircon::next_fan() { this->set_fan((this->shown().fan + 1) % (mhi::FAN_STEPS + 1)); }

void MhiAircon::set_vane_ud(int v) {
  if (!this->online() || !this->has_state()) return this->show_notice_(tr("Nicht verbunden"));
  auto &w = this->change_();
  w.vane_ud = v;
  w.entrust = false;  // a vane of one's own ends 3D auto, as on the remote
}

void MhiAircon::set_vane_lr(int v) {
  if (!this->online() || !this->has_state()) return this->show_notice_(tr("Nicht verbunden"));
  auto &w = this->change_();
  w.vane_lr = v;
  w.entrust = false;
}

void MhiAircon::set_entrust(bool on) {
  if (!this->online() || !this->has_state()) return this->show_notice_(tr("Nicht verbunden"));
  this->change_().entrust = on;
}

// ---------------------------------------------------------------- setup --

void MhiAircon::try_out(const std::string &id, const std::string &ip) {
  this->cancel_trial();
  if (!mhi::valid_ip(ip)) {
    this->trial_ = Trial::FAILED;
    this->trial_error_ = tr("ungültige Adresse");
    return;
  }
  this->trial_host_ = ip;
  this->trial_id_ = id;
  this->trial_ = Trial::RUNNING;
  this->trial_error_.clear();
  this->trial_since_ = millis();
  this->has_wanted_ = this->staged_ = false;
  this->sent_ = 0;
  this->use_target_();
  this->snap_ = this->client_.snapshot();
}

void MhiAircon::cancel_trial() {
  if (this->trial_ == Trial::RUNNING) this->end_trial_(tr("abgebrochen"));
  this->trial_ = Trial::NONE;
}

void MhiAircon::end_trial_(const std::string &error) {
  ESP_LOGW(TAG, "No air conditioner at %s: %s", this->trial_host_.c_str(), error.c_str());
  this->trial_ = Trial::FAILED;
  this->trial_error_ = error;
  this->use_target_();  // back to the unit before
}

}  // namespace esphome::mhi_aircon
