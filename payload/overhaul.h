/* overhaul.h - Driving Overhaul by atef1995 (GPL-3.0-or-later, github.com/atef1995/gta6-driving-overhaul), the parts that work on the car you drive:
 * traction control, stability control, launch control, stronger brakes, and the times of launches and stops. The thresholds and curves are its own
 * (assists.h, slip_ratio.h, launch_control.h, brakes.h, launch_run.h, brake_run.h). What is different here: the engine's speed is asked of the game and
 * measured against the fastest it has turned in this car; a gear change is seen as a jump of it; the brakes' extra comes as a push backwards. helps.h asks
 * the game, frame by frame, and pushes. */
#define OV_THROTTLE 0xEA0151DCu
#define OV_BRAKES 0x0E83633Cu
#define OV_CONTROLS 0x001b34f0u /* these two as own/driver.cpp has them: a car's controls by its number; tell one of them for 100 ms */
#define OV_TELL 0x00780790u
#define OV_REVS 6500.f /* until the car has turned faster */
static const float OV_STRENGTH[6] = { 1.f, 1.25f, 1.5f, 2.f, 2.5f, 3.f }, OV_HOLD[4] = { .45f, .6f, .75f, .9f };
enum { OV_IDLE, OV_HOLDS, OV_GOES, OV_CANCELLED };
static float ov_01(float x) { return x < 0.f ? 0.f : x > 1.f ? 1.f : x; }

/* wheelspin: the engine speeds up more than the car does. 0 none .. 1 a burnout; -1 not spinning */
struct ov_slip { float rpm, v, last, bad; double at; int on; };
static float ov_spins(struct ov_slip *s, float rpm, float v, float gas, double now) {
    float jump = s->last > 0.f ? rpm / s->last - 1.f : 0.f;
    s->last = rpm;
    if (!(rpm > 300.f) || jump > .12f || jump < -.06f) { s->on = 0; s->bad = -1.f; return -1.f; } /* a gear change */
    if (!s->on) {
        s->bad = -1.f;
        if (v * 3.6f > 20.f) { s->on = 1; s->rpm = rpm; s->v = v; s->at = now; }
        return -1.f;
    }
    if (now - s->at < .4) return s->bad;
    float more = (rpm / s->rpm - 1.f) - (v / s->v - 1.f);
    s->rpm = rpm; s->v = v; s->at = now;
    if (!(v * 3.6f > 20.f)) s->on = 0;
    return s->bad = gas > .5f && s->on && more > .06f ? ov_01((more - .06f) / .2f) : -1.f;
}
/* what is left of the engine's power; slip in degrees */
static float ov_power(uint32_t tc, uint32_t sc, float gas, float v, float slip, float spin) {
    float x = 1.f, cut = tc == 1 ? .25f : .6f;
    if (tc && gas > .25f) {
        if (spin >= 0.f) x = .85f - (.85f - cut) * ov_01(spin);
        else if (v < (tc == 1 ? 12.f : 6.f) && gas > (tc == 1 ? .45f : .65f)) x = cut + .15f;
    }
    if (sc && v > 4.f && slip > (sc == 1 ? 5.f : 9.f)) {
        float y = 1.f - .55f * ov_01((slip - (sc == 1 ? 5.f : 9.f)) / 12.f) * (sc == 1 ? 1.f : .55f);
        if (y < x) x = y;
    }
    return x;
}
/* m/s2 more than the car's own brakes: a part of the speed each second, as it does it where the car's own brake force cannot be written (there as here) */
static float ov_brake(uint32_t level, float pedal, float v) {
    float s = OV_STRENGTH[level < 6 ? level : 0];
    if (s <= 1.f || !(pedal >= .08f) || !(v >= 1.5f)) return 0.f;
    return (pedal > 1.f ? 1.f : pedal) * (s - 1.f) * 2.2f * v;
}
/* both triggers at a standstill: the revs are held; L2 let go: off it goes; R2 let go first: nothing */
static int ov_launch(int was, int gas, int brake, float v) {
    if (was == OV_GOES) return gas && v <= 16.f ? OV_GOES : OV_IDLE;
    if (was == OV_CANCELLED) return brake ? OV_CANCELLED : OV_IDLE;
    if (was == OV_HOLDS && !(gas && brake)) return gas ? OV_GOES : OV_CANCELLED;
    return gas && brake && v <= 3.f ? OV_HOLDS : OV_IDLE;
}

/* the gearbox in Sport: the highest gear allowed is the one that is in, until the revs have come far enough for the throttle; then the game changes up itself.
 * Own code, no table of the car's revs: the top is the revs that the lowest gears stop at with the throttle down. Whatever the revs do, a gear is let go when they
 * no longer rise for .35 s (the limiter, a hill, an even speed). Returns the highest gear to ask for, -1 = all of them */
struct ov_box { int gear, first, count; };
struct ov_sport { int gear; float top, peak; double rise, free; };
static int ov_sport(struct ov_sport *s, const struct ov_box *b, float rpm, float gas, float v, double now) {
    if (b->gear != s->gear) { s->gear = b->gear; s->peak = 0.f; s->rise = now; s->free = 0; }
    if (b->count < 3 || b->gear < b->first || b->gear >= b->count - 1 || !(gas > .2f) || !(rpm > 300.f) || !(v > 3.f)) { s->peak = 0.f; s->rise = now; return -1; }
    if (now < s->free) return -1;
    if (s->free > 0) { s->free = 0; s->peak = 0.f; s->rise = now; }
    if (rpm > s->top && s->top > 0.f) s->top = rpm;
    if (rpm > s->peak * 1.003f) { s->peak = rpm; s->rise = now; }
    int flat = now - s->rise > .35;
    if (flat && gas > .8f && b->gear <= b->first + 1 && !(s->top > 0.f) && s->peak > 2500.f) s->top = s->peak;
    float top = s->top > 0.f ? s->top : gas < .8f ? OV_REVS : 1e9f; /* not known yet: with the throttle down it is found, else a usual one */
    if (!flat && rpm < top * (.55f + .4f * ov_01(gas / .9f))) return b->gear;
    s->free = now + 1.5;
    return -1;
}

/* times */
struct ov_run { double from, last; float d, v, t[2]; int on; };
static void ov_told(const char *s) { logmsg("INFO", "driving times: %s", s); if (g_times) { char b[128]; snprintf(b, sizeof b, "VIREE VI | %s", s); notify_raw(b); } }
static int ov_goes(struct ov_run *r, int go, int gas, float v, double now, char *out, int size) { /* 1: over, there is something to say */
    if (!r->on) {
        if (!go) return 0;
        memset(r, 0, sizeof *r); r->on = 1; r->from = r->last = now;
    }
    if (now - r->last < 2) r->d += v * (float)(now - r->last);
    r->last = now;
    for (int i = 0; i < 2; i++) if (!(r->t[i] > 0.f) && v * 3.6f >= (i ? 200.f : 100.f)) r->t[i] = (float)(now - r->from);
    if (gas && v * 3.6f < 210.f) return 0;
    r->on = 0;
    if (!(r->t[0] > 0.f)) return 0;
    if (r->t[1] > 0.f) snprintf(out, (size_t)size, "0-100 km/h in %.2f s, 100-200 in %.2f s, %.0f m", (double)r->t[0], (double)(r->t[1] - r->t[0]), (double)r->d);
    else snprintf(out, (size_t)size, "0-100 km/h in %.2f s", (double)r->t[0]);
    return 1;
}
static int ov_stops(struct ov_run *r, float pedal, float v, double now, char *out, int size) {
    if (!r->on) {
        if (pedal < .3f || v * 3.6f < 95.f) return 0;
        memset(r, 0, sizeof *r); r->on = 1; r->from = r->last = now; r->v = v;
    }
    if (now - r->last < 2) r->d += v * (float)(now - r->last);
    r->last = now;
    if (v * 3.6f > 2.f) { if (pedal < .3f) r->on = 0; return 0; }
    r->on = 0;
    if (now - r->from < .4) return 0;
    snprintf(out, (size_t)size, "%.0f-0 km/h in %.1f m and %.2f s, brakes x%.2f", (double)r->v * 3.6, (double)r->d, now - r->from, (double)OV_STRENGTH[MX_BRAKES % 6]);
    return 1;
}
