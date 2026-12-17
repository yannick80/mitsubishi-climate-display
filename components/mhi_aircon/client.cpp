#include "client.h"
#include "i18n.h"

#include <algorithm>
#include <chrono>

#ifdef ESP_PLATFORM
#include <esp_pthread.h>
#endif

namespace mhi {

long long Client::now_() const {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

void Client::identity(const std::string &device_id, const std::string &operator_id, const std::string &timezone) {
  std::lock_guard<std::mutex> l(this->mu_);
  this->device_id_ = device_id;
  this->operator_id_ = operator_id;
  this->timezone_ = timezone;
}

void Client::start() {
  if (this->running_) return;
  this->running_ = true;
#ifdef ESP_PLATFORM
  // A TLS handshake needs far more stack than a default pthread has.
  esp_pthread_cfg_t cfg = esp_pthread_get_default_config();
  cfg.stack_size = 10240;
  cfg.prio = 2;
  cfg.thread_name = "aircon";
  esp_pthread_set_cfg(&cfg);
#endif
  this->thread_ = std::thread([this]() { this->run_(); });
}

void Client::stop() {
  {
    std::lock_guard<std::mutex> l(this->mu_);
    if (!this->running_) return;
    this->running_ = false;
  }
  this->wake_.notify_all();
  if (this->thread_.joinable()) this->thread_.join();
}

void Client::set_target(const Target &t) {
  {
    std::lock_guard<std::mutex> l(this->mu_);
    if (t.host == this->target_.host && t.id == this->target_.id && t.port == this->target_.port) return;
    this->target_ = t;
    this->generation_++;
    const auto found = this->snap_.found;
    const bool searching = this->snap_.searching;
    this->snap_ = Snapshot();
    this->snap_.host = t.host;
    this->snap_.id = t.id;
    this->snap_.found = found;
    this->snap_.searching = searching;
    this->snap_.done = this->seq_;
    this->has_pending_ = false;
  }
  this->wake_.notify_all();
}

uint32_t Client::send(const Settings &wanted) {
  uint32_t seq;
  {
    std::lock_guard<std::mutex> l(this->mu_);
    seq = ++this->seq_;
    this->pending_ = Pending();
    this->pending_.seq = seq;
    this->pending_.wanted = wanted;
    this->has_pending_ = true;
    this->snap_.waiting_lock = false;
  }
  this->wake_.notify_all();
  return seq;
}

void Client::search(bool on) {
  {
    std::lock_guard<std::mutex> l(this->mu_);
    this->searching_ = on;
    this->snap_.searching = on;
    if (on) this->snap_.found.clear();
  }
  this->wake_.notify_all();
}

Client::Snapshot Client::snapshot() const {
  std::lock_guard<std::mutex> l(this->mu_);
  return this->snap_;
}

// ---------------------------------------------------------------- worker --

void Client::run_() {
  for (;;) {
    Target t;
    Pending p;
    bool pending, searching, has_state;
    uint32_t gen;
    std::string id;
    {
      std::unique_lock<std::mutex> l(this->mu_);
      if (!this->running_) return;
      t = this->target_;
      p = this->pending_;
      pending = this->has_pending_;
      searching = this->searching_;
      gen = this->generation_;
      has_state = this->snap_.has_state;
      id = this->snap_.id;
    }
    const long long now = this->now_();
    if (id != this->registered_for_) {  // another unit: its own format and account
      this->registered_ = false;
      this->account_ = -1;
    }
    const bool time_ok = !this->unix_time || this->unix_time() > 0;
    const bool gap_ok = now - this->last_request_ >= (long long) this->gap_ms;

    if (searching && now >= this->next_search_) {
      auto found = find_modules(this->search_ms);
      std::lock_guard<std::mutex> l(this->mu_);
      this->snap_.found = found;
      this->next_search_ = this->now_() + 2000;
      continue;
    }
    if (!t.host.empty() && !time_ok) {
      std::lock_guard<std::mutex> l(this->mu_);
      this->snap_.error = tr("Warte auf die Uhrzeit");
    } else if (!t.host.empty() && gap_ok) {
      if (pending && now >= p.not_before && has_state) {
        this->command_(t, p);
        continue;
      }
      if (now >= this->next_poll_) {
        this->poll_(t);
        continue;
      }
      // Lost for a while: maybe the module got another address. Look it up by its id.
      if (!t.id.empty() && this->last_answer_ && now - this->last_answer_ > (long long) this->lost_ms &&
          now >= this->next_rediscover_) {
        this->next_rediscover_ = now + 120000;
        for (const auto &f : find_modules(this->search_ms)) {
          if (f.id != t.id || f.ip == t.host) continue;
          this->say_(false, tr("Klimaanlage hat jetzt die Adresse ") + f.ip);
          std::lock_guard<std::mutex> l(this->mu_);
          if (this->generation_ == gen) {
            this->target_.host = f.ip;
            this->snap_.host = f.ip;
            this->next_poll_ = 0;
          }
        }
        continue;
      }
    }
    std::unique_lock<std::mutex> l(this->mu_);
    this->wake_.wait_for(l, std::chrono::milliseconds(100));
  }
}

bool Client::request_(const Target &t, const std::string &command, const std::string &contents, bool v2,
                      HttpAnswer &out) {
  Request r;
  r.command = command;
  r.contents = contents;
  r.v2 = v2;
  r.timestamp = this->unix_time ? this->unix_time() : 0;
  std::string mac;
  {
    std::lock_guard<std::mutex> l(this->mu_);
    r.device_id = this->device_id_;
    r.operator_id = this->operator_id_;
    mac = this->snap_.id.empty() ? t.id : this->snap_.id;
  }
  if (v2) r.operator_id = mac;  // V2: every client writes as the unit's MAC
  const std::string body = request_json(r);
  const std::string path = "/beaver/command/" + command;
  std::vector<std::string> schemes;
  if (!this->scheme_.empty()) schemes = {this->scheme_};
  else schemes = {"https", "http"};
  for (const auto &s : schemes) {
    out = http_post(t.host, t.port, s == "https", path, body, this->timeout_ms);
    this->last_request_ = this->now_();
    if (out.status != 0) {
      if (this->scheme_ != s) this->say_(false, tr("Klimaanlage antwortet über ") + s);
      this->scheme_ = s;
      this->scheme_failures_ = 0;
      return true;
    }
  }
  // Probe both again after a while: the module may have got other firmware.
  if (!this->scheme_.empty() && ++this->scheme_failures_ >= 6) this->scheme_.clear();
  return false;
}

void Client::failed_(const std::string &why) {
  const long long now = this->now_();
  this->failures_++;
  static const uint32_t WAIT[] = {3000, 5000, 10000, 20000, 30000};
  this->next_poll_ = now + std::min<uint32_t>(WAIT[std::min(this->failures_ - 1, 4)], std::max<uint32_t>(this->poll_ms, 3000));
  std::lock_guard<std::mutex> l(this->mu_);
  this->snap_.error = why;
  // The module restarts every hour for about 7 s: one miss is no reason to say so.
  if (this->failures_ >= 3 || !this->snap_.has_state) {
    if (this->snap_.online) this->say_(true, tr("Klimaanlage antwortet nicht: ") + why);
    this->snap_.online = false;
  }
}

void Client::poll_(const Target &t) {
  const uint32_t gen = [this]() {
    std::lock_guard<std::mutex> l(this->mu_);
    return this->generation_;
  }();
  std::string id = t.id;
  HttpAnswer a;
  if (id.empty()) {
    {
      std::lock_guard<std::mutex> l(this->mu_);
      id = this->snap_.id;
    }
  }
  if (id.empty()) {
    if (!this->request_(t, "getDeviceInfo", "", false, a)) return this->failed_(a.error);
    id = Json(a.body).str("airconId");
    if (id.empty()) return this->failed_(tr("Das Gerät ist keine Klimaanlage"));
    std::lock_guard<std::mutex> l(this->mu_);
    if (this->generation_ != gen) return;
    this->snap_.id = id;
    return;  // the state with the next turn, after the gap
  }
  if (!this->request_(t, "getAirconStat", "{\"airconId\":" + json_quote(id) + "}", false, a))
    return this->failed_(a.error);
  StatAnswer s;
  std::string why;
  if (!parse_stat(a.body, s, why)) return this->failed_(a.status == 200 ? why : "HTTP " + std::to_string(a.status));
  const std::string answered = Json(a.body).str("airconId");
  if (!answered.empty() && answered != id) return this->failed_(tr("An dieser Adresse ist eine andere Klimaanlage"));
  if (s.result != 0 && s.result != 1) return this->failed_(describe("getAirconStat", s.result));
  this->failures_ = 0;
  this->last_answer_ = this->now_();
  this->next_poll_ = this->last_answer_ + this->poll_ms;
  std::lock_guard<std::mutex> l(this->mu_);
  if (this->generation_ != gen) return;
  if (!this->snap_.online) this->say_(false, tr("Klimaanlage verbunden: ") + t.host);
  this->snap_.online = true;
  this->snap_.error.clear();
  this->snap_.scheme = this->scheme_;
  this->snap_.firm_type = s.firm_type;
  if ((!this->snap_.wireless.empty() && s.wireless != this->snap_.wireless) ||
      (!this->snap_.mcu.empty() && s.mcu != this->snap_.mcu)) {
    // New module firmware: the account format may have changed (V1 -> V2), so pick it
    // again by the rule and register once more before the next command.
    this->say_(false, tr("Neue Firmware der Klimaanlage: ") + s.wireless + "/" + s.mcu);
    this->account_ = -1;
    this->registered_ = false;
  }
  this->snap_.wireless = s.wireless;
  this->snap_.mcu = s.mcu;
  this->snap_.accounts = s.accounts;
  this->snap_.expires = s.expires;
  if (s.has_state) {  // result 1: no fresh data from the indoor unit, keep the last
    this->snap_.state = s.state;
    this->snap_.has_state = true;
    this->snap_.states++;
  }
}

bool Client::register_(const Target &t, std::string &error) {
  this->slots_full_ = false;
  State state;
  std::string wireless, mcu, id;
  {
    std::lock_guard<std::mutex> l(this->mu_);
    state = this->snap_.state;
    wireless = this->snap_.wireless;
    mcu = this->snap_.mcu;
    id = this->snap_.id;
  }
  const Account first = this->account_ >= 0 ? (Account) this->account_ : account_for(state.model_raw, wireless, mcu);
  const Account other = first == Account::V1 ? Account::V2 : Account::V1;
  for (Account acc : {first, other}) {
    const bool v2 = acc == Account::V2;
    std::string account;
    {
      std::lock_guard<std::mutex> l(this->mu_);
      account = v2 ? id : this->operator_id_;
    }
    HttpAnswer a;
    if (acc != first) {  // keep the gap
      const long long wait = this->gap_ms - (this->now_() - this->last_request_);
      if (wait > 0) std::this_thread::sleep_for(std::chrono::milliseconds(wait));
    }
    const std::string contents = "{\"accountId\":" + json_quote(account) + ",\"airconId\":" + json_quote(id) +
                                 ",\"remote\":0,\"timezone\":" + json_quote(this->timezone_) + "}";
    if (!this->request_(t, "updateAccountInfo", contents, v2, a)) {
      error = a.error;
      return false;
    }
    const long long result = Json(a.body).num("result", -1);
    this->slots_full_ = result == 2;  // updateAccountInfo: all four slots taken
    if (result == 0) {
      if (acc != first) this->account_ = (int) acc;
      this->registered_ = true;
      this->registered_for_ = id;
      this->say_(false, std::string(tr("Display bei der Klimaanlage angemeldet (")) + (v2 ? "V2" : "V1") + ")");
      return true;
    }
    error = describe("updateAccountInfo", (int) result);
    // Only a refusal that may be about the format is worth the other one.
    if (result != 10 && result != 20 && result >= 0) return false;
  }
  return false;
}

void Client::finish_(uint32_t seq, bool ok, const std::string &error) {
  std::lock_guard<std::mutex> l(this->mu_);
  if (this->has_pending_ && this->pending_.seq == seq) this->has_pending_ = false;
  this->snap_.done = seq;
  this->snap_.done_ok = ok;
  this->snap_.done_error = error;
  this->snap_.waiting_lock = false;
  if (!ok) this->say_(true, tr("Befehl nicht übernommen: ") + error);
}

void Client::command_(const Target &t, Pending p) {
  auto retry = [&](long long after_ms, bool lock) {
    std::lock_guard<std::mutex> l(this->mu_);
    if (!this->has_pending_ || this->pending_.seq != p.seq) return;  // a newer one came
    p.not_before = this->now_() + after_ms;
    this->pending_ = p;
    this->snap_.waiting_lock = lock;
  };
  std::string error;
  if (!this->registered_ && !this->register_(t, error)) {
    if (++p.tries < 2 && !this->slots_full_) return retry(3000, false);
    return this->finish_(p.seq, false, error);
  }
  State base;
  std::string id, wireless, mcu;
  {
    std::lock_guard<std::mutex> l(this->mu_);
    base = this->snap_.state;
    id = this->snap_.id;
    wireless = this->snap_.wireless;
    mcu = this->snap_.mcu;
  }
  const bool v2 =
      (this->account_ >= 0 ? (Account) this->account_ : account_for(base.model_raw, wireless, mcu)) == Account::V2;
  const std::string contents =
      "{\"airconId\":" + json_quote(id) + ",\"airconStat\":" + json_quote(encode(base, p.wanted)) + "}";
  {  // keep the gap after the registration
    const long long wait = this->gap_ms - (this->now_() - this->last_request_);
    if (wait > 0) std::this_thread::sleep_for(std::chrono::milliseconds(wait));
  }
  HttpAnswer a;
  if (!this->request_(t, "setAirconStat", contents, v2, a)) {
    if (++p.tries < 2) return retry(3000, false);
    return this->finish_(p.seq, false, a.error);
  }
  StatAnswer s;
  std::string why;
  if (!parse_stat(a.body, s, why)) {
    if (++p.tries < 2) return retry(3000, false);
    return this->finish_(p.seq, false, why);
  }
  if (s.result == 0) {
    {
      std::lock_guard<std::mutex> l(this->mu_);
      if (s.has_state) {
        this->snap_.state = s.state;
        this->snap_.states++;
      }
      if (s.expires) this->snap_.expires = s.expires;
    }
    this->next_poll_ = this->now_() + this->poll_ms;
    return this->finish_(p.seq, true, "");
  }
  if (refused(s.result) && p.tries == 0) {
    // Most likely the 60 s write lock of Home Assistant or the app: once more when it ends.
    p.tries = 1;
    long long expires = s.expires;
    if (!expires) {
      std::lock_guard<std::mutex> l(this->mu_);
      expires = this->snap_.expires;
    }
    const long long now = this->unix_time ? this->unix_time() : 0;
    long long wait = expires && now ? (expires - now + 1) * 1000 : 10000;
    wait = std::max<long long>(2000, std::min<long long>(wait, 61000));
    this->say_(false, tr("Befehl abgelehnt (") + std::to_string(s.result) + tr("), neuer Versuch in ") +
                          std::to_string(wait / 1000) + " s");
    return retry(wait, true);
  }
  if (s.result == 2 && !p.reregistered) {  // the account may be gone (Wi-Fi reset of the module)
    p.reregistered = true;
    this->registered_ = false;
    return retry(0, false);
  }
  this->finish_(p.seq, false, refused(s.result) ? tr("Gesperrt: gerade von Home Assistant oder der App geschaltet")
                                                 : describe("setAirconStat", s.result));
}

}  // namespace mhi
