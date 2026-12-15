# Candle detector v5 (glass votives, demo lighting) for HUSKYLENS 2

YOLOv8n, 320 x 320, two classes: `lit` (0) and `unlit` (1). Glass votives only (no tealights). Trained on the earlier votive videos plus IMG_5266 and IMG_5267 (demo room, candles on white boxes), with every lit/unlit label checked by hand and the demo frames weighted 3x. Color is kept as a cue, since the demo lighting is fixed.

## Held-out demo-room frames (7 lit, 7 unlit candles, conf 0.4)

| Model | Lit found | Unlit found | Wrong class |
|---|---|---|---|
| v3 (on the camera before) | 4 | 0 | 0 |
| v4 | 6 | 4 | 1 |
| **v5** | **7** | **7** | **0** |

The held-out set is small (8 frames), so test it on the robot. It still misses some candles that are far away or partly hidden at confidence 0.5. Set the app threshold to about **0.45**.

## Install

1. Package Generator (Windows), data source **YOLO**, **Dataset Folder** `candle_data`, **ONNX** `best.onnx`. Check: 320 input, 2 classes. **App Name** `Candle-Detection-5`.
2. Copy the ZIP to `Huskylens/storage/installation_package`, install, open the app, set the threshold to about 0.45.
3. Over the XBee, `ids` should show LIT / unlit correctly.
