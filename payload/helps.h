/* helps.h - what better-driving (mirrox1337, sephirods; MIT) has as switches of the game's own, on the vehicle you drive (newer game update):
 * a seat belt (never thrown off or out), a sturdy vehicle (axles hold, wheels stay on, the engine does not wear out) and tyres that never burst.
 * A switch that was never on is never touched; one that is turned off is given back once. The game's scripts set them again now and then, so they
 * are sent again every 3 s. Steadying (a push against the sideways speed) and engine power need every frame: a thread of their own, through the own
 * driver's way into the game (eyes.h), never while that one drives. Braking for bends (bends.h) goes with the same push. And the indicators, while our own driver has the car: where the way turns, and
 * when it changes lanes. */
enum { HF_BELT, HF_AXLES, HF_WHEELS, HF_ENGINE, HF_TYRES, HF_MODEL, HF_CAR, HF_QUAD, HF_BIKE, HF_BICYCLE, HF_HIT, HF_RAIN, HF_PUSH, HF_RPM, HF_SHOVE, HF_N };
static const uint64_t HF[HF_N] = { 0xE4B883B7859ACA96ull, 0x5BA55E03DADDAC37ull, 0xFD8A04887C6EC83Bull, 0x58E3D977B71B3EC8ull, 0xCAEF901A142F5B16ull,
    0x6DEF2C9A2589560Cull, 0x53852E42645E00E9ull, 0xEAFCEB0E8164EABFull, 0xDEDA33888CCE42E0ull, 0xD7CA5AE9D45F5198ull, 0x38B06F0020E78AE1ull, 0x3ECFDDB46CE4A0B3ull,
    0xACCB24C8CE258313ull /* APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS: entity, kind, force at +18, +28 unread, three switches */,
    0xC69FD0AC27EBDCDCull /* named GET_VEHICLE_ENVEFF_SCALE; the engine's turns a minute (VISE's reading of the PC game) */,
    0xCCC0F63B0EA170A2ull /* APPLY_FORCE_TO_ENTITY: entity, kind, force at +18, where at +28, bone, five switches (13 arguments, as better-driving sends them) */ };
#define HS_VELOCITY 0x06a81e80u /* these four as own/driver.cpp has them */
#define HS_FORWARD 0x06a88f70u
#define HS_GROUNDED 0x06cbba30u
#define HS_INPUT 0x07bd9a90u
#define HS_HANDBRAKE 0x281E61A5u
#define HS_HASNITRO 0x06cb55c0u
#define HS_NITROON 0x06cc14d0u
#define HS_SETINT 0x07bda250u
#define HS_GEARS 0x06cc9b80u /* the highest and the lowest gear a car may use, -1 = its own highest */
#define HS_GEARS_ID 0xAD1695F626AD9EE8ull
/* for speedo.h: the vehicle that the player drives, and its speed in m/s where somebody here knows it anyway */
static volatile int g_sp_sits; static struct ent g_sp_car; static volatile float g_sp_v; static volatile double g_sp_at;
#include "own/nitro.h"
#include "own/learn.h"
#include "own/stick.h"
static struct {
    uint32_t pid, fn[HF_N];
    int in, belt, strong, tyres, told, ind, kind; /* belt, strong, tyres: sent, to be given back; ind: 1 left, -1 right */
    struct ent me, car;                     /* whose they are */
    unsigned long next, again, wait;
    float top; struct ent topcar; int topin; /* top speed: per cent more, and whose */
} hp;

static int hp_open(void) {
    if (hp.in) return hp.in;
    gw_find(HF, hp.fn, HF_N);
    hp.in = hp.fn[HF_BELT] || hp.fn[HF_TYRES] || (hp.fn[HF_AXLES] && hp.fn[HF_WHEELS]) ? 1 : -1;
    int all = 1;
    for (int i = 0; i < HF_N; i++) all &= hp.fn[i] != 0;
    logmsg(all ? "OK" : "WARN", "driving helps: belt %08x, axles %08x, wheels %08x, engine %08x, tyres %08x%s", hp.fn[0], hp.fn[1], hp.fn[2], hp.fn[3], hp.fn[4], all ? "" : " (0 = not found)");
    if (!hp.fn[HF_PUSH]) logmsg("WARN", "driving helps: the push was not found: no steadying");
    if (!hp.fn[HF_RPM]) logmsg("WARN", "driving helps: the engine's speed was not found: no launch control");
    if (!hp.fn[HF_SHOVE]) logmsg("WARN", "driving helps: the push at a place was not found: slides are not caught");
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
    struct ent car; uint32_t hit, rain, push, rpm, power, id, shove; int gears; struct ent me; volatile int jason, races, leon, sticks; /* sticks: another of the game's drivers has it: stick to ground only */ /* leon: the driving type Leonida, which gets the nitrous only */ volatile float left, more; /* more: of the power that was added, 0 to 1; power: NR_POWER, 0 = not known; left: of the engine's power;
     * jason: the game's own driver has the car, 1 = to the waypoint, 2 = in a race */
} hs;
static const float HS_POWER[6] = { 1.f, 1.25f, 1.5f, 2.f, 3.f, 5.f }, HS_GRIP[4] = { 1.f, 1.5f, 2.f, 3.f };

static float hs_fade(float v, float full, float none) { float x = (none - v) / (none - full); return x < 0.f ? 0.f : x > 1.f ? 1.f : x; }
static float hs_powers(float x) { return (x > 1.f ? 1.f + (x - 1.f) * hs.more : x) * hs.left; }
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
/* how much of the added engine power the tyres can take now, 0 to 1: all of it straight on, less the harder it turns, none once the car slides. With x5 the wheels
 * spun in every fast bend (the user, 2026-12-30: "sladdar den ofta och jag har svart att styra"); traction control took its share of the x5 only.
 * across: m/s2 that the bend asks for; slip: degrees */
static float hs_takes(float across, float slip) { return hs_fade(across, 3.f, 9.f) * hs_fade(slip, 2.f, 7.f); }
/* m/s2 more backwards while you reverse at v m/s: fades out towards the speed that it is for, so that nothing holds the car there */
static float hs_back(uint32_t level, float pedal, float v) {
    static const float most[3] = { 0, 17.f, 25.f }, pull[3] = { 0, 5.f, 8.f };
    if (!level || !(pedal > .1f) || !(v > 1.f)) return 0.f;
    return pull[level] * pedal * hs_fade(v, .7f * most[level], most[level]);
}
/* m/s2 onto the road for so much grip (Kerosene by ACDevkit, MIT): full from 72 km/h, nothing at a standstill */
static float hs_down(float grip, float v) {
    float k = v / 20.f;
    if (!(grip > 1.01f) || !(v > 1.f)) return 0.f;
    if (k > 1.f) k = 1.f;
    return (grip - 1.f) * 9.81f * k * k;
}
/* m/s2 to the right on the back of the car, against its slide: the back wheels' own sideways speed is the car's and what its turning adds
 * (turn: rad/s, to the left is more than 0). In a bend that holds it is about 0, so the steering stays yours; only a back that steps out is pushed.
 * After what Formula GTA's drivers do with the wheel (less turning than now, once the slip is past a limit), as grip instead of steering. */
#define HS_AXLE 1.4f
static float hs_tail(uint32_t level, float side, float ahead, float turn) {
    static const float rate[3] = { 0, 3.f, 6.f }, most[3] = { 0, 5.f, 9.f };
    float back = side + turn * HS_AXLE, s = back < 0.f ? -back : back, slip, p;
    if (!level || level > 2 || !__builtin_isfinite(back) || !__builtin_isfinite(ahead) || ahead < .5f) return 0.f;
    slip = hs_deg(s, ahead);
    p = rate[level] * s < most[level] ? rate[level] * s : most[level];
    p *= (1.f - hs_fade(ahead, 5.f, 10.f)) * (1.f - hs_fade(slip, 8.f, 18.f)) * hs_fade(slip, 65.f, 80.f);
    return back > 0.f ? -p : p;
}
/* You steer into the turn that the back makes: then it is wanted, and pushing against it took the steering away (the console, v2.0.115: "hard to steer",
 * at Strong). Only a quarter of the push then, all of it again once the slide is past 32 degrees. Which way the wheel reads is seen from driving. */
static float hs_yours(float *way, float wheel, float turn, float slip, float speed) {
    float w = wheel < 0.f ? -wheel : wheel, t = turn < 0.f ? -turn : turn, with = wheel * turn;
    if (!__builtin_isfinite(with)) return 1.f;
    if (slip < 4.f && speed > 6.f && w > .15f && t > .05f) { *way += with > 0.f ? .1f : -.1f; if (*way > 3.f) *way = 3.f; if (*way < -3.f) *way = -3.f; }
    if (w < .12f || (*way > .5f && with < 0.f) || (*way < -.5f && with > 0.f)) return 1.f; /* let go, or steered against it: help */
    return 1.f - .75f * hs_fade(slip, 20.f, 32.f);
}
#include "bends.h"
#include "overhaul.h"
#define HS_L2 0x100u
#define HS_R2 0x200u
#define HS_STEER 0x74D5E091u /* only read, never told */
#define HS_NITRO 0x0ED3880Eu
#define HS_ONROAD 0x06bf3dd0u /* own/driver.cpp's kOnRoad: whether a place is on a road */
enum { HS_OPS = 19, HS_ALL = 27 }; /* the last eight: the controls that launch control holds */
/* the car's gears: a block of its own that the game's functions for them read: +0xd4 the one that is in, +0xe4 how many, +0xec the lowest allowed, +0xf8 the first.
 * PC's places (Driving Overhaul's notes) and 16 bytes; 0 = not there */
static int hs_box(uint64_t at, struct ov_box *b, int *low) {
    int32_t w[10];
    if (!at || rd(sc.pid, at + 0xd4, w, sizeof w)) return 0;
    b->gear = w[0]; b->count = w[4]; b->first = w[9]; *low = w[6];
    if (b->count < 1 || b->count > 16 || b->gear < 0 || b->gear >= b->count || *low < 0 || *low >= b->count) return 0;
    if (b->first < 1 || b->first > 2 || b->first >= b->count) b->first = 1;
    return 1;
}
static int cn_drives(void); /* cine.h: the game's own auto drive has the car */
static volatile int hs_course; /* hs_race, once a second */
static void *hs_thread(void *x) {
    static float route[RC_MOST][4];
    struct own_op o[HS_ALL];
    struct ov_slip spin = { 0 };
    struct ov_run goes = { 0 }, stops = { 0 };
    int launch = OV_IDLE, cut = 0, told_rpm = 0, cuts = 0;
    float most = OV_REVS, rpm = -1.f;
    double up[2] = { -9, -9 };
    char said[128];
    float down = 0.f, slows = 0.f, gone = 0.f, from = 0.f;
    double looked = -9, frame = 0, eased = 0;
    int slot = -1, bends = 0, on = 0;
    struct as_in ai;
    int begun = 0, has = -1, nitro = 0, held = 0;
    double seen = -9, last = 0;
    float v[4], f[4], push = 0.f, peak = 0.f, rain = 0.f, hand;
    float across = 0.f, shove = 0.f, turn = 0.f, way = 0.f, wheel = 0.f, nose[2] = { 0.f, 0.f }, worst = 0.f, hard = 0.f;
    float spot[4] = { 0.f, 0.f, 0.f, 0.f }; /* where the car was a frame ago; the last: known */
    int road = 1;
    double nosed = 0, slid = 0, slides_s = 0;
    int slides = 0, sliding = 0;
    struct ov_sport box = { 0 };
    struct ov_box gears = { 0 };
    int most_gear = -1, sent = -1, low = 0, held_up = 0, boxed = 0;
    uint64_t gear_at = 0;
    double gear_look = -9, gear_sent = 0;
    double rest = 0, when = 0, told = own_now() + 60, rained = -9;
    struct st_car st = { 0 };
    int eases = 0;
    int helped = 0, asked = 0, learns = 0, saves = 0;
    double learnt = -9;
    (void)x;
    while (!hs.stop) {
        double now = own_now();
        if (hs.kind == 1 && hs_course && now - learnt > .1) { learnt = now; if (!learns) { learns = 1; lc_begin(); } lc_look(now, 1); }
        else if (learns && !hs_course) { learns = 0; lc_end(); }
        int can = hs.push && hs.mine && (hs.kind == 1 || (hs.kind == 2 && g_bikes)), level = (int)g_bend % 3, brake = can && level && !cn_drives();
        int jason = hs.kind == 1 && !hs.mine && !cn_drives() ? hs.jason : 0;
        /* not while the game's own auto drive has the car: launch control took the R2 and L2 that choose its speed (cine.h), and nobody brakes or gives gas */
        int extra = can && hs.kind == 1 && !cn_drives() && (g_tc || g_sc || MX_BRAKES || g_lc || g_times || g_back || (g_gear && hs.gears));
        int tail = can && hs.kind == 1 && g_tail && hs.shove;
        int steady = can && (tail || g_launch || g_corner || brake || extra || ((MX_GRIP || MX_DIRT || g_stick) && hs.kind == 1)), n = HS_OPS;
        int sticks = g_stick && !steady && !jason && hs.sticks && !hs.mine && hs.push && hs.kind == 1 && !cn_drives(); /* for a driver of the game's */
        int where = (steady || jason) && hs.kind == 1 && MX_GRIP != MX_DIRT;
        int wet = steady && g_wet && hs.rain && now - rained > 1;
        if (!brake) { bn.n = 0; slows = 0.f; on = 0; looked = -9; }
        if (!extra) { hs.left = 1.f; launch = OV_IDLE; most_gear = -1; }
        if (!jason) nitro = 0;
        if (!steady) hs.more = 1.f;
        if (jason && !begun) {
            struct own_trip t = { { hs.me.a, hs.me.b }, { hs.car.a, hs.car.b }, hs.id, 1, 1, { 0.f, 0.f, 0.f }, 0, 0 };
            ey.t.car[0] = hs.car.a; ey.t.car[1] = hs.car.b; /* whose the game's list of vehicles is asked for */
            begun = 1;
            as_begin(&t, now);
            memset(o, 0, sizeof *o);
            o[0].fn = HS_HASNITRO; o[0].a[0] = hs.car.a; o[0].a[1] = hs.car.b;
            if (!own_ask(o, 1)) { int is = (o[0].ret[0] & 0xff) != 0; has = 1; logmsg("INFO", is ? "nitrous: this car has it" : "nitrous: the game says that this car has none (an electric one?): Jason asks for it all the same"); }
            continue;
        }
        if (!steady && !jason && !sticks && !held && !cut && sent < 0 && ey.power.x == 1.f) { usleep(50000); continue; }
        memset(o, 0, sizeof o);
        for (int i = 0; i < HS_OPS; i++) { o[i].a[0] = hs.car.a; o[i].a[1] = hs.car.b; }
        if (steady) {
            o[0].fn = HS_VELOCITY; o[1].fn = HS_FORWARD; o[2].fn = HS_GROUNDED; o[4].fn = hs.hit;
            o[3].fn = HS_INPUT; o[3].a[2] = HS_HANDBRAKE; o[3].a[3] = own_out(3, 0);
            if (wet) o[5].fn = hs.rain;
            if (brake || where) o[7].fn = SC_POS;
            if (tail) { o[12].fn = HS_INPUT; o[12].a[2] = HS_STEER; o[12].a[3] = own_out(12, 0); }
            if (extra) {
                o[8].fn = o[9].fn = HS_INPUT; o[8].a[2] = OV_BRAKES; o[8].a[3] = own_out(8, 0); o[9].a[2] = OV_THROTTLE; o[9].a[3] = own_out(9, 0);
                o[10].fn = hs.rpm;
            }
            if (launch == OV_HOLDS || launch == OV_GOES) { /* the brakes and the handbrake on until it goes; the revs by the throttle, with cuts that crackle */
                float hold = most * OV_HOLD[g_revs & 3], c[3];
                static const uint32_t what[4] = { OV_BRAKES, HS_HANDBRAKE, OV_THROTTLE };
                c[0] = c[1] = launch == OV_HOLDS;
                c[2] = launch == OV_GOES ? (g_tc && spin.bad >= .5f ? 0.f : 1.f) : rpm >= hold || (rpm > hold * .9f && now * 1000 - 130. * (double)(int64_t)(now * 1000 / 130.) < 55) ? 0.f : 1.f;
                for (int i = 0; i < 3; i++, n += 2) {
                    o[n].fn = OV_CONTROLS; o[n].flags = 1 | 4; o[n].a[0] = hs.id;
                    o[n + 1].fn = OV_TELL; o[n + 1].flags = 1; o[n + 1].a[1] = (uint64_t)what[i] << 32; o[n + 1].a[2] = 100; o[n + 1].a[3] = 1;
                    memcpy(&o[n + 1].a[4], &c[i], 4);
                }
            }
            if ((push != 0.f || slows != 0.f || down != 0.f) && now - when < .1) { /* from the frame before */
                float p[4] = { push + across, -slows, -down, 0.f }; /* to its right, forwards, and up */
                o[6].fn = hs.push;
                memcpy(&o[6].a[3], p, 16);
                o[6].a[6] = o[6].a[7] = o[6].a[8] = 1;
                helped += push != 0.f;
                if ((push < 0.f ? -push : push) > peak) peak = push < 0.f ? -push : push;
            }
        }
        if (steady && shove != 0.f && now - when < .1) { /* on the back of the car, to its right */
            float p[4] = { shove, 0.f, 0.f, 0.f }, at[4] = { 0.f, -HS_AXLE, 0.f, 0.f };
            uint64_t yes = 1;
            o[16].fn = hs.shove;
            memcpy(&o[16].a[3], p, 16); memcpy(&o[16].a[5], at, 16);
            o[16].a[8] = o[16].a[9] = o[16].a[10] = o[16].a[11] = 1; /* both the car's own way round, by its weight */
            memcpy(o[16].out[0], &yes, 8); /* the thirteenth stands right after the twelve */
            if ((shove < 0.f ? -shove : shove) > hard) hard = shove < 0.f ? -shove : shove;
        }
        if (jason) {
            o[0].fn = HS_VELOCITY; o[1].fn = HS_FORWARD; o[2].fn = HS_GROUNDED; o[4].fn = hs.hit; o[7].fn = SC_POS; o[13].fn = SC_SEAT; o[13].a[2] = 0xffffffffu;
            o[3].fn = o[8].fn = o[9].fn = o[12].fn = HS_INPUT;
            o[3].a[2] = HS_HANDBRAKE; o[8].a[2] = OV_BRAKES; o[9].a[2] = OV_THROTTLE; o[12].a[2] = HS_STEER;
            o[3].a[3] = own_out(3, 0); o[8].a[3] = own_out(8, 0); o[9].a[3] = own_out(9, 0); o[12].a[3] = own_out(12, 0);
            if (hs.rain && now - rained > 1) { o[5].fn = hs.rain; wet = 1; }
            if (has > 0) o[14].fn = HS_NITROON;
        }
        if (sticks) { o[0].fn = HS_VELOCITY; o[1].fn = HS_FORWARD; o[2].fn = HS_GROUNDED; o[4].fn = hs.hit; }
        if ((jason || sticks) && !steady && hs.push && (slows != 0.f || down != 0.f) && now - when < .1) { /* held back for what he would miss, and pressed onto the road */
            float p[4] = { 0.f, -slows, -down, 0.f };
            o[6].fn = hs.push;
            memcpy(&o[6].a[3], p, 16);
            o[6].a[6] = o[6].a[7] = o[6].a[8] = 1;
        }
        if (where && spot[3] > 0.f) { o[18].fn = HS_ONROAD; memcpy(&o[18].a[0], spot, 12); o[18].a[2] = hs.car.a; o[18].a[3] = hs.car.b; }
        if (nitro || held) { o[15].fn = HS_SETINT; o[15].a[2] = HS_NITRO; o[15].a[3] = nitro ? 2 : 0; held = nitro; }
        if (hs.power && !ey.power.fn && (cut || hs.left < .999f)) { /* only while there is less of it, and once as built */
            float x = hs.left < .999f ? hs.left : 1.f;
            o[11].fn = hs.power; memcpy(&o[11].a[2], &x, 4);
        }
        if (most_gear != sent || (sent >= 0 && now - gear_sent > .5)) { /* sent again now and then: the game's scripts have the same function */
            o[17].fn = HS_GEARS; o[17].a[2] = (uint32_t)most_gear; o[17].a[3] = (uint32_t)low;
            gear_sent = now; sent = most_gear;
        }
        push = 0.f; slows = 0.f; across = 0.f; shove = 0.f; down = 0.f;
        if (own_ask(o, n)) { usleep(50000); continue; } /* paused */
        if (o[18].fn) road = (o[18].ret[0] & 0xff) != 0;
        if (o[7].fn) { memcpy(spot, o[7].ret, 12); spot[3] = __builtin_isfinite(spot[0]) && __builtin_isfinite(spot[1]) && __builtin_isfinite(spot[2]); }
        cut = o[11].fn && hs.left < .999f;
        asked++;
        now = own_now();
        if (now >= told) {
            if (helped) logmsg("INFO", "driving helps: steadied %d of %d frames in the last minute, strongest push %.1f m/s2", helped, asked, (double)peak);
            told = now + 60; helped = asked = 0; peak = 0.f; bends = 0;
            if (cuts) logmsg("INFO", "driving helps: less power in %d frames (traction %u, stability %u)", cuts, g_tc, g_sc);
            cuts = 0;
            if (st.frames) logmsg("INFO", "stick to ground: pressed in %d frames in the last minute, %.1f m/s2 at most; off its wheels %d times", st.frames, (double)st.most, st.hops);
            st.frames = st.hops = 0; st.most = 0.f;
            if (eases) logmsg("INFO", "driving helps: less of the added power in %d frames, in bends and slides", eases);
            eases = 0;
            if (slides) logmsg("INFO", "slides: %d caught in the last minute, %.1f s each, %.0f degrees at most, hardest push %.1f m/s2", slides, slides_s / slides, (double)worst, (double)hard);
            slides = 0; slides_s = 0; worst = hard = 0.f;
        }
        if (!steady && !jason && !sticks) continue;
        if (wet) { memcpy(&rain, o[5].ret, 4); rained = now; if (!__builtin_isfinite(rain) || rain < 0.f) rain = 0.f; if (rain > 1.f) rain = 1.f; }
        if (o[4].ret[0] & 0xff) rest = now + .5; /* it hit something */
        memcpy(v, o[0].ret, 16); memcpy(f, o[1].ret, 16); hand = o[3].out[0][0];
        float flat = gw_len(f[0], f[1]), speed = gw_len(gw_len(v[0], v[1]), v[2]);
        if (speed < 200.f) { g_sp_v = speed; g_sp_at = now; }
        if (!(speed < 150.f) || !(flat > .1f) || !(flat < 1.1f)) continue;
        float ahead = v[0] * f[0] + v[1] * f[1] + v[2] * f[2], side = (v[0] * f[1] - v[1] * f[0]) / flat, stick = 0.f, pedal = 0.f, gas = 0.f, back = 0.f;
        if (hs.kind == 1) { /* not after a hit, going sideways or backwards, or with the handbrake */
            stick = st_press(&st, hs.races && !hs.mine ? 0 : g_stick, (o[2].ret[0] & 0xff) != 0, ahead > .8f * speed ? speed : 0.f, v[2], now);
            if (now < rest || ((o[3].ret[0] & 0xff) && hand > .1f)) stick = 0.f;
        }
        if (sticks) { down = stick; when = now; continue; }
        if (extra) {
            if (o[8].ret[0] & 0xff) pedal = o[8].out[0][0];
            if (o[9].ret[0] & 0xff) gas = o[9].out[0][0];
            back = gas < 0.f ? -gas : gas < .05f ? pedal : 0.f; /* reversing reads as less than no gas; or as the brakes */
            if (!(back <= 1.f)) back = 0.f;
            if (gas < 0.f && -gas > pedal) pedal = -gas; /* the brake trigger can come as that */
            if (!(pedal >= 0.f && pedal <= 1.f)) pedal = 0.f;
            if (!(gas >= 0.f && gas <= 1.f)) gas = 0.f;
            rpm = -1.f;
            if (hs.rpm) memcpy(&rpm, o[10].ret, 4);
            if (!(rpm > 0.f && rpm < 30000.f)) rpm = -1.f;
            if (g_gear && hs.gears) {
                if (now - gear_look > 1) { gear_look = now; gear_at = ln_block(ln_obj(hs.car), 0x40000, 0x0dbf7fc4, 0x10, 0x108); }
                int l = 0, was = most_gear;
                if (!hs_box(gear_at, &gears, &l)) { most_gear = -1; gear_at = 0; }
                else {
                    if (sent < 0) low = l;
                    if (!boxed) { boxed = 1; logmsg("OK", "gearbox: sport: %d gears, %d is in, %d is the first, %.0f turns", gears.count, gears.gear, gears.first, (double)rpm); }
                    most_gear = launch == OV_IDLE && ahead > 0.f ? ov_sport(&box, &gears, rpm, gas, speed, now) : -1;
                    if (was >= 0 && most_gear < 0 && box.free > 0 && held_up++ < 12) logmsg("INFO", "gearbox: sport: gear %d let up at %.0f turns, %.0f km/h (top %.0f)", gears.gear, (double)rpm, (double)speed * 3.6, (double)box.top);
                }
            } else most_gear = -1;
            if (rpm > most) most = rpm;
            if (rpm > 0.f && !told_rpm) { told_rpm = 1; logmsg("OK", "driving helps: the engine turns %.0f a minute", (double)rpm); }
            uint16_t keys = 0, less_;
            if (g_lc && !rd(sc.pid, sc.base + SC_CTL + 2, &keys, 2) && (less_ = keys & ~(HS_L2 | HS_R2)) != keys) wr(sc.pid, sc.base + SC_CTL + 2, &less_, 2);
            if (keys & HS_L2) up[0] = now;
            if (keys & HS_R2) up[1] = now;
            if (g_lc && rpm > 0.f && hs.id) { /* the triggers themselves: the car's controls say what we told them */
                int was = launch;
                launch = ov_launch(launch, now - up[1] < .08, now - up[0] < .08, speed);
                if (launch != was && (launch == OV_HOLDS || launch == OV_GOES)) logmsg("INFO", launch == OV_HOLDS ? "launch control: holds %.0f turns a minute" : "launch control: off it goes, at %.0f", launch == OV_HOLDS ? (double)(most * OV_HOLD[g_revs & 3]) : (double)rpm);
            } else launch = OV_IDLE;
            if (ov_goes(&goes, launch == OV_GOES, launch == OV_GOES || gas > .3f, speed, now, said, sizeof said)) ov_told(said);
            if (ov_stops(&stops, ahead > 0.f || speed < 1.f ? pedal : 0.f, speed, now, said, sizeof said)) ov_told(said);
        }
        if (jason) {
            float at[4];
            memcpy(at, o[7].ret, 16);
            memset(&ai, 0, sizeof ai);
            ai.now = now; ai.dt = last > 0 && now > last ? (float)(now - last) : .025f; last = now;
            memcpy(ai.at, at, 8); memcpy(ai.v, v, 8); memcpy(ai.nose, f, 8);
            if (o[12].ret[0] & 0xff) ai.wheel = o[12].out[0][0];
            if (o[9].ret[0] & 0xff) ai.gas = o[9].out[0][0];
            if (o[8].ret[0] & 0xff) ai.brake = o[8].out[0][0];
            ai.rain = rain; ai.ground = (o[2].ret[0] & 0xff) != 0; ai.hit = (o[4].ret[0] & 0xff) != 0;
            ai.handbrake = (o[3].ret[0] & 0xff) && hand > .1f;
            if (!__builtin_isfinite(at[0]) || !__builtin_isfinite(at[1]) || !__builtin_isfinite(ai.wheel)) continue;
            if (o[13].ret[0] != hs.me.a || o[13].ret[1] != hs.me.b) { nitro = 0; continue; }
            if (now - seen > .2) { seen = now; as_look(now, ai.at, ai.nose, jason == 2 ? 1 : 0); }
            nitro = as_nitro(&ai, has > 0 && (o[14].ret[0] & 0xff) != 0) && has > 0 && (hs.leon || g_jn);
            slows = hs.leon ? 0.f : as_slows();
            if (ai.ground && !ai.hit) down = hs_down(HS_GRIP[hs.races && (road ? MX_GRIP : MX_DIRT) < 2 ? 2 : (road ? MX_GRIP : MX_DIRT) & 3], ahead > 0.f ? speed : 0.f);
            down += stick;
            if (slows > 2.f && ahead > .8f * speed) { if (now - eased > 1 && saves++ < 30) logmsg("INFO", "Speed it up: helps him brake at %.0f km/h, %.0f, %.0f", (double)speed * 3.6, (double)at[0], (double)at[1]); eased = now; }
            if (ahead < .8f * speed) slows = 0.f;
            when = now;
        }
        if (!steady) continue;
        { /* how fast it turns, from where the nose points */
            float x = f[0] / flat, y = f[1] / flat, dt = (float)(now - nosed);
            float is = dt > .004f && dt < .1f ? (nose[0] * y - nose[1] * x) / dt : 0.f;
            turn = dt < .1f ? turn + .4f * (is - turn) : 0.f;
            nose[0] = x; nose[1] = y; nosed = now;
        }
        float less = 1.f;
        if (extra && launch == OV_IDLE && (g_tc || g_sc) && !(o[4].ret[0] & 0xff) && (o[2].ret[0] & 0xff) && !((o[3].ret[0] & 0xff) && hand > .1f)) {
            float a = ahead < 0.f ? -ahead : ahead;
            less = ov_power(g_tc, g_sc, gas, speed, hs_deg(side < 0.f ? -side : side, a > 1.f ? a : 1.f), ov_spins(&spin, rpm, speed, gas, now));
            cuts += less < .999f;
        } else if (launch == OV_GOES) ov_spins(&spin, rpm, speed, 1.f, now);
        hs.left += (less - hs.left) * (less < hs.left ? .3f : .08f);
        if (less == 1.f && (hs.left > .998f || launch != OV_IDLE || hand > .1f)) hs.left = 1.f;
        {
            float is = turn < 0.f ? -turn : turn, a = ahead < 0.f ? -ahead : ahead, to = speed < 8.f ? 1.f : hs_takes(is * speed, hs_deg(side < 0.f ? -side : side, a > 1.f ? a : 1.f));
            hs.more += (to - hs.more) * (to < hs.more ? .4f : .06f); /* gone at once, back within a second and a half */
            if (to == 1.f && hs.more > .98f) hs.more = 1.f;
            eases += MX_POWER && hs.more < .7f;
        }
        if (ey.power.fn) ey.power.x = hs_powers(HS_POWER[MX_POWER % 6]);
        if (speed < 2.f && (launch != OV_IDLE || stops.on)) { on = 0; continue; }
        if (speed < 2.f) { on = 0; usleep(ey.power.x == 1.f ? 60000 : 0); continue; }
        if (stick > 0.f && !(o[2].ret[0] & 0xff)) { down = stick; when = now; }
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
        if (extra && MX_BRAKES && launch == OV_IDLE && ahead > .8f * speed) { /* you brake: more of it */
            float more = ov_brake(MX_BRAKES, pedal, speed);
            if (more > slows) slows = more;
        }
        if (slows > 0.f && ahead > 1.f) { /* against the way it goes, not against its nose: that took the speed ahead and left the one to the side, so a small slide
                                            * became a big one (x3 at 150 km/h is 180 m/s2; the console, v2.0.115: "hard to steer") */
            float go = gw_len(side, ahead);
            across = -slows * side / go; slows *= ahead / go;
        }
        if (extra && g_back && launch == OV_IDLE && -ahead > .8f * speed) { /* you reverse: more of it */
            float more = hs_back(g_back, back, -ahead);
            if (more > 0.f) slows = more;
        }
        if (hs.kind == 1) down = hs_down(HS_GRIP[(road ? MX_GRIP : MX_DIRT) & 3], speed) + stick;
        push = hs_assist(g_launch, g_corner, side, ahead);
        if (tail) {
            float is = ahead > .5f ? hs_deg(side < 0.f ? -side : side, ahead) : 0.f;
            wheel = o[12].ret[0] & 0xff ? o[12].out[0][0] : 0.f;
            shove = hs_tail(g_tail, side, ahead, turn) * hs_yours(&way, wheel, turn, is, speed);
            if (shove != 0.f) push = 0.f; /* one push at a time: both together were too much for the steering */
            if (is > 10.f && speed > 8.f && !sliding) { sliding = 1; slid = now; }
            if (sliding && is > worst) worst = is;
            if (sliding && is < 5.f) { sliding = 0; slides++; slides_s += now - slid; }
        }
        if (g_wet) push *= 1.f + .5f * rain;
        if (hs.kind == 2) push *= .5f;
        when = now;
    }
    if (learns) lc_end();
    hs.left = hs.more = 1.f;
    if (held && hs.stop == 1) {
        memset(o, 0, sizeof *o);
        o[0].fn = HS_SETINT; o[0].a[0] = hs.car.a; o[0].a[1] = hs.car.b; o[0].a[2] = HS_NITRO;
        own_ask(o, 1);
    }
    if (sent >= 0 && hs.stop == 1) { /* all its gears again */
        memset(o, 0, sizeof *o);
        o[0].fn = HS_GEARS; o[0].a[0] = hs.car.a; o[0].a[1] = hs.car.b; o[0].a[2] = (uint32_t)-1; o[0].a[3] = (uint32_t)low;
        for (int i = 0; i < 5 && own_ask(o, 1); i++) usleep(20000);
    }
    if (cut && hs.stop == 1 && !ey.power.fn) { /* the engine as built */
        float x = 1.f;
        memset(o, 0, sizeof *o);
        o[0].fn = hs.power; o[0].a[0] = hs.car.a; o[0].a[1] = hs.car.b; memcpy(&o[0].a[2], &x, 4);
        for (int i = 0; i < 5 && own_ask(o, 1); i++) usleep(20000);
    }
    return NULL;
}
/* keep: the own driver has the car next, with the same power */
static void hs_stop(int keep) {
    if (hs.runs) { hs.stop = 1; pthread_join(hs.th, NULL); hs.runs = 0; }
    if (ov_pad) { ov_pad = 0; if (!ad.pad) ad_pad(0); }
    if (keep || !ey.power.fn || ey.runs) return;
    ey.power.x = 1.f; /* as built, once */
    for (int i = 0; i < 5 && ey_only(NULL, 0); i++) usleep(20000);
    ey.power.fn = 0;
}
/* a race with a course on the map: it is learned while it is driven (own/learn.cpp) */
static int hs_race(void) {
    uint64_t m = 0, s = 0;
    int32_t n = 0;
    uint8_t kind = 0;
    if (rd(sc.pid, sc.base + RC_ROUTES, &m, 8) || !m || rd(sc.pid, m + 0x30, &s, 8) || !s) return 0;
    s += RC_SLOT;
    return !rd(sc.pid, s + 0x10, &n, 4) && n >= 3 && n <= RC_MOST && !rd(sc.pid, s + RC_KIND, &kind, 1) && kind == 3;
}
static void hs_start(unsigned long now) { /* helps_tick: the player drives hp.car */
    pthread_attr_t at;
    float x = HS_POWER[MX_POWER % 6];
    int same = ey.power.fn && ey.power.car[0] == hp.car.a && ey.power.car[1] == hp.car.b;
    if (!same && ey.power.fn) hs_stop(0);
    if (same) ey.power.x = hs.runs ? hs_powers(x) : x;
    if (same && x == 1.f && !ey.runs) hs_stop(0);
    if (ey.runs && ((x == 1.f) || same)) return;
    if (hs.runs && (hs.car.a != hp.car.a || hs.car.b != hp.car.b)) hs_stop(1);
    if (x == 1.f && !(hs_course && hp.kind == 1) && !(hs.jason && hp.kind == 1) && !((g_launch || g_corner || g_bend || g_tc || g_sc || MX_BRAKES || MX_GRIP || MX_DIRT || g_lc || g_times || g_back || g_tail || g_gear || g_stick) && hp.fn[HF_PUSH] && (hp.kind == 1 || (hp.kind == 2 && g_bikes)))) { if (hs.runs) hs_stop(0); return; }
    if (ey.pid == sc.pid && ey.in < 0) return;
    if (!ey.runs && !hs.runs) {
        if ((long)(now - hp.wait) < 0) return;
        if (ey_open()) { hp.wait = now + 20000ul; return; }
    }
    if (x != 1.f && !same && sc_is(NR_POWER, 0x123, 0xad41e5e73182066bull)) {
        ey.power.car[0] = hp.car.a; ey.power.car[1] = hp.car.b; ey.power.x = x; __sync_synchronize(); ey.power.fn = NR_POWER;
        logmsg("OK", "driving helps: engine power x%.2f", (double)x);
    } else if (!ey.power.fn) ey.power.x = 1.f;
    if (hs.runs && g_lc && !ov_pad) { int had = ad.pad; ov_pad = 1; ad_pad(1); ad.pad = had; } /* the triggers */
    if (hs.runs || ey.runs) return;
    int jason = hs.jason, races = hs.races, leon = hs.leon, sticks = hs.sticks;
    memset(&hs, 0, sizeof hs);
    hs.races = races; hs.leon = leon; hs.sticks = sticks;
    ey.t.car[0] = hp.car.a; ey.t.car[1] = hp.car.b; /* whose place own_me reads */
    hs.kind = hp.kind; hs.car = hp.car; hs.me = hp.me; hs.jason = jason; hs.hit = hp.fn[HF_HIT]; hs.rain = hp.fn[HF_RAIN]; hs.push = hp.fn[HF_PUSH]; hs.shove = hp.fn[HF_SHOVE]; hs.rpm = hp.fn[HF_RPM]; hs.left = hs.more = 1.f;
    if (sc_is(NR_POWER, 0x123, 0xad41e5e73182066bull)) hs.power = NR_POWER;
    hs.gears = hs.rpm && sc_is(HS_GEARS, 0x10d, HS_GEARS_ID);
    if (g_gear && !hs.gears) logmsg("WARN", "gearbox: the game's function for it was not found: no sport");
    uint64_t obj = ln_obj(hp.car);
    if (!obj || rd(sc.pid, obj + 0x9c, &hs.id, 4)) hs.id = 0;
    hs.mine = ad.mode == AD_OFF || ad.hands;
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

/* per cent more top speed (MODIFY_VEHICLE_TOP_SPEED). In a race racers.h tells it, and gives it back; then it is told anew */
static void hp_top(float want) {
    if (rp.pid == sc.pid && rp.plus > 0.f) { hp.top = 0.f; return; }
    if (hp.top > 0.f && (want <= 0.f || hp.topcar.a != hp.car.a || hp.topcar.b != hp.car.b)) {
        if (ln_obj(hp.topcar) && sc_ent(NR_TOP, hp.topcar, sc_f(0.f), NULL)) return;
        hp.top = 0.f;
    }
    if (want <= 0.f || want == hp.top || !hp.kind) return;
    if (!hp.topin) hp.topin = sc_is(NR_TOP, 0xe4, 0x8b353295ca526c73ull) ? 1 : -1;
    if (hp.topin < 0 || sc_ent(NR_TOP, hp.car, sc_f(want), NULL)) return;
    hp.top = want; hp.topcar = hp.car;
    logmsg("OK", "driving helps: %.0f%% more top speed", (double)want);
}
/* a notification when a setting of the car is another one, wherever it was changed (the user, 2026-12-30). A slider that goes past a few says one: half a second
 * after the last */
static const char *const HP_SAY[HP_N][2] = { { "Steady start", "Off|Light|Strong" }, { "Steady in corners", "Off|Light|Strong" }, { "Motorcycles too", "Off|On" }, { "More help in rain", "Off|On" },
    { "Acceleration", "Stock|x1.25|x1.5|x2|x3|Max" }, { "Strength", "Stock|Max" }, { "Tyres never burst", "Off|On" }, { "Seat belt", "Off|On" }, { "Indicators", "Off|On" },
    { "Brake for bends", "Off|Light|Strong" }, { "Traction control", "Off|Normal|Sport" }, { "Stability control", "Off|Normal|Sport" }, { "Brakes", "Stock|x1.25|x1.5|x2|x2.5|Max" },
    { "Launch control", "Off|On" }, { "Launch revs", "45%|60%|75%|90%" }, { "Driving times", "Off|On" }, { "Faster reversing", "Off|60 km/h|90 km/h" }, { "Catch slides", "Off|Light|Strong" },
    { "Gearbox", "Stock|Sport" }, { "Asphalt handling", "Stock|x1.5|x2|Max" }, { "Speed", "Stock|+10%|+20%|+30%|Max" }, { "Max Performance", "Off|On" }, { "Off-road handling", "Stock|x1.5|x2|Max" },
    { "Steering lock", "Stock|x0.75|x1.25|x1.5" }, { "Slide grip", "Stock|x1.25|x1.5|x2" }, { "Stick to ground", "Off|Light|Strong" } };
static char hp_said[200]; /* the last one, for the tests */
static void hp_news(void) {
    static uint32_t told[HP_N], last[HP_N];
    static int begun; static double moved;
    double now = own_now();
    char s[200] = ""; size_t n = 0; int many = 0;
    for (int i = 0; i < HP_N; i++) {
        uint32_t v = *HP_CFG[i].v;
        if (!begun) told[i] = last[i] = v;
        if (last[i] != v) { last[i] = v; moved = now; }
    }
    begun = 1;
    if (now - moved < .5) return;
    for (int i = 0; i < HP_N; i++) {
        const char *p = HP_SAY[i][1];
        if (told[i] == last[i]) continue;
        told[i] = last[i];
        for (uint32_t k = 0; k < last[i] && p; k++) if ((p = strchr(p, '|'))) p++;
        if (!p) continue;
        if (many++ < 4 && n < sizeof s - 48) n += (size_t)snprintf(s + n, sizeof s - n, "%s%s %.*s", n ? ", " : "", HP_SAY[i][0], (int)strcspn(p, "|"), p);
    }
    if (!many) return;
    if (many > 4) snprintf(s + n, sizeof s - n, " and %d more", many - 4);
    snprintf(hp_said, sizeof hp_said, "%s", s);
    logmsg("OK", "driving helps: %s", s);
    notify_raw("VIREE VI | %s", s);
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
    if (hp.pid != pid) { if (hs.runs) { hs.stop = 2; pthread_join(hs.th, NULL); hs.runs = 0; } ov_pad = 0; ey.power.fn = 0; memset(&hp, 0, sizeof hp); hp.pid = pid; hp.next = now + 30000ul; hp.wait = now; }
    hs.mine = ad.mode == AD_OFF || ad.hands;
    hs.leon = ad.type == AD_LEON && g_le_nitro;
    hs.jason = sc.pid != pid || (ad.type != AD_PARTNER && !hs.leon) || ad.own == 2 || ad.hands || ad.backing || ad.slow ? 0 : ad.mode == AD_WAY ? 1 : ad.mode == AD_RACE ? 2 : 0;
    hs.races = ad.mode == AD_RACE && RP_GAMES(ad.rp);
    hs.sticks = sc.pid == pid && ad.mode != AD_OFF && !ad.hands && ad.own != 2 && !ad.backing && !ad.slow;
    hp_news();
    g_own_grip = HS_GRIP[hs.races && MX_GRIP < 2 ? 2 : MX_GRIP & 3]; g_own_dirt = HS_GRIP[hs.races && MX_DIRT < 2 ? 2 : MX_DIRT & 3]; g_own_stops = MX_BRAKES < 6 ? OV_STRENGTH[MX_BRAKES] : 1.f; g_own_stick = hs.races ? 0 : g_stick; /* Race AI in a race: as it was when it won (v2.0.128), nothing of this on the car */ g_own_push = hp.pid == pid ? hp.fn[HF_PUSH] : 0;
    if (sc.pid == pid && ad.mode != AD_OFF && ad.own == 2) {
        if (g_ind || hp.ind) { if (tf_open()) hp_blink(g_ind ? g_own_turn : 0); }
    } else if (hp.ind) { if (sc.pid == pid && ad.car.a && ln_obj(ad.car)) hp_blink(0); else hp.ind = 0; }
    if ((long)(now - hp.next) < 0 || hp.in < 0) return;
    hs_course = sc.pid == pid && hs_race();
    if (!g_speedo && !g_belt && !MX_STRONG && !MX_TYRES && !MX_GRIP && !MX_DIRT && !MX_TOP && hp.top <= 0.f && !g_launch && !g_corner && !g_bend && !g_tc && !g_sc && !MX_BRAKES && !g_lc && !g_times && !g_back && !g_tail && !g_gear && !g_stick && !MX_POWER && !hs.jason && !hs_course && !hp.belt && !hp.strong && !hp.tyres && !hs.runs && !ey.power.fn) return;
    hp.next = now + 1000ul;
    if (sc_open(pid, base) || hp_open() < 0) return;
    if ((c = sc_car(&me, &car)) < 0) { hp.next = now + 3000ul; return; } /* paused, or loading */
    if (c) g_sp_sits = 0;
    if (c) { hs_stop(0); hp_top(0.f); hp.car.a = hp.car.b = 0; hp.strong = hp.tyres = 0; return; } /* on foot: a car that was left keeps what it has */
    if ((c = sc_drives(me, car)) != 1) { if (!c) { hs_stop(0); g_sp_sits = 0; } return; }
    if (!g_sp_sits || g_sp_car.a != car.a || g_sp_car.b != car.b) { g_sp_sits = 0; g_sp_car = car; g_sp_at = 0; g_sp_sits = 1; }
    fresh = me.a != hp.me.a || me.b != hp.me.b || car.a != hp.car.a || car.b != hp.car.b;
    if (fresh) { hp.me = me; hp.car = car; hp.strong = hp.tyres = 0; hp.kind = -1; }
    if (hp.kind < 0) hp.kind = hp_kind();
    if (hp.kind >= 0) hs_start(now);
    if (hp.kind >= 0) hp_top(10.f * (float)MX_TOP);
    if (hp.belt && !g_belt) hp_belt(0);
    if (hp.strong && !MX_STRONG) hp_strong(0);
    if (hp.tyres && !MX_TYRES) hp_tyres(0);
    if (!fresh && (long)(now - hp.again) < 0 && hp.belt >= (int)g_belt && hp.strong >= (int)MX_STRONG && hp.tyres >= (int)MX_TYRES) return;
    hp.again = now + 3000ul;
    if ((g_belt && hp_belt(1)) || (MX_STRONG && hp_strong(1)) || (MX_TYRES && hp_tyres(1))) { hp.again = now; hp.next = now + 3000ul; return; }
    if (fresh && hp.told++ < 5) logmsg("OK", "driving helps: on this vehicle: belt %u, sturdy %u, tyres %u, steadying %u/%u, braking for bends %u, power %u, traction %u, stability %u, brakes %u, launch control %u; it is %s", g_belt, MX_STRONG, MX_TYRES, g_launch, g_corner, g_bend, MX_POWER, g_tc, g_sc, MX_BRAKES, g_lc,
                                       hp.kind == 1 ? "a car" : hp.kind == 2 ? "a motorcycle" : "something else");
}
static void helps_gone(void) { /* the game was closed: its thread went on asking the game that was gone, 20 times a second, until the next one was attached (v2.0.99's log) */
    if (hs.runs) { hs.stop = 2; pthread_join(hs.th, NULL); hs.runs = 0; }
    ov_pad = 0;
    ey.power.fn = 0; ey.power.x = 1.f;
}
static void helps_off(uint32_t pid) { /* this ELF ends */
    hs_stop(0);
    if (hp.pid != pid || sc.pid != pid || hp.in <= 0) return;
    if (hp.belt) hp_belt(0);
    hp_top(0.f);
    if (hp.car.a && ln_obj(hp.car)) { if (hp.strong) hp_strong(0); if (hp.tyres) hp_tyres(0); }
}
