> Note: this bring-up guide was written for firmware v4 before the camera moved to its own bus. The current pin list and TopDesign components (including `I2C_CAM` on P4[3]/P4[5]) are in the header comment of `firmware/PSoC/FinalProject.cydsn/main.c`.

# Candle robot firmware v4 (Bench 305)

This version is written like your Milestone 2 code. It is one flat `main.c` with:

- a hardware header,
- a CALIBRATE block,
- settings you can change over the XBee,
- SW2 to arm and disarm, and `x` as the kill switch,
- numbered sections in the main loop,
- one line of integer CSV telemetry per loop.

The voice clip list is also inside `main.c`, so it's the only file you need.

Why there's no `.cysch`: PSoC Creator saves the schematic (`TopDesign.cysch`) in a binary format that only its own editor can write, so I can't create it with the new parts placed. The steps below take about 10 minutes in the editor. Everything else was checked before you got it (see the end). No math library is needed: the wheel mixing uses fixed numbers.

## 1. TopDesign: add these to your current project

Keep everything that's already there: PWM_1..3, the clocks and the M1..M3 pins. Then place these components and give them **exactly these names**.

| Component (catalog) | Name | Settings |
|---|---|---|
| Communications → I2C | `I2C` | Mode **Master**, data rate **100 kbps**. Use Fixed Function if it places, otherwise UDB |
| Communications → UART | `UART_SPK` | Mode Full UART, **115200**, 8N1 (defaults otherwise) |
| Communications → UART | `UART` | XBee, **115200**. Copy it from your Milestone 2 project if you like |
| Display → Character LCD | `LCD` | defaults |
| Ports and Pins → Digital Output Pin | `FAN` | Drive mode Strong, **HW connection unchecked** |
| Ports and Pins → Digital Input Pin | `Button` | Drive mode **Resistive pull up**, HW connection unchecked. It is debounced in software, so a Debouncer is optional and unused |

## 2. Pins (`.cydwr` → Pins tab)

| Signal | Pin |
|---|---|
| `I2C` SDA / SCL | the two pins your sensor bus is already wired to |
| `UART_SPK` tx | **P4[1]** → DFPlayer RX |
| `UART_SPK` rx | **P4[0]** ← DFPlayer TX |
| `FAN` | **P5[0]** → MOSFET board SIG |
| `UART` tx / rx | P6[0] / P6[6] (XBee) |
| `Button` | P6[1] (SW2) |
| `LCD` | P2[6:0] |

## 3. Build settings and files

1. Replace `main.c` with this one. No other files are needed.
2. Go to **Project → Build Settings → ARM GCC → Linker → General** and set **Enable Float printf = True**. This is the same setting as Milestone 2, and `show` needs it.
3. Build, then program.

## 4. Before you power on

- **Camera:** set Protocol to **I2C** and open the Candle-Detection-2 app.
- **DFPlayer wiring:**
  - VIN to 5 V and GND to GND.
  - DFPlayer RX to P4[1], and DFPlayer TX to P4[0].
  - Speaker across R+ and R−. Never tie R− to ground.
- **Voice clips:** copy `audio/01.mp3`–`39.mp3` into the DFPlayer's top folder over USB.

## 5. Bring-up order (one new thing at a time; video each)

Do everything over the XBee in PuTTY at 115200, with the robot DISARMED.

| Step | Do | Pass when |
|---|---|---|
| 1 | Power on | The LCD shows `ToF+ IR+ Cam+` and the robot says "Hello! Candle robot is ready" |
| 2 | `scan` | The log lists 29, 3C, 50 and 69 |
| 3 | `say 21`, `vol 20` | The voice is clear and loud enough |
| 4 | `motor 1`, `motor 2`, `motor 3` (on a stand) | Each motor runs forward, then back |
| 5 | `spin`, `fwd`, `side` (on the floor) | Spin is counter-clockwise, and forward heads toward the camera. Otherwise fix `M_SIGN`, and the `M_FWD` / `M_SIDE` numbers from the table in CALIBRATE |
| 6 | `fan` | The fan runs for 2 s |
| 7 | `log`, then move a candle around | The `x`, `w`, `tof` and `flame` columns change the way you'd expect |
| 8 | Calibrate | No candle in front: `calfloor`. Candle 6 in from the front wheel: `caltarget`. Candle right in front of the fan: `calx` |
| 9 | Set `delta` | From the log, take `ir_max − ir_avg` for a lit candle and for an unlit one, and set `delta` between them |
| 10 | `mode 1`, then SW2 | It finds a candle and keeps it centered as you move it (heading loop). Tune `ykp` / `ykd` |
| 11 | `mode 2`, then SW2 | It drives in and holds at the target (distance loop). Tune `dkp` / `dki` / `dkd` |
| 12 | `mode 3`, then SW2 | The full mission, with narration |

Settings changed over the XBee are lost at power-off. When you're happy with a value, copy it into the `float ... =` lines at the top of `main.c`.

If anything goes wrong, type `x` or press SW2 to stop it.

## What was checked before you got this

- **Compile:** with the real ARM GCC against your project's generated PSoC headers (cytypes, CyLib, PWM and pin APIs), with no errors or warnings. The full image links at 36 KB of flash and 3.5 KB of RAM.
- **Simulated mission:** the actual `main.c` ran in a simulated room with fake camera, ToF and IR sensors.
  - Lit candles at three different positions: found, aligned, flame seen, approached (ToF settled at 232 for a target of 230), blown out, confirmed out, moved on.
  - Unlit candle: "already out", turned away.
  - Mode 2: held at the target. Mode 1: tracked the candle.
  - XBee commands, range checks and the kill switch all behaved.
- **Not tested:** the stubs for the new parts (I2C, UART_SPK, LCD) were written from PSoC Creator's standard function names. If your PSoC Creator version names something differently, the build will point to that line, so send me the error.
