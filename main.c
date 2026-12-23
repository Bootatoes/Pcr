#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspdebug.h>
#include <pspgu.h>
#include <psppower.h>
#include <stdio.h>
#include <stdarg.h>
#include "sim.h"

PSP_MODULE_INFO("PixelDrag", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define RGB(r,g,b) (0xff000000u | ((b)<<16) | ((g)<<8) | (r))

static unsigned int __attribute__((aligned(16))) list[262144];
typedef struct { unsigned int c; short x, y, z; } Vtx;

#define VMAX 8192
static Vtx *vb;
static int vn = 0, ox = 0, oy = 0; /* ox, oy: screen shake */

static void flush(void) {
    if (vn) sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, vn, 0, vb);
    vn = 0;
}
static void begin(void) { vb = sceGuGetMemory(VMAX * sizeof(Vtx)); vn = 0; }
static void rect(int x, int y, int w, int h, unsigned int c) {
    if (w <= 0 || x >= 480 || x + w <= 0) return;
    if (vn + 2 > VMAX) { flush(); begin(); }
    x += ox; y += oy;
    vb[vn++] = (Vtx){c, x, y, 0};
    vb[vn++] = (Vtx){c, x + w, y + h, 0};
}

static const char *art[11] = {
 "..........KKKKKKKKKK............",
 ".........KHHHHHHHHHHK...........",
 "........KBWWWWKBKWWWBK..........",
 "KKK....KBWWWWWKBKWWWWBK.........",
 "KHHK..KBWWWWWWKBKWWWWWBKK.......",
 ".KBKKKBBBBBBBBBBBBBBBBBBBKKKKK..",
 ".KHHHHHHHHHHHHHHHHHHHHHHHHHHHHK.",
 "KRBBBBBBBBBBBBBKKBBBBBBBBBBBBYYK",
 "KRBBBBBBBBBBBBBBBBBBBBBBBBBBBBYK",
 "KDDDDDDDDDDDDDDDDDDDDDDDDDDDDDDK",
 ".KKKKKKKKKKKKKKKKKKKKKKKKKKKKKK." };

static const char *hatch[11] = {
 "................................",
 ".....KKKKKKKKKKKKKK.............",
 "....KHHHHHHHHHHHHHHK............",
 "...KBWWWWWWKBKWWWWWBK...........",
 "..KBWWWWWWWKBKWWWWWWBK..........",
 ".KBBBBBBBBBBBBBBBBBBBBKKKKKK....",
 ".KHHHHHHHHHHHHHHHHHHHHHHHHHHKK..",
 "KRBBBBBBBBBBBBBKKBBBBBBBBBBBYYK.",
 "KRBBBBBBBBBBBBBBBBBBBBBBBBBBBBK.",
 "KDDDDDDDDDDDDDDDDDDDDDDDDDDDDDK.",
 ".KKKKKKKKKKKKKKKKKKKKKKKKKKKKK.." };

static void disc(int cx, int cy, int r, unsigned int c) {
    int dy, w;
    for (dy = -r; dy < r; dy++) {
        for (w = r; w * w + dy * dy > r * r; w--);
        rect(cx - w, cy + dy, 2 * w, 1, c);
    }
}

static void car(int x, int y, unsigned int body, int spin, int fwd) {
    int r, c, i, n;
    const char **a = fwd ? hatch : art;
    unsigned int dark = 0xff000000u | ((body >> 1) & 0x7f7f7f);
    unsigned int light = body | 0x00606060;
    rect(x + 4, y + 40, 90, 4, RGB(25,25,30));     /* shadow */
    for (r = 0; r < 11; r++)
        for (c = 0; c < 32; c += n) {
            char p = a[r][c];
            for (n = 1; c + n < 32 && a[r][c + n] == p; n++);
            if (p == '.') continue;
            rect(x + c * 3, y + r * 3, n * 3, 3,
                p == 'B' ? body : p == 'H' ? light : p == 'D' ? dark :
                p == 'W' ? RGB(130,205,235) : p == 'Y' ? RGB(255,235,130) :
                p == 'R' ? RGB(255,60,60) : RGB(15,15,20));
        }
    for (i = 21; i <= 75; i += 54) {               /* wheels */
        disc(x + i, y + 32, 11, RGB(15,15,18));
        disc(x + i, y + 32, 7, RGB(190,195,205));
        disc(x + i, y + 32, 5, RGB(70,72,80));
        if (spin) rect(x + i - 6, y + 31, 12, 2, RGB(225,225,230));
        else      rect(x + i - 1, y + 26, 2, 12, RGB(225,225,230));
    }
}

static void scenery(float x) {
    int i, j, k;
    for (i = 0; i < 30; i++)                       /* sunset sky */
        rect(0, i * 4, 480, 4, RGB(30 + i * 7, 20 + i * 3, 80 + i));
    disc(360, 70, 26, RGB(255,215,120));
    for (i = -1; i < 5; i++)                       /* mountains */
        for (j = 0; j < 14; j++)
            rect(i * 160 - (int)x % 160 + 80 - j * 7, 64 + j * 4, j * 14, 4,
                 RGB(75,45,100));
    for (i = 0; i < 12; i++) {                     /* city */
        int n = i + (int)(x * 4) / 48;
        int bx = i * 48 - (int)(x * 4) % 48, h = 22 + (n * 37) % 46;
        rect(bx, 120 - h, 40, h, RGB(35,28,62));
        for (j = 126 - h; j < 114; j += 10)
            for (k = 0; k < 4; k++)
                if ((n * 7 + j + k * 3) % 5 < 2)
                    rect(bx + 5 + k * 9, j, 4, 4, RGB(250,205,95));
    }
    rect(0, 120, 480, 152, RGB(48,48,56));         /* road */
    for (i = 0; i < 9; i++)                        /* lane dashes */
        rect(i * 64 - (int)(x * 20) % 64, 194, 30, 3, RGB(225,200,90));
    for (i = 0; i < 3; i++)                        /* street lights */
        { k = i * 220 - (int)(x * 9) % 220; rect(k, 66, 3, 56, RGB(20,18,30)); rect(k - 8, 66, 14, 4, RGB(255,235,170)); }
    for (i = 0; i < 17; i++)                       /* kerbs */
        rect(i * 32 - (int)(x * 12) % 64, 120, 32, 6,
             i & 1 ? RGB(230,230,230) : RGB(210,50,50));
}

static const struct { const char *name; float hp, mass, mu; int layout; float fin; unsigned int col; } CARS[8] = {
    {"92 CIVIC", 160, 1050, 1.00f, 0, 4.1f, RGB(220,40,50)},
    {"DATSUN 280ZX", 200, 1050, 1.02f, 1, 3.9f, RGB(240,140,30)},
    {"BMW M3 E46", 300, 1450, 1.05f, 1, 3.7f, RGB(60,120,230)},
    {"LANCER EVO VII", 340, 1450, 1.08f, 2, 3.9f, RGB(225,225,230)},
    {"SUPRA", 420, 1550, 1.06f, 1, 3.6f, RGB(240,200,30)},
    {"03 MUSTANG", 450, 1700, 1.05f, 1, 3.5f, RGB(40,150,80)},
    {"06 CORVETTE", 500, 1500, 1.08f, 1, 3.4f, RGB(150,50,200)},
    {"SKYLINE R34", 550, 1550, 1.10f, 2, 3.6f, RGB(30,60,170)} };

enum { MENU, COUNT, RACE, RESULT };

static float stage_hp(int c, int st) {
    float hp = CARS[c].hp;
    return hp + (1750 + 0.5f * hp - hp) * (st == 0 ? 0.0f : st == 1 ? 0.35f : st == 2 ? 0.7f : 1.0f);
}

/* text drawn with the GPU, using the PSP debug font (8x8 per letter) */
extern unsigned char msx[];
static void text(int cx, int cy, const char *fmt, ...) {
    char buf[64];
    int i, r, c, n;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    for (i = 0; buf[i]; i++) {
        const unsigned char *g = msx + (unsigned char)buf[i] * 8;
        for (r = 0; r < 8; r++)
            for (c = 0; c < 8; c += n) {
                int on = g[r] & (128 >> c);
                for (n = 1; c + n < 8 && !(g[r] & (128 >> (c + n))) == !on; n++);
                if (on) rect((cx + i) * 8 + c, cy * 8 + r, n, 1, RGB(255,255,255));
            }
    }
}
#define TEXT text

static int exit_cb(int a, int b, void *c) { sceKernelExitGame(); return 0; }
static int cb_thread(SceSize n, void *p) {
    sceKernelRegisterExitCallback(sceKernelCreateCallback("exit", exit_cb, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

/* garage: cash and upgrade levels (0-3) per car: engine, tires, nitrous */
static struct { int cash; unsigned char up[8][3]; } sv;

static void load_game(void) {
    FILE *f = fopen("save.dat", "rb");
    int i, j;
    if (!f) return;
    if (fread(&sv, sizeof sv, 1, f) != 1) { sv.cash = 0; for (i = 0; i < 8; i++) for (j = 0; j < 3; j++) sv.up[i][j] = 0; }
    fclose(f);
    for (i = 0; i < 8; i++) for (j = 0; j < 3; j++) if (sv.up[i][j] > 3) sv.up[i][j] = 3;
}
static void save_game(void) {
    FILE *f = fopen("save.dat", "wb");
    if (f) { fwrite(&sv, sizeof sv, 1, f); fclose(f); }
}

int main(void) {
    int state = MENU, sel = 0, rsel = 1, stage = 1, tc = 1, autom = 0, i, msgT = 0, frame = 0, won = 0, prize = 0;
    const char *msg = "";
    float t = 0, mine = 0, theirs = 0, best = 0;
    unsigned int old = 0, seed = 1;
    Sim me, rv;
    Spec ms, rs;
    SceCtrlData pad;
    sim_reset(&me);
    sim_reset(&rv);

    int th = sceKernelCreateThread("cb", cb_thread, 0x11, 0xFA0, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    scePowerSetClockFrequency(333, 333, 166);
    load_game();

    pspDebugScreenInitEx(0, PSP_DISPLAY_PIXEL_FORMAT_8888, 0);
    pspDebugScreenEnableBackColor(0);
    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_8888, (void*)0, 512);
    sceGuDispBuffer(480, 272, (void*)0x88000, 512);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);

    while (1) {
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int hit = pad.Buttons & ~old;
        old = pad.Buttons;
        int gas = (pad.Buttons & PSP_CTRL_CROSS) != 0;
        seed++;
        if (hit & PSP_CTRL_TRIANGLE) autom = !autom;

        if (state == MENU) {
            if (hit & PSP_CTRL_UP) sel = (sel + 7) % 8;
            if (hit & PSP_CTRL_DOWN) sel = (sel + 1) % 8;
            if ((hit & PSP_CTRL_LEFT) && stage > 1) stage--;
            if ((hit & PSP_CTRL_RIGHT) && stage < 3) stage++;
            if (hit & PSP_CTRL_SELECT) tc = !tc;
            int k = (hit & PSP_CTRL_SQUARE) ? 0 : (hit & PSP_CTRL_LTRIGGER) ? 1 : (hit & PSP_CTRL_RTRIGGER) ? 2 : -1;
            if (k >= 0 && sv.up[sel][k] < 3 && sv.cash >= 300 * (sv.up[sel][k] + 1)) {
                sv.cash -= 300 * (sv.up[sel][k] + 1);
                sv.up[sel][k]++;
                save_game();
            }
        }
        if (state == RESULT && (hit & PSP_CTRL_CIRCLE)) {
            state = MENU;
            sim_reset(&me);
            sim_reset(&rv);
        } else if ((state == MENU || state == RESULT) && (hit & PSP_CTRL_CROSS)) {
            ms = (Spec){stage_hp(sel, sv.up[sel][0]), CARS[sel].mass,
                        CARS[sel].mu * (1 + 0.08f * sv.up[sel][1]), CARS[sel].fin, CARS[sel].layout, tc};
            rs = ms;                              /* rival: your car, tuned to the difficulty */
            rs.hp = stage_hp(sel, stage - 1) * (0.90f + (seed % 9) * 0.01f);
            rs.mu = CARS[sel].mu * (1 + 0.08f * (stage - 1));
            rs.tc = 1;
            rsel = (sel + 1 + seed % 7) % 8;
            sim_reset(&me);
            sim_reset(&rv);
            me.nos = 3.0f + sv.up[sel][2];
            t = -3;
            mine = theirs = 0;
            state = COUNT;
        } else if (state == COUNT) {
            me.rpm += gas ? 140.0f : -180.0f;   /* tap X to hold the revs */
            if (me.rpm > 7000) me.rpm = 6600;
            if (me.rpm < 1000) me.rpm = 1000;
            t += 1.0f / 60;
            if (t >= 0) {
                state = RACE; t = 0; msgT = 60; me.bonusT = 1.2f;
                if (me.rpm >= 4000 && me.rpm <= 5200) { me.bonus = 0.15f; msg = "PERFECT LAUNCH"; }
                else if (me.rpm > 5200) { me.bonus = -0.20f; msg = "WHEELSPIN!"; }
                else { me.bonus = -0.10f; msg = "BOGGED"; }
            }
        } else if (state == RACE) {
            if (!autom && me.shiftT <= 0) {
                if ((hit & PSP_CTRL_RTRIGGER) && me.gear < 5) {
                    msgT = 45; me.bonus = 0; me.bonusT = 0;
                    if (me.rpm >= 6500 && me.rpm <= 7050) { me.shiftT = 0.05f; me.bonus = 0.12f; me.bonusT = 0.7f; msg = "PERFECT SHIFT"; }
                    else if (me.rpm >= 6000) { me.shiftT = 0.11f; msg = "GOOD"; }
                    else { me.shiftT = 0.22f; msg = "EARLY"; }
                    me.gear++;
                }
                if ((hit & PSP_CTRL_LTRIGGER) && me.gear > 0) { me.gear--; me.shiftT = 0.14f; }
            }
            for (i = 0; i < 2; i++) {
                t += 1.0f / 120;
                sim_step(&me, &ms, gas && !mine, mine > 0 || (pad.Buttons & PSP_CTRL_SQUARE),
                         pad.Buttons & PSP_CTRL_CIRCLE, autom, 1.0f / 120);
                sim_step(&rv, &rs, t > 0.1f, 0, 0, 1, 1.0f / 120);
                if (!mine && me.pos >= QUARTER) mine = t;
                if (!theirs && rv.pos >= QUARTER) theirs = t;
            }
            if ((mine && t > mine + 1.5f) || t > 60) {
                state = RESULT;
                if (mine && (!best || mine < best)) best = mine;
                won = mine && (!theirs || mine <= theirs);
                prize = won ? 300 * stage * stage : 50;   /* small payout even if you lose */
                sv.cash += prize;
                save_game();
            }
        }

        sceGuStart(GU_DIRECT, list);
        begin();
        frame++;
        int boost = state == RACE && (pad.Buttons & PSP_CTRL_CIRCLE) && me.nos > 0;
        ox = boost ? (frame & 2) - 1 : 0; oy = boost ? (frame & 1) : 0;
        scenery(me.pos);
        if (state == RACE && me.vel > 30)          /* speed lines */
            for (i = 0; i < 10; i++)
                rect(480 - (frame * 23 + i * 97) % 560, 130 + (i * 53) % 135, (int)me.vel / 2, 1, RGB(170,170,190));
        rect(96 + (int)((QUARTER - me.pos) * 20), 120, 8, 152, RGB(255,255,255));
        if (state == MENU) {
            rect(110, 8, 260, 108, RGB(15,18,30));
            rect(112, 24 + sel * 8, 256, 8, RGB(40,100,200));
            car(192, 190, CARS[sel].col, 0, CARS[sel].layout == 0);
        } else {
            car(24 + (int)((rv.pos - me.pos) * 20), 142, CARS[rsel].col, (int)rv.pos & 1, CARS[rsel].layout == 0);
            if (boost) {                           /* nitrous flame */
                rect(2 + (frame & 3) * 2, 230, 24, 6, RGB(60,140,255));
                rect(14, 232, 12, 2, RGB(230,250,255));
            }
            car(24, 204, CARS[sel].col, (int)me.pos & 1, CARS[sel].layout == 0);
            rect(140, 28, 200, 8, RGB(20,20,20));
            i = state == COUNT ? 4000 : 6500;      /* target zone */
            rect(140 + i * 200 / 7200, 24, (state == COUNT ? 1200 : 550) * 200 / 7200, 3, RGB(255,230,60));
            rect(140, 28, (int)(me.rpm * 200 / RED_RPM), 8,
                 me.rpm > 6600 ? RGB(240,60,40) : RGB(80,220,100));
            rect(140, 40, (int)((me.nos > 0 ? me.nos : 0) * 32), 4, RGB(70,140,255));
            if (state == COUNT)
                for (i = 0; i < 3; i++)
                    rect(210 + i * 24, 52, 16, 16,
                         t > -3 + i ? RGB(250,190,30) : RGB(70,60,40));
        }
        ox = oy = 0;
        if (state == MENU) {
            TEXT(22, 1, "SELECT YOUR CAR");
            for (i = 0; i < 8; i++) TEXT(15, 3 + i, "%-16s %4d HP", CARS[i].name, (int)stage_hp(i, sv.up[i][0]));
            TEXT(1, 16, "CASH $%d", sv.cash);
            static const char *part[3] = { "[] ENGINE", "L  TIRES ", "R  NITRO " };
            for (i = 0; i < 3; i++) {
                int lv = sv.up[sel][i];
                if (lv < 3) TEXT(1, 18 + i, "%s  LV %d  buy $%d", part[i], lv, 300 * (lv + 1));
                else TEXT(1, 18 + i, "%s  LV 3  MAX", part[i]);
            }
            TEXT(1, 30, "RIVAL %d (left/right)  TC %s (select)  %s (triangle)",
                 stage, tc ? "ON" : "OFF", autom ? "AUTO" : "MANUAL");
            TEXT(22, 32, "X = RACE");
        } else {
            TEXT(1, 1, "GEAR %d  %3d KM/H", me.gear + 1, (int)(me.vel * 3.6f));
            TEXT(46, 1, "%d M", me.pos < QUARTER ? (int)(QUARTER - me.pos) : 0);
            TEXT(1, 32, "X gas  O nos  [] brake  L/R shift");
            if (msgT > 0) { msgT--; TEXT(27, 8, "%s", msg); }
            if (state == RESULT) {
                TEXT(22, 8, won ? "YOU WIN!" : "YOU LOSE");
                TEXT(22, 14, "+$%d", prize);
                TEXT(18, 10, "TIME %.2f  BEST %.2f", mine, best);
                TEXT(17, 12, "X = again   O = menu");
            }
        }
        flush();
        sceGuFinish();
        sceGuSync(0, 0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }
    return 0;
}
