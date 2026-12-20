# KiCad schematics

| Sheet | Report figure | What it shows |
|---|---|---|
| `Regulator.kicad_sch` | Figure 2 | Dual LM7805 board: 9.6 V input, camera rail (J2), sensor and fan rail (J3), power LED |
| `SensorBuses.kicad_sch` | Figure 3a | The two I2C buses: AMG8833 on I2C (P1[6], P1[7]) and HUSKYLENS 2 on I2C_CAM (P4[3], P4[5]) |
| `PowerConnections.kicad_sch` | Figure A1 | Battery leads, switch board, power distribution, fan MOSFET module and fan |
| `LogicConnections.kicad_sch` | Figure A2 | PSoC pins to the three wheel drivers, XBee and DFPlayer Pro |

Each sheet has a matching PDF and netlist (`.net`). Open the `.kicad_sch` files in KiCad 7 or later.
