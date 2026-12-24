# Voice clips

These are the 39 clips the robot plays on the DFPlayer Pro. Copy all of them to the root of the DFPlayer's storage, keeping the file names, since the firmware plays clip `n` as `/nn.mp3`. The firmware also keeps a table of each clip's length (`CLIP_MS` in `main.c`) so it can wait for one announcement to finish before starting the next.

The final firmware plays clips 01 to 04, 08 to 18, and 37 during a mission, and clips 21 to 24, 26, 28, 29, and 33 during the XBee test commands. The others were recorded for earlier versions of the firmware. Any clip can still be played with `say <n>` over the XBee.

| File | Length | Says |
|---|---|---|
| `01.mp3` | 3553 ms | Hello! Candle robot is ready. Press the button to start. |
| `02.mp3` | 1489 ms | Searching for a candle. |
| `03.mp3` | 1228 ms | Candle found. |
| `04.mp3` | 1646 ms | Turning to face the candle. |
| `05.mp3` | 1437 ms | Checking for a flame. |
| `06.mp3` | 1384 ms | Flame detected. |
| `07.mp3` | 3187 ms | I can't see a flame from here. Moving closer to check. |
| `08.mp3` | 1776 ms | This candle is already out. |
| `09.mp3` | 1280 ms | Moving closer. |
| `10.mp3` | 1176 ms | In position. |
| `11.mp3` | 1463 ms | Blowing out the candle. |
| `12.mp3` | 1750 ms | Checking if the flame is out. |
| `13.mp3` | 1306 ms | The flame is out! |
| `14.mp3` | 2456 ms | The flame is still lit. Trying again. |
| `15.mp3` | 1646 ms | Looking for the next candle. |
| `16.mp3` | 2429 ms | I lost the candle. Searching again. |
| `17.mp3` | 2508 ms | All candles are out. Mission complete! |
| `18.mp3` | 3291 ms | I couldn't find a candle. Press the button to try again. |
| `19.mp3` | 2534 ms | Sensor error. Please check the wiring. |
| `20.mp3` | 2142 ms | Speaker test. One, two, three. |
| `21.mp3` | 1097 ms | Motor one. |
| `22.mp3` | 1097 ms | Motor two. |
| `23.mp3` | 1097 ms | Motor three. |
| `24.mp3` | 1202 ms | Spinning left. |
| `25.mp3` | 1202 ms | Spinning right. |
| `26.mp3` | 1332 ms | Driving forward. |
| `27.mp3` | 1358 ms | Driving backward. |
| `28.mp3` | 1437 ms | Sliding sideways. |
| `29.mp3` | 1097 ms | Fan on. |
| `30.mp3` | 1045 ms | Fan off. |
| `31.mp3` | 1620 ms | Reserved (unused) |
| `32.mp3` | 1593 ms | Thermal camera OK. |
| `33.mp3` | 1202 ms | Camera OK. |
| `34.mp3` | 1280 ms | Reserved (unused) |
| `35.mp3` | 1202 ms | Test complete. |
| `36.mp3` | 1698 ms | Starting in three, two, one. |
| `37.mp3` | 1071 ms | Backing up. |
| `38.mp3` | 1384 ms | Holding distance. |
| `39.mp3` | 1332 ms | Tracking the candle. |
