# Hardware

## Schematics (`kicad/`)

These are KiCad 9 schematics of the circuits we built ourselves. Open each `.kicad_sch` file directly in KiCad's schematic editor.

| File | Circuit |
|---|---|
| [`Regulator.kicad_sch`](kicad/Regulator.kicad_sch) | Regulator board. Two LM7805 regulators take the 9.6 V pack down to two separate 5 V rails, one for the HUSKYLENS 2 alone and one for the AMG8833 and the fan driver, with a power LED. |
| [`SensorBuses.kicad_sch`](kicad/SensorBuses.kicad_sch) | The two I²C buses. The AMG8833 (0x69) is on `I2C` at P1[6] and P1[7], and the HUSKYLENS 2 (0x50) is on `I2C_CAM` at P4[3] and P4[5]. |
| [`MotorPower.kicad_sch`](kicad/MotorPower.kicad_sch) | Battery switches and power distribution from the two packs to the motor bus and the electronics. |

The wiring steps and bench tests for the power system are in [`docs/power_system_build_guide.md`](../docs/power_system_build_guide.md). Some details there changed during the build, and these schematics show the final version.

## Chassis (`laser/`)

[`Robot_Decks_Bench305.svg`](laser/Robot_Decks_Bench305.svg) is the cut file for the two round acrylic decks. Red lines are cuts and black is engraving. Layer 1 is the lower deck and layer 2 is the upper deck, and both have an arrow marking the front of the robot, where the fan and camera face.

<img src="laser/robot_decks_preview.png" alt="Laser-cut deck layout" width="300">
