#include "protocol.h"
#include "i18n.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace mhi {

// ---------------------------------------------------------------- bytes --

uint16_t crc16(const uint8_t *data, size_t n) {  // CCITT, init 0xFFFF, not reflected
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < n; i++) {
    crc ^= (uint16_t) (data[i] << 8);
    for (int b = 0; b < 8; b++) crc = (crc & 0x8000) ? (uint16_t) ((crc << 1) ^ 0x1021) : (uint16_t) (crc << 1);
  }
  return crc;
}

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64_encode(const Bytes &d) {
  std::string out;
  for (size_t i = 0; i < d.size(); i += 3) {
    const uint32_t v = (uint32_t) d[i] << 16 | (i + 1 < d.size() ? (uint32_t) d[i + 1] << 8 : 0) |
                       (i + 2 < d.size() ? d[i + 2] : 0);
    out += B64[v >> 18 & 63];
    out += B64[v >> 12 & 63];
    out += i + 1 < d.size() ? B64[v >> 6 & 63] : '=';
    out += i + 2 < d.size() ? B64[v & 63] : '=';
  }
  return out;
}

bool base64_decode(const std::string &text, Bytes &out) {
  out.clear();
  uint32_t v = 0;
  int bits = 0;
  for (char c : text) {
    if (c == '=') break;
    if (c == '\n' || c == '\r' || c == ' ') continue;
    const char *p = c ? strchr(B64, c) : nullptr;
    if (!p) return false;
    v = v << 6 | (uint32_t) (p - B64);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back((uint8_t) (v >> bits & 0xFF));
    }
  }
  return true;
}

// ---------------------------------------------------------------- state --

static int find(int value, std::initializer_list<int> list) {
  int i = 0;
  for (int v : list) {
    if (v == value) return i;
    i++;
  }
  return -1;
}

static int group_model(int raw) {
  if (raw == 5) return 0;  // Separate-2026 is wired like model 0
  if (raw == 3 || raw == 4 || raw == 6) return 2;
  return find(raw, {0, 1, 2});
}

bool decode(const std::string &base64, State &out, std::string *why) {
  Bytes d;
  auto fail = [&](const char *w) {
    if (why) *why = w;
    return false;
  };
  if (!base64_decode(base64, d)) return fail(tr("kein Base64"));
  if (d.size() < 21) return fail(tr("zu kurz"));
  const size_t start = (size_t) d[18] * 4 + 21;  // COMMAND block: 18 + count + segments + CRC
  if (d.size() < start + 19 + 2) return fail(tr("zu kurz"));
  const uint8_t *s = &d[start];
  State st;
  for (int i = 0; i < 18; i++) st.raw[i] = s[i];

  st.s.power = (s[2] & 3) == 1;
  st.s.setpoint = (s[4] & 0x7F) / 2.0f;
  st.s.mode = (Mode) (find(s[2] & 60, {8, 16, 12, 4}) + 1);
  const int fan = find(s[3] & 15, {7, 0, 1, 2, 6});
  st.fan_known = fan >= 0;
  st.s.fan = fan < 0 ? FAN_AUTO : fan;
  st.s.vane_ud = (s[2] & 192) == 64 ? VANE_SWING : find(s[3] & 240, {0, 16, 32, 48}) + 1;
  st.s.vane_lr = (s[12] & 3) == 1 ? VANE_SWING : find(s[11] & 31, {0, 1, 2, 3, 4, 5, 6}) + 1;
  st.s.entrust = (s[12] & 12) == 4;
  st.cool_hot_judge = (s[8] & 8) == 0;
  st.model_raw = s[0] & 127;
  st.model = group_model(st.model_raw);
  st.vacant = (s[10] & 1) != 0;
  st.compressor = (s[9] & 2) != 0;
  st.defrost = (s[9] & 1) != 0;
  if (st.model == 1 || st.model == 2) st.self_clean = (s[15] & 1) != 0;
  const int code = s[6] & 127;
  char e[8];
  if (s[6] & 0x80)
    snprintf(e, sizeof(e), "M%02d", code);
  else if (code == 0)
    snprintf(e, sizeof(e), "00");
  else
    snprintf(e, sizeof(e), "E%d", code);
  st.error = e;

  // Segments of the RECEIVE block: temperatures and the energy counter.
  const size_t end = d.size() - 2;  // without the CRC
  for (size_t i = start + 19; i + 4 <= end; i += 4) {
    const uint8_t code_ = d[i], op1 = d[i + 1], op2 = d[i + 2], op3 = d[i + 3];
    if (code_ == 0x80 && op1 == 0x10) st.outdoor = OUTDOOR_TEMP[op2];
    if (code_ == 0x80 && op1 == 0x20) st.indoor = INDOOR_TEMP[op2];
    if (code_ == 0x94 && op1 == 0x10) st.energy = (float) (op3 << 8 | op2) * 0.25f;
  }
  if (std::isnan(st.indoor)) st.indoor = INDOOR_TEMP[s[5]];  // the same byte (§4.5)
  out = st;
  return true;
}

static const Bytes SUFFIX = {1, 255, 255, 255, 255};  // "nothing to send"

static void add_block(Bytes &blob, Bytes block) {
  block.insert(block.end(), SUFFIX.begin(), SUFFIX.end());
  const uint16_t crc = crc16(block.data(), block.size());
  block.push_back((uint8_t) (crc & 0xFF));
  block.push_back((uint8_t) (crc >> 8));
  blob.insert(blob.end(), block.begin(), block.end());
}

std::string encode(const State &from, const Settings &w) {
  // pywfrac command_to_byte(): every field with its set-bit.
  static const uint8_t CMD_MODE[] = {32, 40, 48, 44, 36};
  static const uint8_t CMD_FAN[] = {15, 8, 9, 10, 14};
  static const uint8_t CMD_UD[][2] = {{192, 128}, {128, 128}, {128, 144}, {128, 160}, {128, 176}};
  static const uint8_t RCV_MODE[] = {0, 8, 16, 12, 4};
  static const uint8_t RCV_FAN[] = {7, 0, 1, 2, 6};
  const int mode = (int) w.mode <= 4 ? (int) w.mode : 0;
  const int fan = w.fan >= 0 && w.fan <= 4 ? w.fan : 0;
  const int ud = w.vane_ud >= 0 && w.vane_ud <= 4 ? w.vane_ud : 0;
  const int lr = w.vane_lr >= 0 && w.vane_lr <= 7 ? w.vane_lr : 0;
  const int half = (int) (w.setpoint / 0.5f + 0.25f);

  Bytes c(18, 0);
  c[5] = 0xFF;  // keep the unit's own room sensor
  c[2] |= w.power ? 3 : 2;
  c[2] |= CMD_MODE[mode];
  c[3] |= CMD_FAN[fan];
  c[2] |= CMD_UD[ud][0];
  c[3] |= CMD_UD[ud][1];
  c[12] |= lr == 0 ? 3 : 2;
  c[11] |= (uint8_t) (16 + (lr == 0 ? 0 : lr - 1));
  c[4] |= (uint8_t) (half + 128);
  c[12] |= w.entrust ? 12 : 8;
  if (!from.cool_hot_judge) c[8] |= 8;
  if (from.model == 1) c[10] |= from.vacant ? 1 : 0;
  if (from.model == 1 || from.model == 2) c[12] |= from.self_clean ? 144 : 128;

  // receive_to_bytes(): the same wanted state as the unit would report it.
  Bytes r(18, 0);
  r[5] = 0xFF;
  if (w.power) r[2] |= 1;
  r[2] |= RCV_MODE[mode];
  r[3] |= RCV_FAN[fan];
  if (ud == 0)
    r[2] |= 64;
  else if (ud >= 2)
    r[3] |= (uint8_t) ((ud - 1) * 16);
  if (lr == 0)
    r[12] |= 1;
  else
    r[11] |= (uint8_t) (lr - 1);
  r[4] |= (uint8_t) half;
  if (w.entrust) r[12] |= 4;
  if (!from.cool_hot_judge) r[8] |= 8;
  r[0] |= (uint8_t) (from.model_raw & 127);  // a wrong model byte is refused with 12
  if (from.model == 1) r[10] |= from.vacant ? 1 : 0;
  if (from.model == 1 || from.model == 2) r[12] |= from.self_clean ? 144 : 128;

  Bytes blob;
  add_block(blob, c);
  add_block(blob, r);
  return base64_encode(blob);
}

// ---------------------------------------------------------------- JSON --

Account account_for(int model_raw, const std::string &wireless, const std::string &mcu) {
  auto number = [](const std::string &s) {
    if (s.empty()) return -1;
    char *end = nullptr;
    const long v = strtol(s.c_str(), &end, 10);
    return end && *end == 0 ? (int) v : -1;
  };
  if (model_raw == 3) return number(wireless) >= 40 ? Account::V2 : Account::V1;  // ZT: by the Wi-Fi module
  const int m = number(mcu);
  return (m >= 140 && m <= 199) || (m >= 220 && m <= 299) ? Account::V2 : Account::V1;
}

std::string json_quote(const std::string &s) {
  std::string o = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') {
      o += '\\';
      o += c;
    } else if ((unsigned char) c < 0x20) {
      char b[8];
      snprintf(b, sizeof(b), "\\u%04x", c);
      o += b;
    } else {
      o += c;
    }
  }
  return o + "\"";
}

std::string request_json(const Request &r) {
  std::string o = "{\"apiVer\":";
  o += r.v2 ? "\"2.0\"" : "\"1.0\"";
  o += ",\"command\":" + json_quote(r.command);
  o += ",\"deviceId\":" + json_quote(r.device_id);
  o += ",\"operatorId\":" + json_quote(r.operator_id);
  o += ",\"timestamp\":" + std::to_string(r.timestamp);
  if (r.v2 && r.command == "setAirconStat") o += ",\"opemode\":0";
  if (!r.contents.empty()) o += ",\"contents\":" + r.contents;
  return o + "}";
}

size_t Json::value_at_(const std::string &key, size_t from, size_t to) const {
  const std::string k = "\"" + key + "\"";
  for (size_t p = t.find(k, from); p != std::string::npos && p < to; p = t.find(k, p + 1)) {
    size_t i = p + k.size();
    while (i < t.size() && (t[i] == ' ' || t[i] == '\n' || t[i] == '\r' || t[i] == '\t')) i++;
    if (i >= t.size() || t[i] != ':') continue;  // a value that looks like the key
    i++;
    while (i < t.size() && (t[i] == ' ' || t[i] == '\n' || t[i] == '\r' || t[i] == '\t')) i++;
    return i < to ? i : std::string::npos;
  }
  return std::string::npos;
}

bool Json::has(const std::string &key) const { return value_at_(key) != std::string::npos; }

static std::string read_string(const std::string &t, size_t i, bool &ok) {
  ok = false;
  if (i >= t.size() || t[i] != '"') return "";
  std::string o;
  for (i++; i < t.size(); i++) {
    if (t[i] == '"') {
      ok = true;
      return o;
    }
    if (t[i] == '\\' && i + 1 < t.size()) {
      i++;
      const char c = t[i];
      o += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'u' ? '?' : c;
      if (c == 'u') i += 4;
    } else {
      o += t[i];
    }
  }
  return "";
}

std::string Json::str(const std::string &key, const std::string &fallback) const {
  bool ok;
  const std::string s = read_string(t, value_at_(key), ok);
  return ok ? s : fallback;
}

long long Json::num(const std::string &key, long long fallback) const {
  const size_t i = value_at_(key);
  if (i == std::string::npos) return fallback;
  const char *begin = t.c_str() + i;
  char *end = nullptr;
  const long long v = strtoll(begin, &end, 10);
  if (end == begin) {  // a number sent as a string, "025"
    bool ok;
    const std::string s = read_string(t, i, ok);
    if (!ok || s.empty()) return fallback;
    const long long w = strtoll(s.c_str(), &end, 10);
    return *end == 0 ? w : fallback;
  }
  return v;
}

std::string Json::str_in(const std::string &object, const std::string &key) const {
  const size_t i = value_at_(object);
  if (i == std::string::npos || t[i] != '{') return "";
  int depth = 0;
  size_t j = i;
  for (; j < t.size(); j++) {
    if (t[j] == '{') depth++;
    if (t[j] == '}' && --depth == 0) break;
  }
  bool ok;
  const std::string s = read_string(t, value_at_(key, i, j), ok);
  if (ok) return s;
  const size_t n = value_at_(key, i, j);  // a number
  if (n == std::string::npos) return "";
  size_t e = n;
  while (e < j && t[e] >= '0' && t[e] <= '9') e++;
  return t.substr(n, e - n);
}

bool parse_stat(const std::string &body, StatAnswer &out, std::string &why) {
  Json j(body);
  out = StatAnswer();
  out.result = (int) j.num("result", -1);
  if (out.result < 0) {
    why = tr("keine gültige Antwort");
    return false;
  }
  out.expires = j.num("expires", 0);
  out.firm_type = j.str("firmType");
  out.wireless = j.str_in("wireless", "firmVer");
  out.mcu = j.str_in("mcu", "firmVer");
  out.accounts = (int) j.num("numOfAccount", -1);
  const std::string blob = j.str("airconStat");
  if (!blob.empty()) {
    if (!decode(blob, out.state, &why)) return false;
    out.has_state = true;
  }
  return true;
}

std::string describe(const std::string &command, int result) {
  switch (result) {
    case 0: return "ok";
    case 1:
      if (command == "getAirconStat") return tr("keine frischen Daten vom Innengerät");
      [[fallthrough]];
    case 11:
    case 12: return tr("abgelehnt, gerade gesperrt");
    case 2: return command == "updateAccountInfo" ? tr("alle vier Anmeldeplätze belegt") : tr("abgelehnt, nicht angemeldet");
    case 10: return tr("interner Fehler der Klimaanlage");
    case 20: return tr("anderes Anmeldeformat nötig");
    case 99: return tr("keine Bestätigung vom Innengerät");
    case 429: return tr("zu viele Anfragen");
    default: return tr("Antwort ") + std::to_string(result);
  }
}

bool valid_ip(const std::string &s) {
  int parts = 0, value = -1, digits = 0;
  for (size_t i = 0; i <= s.size(); i++) {
    if (i == s.size() || s[i] == '.') {
      if (value < 0 || value > 255) return false;
      parts++;
      value = -1;
      digits = 0;
    } else if (s[i] >= '0' && s[i] <= '9') {
      if (++digits > 3) return false;
      value = (value < 0 ? 0 : value * 10) + (s[i] - '0');
    } else {
      return false;
    }
  }
  return parts == 4;
}

}  // namespace mhi
