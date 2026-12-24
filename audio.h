// Synthesized sound: engine, turbo whistle, blow-off, gear clunk, nitrous. No audio files.
#pragma once
#define SND_RATE 44100
#define SND_LEN 512   /* about 12 ms per block */

/* written by the game, read by the audio thread */
static volatile float snd_rpm = 1000, snd_gas = 0, snd_boost = 0, snd_on = 0, snd_nos = 0;
static volatile int snd_bov = 0, snd_clunk = 0;   /* bump by one to trigger */

static void snd_fill(short *out, int n) {
    static float p1, p2, pw, pc, rpm = 1000, vol, bov, clunk, lp;
    static unsigned int seed = 1;
    static int lastBov, lastClunk;
    int i;
    if (snd_bov != lastBov) { lastBov = snd_bov; bov = 1; }
    if (snd_clunk != lastClunk) { lastClunk = snd_clunk; clunk = 1; }
    for (i = 0; i < n; i++) {
        rpm += (snd_rpm - rpm) * 0.002f;
        vol += (snd_on * (0.45f + 0.55f * snd_gas) - vol) * 0.002f;
        seed = seed * 1103515245u + 12345u;
        float noise = (int)((seed >> 16) & 0x7fff) / 16384.0f - 1.0f;

        float f = rpm / 30.0f;                       /* 4 cylinders: 2 bangs per turn */
        p1 += f / SND_RATE;        if (p1 >= 1) p1 -= 1;
        p2 += f * 0.5f / SND_RATE; if (p2 >= 1) p2 -= 1;
        float raw = (2 * p1 - 1) * 0.55f + (p2 < 0.5f ? 0.3f : -0.3f) + noise * 0.15f * p1;
        lp += (raw - lp) * (0.08f + 0.20f * snd_gas);  /* opens up on throttle */
        float s = lp * vol * 0.6f;

        pw += (1400.0f + 3200.0f * snd_boost) / SND_RATE; if (pw >= 1) pw -= 1;
        s += (pw < 0.5f ? 4 * pw - 1 : 3 - 4 * pw) * snd_boost * snd_boost * 0.07f * snd_on;

        if (bov > 0.001f) {                          /* "pssh-tu-tu" */
            float flutter = ((int)(bov * 14) & 1) && bov < 0.5f ? 0.3f : 1.0f;
            s += noise * bov * flutter * 0.35f;
            bov *= 0.99985f;
        }
        if (clunk > 0.001f) {
            pc += 90.0f / SND_RATE; if (pc >= 1) pc -= 1;
            s += (pc < 0.5f ? clunk : -clunk) * 0.3f;
            clunk *= 0.998f;
        }
        s += noise * snd_nos * 0.12f;

        if (s > 1) s = 1;
        if (s < -1) s = -1;
        out[i] = (short)(s * 26000);
    }
}

#ifndef SND_HOST_TEST
#include <pspaudio.h>
static int snd_thread(SceSize args, void *argp) {
    static short buf[2][SND_LEN] __attribute__((aligned(64)));
    int ch = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, SND_LEN, PSP_AUDIO_FORMAT_MONO), b = 0;
    if (ch < 0) return 0;
    for (;;) {
        snd_fill(buf[b], SND_LEN);
        sceAudioOutputPannedBlocking(ch, PSP_AUDIO_VOLUME_MAX, PSP_AUDIO_VOLUME_MAX, buf[b]);
        b ^= 1;
    }
    return 0;
}
static void snd_start(void) {
    int th = sceKernelCreateThread("snd", snd_thread, 0x12, 0x2000, PSP_THREAD_ATTR_USER, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
}
#endif
