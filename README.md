# Saxophone Mold Detection

## Overview

This project investigates indirect detection of a mature *Penicillium* culture using an ESP32-S3 (N16R8) and a Bosch BME688/BME680-compatible environmental sensor. The repository contains:

- a ThingSpeak logging firmware that records temperature, relative humidity, gas resistance, pressure, and a Control/Fungi label every 30 seconds;
- an on-device relative detector that calibrates from an empty dish and reports a detection result; and
- Python scripts for cleaning the pilot dataset, training an XGBoost classifier, and comparing feature subsets.

The current scope is BME688/BME680-compatible sensing. No particulate-matter or thermal-array sensor is included.

## Hardware

- ESP32-S3 (N16R8)
- Bosch BME688, accessed through the Adafruit BME680 Arduino library
- I2C: SDA = GPIO 8, SCL = GPIO 9
- Wi-Fi and a ThingSpeak channel
- Sealed approximately 1–1.5 L food container for the controlled pilot

The ESP32 and power supply remain outside the container. The sensor is positioned in the headspace and connected through the lid.

## Firmware

### `saxophone_mold_logger`

The logging sketch reads the BME688 every 30 seconds and uploads:

- ThingSpeak field 1: temperature (°C)
- ThingSpeak field 2: relative humidity (%)
- ThingSpeak field 3: gas resistance (Ω)
- ThingSpeak field 4: pressure (hPa)
- ThingSpeak field 5: `0` for Control or `1` for Fungi

Set `experimentLabel` in the local `config.h`. The sketch retries a failed ThingSpeak upload once, reinitializes the Wi-Fi/ThingSpeak client as needed, and reconnects if Wi-Fi drops.

### `fungi_detector`

The separate detector sketch:

1. collects a 5-minute baseline with an empty dish inside the sealed container;
2. averages gas resistance and humidity during calibration;
3. calculates gas drop (%) and humidity rise (percentage points) after calibration;
4. reports detection from a fixed baseline when either:
   - gas drop is at least 30% and humidity rise is at least 8 points, or
   - gas drop is at least 40%.

It uploads fields 1–4 plus a constant marker in field 5 and the current result in field 6 (`0` = no fungi, `1` = fungi detected). Detection is recalculated each cycle; it is not latched. Restarting the sketch starts a new calibration.

## Pilot protocol

The completed pilot used one sequential run:

- **Control, label 0:** empty Petri dish
- **Fungi, label 1:** mature *Penicillium* culture on agar
- **Condition start/end:** approximately 00:52–09:53 for Control and 12:42–22:13 local time for Fungi
- **Planned duration:** approximately 9 hours per condition

The pilot exclusion rules are:

- discard 40 initial readings (approximately 20 minutes) as sensor warm-up;
- discard 60 readings (approximately 30 minutes) immediately after the first 0→1 label switch; and
- retain only physically plausible values during cleaning.

The full run log and deviations are documented in [docs/experiment_protocol.md](docs/experiment_protocol.md).

## Data pipeline

Raw ThingSpeak exports belong in `data/raw/`. `ml/clean_data.py` parses UTC timestamps, converts them to UTC+8, restricts the rows to the defined Control and Fungi windows, applies physical range checks, and writes `data/processed/thingspeak_clean.csv`.

The cleaning script currently uses fixed local time windows corresponding to the completed pilot; review and update these constants before processing another run.

Create a Python environment and install the pinned packages:

```powershell
uv venv .venv
uv pip install --python .venv\Scripts\python.exe -r ml\requirements.txt
```

Then run:

```powershell
.venv\Scripts\python.exe ml\clean_data.py
.venv\Scripts\python.exe ml\train_xgboost.py data\processed\thingspeak_clean.csv
.venv\Scripts\python.exe ml\ablation.py
```

`train_xgboost.py`:

- validates ThingSpeak field names and values;
- sorts readings by `created_at`;
- removes warm-up and transition windows;
- splits each class chronologically into 75% training and 25% test data;
- trains a 200-tree XGBoost classifier; and
- saves `ml/model.joblib` by default.

This chronological split avoids mixing adjacent samples into both partitions, while keeping both classes in both partitions.

## Pilot results

The cleaned dataset contains **2,157 readings**: 1,057 Control and 1,100 Fungi.

XGBoost trained on the cleaned data after the configured warm-up and transition exclusions gave:

- Accuracy: **1.000**
- ROC AUC: **1.000**
- Confusion matrix: `[[255, 0], [0, 260]]`
- 1,542 training readings and 515 test readings

Feature means from Control to Fungi:

| Feature | Control | Fungi | Change |
|---|---:|---:|---:|
| Temperature | 21.44 °C | 23.04 °C | +1.60 °C |
| Relative humidity | 71.89% | 93.71% | +21.82 points |
| Gas resistance | 90.055 kΩ | 39.631 kΩ | −56.0% |
| Pressure | 1016.65 hPa | 1005.20 hPa | −11.45 hPa |

These results are from a sequential two-block run in one container. Ambient temperature and pressure changed across the run, and the Fungi condition introduced agar humidity. Consequently, the classifier is identifying a combined environmental signature, not an isolated *Penicillium* volatile profile or mVOC fingerprint.

### Feature ablation

After the same warm-up and transition exclusions, `ml/ablation.py` evaluates 2,057 readings: 1,017 Control and 1,040 Fungi.

| Features | Accuracy | ROC AUC | Confusion matrix |
|---|---:|---:|---|
| Temperature + humidity + gas + pressure | 1.000 | 1.000 | `[[255, 0], [0, 260]]` |
| Temperature + humidity + gas | 1.000 | 1.000 | `[[255, 0], [0, 260]]` |
| Humidity + gas | 1.000 | 1.000 | `[[255, 0], [0, 260]]` |
| Gas only | 1.000 | 1.000 | `[[255, 0], [0, 260]]` |
| Humidity only | 1.000 | 1.000 | `[[255, 0], [0, 260]]` |
| Temperature only | 1.000 | 1.000 | `[[255, 0], [0, 260]]` |
| Pressure only | 1.000 | 1.000 | `[[255, 0], [0, 260]]` |

The perfect result in every individual feature subset further demonstrates that this small pilot is strongly confounded by sequential condition/time effects. It does not establish that any one sensor feature is independently specific to mold.

### Exploratory live detector test

An open-air/swap test brought a mature *Penicillium* dish near the sensor after a 5-minute empty-dish calibration. The detector observed a roughly 46% gas-resistance drop and decreased relative humidity, and crossed the current strong-gas-drop threshold in about two minutes.

This was an exploratory smoke test, not a controlled validation run. The thresholds and baseline method should be retested with interleaved matched conditions, repeated cultures, and independent held-out trials.

## Repository structure

```text
data/
  raw/                 Raw ThingSpeak CSV exports
  processed/           Cleaned pilot dataset
docs/
  experiment_protocol.md
firmware/
  fungi_detector/
    fungi_detector.ino
    config.h.example
  saxophone_mold_logger/
    saxophone_mold_logger.ino
    config.h.example
hardware/
  images/
    setup-fungi-phase.jpeg
ml/
  ablation.py
  ablation_results.txt
  clean_data.py
  model.joblib
  requirements.txt
  train_xgboost.py
```

The local `config.h` files are ignored by Git and must not contain committed credentials.

## Future validation

Recommended next steps include:

- repeated Control/Fungi and interleaved matched-condition runs;
- detrended or baseline-delta features;
- independent validation data from different days and cultures;
- comparison against humidity and temperature control runs; and
- investigation of additional sensing modalities.
