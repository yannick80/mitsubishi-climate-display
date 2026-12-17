# Klima-Display

ESPHome firmware for the Guition ESP32-4848S040C (ESP32-S3, 4", 480×480, touch) that controls a
Mitsubishi Heavy Industries air conditioner with the **WF-RAC** Wi-Fi module (app *Smart M-Air*).
The display talks to the module **directly over your Wi-Fi** (HTTPS, port 51443): no Home
Assistant, no cloud. Its look follows the MHI RC-ES1 wired remote.

Only for Mitsubishi **Heavy Industries** units with a WF-RAC module, not for Mitsubishi
**Electric** units (MELCloud, CN105).

The display speaks German or English: switch it under *Setup → Language* (or set the default
with the `language` substitution before flashing).

| Heating | Cooling, 3D Auto | Off | Fault |
|---|---|---|---|
| ![](docs/preview-heating.png) | ![](docs/preview-cooling.png) | ![](docs/preview-off.png) | ![](docs/preview-fault.png) |

| Menu | Menu (3D Auto) | Setup | Choosing the unit |
|---|---|---|---|
| ![](docs/preview-menu.png) | ![](docs/preview-menu-cooling.png) | ![](docs/preview-setup-start.png) | ![](docs/preview-setup-unit.png) |

| English | Settings | Setup | Display |
|---|---|---|---|
| ![](docs/preview-en-heating.png) | ![](docs/preview-en-menu.png) | ![](docs/preview-en-setup-start.png) | ![](docs/preview-en-setup-display.png) |

| Display: hours | Display: sun | Location: country | Location: city |
|---|---|---|---|
| ![](docs/preview-setup-display.png) | ![](docs/preview-setup-display-sun.png) | ![](docs/preview-setup-place-country.png) | ![](docs/preview-setup-place-city.png) |

(Preview images with made-up values.)

- **Main page** like the RC-ES1: clock, mode, large room temperature, setpoint, fan speed.
  While on but the compressor is not running (start delay after switching on, room warm or
  cool enough) the mode reads e.g. *HEIZEN · LEERLAUF*, while defrosting *· ABTAUEN*.
  The preheating Home Assistant shows ("Vorheizbetrieb", hot start) is not shown: the module
  only tells it in answer to a request that locks out Home Assistant and the app for 60 s.
  Five keys at the bottom: **fan** (auto → 1 → 2 → 3 → 4), **▼ / ▲** setpoint in 0.5 °C steps
  (18–30 °C), **on/off**, **menu**. Top right: Wi-Fi, compressor running, defrost, outdoor
  temperature.
- **Menu** with everything the app offers: on/off, mode (auto, cool, heat, fan, dry), fan
  speed, vertical vane (swing, 4 positions), horizontal vane (swing, 7 positions), 3D AUTO;
  plus indoor and outdoor temperature, compressor, energy of the current run, fault code.
- The **outdoor temperature** is the outdoor unit's own air sensor, as the module reports it
  (the same value as in the app). It sits at the unit, so sun on it or its own operation can
  make it differ from a weather station.
- Several taps within one second go out as **one** command. Changed values are shown in yellow
  until the air conditioner confirms them.

Setting a vane by hand ends 3D AUTO, as on the remote.

## Setup

Wi-Fi and the air conditioner are entered **on the display**; one build fits every display.
The setup opens by itself on first start, later via *Menu → Setup*.

1. Tap **Wi-Fi**, choose the network (2.4 GHz), enter the password.
2. Tap **Air conditioner**: the display lists the WF-RAC modules on the network (mDNS). The app
   shows the end of the module id (e.g. "-e4-f5"). If it does not appear: "Enter IP address …".
3. **Display** (*Anzeige*), as on the kids display:
   - **Night mode** by **hours** (from, to; same hour twice: no night) or by the **sun** (sunset
     to sunrise). At night a touch lights the screen at the night brightness and it goes dark
     again after 2 minutes without one; by day it stays on.
   - **Brightness** by day and at night. With a location the level glides with the sun: the day
     level from 6° above the horizon, the night level from 6° below, in both modes.
   - **Location** (*Ort*): country, then the nearest larger city - close enough for the sun
     (50 km off moves sunrise and sunset by 3-4 minutes). Until one is chosen, the city of the
     timezone counts (Europe/Berlin: Berlin). Exact coordinates can still be typed in below the
     list. Sunrise and sunset are computed on the display, no internet needed.
   - *Defaults* brings back the values of the build (the location stays).
4. **Language**: tap to switch between Deutsch and English.

All of it is kept across restarts.

New settings only take effect once the air conditioner answers with them; otherwise the old ones
stay. If the module later gets another address, the display finds it again by its id.

One display per air conditioner. On its first command the display registers at the module (as
the app does, `updateAccountInfo`); the module has **four account slots** (firmware up to
025/200). When all are taken the display says so; reading still works. Newer module firmware
(033/222) has one shared account instead (account format V2); the display detects that by itself,
also when a module is updated while the display runs.

## Alongside Home Assistant and the app

The [Mitsubishi-WF-RAC-Integration](https://github.com/blues-sechseck/Mitsubishi-WF-RAC-Integration)
for Home Assistant can keep running. Good to know:

- The module handles one request at a time. The display reads every 10 s (reads take no lock);
  Home Assistant usually once a minute.
- **Write lock:** whoever sends a command locks out everyone else for 60 s. If Home Assistant or
  the app has just sent one, the display shows "Locked, trying again shortly" and sends its
  command again as soon as the lock ends. The other way round, Home Assistant has to wait up to
  60 s after a command from the display (the integration retries by itself).
- The module restarts about once an hour (gone for ~7 s). A single miss is not shown.

## Flashing

1. Copy `secrets.yaml.example` to `secrets.yaml` and choose an OTA password.
2. Copy `klima.local.yaml.example` to `klima.local.yaml`. Options are listed at the top of
   `klima-display.yaml` (rotation, language, defaults for night mode, brightness and location).
3. The first time over USB: `esphome run klima.local.yaml`; after that over Wi-Fi.

**Security:** built `.bin` files contain the OTA password but no Wi-Fi credentials. The Wi-Fi
password is stored unencrypted in the display's flash; erase it before giving a display away:
`esptool --port <port> erase-flash`. The module's certificate is self-signed and is not verified
(this module allows nothing else).

## Status

Tested on one display with modules on firmware WF-RAC-HTTPS 025/200 (account format V1) and
033/222 (account format V2): reading, registering and commands.

## Layout and tests

| Path | Contents |
|---|---|
| `components/mhi_aircon/` | `protocol` (state block, CRC, JSON, account format), `tables` (the app's temperature tables), `client` (own task: reading, commands, registration, write lock): plain C++. `transport_esp` (esp_http_client, mDNS) or `transport_posix` (desktop, HTTP only); `mhi_aircon` ties it to ESPHome |
| `components/wifi_setup/` | Wi-Fi scan and trial connection |
| `ui/` | User interface (LVGL), the same on the device and in the preview; `setup.*` is the setup |
| `components/mhi_aircon/i18n.*` | The English for every German text (`tr()`); `tests/check_i18n.py` checks that none is missing |
| `klima-display.yaml` | Hardware, Wi-Fi, brightness |

```bash
sh tests/run.sh
```

```bash
sh tests/run-ui.sh
```

`run.sh`: the translation check, unit tests against answers captured from real modules, then the
client against the simulation `tests/fake_aircon.py` (account V1/V2, firmware update, write lock,
full slots, no device).
`run-ui.sh`: the real user interface on the desktop against the simulation (setup by IP, keys,
menu, English, display settings). `sh docs/render-preview.sh` renders the preview images.

## Credits and license

The protocol follows [pywfrac](https://github.com/blues-sechseck/pywfrac) and
`docs/wf-rac-module-reference.md` of the
[Mitsubishi-WF-RAC-Integration](https://github.com/blues-sechseck/Mitsubishi-WF-RAC-Integration)
(both by jeatheak and blues-sechseck, MIT License). `protocol.cpp` and `tables.cpp` are ported
from pywfrac.

MIT License, see [LICENSE](LICENSE) and [NOTICE](NOTICE). Not affiliated with Mitsubishi Heavy Industries.
