# Omniwheel Candle Robot (ECE 302 Final Project)

Sean Kim and Josh Song, Bench 305, Fall 2026.

A three-omniwheel robot on a PSoC 5LP that finds a lit candle with a HUSKYLENS 2 running our own YOLOv8n model, confirms the flame with an AMG8833 IR array, drives to about 6 in using a VL53L1X time-of-flight sensor and a PID loop, blows the candle out with a fan, and checks that the flame is out. A DFPlayer Pro speaker narrates each step.

## Layout

| Folder | What is in it |
|---|---|
| `firmware/PSoC/` | Current PSoC Creator project. `main.c` is the robot firmware (XBee commands, modes 1 align / 2 approach / 3 mission). |
| `firmware/BRINGUP.md` | XBee command list and the step-by-step bring-up and calibration order. |
| `firmware/Archive-PSoC/` | Earlier PSoC project. |
| `controller/` | Python keyboard controller over the XBee serial link. |
| `candle_model/` | Candle detector: `best.onnx` (deployed to the HUSKYLENS 2), `best.pt`, and the labeled dataset (`candle_data/`, YOLO format). |
| `audio/` | Voice clips `01.mp3` to `39.mp3` for the DFPlayer Pro (copy to the top folder of its storage). `CLIP_LIST.txt` lists what each one says. |
| `hardware/laser/` | Laser-cut acrylic deck design. |
| `docs/` | Progress log, candle detector methodology, power system build guide, and the proposal and report drafts. |
