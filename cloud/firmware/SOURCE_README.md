# Desk Buddy firmware — exact v3.21.6 SOURCE

This is the **source tree** (no compiled `.pio` build output) of the firmware
currently flashed on the desk companion. Do not use the v3.22 source — it was
reverted because it was slower and lost the reminders/tasks on the device.

## What is here
- `platformio.ini` — `platform = espressif32@8.0.0`,
  `board = esp32-c3-devkitm-1`, `framework = arduino`,
  `board_build.partitions = min_spiffs.csv` (two OTA slots).
- `src/`, `include/` — full firmware.
- `tools/` — web UI generator, face renderer, USB flash and OTA helper scripts.
- `include/wifi_credentials.h` — **placeholders only** (md5
  `8574369cd27996f514871a1bffee1dd3`). The flashed binary/NVS keeps the real
  credentials; if you reflash and Wi-Fi does not connect, put your real
  2.4 GHz SSID/password and OTA password in this file before building. Never
  commit the filled-in file.
- `BUDDY_VERSION` is `3.21.6`, matching the version reported by `/api/status`
  on the running device.

## Build & flash on the Ventuno Q
PlatformIO Core 6.2.0 with espressif32@8.0.0 is installed in
`/home/arduino/ventuno/venv`.

```bash
cd /home/arduino/ventuno/venv
source bin/activate
cd /path/to/deskbuddy
pio run                       # build
pio run -t upload             # USB flash (needs /dev/ttyACM0)
pio device monitor            # serial log
```

After flashing, verify:
```bash
curl -s http://192.168.29.35/api/status | python3 -c \
  'import sys,json;d=json.load(sys.stdin);print(d["version"],d["alarms"],d["taskToday"])'
```
Expect `3.21.6`, alarms present, tasks present, and the hourly cuckoo intact.

## Notes
- Face keepalive is 30 s; keep the existing animation rules (both hands at the
  same low height, no raised right hand, no endless animation).
- OTA flashing requires the last USB flash with the OTA password set.
- This source is the reverted v3.21.6 tree; the earlier v3.22 changes
  (status fields, wave animation) were removed.
