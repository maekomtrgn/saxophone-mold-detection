# Saxophone Mold Detection

## Overview

This project investigates indirect detection of a mature *Penicillium* culture using an ESP32-S3 (N16R8), a Bosch BME688/BME680-compatible environmental sensor, and a separate Sensirion SGP40 VOC sensor. The repository contains:

- a ThingSpeak logging firmware that records temperature, relative humidity, gas resistance, pressure, and a Control/Fungi label every 30 seconds;
- an on-device relative detector that calibrates from an empty dish and reports a detection result;
- a BME688 + SGP40 fusion detector that combines environmental measurements with VOC measurements for fungi detection;
- a standalone SGP40 test sketch for evaluating the separate VOC sensor; and
- Python scripts for cleaning the pilot dataset, training an XGBoost classifier, and comparing feature subsets.

The completed pilot and machine-learning results are based on BME688/BME680-compatible sensing. The separate SGP40 sensor is used by the experimental fusion detector and standalone test. Its repeated, controlled mold-validation data has not been added to the XGBoost pilot dataset.

## Hardware

- ESP32-S3 (N16R8)
- Bosch BME688, accessed through the Adafruit BME680 Arduino library
- Separate Sensirion SGP40 VOC sensor
- BME688 I2C: SDA = GPIO 8, SCL = GPIO 9
- SGP40 I2C: SDA = GPIO 4, SCL = GPIO 5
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

### `bme688_sgp40_fusion`

This fusion sketch uses two independent ESP32-S3 I2C buses:

- BME688 on GPIO 8/9
- SGP40 on GPIO 4/5

The SGP40 VOC algorithm runs at 1 Hz using live BME688 temperature and humidity compensation. It performs the same 5-minute empty-dish baseline calibration and combines the BME688-derived gas-drop/humidity-rise response with the SGP40 VOC signature. The fusion firmware uploads to ThingSpeak channel `678`:

- ThingSpeak field 1: temperature (°C)
- ThingSpeak field 2: relative humidity (%)
- ThingSpeak field 3: BME688 gas resistance (Ω)
- ThingSpeak field 4: pressure (hPa)
- ThingSpeak field 5: experiment marker
- ThingSpeak field 6: SGP40 VOC index
- ThingSpeak field 7: SGP40 raw signal
- ThingSpeak field 8: detection result (`0` = no fungi, `1` = fungi detected)

The combined detector uses field 8 for the final detection result (`0` = no fungi, `1` = fungi detected). The individual VOC index and raw signal are stored in fields 6 and 7. Further repeated and interleaved validation is still recommended.

### `sgp40_test`

The standalone SGP40 test sketch initializes the separate SGP40 sensor on GPIO 4/5 and prints the VOC index and raw signal every 5 seconds. It uses fixed temperature and humidity compensation values (24 °C and 65%) and was tested in two stages: an empty-dish Control test followed by exposure to a *Penicillium* culture. It was intended to verify sensor wiring, warm-up, and response before fusion; the fusion sketch supplies live BME688 compensation instead.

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

### Fusion detector live test

The live sensor testing followed a Control-then-fungi sequence for each setup:

- **Separate SGP40 test:** an empty-dish Control run followed by a mature *Penicillium* culture test.
- **BME688 relative detector:** an empty-dish Control/baseline run followed by the fungi condition.
- **BME688 + SGP40 fusion:** a combined 5-minute empty-dish baseline followed by exposure to the fungi culture.

In the final fusion test, the system detected the mature *Penicillium* culture within **1 minute 50 seconds** of test exposure. ThingSpeak channel `678` recorded the VOC index in field 6, the SGP40 raw signal in field 7, and the combined detection result in field 8.

This was a live functional test, not a controlled or repeated validation trial. The timing demonstrates that the combined sensor system can respond quickly in a practical setup, but it does not establish statistical specificity. The fusion thresholds and baseline method should still be tested with interleaved matched conditions, repeated cultures, and independent held-out trials.

## Repository structure

```text
data/
  raw/                 Raw ThingSpeak CSV exports
  processed/           Cleaned pilot dataset
docs/
  experiment_protocol.md
firmware/
  bme688_sgp40_fusion/
    bme688_sgp40_fusion.ino
    config.h.example
  fungi_detector/
    fungi_detector.ino
    config.h.example
  saxophone_mold_logger/
    saxophone_mold_logger.ino
    config.h.example
  sgp40_test/
    sgp40_test.ino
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
