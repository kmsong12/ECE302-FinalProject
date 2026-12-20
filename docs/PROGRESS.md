# Development log

Sean Kim and Joshua Song, ECE 302 Group 305, December 2026

This log records what we built, tested and changed each day, in order.

### December 11: power system
- Planned the two-battery power system: a 7.2 V pack for the three wheel drivers and a 9.6 V pack for the PSoC and the regulator board, with one common ground at the terminal block (`docs/power_system_build_guide.md`).
- Checked the switched terminal circuits for continuity and brought up the motor branch on the bench supply at 7.4 V.

### December 12: candle detector, chassis and regulator board
- Recorded eight videos of tealights, six from general angles and two under the demo lighting on the glossy floor.
- Trained a single-class YOLOv8n detector at 320 × 320 in three rounds. Round 3 added glare-only frames as negatives, which removed every glare false positive on the held-out demo-floor frames. Real candles were detected at about 0.75 to 0.9 confidence (`docs/candle_detection_methodology.md`).
- Exported the model to ONNX and packaged it with DFRobot's Package Generator (confidence threshold 0.6, NMS 0.2). Installation failed on camera firmware 1.2.2 and succeeded after updating to 1.4.2.
- Laser cut both acrylic decks and built the mast that holds the HUSKYLENS 2, fan and AMG8833.
- Tested the dual LM7805 regulator board at 9.6 V input. Both outputs read close to 5 V.

### December 13: votive candles and speaker
- Switched from tealights to white votives in clear glass cups. Recorded five videos (IMG_5254 to IMG_5258), labeled 255 frames, kept 162 after review, and fine-tuned for 30 epochs on the old and new data together (417 training and 59 validation images).
- Added a DFPlayer Pro with a 2-wire speaker and recorded 39 voice clips (`audio/`).
- Wired the AMG8833 to the shared I²C bus.

### December 14: firmware and bring-up
- Fixed the pin assignments: fan on P5[0], speaker UART on P4[0]/P4[1], XBee on P6[0]/P6[6], SW2 on P6[1].
- Wrote the firmware as one `main.c` with XBee commands, SW2 arm and disarm, an `x` kill switch, integer CSV telemetry, and a state machine with three modes (align, approach, mission).
- Wheel layout: M1 at the front under the fan, M2 to its left, M3 to its right. The wheel commands are m1 = vy + rot, m2 = −0.866 vx − 0.5 vy + rot, m3 = 0.866 vx − 0.5 vy + rot. All three motor signs were reversed after the first spin test turned the wrong way.
- The camera answered at 0x50 once its protocol was set to I²C. With the camera on the shared bus, every AMG8833 frame was corrupted. With the camera unplugged, the frames were clean.
- Moved the camera to a second I²C master, `I2C_CAM`, on P4[3]/P4[5]. The firmware also reads the thermal array in 16-byte pieces and rejects frames with pixels outside 0 to 300 °C.
- Trained the first two-class model (v3) with `lit` and `unlit` labels.

### December 15: demo day
- Replaced the time-of-flight distance measurement with the bottom edge of the camera box, which gave a more consistent stopping point.
- Trained model v5 on glass votives only, with the demo-room frames weighted three times. On held-out demo-room frames it found 7 of 7 lit and 7 of 7 unlit candles with no wrong classes (`candle_model/README.md`).
- Added a slow search spin, a short watch period before committing to a candle, an edge band that ignores boxes near the image border, and a lock that keeps the robot on one candle at a time.
- Added a watchdog that restarts the PSoC if the main loop stops responding, and removed the unused LCD code.
- Ran the autonomous demonstration and the final presentation.

### December 18: thermal response
- Recorded five bench tests of the AMG8833 reading after the fan extinguished a candle. These led us to replace the contrast threshold with an absolute 50 °C threshold on the mean of the four hottest pixels.

### December 19: steering and approach
- Recorded mode 1 alignment runs with the candle to the left and to the right of the initial heading, and mode 2 approach runs with telemetry.
- Measured the stopping clearance with calipers (53.7 mm from the front wheel to the candle).

### December 20: final firmware
- Fixed the calibrated values in `main.c` (50 °C thermal threshold, 350 ms advance, 340 px center, 436 px stop row) and removed the calibration commands. The remaining XBee commands are the kill switch, motor and fan tests, the speaker test, mode selection and the PID gains (`firmware/BRINGUP.md`).
- Added the KiCad schematics in `hardware/kicad/`.
