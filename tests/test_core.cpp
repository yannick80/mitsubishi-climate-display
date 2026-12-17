// Unit tests of protocol.cpp against answers captured from the real units
// (2026-12-16, WF-RAC-HTTPS 025/200) and the rules of pywfrac.
#include <cstdio>
#include <cstring>
#include <string>

#include "../components/mhi_aircon/i18n.h"
#include "../components/mhi_aircon/protocol.h"

using namespace mhi;

static int failures = 0, checks = 0;
#define CHECK(cond)                                              \
  do {                                                           \
    checks++;                                                    \
    if (!(cond)) {                                               \
      failures++;                                                \
      printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
    }                                                            \
  } while (0)

static bool near(float a, float b) { return a > b - 0.01f && a < b + 0.01f; }

// getAirconStat of two real units (module ids replaced)
static const char *const ANSWER_A =
    R"({"command":"getAirconStat","apiVer":"1.0","operatorId":"5b2c6f0e-3a1d-4c55-9a7e-0d1f2e3a4b5c","deviceId":"guition-test","timestamp":1797422063,"result":0,"contents":{"airconId":"a0b1c2d3e4f5","airconStat":"AAAAAAD/AAAIAAAAAAAAAAAAAf////+XyIEEAAcuogAAiAAAAgAAAAAAAAOAIKL/gBCB/5QQAABr+Q==","logStat":0,"updatedBy":"local","expires":1797421252,"ledStat":1,"autoHeating":0,"highTemp":"AB","lowTemp":"66","wireless":{"firmVer":"025"},"mcu":{"firmVer":"200"},"timezone":"Europe/Berlin","remoteList":["","","",""],"numOfAccount":2,"firmType":"WF-RAC-HTTPS"}})";
static const char *const BLOB_B = "AAAAAAD/AAAIAAAAAAAAAAAAAf////+XyIEEEAc0qQAAiAAABAAAAAAAAAOAIKn/gBCD/5QQAAB76A==";

static void test_crc_and_base64() {
  Bytes d;
  CHECK(base64_decode("AAAAAAD/AAAIAAAAAAAAAAAAAf////+XyIEEAAcuogAAiAAAAgAAAAAAAAOAIKL/gBCB/5QQAABr+Q==", d));
  CHECK(d.size() == 58);
  CHECK(base64_encode(d) == "AAAAAAD/AAAIAAAAAAAAAAAAAf////+XyIEEAAcuogAAiAAAAgAAAAAAAAOAIKL/gBCB/5QQAABr+Q==");
  // COMMAND block: CRC over its own 23 bytes, little-endian
  CHECK(crc16(d.data(), 23) == (d[23] | d[24] << 8));
  // RECEIVE block: the module starts two bytes early (§3.2)
  CHECK(crc16(d.data() + 23, 31) == (d[56] | d[57] << 8));
  CHECK(!base64_decode("ab$c", d));
  const Bytes three = {1, 2, 3}, two = {1, 2};
  CHECK(base64_encode(three) == "AQID");
  CHECK(base64_encode(two) == "AQI=");
}

static void test_decode() {
  StatAnswer a;
  std::string why;
  CHECK(parse_stat(ANSWER_A, a, why));
  CHECK(a.result == 0 && a.has_state);
  CHECK(a.expires == 1797421252);
  CHECK(a.firm_type == "WF-RAC-HTTPS" && a.wireless == "025" && a.mcu == "200" && a.accounts == 2);
  const State &s = a.state;
  CHECK(!s.s.power);
  CHECK(s.s.mode == Mode::AUTO);
  CHECK(near(s.s.setpoint, 23.0f));
  CHECK(s.s.fan == FAN_AUTO && s.fan_known);
  CHECK(s.s.vane_ud == 1);  // s[2] & 0xC0 = 0, s[3] high nibble 0: top position
  CHECK(s.s.vane_lr == 3);  // s[11] = 2, s[12] & 3 = 0
  CHECK(!s.s.entrust);
  CHECK(near(s.indoor, 25.7f) && near(s.outdoor, 10.0f) && near(s.energy, 0.0f));
  CHECK(s.error == "00");
  CHECK(s.model_raw == 1 && s.model == 1);
  CHECK(!s.cool_hot_judge && !s.compressor && !s.defrost);  // state[8] = 0x88

  State h;
  CHECK(decode(BLOB_B, h));
  CHECK(!h.s.power && h.s.mode == Mode::HEAT && near(h.s.setpoint, 26.0f));
  CHECK(near(h.indoor, 27.5f) && near(h.outdoor, 10.5f));

  CHECK(!decode("AAAA", h, &why));
}

static void test_errors() {
  Bytes d;
  base64_decode("AAAAAAD/AAAIAAAAAAAAAAAAAf////+XyIEEAAcuogAAiAAAAgAAAAAAAAOAIKL/gBCB/5QQAABr+Q==", d);
  State s;
  d[25 + 6] = 0x85;  // bit 7: the M family
  CHECK(decode(base64_encode(d), s) && s.error == "M05");
  d[25 + 6] = 0x05;
  CHECK(decode(base64_encode(d), s) && s.error == "E5");
  d[25 + 9] = 0x03;  // compressor running in reverse: defrost
  CHECK(decode(base64_encode(d), s) && s.compressor && s.defrost);
  d[25 + 2] = 0x41 | 0x10;  // on, heat, vertical swing
  d[25 + 3] = 0x06;         // fan step 4
  d[25 + 12] = 0x05;        // left/right swing, 3D auto
  CHECK(decode(base64_encode(d), s));
  CHECK(s.s.power && s.s.mode == Mode::HEAT && s.s.vane_ud == VANE_SWING && s.s.fan == 4);
  CHECK(s.s.vane_lr == VANE_SWING && s.s.entrust);
  d[25 + 3] = 0x05;  // a fan nibble nobody knows
  CHECK(decode(base64_encode(d), s) && !s.fan_known);
}

static void test_encode() {
  StatAnswer a;
  std::string why;
  parse_stat(ANSWER_A, a, why);
  Settings w;
  w.power = true;
  w.mode = Mode::HEAT;
  w.setpoint = 22.0f;
  w.fan = 2;
  w.vane_ud = VANE_SWING;
  w.vane_lr = 4;
  w.entrust = false;
  Bytes d;
  CHECK(base64_decode(encode(a.state, w), d));
  CHECK(d.size() == 50);  // 2 × (18 + 1 + 4 + 2)
  // COMMAND block as pywfrac command_to_byte() builds it
  CHECK(d[2] == (3 | 48 | 192));
  CHECK(d[3] == (9 | 128));
  CHECK(d[4] == 44 + 128);
  CHECK(d[5] == 0xFF);
  CHECK(d[8] == 8);  // cool/hot judge off in the state: carried
  CHECK(d[10] == 0);
  CHECK(d[11] == 16 + 3);
  CHECK(d[12] == (2 | 8 | 128));
  CHECK(d[18] == 1 && d[19] == 0xFF);
  CHECK(crc16(d.data(), 23) == (d[23] | d[24] << 8));
  CHECK(crc16(d.data() + 25, 23) == (d[48] | d[49] << 8));
  // RECEIVE block: the wanted state as the unit would report it, model byte echoed
  CHECK(d[25] == 1);
  State back;
  Bytes rx(d.begin() + 25, d.end());
  Bytes as_answer(25, 0);  // a COMMAND block with one segment in front …
  as_answer[18] = 1;
  as_answer.insert(as_answer.end(), rx.begin(), rx.end());
  CHECK(decode(base64_encode(as_answer), back));
  CHECK(back.s == w);

  // every value of every field survives the round trip
  for (int mode = 0; mode <= 4; mode++)
    for (int fan = 0; fan <= 4; fan++)
      for (int ud = 0; ud <= 4; ud++)
        for (int lr = 0; lr <= 7; lr++) {
          Settings x;
          x.power = (mode + lr) % 2;
          x.mode = (Mode) mode;
          x.fan = fan;
          x.vane_ud = ud;
          x.vane_lr = lr;
          x.entrust = (fan + ud) % 2;
          x.setpoint = 18.0f + 0.5f * (float) ((mode * 7 + lr) % 25);
          Bytes e;
          base64_decode(encode(a.state, x), e);
          Bytes ans(25, 0);
          ans[18] = 1;
          ans.insert(ans.end(), e.begin() + 25, e.end());
          State y;
          CHECK(decode(base64_encode(ans), y) && y.s == x);
        }
}

static void test_json() {
  Request r;
  r.command = "setAirconStat";
  r.device_id = "klima-display-1";
  r.operator_id = "op";
  r.timestamp = 1797422063;
  r.contents = "{\"airconId\":\"a0b1c2d3e4f5\"}";
  CHECK(request_json(r) ==
        R"({"apiVer":"1.0","command":"setAirconStat","deviceId":"klima-display-1","operatorId":"op","timestamp":1797422063,"contents":{"airconId":"a0b1c2d3e4f5"}})");
  r.v2 = true;
  CHECK(request_json(r).find(R"("apiVer":"2.0")") != std::string::npos);
  CHECK(request_json(r).find(R"("opemode":0)") != std::string::npos);
  r.command = "getAirconStat";
  CHECK(request_json(r).find("opemode") == std::string::npos);
  CHECK(json_quote("a\"b\\c") == R"("a\"b\\c")");

  Json j(R"({"a" : 5, "o": {"x": "in"}, "s": "t\"q", "n": "042", "k": "a"})");
  CHECK(j.num("a") == 5 && j.num("n") == 42 && j.num("zz", -7) == -7);
  CHECK(j.str_in("o", "x") == "in" && j.str("s") == "t\"q" && j.str("a") == "");
  CHECK(j.str("k") == "a");  // "a" as a value does not count as the key

  CHECK(account_for(1, "025", "200") == Account::V1);
  CHECK(account_for(1, "033", "222") == Account::V2);
  CHECK(account_for(1, "010", "142") == Account::V2);
  CHECK(account_for(1, "010", "131") == Account::V1);
  CHECK(account_for(3, "040", "100") == Account::V2);
  CHECK(account_for(3, "039", "222") == Account::V1);
  CHECK(account_for(1, "", "unknown") == Account::V1);

  CHECK(valid_ip("192.168.1.100") && !valid_ip("192.168.1") && !valid_ip("192.168.1.256") && !valid_ip("1.2.3.4.5"));
  CHECK(!valid_ip("") && !valid_ip("a.b.c.d") && !valid_ip("1..2.3"));
  CHECK(describe("getAirconStat", 1) != describe("setAirconStat", 1));
  CHECK(refused(12) && refused(1) && !refused(2));
}

static void test_language() {
  CHECK(!english() && decimal_point() == ',');
  CHECK(describe("updateAccountInfo", 2) == "alle vier Anmeldeplätze belegt");
  language = ENGLISH;
  CHECK(english() && decimal_point() == '.');
  CHECK(describe("updateAccountInfo", 2) == "all four account slots taken");
  CHECK(describe("setAirconStat", 777) == "answer 777");
  CHECK(std::string(tr("Gesperrt, gleich neuer Versuch")) == "Locked, trying again shortly");
  CHECK(std::string(tr("kein Eintrag")) == "kein Eintrag");  // no entry: the German stays
  language = GERMAN;
  CHECK(std::string(tr("Gesperrt, gleich neuer Versuch")) == "Gesperrt, gleich neuer Versuch");
}

int main() {
  test_crc_and_base64();
  test_decode();
  test_errors();
  test_encode();
  test_json();
  test_language();
  printf("%d checks, %d failed\n", checks, failures);
  return failures ? 1 : 0;
}
