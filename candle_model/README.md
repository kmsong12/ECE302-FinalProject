# Candle detector v2 (tealights + glass votives)

Same single class `candle`, retrained on the old tealight footage plus five new videos of the glass votive candles (IMG_5254 to IMG_5258, lit and unlit). Boxes cover the bright wax top of each candle, the same convention as the tealights.

- Model: YOLOv8n, 320 x 320, fine-tuned from v1 for 30 epochs.
- Dataset: 417 train / 59 val images (162 new votive frames reviewed and added).
- Held-out results: votives found in nearly every frame, misses were mostly candles cut off at the frame edge or far-away tight clusters. Old tealight test frames still detected at 0.57 to 0.93. No false positives on the no-candle glare frames.

## Package and install (Windows)
1. Run HUSKYLENS2_Package_Generator.exe. Select `best.onnx` and this `candle_data` folder. App name: `Candle-Detection-2`.
2. On the camera, uninstall the old Candle-Detection app if you want only one (Model Installation menu), or keep both and compare.
3. Copy the generated ZIP unchanged into `Huskylens\storage\installation_package`, unplug, restart the camera.
4. Model Installation -> Local Installation.
