# Candle detector v3 (lit / unlit) for HUSKYLENS 2

YOLOv8n, 320 x 320 input, two classes:

| Class | Name | HUSKYLENS ID (expected) |
|---|---|---|
| 0 | `lit` | 1 |
| 1 | `unlit` | 2 |

The firmware assumes these IDs (`CAM_ID_LIT 1`, `CAM_ID_UNLIT 2` in main.c). After installing, type `ids` over the XBee with a lit and an unlit candle in view to confirm them.

## Files

- `best.onnx`: the model for the Package Generator (opset 12, static 320 input).
- `best.pt`: PyTorch weights, for retraining.
- `candle_data/`: the training set in YOLO format (651 train / 102 val images). The Package Generator needs this folder too.

## Make the install package (Windows PC)

1. Run `HUSKYLENS2_Package_Generator.exe`, data source **YOLO**.
2. For **Dataset Folder**, select `candle_model/candle_data`. Check that this folder directly contains `data.yaml`, `images/`, and `labels/`. For **ONNX Model**, select `candle_model/best.onnx`.
3. Check the auto-detected settings: input size 320, **2 classes**.
4. **App Name** → `Candle-Detection-3`, then **Start**.
5. Copy the ZIP to `Huskylens/storage/installation_package` on the camera, then **Model Installation → Local Installation**, and open the new app.

## How it was made

- Started from the v2 single-class model (tealights and glass votives).
- Relabeled every old box as lit or unlit. Lit candles have a visible flame and a warm glow in the wax, unlit ones have a dark wick and neutral white wax. A color rule sorted the clear cases and every uncertain box was checked by eye. Blurry boxes that could not be judged were dropped with their frame.
- Added 279 frames from IMG_3538 to IMG_3541 (groups of 1 to 3 votives, lit and unlit, demo floor): 559 lit and 441 unlit boxes.
- Fine-tuned for 27 epochs with hue augmentation turned down, so the warm color of a lit candle is not trained away.

## Results (held-out frames, last 15% of each new video plus the old validation set)

- mAP50 0.98 (lit 0.996, unlit 0.97).
- At confidence 0.5: 117 of 118 lit candles found, none called unlit. 159 of 172 unlit found, 2 called lit, 11 missed (mostly small, far candles).
