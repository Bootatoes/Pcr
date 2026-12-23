#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspdebug.h>
#include <pspgu.h>

PSP_MODULE_INFO("PixelDrag", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);

#define FINISH 402.0f
#define RGB(r,g,b) (0xff000000u | ((b)<<16) | ((g)<<8) | (r))

static unsigned int __attribute__((aligned(16))) list[262144];
typedef struct { unsigned int c; short x, y, z; } Vtx;

static void rect(int x, int y, int w, int h, unsigned int c) {
    if (x >= 480 || x + w <= 0) return;
    Vtx *v = sceGuGetMemory(2 * sizeof(Vtx));
    v[0].c = c; v[0].x = x;     v[0].y = y;     v[0].z = 0;
    v[1].c = c; v[1].x = x + w; v[1].y = y + h; v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, v);
}

static void car(int x, int y, unsigned int body, int spin) {
    int i;
    rect(x + 16, y, 30, 4, body);                  /* roof */
    rect(x + 12, y + 4, 40, 10, body);
    rect(x + 18, y + 4, 12, 8, RGB(120,200,230));  /* windows */
    rect(x + 33, y + 4, 12, 8, RGB(120,200,230));
    rect(x, y + 14, 72, 12, body);
    rect(x, y + 10, 8, 4, body);                   /* spoiler */
    rect(x + 68, y + 16, 4, 4, RGB(255,240,150));  /* headlight */
    for (i = 8; i <= 50; i += 42) {                /* wheels */
        rect(x + i, y + 20, 14, 14, RGB(20,20,20));
        rect(x + i + 4, y + 24, 6, 6, RGB(170,170,180));
        rect(x + i + (spin ? 4 : 8), y + 24, 2, 6, RGB(60,60,60));
    }
}

int main(void) {
    const float ratio[5] = {444, 267, 186, 143, 114};   /* rpm per m/s */
    const float power[5] = {9.0f, 7.0f, 5.5f, 4.2f, 3.2f};
    float x = 0, v = 0, rx = 0, rv = 0, t = -3, mine = 0, theirs = 0, rpm = 1000;
    int gear = 0, foul = 0, i;
    unsigned int old = 0;
    void *fb;
    SceCtrlData pad;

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
    fb = (void*)0;

    while (1) {
        const float dt = 1.0f / 60.0f;
        sceCtrlReadBufferPositive(&pad, 1);
        unsigned int hit = pad.Buttons & ~old;
        old = pad.Buttons;
        int gas = pad.Buttons & PSP_CTRL_CROSS;

        if (hit & PSP_CTRL_START) {
            x = v = rx = rv = mine = theirs = 0;
            t = -3; gear = foul = 0; rpm = 1000;
        }
        if ((hit & PSP_CTRL_RTRIGGER) && gear < 4) gear++;
        if ((hit & PSP_CTRL_LTRIGGER) && gear > 0) gear--;
        t += dt;

        if (t < 0) {                       /* revving on the line */
            rpm += gas ? 120 : -150;
            if (rpm > 8000) rpm = 7800;
            if (rpm < 1000) rpm = 1000;
            gear = 0;
        } else {
            float wheel = v * ratio[gear];
            float band = wheel < 3000 ? 0.6f : (wheel < 7000 ? 1.0f : 0.7f);
            float a = -0.0004f * v * v;
            if (t <= dt && rpm > 4000 && rpm < 6000) v = 6;  /* good launch */
            if (gas && wheel < 8000) a += power[gear] * band;
            else a -= 1.0f;
            v += a * dt; if (v < 0) v = 0;
            x += v * dt;
            rpm = v * ratio[gear];
            if (rpm > 8000) rpm = 8000;
            if (rpm < 1000) rpm = 1000;
            rv += (6.4f - rv * 0.1f) * dt;
            rx += rv * dt;
            if (!mine && x >= FINISH) mine = t;
            if (!theirs && rx >= FINISH) theirs = t;
        }
        if (t < -0.5f && x == 0 && gas && rpm >= 7800) foul = 1; /* over-revved */

        sceGuStart(GU_DIRECT, list);
        rect(0, 0, 480, 120, RGB(30,20,60));
        for (i = 0; i < 10; i++) {         /* skyline */
            int bx = i * 64 - (int)(x * 3) % 64;
            int h = 30 + (((i + (int)(x * 3) / 64) * 37) % 50);
            rect(bx, 120 - h, 44, h, RGB(55,40,90));
            rect(bx + 10, 128 - h, 6, 6, RGB(250,210,90));
        }
        rect(0, 120, 480, 152, RGB(50,50,58));
        for (i = 0; i < 9; i++)
            rect(i * 64 - (int)(x * 12) % 64, 190, 32, 4, RGB(220,220,220));
        rect(96 + (int)((FINISH - x) * 12), 120, 8, 152, RGB(255,255,255));
        car(24 + (int)((rx - x) * 12), 146, RGB(60,120,230), (int)rx & 1);
        car(24, 212, RGB(220,40,50), (int)x & 1);
        rect(140, 28, 200, 10, RGB(20,20,20));       /* tachometer */
        rect(140, 28, (int)(rpm / 40), 10,
             rpm > 7000 ? RGB(240,60,40) : RGB(80,220,100));
        if (t < 0)                                   /* start lights */
            for (i = 0; i < 3; i++)
                rect(210 + i * 24, 50, 16, 16,
                     t > -3 + i ? RGB(250,190,30) : RGB(70,60,40));
        sceGuFinish();
        sceGuSync(0, 0);

        pspDebugScreenSetOffset((int)fb);
        pspDebugScreenSetXY(1, 1);
        pspDebugScreenPrintf("GEAR %d  %3d KM/H", gear + 1, (int)(v * 3.6f));
        pspDebugScreenSetXY(46, 1);
        pspDebugScreenPrintf("%d M", x < FINISH ? (int)(FINISH - x) : 0);
        pspDebugScreenSetXY(1, 32);
        pspDebugScreenPrintf("X gas  L/R shift  START retry");
        pspDebugScreenSetXY(20, 10);
        if (mine)
            pspDebugScreenPrintf("%s %.2f s", foul ? "OVER-REVVED, DQ" :
                (!theirs || mine < theirs) ? "YOU WIN!" : "YOU LOSE", mine);
        else if (t < 0)
            pspDebugScreenPrintf("REV TO MIDDLE OF BAR");

        sceDisplayWaitVblankStart();
        fb = sceGuSwapBuffers();
    }
    return 0;
}
