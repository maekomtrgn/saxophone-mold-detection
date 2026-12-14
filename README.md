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

Use a sealed food container and compare two conditions:

- **Control (label 0):** empty petri dish
- **Fungi (label 1):** petri dish containing *Penicillium*

The BME688 samples temperature, humidity, gas resistance, and pressure, then sends these measurements and the configured label to ThingSpeak every 30 seconds. Set `experimentLabel` in the local firmware `config.h` to `0` or `1` for the current condition. Configure ThingSpeak fields 1–5 for temperature (°C), humidity (%), gas resistance (Ω), pressure (hPa), and label.

After collecting data, export the ThingSpeak channel data as CSV into `data/raw/`. Clean and prepare data in `data/processed/`; use `ml/train_xgboost.py` as a starting point for an XGBoost classifier. Do not treat a random row split as final validation for time-correlated measurements; use experiment-aware validation when session metadata is available.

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

## Reference

Barbosa et al. (2026). “Integrated PM–MOX–Thermal Sensing for Monitoring Bioaerosol Dynamics in Controlled Indoor Environments.” *Sensors*, 26, 3521.
