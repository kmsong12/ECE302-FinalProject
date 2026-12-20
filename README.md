# Omniwheel Candle Robot (ECE 302 Final Project)

Sean Kim and Joshua Song, Group 305, Fall 2026.

A three-omniwheel robot on a PSoC 5LP that searches for lit candles with a HUSKYLENS 2 running our own YOLOv8n model, approaches one candle at a time using the bottom edge of the camera's bounding box, blows it out with a fan, and verifies the result with the camera and an AMG8833 thermal array. A DFPlayer Pro speaker announces each step.

## Layout

| Folder | Contents |
|---|---|
| `firmware/PSoC/` | PSoC Creator project with the final firmware (`main.c`) |
| `firmware/BRINGUP.md` | Components, pins, fixed settings, XBee commands, telemetry format and bring-up order |
| `hardware/kicad/` | KiCad schematics: regulator board, I²C buses, battery switches and power distribution |
| `hardware/laser/` | Laser-cut acrylic deck design |
| `candle_model/` | Lit/unlit detector (v5): weights, ONNX export and labeled dataset |
| `audio/` | Voice clips `01.mp3` to `39.mp3` for the DFPlayer Pro, listed in `CLIP_LIST.txt` |
| `docs/` | Development log, candle detector methodology, power system build guide and the project proposal |
