# Experiment Protocol

## Run information

- Experiment/run ID: 'bme688-3day-control-vs-penicillium'
- Operator: `maekomtrgn`
- Date: `2026-12-14`
- Container make/model and volume: Clear plastic food storage container with rubber gasket and snap-lock lid (approx. 1–1.5 L)
- Lid sealing method and wire feed-through details: 4 jumper wires (VCC, GND, SDA, SCL) flattened through one corner of the lid rim; exterior corner and lid seam sealed with cling wrap/electrical tape; wires strain-relieved outside

## Control condition — label 0

- Start date/time: 2026-12-14 23:38
- End date/time: ___________________________________
- Petri dish contents: Empty control dish
- Notes: Petri dish placed flat on bottom of container; dish lid off or slightly cracked; container completely dry before sealing; ESP32 powered via 5V USB wall adapter outside container

## Fungi condition — label 1

- Fungi dish added / Control-to-Fungi swap date/time: __________________
- Fungi condition end date/time: _____________________________________
- Culture / dish details: ____________________________________________
- Notes: ____________________________________________________________
  _________________________________________________________________

## Pilot duration and analysis exclusions

- Planned pilot duration: 18 hours total, with Control (label 0) first for approximately 9 hours, followed by Penicillium (label 1) for approximately 9 hours.
- Exclude the first 20 minutes (40 samples at the 30-second sampling interval) as sensor warm-up.
- After swapping from Control to Penicillium, exclude the first 30 minutes (60 samples) from analysis as the transition period.
- These exclusions apply during analysis; continue logging throughout the planned conditions.

## Sensor and logger placement

- BME688 position inside container: Taped near upper side wall/lid interior, elevated in headspace; metal gas-sensor cap uncovered and facing open air
- Sensor distance/orientation relative to dish:Approx. 5–10 cm above dish; sensor not touching dish, agar, or walls
- ESP32-S3 and power-bank position outside container: ESP32-S3 outside container on desk; powered via 5V USB wall adapter (power bank kept outside as backup)
- Wire routing through lid: 4 I²C/power wires routed flat together through one corner of lid, sealed from outside with electrical tape/cling wrap
- Wi-Fi / ThingSpeak channel identifier (do not record the Write API key): ThingSpeak Channel ID `3619855`
- Configured experiment label (0 = Control, 1 = Fungi): _______________
- Sampling interval: 30 seconds

## Observations and deviations

Record room conditions, opening/sealing events, power or Wi-Fi interruptions, sensor issues, and any protocol deviations.

- Firmware uses `I2C_SDA = GPIO 8`, `I2C_SCL = GPIO 9`.
- ThingSpeak fields: Field 1 = Temperature (°C), Field 2 = Humidity (%), Field 3 = Gas resistance (Ohms), Field 4 = Pressure (hPa), Field 5 = Label (0/1).
- `while (!Serial);` disabled for standalone wall-adapter logging.
- `WiFi.setSleep(false)` enabled and one retry added for intermittent ThingSpeak `-401` (`THINGSPEAK_ERROR_CONNECT_FAILED`) errors.
