#pragma once
// The local API of the Mitsubishi Heavy WF-RAC Wi-Fi module: JSON over HTTP(S) on
// port 51443, the air conditioner's state as a base64 blob with CRC16.
// Rules from pywfrac (parser.py, account.py, repository.py) and the integration's
// docs/wf-rac-module-reference.md. Plain C++: no ESPHome, no sockets.
// Ported from pywfrac, Copyright (c) 2022 jeatheak, (c) 2026 blues-sechseck, MIT License.
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace mhi {

using Bytes = std::vector<uint8_t>;

constexpr uint16_t PORT = 51443;

enum class Mode : uint8_t { AUTO = 0, COOL = 1, HEAT = 2, FAN = 3, DRY = 4 };
/// Fan: 0 auto, 1–4 the steps (1 = the lowest, "quiet").
constexpr int FAN_AUTO = 0, FAN_STEPS = 4;
/// Vertical vane: 0 swing, 1–4 top to bottom. Horizontal: 0 swing, 1–7 left to right.
constexpr int VANE_SWING = 0, VANE_UD_POSITIONS = 4, VANE_LR_POSITIONS = 7;
constexpr float SETPOINT_MIN = 18.0f, SETPOINT_MAX = 30.0f, SETPOINT_STEP = 0.5f;

extern const float OUTDOOR_TEMP[256], INDOOR_TEMP[256];

/// What the user can set. A command always carries all of it.
struct Settings {
  bool power = false;
  Mode mode = Mode::AUTO;
  float setpoint = 23.0f;
  int fan = FAN_AUTO;
  int vane_ud = VANE_SWING;
  int vane_lr = VANE_SWING;
  bool entrust = false;  // 3D auto
  bool operator==(const Settings &o) const {
    return power == o.power && mode == o.mode && setpoint == o.setpoint && fan == o.fan && vane_ud == o.vane_ud &&
           vane_lr == o.vane_lr && entrust == o.entrust;
  }
  bool operator!=(const Settings &o) const { return !(*this == o); }
};

/// One decoded RECEIVE block.
struct State {
  Settings s;
  bool fan_known = true;       // false: a fan nibble no table knows
  float indoor = NAN;          // room temperature in use, °C
  float outdoor = NAN;
  float energy = NAN;          // kWh of the current run (0.25 steps), NAN: not sent
  std::string error = "00";    // "00", "E5", "M03"
  bool compressor = false;     // this indoor unit calls for the compressor
  bool defrost = false;
  bool cool_hot_judge = false;
  bool vacant = false;
  bool self_clean = false;
  int model_raw = 0;           // state[0] & 0x7F
  int model = 0;               // grouped as in pywfrac: 0, 1, 2 or -1
  uint8_t raw[18] = {};
};

uint16_t crc16(const uint8_t *data, size_t n);
std::string base64_encode(const Bytes &data);
bool base64_decode(const std::string &text, Bytes &out);

/// Decodes the airconStat blob of an answer. false with `why` if it is broken.
bool decode(const std::string &base64, State &out, std::string *why = nullptr);
/// The blob that sets `wanted`, built on the last state `from` (model byte, flags).
std::string encode(const State &from, const Settings &wanted);

// ---- the JSON envelope

enum class Account { V1, V2 };
/// Which account management the firmware speaks, decided like the official app.
Account account_for(int model_raw, const std::string &wireless, const std::string &mcu);

struct Request {
  std::string command, device_id, operator_id;
  long long timestamp = 0;
  std::string contents;  // a JSON object, or "" for none
  bool v2 = false;       // apiVer 2.0, operatorId is the MAC, opemode 0 on setAirconStat
};
std::string request_json(const Request &r);
std::string json_quote(const std::string &s);

/// Just enough JSON for the module's answers: finds a key at any depth.
struct Json {
  explicit Json(const std::string &text) : t(text) {}
  bool has(const std::string &key) const;
  std::string str(const std::string &key, const std::string &fallback = "") const;
  long long num(const std::string &key, long long fallback = -1) const;
  /// "wireless" → "firmVer" inside it
  std::string str_in(const std::string &object, const std::string &key) const;

 private:
  size_t value_at_(const std::string &key, size_t from = 0, size_t to = std::string::npos) const;
  const std::string t;
};

/// Answer of getAirconStat or setAirconStat.
struct StatAnswer {
  int result = -1;
  State state;
  bool has_state = false;
  long long expires = 0;
  std::string firm_type, wireless, mcu;
  int accounts = -1;
};
bool parse_stat(const std::string &body, StatAnswer &out, std::string &why);

/// What a result code says, in German for the display.
std::string describe(const std::string &command, int result);
/// 1, 11, 12: refused, most likely the write lock of another client.
inline bool refused(int result) { return result == 1 || result == 11 || result == 12; }

bool valid_ip(const std::string &s);

}  // namespace mhi
