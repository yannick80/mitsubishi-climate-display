#pragma once
// Talks to one WF-RAC module from a task of its own: a TLS handshake takes about
// a second and must not stop the display. Reads the state every few seconds,
// sends commands, registers this display on the first one. Portable: needs only
// transport.h (and a clock), so the tests run it on a desktop.
#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "protocol.h"
#include "transport.h"

namespace mhi {

class Client {
 public:
  struct Target {
    std::string host;  // "" = rest
    std::string id;    // airconId, "" = learn it from the module
    uint16_t port = PORT;
  };

  struct Snapshot {
    bool online = false;  // the module answered lately
    bool has_state = false;
    State state;
    uint32_t states = 0;  // counts answers with a state
    std::string error;    // why it is not online, German
    std::string host, id, scheme;
    std::string firm_type, wireless, mcu;
    int accounts = -1;
    long long expires = 0;  // write lock of the last writer (unix seconds)
    // the latest command
    uint32_t done = 0;  // number of the last finished command
    bool done_ok = false;
    std::string done_error;
    bool waiting_lock = false;  // refused once; tries again when the lock ends
    // modules in the network (mDNS)
    bool searching = false;
    std::vector<Found> found;
  };

  ~Client() { this->stop(); }

  /// device_id keys the module's write lock, operator_id the account (a UUID).
  void identity(const std::string &device_id, const std::string &operator_id, const std::string &timezone);
  void start();
  void stop();
  void set_target(const Target &t);
  /// All settings at once; returns the number to look for in Snapshot::done.
  uint32_t send(const Settings &wanted);
  void search(bool on);
  Snapshot snapshot() const;

  /// Unix seconds, 0 while unknown: the module takes its clock from every request,
  /// so nothing is sent without a real time. Called from the worker.
  std::function<long long()> unix_time;
  std::function<void(bool warn, const std::string &)> log;

  // Timing (ms); the tests shorten them.
  uint32_t poll_ms = 10000, gap_ms = 1000, timeout_ms = 20000, search_ms = 3000;
  /// Rediscover the module by its id after this long without an answer.
  uint32_t lost_ms = 60000;

 protected:
  struct Pending {
    uint32_t seq = 0;
    Settings wanted;
    int tries = 0;
    bool reregistered = false;
    long long not_before = 0;
  };
  void run_();
  bool request_(const Target &t, const std::string &command, const std::string &contents, bool v2, HttpAnswer &out);
  void poll_(const Target &t);
  void command_(const Target &t, Pending p);
  bool register_(const Target &t, std::string &error);
  void failed_(const std::string &why);
  void finish_(uint32_t seq, bool ok, const std::string &error);
  void say_(bool warn, const std::string &s) {
    if (this->log) this->log(warn, s);
  }
  long long now_() const;

  mutable std::mutex mu_;
  std::condition_variable wake_;
  std::thread thread_;
  bool running_ = false;
  uint32_t generation_ = 0;  // a new target throws away what was on its way

  // shared, under mu_
  Target target_;
  Snapshot snap_;
  Pending pending_;
  bool has_pending_ = false;
  uint32_t seq_ = 0;
  bool searching_ = false;
  std::string device_id_, operator_id_, timezone_ = "Europe/Berlin";

  // worker only
  std::string scheme_;  // "https" or "http" once one answered
  int failures_ = 0, scheme_failures_ = 0;
  long long last_request_ = 0, next_poll_ = 0, next_search_ = 0, last_answer_ = 0, next_rediscover_ = 0;
  bool registered_ = false;
  std::string registered_for_;
  bool slots_full_ = false;  // the last registration found all slots taken
  int account_ = -1;  // -1: by the firmware rule, else (int) Account that worked
};

}  // namespace mhi
