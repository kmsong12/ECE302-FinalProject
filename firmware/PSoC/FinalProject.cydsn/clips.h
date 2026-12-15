/* clips.h - GENERATED with the audio files. Clip N plays /NN.mp3 */
#ifndef CLIPS_H
#define CLIPS_H
#include <stdint.h>

typedef enum {
    CLIP_NONE = 0,
    CLIP_READY = 1,
    CLIP_SEARCHING = 2,
    CLIP_FOUND = 3,
    CLIP_ALIGNING = 4,
    CLIP_CHECKING_FLAME = 5,
    CLIP_FLAME_YES = 6,
    CLIP_FLAME_UNSURE = 7,
    CLIP_ALREADY_OUT = 8,
    CLIP_APPROACHING = 9,
    CLIP_IN_POSITION = 10,
    CLIP_BLOWING = 11,
    CLIP_VERIFYING = 12,
    CLIP_FLAME_OUT = 13,
    CLIP_STILL_LIT = 14,
    CLIP_NEXT = 15,
    CLIP_LOST = 16,
    CLIP_ALL_DONE = 17,
    CLIP_GIVE_UP = 18,
    CLIP_SENSOR_ERROR = 19,
    CLIP_SPEAKER_TEST = 20,
    CLIP_MOTOR1 = 21,
    CLIP_MOTOR2 = 22,
    CLIP_MOTOR3 = 23,
    CLIP_SPIN_LEFT = 24,
    CLIP_SPIN_RIGHT = 25,
    CLIP_FORWARD = 26,
    CLIP_BACKWARD = 27,
    CLIP_STRAFE = 28,
    CLIP_FAN_ON = 29,
    CLIP_FAN_OFF = 30,
    CLIP_TOF_OK = 31,
    CLIP_IR_OK = 32,
    CLIP_CAM_OK = 33,
    CLIP_OLED_OK = 34,
    CLIP_TEST_DONE = 35,
    CLIP_STARTING = 36,
    CLIP_BACKING_UP = 37,
    CLIP_HOLDING = 38,
    CLIP_TRACKING = 39,
    CLIP_COUNT = 40
} clip_t;

/* length of each clip in ms (index = clip number) */
static const uint16_t CLIP_MS[CLIP_COUNT] = {
    0,
    3553,  /* 01 */
    1489,  /* 02 */
    1228,  /* 03 */
    1646,  /* 04 */
    1437,  /* 05 */
    1384,  /* 06 */
    3187,  /* 07 */
    1776,  /* 08 */
    1280,  /* 09 */
    1176,  /* 10 */
    1463,  /* 11 */
    1750,  /* 12 */
    1306,  /* 13 */
    2456,  /* 14 */
    1646,  /* 15 */
    2429,  /* 16 */
    2508,  /* 17 */
    3291,  /* 18 */
    2534,  /* 19 */
    2142,  /* 20 */
    1097,  /* 21 */
    1097,  /* 22 */
    1097,  /* 23 */
    1202,  /* 24 */
    1202,  /* 25 */
    1332,  /* 26 */
    1358,  /* 27 */
    1437,  /* 28 */
    1097,  /* 29 */
    1045,  /* 30 */
    1620,  /* 31 */
    1593,  /* 32 */
    1202,  /* 33 */
    1280,  /* 34 */
    1202,  /* 35 */
    1698,  /* 36 */
    1071,  /* 37 */
    1384,  /* 38 */
    1332,  /* 39 */
};

static const char *const CLIP_TEXT[CLIP_COUNT] = {
    "",
    "Hello! Candle robot is ready. Press the button to start.",
    "Searching for a candle.",
    "Candle found.",
    "Turning to face the candle.",
    "Checking for a flame.",
    "Flame detected.",
    "I can't see a flame from here. Moving closer to check.",
    "This candle is already out.",
    "Moving closer.",
    "In position.",
    "Blowing out the candle.",
    "Checking if the flame is out.",
    "The flame is out!",
    "The flame is still lit. Trying again.",
    "Looking for the next candle.",
    "I lost the candle. Searching again.",
    "All candles are out. Mission complete!",
    "I couldn't find a candle. Press the button to try again.",
    "Sensor error. Please check the wiring.",
    "Speaker test. One, two, three.",
    "Motor one.",
    "Motor two.",
    "Motor three.",
    "Spinning left.",
    "Spinning right.",
    "Driving forward.",
    "Driving backward.",
    "Sliding sideways.",
    "Fan on.",
    "Fan off.",
    "Distance sensor OK.",
    "Thermal camera OK.",
    "Camera OK.",
    "Display OK.",
    "Test complete.",
    "Starting in three, two, one.",
    "Backing up.",
    "Holding distance.",
    "Tracking the candle.",
};

#endif
