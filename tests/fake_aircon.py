#!/usr/bin/env python3
"""A simulated WF-RAC module (plain HTTP) for the tests and the desktop preview.

Follows docs/wf-rac-module-reference.md of the integration: the JSON envelope,
airconId check, four account slots, the 60 s write lock keyed on deviceId, set-bits
in the COMMAND block, the CRC quirk of the RECEIVE block. Starts with the state
read from the real unit on 2026-12-16.

    python3 tests/fake_aircon.py PORT [MODE]

MODE: "" normal, "v2" firmware with account management V2 (033/222), "locked"
another client holds the write lock for 4 s, "full" all four account slots taken,
"ignore" accepts commands but changes nothing, "update" starts on 025/200 and gets
firmware 033/222 (account V2) after its first command.
"""

import base64
import json
import sys
import time
from http.server import BaseHTTPRequestHandler, HTTPServer

PORT = int(sys.argv[1])
MODE = sys.argv[2] if len(sys.argv) > 2 else ""
MAC = "a0b1c2d3e4f5"

# RECEIVE state and segments of the real answer (off, auto, 23.0 °C, 25.7 °C inside)
STATE = bytearray(bytes.fromhex("81 04 00 07 2e a2 00 00 88 00 00 02 00 00 00 00 00 00".replace(" ", "")))
SEGMENTS = [[0x80, 0x20, 0xA2, 0xFF], [0x80, 0x10, 0x81, 0xFF], [0x94, 0x10, 0x00, 0x00]]
ACCOUNTS = ["phone-1", "home-assistant"] + (["a", "b"] if MODE == "full" else [])
lock = {"writer": "home-assistant" if MODE == "locked" else "", "expires": time.time() + 4 if MODE == "locked" else 0}
clock = {"t": 0}
firmware = {"v2": MODE == "v2"}
switched_on = {"at": 0.0}  # the compressor starts 4 s after power on, like the real start delay
COMPRESSOR_DELAY = 4


def crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else crc << 1
            crc &= 0xFFFF
    return crc


def compressor():
    """Bit 0x02 of state[9]: on, not in fan mode (0x0C), after the start delay."""
    on = STATE[2] & 0x01 and (STATE[2] & 0x3C) != 0x0C
    if on and time.time() - switched_on["at"] >= COMPRESSOR_DELAY:
        STATE[9] |= 0x02
    else:
        STATE[9] &= ~0x02


def blob(command=None):
    compressor()
    cmd = bytearray(command or bytes(18)) + bytes([1, 255, 255, 255, 255])
    cmd += crc16(cmd).to_bytes(2, "little")
    rx = bytearray(STATE) + bytes([len(SEGMENTS)]) + bytes(b for s in SEGMENTS for b in s)
    data = cmd + rx
    data += crc16(data[23:-2]).to_bytes(2, "little")  # starts two bytes early, as the module does
    return base64.b64encode(bytes(data)).decode()


def apply(c):
    s = STATE
    if c[2] & 0x02:
        if (c[2] & 0x01) and not (s[2] & 0x01):
            switched_on["at"] = time.time()
        s[2] = (s[2] & ~0x03) | (c[2] & 0x01)
    if c[2] & 0x20:
        s[2] = (s[2] & ~0x1C) | (c[2] & 0x1C)
    if c[2] & 0x80:
        s[2] = (s[2] & ~0x40) | (c[2] & 0x40)
    if c[3] & 0x80:
        s[3] = (s[3] & ~0x30) | (c[3] & 0x30)
    if c[3] & 0x08:
        s[3] = (s[3] & ~0x0F) | (c[3] & 0x07)
    if c[4] & 0x80:
        s[4] = c[4] & 0x7F
    if c[11] & 0x10:
        s[11] = c[11] & 0x0F
        s[12] = (s[12] & ~0x01) | (c[12] & 0x01)
    if c[12] & 0x08:
        s[12] = (s[12] & ~0x04) | (c[12] & 0x04)


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def answer(self, status, body):
        data = json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Type", "text/plain")  # as some modules do
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(data)

    def do_POST(self):
        req = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        cmd = self.path.rsplit("/", 1)[-1]
        for key in ("command", "apiVer", "operatorId", "deviceId", "timestamp"):
            if key not in req or (key == "timestamp" and not req[key]):
                return self.answer(400, {"result": 2})
        clock["t"] = req["timestamp"]
        out = {k: req[k] for k in ("command", "apiVer", "operatorId", "deviceId", "timestamp")}
        contents = req.get("contents") or {}
        v2 = firmware["v2"]
        if cmd == "getDeviceInfo":
            out.update(result=0, contents={"airconId": MAC, "macAddress": MAC, "apMode": 0})
            return self.answer(200, out)
        if contents.get("airconId") != MAC:
            return self.answer(400, {**out, "result": 2})
        if cmd == "updateAccountInfo":
            if v2 and (req["apiVer"] != "2.0" or contents.get("accountId") != MAC):
                print("register refused: old format", flush=True)
                return self.answer(200, {**out, "result": 20})
            acc = contents.get("accountId")
            if acc not in ACCOUNTS:
                if len(ACCOUNTS) >= 4:
                    print("register refused: full", flush=True)
                    return self.answer(200, {**out, "result": 2})
                ACCOUNTS.append(acc)
            print(f"registered {'V2' if v2 else 'V1'} remote={contents.get('remote')} tz={contents.get('timezone')}", flush=True)
            return self.answer(200, {**out, "result": 0})
        stat = None
        if cmd == "setAirconStat":
            if v2 and (req["apiVer"] != "2.0" or req["operatorId"] != MAC or req.get("opemode") != 0):
                print("command refused: old format", flush=True)
                return self.answer(200, {**out, "result": 2})
            if not v2 and req["operatorId"] not in ACCOUNTS + ["aws"]:
                print("command refused: not registered", flush=True)
                return self.answer(200, {**out, "result": 2})
            now = req["timestamp"]
            if lock["writer"] and lock["expires"] >= now and lock["writer"] != req["deviceId"]:
                print("command refused: write lock", flush=True)
                return self.answer(200, {**out, "result": 12, "contents": {"expires": int(lock["expires"])}})
            data = base64.b64decode(contents["airconStat"])
            c = data[:18]
            n = data[18]
            if crc16(data[: 19 + 4 * n]) != int.from_bytes(data[19 + 4 * n : 21 + 4 * n], "little"):
                print("command refused: CRC", flush=True)
                return self.answer(200, {**out, "result": 2})
            r = data[21 + 4 * n :]
            if r[0] != STATE[0] & 0x7F:
                print("command refused: model byte", flush=True)
                return self.answer(200, {**out, "result": 12})
            print("command " + c.hex(" "), flush=True)
            if MODE != "ignore":
                apply(c)
            lock["writer"], lock["expires"] = req["deviceId"], now + (1 if v2 else 60)
            stat = c
            if MODE == "update" and not v2:
                firmware["v2"] = True
                print("firmware updated to 033/222", flush=True)
        elif cmd != "getAirconStat":
            return self.answer(404, {**out, "result": 2})
        out["result"] = 0
        out["contents"] = {
            "airconId": MAC,
            "airconStat": blob(stat),
            "logStat": 0,
            "updatedBy": "local",
            "expires": int(lock["expires"]),
            "ledStat": 1,
            "autoHeating": 0,
            "highTemp": "AB",
            "lowTemp": "66",
            "wireless": {"firmVer": "033" if v2 else "025"},
            "mcu": {"firmVer": "222" if v2 else "200"},
            "timezone": "Europe/Berlin",
            "remoteList": ["", "", "", ""],
            "numOfAccount": len(ACCOUNTS),
            "firmType": "WF-RAC-HTTPS",
        }
        self.answer(200, out)


server = HTTPServer(("127.0.0.1", PORT), Handler)  # listens from here on
# The test scripts wait for this line: only printed once the port is open.
print(f"fake aircon on {PORT} mode={MODE or 'normal'}", flush=True)
server.serve_forever()
