# Omniwheel Candle Robot

ECE 302 Final Project, Princeton University, Fall 2026
Sean Kim and Joshua Song, Group 305

This is a three-omniwheel robot that finds lit candles on its own and blows them out. It runs on a PSoC 5LP. A HUSKYLENS 2 camera runs a YOLOv8n model that we trained to tell lit candles from unlit ones, and an AMG8833 thermal array checks for a flame up close. Once the robot finds a lit candle, it turns to face it, drives up using the bottom edge of the candle's bounding box as its distance measurement, and runs a fan to blow it out. It then waits for the wick to cool and checks with both the camera and the thermal array whether the flame is actually out. A DFPlayer Pro speaker announces each step out loud, so you can follow what the robot is thinking during a run.

## How it works

The firmware is a state machine that handles one candle at a time.

```mermaid
flowchart LR
    SEARCH -->|lit candle confirmed| ALIGN
    ALIGN -->|centered| APPROACH
    APPROACH -->|at stop line| CREEP
    CREEP --> CHECK
    CHECK -->|flame| BLOW
    CHECK -->|already out| BACKUP
    BLOW --> VERIFY
    VERIFY -->|still lit, up to 3 tries| BLOW
    VERIFY -->|out| BACKUP
    BACKUP --> TURNAWAY
    TURNAWAY --> SEARCH
    SEARCH -->|nothing lit after a full turn| DONE
```

In **SEARCH**, the robot turns in short steps and pauses between them so the camera gets sharp frames. When it sees a lit candle near the middle of the image, it stops and watches for 0.6 s, and it only commits if the candle stays lit in enough of those frames. **ALIGN** turns the robot in place with a PD controller on the candle's horizontal position until the candle is lined up with the fan. **APPROACH** drives forward with a PID controller on the bottom row of the bounding box, which moves down the image as the robot gets closer, and holds at a fixed row (the stop line). The robot then **CREEPs** forward for 350 ms and **CHECKs** that the candle is really lit before running the fan in **BLOW**. In **VERIFY**, it waits 2 s for the heat to fade, then decides lit or out from a 1.5 s window of camera and thermal readings. The thermal array calls a flame when the average of its four hottest pixels is at least 50 °C.

Driving uses three omniwheels at 120° apart, so the robot can turn in place, drive forward, and slide sideways without changing its heading. A watchdog resets the PSoC if the main loop freezes. The PID gains, mode, and armed state survive the reset, so an armed robot goes straight back to searching.

## Hardware

| Part | Role |
|---|---|
| Cypress PSoC 5LP | Main controller |
| Three omniwheels with DC motors and drivers | Holonomic drive, PWM speed control |
| DFRobot HUSKYLENS 2 | Runs the candle detector and sends bounding boxes over I²C |
| AMG8833 8x8 thermal array | Confirms whether a flame is lit |
| Fan on a MOSFET board | Blows out the candle |
| DFPlayer Pro and speaker | Voice announcements |
| XBee | Wireless commands and telemetry |
| 7.2 V and 9.6 V battery packs | Separate motor and electronics power, with a common ground |
| Dual LM7805 regulator board | Two 5 V rails, one for the camera alone |
| Two laser-cut acrylic decks | Chassis |

The camera and the thermal array are on separate I²C buses. With both on one bus, every thermal frame came back corrupted.

## Results

We ran the autonomous demonstration and final presentation on December 15. On held-out frames from the demo room, the final candle model (v5) found 7 of 7 lit and 7 of 7 unlit candles with no wrong classes. The robot stops with about 54 mm between the front wheel and the candle. The [development log](docs/PROGRESS.md) has the full day-by-day history.

## Report and presentation

* [Final report](https://docs.google.com/document/d/1vb2kLVf-bv7e00gqd_6Eb1bEn9rYqZz_x4dkxIkxT8k/view) (Google Doc): the full design, testing, and results for this robot.
* [Car Lab presentation](docs/reports/Car_Lab_Presentation_Sean_Kim.pdf) (PDF): a talk on the earlier ECE 302 Car Lab milestones, closed-loop speed control and camera line following, which this robot builds on. Slide 12 covers this project.

## Repository layout

| Folder | Contents |
|---|---|
| [`firmware/`](firmware) | PSoC Creator project with the final firmware, plus pins, settings, XBee commands, telemetry format, and bring-up steps |
| [`candle_model/`](candle_model) | Lit/unlit YOLOv8n detector: weights, ONNX export, labeled dataset, and test results |
| [`hardware/`](hardware) | KiCad schematics (regulator board, I²C buses, power distribution) and the laser-cut deck design |
| [`audio/`](audio) | The 39 voice clips for the DFPlayer Pro and what each one says |
| [`docs/`](docs) | Development log, candle detector methodology, power system build guide, and project proposal |

## Running it

1. Open `firmware/PSoC/Ece302_FinalProject.cywrk` in PSoC Creator, build, and program the board.
2. Install the candle model on the HUSKYLENS 2 as described in [`candle_model/README.md`](candle_model/README.md), and set the camera's protocol to I²C.
3. Copy the files in `audio/` to the root of the DFPlayer Pro.
4. Power on, connect to the XBee at 115200 baud, and press SW2 to start. Typing `x` stops the robot at any time.

[`firmware/README.md`](firmware/README.md) lists every command and walks through the bring-up order we used.
