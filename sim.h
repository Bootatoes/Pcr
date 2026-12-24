// Simplified drag-race physics for the DS port (no libm needed, float only).
#pragma once
typedef struct { float pos, vel, rpm; int gear; float shiftT, nos; int spinning, limiter; float bonus, bonusT, boost; } Sim; // bonus: extra force from a good launch/shift
typedef struct { float hp, mass, mu, fin; int layout; int tc; } Spec; // layout 0 FWD, 1 RWD, 2 AWD
#define RED_RPM 7200.0f
#define QUARTER 402.336f
// Arcade tuning: a 1000 hp car runs the quarter mile in about 6 s, and grip is generous so cars hold traction.
#define ARCADE_POWER 3.5f
#define ARCADE_GRIP 4.5f
#define FINAL_MUL 0.8f
static const float GEARS[6] = {2.9f, 2.0f, 1.45f, 1.1f, 0.85f, 0.66f};
static float tshape(float r) {
    if (r < 1000) return .55f;
    if (r < 4200) return .55f + .45f * (r - 1000) / 3200;
    return 1.f - .20f * (r - 4200) / (RED_RPM - 4200);
}
static void sim_reset(Sim *s) { s->pos = s->vel = 0; s->rpm = 1000; s->gear = 0; s->shiftT = 0; s->nos = 3.0f; s->spinning = 0; s->limiter = 0; s->bonus = s->bonusT = s->boost = 0; }
static void sim_step(Sim *s, const Spec *p, int throttle, int brake, int nitro, int autoShift, float dt) {
    const float rw = 0.31f, g = GEARS[s->gear] * p->fin * FINAL_MUL;
    float wrpm = s->vel / rw * g * 9.5493f, rpm = wrpm;
    int slip = 0;
    if (s->gear == 0 && rpm < 4200 && throttle) { rpm = 4200; slip = 1; }
    if (rpm < 1000) rpm = 1000;
    float tpk = p->hp * 1.3335f * ARCADE_POWER, F = 0;
    s->limiter = 0;
    if (s->shiftT > 0) s->shiftT -= dt;
    else if (throttle) {
        if (rpm >= RED_RPM) s->limiter = 1;
        else {
            F = tpk * tshape(rpm) * g * 0.88f / rw;
            if (slip) F *= 0.85f;
            if (nitro && s->nos > 0) { F *= 1.35f; s->nos -= dt; }
        }
    }
    if (s->bonusT > 0) { F *= 1 + s->bonus; s->bonusT -= dt; }
    /* turbo spools under throttle and drops during a shift */
    float want = (throttle && s->shiftT <= 0 && rpm > 3000) ? 1.0f : 0.0f;
    s->boost += (want - s->boost) * dt * (want > s->boost ? 2.5f : 8.0f);
    F *= 0.94f + 0.10f * s->boost;
    float frac = p->layout == 2 ? 1.0f : (p->layout == 1 ? 0.72f : 0.58f);
    float lim = p->mu * ARCADE_GRIP * p->mass * 9.81f * frac;
    s->spinning = 0;
    if (F > lim) { if (p->tc) F = lim * 0.98f; else if (F > lim * 1.15f) { F = lim * 0.9f; s->spinning = 1; } else F = lim; }
    float drag = 0.5f * 1.2f * 0.65f * s->vel * s->vel + (s->vel > 0.05f ? 0.015f * p->mass * 9.81f : 0);
    float fb = (brake && s->vel > 0.05f) ? p->mass * 9.81f * 0.9f : 0;
    s->vel += (F - drag - fb) / p->mass * dt;
    if (s->vel < 0) s->vel = 0;
    s->pos += s->vel * dt;
    float target = s->spinning ? rpm + 900 : rpm;
    if (target > RED_RPM) target = RED_RPM;
    s->rpm += (target - s->rpm) * (dt * (s->shiftT > 0 ? 9 : 18));   /* revs fall slower mid-shift */
    if (autoShift && s->rpm > RED_RPM * 0.965f && s->gear < 5 && s->shiftT <= 0) { s->gear++; s->shiftT = 0.14f; }
}
