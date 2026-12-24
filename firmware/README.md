# Firmware and bring-up

Sean Kim and Joshua Song, ECE 302 Group 305, December 2026

The robot firmware is a single `main.c` in the PSoC Creator project `firmware/PSoC/`. It contains the hardware configuration, the fixed calibration values, the voice clip table, the XBee command parser, and the mission state machine.

To build it, open `PSoC/Ece302_FinalProject.cywrk` in PSoC Creator, then build and program the CY8C5868AXI-LP035 (PSoC 5LP) board. The top-level schematic with every component is `PSoC/FinalProject.cydsn/TopDesign/TopDesign.cysch`, and the pin assignments are in `FinalProject.cydwr`.

## PSoC Creator components

| Component | Name | Settings |
|---|---|---|
| PWM (×3) | `PWM_1`, `PWM_2`, `PWM_3` | 16-bit, 1 MHz clock, period 999 |
| Digital outputs | `M1_INA` … `M3_INB` | Direction pins for the three wheel drivers |
| I2C master | `I2C` | AMG8833 thermal array, 100 kbps |
| I2C master | `I2C_CAM` | HUSKYLENS 2 camera on its own bus |
| UART | `UART` | XBee, 115200 baud |
| UART | `UART_SPK` | DFPlayer Pro, 115200 baud |
| Digital output | `fan` | Fan MOSFET board signal |
| Digital input | `Button` | SW2, resistive pull-up, debounced in software (250 ms) |

## Pins

| Signal | Pin |
|---|---|
| `I2C` SDA / SCL | P1[6] / P1[7] |
| `I2C_CAM` SDA / SCL | P4[3] / P4[5] |
| `UART_SPK` TX / RX | P4[0] / P4[1] |
| `UART` TX / RX | P6[0] / P6[6] |
| `fan` | P5[0] |
| `Button` (SW2) | P6[1] |
| Wheel drivers | See Figure 3c and Figure A2 of the final report |

## Fixed settings

The final firmware has no calibration commands. The values below were measured during testing and are fixed in `main.c`.

| Setting | Value |
|---|---|
| Camera x of a candle straight ahead of the fan | 340 px |
| Box-bottom row at the stop line | 436 px |
| Straight advance after the stop line | 350 ms |
| Thermal threshold (mean of the four hottest pixels) | 50 °C |
| Search turn / pause | 300 ms / 200 ms |
| PWM compare range | 180 to 900 (of 999) |
| Image edge band ignored | 60 px |

## XBee commands

Commands run while the robot is disarmed, except `show`. Typing `x` at the start of a line stops the robot at any time, and SW2 arms or disarms it.

| Command | Action |
|---|---|
| `show` | Print the PID gains, mode, and sensor status |
| `mode 1` / `mode 2` / `mode 3` | Align only, align and approach, full mission |
| `ykp`, `ykd` | Heading PD gains |
| `dkp`, `dki`, `dkd` | Approach PID gains |
| `motor 1` … `motor 3` | Run one wheel forward then backward |
| `spin`, `fwd`, `side` | 1.2 s drive tests |
| `fan` | Run the fan for 4 s |
| `say <n>` | Play voice clip n |

## Telemetry

While armed, the firmware prints one CSV line per loop:

`t_ms,state,n,x,bot,err,ir_max,ir_avg,flame,vx,w_cmd`

`x` is the horizontal center of the tracked candle and `bot` is the bottom row of its box, which increases as the robot gets closer. `ir_max` and `ir_avg` are in tenths of a degree Celsius. A row with `-1,-1,-1` in columns 7 to 9 has no fresh thermal reading.

## Bring-up order

We added one subsystem at a time and recorded a video of each step.

| Step | Test | Result checked |
|---|---|---|
| 1 | Power on from the bench supply | Ready announcement and DISARMED status on the terminal |
| 2 | I²C scan | Thermal array at 0x69, camera at 0x50 |
| 3 | `motor 1` to `motor 3` on a stand | Each wheel turned forward and backward |
| 4 | `spin`, `fwd`, `side` on the floor | Correct direction for each motion (all three motor signs were reversed) |
| 5 | `fan` | 4 s fan pulse |
| 6 | Telemetry with a candle in view | `x`, `bot` and the thermal columns followed the candle |
| 7 | Mode 1 | The robot centered a lit candle; heading gains tuned |
| 8 | Mode 2 | The robot approached and held at the stop line; approach gains tuned |
| 9 | Mode 3 | Full mission with narration |

A watchdog resets the PSoC if the main loop stops responding for about 2 to 3 seconds. The PID gains, mode and armed state are kept through the reset, and an armed robot resumes searching.
