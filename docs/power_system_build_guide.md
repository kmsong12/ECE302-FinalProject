> Exported from the live doc: https://claude.ai/artifact/3EtvZgKj93CDhxwEDJuD7V (the diagrams are only in the live doc).

# Candle Robot Power System Build Guide

Dec 11, 2026 · @Sean

## How the power system works

The robot keeps the car's two-battery setup from Section 3.2 of the course notes. The 7.2 V pack powers only the three wheel motors. The 9.6 V pack powers the PSoC and the regulator board, which makes two clean 5 V rails for the camera, sensors, display, and fan. The two packs share one common ground and nothing else.

There are two reasons for the split. First, the motors draw amperes and spike when they start, and a spike on the sensor supply resets the camera or corrupts I2C reads. Second, an LM7805 needs about 2 V of headroom to hold 5 V. A 7.2 V pack sags below 7 V when three motors start together, so a 5 V rail fed from it would brown out. The 9.6 V pack stays well above that.

Each pack has its own switch. The big SPST switch is the motor master switch: it connects the 7.2 V pack to the motor bus. The small DPDT switch is the electronics switch. One pole sends 9.6 V to the PSoC and the other sends 9.6 V to the regulator board. With the switch off, the two are isolated from each other, so the laptop's USB only powers the PSoC while you program it.

The common ground is a metal shunt between circuits 4 and 3 on the terminal block. Every ground in the robot ends at that one spot. Motor grounds return to circuit 3 and electronics grounds return to circuit 4, so motor current never flows through a sensor's ground wire. The PSoC still sees the same 0 V as the motor drivers, which it needs so its INA, INB, and PWM signals mean the right thing.

*Diagram: Two packs, two switches, one common ground (Power tree · two packs, one common ground)*

The motor side (left) and electronics side (right) only meet at the ground shunt. The regulator board is the new part to build.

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

The PSoC project runs all I/O at 5 V (VDDIO0 to VDDIO3 = 5.0 V in the Bundle01 design-wide resources). Every part here is fine at 5 V: the Adafruit AMG8833 and VL53L1X boards have their own regulators and level shifting, and the HUSKYLENS and OLED take 3.3 to 5 V. No 3.3 V regulator is needed.

### Rails and loads

| Rail | Regulator | Loads | Current (approx.) | Regulator heat |
| --- | --- | --- | --- | --- |
| 5 V-A (quiet) | LM7805 U1 | HUSKYLENS, AMG8833, VL53L1X, OLED | about 280 mA (camera about 230 mA) | (9.6 − 5) × 0.28 ≈ 1.3 W, heat sink needed |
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

*Diagram: Two LM7805s turn switched 9.6 V into two 5 V rails (Regulator board schematic)*

Schematic. U1 makes the quiet 5 V-A rail for the sensor hub and U2 makes 5 V-B for the fan. The bottom plate of the C5 and C6 is curved to mark the electrolytic's negative side, which goes to ground.

### Layout

The board is the breadboard-style perf board with two full-length rails down the middle and short pre-joined strips on each side. The map assumes each strip is 3 holes running across the board and that the board has at least 27 strips per side. Count yours: if the strips are longer or shorter, the parts stay in the same strips but the hole positions change. Rows T1 to T3 are the strip holes on the regulator side, outer to inner. B1 to B3 are the other side, inner to outer.

The upper rail is GND and the lower rail is VIN (9.6 V). The regulators sit in the outer row T1 with their heat sinks hanging off the board edge, each in a 7-strip zone (U1 over strips 1 to 7, U2 over 9 to 15). Every capacitor and LED bridges from a strip straight into the GND rail. The sensor hub uses strips 19 to 27 on the other side, and the GND hub is a header pushed into the GND rail itself.

*Diagram: Regulator board on the breadboard-style perf board, top view (Regulator board perf layout · 24 × 14 holes)*

Top view. Shaded strips show which net each strip carries. Solid black lines are bare jumpers (a leftover resistor lead works). Dashed lines are insulated wires on the top side, used where a connection has to cross a rail.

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
| 5 V-A hub | pins 19-B3, 20-B3, 21-B2, 21-B3 | For the camera, ToF, AMG8833, OLED |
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
4. **Scope check:** probe 5 V-A while the fan switches on and off. A clean rail with only a small blip is the goal (Project Guide Test 4A).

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
| Regulator board 5 V-A hub | HUSKYLENS +, AMG8833 VIN, VL53L1X VIN | Female jumpers |
| Regulator board GND hub | HUSKYLENS −, both sensor GNDs, one PSoC GND pin | Female jumpers |
| Regulator board J3 (5 V-B) | Fan MOSFET board V+ and GND | 2-pin jumper cable |
| Fan MOSFET board output | Fan red and black | Fan's own leads |

Table 7. Signal wiring.

| Signal | From | To | PSoC pin |
| --- | --- | --- | --- |
| Motor 1 PWM, INA, INB | PSoC | Motor driver 1 | P4\[4\], P4\[2\], P4\[6\] (from Bundle01) |
| Motor 2 PWM, INA, INB | PSoC | Motor driver 2 | P5\[4\], P5\[6\], P5\[2\] |
| Motor 3 PWM, INA, INB | PSoC | Motor driver 3 | P5\[5\], P5\[7\], P5\[3\] |
| XBee TX, RX | PSoC | XBee shield | P6\[0\], P6\[6\] (existing UART) |
| I2C SCL, SDA | PSoC | Hub SCL and SDA rows, then AMG8833 and VL53L1X | Two free pins \[choose\]. P12\[0\] SCL and P12\[1\] SDA if the kit breaks them out, since those support the fixed-function I2C block |
| HUSKYLENS UART | HUSKYLENS TX to PSoC RX, PSoC TX to HUSKYLENS RX | Direct jumpers | Two free pins for a second UART (UART\_Vision) \[choose\] |
| FanEnable | PSoC | Fan MOSFET board signal input | One free pin \[choose\] |
| Display | PSoC kit LCD header | 16 × 2 character LCD | No wiring if you use the kit's own LCD and its Character LCD component |
| Arm and stop | Kit user button | None | No wiring if you use the kit's onboard button. The big SPST switch stays the hard motor kill. |

Before choosing the \[choose\] pins, check that they are not used by the kit's LCD header or the XBee shield, and that they are broken out on the kit's headers.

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

No separate sensor board is needed. The hub rows on the regulator board are where every sensor plugs in. If you reuse the Milestone 1 regulator board instead of building a new one, its two 5 V outputs take the place of 5 V-A and 5 V-B, its 6 V output stays unused, and you add a small header strip for the SDA and SCL rows.

## Before sensor testing

You can start testing sensors right now, before any of this is built. The PSoC dev board on USB supplies 5 V at its VDD pin, which is enough for the AMG8833, VL53L1X, and OLED (a few tens of mA in total). Wire one sensor at a time with female jumpers. Wait for the regulator board before running the HUSKYLENS or the fan, since together they draw about 430 mA and USB power on the dev board is not meant for that.

The power items left after the three builds above are short:

- [ ] **Bulk capacitor on the motor bus.** A 470 to 1000 µF electrolytic rated 16 V or more across motor bus B and C absorbs the surge when three motors start. Check whether the driver boards already have one first.
- [ ] **Inline fuse on the 7.2 V red lead.** Size it once you know the motors' stall current (see Open items). It protects the pack and wiring if a driver fails short.
- [ ] **Motor driver logic supply.** If the drivers need a separate 5 V logic input, take it from the 5 V-A hub, not from the motor bus.
- [ ] **Full-system rail check.** With everything on batteries, scope 5 V-A while the wheels start and the fan switches. Save the trace for the report (Test 4A).
- [ ] **Battery charge.** NiMH packs sag as they empty. Note the pack voltages at the start of each test session.

The sensors don't need boards of their own. The regulator board's J2 header rows are the sensor hub, and the breakouts mount on standoffs on the acrylic with jumpers to the hub.

## Open items

- [ ] **Motor driver board model.** The INA, INB, and PWM pins suggest a VNH-style driver. Some need a separate 5 V logic supply, and the model sets the current rating.
- [ ] **Motor rated voltage and stall current.** These confirm that 7.2 V is right for the motors and set the fuse size.
- [ ] **Switches and terminal block.** Confirm whether the car's block, switches, and Tamiya pigtails move to the acrylic, or whether new ones are needed.
- [ ] **OLED model.** Most SSD1306 I2C modules take 3.3 to 5 V and use address 0x3C. Check the label.
