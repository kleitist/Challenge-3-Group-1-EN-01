# Device: wildfire detection node (bench prototype)

The sensor node of challenge 3 (EN01-Group1). It reads gas, CO2 and climate sensors, learns what clean air looks like and raises an alarm when two gas sensors rise clearly above it. A separate camera board serves live pictures.

## What is here

| Folder | Content |
| --- | --- |
| `firmware/sensor_alarm/` | The sensor and alarm program (Arduino MKR WAN 1300) |
| `firmware/false_alarm_test/` | The same logic with a 30-minute false-alarm test (validation T5) |
| `firmware/camera_web/` | Live picture web server (ESP32-CAM) |
| `hardware/fire_detect_kicad/` | KiCad schematic of the breadboard prototype |
| `docs/` | Design, realisation, validation, decision log, MoSCoW, requirements (PDF) and the system diagram |
| `images/` | Photos of the prototype and the candle test |

## Wiring (summary)

| Signal | Pin on the MKR WAN 1300 |
| --- | --- |
| MQ-7, MQ-9, MQ-135 outputs | A1, A2, A3, each through a 10 kOhm / 10 kOhm divider (5 V becomes 2.5 V) |
| MQ-2 output | A0 (module faulty, not fitted) |
| Flame sensor output | D0 (module faulty) |
| BME280 (I2C, address 0x76) | SDA = D11, SCL = D12, 3.3 V |
| MH-Z19 CO2 sensor | Serial1: its TX to D13 (RX), its RX to D14 (TX); powered from 5 V |

The gas sensor heaters and the MH-Z19 run from a separate 5 V supply (a phone charger), with the grounds joined to the MKR ground. About 327 mA in total.

## Build

- Arduino IDE 2.x. Boards: Arduino SAMD Boards (MKR WAN 1300) and the Espressif ESP32 package (ESP32-CAM, AI Thinker).
- Library: Adafruit BME280.
- Open the serial monitor at 115200 baud. After a reset the node warms up for 5 minutes, learns the baseline for 1 minute, and then prints `OK` or `ALARM`.
- **Secrets:** `camera_web.ino` contains placeholders for the Wi-Fi name and password. Put your own values in locally and never commit them.

## Test status (20 November 2026)

21 tests: 12 PASS, 2 mixed, 2 FAIL, 4 PARTIAL, 1 NOT YET. Details in `docs/C3_Validation_v0.2.pdf`.

- Works: gas response (MQ-7, MQ-9), the learned baseline, 30 minutes in clean air without a false alarm, the 5 V supply (4.8 V), the camera live view.
- Does not work: the MQ-2 module and the flame sensor module are faulty (no spare at the ISSD). The MQ sensors do not react to smoke, so smoke has to come from the camera and the AI model.
- Open: CO2 value is not trusted yet, BME280 check, LoRaWAN alarm (no gateway), solar power.

## Next steps

See `docs/C3_Decision_log_v0.1.pdf`, section 4 (milestones with pass rules and fallbacks).
