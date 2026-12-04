# AI part on the real hardware: test results (3 December 2026)

Hardware: ESP32-CAM (AI Thinker) with a CP2104 adapter, Arduino MKR WAN 1300, camera link IO14 -> D7, D6 -> IO13, common GND.
Firmware: ai/ folder of the group repository, with one fix (see below).

## Bug found and fixed
The camera crashed on every CAPTURE (Guru Meditation, LoadProhibited) and rebooted, so the MKR saw "timeout".
Cause: in classifier.h, modelBuf was allocated for 96x96x3 bytes, but crop_and_interpolate_rgb888 first writes the full
240x240 centre crop into it and then resizes in place. Fix: allocate fb->width * fb->height * 3 bytes (classifier_buffer_fix.patch).
After the fix, no crash in any of the runs below. The fix is not pushed to the repository yet.

## Measurements
| Measurement | Value |
| --- | --- |
| "capture took" (5 runs) | 2874 ms every time (3 frames) |
| Normal scene (ceiling), 5 runs | 5 x normal, 3/3 votes, confidence 0.57 to 0.63; single frames scored fire 0.15 to 0.41 |
| Fire video on a phone | only the 2 captures of scenario A: first normal (1/3), 33 s later fire 0.51 (2/3) |
| Burning candle, about 30 cm, 5 runs | 5 x smoke (0.77, 0.84, 0.86, 0.86, 0.81) |
| Candle just blown out, 5 runs | 3 x smoke (0.80, 0.79, 0.80), 2 x normal |
| Control: same scene without the candle, 5 runs | 1 x smoke (0.78, 3/3), 4 x normal; single frames scored smoke 0.55 to 0.82 |
| Steam / vape | not tested |
| Current during CAPTURE | not measured |

## Fusion scenarios (simulated gas and flame from the serial monitor)
| # | Scenario | Observed | Result |
| --- | --- | --- | --- |
| - | Ping | PONG: camera link OK | PASS |
| A | Gas, fire video | SUSPECT first (normal 0.22, 1/3), ALARM reason CAMERA at the 30 s re-check (fire 0.51, 2/3) | PASS on the second capture only |
| B | Flame + gas | ALARM reason FLAME after about 3 s (camera: normal 0.38, 2/3) | PASS |
| C | Gas, normal scene | SUSPECT (normal 0.60, 3/3) | PASS |
| D | Gas stays on | ALARM reason GAS_PERSIST after 33 s | PASS |
| E | Gas off within 30 s | CLEARED at the re-check | PASS |
| F | Camera TX wire unplugged | timeout after 15 s, SUSPECT, no hang; CLEARED after gas off | PASS |

A 12-byte LoRa message was printed at every state change. Nothing was sent over LoRaWAN.

## Open points
- Candle result is not proof of smoke detection: the same scene without the candle also scored high on smoke and gave one false smoke result. The background alone is close to the 0.70 threshold.
- In a normal result with less than 2 hazard frames, the vote count is the number of frames where normal scores highest, so "normal 0/3" means smoke scored highest but did not reach the threshold twice. This is easy to misread.
- The model is unsure: the fire video reached only 0.51 on average, and a plain ceiling gave single fire scores up to 0.41.
- The gas and flame inputs were simulated; the real sensor thresholds are not yet copied into the fusion sketch.
