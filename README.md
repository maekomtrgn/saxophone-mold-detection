# Saxophone Mold Detection

## Overview

This project investigates indirect detection of *Penicillium* bioaerosol activity using an ESP32-S3 (N16R8) and a Bosch BME688 environmental sensor. The current prototype records temperature, relative humidity, gas resistance, pressure, and an experiment label to ThingSpeak every 30 seconds.

The current scope is BME688-only. Particulate-matter and thermal-array sensors are not included.

## Hardware

- ESP32-S3 (N16R8)
- Bosch BME688, using the Adafruit BME680 Arduino library
- I2C wiring: SDA = GPIO 8, SCL = GPIO 9
- Wi-Fi connection and a ThingSpeak channel for logging

The logger board and power bank remain outside the sealed food container. Four sensor wires pass through the lid to position the sensor inside.

## Experiment methodology

This is an 18-hour pilot run that replicates the Barbosa et al. (2026) methodology at reduced duration using the BME688 only. The planned sequence is approximately 9 hours of Control (label 0), followed by approximately 9 hours of Penicillium (label 1). Exclude the initial 20-minute sensor warm-up and the 30-minute post-swap transition from analysis.

Use a sealed food container and compare two conditions:

- **Control (label 0):** empty petri dish
- **Fungi (label 1):** petri dish containing *Penicillium*

The BME688 samples temperature, humidity, gas resistance, and pressure, then sends these measurements and the configured label to ThingSpeak every 30 seconds. Set `experimentLabel` in the local firmware `config.h` to `0` or `1` for the current condition. Configure ThingSpeak fields 1–5 for temperature (°C), humidity (%), gas resistance (Ω), pressure (hPa), and label.

After collecting data, export the ThingSpeak channel data as CSV into `data/raw/`. Clean and prepare data in `data/processed/`; use `ml/train_xgboost.py` to train an XGBoost classifier with a chronological split within each label. This avoids distributing adjacent 30-second measurements randomly across train and test and keeps both conditions represented in each partition.

## Firmware setup

1. Install the Arduino libraries **Adafruit BME680** and **ThingSpeak**.
2. Fill in the Wi-Fi and ThingSpeak values in `firmware/saxophone-mold-logger/saxophone_mold_logger/config.h`. This local file is ignored by Git; do not commit real credentials.
3. Open `firmware/saxophone-mold-logger/saxophone_mold_logger/saxophone_mold_logger.ino` in Arduino IDE, select the ESP32-S3 board, and upload.

## Python environment

The repository uses `uv` and a root `.venv`. Install project packages with:

```powershell
uv pip install --python .venv\Scripts\python.exe pandas scikit-learn xgboost matplotlib
```

The pinned environment package list is in `ml/requirements.txt`.

## Repository structure

```text
data/
  raw/                 ThingSpeak CSV exports
  processed/           Cleaned datasets
docs/
  experiment_protocol.md
firmware/
  saxophone-mold-logger/
    config.h.example   Safe template for local credentials
    saxophone_mold_logger/
      config.h         Local configuration (ignored by Git)
      saxophone_mold_logger.ino
hardware/
  images/
ml/
  requirements.txt
  train_xgboost.py
```
## Pilot Results (18h: 9h Control + 9h Penicillium)

- Cleaned dataset: 2,157 rows (1,057 Control, 1,100 Fungi).
- XGBoost (per-class chronological 75/25 split, 40 warm-up rows and 60 transition rows dropped):
  - Accuracy: 1.000, ROC AUC: 1.000
  - Confusion matrix: [[255, 0], [0, 260]]
- Feature means (Control → Fungi):
  - Temperature: 21.44 → 23.04 °C
  - Humidity: 71.89 → 93.71 %
  - Gas Resistance: 90,055 → 39,631 Ω (−56%)
  - Pressure: 1016.65 → 1005.20 hPa
- Interpretation & limitations:
  - Control and Fungi were logged in sequential time blocks, with ambient temperature/pressure shift and a change in sealing/agar humidity.
  - The classifier captured a combined indirect environmental signature (consistent with Barbosa et al., 2026), including a strong gas-resistance drop and humidity rise, but this pilot cannot fully isolate pure Penicillium mVOCs from humidity/time-block effects.
  
  ## Feature Ablation (2,057 rows: 1,017 Control / 1,040 Fungi)

After dropping 40 warm-up rows and 60 transition rows, per-class chronological split (75/25):

| Features | Accuracy | ROC AUC | Confusion Matrix |
|---|---|---|---|
| All (Temp+Hum+Gas+Press) | 1.000 | 1.000 | [[255, 0], [0, 260]] |
| No Pressure (Temp+Hum+Gas) | 1.000 | 1.000 | [[255, 0], [0, 260]] |
| Hum + Gas | 1.000 | 1.000 | [[255, 0], [0, 260]] |
| Gas only | 1.000 | 1.000 | [[255, 0], [0, 260]] |
| Humidity only | 1.000 | 1.000 | [[255, 0], [0, 260]] |
| Temperature only | 1.000 | 1.000 | [[255, 0], [0, 260]] |
| Pressure only | 1.000 | 1.000 | [[255, 0], [0, 260]] |

Interpretation:
- Every individual feature separates Control and Fungi perfectly because the two 9h blocks occurred at different times with a concurrent ambient shift (pressure -11.5 hPa, temp +1.6 °C) and high humidity from the open agar dish.
- Gas resistance ranges did not overlap (Control 69.5–104.8 kΩ vs Fungi 27.2–50.6 kΩ), showing a strong MOX response to the Penicillium chamber.
- Limitation: this pilot proves a strong indirect environmental signature, not isolation of pure Penicillium mVOCs from humidity/time-block effects. Future work: matched-condition/interleaved runs, detrended/delta features, and SGP40 fusion.

## Live Relative Detector Test (fungi_detector.ino)

- Added separate firmware sketch `firmware/fungi_detector/fungi_detector.ino` for live relative baseline detection (Field 6: 0 = NO FUNGI, 1 = FUNGI DETECTED).
- Baseline calibration: first 5 minutes after boot with empty dish / clean air (baseline Gas ~90 kOhm, RH ~72%).
- Open-air/swap test: bringing mature Penicillium dish near BME688 caused ~46% gas resistance drop (~90 kOhm -> ~48 kOhm) with RH decreasing (-3.9 pts), triggering FUNGI DETECTED in ~2 minutes.
- Detector uses fixed boot baseline and stays latched (Field 6 = 1) until aired out/recalibrated.

## Reference

Barbosa et al. (2026). “Integrated PM–MOX–Thermal Sensing for Monitoring Bioaerosol Dynamics in Controlled Indoor Environments.” *Sensors*, 26, 3521.
