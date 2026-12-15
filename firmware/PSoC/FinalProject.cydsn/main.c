/* ====================================================================
 * ECE302 Final Project: candle-finding robot
 * navigation-group305 (Sean Kim, Josh Song)
 *
 * Hardware (TopDesign.cysch):
 *   Motors     PWM_1..3 (period 999) + M1..M3_INA / _INB   (unchanged)
 *   I2C        VL53L1X ToF 0x29 and AMG8833 IR 0x69, 100 kbps
 *   I2C_CAM    HUSKYLENS 2 0x50, sda_cam P4[3], scl_cam P4[5]
 *   Speaker    "UART_SPK" 115200, Tx P4[1] -> DFPlayer Pro RX,
 *                                 Rx P4[0] <- DFPlayer Pro TX (not used yet)
 *   Fan        "fan" digital out P5[0] -> MOSFET board SIG
 *   Button     "Button" digital in P6[1] (SW2), resistive pull up.
 *              Debounced in software (250 ms lockout), no Debouncer needed
 *   (no LCD: the LCD component can stay in TopDesign, the code never uses it)
 *   XBee       "UART" Rx P6[6], Tx P6[0], 115200
 *
 * Files: just main.c. The voice clip list is in the VOICE CLIPS section.
 * Voice clips: /01.mp3 ... /39.mp3 in the DFPlayer's top folder.
 *
 * No float printf needed: settings print as integers / x.xx.
 *
 * Arm/disarm:
 *   SW2 toggles. 'x' typed at the start of a line disarms at once (kill switch).
 *   Armed = run the selected mode. Disarmed = motors and fan off.
 *
 * Modes (choose with "mode <n>" while disarmed):
 *   1  ALIGN     find lit candles, then keep the group centered
 *   2  APPROACH  find, align, drive to the target distance and hold
 *   3  MISSION   find, align, approach, blow (fan stays on until the IR sees
 *                no flame, turning to follow the candles still lit), IR verify,
 *                next group
 *
 * Camera model (v3) has two classes, "lit" and "unlit". The class is read
 * from the name the camera sends with each box (IDs are 0 until learned).
 * Lit boxes that sit next to each other are one group. The robot sweeps
 * a full turn first, remembers the most lit candles it saw in one group,
 * then turns until it sees a group that big and goes to that one first.
 * Lit or out is decided by the IR array: lit if a flame shows in 30%+ of
 * IR frames over a 1.5 s window. After blowing it waits 2 s for the wick
 * and glass to cool before judging. Groups are visited hottest first.
 * If a full turn sees nothing lit, it drives to a new spot along a gentle
 * arc and sweeps again (up to MAX_ROAMS times).
 * Unlit candles are ignored. The IR array only checks that the flame is
 * out after blowing.
 *
 * XBee commands (while DISARMED, end with Enter):
 *   show                  print all settings and sensor status
 *   log                   toggle telemetry while disarmed
 *   scan                  list I2C addresses that answer
 *   mode <n>              1 align, 2 approach, 3 mission
 *   say <n>               play voice clip n
 *   motor <1|2|3>         that motor forward 1 s, back 1 s (on a stand!)
 *   spin | fwd | side     drive test, 1.2 s each
 *   fan                   fan on 2 s
 *   cam                   re-check the camera (bus + protocol reply)
 *   ids                   list the boxes in the last camera frame with
 *                         the class the robot read (LIT / unlit / ?)
 *   calfloor              floor = current ToF reading (no candle in front)
 *   caltarget             target = current ToF reading (candle at 6 in)
 *   calx                  center = current camera x (candle in front of fan)
 *   caly                  ytarget = current bottom edge (lit candle 6 in away)
 *   ytarget               camera y of the candle's bottom edge to stop at
 *   ykp ykd               heading loop gains
 *   dkp dki dkd           distance loop gains (on bottom-edge pixels while
 *                         USE_TOF is 0)
 *   target floor          ToF stop distance / floor reading (mm)
 *   delta                 IR flame threshold (0.1 C above average)
 *   center                camera x of a candle dead ahead
 *   cruise                forward speed before the ToF sees the candle
 *   vol                   speaker volume 0..30
 *   minduty               smallest PWM compare that moves the robot (0..900)
 *   maxduty               PWM compare at full speed (100..999)
 *   scanspeed             turn command while searching (smooth spin)
 *   sweepms               ms for one full turn at scanspeed (time it once)
 *   camsign               1 or -1: flip if mode 1 turns away from the candle
 *   litmin                ignore "lit" boxes with a score below this (0 = off)
 *   edge                  ignore boxes this many px from the left/right edge
 *   littime               ms a lit group must stay lit (robot stopped) to count
 *   creep                 ms to creep forward after the stop line (closer)
 *   irlit                 IR calibration, step 1: lit candle where it blows
 *   irout                 IR calibration, step 2: same spot, candle out.
 *                         Sets delta halfway between the two readings
 *
 * Calibration values are XBee settings so nothing needs reflashing. When
 * they are final, type show and copy the numbers into the defaults below.
 *
 * Telemetry, one line per loop (armed, or log on):
 *   t_ms,state,n,x,bot,err,tof,tof_ok,ir_max,ir_avg,flame,vx,w_cmd
 *   n = lit candles in the group being followed, x = its center, bot = the
 *   y of its lowest box bottom (grows as the robot gets closer). 0.1 C temps.
 * ====================================================================
 */
#include "project.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ========================== VOICE CLIPS ============================= */
/* Clip N plays /NN.mp3 on the DFPlayer. CLIP_MS = length in ms.
 * Made together with the audio files; don't change unless the mp3s change. */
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
    CLIP_UNUSED_34 = 34,  /* "Display OK." (no display; kept so numbers match the mp3s) */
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

/* ===================== CALIBRATE FOR YOUR ROBOT ===================== */
#define M1_SIGN        -1       /* flip to -1 if that wheel fights "spin"     */
#define M2_SIGN        -1
#define M3_SIGN        -1
/* Wheel layout (looking down, fan/camera = front):
 *   M1 front (under the fan), M2 left of M1, M3 right of M1.
 * The mixing numbers are in moveRobot().                               */
#define CAM_ID_LIT      1       /* only used if a box has no class name:       */
#define CAM_ID_UNLIT    2       /* camera ID of lit / unlit (check with ids)    */
#define MAX_GROUP       3       /* biggest group on the field: go at once      */

#define ADDR_TOF        0x29
#define ADDR_CAM        0x50
#define ADDR_IR         0x69

#define CREEP_SPEED     200     /* slow forward speed for the last bit        */
#define BACKUP_SPEED    220     /* backing away from a candle (slow)          */
#define TURNAWAY_SPEED  300     /* turning away before the next search        */
#define GIVE_UP_MS      240000u /* overall search limit                      */
#define ROAM_MS         1000u   /* drive to a new spot after a sweep that saw no
                                   lit candle: 1 s, then 0.5 s longer each time,
                                   so the moves spiral outward ...            */
#define ROAM_TURN       60      /* ... curving slightly                       */
#define ROAM_SPEED      400     /* forward speed while moving to a new spot   */
#define MAX_ROAMS       5       /* give up after this many moves (only 2 once a
                                   candle has been blown out: probably done)  */
#define LOST_MS         900u    /* candle not seen this long = lost           */
#define ALIGN_TOL_PX    25
#define USE_TOF         0       /* 0 = stop by where the candle's bottom edge
                                   sits in the camera image, 1 = by ToF       */
#define Y_TOL_PX        6       /* bottom edge within this of ytarget = there */
#define Y_I_ZONE        30.0f   /* only integrate this close (pixels)        */
#define DIST_TOL_MM     12
#define HOLD_MS         600u    /* stay in tolerance this long                */
#define YAW_MAX         450.0f
#define DIST_MAX        420.0f
#define DIST_I_ZONE     60.0f   /* only integrate this close to the target    */
#define DIST_I_MAX      210.0f  /* integral limit                             */
#define VERIFY_MS       2200u   /* after blowing: 1 s for smoke to clear + look */
#define BLOW_MIN_MS     1500u   /* fan on at least this long                  */
#define BLOW_MAX_MS     15000u  /* safety limit: fan off after this no matter what */
#define NEAR_PX         150     /* a lit box this close to center = still lit
                                   in front of the fan                        */
#define JUMP_PX         80      /* the followed candle can't move more than
                                   this between frames (else it's another one) */
#define STEER_DEAD      10      /* ignore aiming errors smaller than this (px) */
#define BLOW_YAW_MAX    250.0f  /* gentler turning while blowing              */
#define WINDOW_MS       1500u   /* each lit/out judgement looks at this long  */
#define HEAT_MS         2000u   /* after the fan: wait this long for the wick
                                   and glass to cool before judging           */
#define BLOW_TRIES      3

/* ====================== TUNABLE OVER XBEE =========================== */
float ykp = 0.8f;          /* heading: pixels -> rotation  */
float ykd = 0.08f;
float dkp = 2.0f;          /* distance: mm -> forward speed */
float dki = 0.4f;
float dkd = 0.3f;
float target = 230;        /* ToF reading with the candle 6 in from the wheel */
float floor_mm = 600;      /* ToF reading with nothing in front               */
float delta = 120;          /* flame if hottest pixel >= average + delta (0.1 C) */
float center = 338;        /* camera x of a candle dead ahead of the fan      */
float cruise = 350;        /* top forward speed while approaching             */
float ytarget = 415;       /* camera y of the candle's bottom edge at 6 in
                              (0 = top of the image, 480 = bottom)           */
float vol = 25;
int   mode = 3;
int   min_duty = 180;      /* smallest PWM compare that moves the robot on the floor */
int   max_duty = 900;      /* top PWM compare (of 999) at full speed          */
float scan_speed = 150;    /* turn command while searching (smooth spin)      */
int   sweep_ms = 8000;
int   lit_ms = 800;
int   scan_step = 400;     /* search: turn this many ms ...                   */
int   scan_look = 0;       /* ... then stop and look this many ms (0 = just spin slowly) */
int   hottest = 1;         /* 1 = look all the way around first and go to the hottest
                              group; 0 = go to the first lit candle confirmed (faster) */
int   creep_ms = 300;      /* after the camera stop line, creep forward this
                              long so the fan is close enough               */        /* a lit group must stay lit this long (robot stopped)
                              before it counts                                 */     /* time for one full turn at scan_speed (time it)  */
int   camsign = 1;
int   edge_px = 60;          /* ignore boxes this close to the left/right edge
                              of the image (lit/unlit is unreliable there)   */
int   litmin = 0;          /* lit box must have score >= this (byte 1 of the box
                              data, see "ids"; 0 = off)                       */           /* -1 if mode 1 turns away from the candle         */

/* ============================ STATE ================================== */
enum { S_LOOK, S_ALIGN, S_APPROACH, S_BLOW, S_VERIFY,
       S_BACKUP, S_TURNAWAY, S_ROAM, S_CHECK, S_CREEP, S_DONE };
const char *STATE_NAME[] = { "SEARCH", "ALIGN", "APPROACH",
                             "BLOW", "VERIFY", "BACKUP", "TURNAWAY", "ROAM", "CHECK", "CREEP", "DONE" };

volatile uint32 ms = 0;           /* 1 ms clock from SysTick */
char msg[160];

/* sensors (filled in section 3 of the main loop) */
uint8  tof_ok = 0, ir_ok = 0, cam_ok = 0;
uint16 tof = 0;  uint8 tof_valid = 0;  uint32 tof_t = 0;
int    ir_max = 0, ir_avg = 0, ir_flame = 0;
int    cam_n = 0, cam_x = 0, cam_w = 0, cam_err = 0;  /* group being followed */
uint8  target_one = 0;          /* 1 = follow one lit candle, not a whole group
                                   (after part of a group was blown out)      */
int    one_x = 0, one_bot = 0;               /* x of that single candle                    */
int    one_err = 0;             /* error to the single lit candle in that group
                                   nearest the fan (used while blowing)       */
int    cam_bot = 0;             /* lowest box bottom in that group (px, 0 = top
                                   of the image); bigger = candle is closer   */
uint8  cam_have = 0;  uint32 cam_t = 0;
int    cam_best = 0;            /* most lit candles in one group, last frame */
int    cam_lit = 0, cam_unlit = 0;   /* box counts in the last frame        */
#define SIDE_PX  60                  /* a lit box this far from center = a neighbor */
uint32 lit_side_t = 0;               /* last time a lit box was off to the side    */
uint8  skip_center = 0;              /* picking the next one in a group: skip the
                                        (just blown out) candle in the middle      */
uint8  next_in_group = 0;            /* backing up to go to the next lit neighbor  */
uint8  cam_new = 0;             /* 1 = a new frame arrived                  */
uint32 lit_near_t = 0;          /* last time a lit box was in front of the fan */
uint32 unlit_near_t = 0;        /* last time an unlit box was in front of it   */
int    box_n = 0, box_id[8], box_x[8], box_w[8], box_c[8], box_b[8], box_q[8];   /* last frame, for "ids" */
char   box_name[8][9];


/* ============================ ISR ==================================== */
void tick(void) { ms++; }        /* SysTick callback, every 1 ms */

/* ============================ HELPERS ================================ */
void xbee(const char *s) { UART_PutString(s); }


/* print floats without needing float printf: H(v) = v * 100 as an int,
 * shown with "%d.%02d" as H(v) / 100, abs(H(v) % 100)                 */
#define H(v)   ((int)((v) * 100.0f + ((v) < 0 ? -0.5f : 0.5f)))
#define F2(v)  H(v) / 100, abs(H(v) % 100)

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
float absf(float v) { return v < 0 ? -v : v; }

/* ---------- I2C: reg_len = 0 (none), 1 or 2 register bytes ---------- */
int i2c_write(uint8 addr, uint16 reg, uint8 reg_len, const uint8 *d, uint8 n)
{
    uint8 i, err = (I2C_MasterSendStart(addr, I2C_WRITE_XFER_MODE) != I2C_MSTR_NO_ERROR);
    if (!err && reg_len == 2) err = (I2C_MasterWriteByte((uint8)(reg >> 8)) != I2C_MSTR_NO_ERROR);
    if (!err && reg_len >= 1) err = (I2C_MasterWriteByte((uint8)reg) != I2C_MSTR_NO_ERROR);
    for (i = 0; i < n && !err; i++) err = (I2C_MasterWriteByte(d[i]) != I2C_MSTR_NO_ERROR);
    I2C_MasterSendStop();
    return err ? -1 : 0;
}

int i2c_read(uint8 addr, uint16 reg, uint8 reg_len, uint8 *d, uint8 n)
{
    uint8 i;
    if (reg_len && i2c_write(addr, reg, reg_len, 0, 0)) return -1;   /* set register */
    if (I2C_MasterSendStart(addr, I2C_READ_XFER_MODE) != I2C_MSTR_NO_ERROR) {
        I2C_MasterSendStop();
        return -1;
    }
    for (i = 0; i < n; i++) d[i] = I2C_MasterReadByte(i == n - 1 ? I2C_NAK_DATA : I2C_ACK_DATA);
    I2C_MasterSendStop();
    return 0;
}

/* ---------- Motors ----------
 * speed -1000..1000 (+ = INA high, - = INB high). Any nonzero speed gets
 * at least min_duty so slow commands from the control loops still move
 * the wheel; 1000 -> max_duty.                                          */
void setMotor(uint8 motor, float speed)
{
    const int sign[3] = { M1_SIGN, M2_SIGN, M3_SIGN };
    uint8 ina, inb;
    uint16 pwm;

    speed = clampf(speed, -1000, 1000) * sign[motor - 1];

    if (speed > 15) {               /* cw  */
        ina = 1; inb = 0;
        pwm = (uint16)(min_duty + speed * (max_duty - min_duty) / 1000);
    } else if (speed < -15) {       /* ccw */
        ina = 0; inb = 1;
        pwm = (uint16)(min_duty - speed * (max_duty - min_duty) / 1000);
    } else {                        /* stop */
        ina = 0; inb = 0;
        pwm = 0;
    }

    switch (motor)
    {
        case 1:
            PWM_1_WriteCompare(0);
            M1_INA_Write(ina);
            M1_INB_Write(inb);
            PWM_1_WriteCompare(pwm);
            break;
        case 2:
            PWM_2_WriteCompare(0);
            M2_INA_Write(ina);
            M2_INB_Write(inb);
            PWM_2_WriteCompare(pwm);
            break;
        case 3:
            PWM_3_WriteCompare(0);
            M3_INA_Write(ina);
            M3_INB_Write(inb);
            PWM_3_WriteCompare(pwm);
            break;
        default:
            break;
    }
}

void stop(void) { setMotor(1, 0); setMotor(2, 0); setMotor(3, 0); }

/* Inverse kinematics.
 * vx = forward (toward the fan), vy = sideways, rot = rotation,
 * each -1000..1000 (same units the control loops put out).            */
void moveRobot(float vx, float vy, float rot)
{
    float m1, m2, m3;
    float scale = 1000.0f;

    m1 = vy + rot;
    m2 = -0.866025f * vx - 0.5f * vy + rot;
    m3 =  0.866025f * vx - 0.5f * vy + rot;

    /* normalize: if any wheel is over 1000, scale all three down by the
     * same amount so the motion keeps its direction */
    if (absf(m1) > scale) scale = absf(m1);
    if (absf(m2) > scale) scale = absf(m2);
    if (absf(m3) > scale) scale = absf(m3);

    m1 = m1 * 1000.0f / scale;
    m2 = m2 * 1000.0f / scale;
    m3 = m3 * 1000.0f / scale;

    setMotor(1, m1);
    setMotor(2, m2);
    setMotor(3, m3);
}

/* ---------- Watchdog ----------
 * If the code ever freezes (an I2C bus can lock up from motor noise and
 * the PSoC's I2C functions then wait forever), the watchdog resets the
 * chip after about 2-3 s. The settings are kept in memory that survives
 * the reset, and the robot carries on searching by itself.            */
#define SAVE_MAGIC 0xC0FFEE42u
typedef struct {
    uint32 magic;
    float ykp, ykd, dkp, dki, dkd, delta, center, cruise, ytarget, vol, scan_speed;
    int min_duty, max_duty, sweep_ms, camsign, litmin, edge_px, lit_ms, creep_ms,
        hottest, scan_step, scan_look, mode, armed;
} saved_t;
CY_NOINIT saved_t saved;

void settings_save(uint8 armed)
{
    saved.ykp = ykp; saved.ykd = ykd; saved.dkp = dkp; saved.dki = dki; saved.dkd = dkd;
    saved.delta = delta; saved.center = center; saved.cruise = cruise; saved.ytarget = ytarget;
    saved.vol = vol; saved.scan_speed = scan_speed;
    saved.min_duty = min_duty; saved.max_duty = max_duty; saved.sweep_ms = sweep_ms;
    saved.camsign = camsign; saved.litmin = litmin; saved.edge_px = edge_px; saved.lit_ms = lit_ms;
    saved.creep_ms = creep_ms; saved.hottest = hottest; saved.scan_step = scan_step;
    saved.scan_look = scan_look; saved.mode = mode; saved.armed = armed;
    saved.magic = SAVE_MAGIC;
}

void settings_restore(void)
{
    ykp = saved.ykp; ykd = saved.ykd; dkp = saved.dkp; dki = saved.dki; dkd = saved.dkd;
    delta = saved.delta; center = saved.center; cruise = saved.cruise; ytarget = saved.ytarget;
    vol = saved.vol; scan_speed = saved.scan_speed;
    min_duty = saved.min_duty; max_duty = saved.max_duty; sweep_ms = saved.sweep_ms;
    camsign = saved.camsign; litmin = saved.litmin; edge_px = saved.edge_px; lit_ms = saved.lit_ms;
    creep_ms = saved.creep_ms; hottest = saved.hottest; scan_step = saved.scan_step;
    scan_look = saved.scan_look; mode = saved.mode;
}

void wdelay(uint32 t)                /* CyDelay that keeps the watchdog happy */
{
    while (t > 50) { CyDelay(50); CyWdtClear(); t -= 50; }
    CyDelay(t); CyWdtClear();
}

/* ---------- Speaker: DFPlayer Pro AT commands ---------- */
uint32 say_end = 0;

void at(const char *cmd)
{
    UART_SPK_PutString(cmd);
    UART_SPK_PutString("\r\n");
    CyDelay(100);
}

void say(int clip)                  /* start a clip, return at once */
{
    sprintf(msg, "AT+PLAYFILE=/%02d.mp3", clip);
    UART_SPK_PutString(msg);
    UART_SPK_PutString("\r\n");
    say_end = ms + CLIP_MS[clip];
    sprintf(msg, "say %d: %s\r\n", clip, CLIP_TEXT[clip]);
    xbee(msg);
}

uint8 talking(void) { return (int32)(say_end - ms) > 0; }
void  say_wait(int clip) { say(clip); while (talking()) { CyDelay(1); CyWdtClear(); } }

void speaker_volume(void)
{
    sprintf(msg, "AT+VOL=%d", (int)vol);
    at(msg);
}

/* ---------- IR: AMG8833, 64 pixels of 12-bit, 0.25 C per count ----------
 * ir_max = average of the 4 hottest pixels (steadier than 1 pixel, works
 * with the funnel). Flame if ir_max - ir_avg >= delta.                  */
int ir_init(void)
{
    uint8 v = 0x00;
    if (i2c_write(ADDR_IR, 0x00, 1, &v, 1)) return 0;   /* normal mode  */
    v = 0x3F; i2c_write(ADDR_IR, 0x01, 1, &v, 1);       /* reset        */
    CyDelay(50);
    v = 0x00; i2c_write(ADDR_IR, 0x02, 1, &v, 1);       /* 10 frames/s  */
    CyDelay(120);
    return 1;
}

uint16 ir_bad = 0;                  /* frames thrown away (shown by "show") */

/* Read one frame. Returns 1 if it looked real, 0 if it was thrown away.
 * The 128 bytes are read 16 at a time (shorter I2C transfers), and a
 * frame is rejected if any pixel is outside 0..300 C, which is what a
 * glitched read looks like (all 0xFF reads as -0.2 C everywhere).   */
int ir_read(void)
{
    uint8 raw[128];
    int i, j, t, sum = 0, top[4] = { -999, -999, -999, -999 };
    for (i = 0; i < 8; i++)
        if (i2c_read(ADDR_IR, 0x80 + 16 * i, 1, raw + 16 * i, 16)) { ir_bad++; return 0; }
    for (i = 0; i < 64; i++) {
        t = raw[2 * i] | ((raw[2 * i + 1] & 0x0F) << 8);
        if (t & 0x800) t -= 0x1000;           /* 12-bit signed  */
        t = t * 5 / 2;                        /* 0.25 C steps -> 0.1 C */
        if (t < 0 || t > 3000) { ir_bad++; return 0; }   /* glitch */
        sum += t;
        for (j = 0; j < 4; j++)               /* keep the 4 hottest pixels */
            if (t > top[j]) { int k; for (k = 3; k > j; k--) top[k] = top[k - 1]; top[j] = t; break; }
    }
    ir_max = (top[0] + top[1] + top[2] + top[3]) / 4;   /* average of the 4 hottest */
    ir_avg = sum / 64;
    ir_flame = (ir_max - ir_avg) >= delta;
    return 1;
}

/* ---------- ToF: VL53L1X, ST "ultra lite driver" start-up ---------- */
const uint8 TOF_CONFIG[91] = {     /* ST default settings for registers 0x2D..0x87 */
    0x00, 0x01, 0x01, 0x01, 0x02, 0x00, 0x02, 0x08, 0x00, 0x08, 0x10, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x0F, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x20, 0x0B, 0x00, 0x00, 0x02, 0x0A, 0x21, 0x00, 0x00, 0x05, 0x00,
    0x00, 0x00, 0x00, 0xC8, 0x00, 0x00, 0x38, 0xFF, 0x01, 0x00, 0x08, 0x00,
    0x00, 0x01, 0xDB, 0x0F, 0x01, 0xF1, 0x0D, 0x01, 0x68, 0x00, 0x80, 0x08,
    0xB8, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x89, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x01, 0x0F, 0x0D, 0x0E, 0x0E, 0x00, 0x00, 0x02, 0xC7, 0xFF,
    0x9B, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00
};
uint8 tof_pol = 1;

void  tof_w8(uint16 reg, uint8 v) { i2c_write(ADDR_TOF, reg, 2, &v, 1); }
uint8 tof_r8(uint16 reg) { uint8 v = 0; i2c_read(ADDR_TOF, reg, 2, &v, 1); return v; }
uint8 tof_ready(void) { return (tof_r8(0x0031) & 1) == tof_pol; }

int tof_init(void)
{
    uint8 id[2] = { 0, 0 };
    int i;
    for (i = 0; i < 100 && !(tof_r8(0x00E5) & 1); i++) CyDelay(2);   /* wait for boot */
    if (i2c_read(ADDR_TOF, 0x010F, 2, id, 2) || id[0] != 0xEA || id[1] != 0xCC) return 0;
    for (i = 0x2D; i <= 0x87; i++) tof_w8((uint16)i, TOF_CONFIG[i - 0x2D]);
    tof_pol = !((tof_r8(0x0030) & 0x10) >> 4);
    tof_w8(0x0086, 0x01); tof_w8(0x0087, 0x40);        /* one ranging to calibrate */
    for (i = 0; i < 200 && !tof_ready(); i++) CyDelay(2);
    tof_w8(0x0086, 0x01); tof_w8(0x0087, 0x00);
    tof_w8(0x0008, 0x09); tof_w8(0x000B, 0x00);
    tof_w8(0x0086, 0x01); tof_w8(0x0087, 0x40);        /* continuous, about 10 Hz */
    return 1;
}

void tof_read(void)                 /* only reads when a new range is ready */
{
    uint8 d[2];
    if (!tof_ok || !tof_ready()) return;
    tof_valid = ((tof_r8(0x0089) & 0x1F) == 9);         /* 9 = range valid */
    if (i2c_read(ADDR_TOF, 0x0096, 2, d, 2) == 0) {
        tof = (uint16)((d[0] << 8) | d[1]);
        tof_t = ms;
    }
    tof_w8(0x0086, 0x01);                               /* ready for the next */
}

/* the candle is in the beam if the reading is clearly shorter than the floor */
uint8 tof_sees_candle(void)
{
    return tof_valid && (ms - tof_t) < 400u && tof < floor_mm - 60;
}

/* ---------- Camera: HUSKYLENS 2 protocol V2 over I2C ----------
 * packet = 55 AA cmd algo len data... checksum (sum of all bytes before it)
 * GET_RESULT 0x01 -> INFO 0x1B (total boxes) -> one BLOCK 0x1C per box
 * BLOCK data: [0] id, [2..3] x, [4..5] y, [6..7] w, [8..9] h (low byte first)
 * The camera hands out its reply 16 bytes per I2C read.                 */
uint8 pkt[64];  uint8 pkt_len = 0;
uint8 chunk[16]; uint8 chunk_pos = 16;

/* HUSKYLENS uses raw transfers without a register address. */
static int cam_read_chunk(void)
{
    uint8 i;
    if (I2C_CAM_MasterSendStart(ADDR_CAM, I2C_CAM_READ_XFER_MODE) != I2C_CAM_MSTR_NO_ERROR) {
        I2C_CAM_MasterSendStop();
        return -1;
    }
    for (i = 0; i < sizeof chunk; i++)
        chunk[i] = I2C_CAM_MasterReadByte(i == sizeof chunk - 1 ? I2C_CAM_NAK_DATA : I2C_CAM_ACK_DATA);
    I2C_CAM_MasterSendStop();
    return 0;
}

void cam_send(uint8 cmd, const uint8 *data, uint8 len)
{
    uint8 p[24], n = 0, sum = 0, i;
    p[n++] = 0x55; p[n++] = 0xAA; p[n++] = cmd; p[n++] = 0; p[n++] = len;
    for (i = 0; i < len; i++) p[n++] = data[i];
    for (i = 0; i < n; i++) sum += p[i];
    p[n++] = sum;
    chunk_pos = 16;             /* forget anything old */
    pkt_len = 0;
    if (I2C_CAM_MasterSendStart(ADDR_CAM, I2C_CAM_WRITE_XFER_MODE) == I2C_CAM_MSTR_NO_ERROR) {
        for (i = 0; i < n; i++)
            if (I2C_CAM_MasterWriteByte(p[i]) != I2C_CAM_MSTR_NO_ERROR) break;
    }
    I2C_CAM_MasterSendStop();
}

/* collect bytes until a whole packet of type `want` arrives (1) or timeout (0) */
uint8 cam_wait(uint8 want, uint32 timeout)
{
    uint32 t0 = ms;
    uint8 c, sum, i;
    while (ms - t0 < timeout) {
        CyWdtClear();
        if (chunk_pos >= 16) {
            if (cam_read_chunk()) continue;
            chunk_pos = 0;
        }
        while (chunk_pos < 16) {
            c = chunk[chunk_pos++];
            if (pkt_len == 0 && c != 0x55) continue;
            if (pkt_len == 1 && c != 0xAA) { pkt_len = 0; continue; }
            pkt[pkt_len++] = c;
            if (pkt_len >= 6 && pkt_len == pkt[4] + 6) {        /* whole packet */
                sum = 0;
                for (i = 0; i < pkt_len - 1; i++) sum += pkt[i];
                pkt_len = 0;
                if (sum == pkt[pkt[4] + 5] && pkt[2] == want) return 1;
            }
            if (pkt_len >= sizeof(pkt)) pkt_len = 0;
        }
    }
    return 0;
}

/* 1 if the camera's address answers on the I2C bus at all */
uint8 cam_on_bus(void)
{
    uint8 s = I2C_CAM_MasterSendStart(ADDR_CAM, I2C_CAM_WRITE_XFER_MODE);
    I2C_CAM_MasterSendStop();
    return s == I2C_CAM_MSTR_NO_ERROR;
}

/* Say hello (KNOCK) and wait for the reply. The camera can take a few
 * seconds after power-up before it answers, so wait up to wait_ms per try. */
int cam_init(int tries_max, uint32 wait_ms)
{
    uint8 d[14] = { 0 };
    int tries;
    for (tries = 0; tries < tries_max; tries++) {
        cam_send(0x00, d, 14);                          /* KNOCK */
        if (cam_wait(0x1A, wait_ms)) return 1;
    }
    return 0;
}

/* The camera sends the class name ("lit" / "unlit") inside each box packet.
 * Unlearned objects all get ID 0, so the class comes from the name.
 * Returns 1 = lit, 2 = unlit, 0 = no name found (then the ID is used).  */
int box_class(int n)
{
    int i;
    for (i = 5; i + 2 < 5 + n; i++) {
        if (i + 4 < 5 + n && pkt[i] == 'u' && pkt[i + 1] == 'n' && pkt[i + 2] == 'l' &&
            pkt[i + 3] == 'i' && pkt[i + 4] == 't') return 2;
        if (pkt[i] == 'l' && pkt[i + 1] == 'i' && pkt[i + 2] == 't' &&
            (i == 5 || pkt[i - 1] != 'n')) return 1;
    }
    return 0;
}

/* copy the readable text in the packet (the class name), for "ids" */
void box_text(int n, char *out)
{
    int i, j = 0;
    for (i = 5; i < 5 + n && j < 8; i++) {
        if (pkt[i] >= 'a' && pkt[i] <= 'z') out[j++] = (char)pkt[i];
        else if (j >= 3) break;             /* a word of 3+ letters */
        else j = 0;                         /* stray byte, start over */
    }
    out[j] = 0;
}

/* Ask for boxes and pick the group of lit candles to go to.
 * Lit boxes whose centers are closer than 1.3 box widths are one group.
 * Following a group already: keep the group nearest the last x.
 * Otherwise: the group with the most lit candles (ties: the widest,
 * which is the closest).                                              */
void cam_read(void)
{
    int total, i, j, t, x, w, id, b;
    int lx[8], lw[8], lb[8], nl = 0;            /* lit boxes, sorted by x */
    int g_n[8], g_sum[8], g_w[8], g_b[8], g_lo[8], g_hi[8], ng = 0;   /* groups */
    int best = -1, score, best_score = 99999;
    cam_send(0x01, 0, 0);                               /* GET_RESULT */
    if (!cam_wait(0x1B, 150)) return;
    total = pkt[11] | (pkt[12] << 8);
    box_n = 0; cam_lit = 0; cam_unlit = 0;
    for (i = 0; i < total && i < 8; i++) {
        if (!cam_wait(0x1C, 40)) break;
        id = pkt[5];
        x = (int16)(pkt[7] | (pkt[8] << 8));
        w = (int16)(pkt[11] | (pkt[12] << 8));
        b = (int16)(pkt[9] | (pkt[10] << 8)) + (int16)(pkt[13] | (pkt[14] << 8)) / 2;  /* y + h/2 */
        t = box_class(pkt[4]);                          /* class from the name */
        if (t == 0) t = (id == CAM_ID_LIT) ? 1 : (id == CAM_ID_UNLIT ? 2 : 0);
        box_q[box_n] = pkt[6];                          /* score byte, if any */
        if (t == 1 && pkt[6] < litmin) t = 2;           /* weak "lit" = treat as unlit */
        box_id[box_n] = id; box_x[box_n] = x; box_w[box_n] = w; box_c[box_n] = t; box_b[box_n] = b;
        box_text(pkt[4], box_name[box_n]); box_n++;
        if (w < 10) continue;                           /* too small to trust */
        if (x < edge_px || x > 640 - edge_px) { box_c[box_n - 1] += 10; continue; }   /* at the edge */
        if (t == 2 && abs(x - (int)center) < NEAR_PX) unlit_near_t = ms;
        if (t == 1) {
            cam_lit++;
            if (abs(x - (int)center) < NEAR_PX) lit_near_t = ms;
            if (abs(x - (int)center) >= SIDE_PX) lit_side_t = ms;
            for (j = nl; j > 0 && lx[j - 1] > x; j--) { lx[j] = lx[j - 1]; lw[j] = lw[j - 1]; lb[j] = lb[j - 1]; }
            lx[j] = x; lw[j] = w; lb[j] = b; nl++;
        } else if (t == 2) cam_unlit++;
    }
    cam_new = 1;
    /* group neighbors */
    for (i = 0; i < nl; i++) {
        t = (i > 0 && lw[i - 1] > lw[i]) ? lw[i - 1] : lw[i];     /* wider of the two */
        if (i > 0 && (lx[i] - lx[i - 1]) * 10 < 13 * t) {
            g_n[ng - 1]++; g_sum[ng - 1] += lx[i];
            if (lw[i] > g_w[ng - 1]) g_w[ng - 1] = lw[i];
            if (lb[i] > g_b[ng - 1]) g_b[ng - 1] = lb[i];
            g_hi[ng - 1] = i;
        } else {
            g_n[ng] = 1; g_sum[ng] = lx[i]; g_w[ng] = lw[i]; g_b[ng] = lb[i];
            g_lo[ng] = i; g_hi[ng] = i; ng++;
        }
    }
    cam_best = 0;
    for (i = 0; i < ng; i++) {
        if (g_n[i] > cam_best) cam_best = g_n[i];
        x = g_sum[i] / g_n[i];
        score = cam_have ? abs(x - cam_x) : -(g_n[i] * 1000 + g_w[i]);
        if (score < best_score) { best_score = score; best = i; }
    }
    if (target_one) {                   /* follow ONE lit candle */
        /* following one already: the box closest to its last x AND bottom
         * (two candles one behind the other have the same x). Otherwise the
         * one nearest the middle, preferring the closest (lowest bottom). */
        t = -1; best_score = 99999;
        for (i = 0; i < nl; i++) {
            if (!cam_have && skip_center && abs(lx[i] - (int)center) < SIDE_PX) continue;
            score = cam_have ? abs(lx[i] - one_x) + abs(lb[i] - one_bot)
                             : abs(lx[i] - (int)center) - lb[i] / 4;
            if (score < best_score) { best_score = score; t = i; }
        }
        /* a box that jumped far is a different candle: don't switch to it */
        if (t >= 0 && cam_have && best_score > JUMP_PX) t = -1;
        cam_n = 0;
        if (t >= 0) {
            cam_n = 1; one_x = cam_x = lx[t]; cam_w = lw[t]; one_bot = cam_bot = lb[t];
            one_err = cam_err = camsign * (cam_x - (int)center);
            cam_have = 1; cam_t = ms; skip_center = 0;
        }
        return;
    }
    cam_n = 0;
    if (best >= 0) {
        cam_n = g_n[best];
        cam_x = g_sum[best] / g_n[best];
        cam_w = g_w[best];
        cam_bot = g_b[best];
        /* the one lit candle in this group closest to straight ahead */
        t = g_lo[best];
        for (i = g_lo[best]; i <= g_hi[best]; i++)
            if (abs(lx[i] - (int)center) < abs(lx[t] - (int)center)) t = i;
        one_x = lx[t];
        one_err = camsign * (lx[t] - (int)center);
        cam_err = camsign * (cam_x - (int)center);
        cam_have = 1;
        cam_t = ms;
    }
}

uint8 cam_fresh(void) { return cam_have && (ms - cam_t) < LOST_MS; }

/* ---------- Flame score: one simple rule that weighs both sensors ----------
 * In a judging window, IR% = IR frames showing a flame, CAM% = camera frames
 * with a lit candle in front of the fan.
 *   score = IR%  (the camera is only used if the IR isn't reading;
 *   up close before blowing, a clear camera "lit" also counts)
 *   lit if score >= 30   (low on purpose: unsure = still lit)
 * An IR frame shows a flame if (hottest - average) >= delta; set delta
 * with the irlit / irout commands.
 * If either sensor had no frames, the other one alone decides.       */
int ir_n = 0, ir_yes = 0, cam_vn = 0, cam_vy = 0;
uint8 judging = 0, cam_new_vote = 0, cam_new_any = 0;
int ir_lit_v = 0, ir_out_v = 0;   /* irlit / irout readings */
uint8 ir_lit_set = 0, ir_out_set = 0;
#define LIT_SCORE  30        /* score at or above this = lit (leans "lit")  */

void vote_reset(void) { ir_n = ir_yes = cam_vn = cam_vy = 0; }

int use_cam_vote = 0;         /* 1 = up-close check: camera "lit" also counts  */
int flame_score(void)        /* % of IR frames with a flame (+ camera up close) */
{
    int sc = ir_n ? 100 * ir_yes / ir_n : (cam_vn ? 100 * cam_vy / cam_vn : 100);
    /* up close, before blowing: if the camera clearly sees it lit, blow anyway */
    if (use_cam_vote && cam_vn && 2 * cam_vy >= cam_vn && sc < LIT_SCORE) sc = LIT_SCORE;
    return sc;                                  /* no data: assume still lit */
}

uint8 flame_lit(const char *where)              /* decide, and print why */
{
    int sc = flame_score();
    sprintf(msg, "> %s: flame score %d (IR %d/%d, camera %d/%d) -> %s\r\n", where, sc,
            ir_yes, ir_n, cam_vy, cam_vn, sc >= LIT_SCORE ? "LIT" : "out");
    xbee(msg);
    return sc >= LIT_SCORE;
}

/* ============================== MAIN ============================== */
int main(void)
{
    /* general */
    uint8 armed = 0, log_on = 0, btn_last = 1, btn;
    int state = S_LOOK, prev_state = -1;
    uint32 t_state = 0, t_search = 0, t_ok = 0, t_ir = 0, t_btn = 0, t_cam = 0;
    uint8 said_hold = 0;
    int scan_best = 0, scan_phase = 0, roams = 0, false_lit = 0;
    int confirming = 0, passed = 0, conf_min = 0, conf_heat = 0;
    int conf_irn = 0, conf_iry = 0;
    uint32 t_step = 0;
    int n_lit_f = 0, n_all_f = 0;
    uint32 t_last_lit = 0;
    uint32 t_conf = 0, t_win = 0, t_far = 0;
    uint32 t_sweep = 0;
    int tries = 0, done = 0;
    /* control */
    float w_cmd = 0, vx = 0, e, d, dt;
    float yaw_prev = 0, dist_prev = 0, dist_i = 0;
    uint32 yaw_t = 0, dist_t = 0;
    /* XBee */
    char c, rx_buf[32], *name, *arg, *end;
    uint8 rx_len = 0, ok, a;
    float value;
    int m, t;
    uint8 wd_reset;

    /* ---------- start-up ---------- */
    wd_reset = (CyResetStatus & CY_RESET_WD) && saved.magic == SAVE_MAGIC;
    if (wd_reset) settings_restore();           /* froze last time: same settings */
    CyWdtStart(CYWDT_1024_TICKS, CYWDT_LPMODE_NOCHANGE);
    CyGlobalIntEnable;
    CySysTickStart();
    CySysTickSetCallback(0u, tick);
    UART_Start();
    UART_SPK_Start();
    PWM_1_Start(); PWM_2_Start(); PWM_3_Start();
    stop();
    fan_Write(0);
    I2C_Start();
    I2C_CAM_Start();
    wdelay(1200);                                   /* speaker + sensors boot */
    at("AT+PROMPT=OFF"); at("AT+AMP=ON"); at("AT+PLAYMODE=3");
    speaker_volume();
    tof_ok = tof_init();
    ir_ok  = ir_init();
    cam_ok = cam_init(3, 2000);                     /* up to 6 s while it boots */
    sprintf(msg, "ToF%c IR%c Cam%c", tof_ok ? '+' : '-', ir_ok ? '+' : '-', cam_ok ? '+' : '-');
    xbee("\r\nCandle robot ready, DISARMED. Type show.\r\n");
    if (!cam_ok) xbee(cam_on_bus() ? "Camera is on the bus but not answering yet (still booting?). Retrying every 3 s.\r\n"
                                   : "Camera not on I2C_CAM: check protocol = I2C, sda_cam/scl_cam, ground. Retrying every 3 s.\r\n");
    xbee(msg); xbee("\r\n");
    if (wd_reset && saved.armed) {
        /* the code froze while running: carry on searching */
        xbee("RESTARTED AFTER A FREEZE (watchdog), searching again\r\n");
        armed = 1;
        state = S_LOOK; prev_state = -1;
        t_search = ms; done = 0; cam_have = 0;
        scan_best = 0; scan_phase = 0; roams = 0; false_lit = 0; t_sweep = ms; target_one = 0;
        say(CLIP_SEARCHING);
    } else {
        if (wd_reset) xbee("RESTARTED AFTER A FREEZE (watchdog), settings kept\r\n");
        say(CLIP_READY);
    }

    for (;;)
    {
        CyWdtClear();                           /* still running: no reset */
        settings_save(armed);
        /* ---------------- 1. SW2: toggle arm/disarm ---------------- */
        /* Software debounce: a new press only counts if the pin went from
         * released to pressed AND the last change was over 250 ms ago, so
         * contact bounce on press or release can't toggle it twice. */
        btn = Button_Read();
        if (btn != btn_last && (ms - t_btn) < 250u) btn = btn_last;   /* still bouncing */
        if (btn != btn_last) t_btn = ms;
        if (btn == 0 && btn_last == 1) {            /* pressed */
            if (armed) {
                armed = 0;
                stop(); fan_Write(0);
                xbee("DISARMED\r\n");
            } else {
                armed = 1;
                state = S_LOOK; prev_state = -1;
                t_search = ms; done = 0; cam_have = 0;
                scan_best = 0; scan_phase = 0; roams = 0; false_lit = 0; t_sweep = ms; target_one = 0;
                xbee("ARMED\r\nt_ms,state,n,x,bot,err,tof,tof_ok,ir_max,ir_avg,flame,vx,w_cmd\r\n");
                say(CLIP_SEARCHING);
            }
        }
        btn_last = btn;

        /* ---------------- 2. XBee input ---------------------------- */
        if (UART_GetRxBufferSize() > 0) {
            c = UART_GetChar();
            if (c == 'x' && rx_len == 0) {          /* kill switch: x as the first key
                                                       (so "calx" still works) */
                rx_len = 0;
                armed = 0;
                stop(); fan_Write(0);
                xbee("KILL SWITCH\r\n");
            } else if (c != '\r' && c != '\n') {    /* collect chars */
                if (rx_len < sizeof(rx_buf) - 1) rx_buf[rx_len++] = c;
                else { rx_len = 0; xbee("Command too long\r\n"); }
            } else if (rx_len > 0) {                /* Enter: run it */
                rx_buf[rx_len] = '\0';
                rx_len = 0;
                name = strtok(rx_buf, " ");
                arg = strtok(NULL, " ");
                value = 0;
                end = arg;
                if (arg != NULL) value = (float)strtod(arg, &end);
                ok = (arg != NULL && end != arg);

                if (name == NULL) {
                    /* blank line */
                } else if (strcmp(name, "show") == 0) {
                    if (ir_ok) ir_read();                   /* fresh IR numbers */
                    sprintf(msg, "mode=%d ykp=%d.%02d ykd=%d.%02d dkp=%d.%02d dki=%d.%02d dkd=%d.%02d\r\n",
                            mode, F2(ykp), F2(ykd), F2(dkp), F2(dki), F2(dkd));
                    xbee(msg);
                    sprintf(msg, "target=%d floor=%d delta=%d center=%d cruise=%d vol=%d\r\n",
                            (int)target, (int)floor_mm, (int)delta, (int)center, (int)cruise, (int)vol);
                    xbee(msg);
                    sprintf(msg, "minduty=%d maxduty=%d scanspeed=%d sweepms=%d camsign=%d ytarget=%d litmin=%d edge=%d littime=%d creep=%d scanstep=%d scanlook=%d hottest=%d\r\n", min_duty, max_duty, (int)scan_speed, sweep_ms, camsign, (int)ytarget, litmin, edge_px, lit_ms, creep_ms, scan_step, scan_look, hottest);
                    xbee(msg);
                    sprintf(msg, "ToF %d (%u mm valid %d)  IR %d (max %d avg %d bad %u)  Cam %d (n %d x %d w %d)\r\n",
                            tof_ok, tof, tof_valid, ir_ok, ir_max, ir_avg, ir_bad, cam_ok, cam_n, cam_x, cam_w);
                    xbee(msg);
                    sprintf(msg, "camera sees %d lit, %d unlit; biggest lit group %d\r\n", cam_lit, cam_unlit, cam_best);
                    xbee(msg);
                } else if (armed) {
                    xbee("Disarm first\r\n");
                } else if (strcmp(name, "log") == 0) {
                    log_on = !log_on;
                    xbee(log_on ? "log on\r\nt_ms,state,n,x,bot,err,tof,tof_ok,ir_max,ir_avg,flame,vx,w_cmd\r\n" : "log off\r\n");
                } else if (strcmp(name, "scan") == 0) {
                    for (a = 0x08; a < 0x78; a++) {
                        if (I2C_MasterSendStart(a, I2C_WRITE_XFER_MODE) == I2C_MSTR_NO_ERROR) {
                            sprintf(msg, "I2C found 0x%02X\r\n", a);
                            xbee(msg);
                        }
                        I2C_MasterSendStop();
                    }
                    for (a = 0x08; a < 0x78; a++) {
                        uint8 status = I2C_CAM_MasterSendStart(a, I2C_CAM_WRITE_XFER_MODE);
                        I2C_CAM_MasterSendStop();
                        if (status == I2C_CAM_MSTR_NO_ERROR) {
                            sprintf(msg, "I2C_CAM found 0x%02X\r\n", a);
                            xbee(msg);
                        }
                    }
                    xbee("scan done (I2C: 29 ToF, 69 IR; I2C_CAM: 50 camera)\r\n");
                } else if (strcmp(name, "spin") == 0) {
                    say(CLIP_SPIN_LEFT); moveRobot(0, 0, 500); wdelay(1200); stop();
                } else if (strcmp(name, "fwd") == 0) {
                    say(CLIP_FORWARD); moveRobot(500, 0, 0); wdelay(1200); stop();
                } else if (strcmp(name, "side") == 0) {
                    say(CLIP_STRAFE); moveRobot(0, 500, 0); wdelay(1200); stop();
                } else if (strcmp(name, "fan") == 0) {
                    say(CLIP_FAN_ON); fan_Write(1); wdelay(2000); fan_Write(0);
                } else if (strcmp(name, "calfloor") == 0) {
                    floor_mm = tof;
                    sprintf(msg, "floor = %d\r\n", (int)floor_mm); xbee(msg);
                } else if (strcmp(name, "caltarget") == 0) {
                    target = tof;
                    sprintf(msg, "target = %d\r\n", (int)target); xbee(msg);
                } else if (strcmp(name, "cam") == 0) {
                    sprintf(msg, "camera on I2C_CAM: %s, protocol reply: ", cam_on_bus() ? "yes" : "NO");
                    xbee(msg);
                    cam_ok = cam_init(1, 2000);
                    xbee(cam_ok ? "yes\r\n" : "NO\r\n");
                } else if (strcmp(name, "ids") == 0) {
                    sprintf(msg, "%d boxes\r\n", box_n); xbee(msg);
                    for (m = 0; m < box_n; m++) {
                        sprintf(msg, "  %s  id %d  score %d  name \"%s\"  x %d  w %d  bottom %d\r\n",
                                box_c[m] >= 10 ? "edge " : (box_c[m] == 1 ? "LIT  " : (box_c[m] == 2 ? "unlit" : "?    ")),
                                box_id[m], box_q[m], box_name[m], box_x[m], box_w[m], box_b[m]); xbee(msg);
                    }
                } else if (strcmp(name, "irlit") == 0 || strcmp(name, "irout") == 0) {
                    /* average the IR flame signal (hottest - average) over 1 s */
                    a = 0; t = 0;
                    for (m = 0; m < 10; m++) {
                        wdelay(100);
                        if (ir_read()) { t += ir_max - ir_avg; a++; }
                    }
                    if (a == 0) xbee("IR not reading\r\n");
                    else {
                        if (name[2] == 'l') { ir_lit_v = t / a; ir_lit_set = 1; }
                        else                { ir_out_v = t / a; ir_out_set = 1; }
                        sprintf(msg, "IR signal %s = %d\r\n", name[2] == 'l' ? "lit" : "out", t / a); xbee(msg);
                        if (ir_lit_set && ir_out_set) {
                            if (ir_lit_v - ir_out_v < 10)
                                xbee("lit and out are too close: aim the IR at the flame and redo\r\n");
                            else {
                                delta = (ir_lit_v + ir_out_v) / 2;
                                sprintf(msg, "delta = %d (halfway)\r\n", (int)delta); xbee(msg);
                            }
                        } else xbee(name[2] == 'l' ? "now blow it out and type irout\r\n"
                                                   : "now light it and type irlit\r\n");
                    }
                } else if (strcmp(name, "caly") == 0) {
                    if (cam_n == 0) xbee("No lit candle, cannot cal\r\n");
                    else { ytarget = cam_bot; sprintf(msg, "ytarget = %d\r\n", (int)ytarget); xbee(msg); }
                } else if (strcmp(name, "calx") == 0) {
                    if (cam_n == 0) xbee("No lit candle, cannot cal\r\n");
                    else { center = cam_x; sprintf(msg, "center = %d\r\n", (int)center); xbee(msg); }
                } else {
                    /* name <value> commands, with allowed ranges */
                    if (!ok) {}
                    else if (strcmp(name, "mode") == 0 && value >= 1 && value <= 3) mode = (int)value;
                    else if (strcmp(name, "say") == 0 && value >= 1 && value < CLIP_COUNT) say((int)value);
                    else if (strcmp(name, "motor") == 0 && value >= 1 && value <= 3) {
                        m = (int)value - 1;
                        say(CLIP_MOTOR1 + m);
                        setMotor(m + 1, 600);  wdelay(1000);
                        setMotor(m + 1, -600); wdelay(1000);
                        setMotor(m + 1, 0);
                    }
                    else if (strcmp(name, "scanstep") == 0 && value >= 50 && value <= 5000) scan_step = (int)value;
                    else if (strcmp(name, "scanlook") == 0 && value >= 0 && value <= 5000) scan_look = (int)value;
                    else if (strcmp(name, "hottest") == 0 && value >= 0 && value <= 1) hottest = (int)value;
                    else if (strcmp(name, "creep") == 0 && value >= 0 && value <= 5000) creep_ms = (int)value;
                    else if (strcmp(name, "littime") == 0 && value >= 0 && value <= 5000) lit_ms = (int)value;
                    else if (strcmp(name, "edge") == 0 && value >= 0 && value <= 250) edge_px = (int)value;
                    else if (strcmp(name, "litmin") == 0 && value >= 0 && value <= 255) litmin = (int)value;
                    else if (strcmp(name, "minduty") == 0 && value >= 0 && value <= 900) min_duty = (int)value;
                    else if (strcmp(name, "maxduty") == 0 && value >= 100 && value <= 999) max_duty = (int)value;
                    else if (strcmp(name, "scanspeed") == 0 && value >= 50 && value <= 1000) scan_speed = value;
                    else if (strcmp(name, "sweepms") == 0 && value >= 1000 && value <= 60000) sweep_ms = (int)value;
                    else if (strcmp(name, "camsign") == 0 && (value == 1 || value == -1)) camsign = (int)value;
                    else if (strcmp(name, "ykp") == 0 && value >= 0 && value <= 20) ykp = value;
                    else if (strcmp(name, "ykd") == 0 && value >= 0 && value <= 5) ykd = value;
                    else if (strcmp(name, "dkp") == 0 && value >= 0 && value <= 20) dkp = value;
                    else if (strcmp(name, "dki") == 0 && value >= 0 && value <= 10) dki = value;
                    else if (strcmp(name, "dkd") == 0 && value >= 0 && value <= 5) dkd = value;
                    else if (strcmp(name, "target") == 0 && value >= 30 && value <= 2000) target = value;
                    else if (strcmp(name, "floor") == 0 && value >= 30 && value <= 4000) floor_mm = value;
                    else if (strcmp(name, "delta") == 0 && value >= 5 && value <= 500) delta = value;
                    else if (strcmp(name, "center") == 0 && value >= 0 && value <= 640) center = value;
                    else if (strcmp(name, "cruise") == 0 && value >= 0 && value <= 1000) cruise = value;
                    else if (strcmp(name, "ytarget") == 0 && value >= 10 && value <= 480) ytarget = value;
                    else if (strcmp(name, "vol") == 0 && value >= 0 && value <= 30) { vol = value; speaker_volume(); }
                    else ok = 0;

                    if (ok) { sprintf(msg, "%s = %s%d.%02d\r\n", name, (value < 0 && value > -1) ? "-" : "", F2(value)); xbee(msg); }
                    else xbee("Invalid command\r\n");
                }
            }
        }

        /* ---------------- 3. Read sensors -------------------------- */
        if (!cam_ok && !armed && ms - t_cam > 3000u) {     /* camera late? keep trying */
            t_cam = ms;
            cam_ok = cam_init(1, 1000);
            if (cam_ok) { xbee("Camera connected\r\n"); say(CLIP_CAM_OK); }
        }
        if (tof_ok) tof_read();
        if (cam_ok) { cam_read(); if (cam_new) { cam_new_vote = 1; cam_new_any = 1; } }
        if (ir_ok && (ms - t_ir) >= 100u &&
            (log_on || (armed && (state == S_CHECK || state == S_BLOW || state == S_VERIFY ||
                                  (state == S_LOOK && confirming))))) {
            t_ir = ms;
            ok = ir_read();
            if (ok && judging) { ir_n++; ir_yes += ir_flame; }       /* flame vote: IR */
            if (ok && state == S_LOOK && confirming) {
                if (ir_max - ir_avg > conf_heat) conf_heat = ir_max - ir_avg;   /* heat of this group */
                conf_irn++; conf_iry += ir_flame;                    /* IR flame votes */
            }
        }
        if (judging && cam_new_vote) {                              /* flame vote: camera */
            cam_new_vote = 0;
            cam_vn++; cam_vy += (ms - lit_near_t < 60u);    /* lit candle in front this frame */
        }

        /* ---------------- 4. Mission state machine ------------------ */
        w_cmd = 0; vx = 0;
        if (armed)
        {
            if (state != prev_state) {              /* just entered a state */
                prev_state = state;
                t_state = ms;
                t_ok = 0;
                vote_reset(); judging = 0;
                yaw_t = 0; dist_t = 0; dist_i = 0;
                if (state == S_LOOK) { cam_new = 0; confirming = 0; passed = 0; t_step = 0; }
                if (state != S_LOOK) {              /* the search prints its own lines */
                    sprintf(msg, "> %s\r\n", STATE_NAME[state]); xbee(msg);
                }
            }

            /* heading loop (PD): pixels from center -> rotation, used while
             * aligning and approaching */
            if ((state == S_ALIGN || state == S_APPROACH || state == S_BLOW || state == S_CREEP) && cam_fresh()) {
                e = (float)cam_err;
                if (absf(e) < STEER_DEAD) e = 0;    /* close enough: don't twitch */
                dt = (ms - yaw_t) / 1000.0f;
                d = (yaw_t && dt > 0 && dt < 0.5f) ? (e - yaw_prev) / dt : 0;
                yaw_prev = e; yaw_t = ms;
                w_cmd = clampf(-ykp * e - ykd * d, -YAW_MAX, YAW_MAX);
            }

            switch (state)
            {
            case S_LOOK:    /* spin smoothly; when a lit group shows up, stop and
                               watch it for lit_ms. It counts only if it stays lit. */
                t = -1;                             /* -1 = no new frame */
                if (cam_new) {
                    cam_new = 0;
                    /* count only when a lit candle has come near the middle of the
                     * view, so its whole group is in sight */
                    t = (ms - lit_near_t < 30u) ? cam_best : 0;
                }
                if (!confirming) {
                    /* turn scan_step ms, then hold still scan_look ms so the camera
                     * gets sharp frames (it misses candles while turning) */
                    if (!t_step) t_step = ms;
                    if (scan_look == 0 || ms - t_step < (uint32)scan_step) moveRobot(0, 0, scan_speed);
                    else {
                        stop();
                        if (ms - t_step >= (uint32)(scan_step + scan_look)) {
                            t_sweep += (uint32)scan_look;   /* only turning time counts */
                            t_step = ms;
                        }
                    }
                    if (t == 0 && ms - lit_near_t > 1000u) passed = 0;   /* the last group has left the middle (for 1 s) */
                    if (t > 0 && !passed) {         /* something lit: stop and watch it */
                        stop(); confirming = 1; t_conf = ms; conf_min = t; conf_heat = 0;
                        conf_irn = 0; conf_iry = 0;
                        if (scan_look > 0 && ms - t_step >= (uint32)scan_step) {   /* was already looking */
                            t_sweep += ms - t_step - (uint32)scan_step;
                        }
                        t_step = 0;
                        n_lit_f = 1; n_all_f = 1; t_last_lit = ms;
                    }
                } else {
                    stop();
                    /* a far candle drops out of some frames: count the frames it
                     * was seen lit, and only give up early after 0.5 s of nothing */
                    if (t >= 0) n_all_f++;
                    if (t > 0) { n_lit_f++; t_last_lit = ms; if (t > conf_min) conf_min = t; }
                    if (ms - t_last_lit > 500u) {   /* gone: not lit after all, spin on */
                        confirming = 0; t_sweep += ms - t_conf;
                        xbee("> not lit, moving on\r\n");
                    } else if (ms - t_conf >= (uint32)lit_ms) {    /* watched long enough */
                        confirming = 0; t_sweep += ms - t_conf;   /* pause doesn't count */
                        /* go if the camera saw it lit in half the frames, or in a
                         * fifth of them and the IR also felt a flame */
                        if (!(2 * n_lit_f >= n_all_f ||
                              (5 * n_lit_f >= n_all_f && conf_iry > 0))) {
                            sprintf(msg, "> not lit enough (camera %d/%d, IR %d/%d), moving on\r\n",
                                    n_lit_f, n_all_f, conf_iry, conf_irn); xbee(msg);
                            passed = 1;                 /* don't stop on this one again */
                            break;
                        }
                        sprintf(msg, "> camera lit %d/%d, IR flame %d/%d\r\n", n_lit_f, n_all_f, conf_iry, conf_irn); xbee(msg);
                        passed = 1;
                        t = conf_min;
                        /* priority = heat (IR, hottest first) + a little per lit
                         * candle, so far groups the IR can't feel go most-lit first.
                         * If the IR isn't reading, just the number of lit candles. */
                        t = ir_ok ? (conf_heat > 0 ? conf_heat : 0) + 10 * conf_min : conf_min * 100;
                        sprintf(msg, "> lit group of %d confirmed, heat %d\r\n", conf_min, t); xbee(msg);
                        /* phase 0: one full turn, remember the hottest group.
                         * phase 1: keep turning until one about that hot is in view. */
                        if (scan_phase == 0 && t > scan_best) scan_best = t;
                        if (hottest && scan_phase == 0) say(CLIP_FLAME_YES);   /* "Flame detected." */
                        if (!hottest || (scan_phase == 1 && 3 * t >= 2 * scan_best)) {   /* two-thirds as hot is fine (IR reading varies with aim) */
                            sprintf(msg, "GOING TO GROUP OF %d LIT (heat %d)\r\n", conf_min, t); xbee(msg);
                            say(CLIP_FOUND); cam_have = 0; roams = 0; target_one = 1; state = S_ALIGN;
                        }
                    }
                    break;
                }
                if (ms - t_search > GIVE_UP_MS) {
                    stop(); say(done ? CLIP_ALL_DONE : CLIP_GIVE_UP); xbee("GAVE UP\r\n"); state = S_DONE;
                } else if (scan_phase == 0 && ms - t_sweep > (uint32)sweep_ms) {   /* full turn done */
                    if (scan_best == 0) {               /* nothing lit seen from here */
                        stop();
                        if (roams < (done ? 2 : MAX_ROAMS)) {
                            roams++;
                            /* nothing lit: keep spinning in place and look again
                             * (no driving around) */
                            sprintf(msg, "> nothing lit, spinning again (%d of %d)\r\n", roams, done ? 2 : MAX_ROAMS); xbee(msg);
                            t_sweep = ms; t_step = 0; passed = 0;
                            break;
                        }
                        say(done ? CLIP_ALL_DONE : CLIP_GIVE_UP);
                        xbee(done ? "ALL OUT\r\n" : "GAVE UP\r\n");
                        state = S_DONE; break;
                    }
                    scan_phase = 1; t_sweep = ms; passed = 0;
                    sprintf(msg, "SWEEP DONE, HOTTEST GROUP HEAT %d\r\n", scan_best); xbee(msg);
                    say(CLIP_ALIGNING);             /* "Turning to face the candle." */
                } else if (scan_phase == 1 && scan_best > 1 && ms - t_sweep > (uint32)sweep_ms + 1000u) {
                    /* a whole turn without finding it again: take the next lit one */
                    xbee("> didn't find the hottest again, taking the next lit one\r\n");
                    scan_best = 1; passed = 0; say(CLIP_SEARCHING);   /* "Searching for a candle." */
                }
                break;

            case S_ROAM:                            /* drive along a gentle arc */
                moveRobot(ROAM_SPEED, 0, ROAM_TURN);
                if (ms - t_state > ROAM_MS + 500u * (roams - 1)) { stop(); scan_phase = 0; scan_best = 0; t_sweep = ms; state = S_LOOK; }
                break;


            case S_ALIGN:                           /* rotate until centered */
                if (!cam_fresh()) {                 /* wait a moment for the first lit frame */
                    stop();
                    if (ms - t_state > LOST_MS) {
                        say(CLIP_LOST); t_search = ms; scan_phase = 1; t_sweep = ms;
                        if (skip_center) { skip_center = 0; scan_phase = 0; scan_best = 0; }   /* fresh look around */
                        state = S_LOOK;
                    }
                    break;
                }
                moveRobot(0, 0, w_cmd);
                if (abs(cam_err) <= ALIGN_TOL_PX) { if (!t_ok) t_ok = ms; } else t_ok = 0;
                if (mode != 1 && t_ok && ms - t_ok > 400u) {      /* mode 1 keeps tracking */
                    stop();
                    say(CLIP_APPROACHING); state = S_APPROACH;
                }
                break;

            case S_APPROACH:
                if (!USE_TOF) {                     /* distance from the camera: box bottom */
                    if (!cam_fresh()) {
                        stop();
                        if (absf(ytarget - (float)cam_bot) < 80.0f) {  /* lost it up close: ask the IR */
                            xbee("> lost it up close, checking with the IR\r\n"); state = S_CHECK;
                        } else { say(CLIP_LOST); t_search = ms; scan_phase = 1; t_sweep = ms; state = S_LOOK; }
                        break;
                    }
                    e = ytarget - (float)cam_bot;   /* + = too far (bottom still above the target line) */
                    dt = (ms - dist_t) / 1000.0f;
                    d = 0;
                    if (dist_t && dt > 0 && dt < 0.5f) {
                        d = (e - dist_prev) / dt;
                        dist_i = (absf(e) < Y_I_ZONE) ? clampf(dist_i + dki * e * dt, -DIST_I_MAX, DIST_I_MAX) : 0;
                    }
                    dist_prev = e; dist_t = ms;
                    vx = clampf(dkp * e + dist_i + dkd * d, -DIST_MAX, cruise);
                    if (absf(e) <= Y_TOL_PX) { if (!t_ok) t_ok = ms; } else t_ok = 0;
                } else if (tof_sees_candle()) {     /* ToF version, for later */
                    e = (float)tof - target;        /* + = too far */
                    dt = (ms - dist_t) / 1000.0f;
                    d = 0;
                    if (dist_t && dt > 0 && dt < 0.5f) {
                        d = (e - dist_prev) / dt;
                        dist_i = (absf(e) < DIST_I_ZONE) ? clampf(dist_i + dki * e * dt, -DIST_I_MAX, DIST_I_MAX) : 0;
                    }
                    dist_prev = e; dist_t = ms;
                    vx = clampf(dkp * e + dist_i + dkd * d, -DIST_MAX, DIST_MAX);
                    if (absf(e) <= DIST_TOL_MM) { if (!t_ok) t_ok = ms; } else t_ok = 0;
                } else if (cam_fresh()) {
                    vx = cruise; dist_t = 0; t_ok = 0;
                } else {
                    stop(); say(CLIP_LOST); t_search = ms; scan_phase = 1; t_sweep = ms; state = S_LOOK; break;
                }
                moveRobot(vx, 0, w_cmd);
                if (t_ok && ms - t_ok > HOLD_MS) {
                    if (mode == 2) {                /* approach test: keep holding */
                        if (!said_hold) { say(CLIP_IN_POSITION); said_hold = 1; }
                    } else {
                        stop(); state = S_CREEP;    /* a little closer, then check */
                    }
                } else said_hold = 0;
                break;

            case S_BLOW:          /* fan on until the IR sees no flame, while turning to
                                     stay centered on the candles that are still lit */
                if (talking()) { stop(); t_state = ms; t_win = ms; vote_reset(); break; }
                fan_Write(1);
                judging = (ms - t_state > BLOW_MIN_MS - WINDOW_MS);  /* last window before min */
                /* part of the group went out (fewer lit candles for 0.5 s) but
                 * some are still lit: stop, go closer to the nearest lit one */
                /* the candle we followed hasn't been seen lit for 1.5 s but
                 * another one is lit: fan off, go up to that one */
                /* the lit candle we follow is clearly not at blowing distance
                 * (we slid onto a neighbor) for 1 s: fan off, drive up to it */
                if (cam_fresh() && (float)cam_bot < ytarget - Y_TOL_PX) {   /* farther than the line */
                    if (!t_far) t_far = ms;
                    if (ms - t_far > 1000u) {
                        fan_Write(0); stop();
                        xbee("> next lit one is farther, driving up to it\r\n");
                        say(CLIP_STILL_LIT); tries = 0; t_far = 0;
                        state = S_ALIGN; break;
                    }
                } else t_far = 0;
                if (cam_have && ms - cam_t > 1500u && cam_lit > 0) {
                    fan_Write(0); stop();
                    xbee("> this one is out, going to the next lit one\r\n");
                    say(CLIP_STILL_LIT); cam_have = 0; tries = 0;
                    state = S_ALIGN; break;
                }
                /* re-aim only if the lit candle nearest the fan is clearly off to
                 * the side (dead zone), and gently, so the fan's wind making the
                 * flame and box jitter doesn't make the robot twitch */
                if (cam_fresh() && abs(cam_err) > ALIGN_TOL_PX) moveRobot(0, 0, clampf(w_cmd, -BLOW_YAW_MAX, BLOW_YAW_MAX));
                else stop();
                /* every WINDOW_MS after the minimum blow time: judge the last
                 * window. Out -> fan off and verify. Or the time limit. */
                if (ms - t_state > BLOW_MIN_MS && ms - t_win > WINDOW_MS) {
                    t_win = ms;
                    if (!flame_lit("blowing") || ms - t_state > BLOW_MAX_MS) {
                        fan_Write(0); stop(); tries++;
                        sprintf(msg, "> fan off after %lu ms\r\n", (unsigned long)(ms - t_state)); xbee(msg);
                        say(CLIP_VERIFYING); state = S_VERIFY; break;
                    }
                    vote_reset();
                }
                break;

            case S_CREEP:       /* slowly straight in, still aimed at the one candle */
                moveRobot(CREEP_SPEED, 0, cam_fresh() ? w_cmd : 0);
                if (ms - t_state > (uint32)creep_ms) { stop(); state = S_CHECK; }
                break;

            case S_CHECK:                           /* up close: is it really lit? IR decides */
                stop();
                judging = (ms - t_state > 200u);    /* let the robot settle first */
                if (ms - t_state > 200u + WINDOW_MS) {
                    use_cam_vote = 1; t = flame_lit("up close"); use_cam_vote = 0;
                    if (t) {
                        tries = 0; say(CLIP_BLOWING); state = S_BLOW;
                    } else {
                        say(CLIP_ALREADY_OUT); false_lit++; target_one = 0; state = S_BACKUP;
                    }
                }
                break;

            case S_VERIFY:                          /* IR vote again */
                stop();
                /* wait HEAT_MS for the wick and glass to cool (they read hot for a
                 * second or two after the flame is out), then judge one window */
                judging = (ms - t_state > HEAT_MS);
                if (ms - t_state > HEAT_MS + WINDOW_MS && !talking()) {
                    if (!flame_lit("after blowing")) {
                        say_wait(CLIP_FLAME_OUT);
                        done++; false_lit = 0;
                        if (ms - lit_side_t < 1500u) {
                            /* another candle in this group is still lit: back up a
                             * little and go straight to it, no new search */
                            xbee("> another one here is still lit, going to it\r\n");
                            say(CLIP_NEXT); next_in_group = 1;
                        } else { target_one = 0; say(CLIP_BACKING_UP); }
                        state = S_BACKUP;
                    } else if (tries < BLOW_TRIES && cam_fresh() && cam_vy == 0) {
                        /* still lit, but not in front of the fan: go to it */
                        xbee("> still lit off to the side, going to it\r\n");
                        say(CLIP_STILL_LIT); cam_have = 0; state = S_ALIGN;
                    } else if (tries < BLOW_TRIES) { say(CLIP_STILL_LIT); state = S_BLOW; }
                    else { say(CLIP_BACKING_UP); state = S_BACKUP; }
                }
                break;

            case S_BACKUP:              /* finish talking, back up slowly, then turn away */
                if (talking()) { stop(); t_state = ms; break; }
                vx = -BACKUP_SPEED;
                moveRobot(vx, 0, 0);
                if (next_in_group && ms - t_state > 800u) {   /* short back-up, then the neighbor */
                    stop(); next_in_group = 0; cam_have = 0; target_one = 1; skip_center = 1;
                    t_search = ms; state = S_ALIGN; break;
                }
                if (ms - t_state > 1500u) { stop(); state = S_TURNAWAY; }
                break;

            case S_TURNAWAY:                /* short pause, then a gentle turn */
                if (ms - t_state < 500u) { stop(); break; }
                moveRobot(0, 0, scan_speed);         /* same slow speed as the search */
                if (ms - t_state > 2000u) {
                    stop(); cam_have = 0; t_search = ms;
                    if (false_lit >= 2) {           /* keeps finding candles that are out */
                        say(done ? CLIP_ALL_DONE : CLIP_GIVE_UP);
                        xbee(done ? "ALL OUT\r\n" : "GAVE UP\r\n");
                        state = S_DONE; break;
                    }
                    say(CLIP_NEXT);
                    scan_best = 0; scan_phase = 0; t_sweep = ms;   /* new sweep */
                    state = S_LOOK;
                }
                break;

            case S_DONE:
            default:
                stop();
                armed = 0;
                xbee("DONE\r\n");
                break;
            }
        }

        /* ---------------- 5. Telemetry ------------------------------ */
        if (armed || log_on) {
            sprintf(msg, "%lu,%s,%d,%d,%d,%d,%u,%d,%d,%d,%d,%d,%d\r\n",
                    (unsigned long)ms, armed ? STATE_NAME[state] : "-",
                    cam_n, cam_x, cam_bot, cam_err, tof, tof_valid,
                    ir_max, ir_avg, ir_flame, (int)vx, (int)w_cmd);
            xbee(msg);
        }
    }
}

/* [] END OF FILE */