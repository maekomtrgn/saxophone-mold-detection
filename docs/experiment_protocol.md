# Experiment Protocol

## Run information

- Experiment/run ID: `bme688-18h-pilot-control-vs-penicillium`
- Operator: `maekomtrgn`
- Date: `2026-12-14` – `2026-12-15`
- Container make/model and volume: Clear plastic food storage container with rubber gasket and snap-lock lid (approx. 1–1.5 L)
- Lid sealing method and wire feed-through details: 4 jumper wires (VCC, GND, SDA, SCL) flattened through one corner of the lid rim; exterior corner and lid seam sealed with cling wrap/electrical tape; wires strain-relieved outside

## Control condition — label 0

- Start date/time: 2026-12-15 00:52
- End date/time: 2026-12-15 09:53
- Petri dish contents: Empty control dish
- Notes: Petri dish placed flat on bottom of container; dish lid off or slightly cracked; container completely dry before sealing; ESP32 outside container; BME688 elevated and uncovered; logging to ThingSpeak every 30 s.

## Fungi condition — label 1

- Fungi dish added / Control-to-Fungi swap date/time: [EDIT after swap, e.g. 2026-12-15 09:30]
- Fungi condition end date/time: [EDIT: swap + 9 hours]
- Culture / dish details: Mature grown *Penicillium* culture on agar in petri dish; placed flat on bottom of container with lid off or slightly cracked
- Notes: Change local `config.h` from `experimentLabel = 0` to `1`, re-upload firmware, swap dish, reseal container, and confirm ThingSpeak Field 5 = `1`.

## Pilot duration and analysis exclusions

- Planned pilot duration: 18 hours total — Control (label 0) first for ~9 hours, followed by *Penicillium* (label 1) for ~9 hours.
- Exclude the first 20 minutes (40 samples at 30 s interval) as sensor warm-up.
- After swapping from Control to *Penicillium*, exclude the first 30 minutes (60 samples) as the transition period.
- These exclusions apply during analysis; continue logging throughout.

## Sensor and logger placement

- BME688 position inside container: Taped near upper side wall/lid interior, elevated in headspace; metal gas-sensor cap uncovered and facing open air
- Sensor distance/orientation relative to dish: Approx. 5–10 cm above dish; sensor not touching dish, agar, or walls
- ESP32-S3 and power-bank position outside container: ESP32-S3 outside container on desk; powered via stable 5V USB power source (room outlet with shorter cable / power bank as backup)
- Wire routing through lid: 4 I²C/power wires routed flat together through one corner of lid, sealed from outside with electrical tape/cling wrap
- Wi-Fi / ThingSpeak channel identifier (do not record the Write API key): ThingSpeak Channel ID `3619855`
- Configured experiment label (0 = Control, 1 = Fungi): `0` (Control phase)
- Sampling interval: 30 seconds

## Observations and deviations

- Firmware uses `I2C_SDA = GPIO 8`, `I2C_SCL = GPIO 9`.
- ThingSpeak fields: Field 1 = Temperature (°C), Field 2 = Humidity (%), Field 3 = Gas resistance (Ohms), Field 4 = Pressure (hPa), Field 5 = Label (0/1).
- `while (!Serial);` disabled for standalone wall-adapter logging.
- `WiFi.setSleep(false)` enabled and retry logic added for intermittent ThingSpeak `-401` (`THINGSPEAK_ERROR_CONNECT_FAILED`) errors.
- Firmware updated to call `client.stop()` and re-init `ThingSpeak.begin(client)` after each upload to release TCP sockets and prevent logging from stalling after ~20 minutes.
- Early test run from ~23:21 to ~23:42 on 2026-12-14 stopped uploading due to unstable power/old firmware; excluded from analysis. Clean Control run restarted at 00:52 using the shorter cable/stable outlet power source.
