# AGENTS.md – Klima-Display

- Never send commands (setAirconStat, updateAccountInfo, deleteAccountInfo) to the real units
  without the user's OK; use `tests/fake_aircon.py`. Reads (getDeviceInfo, getAirconStat) are free.
  The test data comes from modules with WF-RAC-HTTPS 025/200.
- Never call `deleteAccountInfo`: under account management V2 it removes the account of the app
  and every other client too.
- Every applied setAirconStat locks out other writers for 60 s (keyed on deviceId). Never send
  setAirconStat on a cadence (not even a "read-only" one): Home Assistant and the app would be
  locked out for good.
- The module takes its clock from the request `timestamp`: nothing is sent before SNTP.
- One request at a time, ≥ 1 s apart, ≥ 20 s timeout; never probe the port with bare TCP
  connects (stalls the module's only server thread for ~18 s).
- `protocol.cpp` ports pywfrac parser.py (command_to_byte, receive_to_bytes, _parse_basic_settings)
  and account.py 1:1; `tables.cpp` is generated from pywfrac utils.py. Change them together.
- `protocol`, `tables`, `client`, `transport_posix` stay free of ESPHome: tests and livecheck build them alone.
- No `ssid` under `wifi:`: the network is chosen on the display.
- Before any OTA upload check the Hostname in the device log and ask the user which display it
  is: the same Guition board may run other firmware.
- Never claim "tested on the device" when only the host tests, the preview or a compile ran.
- ESP-IDF defines `PENDING`: no such name in `ui::` (it is `WANTED`).
- Every text a person may see is written in German and goes through `tr()`; add its English to
  `components/mhi_aircon/i18n.cpp` (tests/check_i18n.py fails otherwise). Fixed labels in YAML get
  an id and their text from `update_ui` / `Setup::tick`. Fonts with a glyph list need `,` and `.`.
