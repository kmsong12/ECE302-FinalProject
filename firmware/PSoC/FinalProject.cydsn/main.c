/* ECE 302 Final Project: Omniwheel Candle Robot
 * Group 305: Sean Kim (sk3335), Joshua Song (js8604)
 *
 * Hardware: PWM_1..3 + M1..M3_INA/INB (wheels), I2C (AMG8833 0x69),
 * I2C_CAM (HUSKYLENS 2 0x50), UART_SPK (DFPlayer Pro), UART (XBee),
 * fan P5[0], Button SW2 P6[1].
 *
 * SW2 arms/disarms. 'x' at the start of a line is the kill switch.
 * Mode 1 align only, 2 align + approach and hold, 3 full mission.
 *
 * XBee commands (disarmed): show, mode <1-3>, say <n>, motor <1-3>,
 * spin, fwd, side, fan, ykp/ykd/dkp/dki/dkd <value>.
 *
 * Telemetry (armed): t_ms,state,n,x,bot,err,ir_max,ir_avg,flame,vx,w_cmd
 * Temperatures in 0.1 C. -1 = no fresh IR frame.
 */
#include "project.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ---------------- Voice clips (/NN.mp3 on the DFPlayer) ---------------- */
enum {
    CLIP_READY = 1, CLIP_SEARCHING = 2, CLIP_FOUND = 3, CLIP_ALIGNING = 4,
    CLIP_CHECKING_FLAME = 5, CLIP_FLAME_YES = 6, CLIP_FLAME_UNSURE = 7,
    CLIP_ALREADY_OUT = 8, CLIP_APPROACHING = 9, CLIP_IN_POSITION = 10,
    CLIP_BLOWING = 11, CLIP_VERIFYING = 12, CLIP_FLAME_OUT = 13,
    CLIP_STILL_LIT = 14, CLIP_NEXT = 15, CLIP_LOST = 16, CLIP_ALL_DONE = 17,
    CLIP_GIVE_UP = 18, CLIP_MOTOR1 = 21, CLIP_SPIN_LEFT = 24,
    CLIP_FORWARD = 26, CLIP_STRAFE = 28, CLIP_FAN_ON = 29, CLIP_CAM_OK = 33,
    CLIP_BACKING_UP = 37, CLIP_COUNT = 40
};
static const uint16_t CLIP_MS[CLIP_COUNT] = {   /* clip length in ms */
    0, 3553, 1489, 1228, 1646, 1437, 1384, 3187, 1776, 1280,
    1176, 1463, 1750, 1306, 2456, 1646, 2429, 2508, 3291, 2534,
    2142, 1097, 1097, 1097, 1202, 1202, 1332, 1358, 1437, 1097,
    1045, 1620, 1593, 1202, 1280, 1202, 1698, 1071, 1384, 1332 };

/* ---------------- Fixed settings ---------------- */
#define M1_SIGN        -1       /* M1 front (fan), M2 left, M3 right */
#define M2_SIGN        -1
#define M3_SIGN        -1
#define MIN_DUTY        180     /* PWM compare (of 999) */
#define MAX_DUTY        900
#define VOL             25

#define ADDR_CAM        0x50
#define ADDR_IR         0x69
#define CAM_ID_LIT      1       /* used only if a box has no class name */
#define CAM_ID_UNLIT    2

#define CENTER          340     /* camera x straight ahead of the fan (px) */
#define YTARGET         436.0f  /* box bottom row at the stop line (px) */
#define CRUISE          350.0f  /* top approach speed */
#define IRTEMP          50      /* flame if 4 hottest pixels average >= 50 C */
#define CREEP_MS        350u    /* drive this long past the stop line */
#define PAIR_MS         320     /* pivot ms per box width to a paired wick */
#define EDGE_PX         60      /* ignore boxes this close to the image edge */
#define LIT_MS          600u    /* watch a lit group this long before going */
#define SCAN_SPEED      150.0f
#define SCAN_STEP       300u    /* search: turn this long ... */
#define SCAN_LOOK       200u    /* ... then stop this long */
#define SWEEP_MS        8000u   /* turning time for one full turn */

#define CREEP_SPEED     200
#define BACKUP_SPEED    220
#define GIVE_UP_MS      45000u  /* search time per target */
#define MAX_ROAMS       1       /* extra empty sweeps before the first success */
#define LOST_MS         900u
#define ALIGN_TOL_PX    25
#define Y_TOL_PX        6
#define Y_I_ZONE        30.0f
#define HOLD_MS         600u
#define YAW_MAX         450.0f
#define DIST_MAX        420.0f
#define DIST_I_MAX      210.0f
#define FAN_PULSE_MS    4000u
#define LOCK_RADIUS     32
#define NEAR_PX         150
#define JUMP_PX         80
#define STEER_DEAD      10
#define WINDOW_MS       1500u
#define HEAT_MS         2000u   /* let the wick cool before judging */
#define BLOW_TRIES      3
#define LIT_SCORE       30      /* % of votes for "lit" */

/* ---------------- XBee-tunable ---------------- */
float ykp = 0.8f, ykd = 0.08f;               /* heading PD */
float dkp = 2.0f, dki = 0.4f, dkd = 0.3f;    /* approach PID */
int   mode = 3;

/* ---------------- State ---------------- */
enum { S_LOOK, S_ALIGN, S_APPROACH, S_BLOW, S_VERIFY,
       S_BACKUP, S_TURNAWAY, S_CHECK, S_CREEP, S_DONE, S_PAIR };
const char *STATE_NAME[] = { "SEARCH", "ALIGN", "APPROACH", "BLOW", "VERIFY",
                             "BACKUP", "TURNAWAY", "CHECK", "CREEP", "DONE", "PAIR" };

volatile uint32 ms = 0;
char msg[160];

uint8  ir_ok = 0, cam_ok = 0;
int    ir_max = -1, ir_avg = -1, ir_flame = -1;
uint32 ir_time = 0;

int    cam_n = 0, cam_x = 0, cam_w = 0, cam_err = 0, cam_bot = 0;
uint8  target_one = 0;          /* follow one candle instead of a group */
int    one_x = 0, one_bot = 0;
uint8  cam_have = 0;  uint32 cam_t = 0;
int    cam_best = 0;            /* most lit candles in one group */
static int locked, lock_x, lock_radius, lock_bottom;   /* aim held while blowing */
uint8  cam_new = 0;
uint32 lit_near_t = 0;
uint8  frame_lit = 0, frame_unlit = 0;
int    box_n = 0, box_x[8], box_w[8], box_c[8], box_b[8];   /* c: 1 lit, 2 unlit, +10 edge */

void tick(void) { ms++; }
void xbee(const char *s) { UART_PutString(s); }

#define H(v)   ((int)((v) * 100.0f + ((v) < 0 ? -0.5f : 0.5f)))
#define F2(v)  H(v) / 100, abs(H(v) % 100)

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
float absf(float v) { return v < 0 ? -v : v; }

int ir_invalid(void) { ir_max = ir_avg = ir_flame = -1; return 0; }
uint8 ir_fresh(void) { return ir_flame >= 0 && ms - ir_time < 250u; }

/* ---------------- I2C ---------------- */
int i2c_write(uint8 addr, uint8 reg, const uint8 *d, uint8 n)
{
    uint8 i, err = (I2C_MasterSendStart(addr, I2C_WRITE_XFER_MODE) != I2C_MSTR_NO_ERROR);
    if (!err) err = (I2C_MasterWriteByte(reg) != I2C_MSTR_NO_ERROR);
    for (i = 0; i < n && !err; i++) err = (I2C_MasterWriteByte(d[i]) != I2C_MSTR_NO_ERROR);
    I2C_MasterSendStop();
    return err ? -1 : 0;
}

int i2c_read(uint8 addr, uint8 reg, uint8 *d, uint8 n)
{
    uint8 i;
    if (i2c_write(addr, reg, 0, 0)) return -1;
    if (I2C_MasterSendStart(addr, I2C_READ_XFER_MODE) != I2C_MSTR_NO_ERROR) {
        I2C_MasterSendStop();
        return -1;
    }
    for (i = 0; i < n; i++) d[i] = I2C_MasterReadByte(i == n - 1 ? I2C_NAK_DATA : I2C_ACK_DATA);
    I2C_MasterSendStop();
    return 0;
}

/* ---------------- Motors ---------------- */
void setMotor(uint8 motor, float speed)     /* speed -1000..1000 */
{
    const int sign[3] = { M1_SIGN, M2_SIGN, M3_SIGN };
    uint8 ina = 0, inb = 0;
    uint16 pwm = 0;

    speed = clampf(speed, -1000, 1000) * sign[motor - 1];
    if (speed > 15) {
        ina = 1;
        pwm = (uint16)(MIN_DUTY + speed * (MAX_DUTY - MIN_DUTY) / 1000);
    } else if (speed < -15) {
        inb = 1;
        pwm = (uint16)(MIN_DUTY - speed * (MAX_DUTY - MIN_DUTY) / 1000);
    }
    switch (motor) {
    case 1: PWM_1_WriteCompare(0); M1_INA_Write(ina); M1_INB_Write(inb); PWM_1_WriteCompare(pwm); break;
    case 2: PWM_2_WriteCompare(0); M2_INA_Write(ina); M2_INB_Write(inb); PWM_2_WriteCompare(pwm); break;
    case 3: PWM_3_WriteCompare(0); M3_INA_Write(ina); M3_INB_Write(inb); PWM_3_WriteCompare(pwm); break;
    default: break;
    }
}

void stop(void) { setMotor(1, 0); setMotor(2, 0); setMotor(3, 0); }

/* Kiwi inverse kinematics: vx forward (fan), vy sideways, rot rotation */
void moveRobot(float vx, float vy, float rot)
{
    float m1, m2, m3, scale = 1000.0f;
    m1 = vy + rot;
    m2 = -0.866025f * vx - 0.5f * vy + rot;
    m3 =  0.866025f * vx - 0.5f * vy + rot;
    if (absf(m1) > scale) scale = absf(m1);
    if (absf(m2) > scale) scale = absf(m2);
    if (absf(m3) > scale) scale = absf(m3);
    setMotor(1, m1 * 1000.0f / scale);
    setMotor(2, m2 * 1000.0f / scale);
    setMotor(3, m3 * 1000.0f / scale);
}

/* ---------------- Watchdog: resets a frozen loop, keeps gains and arm state ---------------- */
#define SAVE_MAGIC 0xC0FFEE45u
typedef struct { uint32 magic; float ykp, ykd, dkp, dki, dkd; int mode, armed; } saved_t;
CY_NOINIT saved_t saved;

void settings_save(uint8 armed)
{
    saved.ykp = ykp; saved.ykd = ykd; saved.dkp = dkp; saved.dki = dki; saved.dkd = dkd;
    saved.mode = mode; saved.armed = armed; saved.magic = SAVE_MAGIC;
}

void settings_restore(void)
{
    ykp = saved.ykp; ykd = saved.ykd; dkp = saved.dkp; dki = saved.dki; dkd = saved.dkd;
    mode = saved.mode;
}

void wdelay(uint32 t)
{
    while (t > 50) { CyDelay(50); CyWdtClear(); t -= 50; }
    CyDelay(t); CyWdtClear();
}

/* ---------------- Speaker ---------------- */
uint32 say_end = 0;

void at(const char *cmd)
{
    UART_SPK_PutString(cmd);
    UART_SPK_PutString("\r\n");
    CyDelay(100);
}

void say(int clip)
{
    /* these steps stay silent */
    if (clip == CLIP_SEARCHING || clip == CLIP_LOST || clip == CLIP_BACKING_UP ||
        clip == CLIP_STILL_LIT || clip == CLIP_NEXT || clip == CLIP_GIVE_UP ||
        clip == CLIP_FLAME_UNSURE || clip == CLIP_VERIFYING ||
        clip == CLIP_CHECKING_FLAME) return;
    sprintf(msg, "AT+PLAYFILE=/%02d.mp3\r\n", clip);
    UART_SPK_PutString(msg);
    say_end = ms + CLIP_MS[clip];
    sprintf(msg, "say %d\r\n", clip);
    xbee(msg);
}

uint8 talking(void) { return (int32)(say_end - ms) > 0; }

/* ---------------- IR: AMG8833 ---------------- */
int ir_init(void)
{
    uint8 v = 0x00;
    if (i2c_write(ADDR_IR, 0x00, &v, 1)) return 0;   /* normal mode */
    v = 0x3F; i2c_write(ADDR_IR, 0x01, &v, 1);       /* reset */
    CyDelay(50);
    v = 0x00; i2c_write(ADDR_IR, 0x02, &v, 1);       /* 10 frames/s */
    CyDelay(120);
    return 1;
}

/* One frame in 16-byte reads. ir_max = average of the 4 hottest pixels.
 * Frames with a pixel outside 0..300 C or all zeros are glitches. */
int ir_read(void)
{
    uint8 raw[128];
    int i, j, k, t, sum = 0, top[4] = { -999, -999, -999, -999 };
    for (i = 0; i < 8; i++)
        if (i2c_read(ADDR_IR, 0x80 + 16 * i, raw + 16 * i, 16)) return ir_invalid();
    for (i = 0; i < 64; i++) {
        t = raw[2 * i] | ((raw[2 * i + 1] & 0x0F) << 8);
        if (t & 0x800) t -= 0x1000;
        t = t * 5 / 2;                                  /* 0.1 C */
        if (t < 0 || t > 3000) return ir_invalid();
        sum += t;
        for (j = 0; j < 4; j++)
            if (t > top[j]) { for (k = 3; k > j; k--) top[k] = top[k - 1]; top[j] = t; break; }
    }
    if (!sum) return ir_invalid();
    ir_max = (top[0] + top[1] + top[2] + top[3]) / 4;
    ir_avg = sum / 64;
    ir_time = ms;
    ir_flame = ir_max >= 10 * IRTEMP;
    return 1;
}

/* ---------------- Camera: HUSKYLENS 2 protocol over I2C ----------------
 * packet = 55 AA cmd algo len data... checksum. GET_RESULT 0x01 returns
 * INFO 0x1B (box count) then one BLOCK 0x1C per box, read 16 bytes at a time. */
uint8 pkt[64];  uint8 pkt_len = 0;
uint8 chunk[16]; uint8 chunk_pos = 16;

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
    chunk_pos = 16;
    pkt_len = 0;
    if (I2C_CAM_MasterSendStart(ADDR_CAM, I2C_CAM_WRITE_XFER_MODE) == I2C_CAM_MSTR_NO_ERROR) {
        for (i = 0; i < n; i++)
            if (I2C_CAM_MasterWriteByte(p[i]) != I2C_CAM_MSTR_NO_ERROR) break;
    }
    I2C_CAM_MasterSendStop();
}

uint8 cam_wait(uint8 want, uint32 timeout)      /* 1 = packet of type want arrived */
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
            if (pkt_len >= 6 && pkt_len == pkt[4] + 6) {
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

int cam_init(int tries_max, uint32 wait_ms)     /* KNOCK until the camera answers */
{
    uint8 d[14] = { 0 };
    int tries;
    for (tries = 0; tries < tries_max; tries++) {
        cam_send(0x00, d, 14);
        if (cam_wait(0x1A, wait_ms)) return 1;
    }
    return 0;
}

int box_class(int n)        /* class name in the packet: 1 lit, 2 unlit, 0 none */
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

/* Paired wick: signed gap to a lit neighbor in hundredths of a box width,
 * stored after 3 consistent frames. */
static int pair_gap, candidate_gap, pair_hits, pair_x, pair_b;
static uint32 pair_seen;
static void clear_pair(void) { pair_gap = candidate_gap = pair_hits = 0; }
static void note_pair(int x, int b, int width)
{
    int j, dx, w, gap, best = 0;
    if (width < 10) return;
    for (j = 0; j < box_n; ++j) {
        if (box_c[j] != 1 || box_w[j] < 10) continue;
        dx = box_x[j] - x;
        w = (width + box_w[j]) / 2;
        if (abs(box_b[j] - b) > w / 2 || abs(width - box_w[j]) > w / 2) continue;
        gap = 100 * dx / w;
        if (abs(gap) < 70 || abs(gap) > 210) continue;
        if (!best || abs(gap) < abs(best)) best = gap;
    }
    if (!best) { pair_hits = 0; return; }
    if (ms - pair_seen > 300u || abs(best - candidate_gap) > 35) pair_hits = 0;
    candidate_gap = best; pair_seen = ms;
    if (pair_hits < 3) ++pair_hits;
    if (pair_hits == 3) { pair_gap = best; pair_x = x; pair_b = b; }
}

/* Read boxes. Lit boxes closer than 1.3 widths form a group. Pick the
 * group (or single candle when target_one) to follow. */
void cam_read(void)
{
    int total, i, j, t, x, w, id, b;
    int lx[8], lw[8], lb[8], nl = 0;
    int g_n[8], g_sum[8], g_w[8], g_b[8], ng = 0;
    int best = -1, score, best_score = 99999;
    cam_new = frame_lit = frame_unlit = 0;
    cam_send(0x01, 0, 0);
    if (!cam_wait(0x1B, 150) || pkt[4] < 8) return;
    total = pkt[11] | (pkt[12] << 8);
    box_n = 0;
    for (i = 0; i < total && i < 8; i++) {
        if (!cam_wait(0x1C, 40) || pkt[4] < 10) return;
        id = pkt[5];
        x = (int16)(pkt[7] | (pkt[8] << 8));
        w = (int16)(pkt[11] | (pkt[12] << 8));
        b = (int16)(pkt[9] | (pkt[10] << 8)) + (int16)(pkt[13] | (pkt[14] << 8)) / 2;  /* bottom */
        t = box_class(pkt[4]);
        if (t == 0) t = (id == CAM_ID_LIT) ? 1 : (id == CAM_ID_UNLIT ? 2 : 0);
        box_x[box_n] = x; box_w[box_n] = w; box_c[box_n] = t; box_b[box_n] = b; box_n++;
        if (w < 10) continue;
        if (x < EDGE_PX || x > 640 - EDGE_PX) { box_c[box_n - 1] += 10; continue; }
        if (t == 2 && abs(x - CENTER) < NEAR_PX) frame_unlit = 1;
        if (t == 1) {
            if (abs(x - CENTER) < NEAR_PX) { frame_lit = 1; lit_near_t = ms; }
            for (j = nl; j > 0 && lx[j - 1] > x; j--) { lx[j] = lx[j - 1]; lw[j] = lw[j - 1]; lb[j] = lb[j - 1]; }
            lx[j] = x; lw[j] = w; lb[j] = b; nl++;
        }
    }
    cam_new = 1;
    if (locked) {           /* only the locked spot votes; a missing box never votes out */
        cam_n = frame_lit = frame_unlit = 0;
        for (i = 0; i < box_n; ++i) {
            if (box_w[i] < 10 || abs(box_x[i] - lock_x) > lock_radius ||
                abs(box_b[i] - lock_bottom) > JUMP_PX) continue;
            if (box_c[i] == 1) {
                frame_lit = 1; cam_n = 1; cam_x = box_x[i]; cam_bot = box_b[i];
                cam_err = cam_x - CENTER; cam_t = ms;
            } else if (box_c[i] == 2) frame_unlit = 1;
        }
        return;
    }
    for (i = 0; i < nl; i++) {
        t = (i > 0 && lw[i - 1] > lw[i]) ? lw[i - 1] : lw[i];
        if (i > 0 && (lx[i] - lx[i - 1]) * 10 < 13 * t) {
            g_n[ng - 1]++; g_sum[ng - 1] += lx[i];
            if (lw[i] > g_w[ng - 1]) g_w[ng - 1] = lw[i];
            if (lb[i] > g_b[ng - 1]) g_b[ng - 1] = lb[i];
        } else {
            g_n[ng] = 1; g_sum[ng] = lx[i]; g_w[ng] = lw[i]; g_b[ng] = lb[i]; ng++;
        }
    }
    cam_best = 0;
    for (i = 0; i < ng; i++) {
        if (g_n[i] > cam_best) cam_best = g_n[i];
        x = g_sum[i] / g_n[i];
        score = cam_have ? abs(x - cam_x) : -(g_n[i] * 1000 + g_w[i]);
        if (score < best_score) { best_score = score; best = i; }
    }
    if (target_one) {
        /* keep the box nearest the last x and bottom; skip a jump toward the stored neighbor */
        t = -1; best_score = 99999;
        for (i = 0; i < nl; i++) {
            if (cam_have && pair_gap && (lx[i] - one_x) * pair_gap > 0 &&
                200 * abs(lx[i] - one_x) > abs(pair_gap) * lw[i]) continue;
            score = cam_have ? abs(lx[i] - one_x) + abs(lb[i] - one_bot)
                             : abs(lx[i] - CENTER) - lb[i] / 4;
            if (score < best_score) { best_score = score; t = i; }
        }
        if (t >= 0 && cam_have && best_score > JUMP_PX) t = -1;
        cam_n = 0;
        if (t >= 0) {
            cam_n = 1; one_x = cam_x = lx[t]; cam_w = lw[t]; one_bot = cam_bot = lb[t];
            note_pair(one_x, one_bot, cam_w);
            cam_err = cam_x - CENTER;
            cam_have = 1; cam_t = ms;
        }
        return;
    }
    cam_n = 0;
    if (best >= 0) {
        cam_n = g_n[best];
        cam_x = g_sum[best] / g_n[best];
        cam_w = g_w[best];
        cam_bot = g_b[best];
        t = 0; best_score = 99999;
        for (i = 0; i < nl; ++i) {          /* nearest the middle, then closest */
            score = abs(lx[i] - CENTER) - lb[i] / 4;
            if (score < best_score) { best_score = score; t = i; }
        }
        one_x = lx[t]; one_bot = lb[t];
        note_pair(one_x, one_bot, lw[t]);
        cam_err = cam_x - CENTER;
        cam_have = 1;
        cam_t = ms;
    }
}

uint8 cam_fresh(void) { return cam_have && (ms - cam_t) < LOST_MS; }

/* ---------------- Flame votes ---------------- */
int ir_n = 0, ir_yes = 0, cam_vn = 0, cam_vy = 0, cam_out = 0;
uint32 last_out = 0;
uint8 judging = 0;

void vote_reset(void) { ir_n = ir_yes = cam_vn = cam_vy = cam_out = 0; }

/* Lit if either sensor votes lit often enough. "Out" needs recent
 * negative evidence; otherwise unknown counts as lit. */
uint8 flame_lit(const char *where)
{
    int heat = ir_n ? 100 * ir_yes / ir_n : 0;
    int vision = cam_vn ? 100 * cam_vy / cam_vn : 0;
    int sc = heat > vision ? heat : vision;
    int known = (ir_n >= 3 && ir_fresh()) || (cam_out >= 3 && ms - last_out < 500u);
    sprintf(msg, "> %s: score %d (IR %d/%d, camera %d/%d, unlit %d) -> %s\r\n",
            where, sc, ir_yes, ir_n, cam_vy, cam_vn, cam_out,
            sc >= LIT_SCORE ? "LIT" : (known ? "out" : "unknown"));
    xbee(msg);
    return sc >= LIT_SCORE || !known;
}

/* ============================== MAIN ============================== */
int main(void)
{
    uint8 armed = 0, btn_last = 1, btn;
    int state = S_LOOK, prev_state = -1;
    uint32 t_state = 0, search_used = 0, last_loop = 0, t_ok = 0, t_ir = 0, t_btn = 0, t_cam = 0;
    uint8 said_hold = 0;
    int scan_best = 0, scan_phase = 0, roams = 0, false_lit = 0;
    int confirming = 0, passed = 0, conf_min = 0, conf_heat = 0, conf_irn = 0, conf_iry = 0;
    int n_lit_f = 0, n_all_f = 0;
    uint32 t_step = 0, t_last_lit = 0, t_conf = 0, fan_start = 0, t_sweep = 0, pivot_ms = 0;
    int pulse_active = 0, paired_shot = 0, pivot_sign = 0;
    int tries = 0, done = 0;
    float w_cmd = 0, vx = 0, e, d, dt;
    float yaw_prev = 0, dist_prev = 0, dist_i = 0;
    uint32 yaw_t = 0, dist_t = 0;
    char c, rx_buf[32], *name, *arg, *end;
    uint8 rx_len = 0, ok, wd_reset;
    float value;
    int m, t;

    /* ---------- start-up ---------- */
    wd_reset = (CyResetStatus & CY_RESET_WD) && saved.magic == SAVE_MAGIC;
    if (wd_reset) settings_restore();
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
    wdelay(1200);                                   /* speaker and sensors boot */
    at("AT+PROMPT=OFF"); at("AT+AMP=ON"); at("AT+PLAYMODE=3");
    sprintf(msg, "AT+VOL=%d", VOL); at(msg);
    ir_ok  = ir_init();
    cam_ok = cam_init(3, 2000);
    sprintf(msg, "\r\nCandle robot ready, DISARMED. IR%c Cam%c\r\n", ir_ok ? '+' : '-', cam_ok ? '+' : '-');
    xbee(msg);
    if (wd_reset && saved.armed) {                  /* froze while running: keep searching */
        xbee("RESTARTED AFTER A FREEZE (watchdog), searching again\r\n");
        armed = 1; t_sweep = ms;
        say(CLIP_SEARCHING);
    } else say(CLIP_READY);

    for (;;)
    {
        CyWdtClear();
        settings_save(armed);

        /* ---------------- 1. SW2 arm/disarm (250 ms debounce) ---------------- */
        btn = Button_Read();
        if (btn != btn_last && (ms - t_btn) < 250u) btn = btn_last;
        if (btn != btn_last) t_btn = ms;
        if (btn == 0 && btn_last == 1) {
            if (armed) {
                armed = 0;
                stop(); fan_Write(0);
                xbee("DISARMED\r\n");
            } else {
                armed = 1;
                state = S_LOOK; prev_state = -1;
                search_used = 0; done = 0; cam_have = 0;
                scan_best = 0; scan_phase = 0; roams = 0; false_lit = 0; t_sweep = ms; target_one = 0;
                xbee("ARMED\r\nt_ms,state,n,x,bot,err,ir_max,ir_avg,flame,vx,w_cmd\r\n");
                say(CLIP_SEARCHING);
            }
        }
        btn_last = btn;

        /* ---------------- 2. XBee commands ---------------- */
        if (UART_GetRxBufferSize() > 0) {
            c = UART_GetChar();
            if (c == 'x' && rx_len == 0) {          /* kill switch */
                armed = 0;
                stop(); fan_Write(0);
                xbee("KILL SWITCH\r\n");
            } else if (c != '\r' && c != '\n') {
                if (rx_len < sizeof(rx_buf) - 1) rx_buf[rx_len++] = c;
                else { rx_len = 0; xbee("Command too long\r\n"); }
            } else if (rx_len > 0) {
                rx_buf[rx_len] = '\0';
                rx_len = 0;
                name = strtok(rx_buf, " ");
                arg = strtok(NULL, " ");
                value = 0;
                end = arg;
                if (arg != NULL) value = (float)strtod(arg, &end);
                ok = (arg != NULL && end != arg);

                if (name == NULL) {
                } else if (strcmp(name, "show") == 0) {
                    if (ir_ok) ir_read(); else ir_invalid();
                    sprintf(msg, "mode=%d ykp=%d.%02d ykd=%d.%02d dkp=%d.%02d dki=%d.%02d dkd=%d.%02d\r\n",
                            mode, F2(ykp), F2(ykd), F2(dkp), F2(dki), F2(dkd));
                    xbee(msg);
                    sprintf(msg, "IR %d (max %d avg %d)  Cam %d (n %d x %d w %d)\r\n",
                            ir_fresh(), ir_max, ir_avg, cam_ok, cam_n, cam_x, cam_w);
                    xbee(msg);
                } else if (armed) {
                    xbee("Disarm first\r\n");
                } else if (strcmp(name, "spin") == 0) {
                    say(CLIP_SPIN_LEFT); moveRobot(0, 0, 500); wdelay(1200); stop();
                } else if (strcmp(name, "fwd") == 0) {
                    say(CLIP_FORWARD); moveRobot(500, 0, 0); wdelay(1200); stop();
                } else if (strcmp(name, "side") == 0) {
                    say(CLIP_STRAFE); moveRobot(0, 500, 0); wdelay(1200); stop();
                } else if (strcmp(name, "fan") == 0) {
                    say(CLIP_FAN_ON); fan_Write(1); wdelay(FAN_PULSE_MS); fan_Write(0);
                } else {
                    if (!ok) {}
                    else if (strcmp(name, "mode") == 0 && value >= 1 && value <= 3) mode = (int)value;
                    else if (strcmp(name, "say") == 0 && value >= 1 && value < CLIP_COUNT) say((int)value);
                    else if (strcmp(name, "motor") == 0 && value >= 1 && value <= 3) {
                        m = (int)value;
                        say(CLIP_MOTOR1 + m - 1);
                        setMotor(m, 600);  wdelay(1000);
                        setMotor(m, -600); wdelay(1000);
                        setMotor(m, 0);
                    }
                    else if (strcmp(name, "ykp") == 0 && value >= 0 && value <= 20) ykp = value;
                    else if (strcmp(name, "ykd") == 0 && value >= 0 && value <= 5) ykd = value;
                    else if (strcmp(name, "dkp") == 0 && value >= 0 && value <= 20) dkp = value;
                    else if (strcmp(name, "dki") == 0 && value >= 0 && value <= 10) dki = value;
                    else if (strcmp(name, "dkd") == 0 && value >= 0 && value <= 5) dkd = value;
                    else ok = 0;

                    if (ok) { sprintf(msg, "%s = %d.%02d\r\n", name, F2(value)); xbee(msg); }
                    else xbee("Invalid command\r\n");
                }
            }
        }

        /* ---------------- 3. Sensors ---------------- */
        if (!cam_ok && !armed && ms - t_cam > 3000u) {
            t_cam = ms;
            cam_ok = cam_init(1, 1000);
            if (cam_ok) { xbee("Camera connected\r\n"); say(CLIP_CAM_OK); }
        }
        /* hold the aim point while creeping, checking, blowing and verifying */
        if (armed && (state == S_CREEP || state == S_CHECK ||
                      state == S_BLOW || state == S_VERIFY)) {
            if (!locked) {
                locked = 1; lock_x = one_x; lock_bottom = one_bot;
                lock_radius = cam_w / 2;
                if (lock_radius < 14) lock_radius = 14;
                if (lock_radius > LOCK_RADIUS) lock_radius = LOCK_RADIUS;
                sprintf(msg, "> LOCK x=%d bottom=%d radius=%d\r\n", lock_x, lock_bottom, lock_radius);
                xbee(msg);
            }
        } else locked = 0;
        if (cam_ok && !(armed && state == S_PAIR)) cam_read();
        else cam_new = 0;
        if (ir_ok && (ms - t_ir) >= 100u &&
            armed && (state == S_CHECK || state == S_BLOW || state == S_VERIFY ||
                      (state == S_LOOK && confirming))) {
            t_ir = ms;
            ok = ir_read();
            if (ok && judging) { ir_n++; ir_yes += ir_flame; }
            if (ok && state == S_LOOK && confirming) {
                if (ir_max - ir_avg > conf_heat) conf_heat = ir_max - ir_avg;
                conf_irn++; conf_iry += ir_flame;
            }
        }
        if (judging && cam_new) {
            cam_vn++;
            if (frame_lit) cam_vy++;
            else if (frame_unlit) { cam_out++; last_out = ms; }
        }

        /* ---------------- 4. Mission state machine ---------------- */
        w_cmd = 0; vx = 0;
        if (armed)
        {
            if (prev_state == S_LOOK) search_used += ms - last_loop;
            last_loop = ms;
            if (state != prev_state) {
                prev_state = state;
                pulse_active = 0;
                t_state = ms;
                t_ok = 0;
                vote_reset(); judging = 0;
                yaw_t = 0; dist_t = 0; dist_i = 0;
                if (state == S_LOOK) { clear_pair(); paired_shot = 0; target_one = 0; cam_new = 0; confirming = 0; passed = 0; t_step = 0; }
                else { sprintf(msg, "> %s\r\n", STATE_NAME[state]); xbee(msg); }
            }

            /* heading PD on the camera x error */
            if ((state == S_ALIGN || state == S_APPROACH) && cam_fresh()) {
                e = (float)cam_err;
                if (absf(e) < STEER_DEAD) e = 0;
                dt = (ms - yaw_t) / 1000.0f;
                d = (yaw_t && dt > 0 && dt < 0.5f) ? (e - yaw_prev) / dt : 0;
                yaw_prev = e; yaw_t = ms;
                w_cmd = clampf(-ykp * e - ykd * d, -YAW_MAX, YAW_MAX);
            }

            switch (state)
            {
            case S_LOOK:    /* turn and pause; stop to watch a lit group near the middle */
                t = -1;
                if (cam_new) {
                    cam_new = 0;
                    t = (ms - lit_near_t < 30u) ? cam_best : 0;
                }
                if (!confirming) {
                    if (!t_step) t_step = ms;
                    if (ms - t_step < SCAN_STEP) moveRobot(0, 0, SCAN_SPEED);
                    else {
                        stop();
                        if (ms - t_step >= SCAN_STEP + SCAN_LOOK) {
                            t_sweep += SCAN_LOOK;           /* only turning time counts */
                            t_step = ms;
                        }
                    }
                    if (t == 0 && ms - lit_near_t > 1000u) passed = 0;
                    if (t > 0 && !passed) {
                        stop(); clear_pair(); confirming = 1; t_conf = ms; conf_min = t; conf_heat = 0;
                        conf_irn = 0; conf_iry = 0;
                        if (ms - t_step >= SCAN_STEP) t_sweep += ms - t_step - SCAN_STEP;
                        t_step = 0;
                        n_lit_f = 1; n_all_f = 1; t_last_lit = ms;
                    }
                } else {
                    stop();
                    if (t >= 0) n_all_f++;
                    if (t > 0) { n_lit_f++; t_last_lit = ms; if (t > conf_min) conf_min = t; }
                    if (ms - t_last_lit > 500u) {
                        confirming = 0; t_sweep += ms - t_conf;
                        xbee("> not lit, moving on\r\n");
                    } else if (ms - t_conf >= LIT_MS) {
                        confirming = 0; t_sweep += ms - t_conf;
                        /* go if lit in half the frames, or a fifth plus an IR flame */
                        if (!(2 * n_lit_f >= n_all_f ||
                              (5 * n_lit_f >= n_all_f && conf_iry > 0))) {
                            sprintf(msg, "> not lit enough (camera %d/%d, IR %d/%d), moving on\r\n",
                                    n_lit_f, n_all_f, conf_iry, conf_irn); xbee(msg);
                            passed = 1;
                            break;
                        }
                        passed = 1;
                        t = conf_irn ? (conf_heat > 0 ? conf_heat : 0) + 10 * conf_min : conf_min * 100;
                        if (scan_phase == 0 && t > scan_best) scan_best = t;
                        sprintf(msg, "GOING TO GROUP OF %d LIT (camera %d/%d, IR %d/%d)\r\n",
                                conf_min, n_lit_f, n_all_f, conf_iry, conf_irn); xbee(msg);
                        say(CLIP_FOUND); cam_have = 0;
                        if (pair_gap && ms - pair_seen < 350u) {
                            one_x = pair_x; one_bot = pair_b; cam_have = 1;
                        } else clear_pair();
                        roams = 0; target_one = 1; state = S_ALIGN;
                    }
                    break;
                }
                if (search_used >= GIVE_UP_MS) {
                    stop(); say(CLIP_GIVE_UP); xbee("SEARCH TIMEOUT\r\n"); state = S_DONE;
                } else if (scan_phase == 0 && ms - t_sweep > SWEEP_MS) {    /* full turn, nothing lit */
                    if (scan_best == 0) {
                        stop();
                        if (roams < (done ? 0 : MAX_ROAMS)) {
                            roams++;
                            xbee("> nothing lit, spinning again\r\n");
                            t_sweep = ms; t_step = 0; passed = 0;
                            break;
                        }
                        say(done ? CLIP_ALL_DONE : CLIP_GIVE_UP);
                        xbee(done ? "ALL OUT\r\n" : "GAVE UP\r\n");
                        state = S_DONE; break;
                    }
                    scan_phase = 1; t_sweep = ms; passed = 0;
                    say(CLIP_ALIGNING);
                } else if (scan_phase == 1 && scan_best > 1 && ms - t_sweep > SWEEP_MS + 1000u) {
                    scan_best = 1; passed = 0; say(CLIP_SEARCHING);
                }
                break;

            case S_ALIGN:
                if (!cam_fresh()) {
                    stop();
                    if (ms - t_state > LOST_MS) {
                        say(CLIP_LOST); scan_phase = 1; t_sweep = ms;
                        state = S_LOOK;
                    }
                    break;
                }
                if (pair_gap && (!cam_new || !cam_n)) { stop(); t_ok = 0; break; }
                moveRobot(0, 0, w_cmd);
                if (abs(cam_err) <= ALIGN_TOL_PX) { if (!t_ok) t_ok = ms; } else t_ok = 0;
                if (mode != 1 && t_ok && ms - t_ok > 400u) {        /* mode 1 keeps tracking */
                    stop();
                    say(CLIP_APPROACHING); state = S_APPROACH;
                }
                break;

            case S_APPROACH:    /* PID on the box bottom row */
                if (!cam_fresh()) {
                    stop();
                    if (absf(YTARGET - (float)cam_bot) < 80.0f) {
                        xbee("> lost it up close, checking\r\n"); state = S_CHECK;
                    } else { say(CLIP_LOST); scan_phase = 1; t_sweep = ms; state = S_LOOK; }
                    break;
                }
                if (pair_gap && (!cam_new || !cam_n)) { stop(); t_ok = 0; break; }
                e = YTARGET - (float)cam_bot;
                dt = (ms - dist_t) / 1000.0f;
                d = 0;
                if (dist_t && dt > 0 && dt < 0.5f) {
                    d = (e - dist_prev) / dt;
                    dist_i = (absf(e) < Y_I_ZONE) ? clampf(dist_i + dki * e * dt, -DIST_I_MAX, DIST_I_MAX) : 0;
                }
                dist_prev = e; dist_t = ms;
                vx = clampf(dkp * e + dist_i + dkd * d, -DIST_MAX, CRUISE);

                if (absf(e) <= Y_TOL_PX) { if (!t_ok) t_ok = ms; } else t_ok = 0;
                moveRobot(vx, 0, w_cmd);
                if (t_ok && ms - t_ok > HOLD_MS) {
                    if (mode == 2) {                /* mode 2 holds position */
                        if (!said_hold) { say(CLIP_IN_POSITION); said_hold = 1; }
                    } else {
                        stop(); state = S_CREEP;
                    }
                } else said_hold = 0;
                break;

            case S_CREEP:
                moveRobot(CREEP_SPEED, 0, 0);
                if (ms - t_state > CREEP_MS) { stop(); state = S_CHECK; }
                break;

            case S_CHECK:       /* confirm the flame before blowing */
                stop();
                judging = (ms - t_state > 200u);
                if (ms - t_state > 200u + WINDOW_MS) {
                    if (flame_lit("up close")) {
                        tries = 0; say(CLIP_BLOWING); state = S_BLOW;
                    } else {
                        say(CLIP_ALREADY_OUT); false_lit++; target_one = 0;
                        state = pair_gap && !paired_shot ? S_PAIR : S_BACKUP;
                    }
                }
                break;

            case S_BLOW:
                stop();
                if (!pulse_active) {
                    if (talking()) break;
                    fan_Write(1); fan_start = ms; pulse_active = 1;
                }
                if (ms - fan_start >= FAN_PULSE_MS) {
                    fan_Write(0); pulse_active = 0; tries++;
                    sprintf(msg, "> fan off, attempt %d\r\n", tries); xbee(msg);
                    say(CLIP_VERIFYING); state = S_VERIFY;
                }
                break;

            case S_VERIFY:      /* wait for the wick to cool, then vote */
                stop();
                judging = (ms - t_state > HEAT_MS);
                if (ms - t_state > HEAT_MS + WINDOW_MS && !talking()) {
                    if (!flame_lit("after blowing")) {
                        say(CLIP_FLAME_OUT); tries = 0;
                        done++; search_used = 0; false_lit = 0;
                        state = pair_gap && !paired_shot ? S_PAIR : S_BACKUP;
                    } else if (tries < BLOW_TRIES) {
                        if (cam_vy || ir_yes) say(CLIP_STILL_LIT);
                        state = S_BLOW;
                    } else if (pair_gap && !paired_shot && !cam_vy && ir_yes) {
                        xbee("> IR still hot, trying the stored neighbor\r\n");   /* neighbor may heat the array */
                        state = S_PAIR;
                    } else {
                        xbee("> unresolved, back up and rescan\r\n");
                        say(CLIP_BACKING_UP); state = S_BACKUP;
                    }
                }
                break;

            case S_PAIR:        /* open-loop pivot to the stored neighbor, then blow */
                if (!paired_shot) {
                    pivot_ms = (uint32)clampf(PAIR_MS * abs(pair_gap) / 100.0f, 120, 650);
                    pivot_sign = pair_gap > 0 ? -1 : 1;
                    sprintf(msg, "> pair gap=%d turn=%d ms=%lu\r\n",
                            pair_gap, pivot_sign, (unsigned long)pivot_ms); xbee(msg);
                    paired_shot = 1; clear_pair(); tries = 0;
                    t_state = ms;
                }
                if (ms - t_state < pivot_ms) {
                    w_cmd = pivot_sign * SCAN_SPEED; moveRobot(0, 0, w_cmd);
                } else {
                    stop(); cam_have = 0; cam_n = 0;
                    one_x = CENTER; one_bot = lock_bottom;
                    state = S_BLOW;
                }
                break;

            case S_BACKUP:
                if (talking()) { stop(); t_state = ms; break; }
                vx = -BACKUP_SPEED;
                moveRobot(vx, 0, 0);
                if (ms - t_state > 800u && target_one && tries < BLOW_TRIES && cam_new && frame_lit) {
                    stop(); cam_have = 0; target_one = 0;      /* something here is still lit */
                    scan_best = scan_phase = 0; t_sweep = ms;
                    xbee("> reacquire group\r\n"); state = S_LOOK; break;
                }
                if (ms - t_state > 1500u) { stop(); target_one = 0; cam_have = 0; state = S_TURNAWAY; }
                break;

            case S_TURNAWAY:
                if (ms - t_state < 500u) { stop(); break; }
                moveRobot(0, 0, SCAN_SPEED);
                if (ms - t_state > 2000u) {
                    stop(); cam_have = 0;
                    if (false_lit >= 2) {
                        say(done ? CLIP_ALL_DONE : CLIP_GIVE_UP);
                        xbee(done ? "ALL OUT\r\n" : "GAVE UP\r\n");
                        state = S_DONE; break;
                    }
                    say(CLIP_NEXT);
                    scan_best = 0; scan_phase = 0; t_sweep = ms;
                    state = S_LOOK;
                }
                break;

            case S_DONE:
            default:
                stop(); fan_Write(0);
                armed = 0;
                xbee("DONE\r\n");
                break;
            }
        }

        /* ---------------- 5. Telemetry ---------------- */
        if (armed) {
            if (!ir_fresh()) ir_invalid();
            sprintf(msg, "%lu,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d\r\n",
                    (unsigned long)ms, STATE_NAME[state],
                    cam_n, cam_x, cam_bot, cam_err,
                    ir_max, ir_avg, ir_flame, (int)vx, (int)w_cmd);
            xbee(msg);
        }
    }
}
