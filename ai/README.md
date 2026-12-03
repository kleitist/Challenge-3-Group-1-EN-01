# AI part: smoke/fire recognition and alarm fusion

The camera classifies what it sees as **smoke**, **fire** or **normal** on the board itself (Edge Impulse,
MobileNetV1 int8). The MKR wakes the camera after a gas anomaly and combines the answer with the gas and flame
sensors into one alarm decision. Only a label and a number leave the camera, never the image.

**How to run and test it: [test-guide.txt](test-guide.txt)** ([PDF](test-guide.pdf)), macOS and Windows.

| Folder | Content |
| --- | --- |
| `firmware/esp32cam_inference/` | ESP32-CAM: waits for `CAPTURE`, classifies 3 frames, answers `RESULT,<label>,<conf>,<k>/<n>` |
| `firmware/mkr_fusion/` | Arduino library for the MKR WAN 1300 (camera link, fusion logic, 12-byte LoRa payload) and the `fusion_demo` example |
| `models/ei_arduino_library_v2.zip` | The trained model as an Arduino library (install once) |

## Wiring (camera ↔ MKR)

| ESP32-CAM | | MKR WAN 1300 |
| --- | --- | --- |
| GPIO14 (TX) | → | D7 (RX) |
| GPIO13 (RX) | ← | D6 (TX) |
| GND | — | GND |

UART at 115200 baud, 3.3 V on both sides. The ESP32-CAM is powered from the 5 V supply, not from the MKR.

## Integration into `sensor_alarm`

Copy the parts marked `// [copy]` in `firmware/mkr_fusion/examples/fusion_demo/fusion_demo.ino`:
`#include <FireFusion.h>`, the `camera` and `fusion` objects, `cameraSerialBegin(115200)` in `setup()` and
`fusion.update(gasAnomaly, flame)` in `loop()`.

Full project (protocol, design document, model card, dataset and evaluation tools, unit tests):
https://github.com/martimgalamba7/fire-detection-ai
