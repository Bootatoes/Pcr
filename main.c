#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspdebug.h>
#include <pspgu.h>
#include <psppower.h>
#include <stdio.h>
#include <stdarg.h>
#include "sim.h"
#include "audio.h"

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

static void disc(int cx, int cy, int r, unsigned int c) {
    int dy, w;
    for (dy = -r; dy < r; dy++) {
        for (w = r; w * w + dy * dy > r * r; w--);
        rect(cx - w, cy + dy, 2 * w, 1, c);
    }
}

/* tail row, rear window base, roof start, roof end, windscreen base, roof row, hood row, wing */
static const unsigned char SHAPE[8][8] = {
    {3,1,4,17,22,1,5,0},  {5,2,8,13,18,2,5,0},  {4,6,10,18,22,1,5,1}, {4,6,9,19,23,1,5,2},
    {4,4,11,16,21,2,6,2}, {4,5,10,17,20,2,4,1}, {5,3,9,13,18,3,6,0},  {4,7,10,19,23,2,4,2} };

static void car(int x, int y, int id, unsigned int body, int spin) {
    const unsigned char *p = SHAPE[id];
    int c, i, top, px;
    unsigned int dark = 0xff000000u | ((body >> 1) & 0x7f7f7f), light = body | 0x00606060, edge = RGB(15,15,20);
    rect(x + 4, y + 40, 90, 4, RGB(25,25,30));     /* shadow */
    for (c = 0; c < 32; c++) {
        if (c < p[1]) top = p[0];
        else if (c < p[2]) top = p[0] + (p[5] - p[0]) * (c - p[1] + 1) / (p[2] - p[1] + 1);
        else if (c <= p[3]) top = p[5];
        else if (c < p[4]) top = p[5] + (p[6] - p[5]) * (c - p[3]) / (p[4] - p[3]);
        else top = p[6];
        if (c == 0 || c == 31) top++;
        px = x + c * 3;
        rect(px, y + top * 3, 3, (11 - top) * 3, edge);
        rect(px, y + top * 3 + 3, 3, (9 - top) * 3, c == 0 || c == 31 ? edge : body);
        if (c > p[1] && c < p[4] && top < 4 && c != (p[2] + p[3]) / 2)
            rect(px, y + top * 3 + 3, 3, (4 - top) * 3, RGB(130,205,235));
        if (c > 0 && c < 31) { rect(px, y + 18, 3, 3, light); rect(px, y + 27, 3, 3, dark); }
    }
    if (p[7]) {                                    /* rear wing */
        rect(x + 3, y + p[0] * 3 - p[7] * 3, 3, p[7] * 3, edge);
        rect(x - 3, y + p[0] * 3 - p[7] * 3 - 3, 15, 3, dark);
    }
    rect(x + 3, y + 21, 3, 4, RGB(255,60,60));     /* lights */
    rect(x + 87, y + 21, 6, 3, RGB(255,235,130));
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

enum { HOME, MENU, GARAGE, DEALER, COUNT, RACE, RESULT };

static const int PRICE[8] = {0, 1200, 3000, 4000, 6000, 7000, 9000, 12000};
static unsigned char own[8] = {1};

static void save_cars(void) {
    FILE *f = fopen("cars.dat", "wb");
    if (f) { fwrite(own, sizeof own, 1, f); fclose(f); }
}
static void load_cars(void) {
    FILE *f = fopen("cars.dat", "rb");
    int i;
    if (f) { if (fread(own, sizeof own, 1, f) != 1) own[0] = 1; fclose(f); }
    for (i = 0; i < 8; i++) if (sv.up[i][0] + sv.up[i][1] + sv.up[i][2]) own[i] = 1; /* keep cars you upgraded */
    own[0] = 1;
}
static int next_own(int c, int d) {
    do c = (c + d + 8) % 8; while (!own[c]);
    return c;
}

/* race distances: 1/4, 1/2 and 1 mile */
static const float DIST[3] = { QUARTER, QUARTER * 2, QUARTER * 4 };
static const char *DNAME[3] = { "1/4 MILE", "1/2 MILE", "1 MILE" };

/* tuning: final drive per car, -2 (short, quicker) to +2 (long, faster top end) */
static signed char gearing[8];
static const char *GNAME[5] = { "SHORT+", "SHORT", "STOCK", "LONG", "LONG+" };
static float final_drive(int c) { return CARS[c].fin * (1.0f - 0.13f * gearing[c]); }
static void save_tune(void) {
    FILE *f = fopen("tune.dat", "wb");
    if (f) { fwrite(gearing, sizeof gearing, 1, f); fclose(f); }
}
static void load_tune(void) {
    FILE *f = fopen("tune.dat", "rb");
    int i;
    if (f) { if (fread(gearing, sizeof gearing, 1, f) != 1) gearing[0] = 0; fclose(f); }
    for (i = 0; i < 8; i++) if (gearing[i] < -2 || gearing[i] > 2) gearing[i] = 0;
}

int main(void) {
    int home = 0, shop = 0, part = 0, noson = 0, state = HOME, sel = 0, rsel = 1, stage = 1, tc = 1, autom = 0, i, msgT = 0, frame = 0, won = 0, prize = 0;
    const char *msg = "";
    float t = 0, mine = 0, theirs = 0, best[3] = {0, 0, 0};
    int dist = 0;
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
    load_cars();
    load_tune();
    snd_start();
    int lastGear = 0, lastGas = 0;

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

        int d = (hit & PSP_CTRL_DOWN) ? 1 : (hit & PSP_CTRL_UP) ? -1 : 0;
        int side = (hit & PSP_CTRL_RIGHT) ? 1 : (hit & PSP_CTRL_LEFT) ? -1 : 0;
        int ok = (hit & PSP_CTRL_CROSS) != 0, back = (hit & PSP_CTRL_CIRCLE) != 0, go = 0;

        if (state == HOME) {
            home = (home + d + 3) % 3;
            if (ok) state = home == 0 ? MENU : home == 1 ? GARAGE : DEALER;
        } else if (state == MENU) {
            if (d) sel = next_own(sel, d);
            if (stage + side >= 1 && stage + side <= 3) stage += side;
            if (hit & PSP_CTRL_SELECT) tc = !tc;
            if (hit & PSP_CTRL_LTRIGGER) dist = (dist + 2) % 3;
            if (hit & PSP_CTRL_RTRIGGER) dist = (dist + 1) % 3;
            if (back) state = HOME;
            else go = ok;
        } else if (state == GARAGE) {
            part = (part + d + 4) % 4;
            if (side) sel = next_own(sel, side);
            if (ok && part == 3) {          /* gearing is free: X cycles */
                gearing[sel] = gearing[sel] >= 2 ? -2 : gearing[sel] + 1;
                save_tune();
            }
            if (ok && part < 3 && sv.up[sel][part] < 3 && sv.cash >= 300 * (sv.up[sel][part] + 1)) {
                sv.cash -= 300 * (sv.up[sel][part] + 1);
                sv.up[sel][part]++;
                save_game();
            }
            if (back) state = HOME;
        } else if (state == DEALER) {
            shop = (shop + d + 8) % 8;
            if (ok && !own[shop] && sv.cash >= PRICE[shop]) {
                sv.cash -= PRICE[shop];
                own[shop] = 1;
                sel = shop;
                save_game();
                save_cars();
            }
            if (back) state = HOME;
        } else if (state == RESULT) {
            if (back) { state = HOME; sim_reset(&me); sim_reset(&rv); }
            else go = ok;
        }
        if (go) {
            noson = 0;
            ms = (Spec){stage_hp(sel, sv.up[sel][0]), CARS[sel].mass,
                        CARS[sel].mu * (1 + 0.08f * sv.up[sel][1]), final_drive(sel), CARS[sel].layout, tc};
            rs = ms;                              /* rival: your car, tuned to the difficulty */
            rs.fin = CARS[sel].fin;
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
            if (back) noson = !noson;             /* arm nitro before the start */
            me.rpm += gas ? 140.0f : -180.0f;   /* tap X to hold the revs */
            if (me.rpm > 7000) me.rpm = 6600;
            if (me.rpm < 1000) me.rpm = 1000;
            t += 1.0f / 60;
            if (t >= 0) {
                state = RACE; t = 0; msgT = 60; me.bonusT = 1.2f;
                if (me.rpm >= 4000 && me.rpm <= 5200) { me.bonus = 0.15f; msg = "PERFECT LAUNCH"; }
                else if (me.rpm > 5200) { me.bonus = -0.20f; msg = "WHEELSPIN!"; }
                else { me.bonus = -0.10f; msg = "BOGGED"; }
                if (noson && me.nos > 0) me.bonus += 0.15f;   /* nitro head start */
            }
        } else if (state == RACE) {
            if (back) noson = !noson;                 /* tap O: nitro on/off */
            if (me.nos <= 0) noson = 0;
            if (!autom && me.shiftT <= 0) {
                if ((hit & PSP_CTRL_RTRIGGER) && me.gear < 5) {
                    msgT = 45; me.bonus = 0; me.bonusT = 0;
                    if (me.rpm >= 6500 && me.rpm <= 7050) { me.shiftT = 0.05f; me.bonus = 0.12f; me.bonusT = 0.7f; msg = "PERFECT SHIFT"; }
                    else if (me.rpm >= 6000) { me.shiftT = 0.11f; msg = "GOOD"; }
                    else { me.shiftT = 0.22f; msg = "EARLY"; }
                    me.gear++;
                }
                if ((hit & PSP_CTRL_LTRIGGER) && me.gear > 0) {
                    /* refuse a downshift that would over-rev the engine */
                    if (me.rpm * GEARS[me.gear - 1] / GEARS[me.gear] > RED_RPM) { msg = "TOO FAST"; msgT = 45; }
                    else { me.gear--; me.shiftT = 0.14f; }
                }
            }
            for (i = 0; i < 2; i++) {
                t += 1.0f / 120;
                sim_step(&me, &ms, gas && !mine, mine > 0 || (pad.Buttons & PSP_CTRL_SQUARE),
                         noson && !mine, autom, 1.0f / 120);
                sim_step(&rv, &rs, t > 0.1f, 0, 0, 1, 1.0f / 120);
                if (!mine && me.pos >= DIST[dist]) mine = t;
                if (!theirs && rv.pos >= DIST[dist]) theirs = t;
            }
            if ((mine && t > mine + 1.5f) || t > 180) {
                state = RESULT;
                if (mine && (!best[dist] || mine < best[dist])) best[dist] = mine;
                won = mine && (!theirs || mine <= theirs);
                prize = won ? 300 * stage * stage * (1 << dist) : 50;   /* small payout even if you lose */
                sv.cash += prize;
                save_game();
            }
        }

        sceGuStart(GU_DIRECT, list);
        {   /* feed the sound thread */
            int gas = (pad.Buttons & PSP_CTRL_CROSS) != 0;
            int live = state == COUNT || (state == RACE && !mine);
            if (state == RACE && me.gear != lastGear) { snd_clunk++; if (me.gear > lastGear) snd_bov++; }
            else if (state == RACE && lastGas && !gas && me.boost > 0.5f) snd_bov++;
            lastGear = me.gear;
            lastGas = gas;
            snd_on = live ? 1.0f : 0.0f;
            snd_gas = gas && !(me.limiter && (frame & 2));   /* limiter stutter */
            snd_rpm = me.rpm;
            snd_boost = state == RACE ? me.boost : 0;
            snd_nos = state == RACE && noson && !mine && me.nos > 0;
        }

        begin();
        frame++;
        int boost = state == RACE && noson && !mine && me.nos > 0;
        ox = boost ? (frame & 2) - 1 : 0; oy = boost ? (frame & 1) : 0;
        scenery(me.pos);
        if (state == RACE && me.vel > 30)          /* speed lines */
            for (i = 0; i < 10; i++)
                rect(480 - (frame * 23 + i * 97) % 560, 130 + (i * 53) % 135, (int)me.vel / 2, 1, RGB(170,170,190));
        if (state >= COUNT) rect(96 + (int)((DIST[dist] - me.pos) * 20), 120, 8, 152, RGB(255,255,255));
        if (state < COUNT) {
            int id = state == DEALER ? shop : sel;
            rect(96, 8, 288, 140, RGB(15,18,30));
            if (state == HOME) rect(150, 48 + home * 24, 180, 8, RGB(40,100,200));
            else if (state == GARAGE) rect(100, 64 + part * 16, 280, 8, RGB(40,100,200));
            else rect(100, 40 + (state == DEALER ? shop : sel) * 8, 280, 8, RGB(40,100,200));
            car(192, 190, id, CARS[id].col, 0);
        } else {
            car(24 + (int)((rv.pos - me.pos) * 20), 142, rsel, CARS[rsel].col, (int)rv.pos & 1);
            if (boost) {                           /* nitrous flame */
                rect(2 + (frame & 3) * 2, 230, 24, 6, RGB(60,140,255));
                rect(14, 232, 12, 2, RGB(230,250,255));
            }
            car(24, 204, sel, CARS[sel].col, (int)me.pos & 1);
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
        if (state == COUNT && noson) TEXT(24, 8, "NITRO ARMED");
        if (state < COUNT) {
            TEXT(1, 32, "CASH $%d", sv.cash);
            if (state == HOME) {
                TEXT(24, 2, "PIXEL DRAG");
                TEXT(26, 6, "RACE");
                TEXT(26, 9, "GARAGE");
                TEXT(26, 12, "DEALERSHIP");
                TEXT(30, 32, "UP/DOWN  X = select");
            } else if (state == MENU) {
                TEXT(22, 2, "SELECT YOUR CAR");
                for (i = 0; i < 8; i++)
                    if (own[i]) TEXT(15, 5 + i, "%-16s %4d HP", CARS[i].name, (int)stage_hp(i, sv.up[i][0]));
                TEXT(15, 15, "RIVAL %d  (left/right)", stage);
                TEXT(15, 16, "%s  (L/R)", DNAME[dist]);
                TEXT(1, 30, "TC %s (select)  %s (triangle)", tc ? "ON" : "OFF", autom ? "AUTO" : "MANUAL");
                TEXT(30, 32, "X = race  O = back");
            } else if (state == GARAGE) {
                static const char *pn[3] = { "ENGINE", "TIRES", "NITRO" };
                TEXT(22, 2, "GARAGE");
                TEXT(18, 4, "< %s >", CARS[sel].name);
                for (i = 0; i < 3; i++) {
                    int lv = sv.up[sel][i];
                    if (lv < 3) TEXT(14, 8 + i * 2, "%-7s LV %d  buy $%d", pn[i], lv, 300 * (lv + 1));
                    else TEXT(14, 8 + i * 2, "%-7s LV 3  MAX", pn[i]);
                }
                TEXT(14, 14, "GEARING %s  (free)", GNAME[gearing[sel] + 2]);
                TEXT(14, 16, "6TH GEAR LIMIT %d KMH", (int)(7200 / 9.5493f * 0.31f / (0.66f * final_drive(sel) * 0.8f) * 3.6f));
                TEXT(22, 32, "left/right car  X = buy  O = back");
            } else {
                TEXT(22, 2, "DEALERSHIP");
                for (i = 0; i < 8; i++) {
                    if (own[i]) TEXT(15, 5 + i, "%-16s OWNED", CARS[i].name);
                    else TEXT(15, 5 + i, "%-16s $%d", CARS[i].name, PRICE[i]);
                }
                TEXT(30, 32, "X = buy  O = back");
            }
        } else {
            TEXT(1, 1, "GEAR %d  %3d KM/H", me.gear + 1, (int)(me.vel * 3.6f));
            TEXT(46, 1, "%d M", me.pos < DIST[dist] ? (int)(DIST[dist] - me.pos) : 0);
            TEXT(1, 32, "X gas  O nitro on/off  [] brake  L/R shift");
            if (msgT > 0) { msgT--; TEXT(27, 8, "%s", msg); }
            if (state == RESULT) {
                TEXT(22, 8, won ? "YOU WIN!" : "YOU LOSE");
                TEXT(22, 14, "+$%d", prize);
                TEXT(18, 10, "TIME %.2f  BEST %.2f", mine, best[dist]);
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
