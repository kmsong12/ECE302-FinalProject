# Candle detector v5 (HUSKYLENS 2)

YOLOv8n, 320 × 320, two classes: `lit` (0) and `unlit` (1). The model was trained on glass votives only, using the earlier votive videos plus IMG_5266 and IMG_5267 (demo room, candles on white boxes). Every lit and unlit label was checked by hand, and the demo-room frames were weighted three times. Color was kept as a cue because the demo lighting was fixed.

## Held-out demo-room frames (7 lit and 7 unlit candles, confidence 0.4)

| Model | Lit found | Unlit found | Wrong class |
|---|---|---|---|
| v3 | 4 | 0 | 0 |
| v4 | 6 | 4 | 1 |
| **v5** | **7** | **7** | **0** |

The held-out set is small (8 frames). At confidence 0.5, v5 still missed some candles that were far away or partly hidden. The deployed camera confidence threshold was 0.60, so the table above, evaluated at 0.40, does not establish the detection rate at the operating setting.

## Files

- `best.pt`: trained weights.
- `best.onnx`: exported model with a fixed 320 × 320 input, used to build the camera package.
- `candle_data/`: the labeled dataset in YOLO format, with 473 training and 75 validation images. The training set has 451 `lit` and 475 `unlit` boxes, and the validation set has 71 `lit` and 84 `unlit` boxes.

## Deployment

The ONNX model and the dataset folder were packaged with DFRobot's HUSKYLENS2 Package Generator (data source YOLO, app name `Candle-Detection-5`). The package was installed on the camera from Model Installation → Local Installation, with the confidence threshold set to 0.60.

## Retraining

To fine-tune from these weights with [Ultralytics](https://docs.ultralytics.com/), run this from this folder:

```
pip install ultralytics
yolo train data=candle_data/data.yaml model=best.pt imgsz=320
yolo export model=runs/detect/train/weights/best.pt format=onnx imgsz=320 dynamic=False
```

The camera needs a fixed 320 × 320 input, and DFRobot's Package Generator only accepts ONNX files made with `onnx` versions 1.12.0 to 1.19.1. The full process, including how the dataset was built and the problems we hit installing the model, is in [`docs/candle_detection_methodology.md`](../docs/candle_detection_methodology.md).
