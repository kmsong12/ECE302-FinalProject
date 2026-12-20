# Candle detector methodology

Sean Kim and Joshua Song, ECE 302 Group 305, December 2026

## Overview

We trained a custom YOLOv8n object detector that finds tealight candles and runs directly on the HUSKYLENS 2, so the PSoC receives a bounding box for each candle over the dedicated I²C camera bus. The final model detected real candles at 0.75 to 0.9 confidence on held-out frames from the demo floor and produced no false positives on glare.

The HUSKYLENS 2 comes with built-in modes like object recognition and color recognition, but none of them reliably picked out a small, mostly white tealight on a speckled, glossy lab floor. A custom detector lets the camera itself do the vision work, which keeps the PSoC free for motor control and the AMG8833. The camera only accepts YOLOv8n or YOLO11n models at a 224, 320, or 640 pixel input, so we chose YOLOv8n at 320 × 320 as a balance between detection range and frame rate.

The whole process came down to six stages: recording video, extracting frames, labeling them, training in rounds, exporting to ONNX, and packaging the model for the camera.

The training and evaluation steps were repeated twice. After each round, failures on the held-out frames decided what data went into the next round.

## Data collection

We built the dataset from eight phone videos instead of photographing candles one at a time. Video is much faster to collect, and walking around the candles naturally covers many distances, angles, and backgrounds.

| Video | What it shows | Role in dataset |
| --- | --- | --- |
| IMG\_5237 to IMG\_5239 | Tealights from many angles, portrait orientation, about 20 cm to 3 m away | Candle positives |
| IMG\_5240 to IMG\_5242 | Same idea, landscape orientation, cluttered lab background | Candle positives |
| IMG\_5243 | Several tealights on the glossy demo floor under demo lighting | Positives with glare in frame |
| IMG\_5244 | The demo floor with no candles, including glare stripes, cables, and chair legs | Hard negatives |

We extracted frames with ffmpeg at 10 fps and scaled them so the long side was 640 pixels. Because neighboring frames are nearly identical, we only labeled frames sampled at 1 to 4 fps. We also held back a separate set of 23 frames from the two demo-lighting videos, offset in time from every training frame, to test the model on images it had never seen.

## Labeling

We labeled the data in two passes so that no box had to be drawn by hand, and every frame was checked by eye before it was used for training.

1. **Classical computer vision seed labels.** A tealight is a bright, roughly round blob that stands out from the floor. We converted each frame to the LAB color space, subtracted a heavily blurred median background from the lightness channel, thresholded the difference, and cleaned it up with morphology. Contours were kept only if they were large enough, solid, not too elongated, and smaller than about half the frame. Each surviving contour became a box padded by 12%. This produced candidate labels for 230 frames.
2. **Human review.** We laid the labeled frames out on contact sheets and checked each one. The classical detector often boxed bags, shoes, the lighter, or glare and sometimes missed small or edge candles, so we dropped 53 of the 230 frames instead of training on wrong labels. The remaining 177 frames became the first dataset, split 82% train and 18% validation with a fixed seed.
3. **Pseudo-labeling with the model.** After the first round of training, we ran the model on the frames the classical method had failed on and on the new demo-floor frames. The model handled glare and reflections far better than the threshold method, so its predictions became the labels for those frames, again only after reviewing each one. Frames with any missed or extra box were left out.

All frames from the no-candle video were labeled empty. YOLO treats an image with an empty label file as pure background, which teaches the model that glare and cables are not candles.

## Training

We trained in three rounds, each starting from the previous round's best weights, and each round fixed the main weakness of the one before it. All training used Ultralytics YOLOv8 at an input size of 320, the default augmentations, and a 2-core CPU, so each round finished in 10 to 20 minutes.

| Round | Starting weights | Training data added | Train / val images | Epochs | Val mAP50 | Val mAP50-95 |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | COCO-pretrained yolov8n.pt | 177 reviewed classical-labeled frames | 146 / 31 | 60 | 1.00 | 0.902 |
| 2 | Round 1 best | 70 reviewed pseudo-labeled frames, including the demo floor and empty no-candle frames | 212 / 35 | 16 (early stop) | 1.00 | 0.878 |
| 3 | Round 2 best | 35 more demo-floor frames with candles and 32 more no-candle glare frames, learning rate 0.002 | 279 / 35 | 20 | 1.00 | 0.879 |

The final dataset has 314 images with 584 candle boxes, and 63 of those images are empty negatives.

The validation scores were already near perfect after round 1, so they could not tell us which model was better. The validation set mostly contained the same kinds of scenes as training. We therefore judged each round on the held-out demo-floor frames described below. Round 2 made the model work on the glossy floor, but it still boxed bright glare stripes at up to 0.79 confidence, as high as some real candles. That meant a confidence threshold alone could not separate them, so round 3 added more glare-only frames as explicit negatives.

### Round 4: adding a second candle type

When we ran out of tealights, we switched to white votive candles in clear glass cups and retrained so the model detects both kinds under the same `candle` class. We recorded five more videos of the votives on the lab floor, lit and unlit, and labeled 255 frames by combining the classical detector's boxes with the round 3 model's boxes. After reviewing each frame, we kept 162. We kept the same labeling convention as before, with each box covering the bright wax top of the candle, so the two candle types stay consistent. We then fine-tuned the round 3 model for 30 epochs on the old and new data together, with 417 training and 59 validation images.

On 127 held-out votive frames, the round 4 model found nearly every candle. Its misses were mostly candles cut off at the frame edge or far-away tight clusters, and we saw no false positives. On the original held-out tealight frames, it still detected the candles at 0.57 to 0.93 confidence and produced no detections on the no-candle glare frames. Training on both sets together, rather than only the new candles, is what preserved performance on the tealights.

## Evaluation on held-out frames

On 23 held-out frames from the two demo-lighting videos, the round 3 model removed every false positive the round 2 model made, while real candles kept the same confidence.

| Test frames (confidence ≥ 0.4) | Round 2 | Round 3 |
| --- | --- | --- |
| Glare or floor false positives, 15 frames with candles | 6 | 0 |
| False positives on 8 no-candle frames | 3 | 0 |
| Confidence on real candles | mostly 0.75 to 0.92, far candles about 0.5 | mostly 0.75 to 0.91, far candles about 0.5 to 0.65 |
| Highest false positive confidence | 0.79 | none |

The main remaining behavior is a thin box at the very edge of the image when a candle is only partly in frame. We did not count these as errors, and the robot firmware ignores boxes within 60 px of the left and right image edges. Based on these results, we set the camera's confidence threshold to 0.6, which is also the Package Generator's default. At that threshold the farthest candles, around 3 m away, can drop out, but they reappear as the robot searches and gets closer.

These test frames came from the same two videos as some training frames, at different moments, so they are not fully independent of the training data. The later two-class lit/unlit models and their held-out results are described in `candle_model/README.md`.

## Export and deployment

The trained model reaches the camera in three steps: ONNX export, conversion to the camera's format with DFRobot's tool, and installation on the device.

1. **ONNX export.** We exported the best weights with `yolo export format=onnx imgsz=320 dynamic=False`. The input size has to be fixed, and the ONNX library version has to be between 1.12.0 and 1.19.1 (we used 1.19.1), or DFRobot's tool rejects the file. We checked the exported model in ONNX Runtime and confirmed it gave the same detections as the PyTorch weights.
2. **Packaging.** DFRobot's HUSKYLENS2 Package Generator, which runs only on Windows with .NET 7, takes the ONNX file and the dataset folder. It compiles the model into a `.kmodel` for the camera's Kendryte K230 chip and produces an install ZIP. Our package set a confidence threshold of 0.6 and an NMS threshold of 0.2.
3. **Installation.** We copied the ZIP into `Huskylens/storage/installation_package` over USB and installed it from Model Installation → Local Installation on the camera.

We ran into three problems during deployment, all of which turned out to be setup issues rather than problems with the model.

| Problem | Cause | Fix |
| --- | --- | --- |
| Camera drive did not appear on the Mac | macOS blocked the new USB accessory after its "allow" prompt timed out | Replugged and clicked Allow, then switched to the Windows PC |
| No Eject option on Windows | The camera connects as a media (MTP) device, like a phone, not as a USB stick | Closed File Explorer, unplugged, and restarted the camera so it rescanned its storage |
| "Installation failed (1)" | The camera was on firmware 1.2.2, too old for packages from the current generator (latest was 1.4.2) | Flashed 1.4.2 with DFRobot's K230 burning tool after installing the WinUSB driver with Zadig, then reinstalled the package |

After the firmware update, the model installed and ran on the camera. The PSoC reads it the same way as any built-in mode. It sends a GET\_RESULT request, and the camera answers with one block packet per candle containing the box center, width, and height.
