/* helps.h - what better-driving (mirrox1337, sephirods; MIT) has as switches of the game's own, on the vehicle you drive (newer game update):
 * a seat belt (never thrown off or out), a sturdy vehicle (axles hold, wheels stay on, the engine does not wear out) and tyres that never burst.
 * A switch that was never on is never touched; one that is turned off is given back once. The game's scripts set them again now and then, so they
 * are sent again every 3 s. Steadying (a push against the sideways speed) and engine power need every frame: a thread of their own, through the own
 * driver's way into the game (eyes.h), never while that one drives. Braking for bends (bends.h) goes with the same push. And the indicators, while our own driver has the car: where the way turns, and
 * when it changes lanes. */
enum { HF_BELT, HF_AXLES, HF_WHEELS, HF_ENGINE, HF_TYRES, HF_MODEL, HF_CAR, HF_QUAD, HF_BIKE, HF_BICYCLE, HF_HIT, HF_RAIN, HF_PUSH, HF_N };
static const uint64_t HF[HF_N] = { 0xE4B883B7859ACA96ull, 0x5BA55E03DADDAC37ull, 0xFD8A04887C6EC83Bull, 0x58E3D977B71B3EC8ull, 0xCAEF901A142F5B16ull,
    0x6DEF2C9A2589560Cull, 0x53852E42645E00E9ull, 0xEAFCEB0E8164EABFull, 0xDEDA33888CCE42E0ull, 0xD7CA5AE9D45F5198ull, 0x38B06F0020E78AE1ull, 0x3ECFDDB46CE4A0B3ull,
    0xACCB24C8CE258313ull /* APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS: entity, kind, force at +18, +28 unread, three switches */ };
#define HS_VELOCITY 0x06a81e80u /* these four as own/driver.cpp has them */
#define HS_FORWARD 0x06a88f70u
#define HS_GROUNDED 0x06cbba30u
#define HS_INPUT 0x07bd9a90u
#define HS_HANDBRAKE 0x281E61A5u
static struct {
    uint32_t pid, fn[HF_N];
    int in, belt, strong, tyres, told, ind, kind; /* belt, strong, tyres: sent, to be given back; ind: 1 left, -1 right */
    struct ent me, car;                     /* whose they are */
    unsigned long next, again, wait;
} hp;

static int hp_open(void) {
    if (hp.in) return hp.in;
    gw_find(HF, hp.fn, HF_N);
    hp.in = hp.fn[HF_BELT] || hp.fn[HF_TYRES] || (hp.fn[HF_AXLES] && hp.fn[HF_WHEELS]) ? 1 : -1;
    int all = 1;
    for (int i = 0; i < HF_N; i++) all &= hp.fn[i] != 0;
    logmsg(all ? "OK" : "WARN", "driving helps: belt %08x, axles %08x, wheels %08x, engine %08x, tyres %08x%s", hp.fn[0], hp.fn[1], hp.fn[2], hp.fn[3], hp.fn[4], all ? "" : " (0 = not found)");
    if (!hp.fn[HF_PUSH]) logmsg("WARN", "driving helps: the push was not found: no steadying");
    return hp.in;
}
static int hp_put(int f, struct ent e, int v) { return hp.fn[f] ? sc_ent(hp.fn[f], e, (uint64_t)v, NULL) : 0; }
static int hp_belt(int on) { if (hp_put(HF_BELT, hp.me, on)) return -1; hp.belt = on; return 0; }
static int hp_strong(int on) {
    if (on) hp.strong = 1; /* before the calls: one without an answer may have gone through */
    if (hp_put(HF_AXLES, hp.car, on) || hp_put(HF_WHEELS, hp.car, !on) || hp_put(HF_ENGINE, hp.car, !on)) return -1;
    hp.strong = on;
    return 0;
}
static int hp_tyres(int on) { if (hp_put(HF_TYRES, hp.car, !on)) return -1; hp.tyres = on; return 0; }

/* ---- every frame: steadying and engine power ---- */
static struct {
    pthread_t th; int runs, kind; volatile int stop, mine; /* kind: 1 a car, 2 a motorcycle; mine: no Auto Drive now */
    struct ent car; uint32_t hit, rain, push;
} hs;
static const float HS_POWER[4] = { 1.f, 1.25f, 1.5f, 2.f };

static float hs_fade(float v, float full, float none) { float x = (none - v) / (none - full); return x < 0.f ? 0.f : x > 1.f ? 1.f : x; }
static float hs_deg(float y, float x) { /* the angle whose tangent is y/x, both 0 or more */
    int over = y > x;
    float t = over ? x / y : x > 0.f ? y / x : 0.f, q = t * t;
    t *= .999866f + q * (-.3302995f + q * (.180141f + q * (-.085133f + q * .0208351f)));
    return (over ? 1.5707963f - t : t) * 57.29578f;
}
/* m/s2 to the vehicle's right, against `side`; the numbers are the source's (logic.rs) */
static float hs_assist(uint32_t launch, uint32_t corner, float side, float ahead) {
    static const float lr[3] = { 0, 1.5f, 3.f }, lm[3] = { 0, 4.f, 6.f }, cr[3] = { 0, .6f, 1.2f }, cm[3] = { 0, 2.5f, 4.f };
    float s = side < 0.f ? -side : side, v, slip, l, c;
    if (!__builtin_isfinite(side) || !__builtin_isfinite(ahead) || ahead < .5f || s == 0.f) return 0.f;
    v = gw_len(s, ahead); slip = hs_deg(s, ahead);
    l = lr[launch] * s < lm[launch] ? lr[launch] * s : lm[launch];
    c = cr[corner] * s < cm[corner] ? cr[corner] * s : cm[corner];
    l *= hs_fade(v, 8.f, 14.f) * hs_fade(slip, 20.f, 45.f);
    c *= (1.f - hs_fade(v, 8.f, 14.f)) * hs_fade(slip, 8.f, 25.f);
    if (c > l) l = c;
    return side > 0.f ? -l : l;
}
#include "bends.h"
static int cn_drives(void); /* cine.h: the game's own auto drive has the car */
static void *hs_thread(void *x) {
    static float route[RC_MOST][4];
    struct own_op o[8];
    float slows = 0.f, gone = 0.f, from = 0.f;
    double looked = -9, frame = 0, eased = 0;
    int slot = -1, bends = 0, on = 0;
    float v[4], f[4], push = 0.f, peak = 0.f, rain = 0.f, hand;
    double rest = 0, when = 0, told = own_now() + 60, rained = -9;
    int helped = 0, asked = 0;
    (void)x;
    while (!hs.stop) {
        double now = own_now();
        int can = hs.push && hs.mine && (hs.kind == 1 || (hs.kind == 2 && g_bikes)), level = (int)g_bend % 3, brake = can && level && !cn_drives();
        int steady = can && (g_launch || g_corner || brake);
        int wet = steady && g_wet && hs.rain && now - rained > 1;
        if (!brake) { bn.n = 0; slows = 0.f; on = 0; looked = -9; }
        if (!steady && ey.power.x == 1.f) { usleep(50000); continue; }
        memset(o, 0, sizeof o);
        for (int i = 0; i < 5; i++) { o[i].a[0] = hs.car.a; o[i].a[1] = hs.car.b; }
        if (steady) {
            o[0].fn = HS_VELOCITY; o[1].fn = HS_FORWARD; o[2].fn = HS_GROUNDED; o[4].fn = hs.hit;
            o[3].fn = HS_INPUT; o[3].a[2] = HS_HANDBRAKE; o[3].a[3] = own_out(3, 0);
            if (wet) o[5].fn = hs.rain;
            if (brake) { o[7].fn = SC_POS; o[7].a[0] = hs.car.a; o[7].a[1] = hs.car.b; }
            if ((push != 0.f || slows != 0.f) && now - when < .1) { /* from the frame before */
                float p[4] = { push, -slows, 0.f, 0.f }; /* to its right, and forwards */
                o[6].fn = hs.push; o[6].a[0] = hs.car.a; o[6].a[1] = hs.car.b;
                memcpy(&o[6].a[3], p, 16);
                o[6].a[6] = o[6].a[7] = o[6].a[8] = 1;
                helped += push != 0.f;
                if ((push < 0.f ? -push : push) > peak) peak = push < 0.f ? -push : push;
            }
        }
        push = 0.f; slows = 0.f;
        if (own_ask(o, 8)) { usleep(50000); continue; } /* paused */
        asked++;
        now = own_now();
        if (now >= told) {
            if (helped) logmsg("INFO", "driving helps: steadied %d of %d frames in the last minute, strongest push %.1f m/s2", helped, asked, (double)peak);
            told = now + 60; helped = asked = 0; peak = 0.f; bends = 0;
        }
        if (!steady) continue;
        if (wet) { memcpy(&rain, o[5].ret, 4); rained = now; if (!__builtin_isfinite(rain) || rain < 0.f) rain = 0.f; if (rain > 1.f) rain = 1.f; }
        if (o[4].ret[0] & 0xff) rest = now + .5; /* it hit something */
        memcpy(v, o[0].ret, 16); memcpy(f, o[1].ret, 16); hand = o[3].out[0][0];
        float flat = gw_len(f[0], f[1]), speed = gw_len(gw_len(v[0], v[1]), v[2]);
        if (!(speed < 150.f) || !(flat > .1f) || !(flat < 1.1f)) continue;
        if (speed < 2.f) { on = 0; usleep(ey.power.x == 1.f ? 60000 : 0); continue; }
        if (now < rest || !(o[2].ret[0] & 0xff) || ((o[3].ret[0] & 0xff) && hand > .1f)) { on = 0; continue; } /* a pulled handbrake asks for the slide */
        if (brake && speed > BN_LEAST) {
            float at[4], go = gw_len(v[0], v[1]);
            memcpy(at, o[7].ret, 16);
            if (now - frame < .2) gone += speed * (float)(now - frame);
            frame = now;
            if (now - looked > .4 && go > 1.f && __builtin_isfinite(at[0]) && __builtin_isfinite(at[1])) {
                int n = 0, s;
                uint32_t sum;
                looked = now; gone = 0.f;
                for (s = 1; s >= 0 && !n; s--) { /* the mission's first: a race's course; else the way to the waypoint */
                    int k = own_route(s, route, RC_MOST, &sum);
                    if (k > 1 && (n = bn_look((const float (*)[4])route, k, at[0], at[1], v, go, level)) && s != slot) {
                        slot = s;
                        logmsg("OK", "bends: braking for them along %s, %d points", s ? "the race's course" : "the GPS line", k);
                    }
                }
                if (!n) bn.n = 0;
            }
            if (v[0] * f[0] + v[1] * f[1] > .8f * flat * speed) slows = bn_push(gone, speed); /* not backwards, and not in a spin */
            if (slows > 1.f) {
                if (!on) { on = 1; from = speed; }
                eased = now;
            } else if (on && now - eased > .3) {
                on = 0;
                if (bends++ < 8) logmsg("INFO", "bends: braked from %.0f to %.0f km/h at %.0f, %.0f", (double)from * 3.6, (double)speed * 3.6, (double)at[0], (double)at[1]);
            }
        }
        push = hs_assist(g_launch, g_corner, (v[0] * f[1] - v[1] * f[0]) / flat, v[0] * f[0] + v[1] * f[1] + v[2] * f[2]);
        if (g_wet) push *= 1.f + .5f * rain;
        if (hs.kind == 2) push *= .5f;
        when = now;
    }
    return NULL;
}
/* keep: the own driver has the car next, with the same power */
static void hs_stop(int keep) {
    if (hs.runs) { hs.stop = 1; pthread_join(hs.th, NULL); hs.runs = 0; }
    if (keep || !ey.power.fn || ey.runs) return;
    ey.power.x = 1.f; /* as built, once */
    for (int i = 0; i < 5 && ey_run(NULL, 0, NULL, 0); i++) usleep(20000);
    ey.power.fn = 0;
}
static void hs_start(unsigned long now) { /* helps_tick: the player drives hp.car */
    pthread_attr_t at;
    float x = HS_POWER[g_power & 3];
    int same = ey.power.fn && ey.power.car[0] == hp.car.a && ey.power.car[1] == hp.car.b;
    if (!same && ey.power.fn) hs_stop(0);
    if (same) ey.power.x = x;
    if (same && x == 1.f && !ey.runs) hs_stop(0);
    if (ey.runs && ((x == 1.f) || same)) return;
    if (hs.runs && (hs.car.a != hp.car.a || hs.car.b != hp.car.b)) hs_stop(1);
    if (x == 1.f && !((g_launch || g_corner || g_bend) && hp.fn[HF_PUSH] && (hp.kind == 1 || (hp.kind == 2 && g_bikes)))) { if (hs.runs) hs_stop(0); return; }
    if (ey.pid == sc.pid && ey.in < 0) return;
    if (!ey.runs && !hs.runs) {
        if ((long)(now - hp.wait) < 0) return;
        if (ey_open()) { hp.wait = now + 20000ul; return; }
    }
    if (x != 1.f && !same && sc_is(NR_POWER, 0x123, 0xad41e5e73182066bull)) {
        ey.power.car[0] = hp.car.a; ey.power.car[1] = hp.car.b; ey.power.x = x; __sync_synchronize(); ey.power.fn = NR_POWER;
        logmsg("OK", "driving helps: engine power x%.2f", (double)x);
    } else if (!ey.power.fn) ey.power.x = 1.f;
    if (hs.runs || ey.runs) return;
    memset(&hs, 0, sizeof hs);
    hs.kind = hp.kind; hs.car = hp.car; hs.hit = hp.fn[HF_HIT]; hs.rain = hp.fn[HF_RAIN]; hs.push = hp.fn[HF_PUSH]; hs.mine = ad.mode == AD_OFF;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 1u << 18);
    hs.runs = !pthread_create(&hs.th, &at, hs_thread, NULL);
    pthread_attr_destroy(&at);
}
static int hp_kind(void) { /* 1 a car or a quad, 2 a motorcycle, 0 anything else, -1 no answer */
    uint64_t m[2], r[2];
    static const int f[4] = { HF_CAR, HF_QUAD, HF_BICYCLE, HF_BIKE }, is[4] = { 1, 1, 0, 2 };
    if (!hp.fn[HF_MODEL]) return 0;
    if (sc_ent(hp.fn[HF_MODEL], hp.car, 0, m)) return -1;
    for (int i = 0; i < 4; i++) {
        if (!hp.fn[f[i]]) continue;
        if (sc_call(hp.fn[f[i]], (uint64_t[10]){ m[0] }, r)) return -1;
        if (r[0] & 0xff) return is[i];
    }
    return 0;
}

static void hp_blink(int to) { /* 1 left, -1 right, 0 neither */
    if (fp.n) { hp.ind = 2; return; } /* they flash at somebody: afterwards */
    if (to == hp.ind || !tv_has(TF_BLINK)) return;
    if (sc_call(tf.fn[TF_BLINK], (uint64_t[10]){ ad.car.a, ad.car.b, 1, (uint64_t)(to == 1) }, NULL) ||
        sc_call(tf.fn[TF_BLINK], (uint64_t[10]){ ad.car.a, ad.car.b, 0, (uint64_t)(to == -1) }, NULL)) { hp.ind = 2; return; } /* not known: again */
    hp.ind = to;
}
static void helps_tick(uint32_t pid, uint64_t base, unsigned long now) {
    struct ent me, car;
    int c, fresh;
    if (hp.pid != pid) { if (hs.runs) { hs.stop = 1; pthread_join(hs.th, NULL); hs.runs = 0; } ey.power.fn = 0; memset(&hp, 0, sizeof hp); hp.pid = pid; hp.next = now + 30000ul; hp.wait = now; }
    hs.mine = ad.mode == AD_OFF;
    if (sc.pid == pid && ad.mode != AD_OFF && ad.own == 2) {
        if (g_ind || hp.ind) { if (tf_open()) hp_blink(g_ind ? g_own_turn : 0); }
    } else if (hp.ind) { if (sc.pid == pid && ad.car.a && ln_obj(ad.car)) hp_blink(0); else hp.ind = 0; }
    if ((long)(now - hp.next) < 0 || hp.in < 0) return;
    if (!g_belt && !g_strong && !g_tyres && !g_launch && !g_corner && !g_bend && !g_power && !hp.belt && !hp.strong && !hp.tyres && !hs.runs && !ey.power.fn) return;
    hp.next = now + 1000ul;
    if (sc_open(pid, base) || hp_open() < 0) return;
    if ((c = sc_car(&me, &car)) < 0) { hp.next = now + 3000ul; return; } /* paused, or loading */
    if (c) { hs_stop(0); hp.car.a = hp.car.b = 0; hp.strong = hp.tyres = 0; return; } /* on foot: a car that was left keeps what it has */
    if ((c = sc_drives(me, car)) != 1) { if (!c) hs_stop(0); return; }
    fresh = me.a != hp.me.a || me.b != hp.me.b || car.a != hp.car.a || car.b != hp.car.b;
    if (fresh) { hp.me = me; hp.car = car; hp.strong = hp.tyres = 0; hp.kind = -1; }
    if (hp.kind < 0) hp.kind = hp_kind();
    if (hp.kind >= 0) hs_start(now);
    if (hp.belt && !g_belt) hp_belt(0);
    if (hp.strong && !g_strong) hp_strong(0);
    if (hp.tyres && !g_tyres) hp_tyres(0);
    if (!fresh && (long)(now - hp.again) < 0 && hp.belt >= (int)g_belt && hp.strong >= (int)g_strong && hp.tyres >= (int)g_tyres) return;
    hp.again = now + 3000ul;
    if ((g_belt && hp_belt(1)) || (g_strong && hp_strong(1)) || (g_tyres && hp_tyres(1))) { hp.again = now; hp.next = now + 3000ul; return; }
    if (fresh && hp.told++ < 5) logmsg("OK", "driving helps: on this vehicle: belt %u, sturdy %u, tyres %u, steadying %u/%u, braking for bends %u, power %u; it is %s", g_belt, g_strong, g_tyres, g_launch, g_corner, g_bend, g_power,
                                       hp.kind == 1 ? "a car" : hp.kind == 2 ? "a motorcycle" : "something else");
}
static void helps_gone(void) { /* the game was closed: its thread went on asking the game that was gone, 20 times a second, until the next one was attached (v2.0.99's log) */
    if (hs.runs) { hs.stop = 1; pthread_join(hs.th, NULL); hs.runs = 0; }
    ey.power.fn = 0; ey.power.x = 1.f;
}
static void helps_off(uint32_t pid) { /* this ELF ends */
    hs_stop(0);
    if (hp.pid != pid || sc.pid != pid || hp.in <= 0) return;
    if (hp.belt) hp_belt(0);
    if (hp.car.a && ln_obj(hp.car)) { if (hp.strong) hp_strong(0); if (hp.tyres) hp_tyres(0); }
}
