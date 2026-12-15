# Omniwheel Candle Robot: progress log

Sean Kim and Josh Song, Bench 305, ECE 302 Fall 2026

## Where things are

| Part | Status | Files |
|---|---|---|
| Final report | Draft in Claude Doc, sections filled from milestone format | [Report doc](https://claude.ai/artifact/EJSV46DFkKhwnowUnoeNhQ) |
| Power system | Designed: battery to terminal block, 5 V regulator perf board, signal map. Everything runs at 5 V (sensor boards regulate to 3.3 V on board), so there is no 3.3 V rail | [Power guide doc](https://claude.ai/artifact/3EtvZgKj93CDhxwEDJuD7V) |
| Chassis decks | Cut: two 26 cm acrylic layers, bar holes at measured 55/130 mm spacing | `laser/Robot_Decks_Bench305.svg` |
| Sensor mast | Built: mechanical mast that angles the camera, fan, ToF, and IR sensors | |
| Motor drive | Test firmware for the 3 omniwheel drivers (INA/INB/PWM) | `firmware/main_drive_test.c` |
| Fan | Power wired through the Adafruit 5648 MOSFET board. Signal goes to P5[0] (FAN pin). Fan is weak, so a cone/nozzle is being considered | see power guide |
| HUSKYLENS 2 wiring | On the shared I2C bus with the ToF and IR (confirmed). Camera protocol must be set to I2C | |
| OLED display | Wired to I2C bus, not used by the firmware (kit LCD used instead) | |
| Candle detection (HUSKYLENS 2) | v2 (tealights + glass votives) packaged and installed on camera | `candle_model/`, `candle_model_v2/`, [Methodology doc](https://claude.ai/artifact/6zcv2L4iRtjvffVFm6ngbJ) |
| IR flame check (AMG8833) | Mounted on mast, wired to I2C bus, no firmware | |
| Distance (VL53L1CX) | Mounted on mast, wired to I2C bus, no firmware | |
| Speaker (DFPlayer Pro DFR0768) | Added for the "robot explains itself" requirement. UART_SPK TX P4[1] / RX P4[0], one speaker on R+/R-. 39 voice clips made | `firmware/candle_firmware_v4/audio/` |
| Full firmware | v4, Milestone-2 style: one main.c (~710 lines) + clips.h. XBee commands/telemetry, SW2 arm, x kill switch, modes 1 align / 2 approach / 3 mission. Compiled with ARM GCC against our generated PSoC headers (40 KB flash) and simulated end to end. Not yet run on hardware | `firmware/candle_firmware_v4/` |

## Log

### 2026-12-14: firmware v4 (Milestone 2 style) and final pins
- P3 is reserved on our board, so: FAN P5[0], UART_SPK RX P4[0] / TX P4[1]. XBee P6[0]/P6[6], SW2 P6[1], LCD P2.
- Rewrote main.c to match the Milestone 2 navigation code: calibrate block, XBee-tunable settings and commands (show, log, scan, say, motor, spin/fwd/side, fan, calfloor/caltarget/calx, gains), SW2 arm/disarm, 'x' kill switch, integer CSV telemetry, state machine in the main loop.
- Checked: compiles clean with ARM GCC against our project's generated headers and links (40 KB / 3.5 KB). Simulated full mission (lit, unlit, mode 1/2/3) and the XBee parser.
- TopDesign must be edited by hand in PSoC Creator (the .cysch is binary): add I2C, UART_SPK, UART, LCD, FAN, Button per the v4 README.

### 2026-12-14: firmware v3 (simplified)
- Rewrote the firmware lean: everything in main.c, sprintf + kit 16x2 LCD like the labs, camera on I2C only, mission kept to the essential steps.
- TopDesign adds: I2C, UART_SPK (P3[0]/P3[1]), UART (XBee P6[0]/P6[6]), LCD (P2), FAN (P3[2]), Button (P6[1]).

### 2026-12-13: firmware v1 (stages 1-12) and speaker
- Demo is Tue Dec 15, 1 PM. Guidelines want a stack of sub-demos, one new piece per step, a video of each, and audio/visual feedback of the robot's state.
- Added a DFPlayer Pro (DFR0768) with a 2-wire speaker. Generated 39 voice clips (01.mp3..39.mp3).
- Wrote staged firmware: 1 speaker, 2 I2C+OLED, 3 motors, 4 drive, 5 fan, 6 ToF, 7 IR, 8 camera, 9 search, 10 align (heading PID on camera x), 11 approach (distance PID on ToF, camera box fallback), 12 full mission.
- Mission: search -> align -> IR flame check -> approach to 6 in -> fan -> IR verify (retry up to 3) -> back away -> next candle.
- Needs from us: TopDesign components (I2C, UART_SPK, UART, FAN, Button), pin list, and the calibration numbers in the README table.

### 2026-12-13: v2 model on camera, sensors wired
- Packaged v2 (Candle-Detection-2) and installed it on the HUSKYLENS 2.
- Wired the AMG8833, VL53L1CX, and OLED to the shared SDA/SCL bus.
- Next: flash `firmware/i2c_scan_test.c` to confirm every address answers.

### 2026-12-13: retrained for new candles (v2)
- Ran out of tealights; new candles are white votives in clear glass cups. Recorded 5 videos (IMG_5254 to IMG_5258, unlit and lit).
- Kept one class and trained on old + new data together so the model detects both. Boxes cover the bright wax top, same as the tealights.
- Labeled 255 new frames (classical CV + v1 model boxes), reviewed each, kept 162. Fine-tuned v1 for 30 epochs: 417 train / 59 val.
- Held-out votive frames: nearly every candle found, misses mostly edge-cut or far clusters, no false positives. Old tealight test frames still 0.57 to 0.93; no-candle glare frames still clean.
- Output in `candle_model_v2/`. Next: Package Generator (app name Candle-Detection-2), install on camera.

### 2026-12-12: decks and mast
- Laser cut both acrylic decks.
- Built a mechanical mast that holds and angles the HUSKYLENS 2, fan, VL53L1CX, and AMG8833.

### 2026-12-12: model installed on camera
- Mac blocked the camera's USB connection after the accessory prompt timed out, so we used the Windows PC. On Windows the camera shows up as an MTP device (no Eject), and it needs a restart after copying to see new files.
- Local Installation failed with "Installation failed (1)" on firmware 1.2.2. Flashed 1.4.2 with K230BurningTool (WinUSB driver via Zadig, Button A held at power-up for update mode, Medium = EMMC). After that the model installed and works.
- Wrote up the full methodology, a report-ready summary, and interview talking points in the methodology doc.

### 2026-12-12: candle detector
- Recorded 8 videos of tealights (6 general angles, 2 under demo lighting on the glossy floor).
- Trained YOLOv8n at 320×320 in three rounds. Round 3 added glare-only frames as negatives, which removed every glare false positive on held-out demo-floor frames. Real candles detect at about 0.75 to 0.9 confidence.
- Exported `best.onnx` (onnx 1.19.1, dynamic=False) and ran it through DFRobot's Package Generator on Windows. Output: `candle_model/Candle-Detection-YOLOv8n-det-320.8d1f.zip` (default conf 0.6, NMS 0.2, class `candle`).
- Next: copy the package to the camera's `Huskylens/storage/installation_package`, install via Model Installation → Local Installation, and test under demo lighting.
- PSoC side: read it like any HUSKYLENS mode (GET_RESULT, then 0x1C block packets with x, y, w, h). Ignore boxes under about 15 px wide, and require 2 or 3 consecutive frames before driving at a target.

## Open to-dos
Hardware (next session):
- Check the 5 V rails under motor load, and add a bulk capacitor near the camera if it browns out.
- Set the HUSKYLENS protocol to I2C.
- Wire the DFPlayer Pro: VIN 5 V, GND, DFPlayer RX to P4[1], DFPlayer TX to P4[0], speaker to R+/R- (L+/L-, DACR/DACL, KEY, PLAY unconnected).
- Wire the fan MOSFET SIG to P5[0].
- `scan` over the XBee replaces `i2c_scan_test.c` (expects 0x29, 0x3C, 0x50, 0x69).
- Check the ToF beam actually hits the candle at the 6 in stop distance (the new glass votives are taller than tealights, which helps).
- Test candle blowout at 6 in with and without a nozzle, and check the nozzle is out of the camera and ToF fields of view.

Software (firmware v4 is written, these are bring-up steps):
- Add the TopDesign components from the v4 README, enable float printf, build.
- Copy the voice clips onto the DFPlayer Pro.
- Walk the 12 bring-up steps in the v4 README over the XBee; save a dated backup and a short video after each one passes.
- Calibrate over the XBee: calfloor, caltarget, calx, delta; measure MIN_DUTY and wheel angles/signs; ToF reading at 4/6/8/12/18 in.
- Tune the heading loop (mode 1) and distance loop (mode 2) with the XBee log.
- Record the full-mission video before demo day.
