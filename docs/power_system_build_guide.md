# Candle Robot Power System Build Guide

Sean Kim and Joshua Song, ECE 302 Group 305, December 11, 2026

This guide records the planned power wiring and the bench tests used to bring it up. Several details changed during the build: the regulator board was built with two LM7805 regulators and one power LED, the OLED was never installed, and the camera communicates over its own I²C bus rather than a UART. The as-built circuits are in `hardware/kicad/` and in Figures 2, 3a, 7, A1 and A2 of the final report.

## How the power system works

The robot keeps the car's two-battery setup from Section 3.2 of the course notes. The 7.2 V pack powers only the three wheel motors. The 9.6 V pack powers the PSoC and the regulator board, which makes two clean 5 V rails for the camera, sensors, display, and fan. The two packs share one common ground and nothing else.

There are two reasons for the split. First, the motors draw amperes and spike when they start, and a spike on the sensor supply resets the camera or corrupts I2C reads. Second, an LM7805 needs about 2 V of headroom to hold 5 V. A 7.2 V pack sags below 7 V when three motors start together, so a 5 V rail fed from it would brown out. The 9.6 V pack stays well above that.

Each pack has its own switch. The big SPST switch is the motor master switch: it connects the 7.2 V pack to the motor bus. The small DPDT switch is the electronics switch. One pole sends 9.6 V to the PSoC and the other sends 9.6 V to the regulator board. With the switch off, the two are isolated from each other, so the laptop's USB only powers the PSoC while it is being programmed.

The common ground is a metal shunt between circuits 4 and 3 on the terminal block. Every ground in the robot ends at that one spot. Motor grounds return to circuit 3 and electronics grounds return to circuit 4, so motor current never flows through a sensor's ground wire. The PSoC still sees the same 0 V as the motor drivers, which it needs so its INA, INB, and PWM signals mean the right thing.


## Main terminal block

This is the six-circuit dual-row barrier block from Section 3.2.3, wired exactly as on the car. Each circuit is a top screw and a bottom screw joined by a metal strip, and neighboring circuits are isolated. If the block, switches, and Tamiya pigtails are still on the car, move the whole assembly to the acrylic as one piece instead of rewiring it.

| Circuit | Node | Top screw | Bottom screw |
| --- | --- | --- | --- |
| 6 | Switched 9.6 V | DPDT terminal A (blue) | Regulator board + (orange) |
| 5 | 9.6 V battery + | 9.6 V Tamiya red (thin pigtail) | DPDT B and E (green, purple) |
| 4 | Common ground | 9.6 V Tamiya black | PSoC − and regulator board − |
| 3 | Common ground | 7.2 V Tamiya black | Motor bus GND (16 AWG) |
| 2 | 7.2 V battery + | 7.2 V Tamiya red (thick 16 AWG pigtail) | Big switch wire |
| 1 | Switched 7.2 V | Big switch wire | Motor bus + (16 AWG) |

The metal shunt sits under the screws of circuits 4 and 3 on one row and joins them into the common ground. DPDT terminal D runs to the PSoC's 9 V snap red lead, and the snap's black lead runs to circuit 4.

### Wiring steps

1. Mount the block on the acrylic with the screws facing up and leave room around it for a screwdriver.
2. Slide the shunt under circuits 4 and 3 and tighten both screws. Check continuity from 4 to 3.
3. Land the thick 7.2 V Tamiya plug: red on 2, black on 3. Land the thin 9.6 V plug: red on 5, black on 4. Label both plugs with a marker.
4. Land the big switch's two wires on 2 and 1 (blue forks, 16 AWG).
5. Land the DPDT wires: A to 6, B and E to 5. Run D to the PSoC snap red lead, and circuit 4 to the snap black lead.
6. Leave circuits 1, 3, 6, and the bottom of 4 open for now. The motor bus and regulator board land there later.

Use blue forks for anything 16 AWG and red forks for 22 to 18 AWG. Two forks stacked under one screw is fine. If a screw needs a third, move a wire to the other screw of the same circuit.

### Tests (bench supply first, 3 A limit)

1. **No power, continuity:** 4 to 3 beeps. 5 to 6 beeps only with the small switch on. 2 to 1 beeps only with the big switch on. No beep from any + circuit to ground.
2. **Bench supply on the Tamiya sockets** (7.2 V and 9.6 V, 3 A limit): with both switches off, circuits 1 and 6 read 0 V to ground. Flip the big switch and circuit 1 reads 7.2 V. Flip the small switch and circuit 6 reads 9.6 V, and the PSoC powers up.
3. If the supply drops into constant-current mode at any point, there is a short. Turn it off and find it before going further.

The batteries only go on after both tests pass. A battery has no current limit, so it will find any short.

## Motor bus block

The three motor driver boards get their own small barrier block. Circuits 1 and 3 on the main block already hold two wires each, so landing three more drivers there would mean three or four forks under one screw. Instead, one 16 AWG pair runs from main circuits 1 and 3 to a four-circuit block, and jumper strips turn it into a + bus and a ground bus.

| Circuit | Node | Top screw | Bottom screw |
| --- | --- | --- | --- |
| A | Switched 7.2 V | Motor 1 driver VIN + | Motor 2 driver VIN + |
| B | Switched 7.2 V | Motor 3 driver VIN + | Feed from main circuit 1, motor LED + |
| C | Motor ground | Motor 1 driver GND | Motor 2 driver GND, motor LED − |
| D | Motor ground | Motor 3 driver GND | Feed from main circuit 3 |

Jumper A to B and C to D with metal shunts or short 16 AWG wires. Never jumper B to C, which would short the battery.

The motor power LED goes from B (through a 1 kΩ resistor) to C. It draws (7.2 − 2) / 1000 ≈ 5 mA and lights whenever the big switch powers the motors. Solder the resistor in series with the LED's long leg, slip heat shrink over both joints, and crimp a red fork on each end.

### Wiring steps

1. Mount the block near the middle of the three drivers so each driver wire is short.
2. Fit the A to B and C to D jumpers.
3. Run a 16 AWG twisted pair: red from main circuit 1 to motor bus B, black from main circuit 3 to motor bus D.
4. Land each driver's power input on the bus with 16 AWG and blue forks, + on A or B and GND on C or D.
5. Add the LED and resistor across B and C.
6. Leave the motor output wires on the driver boards as they are now. They don't touch this block.

### Test

With the bench supply at 7.2 V and a 3 A limit, the motor LED lights only when the big switch is on, and each driver's VIN reads 7.2 V. Then run the Bundle01 sweep or the drive test from the bench supply before ever using the battery. Three motors starting together may hit the 3 A limit. If the voltage drops at startup, that is the limit working, not a fault, and the next step is the battery.

## Regulator board

The regulator board turns the switched 9.6 V into two 5 V rails, and it also doubles as the sensor hub: it carries the 5 V, GND, SDA, and SCL header rows that every sensor plugs into. That means the sensors don't need boards of their own. The PSoC is not powered from this board. It keeps its own 9.6 V feed from DPDT terminal D through the 9 V snap, because the dev board has its own regulator.

The PSoC project runs all I/O at 5 V (VDDIO0 to VDDIO3 = 5.0 V in the Bundle01 design-wide resources). Every part here is fine at 5 V: the Adafruit AMG8833 boards have their own regulators and level shifting, and the HUSKYLENS and OLED take 3.3 to 5 V. No 3.3 V regulator is needed.

### Rails and loads

| Rail | Regulator | Loads | Current (approx.) | Regulator heat |
| --- | --- | --- | --- | --- |
| 5 V-A (quiet) | LM7805 U1 | HUSKYLENS, AMG8833, OLED | about 280 mA (camera about 230 mA) | (9.6 − 5) × 0.28 ≈ 1.3 W, heat sink needed |
| 5 V-B (fan) | LM7805 U2 | Fan through the Adafruit 5648 MOSFET board | 200 mA | (9.6 − 5) × 0.2 ≈ 0.9 W, heat sink recommended |

The fan gets its own regulator so its switching doesn't dip the camera's supply.

### Parts

| Ref | Part | Purpose |
| --- | --- | --- |
| J1 | 2-position green screw terminal | 9.6 V in from main circuit 6, GND from main circuit 4 |
| U1, U2 | LM7805 (TO-220) with heat sinks and thermal paste | 5 V-A and 5 V-B |
| C1, C3 | 0.33 µF ceramic | Regulator inputs, as in the datasheet circuit |
| C2, C4 | 0.1 µF ceramic | Regulator outputs |
| C5, C6 | 100 µF electrolytic, 16 V or higher | Bulk on each 5 V output, for camera and fan start-up surges. Watch the polarity stripe. |
| D1, D2 | LED + 470 Ω | 5 V-A and 5 V-B power indicators, about 6 mA each |
| D3 | LED + 1.5 kΩ | 9.6 V input indicator, (9.6 − 2) / 1500 ≈ 5 mA |
| J2 | Male header strips: 5 V-A row, GND row, SDA row, SCL row (6 pins each) | Sensor hub |
| J3 | 2-pin male header (0.1 in) | 5 V-B and GND to the fan MOSFET board |

### Circuit

1. J1 + goes to the IN pins of both U1 and U2. J1 − goes to a ground bus that runs along the board.
2. LM7805 pins, looking at the printed face with the legs down, are IN, GND, OUT from left to right. GND (middle) goes to the ground bus.
3. C1 from U1 IN to ground and C2 from U1 OUT to ground, both right at the regulator legs. Same for C3 and C4 on U2.
4. C5 across 5 V-A and ground, C6 across 5 V-B and ground.
5. U1 OUT feeds the 5 V-A header row. U2 OUT feeds J3 +.
6. D1 with 470 Ω from 5 V-A to ground, D2 with 470 Ω from 5 V-B to ground, D3 with 1.5 kΩ from J1 + to ground.
7. The SDA and SCL rows are just bused pins. Each row is one net with nothing else on it. The sensors' boards already have pull-ups.


### Layout

The board is the breadboard-style perf board with two full-length rails down the middle and short pre-joined strips on each side. The map assumes each strip is 3 holes running across the board and that the board has at least 27 strips per side. Count yours: if the strips are longer or shorter, the parts stay in the same strips but the hole positions change. Rows T1 to T3 are the strip holes on the regulator side, outer to inner. B1 to B3 are the other side, inner to outer.

The upper rail is GND and the lower rail is VIN (9.6 V). The regulators sit in the outer row T1 with their heat sinks hanging off the board edge, each in a 7-strip zone (U1 over strips 1 to 7, U2 over 9 to 15). Every capacitor and LED bridges from a strip straight into the GND rail. The sensor hub uses strips 19 to 27 on the other side, and the GND hub is a header pushed into the GND rail itself.


Table 4. Placement, by strip and row.

| Ref | Holes | Notes |
| --- | --- | --- |
| U1 | IN 3-T1, GND 4-T1, OUT 5-T1 | Printed face toward the rails, heat sink off the board edge |
| U2 | IN 11-T1, GND 12-T1, OUT 13-T1 | Same orientation as U1 |
| C1 | 3-T2, 4-T2 | 0.33 µF, U1 input to ground |
| C2 | 5-T3, GND rail 5 | 0.1 µF |
| C5 | + 6-T3, − GND rail 6 | 100 µF electrolytic, stripe toward the rail |
| R1, D1 | R1 7-T2 to 8-T2; D1 anode 8-T3, cathode GND rail 8 | 5 V-A LED |
| C3 | 11-T2, 12-T2 | 0.33 µF, U2 input to ground |
| C4 | 13-T3, GND rail 13 | 0.1 µF |
| C6 | + 14-T3, − GND rail 14 | 100 µF electrolytic |
| R2, D2 | R2 15-T2 to 16-T2; D2 anode 16-T3, cathode GND rail 16 | 5 V-B LED |
| J3 | + 15-T3, − GND rail 15 | 2-pin male header (0.1 in) for the fan MOSFET board cable |
| J1 | − 1-B3, + 3-B3 | 2-position screw terminal (5.08 mm), 9.6 V in |
| R3, D3 | R3 2-B2 to 3-B2; D3 anode 2-B1, cathode 1-B1 | 9.6 V LED |
| 5 V-A hub | pins 19-B3, 20-B3, 21-B2, 21-B3 | For the camera, AMG8833, OLED |
| GND hub | 6-pin header in GND rail 20 to 25 | Sensors and PSoC ground |
| SDA hub | pins 23-B2, 23-B3, 24-B2, 24-B3 | Three sensors plus the PSoC |
| SCL hub | pins 26-B2, 26-B3, 27-B2, 27-B3 | Three sensors plus the PSoC |

Resistors that span only one strip (R1, R2, R3) stand upright with one lead bent back down next to the body.

Table 5. Jumpers and wires.

| Connection | From | To | Type |
| --- | --- | --- | --- |
| U1 ground | 4-T3 | GND rail 4 | Bare |
| U2 ground | 12-T3 | GND rail 12 | Bare |
| U1 VIN | 3-T3 | VIN rail 2 | Insulated |
| U2 VIN | 11-T3 | VIN rail 10 | Insulated |
| 5 V-A, strip 5 to 6 | 5-T2 | 6-T2 | Bare |
| 5 V-A, strip 6 to 7 | 6-T1 | 7-T1 | Bare |
| 5 V-A to hub (W2) | 7-T3 | 19-B1 | Insulated |
| 5 V-B, strip 13 to 14 | 13-T2 | 14-T2 | Bare |
| 5 V-B, strip 14 to 15 | 14-T1 | 15-T1 | Bare |
| J1 + to VIN rail | 3-B1 | VIN rail 3 | Bare |
| J1 − to GND rail | 1-B2 | GND rail 1 | Insulated, crosses the VIN rail |
| 5 V-A hub links | 19-B2 to 20-B2, and 20-B1 to 21-B1 |  | Bare |
| SDA link | 23-B1 | 24-B1 | Bare |
| SCL link | 26-B1 | 27-B1 | Bare |

Before soldering in the regulators, check with the meter that the GND and VIN rails don't beep to each other, and that neither 5 V net beeps to either rail.

Each sensor plugs in with four female jumper wires: VIN to 5 V-A, GND to GND, SDA to SDA, SCL to SCL. The PSoC plugs into the same SDA and SCL rows with two more jumpers and one ground jumper. The HUSKYLENS takes 5 V-A and GND from the hub, and its TX and RX go straight to the PSoC UART pins.

### Tests

1. **No power:** no continuity from J1 + to ground, or from either 5 V rail to ground (an electrolytic may beep briefly while it charges, then stop).
2. **Bench supply into J1 at 9.6 V, 0.5 A limit, nothing plugged into J2 or J3:** D3, D1, and D2 light. Both rails read 4.9 to 5.1 V.
3. **Load test:** plug in the HUSKYLENS and switch the fan on. Both rails stay above 4.8 V and the regulators get warm, not too hot to touch for a second.
4. **Scope check:** probe 5 V-A while the fan switches on and off. A clean rail with only a small blip is the goal.

## Signal map

Every wire on the robot starts at one of three places: the terminal blocks (battery power), the regulator board (5 V), or the PSoC (signals). The tables below list each wire once, from where it starts to where it ends.

Table 6. Power wiring.

| From | To | Wire |
| --- | --- | --- |
| Main block circuit 6 (switched 9.6 V) | Regulator board J1 + | 22 AWG, twisted with the ground below |
| Main block circuit 4 (GND) | Regulator board J1 − | 22 AWG |
| DPDT terminal D (switched 9.6 V) | PSoC kit power input (9 V snap) | 22 AWG, as on the car |
| Main block circuit 4 (GND) | PSoC kit power input − | 22 AWG |
| Main block circuits 1 and 3 | Motor bus + and GND | 16 AWG twisted pair |
| Motor bus + and GND | Each motor driver VIN and GND | 16 AWG, three short pairs |
| Regulator board 5 V-A hub | HUSKYLENS +, AMG8833 VIN | Female jumpers |
| Regulator board GND hub | HUSKYLENS −, both sensor GNDs, one PSoC GND pin | Female jumpers |
| Regulator board J3 (5 V-B) | Fan MOSFET board V+ and GND | 2-pin jumper cable |
| Fan MOSFET board output | Fan red and black | Fan's own leads |

Table 7. Signal wiring (final pin assignments).

| Signal | From | To | PSoC pin |
| --- | --- | --- | --- |
| Motor 1 PWM, INA, INB | PSoC | Motor driver 1 | P5\[5\], P5\[7\], P5\[3\] |
| Motor 2 PWM, INA, INB | PSoC | Motor driver 2 | P5\[4\], P5\[6\], P5\[2\] |
| Motor 3 PWM, INA, INB | PSoC | Motor driver 3 | P4\[4\], P4\[2\], P4\[6\] |
| XBee TX, RX | PSoC | XBee shield | P6\[0\], P6\[6\] |
| DFPlayer Pro TX, RX | PSoC | DFPlayer Pro RX, TX | P4\[0\], P4\[1\] |
| I2C SDA, SCL (thermal array) | PSoC | AMG8833 | P1\[6\], P1\[7\] |
| I2C\_CAM SDA, SCL (camera) | PSoC | HUSKYLENS 2 | P4\[3\], P4\[5\] |
| FanEnable | PSoC | Fan MOSFET board signal input | P5\[0\] |
| Arm and stop | Kit button SW2 | None | P6\[1\]. The big SPST switch stays the hard motor kill. |

Table 8. Boards and blocks on the robot.

| Board | Status | Job |
| --- | --- | --- |
| Main 6-circuit terminal block, switches, Tamiya leads | Have, from the car | Battery power, switches, common ground |
| Motor bus (4-circuit barrier block) | Need | Shares switched 7.2 V with the three motor drivers |
| Three motor drivers | Have | Drive the wheels |
| Regulator board with sensor hub | Build (see above) | 5 V-A for sensors, 5 V-B for the fan, and the 5 V, GND, SDA, SCL rows |
| Fan MOSFET board (Adafruit 5648) | Have | Switches the fan from FanEnable |
| XBee shield on the PSoC | Have | Logging |
| Sensor breakouts and HUSKYLENS | Have | Sensing |

No separate sensor board is needed. The hub rows on the regulator board are where every sensor plugs in. The Milestone 1 regulator board could also serve here. Its two 5 V outputs would take the place of 5 V-A and 5 V-B, its 6 V output would stay unused, and a small header strip would add the SDA and SCL rows.
