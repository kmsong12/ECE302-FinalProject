# Candle detector v4 (lit / unlit) for HUSKYLENS 2

YOLOv8n, 320 x 320 input, two classes: `lit` (0) and `unlit` (1). The robot reads the class name from each box, so no IDs need to be learned on the camera.

## What changed from v3

v3 relied heavily on the warm color of a lit candle. With a blue tint like the camera's bench image it missed almost every candle. v4 was fine-tuned from v3 on the same tealight and votive data plus a color-shifted copy of every training image (cooler white balance, brighter and darker), so it has to recognize the flame itself.

| Held-out frames (118 lit, 172 unlit) | v3 lit found | v3 unlit found | v4 lit found | v4 unlit found |
|---|---|---|---|---|
| Normal color | 117 | 159 | 117 | 157 |
| Blue tint | 4 | 6 | 115 | 144 |

Real lit candles score 0.78 to 0.88 (10th percentile to median). Most wrong "lit" boxes score lower, so set the app's confidence threshold to about **0.6**.

## Files

- `best.onnx`: for the Package Generator (opset 12, static 320 input).
- `best.pt`: PyTorch weights for retraining.
- `candle_data/`: the dataset (the Package Generator needs this folder).

## Make the install package (Windows PC)

1. Run `HUSKYLENS2_Package_Generator.exe`, data source **YOLO**.
2. **Dataset Folder** → `candle_data`. **ONNX Model** → `best.onnx`. Check: input 320, 2 classes.
3. **App Name** → `Candle-Detection-4`, then **Start**.
4. Copy the ZIP to `Huskylens/storage/installation_package`, then **Model Installation → Local Installation**, open the app, and set the threshold to about 0.6.
