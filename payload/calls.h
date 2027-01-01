/* Vehicle Armour and Auto Drive (newer game update), after Kerosene by ACDevkit (MIT): asks the game's own script
 * functions through asm/calls.s. Nothing goes into the game before the first button is pressed on the web page. */
#include "calls_code.h"

enum { SC_ME = 0x06b98eb0, SC_VEH = 0x06a10cc0, SC_SEAT = 0x06cb8560, SC_POS = 0x06a7eb20, SC_SPEED = 0x06a7da40,
       SC_FIT = 0x06caf590, SC_REMOVE = 0x06cbc280, SC_PART = 0x06cd3cc0, SC_TANK = 0x06cc29d0, SC_FIRES = 0x06cc0580,
       SC_WANDER = 0x06c4edc0, SC_COORD = 0x06c50a50, SC_DSPEED = 0x06c501f0, SC_DSTYLE = 0x06c515f0, SC_ABILITY = 0x06b5bbd0,
       SC_AGGR = 0x06b6fd80, SC_WAY = 0x06c2fe30, SC_WAYPOS = 0x06c31530, SC_CLEAR = 0x06c38560, SC_TEMP = 0x06c4c7c0,
       SC_AUTO = 0x06c5a1d0, SC_VCLEAR = 0x06c4fd40, SC_RACE = 0x06cdce60, SC_RACEMOD = 0x06b6fe70,
       SC_PARTS = 0 };
#define SC_CATALOGUE 0x0cb80940u /* list of vehicle parts: +0x14 count, +0x18 their places as u32 from SC_DATA */
#define SC_DATA 0x0e59a1c0u
#ifndef SC_WAIT
#define SC_WAIT 400              /* ms for one answer: scripts stand still while the game is paused */
#endif

struct ent { uint64_t a, b; };
static struct { uint32_t pid; uint64_t base; int in, lost; } sc; /* in: 1, -1 = not possible in this game */

static uint64_t sc_f(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static void ey_out(uint32_t pid, uint64_t base), ey_stop(void); /* eyes.h */
static uint16_t sc_state(void) { uint16_t s = 0xffff; rd(sc.pid, sc.base + SC_CTL, &s, 2); return s; }

/* The buttons that are kept from the game: the phone's menu (0) and the hotels (1) each say theirs, from a thread each */
static uint32_t pb_part[2];
static pthread_mutex_t pb_lock = PTHREAD_MUTEX_INITIALIZER;
static void pb_none(void) { pthread_mutex_lock(&pb_lock); pb_part[0] = pb_part[1] = 0; pthread_mutex_unlock(&pb_lock); }
static void pb_set(int who, uint32_t m) {
    pthread_mutex_lock(&pb_lock);
    pb_part[who] = m;
    m = pb_part[0] | pb_part[1];
    wr(sc.pid, sc.base + SC_PADBLK, &m, 4);
    pthread_mutex_unlock(&pb_lock);
}
static int sc_open(uint32_t pid, uint64_t base) {
    if (sc.pid != pid) { memset(&sc, 0, sizeof sc); sc.pid = pid; sc.base = base; pb_none(); }
    if (sc.in) return sc.in > 0 ? 0 : -1;
    uint8_t cur[sizeof SC_CODE], b[48];
    ey_out(pid, base); /* left there by an ELF that ended */
    int had = lx_hooks(pid, base, SC_HOOKS, 1) == 1;
    sc.in = -1;
    if (!had) {
        int bad = rd(pid, base + SC_CAVE, cur, sizeof cur) || (memcmp(cur, SC_CODE, sizeof cur) && !all_byte(cur, sizeof cur, 0) && !all_byte(cur, sizeof cur, 0xcc));
        if (!bad && memcmp(cur, SC_CODE, sizeof cur))
            bad = rd(pid, base + SC_CTL, b, 16) || !all_byte(b, 16, 0) || rd(pid, base + SC_TAIL, b, 16) || !all_byte(b, 16, 0) ||
                  rd(pid, base + SC_ARGS, b, 48) || !all_byte(b, 48, 0) || rd(pid, base + SC_PADBLK, b, 4) || !all_byte(b, 4, 0);
        if (bad) { logmsg("WARN", "script calls: the place is used by another mod: left alone"); return -1; }
    }
    else { uint32_t none = 0; wr(pid, base + SC_PADBLK, &none, 4); } /* what an ELF that is gone kept from the game */
    sc.in = lx_put(pid, base, "script calls", SC_CAVE, SC_CODE, sizeof SC_CODE, 0, NULL, 0, SC_HOOKS, 1);
    return sc.in > 0 ? 0 : -1;
}

/* One call. 0 = done, the answer in r; -1 = no answer. a = 10 argument words: +00 .. +28, then +30 +38 +40 +48 (32 bits) */
static int sc_call(uint32_t fn, const uint64_t a[10], uint64_t r[2]) {
    uint32_t t[4] = { (uint32_t)a[6], (uint32_t)a[7], (uint32_t)a[8], (uint32_t)a[9] };
    uint16_t s = sc_state();
    if (s == 2 || s == 0xffff) { sc.lost++; return -1; } /* the one before still runs */
    s = 1;
    if (wr(sc.pid, sc.base + SC_ARGS, a, 48) || wr(sc.pid, sc.base + SC_TAIL, t, 16) || wr(sc.pid, sc.base + SC_CTL + 4, &fn, 4) ||
        wr(sc.pid, sc.base + SC_CTL, &s, 2)) return -1;
    for (int i = 0; i < SC_WAIT && (s = sc_state()) != 3; i++) usleep(1000);
    if (s == 1) { /* nobody took it: taken back */
        s = 0;
        wr(sc.pid, sc.base + SC_CTL, &s, 2);
        usleep(2000);
        s = sc_state();
        if (s == 2) usleep(20000);
        s = sc_state();
    }
    if (s != 3) { sc.lost++; return -1; }
    sc.lost = 0;
    s = 0;
    wr(sc.pid, sc.base + SC_CTL, &s, 2);
    return r ? rd(sc.pid, sc.base + SC_ARGS, r, 16) : 0;
}
static int sc_ent(uint32_t fn, struct ent e, uint64_t arg, uint64_t r[2]) { return sc_call(fn, (uint64_t[10]){ e.a, e.b, arg }, r); }

/* The player and the vehicle they are in. 0 = in one */
static int sc_car(struct ent *me, struct ent *car) {
    uint64_t r[2];
    if (sc_call(SC_ME, (uint64_t[10]){ 0 }, r)) return -1;
    if (!r[0]) return 1;
    me->a = r[0]; me->b = r[1];
    if (sc_ent(SC_VEH, *me, 0, r)) return -1;
    car->a = r[0]; car->b = r[1];
    return !r[0];
}
static int sc_drives(struct ent me, struct ent car) {
    uint64_t r[2];
    if (sc_ent(SC_SEAT, car, 0xffffffffu, r)) return -1;
    return r[0] == me.a && r[1] == me.b;
}

/* ---- Vehicle Armour ---- */
static const struct { uint32_t slot, item; const char *name; } VA[3] = {
    { 0xBF7DCC43u, 0xB8F23806u, "bulletproof glass" }, { 0xC496B855u, 0x814A5969u, "tyre armour" }, { 0x76694229u, 0x06F8B9A9u, "body armour" } };
static char g_va_say[96] = "", g_ad_say[96] = "";   /* for the web page */
static volatile int g_va_ask;                       /* web page: 1 = on, 2 = off */

/* the part's record in the game's list, 0 = not there */
static uint64_t va_part(uint32_t item) {
    uint64_t list = 0, data = 0, arr = 0;
    uint32_t n = 0, id;
    uint32_t at[512];
    uint8_t sorted[2] = { 0, 0 };
    if (rd(sc.pid, sc.base + SC_CATALOGUE, &list, 8) || !list || rd(sc.pid, sc.base + SC_DATA, &data, 8) ||
        rd(sc.pid, list + 0x14, &n, 4) || !n || n > 65536 || rd(sc.pid, list + 0x18, &arr, 8) || !arr || rd(sc.pid, list + 0x20, sorted, 2)) return 0;
    if (sorted[0] == 1 && sorted[1] == 1) { /* the way the game itself looks */
        for (uint32_t lo = 0, hi = n; lo < hi;) {
            uint32_t m = (lo + hi) / 2;
            if (rd(sc.pid, arr + m * 4ull, at, 4) || !at[0] || rd(sc.pid, data + at[0] + 0x1c, &id, 4)) return 0;
            if (id == item) return data + at[0];
            if (item < id) hi = m; else lo = m + 1;
        }
        return 0;
    }
    for (uint32_t i = 0; i < n; i += 512) {
        uint32_t k = n - i < 512 ? n - i : 512;
        if (rd(sc.pid, arr + i * 4ull, at, k * 4)) return 0;
        for (uint32_t j = 0; j < k; j++) if (at[j] && !rd(sc.pid, data + at[j] + 0x1c, &id, 4) && id == item) return data + at[j];
    }
    return 0;
}

static void va_do(uint32_t pid, uint64_t base, int on) {
    struct ent me, car;
    uint64_t r[2];
    int ok = 0, seen = 0, c;
    const char *why = NULL;
    if (sc_open(pid, base)) why = "another mod is in the way";
    else if ((c = sc_car(&me, &car))) why = c < 0 ? "the game is paused" : "get in a vehicle first";
    else if (sc_ent(SC_PARTS, car, 0, r)) why = "the game is paused";
    else if (!r[0]) why = "this vehicle has no parts";
    for (int i = 0; !why && i < 3; i++) {
        if (!on) { /* the glass stays, as in Kerosene */
            if (i && sc_ent(SC_REMOVE, car, VA[i].item, NULL)) why = "not all of it, press again";
            else ok++;
            continue;
        }
        uint64_t p = va_part(VA[i].item);
        uint8_t own = 1, yes = 1;
        if (!p || rd(pid, p + 0x19, &own, 1)) { logmsg("WARN", "armour: %s is not in the game's part list", VA[i].name); continue; }
        /* 1 = the function takes it. Set for this one call only */
        if (own != 1 && wr(pid, p + 0x19, &yes, 1)) continue;
        int bad = sc_ent(SC_FIT, car, VA[i].item, NULL);
        if (own != 1) wr(pid, p + 0x19, &own, 1);
        if (bad) { why = "not all of it, press again"; break; }
        ok++;
        r[0] = 0;
        int is = !sc_ent(SC_PART, car, VA[i].slot, r) && (uint32_t)r[0] == VA[i].item;
        seen += is;
        logmsg(is ? "OK" : "INFO", "armour: %s %s (slot 0x%x%s)", VA[i].name, is ? "is on" : "asked for, the slot does not show it", (uint32_t)r[0], own == 1 ? "" : ", not a shop part for the game");
    }
    if (!why && ok && (sc_ent(SC_TANK, car, on, NULL) || sc_ent(SC_FIRES, car, on, NULL))) why = "not all of it, press again";
    if (why) snprintf(g_va_say, sizeof g_va_say, "%s", why);
    else if (!on) snprintf(g_va_say, sizeof g_va_say, "off");
    else snprintf(g_va_say, sizeof g_va_say, "on %d %d", seen, ok);
    logmsg(why || !ok ? "WARN" : "OK", "armour: %s: %s", on ? "on" : "off", g_va_say);
    notify_raw("VIREE VI | Vehicle armour%s%s", why ? ": " : on && ok ? " fitted" : on ? ": the parts are not in this game" : " removed", why ? why : "");
}

/* ---- Auto Drive ----
 * The types' bits, as GTA V has them: 1 stop for cars ahead, 2 for people, 4 swerve round cars, 8 round standing cars,
 * 128 stop at red lights, 256 leave the road to get round, 512 use the oncoming lane, 2097152 closed roads too.
 * Without bit 1 the driver only swerves and never brakes: it hit every car (the user, v2.0.38). With it, Kerosene's
 * aggressive queued at red lights (v2.0.37). So all brake for cars and people, only calm for the lights themselves. But aggressive is
 * Kerosene's own again, to the bit (v0.14.0: 1074528293 | 256 | 512 | 2097152, aggression 1.0, at most the 200 km/h of its
 * menu, 40 for the last 80 m), as the user asked for: no bit 2, the oncoming lane and dirt tracks at all times. Nothing of
 * ours on top of its driving: no racing setup, no slowing for bends, no way round a queue. */
#define AD_BRAKE 1u
/* The game's own driver (read on the console, v2.0.41) has 0x114083: 1, 2, 128, 16384 (the speed of the road, which is
 * how it gets through bends) and two bits GTA V does not have, 65536 and 1048576; 1 << 30 only while it sets off. */
 /* RydeMe's "hurry up" is 0x110003 (distrlct1/kerosene-convoy, a trace of the game's calls): without 128 and 16384. */
#define AD_JOIN 0x40000000u
#define AD_ROUND (786468u | 65536 | 1048576 | 2 | 8 | 16) /* 2: people too, always */
static const struct { const char *key, *name; uint32_t flags; float aggr; } AD[15] = {
    { "calm", "calm", 786603u, 0.f }, { "fast", "fast", AD_ROUND | AD_BRAKE, .5f },
    { "aggressive", "aggressive", 1074528293u | 256 | 512 | 2097152, 1.f }, { "offroad", "off-road", AD_ROUND | AD_BRAKE | 256 | 512 | 2097152 | 4194304, 1.f },
    { "driver", "hurry up", 0, 0.f }, /* what ln_look read: g_tx_flags, g_tx_kmh */
    /* the flags Jason and Lucia follow in a car of their own with (distrlct1/kerosene-convoy, a trace of TASK_VEHICLE_CHASE);
     * as driving bits: 1, 2, 8, 16, 32, 64, 256, 512, 2048, 4096, 65536, 262144. Nobody is followed */
    { "follow", "Follow", 0x51b7bu, 0.f },
    { "police", "police", 0, 0.f }, { "partner", "Partner Drive (Speed-up)", 0x44180014u, 0.f },
    { "max", "partner, 432 km/h", 0x44180014u, 0.f },
    { "own", "own driver", 0x44180014u, 0.f },
    { "racing", "AutoDrive 2.0", 0, 0.f }, /* AD_RACING */
    { "five", "AutoDrive V", 0, 0.f }, /* AD_FIVE */
    { "racer", "AutoDrive Race", 0, 0.f },
    { "leonida", "Leonida", 0x104083u, 0.f }, { "rival", "Race AI", 0x44180014u, 0.f } }; /* AD_RACER */ /* a key may not begin with another one: ad_type */ /* what pl_learn read while they were after the player: g_pl_flags, g_pl_kmh, g_pl_race */
#define AD_GPS 0x4000000u
/* Jason or Lucia at the wheel with the player in the back seat, read from the game by kazby (PartnerDrive, notes only, no
 * code): the same call as RydeMe's; as usual pace 2, 35 m/s; hurried pace 3, 80 m/s, sent right after the usual one */
#define AD_PARTNER 7
#define AD_RECKLESS 0x0018033cu /* flee.h: LPDFR's kReckless */
#define AD_PT_USUAL 0x04199003u
#define AD_PT_FLAGS 0x44180014u
#define AD_FOLLOW 5       /* not offered any more; in a race it follows the line on the map (race.h, rc_follow) */
#define AD_MAX 8          /* the same, asked for 120 m/s: not a speed the game itself asks for */
#define AD_MAX_KMH 432
#define AD_OWN 9          /* our own driver (eyes.h, own/): to the waypoint and in races. ad.type is AD_PARTNER then, for what the game's has to do */
#define AD_FIVE 11        /* AutoDrive V: the same, and in a race it learns the bends, attacks and defends (own/racecraft.h) */
#define AD_LEON 13       /* Leonida Menu's (leon.h; the user, 2026-12-30): the game's driver, to the waypoint and around, at a speed and with a style of the user's choice */
#define AD_RIVAL 14      /* Race AI on the road (the user, 2026-12-30: "kan vi ha den som autodrive"): Jason with ad.rival, so all that is done for him goes for it; racers.h, gr_on */
#define AD_RACER 12       /* AutoDrive Race (the user, 2026-12-30): AutoDrive V that drives nearer to what the car can do in a race */
#define AD_RACING 10      /* AutoDriveUnlocked's Speed 4: our own driver. Until it has the car the game's drives as the partner (the user's choice, v2.0.77; there it is the bold one with the racing setup) */
#define AD_AP(t) ((t) == 4 || (t) == AD_PARTNER || (t) == AD_MAX) /* the car's own autopilot task */
#define AD_TEST_KMH 60 /* AutoDriveUnlocked's kTestSpeed: until the steering test is done, once per console; in a race too */
#define AD_KERO_KMH 200 /* the most Kerosene's menu has */
#define AD_ROUND_KMH 36 /* the speed it was seen to go round at */
#define AD_CRASH 23.f
enum { AD_OFF, AD_WAY, AD_AROUND, AD_STOPPING, AD_FLEE, AD_RACE }; /* AD_FLEE: flee.h, AD_RACE: race.h */
static volatile int g_ad_ask;                       /* web page: 1 = to the waypoint, 2 = around, 3 = stop, 4 = new type or speed, 5 = learn from the game's driver (no button any more), 6 = read the police, both on and off, 7 = away from the police, 8 = the race */
static struct {
    uint32_t pid, type, flags; int mode, slow, straight, tries, backing, pad, clear, push; /* push: going round a queue; clear: the game still has to let the task go */
    struct ent me, car;
    float to[4], best, mark, last; /* last: the speed a look ago */
    int fourth; unsigned long grace; /* begun with R2 in the cinematic camera (cine.h): gas does not end it; grace: nor does anything until then */
    float hold, was[2], dir[2]; /* hold: the speed in a bend, m/s, 0 = none; was, dir: where the car was and went */
    unsigned long bend, next, since, still, moved, until, pushed, seen; int dumped, ap, apmoved, aplost, race; unsigned long aplast; float racewas; uint32_t pace; unsigned long apat, hit, brk;
    int rounded, blocked; uint32_t style; /* went round something at this stop; a car stood behind it; the task's style before ad_round */
    const char *why; /* what to say when it has stopped; NULL = you are there */
    int wants, own, test, gave; /* wants: AD_OWN, AD_RACING, AD_FIVE or AD_RACER, 0 = the game's driver only; own: 1 = it runs, 2 = it has the car; test: it needs a straight road; gave: it gave up on this trip */
    int cine; /* cine.h: in the cinematic camera, in place of the game's own */
    int hands, taken; /* Semi Auto Drive: 1 = the player drives and it waits, 2 = the game still has to let the task go; how often */
    int rp; /* 1 + who drives this race (RP), 0 = the type that is chosen for the road */
    int rival, rlost; /* the driving type Race AI is chosen; how often it did not hold on this drive */
    int leads; unsigned long leadto; /* so often because the game did not take his task; not handed over before leadto */
    int lead; unsigned long nolead; /* race.h, rc_lead: our own driver drives it off, 1 = now; not again before nolead */
    int near; /* hit: when it crashed, 0 = it drives again */
} ad;

static int ad_type(const char *s) { for (int i = 0; i < 15; i++) if (!strncmp(s, AD[i].key, strlen(AD[i].key))) return i; return -1; }
/* only these three can be chosen for the road (the user, 2026-12-30); the other rows are what the parts of the drive are built of. An old config.txt: the nearest */
static uint32_t ad_pick(int t) { return t == AD_LEON || t == AD_RIVAL ? (uint32_t)t : t == AD_PARTNER || t == 4 ? AD_PARTNER : AD_RACING; }
#define AD_FAST(t) ((t) == AD_RACING || (t) == AD_FIVE || (t) == AD_RACER)
/* who drives a race, chosen apart from the road's type: three (the user, 2026-12-30), and the rivals' own (the user, the same day). craft: own.h; plus: per cent more top speed and pull for the own car
 * (rubber.h's NR_TOP), RP_LINES = as Formula GTA (GPL-3), racers.h; "Hard" for the others is 10 */
#define RP_N 4
#define RP_LINES 255
#define RP_JASON 2 /* Partner Drive Race: Jason's driving with more car under him, see racers.h and helps.h */
#define RP_RACER 3 /* Race AI: the driving that the others in a race have, racers.h gr_* */
#define RP_GAMES(rp) ((rp) > RP_JASON) /* ad.rp: one of the game's own two */
static const struct { const char *name, *tag; uint8_t type, craft, plus; } RP[RP_N] = {
    { "AutoDrive Race", "Race", AD_RACER, 2, RP_LINES }, { "Aggressive", "Rough", AD_RACER, 4, RP_LINES }, { "Partner Drive Race", "Speed", AD_PARTNER, 0, 10 },
    { "Race AI", "Race AI", AD_PARTNER, 0, 10 } };
static uint32_t ad_chosen(void) { return ad.mode == AD_RACE && ad.rp ? RP[g_racer % RP_N].type : g_ad_type; }
static int rp_plus(float want); static void rp_look(unsigned long now); /* racers.h */
static const char *ad_key(uint32_t t) { return AD[t < 15 ? t : 0].key; }
static void ad_set(uint32_t t) { ad.wants = t == AD_OWN || AD_FAST(t) ? (int)t : 0; ad.type = ad.wants || t == AD_RIVAL ? AD_PARTNER : t; ad.rival = t == AD_RIVAL; ad.rlost = 0; }
static void ow_off(void) { ey_stop(); ad.own = ad.test = 0; }

/* asm/calls.s padr in and out of the game's import of scePadReadState; whoever is there (FGNG) stays behind it */
static int ov_pad; /* helps.h: launch control needs the triggers */
static int ph_holds(void); /* phone.h: it needs the buttons at all times */
static void ad_pad(int on) {
    uint64_t cur = 0, ours = sc.base + SC_PADR, own = 0;
    if (rd(sc.pid, sc.base + SC_PAD_SLOT, &cur, 8)) return;
    if (cur == ours && (ph_holds() || ov_pad)) { /* stays; what was pressed before means nothing */
        uint16_t none = 0;
        if (on && !ad.pad) wr(sc.pid, sc.base + SC_CTL + 2, &none, 2);
        ad.pad = on;
        return;
    }
    if (on && cur != ours && cur && !(cur >> 47)) {
        if (!wr(sc.pid, sc.base + SC_CTL + 8, &cur, 8) && !wr(sc.pid, sc.base + SC_PAD_SLOT, &ours, 8)) ad.pad = 1;
    } else if (on) ad.pad = cur == ours;
    else if (cur == ours && !rd(sc.pid, sc.base + SC_CTL + 8, &own, 8) && own) { wr(sc.pid, sc.base + SC_PAD_SLOT, &own, 8); ad.pad = 0; }
    if (on && !ad.pad) logmsg("WARN", "autodrive: the controller cannot be read: stop it on the web page");
}
static int ad_touched(int clear) {
    uint16_t v = 0;
    if (clear) return wr(sc.pid, sc.base + SC_CTL + 2, &v, 2);
    return ad.pad && !rd(sc.pid, sc.base + SC_CTL + 2, &v, 2) && (v & 1);
}
/* the same for a drive that R2 began in the cinematic camera. The game leaves that camera once its own drive is off, and the next R2 meant "faster", not "I drive"
 * (the console, v2.0.101 and v2.0.114: on for 9 and 2 s). The stick or L2 end it */
static int ad_taken(unsigned long now) {
    uint16_t v = 0, w;
    if (!ad.fourth) return ad_touched(0);
    if (!ad.pad || rd(sc.pid, sc.base + SC_CTL + 2, &v, 2)) return 0;
    if ((long)(ad.grace - now) <= 0 && (v & 0x102)) return 1;
    w = v & (uint16_t)~0x303;
    if (w != v) wr(sc.pid, sc.base + SC_CTL + 2, &w, 2);
    return 0;
}
double own_now(void); /* eyes.h */
/* Semi Auto Drive: the stick or a trigger does not end the drive. Looked at in every frame while the own driver has the car */
static volatile double se_at[3]; /* gas, brakes, stick: when last */
static void se_look(void) {
    uint16_t v = 0, w;
    double now = own_now();
    if (!g_semi || ad.cine || !ad.pad || rd(sc.pid, sc.base + SC_CTL + 2, &v, 2)) return;
    if (v & 2) se_at[2] = now;
    if ((v & 1) && (v & 0x200)) se_at[0] = now;
    if ((v & 1) && ((v & 0x100) || !(v & 0x202))) se_at[1] = now;
    w = v & (uint16_t)~(ad.own == 2 ? 0x303 : 3); /* else L2 and R2 are launch control's too */
    if (w != v) wr(sc.pid, sc.base + SC_CTL + 2, &w, 2);
}
int own_feet(void) {
    double now;
    if (!g_semi || ad.cine) return 0;
    se_look();
    now = own_now();
    return now - se_at[2] < .25 ? 3 : now - se_at[1] < .1 ? 2 : now - se_at[0] < .1 ? 1 : 0;
}
static double se_last(void) { return se_at[2] > se_at[0] ? se_at[2] > se_at[1] ? se_at[2] : se_at[1] : se_at[0] > se_at[1] ? se_at[0] : se_at[1]; }
static void ad_say(const char *lvl, const char *s) {
    snprintf(g_ad_say, sizeof g_ad_say, "%s", s);
    logmsg(lvl, "autodrive: %s", s);
    notify_raw("VIREE VI | Auto Drive: %s", s);
}
static float ad_speed(void) {
    float k = (float)(ad.type == AD_LEON ? g_le_kmh : ad.type ? AD_MAX_KMH : g_ad_kmh); /* no limit but calm's (the user, v2.0.69): the car, the bends and the traffic set the speed */
    if (ad.type == 2 && k > AD_KERO_KMH) k = AD_KERO_KMH;
    if (ad.test && k > AD_TEST_KMH) k = AD_TEST_KMH;
    k = (ad.slow && k > 40.f ? 40.f : k) / 3.6f;
    return ad.hold > 0.f && ad.hold < k ? ad.hold : k;
}
/* The game's driver takes its bends too fast at these speeds (the user, v2.0.40). Nothing tells us of a bend ahead, but
 * the driver starts to brake for one: from there, and while the car turns, it gets a lower speed until the road is straight */
static void ad_hold(struct ent me, float to, unsigned long now) {
    if (to < 8.f) to = 8.f;
    ad.bend = now;
    if (ad.push || to >= ad_speed() - .5f) return;
    ad.hold = to;
    sc_ent(SC_DSPEED, me, sc_f(to), NULL);
}
static void ad_bend(struct ent me, const float at[4], float v, unsigned long now) {
    float x = at[0] - ad.was[0], y = at[1] - ad.was[1], d = x * x + y * y, side = 0.f, to;
    if (!ad.type || ad.type == 2 || AD_AP(ad.type) || ad.own == 2 || (ad.type == AD_LEON && !g_le_style)) return; /* calm keeps to the traffic rules, "driver" to the game's own speed */
    if (d > 1.f && d < 2500.f) {
        __asm__("sqrtss %0, %0" : "+x"(d));
        x /= d; y /= d;
        if (ad.dir[0] * x + ad.dir[1] * y > 0.f) side = ad.dir[0] * y - ad.dir[1] * x; /* sine of the turn since the last look */
        ad.dir[0] = x; ad.dir[1] = y;
    }
    ad.was[0] = at[0]; ad.was[1] = at[1];
    side = (side < 0.f ? -side : side) / .4f; /* a look each .4 s */
    if (side * v > 4.f) { /* no more than 4 m/s2 sideways, by at most 30 % at a time */
        to = 4.f / side;
        ad_hold(me, to < v * .7f ? v * .7f : to, now);
    } else if (ad.hold > 0.f && now - ad.bend >= 1200ul) {
        ad.hold = 0.f;
        if (!ad.push) sc_ent(SC_DSPEED, me, sc_f(ad_speed()), NULL);
    }
}
/* Who drives now, for the log: our own driver also takes Jason's car off the grid. */
static int gr_on(void);
static const char *ad_who(void) { return ad.mode != AD_RACE && ad.own != 2 && gr_on() ? AD[AD_RIVAL].name : ad.mode == AD_RACE && ad.rp ? ad.own == 2 && RP_GAMES(ad.rp) ? "our own driver, for the game's" : RP[ad.rp - 1].name : ad.own == 2 ? AD[AD_OWN].name : AD[ad.type].name; }
/* A crash is a loss of speed no brakes give (the game's give up to 19 m/s2: the console, v2.0.44).
 */
static void ad_pace(struct ent me, float v, unsigned long now) {
    float was = ad.last, dt = (float)(now - ad.seen) / 1000.f;
    int first = !ad.seen;
    ad.last = v; ad.seen = now;
    if (first || ad.backing || dt <= 0.f || dt > 2.f) return;
    if (ad.type && ((was - v) / dt > AD_CRASH || (v < .5f && (was - v) / dt > 12.f))) ad.hit = now; /* or dead still between two looks */
    if (ad.type && ad.type != 5 && ad.type != 2 && (was - v) / dt > 6.f) ad.brk = now; /* braked hard: something is in the way */
    if ((was - v) / dt > AD_CRASH)
        logmsg("INFO", "autodrive: hit something: %.0f to %.0f km/h (%s, limit now %.0f)", (double)was * 3.6, (double)v * 3.6, ad_who(), (double)ad_speed() * 3.6);
    if (ad.own == 2) return; /* the game's driver has nothing to be told */
    if (ad.type && ad.type != 2 && !(ad.type == AD_LEON && !g_le_style) && !AD_AP(ad.type) && !(ad.type == AD_FOLLOW && ad.mode == AD_RACE) && (was - v) / dt > 3.f && (was - v) / dt <= AD_CRASH) ad_hold(me, v * .85f, now);
}

/* RydeMe's own driving (the game's 0x6c5a1d0, hash 0xB79C24D385DE0363, called as kerosene-convoy's trace has it): an
 * autopilot task in the car itself, type 0x1e2; pace 2 as usual, 3 after "hurry up"; +0x244 the pace it has, +0x248 the one
 * asked for. ad.ap: 0 not asked, 1 asked, 2 seen in the car, -1 it does not take the player's car: the cruise task instead */
#define AD_APTASK 0x1e2u
#define GR_TASK 0x1dfu /* the others' in a race */
#define AD_HURRY 3
static uint64_t ln_task(struct ent car, uint64_t *ai);
static void ln_dump(const char *who, uint64_t task, uint64_t ai);
static uint32_t ad_kind(uint64_t task, uint32_t pace[2]) {
    uint32_t k = 0;
    pace[0] = pace[1] = 0;
    if (!task || rd(sc.pid, task + 0xd0, &k, 4)) return 0;
    if ((k & 0x7ff) == AD_APTASK) rd(sc.pid, task + 0x244, pace, 8);
    return k & 0x7ff;
}
/* What the game gives a companion that follows in a car of its own (distrlct1/kerosene-convoy): the car "is racing" (a bit
 * in the vehicle, 0x20000), and from a crawl on only, as there. With it the driver's racing value, 0 to 1 (the ped block's
 * +0xb2c), in a race. Both as they were at the end. The rest of that call, TASK_VEHICLE_CHASE, needs somebody to
 * chase; its flags 0x51b7b are the type follow, which gets the car's bit only, as there.
 * ad.race: 1 = the car's bit, 2 = the driver's value */
static uint64_t ln_obj(struct ent e);
static void gw_look(struct ent me, struct ent car, unsigned long now); /* give_way.h */
static void gw_engine(struct ent car);
static void fp_flash(struct ent car, unsigned long now); /* trip.h */
static int gw_behind(struct ent car, uint32_t ms);
/* is the script function there: its code holds its id */
static int sc_is(uint32_t fn, uint32_t at, uint64_t id) { uint64_t v = 0; return !rd(sc.pid, sc.base + fn + at, &v, 8) && v == id; }
static uint64_t ln_block(uint64_t obj, uint32_t kind, uint32_t at, uint32_t add, uint32_t size);
static int nr_gone(void); static void nr_rank(int fresh); /* rubber.h */
static int rc_lead(const float at[4], float v, unsigned long now);
static int rc_moved(void), rc_near(const float at[4]), rc_tick(const float at[4], float v, unsigned long now), rc_go(const float at[4], unsigned long now); /* race.h */
static int ad_race(int want) {
    int bad = 0;
    if ((want ^ ad.race) & 2) {
        uint64_t p;
        if (want & 2) {
            ad.racewas = 0.f;
            if (!(p = ln_block(ln_obj(ad.me), 0x60000, 0x0dc0927c, 0x47, 0x478)) || rd(sc.pid, p + 0xb2c, &ad.racewas, 4) ||
                !(ad.racewas >= 0.f && ad.racewas <= 1.f)) ad.racewas = 0.f;
        }
        if (sc_ent(SC_RACEMOD, ad.me, sc_f(want & 2 ? 1.f : ad.racewas), NULL)) bad = 1;
        else {
            ad.race ^= 2;
            if (want & 2) logmsg("OK", "autodrive: the driver races (his own value %.2f)", (double)ad.racewas);
        }
    }
    if ((want ^ ad.race) & 1) { if (sc_ent(SC_RACE, ad.car, want & 1, NULL)) bad = 1; else ad.race ^= 1; }
    return bad;
}
static int ad_let_go(void) { /* the car's own task too: it would drive on with nobody in it */
    int bad = ad.ap > 0 && sc_ent(SC_VCLEAR, ad.car, 0, NULL);
    bad |= ad_race(0);
    bad |= rp_plus(0.f);
    return bad | (sc_ent(SC_CLEAR, ad.me, 0, NULL) != 0);
}
static int ad_task(void);
static int rc_ended(void); /* race.h */
static int gr_on(void), gr_ask(void), gr_goal(void); static void gr_new(void), gr_lost(uint32_t kind, const char *why), gr_held(float v); static int gr_back(uint32_t kind, float v, unsigned long now); /* racers.h */
static void ad_ap_look(float v, unsigned long now) {
    uint64_t ai;
    uint32_t p[2], k;
    if (ad.ap <= 0 || now - ad.apat < 1200ul) return;
    k = ad_kind(ln_task(ad.car, &ai), p);
    int game = gr_on(); /* the rivals' own driving is asked for */
    if (k == (game ? GR_TASK : AD_APTASK)) {
        ad.aplost = 0;
        if (game) gr_held(v);
        else if (ad.ap == 1 || p[0] != ad.pace) logmsg("OK", "autodrive: the game's own driving is in the car, pace %u of %u", p[0], p[1]);
        ad.ap = 2; ad.pace = p[0];
        if (v > 2.f) { ad.apmoved = 1; return; }
        if (ad.apmoved || now - ad.apat < (ad.mode == AD_RACE ? 3000ul : 6000ul)) return;
        if (game) { gr_lost(k, "stands still"); ad_task(); return; }
    } else if (game && gr_back(k, v, now)) return;
    else if (++ad.aplost < 3) return;
    else if (game && ad.mode != AD_RACE) { gr_lost(k, "does not hold"); ad_task(); return; }
    else if (game && !rc_ended()) { gr_lost(k, "does not hold"); if (v <= 5.f || ad.leads >= 8) { ad_task(); return; } }
    /* a race's first seconds: the game takes nothing for this car yet, and its cruise task brakes (the console, v2.0.115: 142 to 77 km/h). So our own
     * driver has it along the course for 5 s, and then he is asked once more */
    if (ad.mode == AD_RACE && k != AD_APTASK && v > 5.f && (ad.type == AD_PARTNER || ad.type == AD_FOLLOW) && !ad.wants && !ad.backing && ad.leads < 8 && !rc_ended()) {
        logmsg("INFO", "race: %s does not have the car yet (task 0x%x, %.0f km/h): our own driver has it for 5 s", ad_who(), k, (double)v * 3.6);
        ad.leads++; ad.lead = 1; ad.leadto = now + 5000ul; ad.gave = 0; ad.wants = AD_OWN; ad.still = 0; ad.push = 0; ad.ap = 0;
        return;
    }
    /* over the line at the end of a race: the game takes the car, and nobody drives it off again (the console, v2.0.123: from 110 to 0 km/h, 4 s before the
     * race was gone) */
    if (ad.mode == AD_RACE && k == 0x224 && rc_ended()) return;
    logmsg("WARN", "autodrive: the game's own driving does not hold (task 0x%x, %.0f km/h): the cruise task instead", k, (double)v * 3.6);
    if (k == AD_APTASK) sc_ent(SC_VCLEAR, ad.car, 0, NULL);
    ad.ap = -1; ad.aplast = now;
    ad_task();
}
static void ad_end(const char *lvl, const char *why) {
    ow_off();
    if (ad.mode != AD_OFF) ad.clear = ad_let_go(); /* paused: calls_tick asks again */
    ad_pad(0);
    ad.mode = AD_OFF; ad.cine = 0;
    ad_say(lvl, why);
}

static int le_go(void), le_other(void); static uint32_t le_style(void); static void le_asked(void); /* leon.h */
static int fl_redo(void); /* flee.h */
static int rc_follow(void); /* race.h: 1, 2 = the game's driver follows the course by himself */
static int ad_task(void) {
    if (ad.own == 2) return 0; /* nothing for the game's driver to do */
    if (ad.mode == AD_FLEE && fl_redo()) return 0;
    int far = ad.mode == AD_WAY || ad.mode == AD_FLEE || ad.mode == AD_RACE;
    int fw = ad.mode == AD_RACE ? rc_follow() : 0;
    uint32_t gone = ad.mode == AD_FLEE || (ad.mode == AD_RACE && !fw) ? AD_GPS : 0; /* away from the police, or to one point of the course after another: no route of the map */
    uint32_t t = ad.type == AD_FOLLOW && ad.mode == AD_RACE && fw != 2 ? AD_PARTNER : ad.type, f = t == AD_LEON ? le_style() : t == 4 ? g_tx_flags & ~AD_GPS : t == 6 ? g_pl_flags & ~AD_GPS : AD[t].flags & ~(t == 2 ? AD_GPS : AD_GPS | AD_JOIN);
    ad.hold = 0.f;
    if (ad.ap > 0 && (!AD_AP(t) || !far || ad.straight)) { sc_ent(SC_VCLEAR, ad.car, 0, NULL); ad.ap = 0; }
    /* at a race's start the game itself has the car for some seconds, and takes nothing (the console, v2.0.114): asked for again */
    if (ad.mode == AD_RACE && ad.ap < 0 && AD_AP(t) && ad.next - ad.aplast > 5000ul) ad.ap = 0;
    uint64_t v = sc_f(ad_speed());
    if (fw == 2) { /* the cruise task along the course, as better-driving (sephirods, MIT) drives along a mission's route; 4: round those that move, too */
        if (ad.ap > 0) sc_ent(SC_VCLEAR, ad.car, 0, NULL);
        ad.ap = 0; ad.push = 0; ad.flags = f = AD[AD_FOLLOW].flags | 4u | AD_GPS;
        int no = sc_call(SC_WANDER, (uint64_t[10]){ ad.me.a, ad.me.b, ad.car.a, ad.car.b, v, f, 1 }, NULL);
        no |= sc_ent(SC_DSTYLE, ad.me, f, NULL) | sc_ent(SC_DSPEED, ad.me, v, NULL);
        logmsg(no ? "WARN" : "OK", "autodrive: the cruise task, along the race's line, %.0f km/h%s", (double)ad_speed() * 3.6, no ? ": no answer" : "");
        return no;
    }
    if (AD_AP(t) && far && !ad.straight && ad.ap >= 0) {
        uint64_t q[2];
        memcpy(q, ad.to, 16);
        if (!ad.ap) { ad.apat = ad.next; ad.apmoved = ad.aplost = 0; ad.pace = 99; ad.ap = 1; }
        ad.push = 0; ad.flags = f;
        if (gr_on()) return gr_ask();
        int no = 0;
        if (t != 4) {
            uint32_t folk = AD_FAST(ad.wants) ? 2u | 16u : 0; /* type racing: neither stops for people nor goes round them */
            if (ad.mode == AD_RACE && RP_GAMES(ad.rp)) folk |= 4u; /* with it a car waits 9 s behind another before it goes round (ViceHook's docs/DRIVING.md, tried there in the game); without it goes past at once */
            f = AD_PT_FLAGS & ~gone & ~folk;
            if (ad.mode != AD_RACE || ad.ap != 2) no = sc_call(SC_AUTO, (uint64_t[10]){ ad.car.a, ad.car.b, 2, q[0], q[1], sc_f(ad.slow ? 40.f / 3.6f : 35.f), AD_PT_USUAL & ~gone & ~folk }, NULL);
        }
        no |= sc_call(SC_AUTO, (uint64_t[10]){ ad.car.a, ad.car.b, AD_HURRY, q[0], q[1], v, f }, NULL);
        logmsg(no ? "WARN" : "OK", "autodrive: asked for %s driving, pace %d, %.0f km/h%s", t == 4 ? "RydeMe's" : "the partner's", AD_HURRY, (double)ad_speed() * 3.6, no ? ": no answer" : "");
        return no;
    }
    if (t == AD_LEON && ad.mode == AD_WAY && !ad.straight) { int k = le_go(); if (k <= 0) return k; }
    if (t == AD_LEON) le_asked();
    int gps = ad.mode == AD_WAY && !ad.straight && t != 3, bad = 0;
    ad.push = 0;
    if (t < 4) bad |= sc_ent(SC_ABILITY, ad.me, sc_f(1.f), NULL); /* the game's own driver has neither */
    if (t < 4) bad |= sc_ent(SC_AGGR, ad.me, sc_f(AD[t].aggr), NULL);
    if (gps) f |= AD_GPS;
    if (gps || ad.mode == AD_AROUND)
        bad |= sc_call(SC_WANDER, (uint64_t[10]){ ad.me.a, ad.me.b, ad.car.a, ad.car.b, v, f, (uint64_t)gps }, NULL);
    else {
        uint64_t p[2];
        memcpy(p, ad.to, 16);
        bad |= sc_call(SC_COORD, (uint64_t[10]){ ad.me.a, ad.me.b, ad.car.a, ad.car.b, p[0], p[1], v, 1, 0, f }, NULL);
    }
    ad.flags = f;
    bad |= sc_ent(SC_DSTYLE, ad.me, f, NULL);
    bad |= sc_ent(SC_DSPEED, ad.me, v, NULL);
    logmsg(bad ? "WARN" : "OK", "autodrive: %s, %s, %.0f km/h%s", ad.mode == AD_AROUND ? "around" : gps ? "along the GPS route" : ad.mode == AD_FLEE ? "away from the police" : ad.mode == AD_RACE ? "along the course" : "straight to the waypoint",
           AD[t].name, (double)ad_speed() * 3.6, bad ? ": not every call was answered" : "");
    return bad ? -1 : 0;
}

static int ad_way(float p[4]) { /* 1 = there is a waypoint, 0 = none, -1 = no answer */
    uint64_t r[2];
    if (sc_call(SC_WAY, (uint64_t[10]){ 0 }, r)) return -1;
    if (!(uint32_t)r[0]) return 0;
    if (sc_call(SC_WAYPOS, (uint64_t[10]){ 0 }, r)) return -1;
    memcpy(p, r, 16);
    p[3] = 0;
    return __builtin_isfinite(p[0]) && __builtin_isfinite(p[1]) && __builtin_isfinite(p[2]);
}
static float ad_dist(const float a[4], const float b[4]) {
    float d = (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]);
    __asm__("sqrtss %0, %0" : "+x"(d));
    return d;
}
static void ad_target(const float to[4], const float at[4]) {
    memcpy(ad.to, to, 16);
    ad.slow = ad.straight = ad.tries = 0;
    ad.best = ad.mark = ad_dist(to, at);
    ad.moved = 0;
}

static int fl_open(void), fl_ask(void), fl_go(int then, const float at[4], unsigned long now), fl_tick(const float at[4], unsigned long now);
static uint32_t ad_as; /* a type for this start only; 0 = the one chosen */
static int ad_racer = 1; /* 0: the road's type in a race too (tests) */
static void ad_start(uint32_t pid, uint64_t base, int mode, unsigned long now) {
    uint32_t type = ad_as ? ad_as : g_ad_type;
    float to[4] = { 0 }, at[4];
    uint64_t r[2];
    int c;
    int then = ad.pid == pid && (ad.mode == AD_WAY || ad.mode == AD_AROUND) ? ad.mode : AD_OFF; /* after the police: on with that */
    if (mode == AD_FLEE && ad.pid == pid && ad.mode == AD_FLEE) return;
    if (mode <= AD_AROUND && type == 6 && !g_pl_flags) { ad_say("WARN", "read the police first"); return; }
    if (mode <= AD_AROUND && type == 4 && !g_tx_flags) { ad_say("WARN", "learn from a driver first"); return; }
    if (sc_open(pid, base)) { ad_say("WARN", "another mod is in the way"); return; }
    ow_off();
    if (ad.mode != AD_OFF) ad_let_go();
    int pad = ad.pad;
    memset(&ad, 0, sizeof ad);
    ad.pid = pid; ad_set(type); ad.pad = pad;
    if ((c = sc_car(&ad.me, &ad.car))) { ad_pad(0); ad_say("WARN", c < 0 ? "the game is paused" : "get in a car first"); return; }
    if ((c = sc_drives(ad.me, ad.car)) != 1) { ad_pad(0); ad_say("WARN", c < 0 ? "the game is paused" : "sit in the driver's seat first"); return; }
    if (sc_ent(SC_POS, ad.car, 0, r)) { ad_pad(0); ad_say("WARN", "the game is paused"); return; }
    memcpy(at, r, 16);
    if (mode == AD_WAY && rc_near(at)) mode = AD_RACE; /* in a race its course is the way */
    if (mode == AD_WAY && (c = ad_way(to)) != 1) { ad_pad(0); ad_say("WARN", c < 0 ? "the game is paused" : "put a waypoint on the map first"); return; }
    if (mode == AD_WAY && ad_dist(at, to) < 15.f) { ad_pad(0); ad_say("INFO", "you are already there"); return; }
    if (mode == AD_RACE) {
        if (ad_racer && !ad_as) { ad.rp = 1 + (int)(g_racer % RP_N); ad_set(RP[ad.rp - 1].type); logmsg("INFO", "race: driver: %s", RP[ad.rp - 1].name); }
        if (ad.type != AD_MAX && ad.type != AD_FOLLOW) ad.type = AD_PARTNER;
        ad.mode = AD_RACE;
        ad.since = ad.next = now;
        ad_pad(1);
        if ((c = rc_go(at, now))) { ad_end("WARN", c > 0 ? "no race with a course on the map" : "the game did not answer"); return; }
        ad_touched(1);
        ad_say("OK", "the race");
        return;
    }
    if (mode == AD_FLEE) {
        if (fl_open() < 0) { ad_pad(0); ad_say("WARN", "not in this version of the game"); return; }
        if ((c = fl_ask()) < 1) { ad_pad(0); ad_say(c ? "WARN" : "INFO", c ? "the game is paused" : "the police are not after you"); return; }
        ad.since = ad.next = now;
        ad_pad(1);
        if (fl_go(then, at, now)) { ad_end("WARN", "the game did not answer"); return; }
        ad_touched(1);
        return;
    }
    ad_target(to, at);
    ad.mode = mode;
    ad.since = ad.next = now;
    ad_pad(1);
    if (ad_task()) { ad_end("WARN", "the game did not answer"); return; }
    ad_touched(1);
    ad_say("OK", mode == AD_WAY ? "on the way" : "cruising");
}

/* round a queue: no braking for cars, the oncoming lane and the verge too, slowly */
static uint64_t ln_task(struct ent car, uint64_t *ai);
/* a car in the way and no crash: 1 and 4 make it wait there, about 9 s, before it goes round (0x000NULL/vicehook, docs/DRIVING.md:
 * without them it went round at once). People keep their own bit. 0 = nothing to take away, or no answer */
static int ad_round(unsigned long now) {
    uint64_t ai, t = ln_task(ad.car, &ai);
    uint32_t w = ad.flags;
    ad.rounded = 1;
    if (w == AD_RECKLESS) return 0; /* waits for nobody as it is */
    if (t && rd(sc.pid, t + 0x140, &w, 4)) w = ad.flags;
    if (!(w & 5) || sc_ent(SC_DSTYLE, ad.me, w & ~5u, NULL)) return 0;
    ad.push = 1; ad.pushed = now; ad.style = w;
    sc_ent(SC_DSPEED, ad.me, sc_f(AD_ROUND_KMH / 3.6f), NULL);
    logmsg("INFO", "autodrive: something in the way: round it (style 0x%08x to 0x%08x)", w, w & ~5u);
    return 1;
}
/* back up, but not into a car. 0 = one stands there */
static int ad_back(uint32_t ms, unsigned long now) {
    if (gw_behind(ad.car, ms)) {
        if (!ad.blocked) logmsg("INFO", "autodrive: a car close behind: does not back up");
        ad.blocked = 1;
        return 0;
    }
    ad.blocked = 0;
    if (ad.ap > 0) { sc_ent(SC_VCLEAR, ad.car, 0, NULL); ad.ap = 0; } /* else the car's own task drives on, or is taken for lost */
    sc_call(SC_TEMP, (uint64_t[10]){ ad.me.a, ad.me.b, ad.car.a, ad.car.b, 3, ms }, NULL); /* 3 = back up */
    ad.backing = 1;
    ad.until = now + ms;
    return 1;
}
static int ow_tick(const float at[4], unsigned long now); /* eyes.h */
/* the player takes the wheel: it lets go of everything, but the drive is not over */
static void se_take(void) {
    ow_off();
    ad.hands = 1 + (ad_let_go() != 0);
    ad.backing = ad.push = ad.slow = 0;
    snprintf(g_ad_say, sizeof g_ad_say, "you are driving: let go and it drives on");
    if (ad.taken++ < 20) logmsg("INFO", "semi auto drive: you have the car");
}
/* they drive. A second after they have let go it is Auto Drive's again, from where the car is */
static void se_wait(unsigned long now, int semi) {
    uint64_t r[2];
    float at[4], to[4];
    int c;
    if (ad.hands == 2) { if (ad_let_go()) return; ad.hands = 1; }
    if (sc_ent(SC_POS, ad.car, 0, r)) return;
    memcpy(at, r, 16);
    if (ad.mode == AD_WAY) {
        if ((c = ad_way(to)) < 0) return;
        if (c && ad_dist(to, ad.to) > 25.f) ad_target(to, at);
        if (ad_dist(at, ad.to) < 15.f || (!c && ad_dist(at, ad.to) < 80.f)) { ad_end("OK", "you are there"); return; }
        if (!c) { ad_end("OK", "off, the waypoint is gone"); return; }
    }
    if (semi && own_now() - se_last() < 1.) return;
    if (ad.mode == AD_RACE) {
        if ((c = rc_go(at, now)) < 0) return;
        if (c) { ad_end("OK", "the race is over"); return; }
    } else if (ad.mode == AD_WAY) ad_target(ad.to, at);
    ad.hands = 0;
    ad.still = ad.hit = 0; ad.tries = ad.near = ad.rounded = ad.blocked = 0; ad.ap = 0;
    if (ad.mode != AD_RACE) ad_task();
    snprintf(g_ad_say, sizeof g_ad_say, "%s", ad.mode == AD_RACE ? "the race" : ad.mode == AD_WAY ? "on the way" : "cruising");
    if (ad.taken <= 20) logmsg("INFO", "semi auto drive: it drives on");
}
static void ad_tick(unsigned long now) {
    struct ent me, car;
    uint64_t r[2];
    float at[4], to[4], v;
    int c;
    int semi = g_semi && !ad.cine && ad.pad && ad.mode != AD_STOPPING;
    if (now - ad.since < 1200ul && !ad.hands) { ad_touched(1); se_at[0] = se_at[1] = se_at[2] = -9.; } /* the finger that was there when it started */
    else if (semi) {
        se_look();
        if (!ad.hands && own_now() - (ad.own == 2 ? se_at[2] : se_last()) < .4) se_take();
    } else if (!ad.cine && ad_taken(now)) { ad_end("OK", "off, you are driving"); return; }
    if ((long)(now - ad.next) < 0) return;
    ad.next = now + 400ul;
    /* before any call: this end does not depend on an answer */
    if (ad.mode == AD_STOPPING && (long)(now - ad.until) >= 0) { ad_end("OK", ad.why ? ad.why : "you are there"); return; }
    if ((c = sc_car(&me, &car)) < 0) return; /* paused */
    if (c || memcmp(&me, &ad.me, 16) || memcmp(&car, &ad.car, 16)) { ad_end("OK", "off, you left the car"); return; }
    if ((c = sc_drives(me, car)) < 0) return;
    if (!c) { ad_end("OK", "off, you left the driver's seat"); return; }
    if (ad.hands) { if (g_way && ad.type) gw_look(me, car, now); se_wait(now, semi); return; }
    if (sc_ent(SC_SPEED, car, 0, r)) return;
    memcpy(&v, r, 4);
    if (ad.mode == AD_STOPPING) { if (v < 1.f) ad_end("OK", ad.why ? ad.why : "you are there"); return; }
    ad_race(ad.mode == AD_RACE ? 2 | (!ad.push && v >= (ad.race & 1 ? 4.f : 7.f)) : ad.type != 5 && !(ad.type == 6 && g_pl_race) ? 0 : !ad.push && v >= (ad.race & 1 ? 4.f : 7.f));
    ad_pace(me, v, now);
    if (ad.mode == AD_WAY || ad.mode == AD_FLEE || (ad.mode == AD_RACE && rc_moved())) ad_ap_look(v, now); /* on the grid the car stands */
    if (AD_AP(ad.type) && ad.own != 2 && !ad.dumped && now - ad.since > 15000ul && v > 3.f) { uint64_t ai, t = ln_task(car, &ai); ad.dumped = 1; if (t) ln_dump("ours", t, ai); }
    if (sc_ent(SC_POS, car, 0, r)) return;
    memcpy(at, r, 16);
    ad_bend(me, at, v, now);
    if (g_way && ad.type) gw_look(me, car, now); /* calm drives like everybody else */
    if (ad.mode == AD_RACE && rc_lead(at, v, now)) return;
    int own = ad.wants && (ad.mode == AD_WAY || ad.mode == AD_RACE) && ow_tick(at, now);
    if (ad.mode == AD_STOPPING || ad.mode == AD_OFF || (ad.mode == AD_RACE ? rc_tick(at, v, now) : fl_tick(at, now)) || own) return;
    if (ad.mode == AD_WAY) {
        float left = ad_dist(at, ad.to);
        int there = left < 15.f;
        if ((c = ad_way(to)) < 0) return;
        if (!c && left < 80.f) there = 1; /* the game takes the waypoint away when it is reached */
        else if (!c) { ad_end("OK", "off, the waypoint is gone"); return; }
        else if (ad_dist(to, ad.to) > 25.f) { ad_target(to, at); ad.gave = 0; ad_task(); return; }
        if (there) { /* 1 = brake */
            sc_call(SC_TEMP, (uint64_t[10]){ me.a, me.b, car.a, car.b, 1, 3000 }, NULL);
            ad.mode = AD_STOPPING;
            ad.until = now + 4000ul;
            return;
        }
        if (left < ad.best) ad.best = left;
        if (left < ad.mark - 25.f) { ad.mark = left; ad.moved = 0; }
        else if (v > 3.f) ad.moved += 400ul;
        if (ad.moved > 20000ul && gr_on()) { gr_lost(GR_TASK, "does not get closer"); ad.mark = ad.best = left; ad.moved = 0; ad_task(); return; }
        /* 45 s of driving without getting closer, or past the route's end: the other way, once */
        if (!ad.straight && (ad.moved > 45000ul || (ad.best < 80.f && left > ad.best + 40.f))) {
            if (ad.type == 3) { ad.type = 1; logmsg("INFO", "autodrive: off-road does not get through: by road"); ad.mark = ad.best = left; ad.moved = 0; }
            else { ad.straight = 1; ad.mark = ad.best = left; ad.moved = 0; logmsg("INFO", "autodrive: the GPS route does not get closer"); }
            ad_task();
            return;
        }
        /* the faster, the earlier; the autopilot keeps its task and its way in, and only gets another speed */
        float near = ad.type && ad.type != 2 ? 22.f + v * v / 9.f : 80.f;
        near = near < 80.f ? 80.f : near > (v > 80.f ? 400.f : 240.f) ? (v > 80.f ? 400.f : 240.f) : near;
        if (!ad.slow && left < near && (ad.type || g_ad_kmh > 40)) {
            if (gr_on()) { ad.slow = 1; ad.ap = 0; sc_ent(SC_VCLEAR, ad.car, 0, NULL); logmsg("INFO", "race AI: %.0f m left: Partner Drive's driver brakes for it", (double)left); ad_task(); return; } /* it has one speed only */
            ad.slow = 1; if (!ad.push) sc_ent(SC_DSPEED, me, sc_f(ad_speed()), NULL); }
    }
    if (le_other() && !ad.backing) { ad_task(); return; }
    if (ad.backing) { if ((long)(now - ad.until) >= 0) { ad.backing = 0; ad.still = 0; ad_task(); } return; }
    if (ad.push && now - ad.pushed >= 5000ul) { /* past it, or not: brakes for cars again */
        ad.push = 0;
        sc_ent(SC_DSTYLE, me, ad.style, NULL);
        sc_ent(SC_DSPEED, me, sc_f(ad_speed()), NULL);
    }
    if (v >= .5f) { ad.still = 0; if (v > 5.f) { ad.tries = ad.near = ad.rounded = ad.blocked = 0; if (now - ad.hit > 1500ul) ad.hit = 0; } return; }
    if (!ad.still) { ad.still = now; if (ad.brk && now - ad.brk < 2500ul) ad.near = 1; }
    int haste = AD_AP(ad.type) || ad.type == 6 || (ad.type == AD_LEON && g_le_style) || (ad.type == AD_FOLLOW && ad.mode == AD_RACE); /* these do not wait at red lights */
    unsigned long stood = now - ad.still;
    if (haste && !ad.hit && !ad.push && !ad.rounded && stood >= 800ul && now - ad.since > 3000ul && ad_round(now)) return;
    if (ad.push && !ad.hit && now - ad.pushed < 3000ul) return; /* it gets the time to go round */
    if (stood < (ad.blocked ? 2500ul : ad.hit ? 800ul : ad.near ? 2500ul : haste ? 4000ul : ad.type ? 8000ul : 25000ul)) return;
    if (ad.hit || ad.near) gw_engine(ad.car);
    if (++ad.tries > (ad.hit || ad.near ? 12 : haste ? 10 : 5)) { ad_end("WARN", "off, the car does not get anywhere"); return; }
    logmsg("INFO", "autodrive: stands still%s, try %d", ad.hit ? " after a crash" : ad.near ? " after braking hard" : "", ad.tries);
    ad.still = 0;
    ad.rounded = 0; /* after this: round it again first */
    if (ad.type && (ad.hit || ad.near || ad.tries > 1)) { /* further each time */
        if (ad_back(!ad.hit && !ad.near ? 1500 : ad.tries > 3 ? 2800 : 600 + 600 * (uint32_t)ad.tries, now)) return;
        if (haste && ad_round(now)) return;
    }
    ad_task();
}

/* ---- the game's own driver ----
 * "Speed it up", to the other of the two or in a taxi, changes what is in the driver's task: +0x140 the driving style,
 * +0x1d4 the cruise speed (where SET_DRIVE_TASK_DRIVING_STYLE and _CRUISE_SPEED write). While the player rides along
 * they are read (only read), and the fastest pair becomes the type "driver". */
static void cfg_set(const char *key, const char *val); /* web.h */
static struct {
    int on, got, calm, lines, looks; uint32_t kind, pace[2]; uint64_t task, ai; uint32_t pid, f, lf; float v, lv; /* f, v: the look before; lf, lv: last in the log */
    unsigned long next, until;
} ln;

/* the game's 0x5c6ca0: Entity (16 bytes) to its object, by MurmurHash3 in a table of groups of 16 */
static uint32_t ln_hash(struct ent e) {
    const uint64_t c1 = 0x87c37b91114253d5ull, c2 = 0x4cf5ad432745937full;
    #define LN_ROL(x, n) ((x) << (n) | (x) >> (64 - (n)))
    uint64_t a = e.a * c1, b = e.b * c2, h[2];
    a = LN_ROL(a, 31) * c2; a = LN_ROL(a, 27);
    b = LN_ROL(b, 33) * c1; b = LN_ROL(b, 31);
    h[0] = (a * 5 + 0x52dce729) ^ 16;
    h[1] = ((b + a * 5 + 0x52dce729) * 5 + 0x38495ab5) ^ 16;
    h[0] += h[1]; h[1] += h[0];
    for (int i = 0; i < 2; i++) {
        h[i] ^= h[i] >> 33; h[i] *= 0xff51afd7ed558ccdull;
        h[i] ^= h[i] >> 33; h[i] *= 0xc4ceb9fe1a85ec53ull;
        h[i] ^= h[i] >> 33;
    }
    #undef LN_ROL
    return (uint32_t)(h[0] + h[1]);
}
static uint64_t ln_obj(struct ent e) {
    uint32_t n = 0, h = ln_hash(e), g;
    uint64_t t = 0, o = 0, k[50];
    if (!e.a || rd(sc.pid, sc.base + 0x0e674848, &n, 4) || rd(sc.pid, sc.base + 0x0e674850, &t, 8) || !n || n & (n - 1) || !t) return 0;
    g = h >> 7;
    for (int tries = 0; tries < 16; tries++, g++) {
        g &= n - 1;
        if (rd(sc.pid, t + (uint64_t)g * 0x190, k, 0x190)) return 0;
        const uint8_t *c = (const uint8_t *)k;
        int empty = 0;
        for (int i = 0; i < 16; i++) {
            empty |= c[i] == 0x80;
            if (c[i] == (h & 0x7f) && k[2 + i * 3] == e.a && k[3 + i * 3] == e.b)
                return !k[4 + i * 3] || rd(sc.pid, k[4 + i * 3] + 0x18, &o, 8) ? 0 : o;
        }
        if (empty) return 0;
    }
    return 0;
}
/* the game's 0x5b650 (vehicles) and 0x3fc510 (peds): an object's own block in a store */
static uint64_t ln_block(uint64_t obj, uint32_t kind, uint32_t at, uint32_t add, uint32_t size) {
    uint32_t id = 0, m = 0;
    uint16_t i = 0xffff;
    uint64_t t = 0, s = 0, v[2];
    if (!obj || rd(sc.pid, obj + 0x9c, &id, 4) || (id & 0x3e0000) != kind || rd(sc.pid, sc.base + at, &m, 4) || rd(sc.pid, sc.base + at + 12, &t, 8) ||
        rd(sc.pid, sc.base + at + 28, &s, 8) || !t || !s) return 0;
    if (rd(sc.pid, t + 2ull * ((id & 0x1ffff) * m + add), &i, 2) || i == 0xffff || rd(sc.pid, s + size - 8, v, 16) || !v[0]) return 0;
    return v[0] + i * v[1];
}
/* "Speed it up" changed neither the style nor the speed (the console, v2.0.41). So: every word of the driver's task and of
 * the car's own driving block that had been still for 3 s, changed, and is still again for 1.5 s goes to the log. */
#define LN_W 256
static struct { uint32_t v[2][LN_W], old[2][LN_W]; uint8_t still[2][LN_W], hot[2][LN_W]; } lw;
static void ln_words(uint64_t task, uint64_t ai, float is) {
    static uint32_t b[LN_W];
    char s[230];
    int same = task == ln.task && ai == ln.ai;
    if (is < 3.f) return; /* at a stop everything is still */
    if (!same) { memset(&lw, 0, sizeof lw); ln.task = task; ln.ai = ai; logmsg("INFO", "driver: a new task"); }
    if (++ln.looks == 20 || ln.looks == 80 || ln.looks == 160) ln_dump("game", task, ai);
    if (ln.looks % 10 == 0) logmsg("INFO", "driver: drives %.0f km/h", (double)is * 3.6);
    for (int a = 0; a < 2; a++) {
        int n = 0, any = 0;
        if (rd(sc.pid, a ? ai : task, b, sizeof b)) continue;
        for (int i = 0; i < LN_W; i++) {
            if (!same) { lw.v[a][i] = b[i]; continue; }
            if (b[i] != lw.v[a][i]) {
                if (lw.still[a][i] >= 6) { lw.old[a][i] = lw.v[a][i]; lw.hot[a][i] = 1; }
                else if (lw.still[a][i] < 3 && lw.hot[a][i]) lw.hot[a][i] = 0; /* it moves all the time */
                lw.v[a][i] = b[i]; lw.still[a][i] = 0;
                continue;
            }
            if (lw.still[a][i] < 200) lw.still[a][i]++;
            if (lw.still[a][i] < 3 || !lw.hot[a][i]) continue;
            lw.hot[a][i] = 0;
            if (lw.old[a][i] == b[i] || n > 170) continue;
            float o, w;
            memcpy(&o, &lw.old[a][i], 4); memcpy(&w, &b[i], 4);
            n += __builtin_isfinite(o) && __builtin_isfinite(w) && (o == 0.f || (o > -1e5f && o < 1e5f && (o > 1e-3f || o < -1e-3f))) && (w == 0.f || (w > -1e5f && w < 1e5f && (w > 1e-3f || w < -1e-3f)))
                     ? snprintf(s + n, sizeof s - n, " +%x %.2f>%.2f", i * 4, (double)o, (double)w) : snprintf(s + n, sizeof s - n, " +%x %x>%x", i * 4, lw.old[a][i], b[i]);
            any = 1;
        }
        if (any && ln.lines < 200) { ln.lines++; logmsg("INFO", "driver: %s%s", a ? "block" : "task", s); }
    }
}
/* what drives a car now: its block and the task in it */
static uint64_t ln_task(struct ent car, uint64_t *ai) {
    uint64_t mgr = 0, task = 0;
    int32_t i = -1;
    *ai = ln_block(ln_obj(car), 0x40000, 0x0dbf7fc4, 0x2c, 0x2c8);
    if (!*ai || rd(sc.pid, *ai + 0x78, &mgr, 8) || !mgr || rd(sc.pid, mgr + 0x10, &i, 4) || i < 0 || i > 15 || rd(sc.pid, mgr + 0x20 + 8 * i, &task, 8)) return 0;
    return task;
}
/* the whole task and block, to hold the game's driver against ours */
/* police.log: every reading of the police, one after another, with the date. Closed after each line: a crash keeps it */
static void pl_log(const char *fmt, ...) {
    char s[400], when[32] = "";
    va_list a;
    time_t t = time(NULL);
    struct tm tm;
    va_start(a, fmt); vsnprintf(s, sizeof s, fmt, a); va_end(a);
    logmsg("INFO", "police: %s", s);
    if (localtime_r(&t, &tm)) strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &tm);
    FILE *f = fopen(XP_POLICE_LOG, "a");
    if (!f) return;
    fprintf(f, "%s %s\n", when, s);
    fflush(f); fsync(fileno(f)); fclose(f);
}
static void ln_dump(const char *who, uint64_t task, uint64_t ai) {
    static uint32_t b[LN_W];
    char s[230];
    for (int a = 0; a < 2; a++) {
        if (rd(sc.pid, a ? ai : task, b, sizeof b)) continue;
        for (int i = 0, n = 0; i < LN_W; i++) {
            if (b[i]) n += snprintf(s + n, sizeof s - n, " %x=%x", i * 4, b[i]);
            if (n && (n > 200 || i == LN_W - 1)) { if (!strcmp(who, "police")) pl_log("dump %s%s", a ? "block" : "task", s); else logmsg("INFO", "driver: dump %s %s%s", who, a ? "block" : "task", s); n = 0; }
        }
    }
}
static void ln_end(void) {
    ln.on = 0;
    ad_say(ln.got ? "OK" : "WARN", ln.got ? "learned" : ln.calm ? "only normal driving seen" : "nothing learned");
}
static void ln_ask(uint32_t pid, uint64_t base, unsigned long now) {
    if (ln.on) { ln_end(); return; }
    if (ad.mode != AD_OFF) ad_end("OK", "off");
    if (sc_open(pid, base)) { ad_say("WARN", "another mod is in the way"); return; }
    memset(&ln, 0, sizeof ln);
    ln.on = 1; ln.pid = pid; ln.next = now; ln.until = now + 900000ul;
    ad_say("OK", "learning");
}
static void ln_look(unsigned long now) {
    struct ent me, car, who;
    uint64_t r[2], ai = 0, task, p;
    uint32_t f = 0, k;
    float v = 0, was = 0, is = 0, drv[4] = { -1.f, -1.f, -1.f, -1.f };
    char s[24];
    int c;
    if ((long)(now - ln.next) < 0) return;
    ln.next = now + 500ul;
    if ((long)(now - ln.until) >= 0) { ln_end(); return; }
    if ((c = sc_car(&me, &car)) < 0) return;
    if (c) { if (ln.got) ln_end(); return; } /* the ride is over, or has not begun */
    if (sc_ent(SC_SEAT, car, 0xffffffffu, r) || !r[0] || (r[0] == me.a && r[1] == me.b)) return;
    who.a = r[0]; who.b = r[1];
    if (!(task = ln_task(car, &ai)) || rd(sc.pid, task + 0x140, &f, 4) || rd(sc.pid, task + 0x1d4, &v, 4)) f = 0;
    if (!f || !__builtin_isfinite(v) || v < 3.f || v > 150.f) { ln.f = 0; return; }
    if (!sc_ent(SC_SPEED, car, 0, r)) { memcpy(&is, r, 4); ln_words(task, ai, is); }
    { /* what "speed it up" changes for RydeMe: the pace of its task */
        uint32_t pc[2], kd = ad_kind(task, pc);
        if (kd != ln.kind || pc[0] != ln.pace[0] || pc[1] != ln.pace[1])
            logmsg("OK", "driver: task type 0x%x, pace %u, asked for %u (before 0x%x, %u, %u), drives %.0f km/h", kd, pc[0], pc[1], ln.kind, ln.pace[0], ln.pace[1], (double)is * 3.6);
        ln.kind = kd; ln.pace[0] = pc[0]; ln.pace[1] = pc[1];
    }
    c = f == ln.f && v == ln.v; /* twice the same: not a task on its way in or out */
    ln.f = f; ln.v = v;
    if (!c || (f == ln.lf && v == ln.lv)) return;
    was = ln.lv; ln.lf = f; ln.lv = v;
    if ((p = ln_block(ln_obj(who), 0x60000, 0x0dc0927c, 0x47, 0x478))) rd(sc.pid, p + 0xb20, drv, 16); /* ability, aggressiveness, ?, racing */
    logmsg("OK", "autodrive: the game's driver: style 0x%08x, %.1f km/h (before %.1f), drives %.0f, ability %.2f, aggressiveness %.2f, racing %.2f", f, (double)v * 3.6, (double)was * 3.6,
           (double)is * 3.6, (double)drv[0], (double)drv[1], (double)drv[3]);
    k = (uint32_t)(v * 3.6f + .5f);
    f &= ~AD_JOIN;
    if (f & 16384) { ln.calm = 1; return; } /* the speed of the road: not hurried */
    if (ln.got && (k < g_tx_kmh || (k == g_tx_kmh && f == g_tx_flags))) return;
    ln.got = 1;
    g_tx_flags = f; g_tx_kmh = k;
    snprintf(s, sizeof s, "%u", f); cfg_set("driver_style", s);
    snprintf(s, sizeof s, "%u", k); cfg_set("driver_speed", s);
    notify_raw("VIREE VI | Auto Drive: learned %u km/h", k);
}

/* ---- how the police drive ----
 * Only reads. Once a second every car's own driving block (the store behind the game's 0x5b650) and the task in it: type,
 * driving style (+0x140), speed (+0x1d4), pace, and the racing bit. A task that has the player, or the player's car, in it
 * is somebody who is after the player: that tells the police from the traffic, with no guess about which cars are theirs.
 * Each new way of driving is one line in the log, and all of them once more at the end. */
#define PL_N 48
static struct {
    int on, n, dumps, cars, np; uint32_t pid; unsigned long next, from;
    struct { uint32_t type, style, race, pace, seen, you, first; float lo, hi; } t[PL_N];
    float ped[24][3];
} pl;
static void pl_line(const char *what, int i) {
    pl_log("%s: type 0x%x, style 0x%08x, racing %u, pace %u, %.0f to %.0f km/h, seen %u, after you %u, first at %u s", what, pl.t[i].type,
           pl.t[i].style, pl.t[i].race, pl.t[i].pace, (double)pl.t[i].lo * 3.6, (double)pl.t[i].hi * 3.6, pl.t[i].seen, pl.t[i].you, pl.t[i].first);
}
/* the way of driving most of those who were after the player had, at speed: a parked one or a road block is none */
static int pl_learn(void) {
    int b = -1;
    char s[16];
    for (int i = 0; i < pl.n; i++) if (pl.t[i].you >= 3 && pl.t[i].hi >= 15.f && (b < 0 || pl.t[i].you > pl.t[b].you)) b = i;
    /* their task need not hold the player (the console, v2.0.56): then those who race, do not drive by the lights, and go fast */
    if (b < 0) for (int i = 0; i < pl.n; i++) if (pl.t[i].race == 1 && !(pl.t[i].style & 0x80) && pl.t[i].seen >= 6 && pl.t[i].hi >= 40.f && (b < 0 || pl.t[i].seen > pl.t[b].seen)) b = i;
    if (b < 0) return 0;
    g_pl_flags = pl.t[b].style;
    g_pl_kmh = (uint32_t)(pl.t[b].hi * 3.6f + .5f);
    if (g_pl_kmh > 250) g_pl_kmh = 250;
    g_pl_race = pl.t[b].race == 1;
    snprintf(s, sizeof s, "%u", g_pl_flags); cfg_set("police_style", s);
    snprintf(s, sizeof s, "%u", g_pl_kmh); cfg_set("police_speed", s);
    cfg_set("police_race", g_pl_race ? "1" : "0");
    pl_line("learned", b);
    return 1;
}
static void pl_end(void) {
    int after = 0;
    pl.on = 0;
    pl_log("== %lu s read, %d ways of driving ==", (pl.next - pl.from) / 1000ul, pl.n);
    for (int i = 0; i < pl.n; i++) { pl_line("sum", i); after |= pl.t[i].you > 0; }
    const char *say = pl_learn() ? "police read" : after ? "too little seen of the police" : "nobody was after you";
    pl_log("== end: %s ==", say);
    ad_say(say[0] == 'p' ? "OK" : "WARN", say);
}
static void pl_ask(uint32_t pid, uint64_t base, unsigned long now) {
    if (pl.on) { pl_end(); return; }
    if (sc_open(pid, base)) { ad_say("WARN", "another mod is in the way"); return; }
    memset(&pl, 0, sizeof pl);
    pl.on = 1; pl.pid = pid; pl.next = pl.from = now;
    pl_log("== start: reading the police ==");
    ad_say("OK", "reading the police");
}
static uint32_t pl_race(uint32_t id) { /* the vehicle block the game's 0x150 finds, +0x10 bit 17; 9 = not known */
    uint32_t m = 0, w = 0;
    uint16_t i = 0xffff;
    uint64_t t = 0, s = 0, v[2];
    if (rd(sc.pid, sc.base + 0x0dbf7fc4, &m, 4) || rd(sc.pid, sc.base + 0x0dbf7fd0, &t, 8) || rd(sc.pid, sc.base + 0x0dbf7fe0, &s, 8) || !t || !s ||
        rd(sc.pid, t + 2ull * ((id & 0x1ffff) * m + 0x11), &i, 2) || i == 0xffff || rd(sc.pid, s + 0x110, v, 16) || !v[0] ||
        rd(sc.pid, v[0] + i * v[1] + 0x10, &w, 4)) return 9;
    return w >> 17 & 1;
}
static void pl_peds(unsigned long now) { /* ability, aggressiveness and racing value, each set of them once */
    uint64_t s = 0, v[2];
    float f[4];
    if (rd(sc.pid, sc.base + 0x0dc09298, &s, 8) || !s || rd(sc.pid, s + 0x470, v, 16) || !v[0] || v[1] < 0xb30 || v[1] > 0x10000) return;
    for (int i = 0, k; i < 300 && pl.np < 24; i++) {
        if (rd(sc.pid, v[0] + i * v[1] + 0xb20, f, 16)) return;
        f[2] = f[3];
        for (k = 0; k < 3 && f[k] >= 0.f && f[k] <= 1.f; k++) ;
        if (k < 3 || (f[0] == 0.f && f[1] == 0.f && f[2] == 0.f)) continue;
        for (k = 0; k < pl.np && memcmp(pl.ped[k], f, 12); k++) ;
        if (k < pl.np) continue;
        memcpy(pl.ped[pl.np++], f, 12);
        pl_log("a driver with ability %.2f, aggressiveness %.2f, racing %.2f, first at %lu s", (double)f[0], (double)f[1], (double)f[2], (now - pl.from) / 1000ul);
    }
}
static void pl_look(unsigned long now) {
    static uint32_t w[LN_W];
    struct ent me, car;
    uint64_t s = 0, v[2], b[16], mine[4], task;
    int c, cars = 0;
    if ((long)(now - pl.next) < 0) return;
    pl.next = now + 1000ul;
    if (now - pl.from >= 600000ul) { pl_end(); return; }
    if ((c = sc_car(&me, &car)) < 0) return; /* paused */
    mine[0] = me.a; mine[1] = ln_obj(me); mine[2] = c ? 0 : car.a; mine[3] = c ? 0 : ln_obj(car);
    if (rd(sc.pid, sc.base + 0x0dbf7fe0, &s, 8) || !s || rd(sc.pid, s + 0x2c0, v, 16) || !v[0] || v[1] < 0x80 || v[1] > 0x10000) return;
    for (int i = 0; i < 400; i++) {
        uint32_t id = 0, type, style, race, pace, you = 0;
        int32_t at = -1;
        int k;
        float kmh;
        if (rd(sc.pid, v[0] + i * v[1], b, sizeof b)) break;
        if (!b[1] || !b[15] || b[1] == mine[3] || rd(sc.pid, b[15] + 0x10, &at, 4) || at < 0 || at > 15 ||
            rd(sc.pid, b[15] + 0x20 + 8 * at, &task, 8) || !task || rd(sc.pid, task, w, sizeof w)) continue;
        if (memcmp(w + 4, &b[1], 8)) continue; /* the task of another car: an old block */
        type = w[0xd0 / 4] & 0x7ff; style = w[0x140 / 4] & ~AD_JOIN; memcpy(&kmh, &w[0x1d4 / 4], 4);
        if (!style || !__builtin_isfinite(kmh) || kmh < 0.f || kmh > 150.f) continue;
        cars++;
        for (k = 4; k < LN_W - 1; k += 2)
            for (int q = 0; q < 4; q++) you |= mine[q] > 0xffff && !memcmp(w + k, &mine[q], 8);
        race = rd(sc.pid, b[1] + 0x9c, &id, 4) || (id & 0x3e0000) != 0x40000 ? 9 : pl_race(id);
        pace = type == AD_APTASK ? w[0x244 / 4] : 0;
        for (k = 0; k < pl.n && (pl.t[k].type != type || pl.t[k].style != style || pl.t[k].race != race || pl.t[k].pace != pace); k++) ;
        if (k == PL_N) continue;
        if (k == pl.n) {
            pl.n++;
            pl.t[k].type = type; pl.t[k].style = style; pl.t[k].race = race; pl.t[k].pace = pace;
            pl.t[k].lo = pl.t[k].hi = kmh; pl.t[k].first = (uint32_t)((now - pl.from) / 1000ul);
        }
        if (kmh < pl.t[k].lo) pl.t[k].lo = kmh;
        if (kmh > pl.t[k].hi) pl.t[k].hi = kmh;
        pl.t[k].seen++;
        if (you && !pl.t[k].you++) {
            pl_line("after you", k);
            if (pl.dumps < 4) { pl.dumps++; ln_dump("police", task, v[0] + i * v[1]); }
        } else if (pl.t[k].seen == 1) pl_line("new", k);
    }
    if (cars != pl.cars && (now - pl.from) / 1000ul % 10 == 0) pl_log("%d cars drive around you", cars);
    pl.cars = cars;
    pl_peds(now);
}

#include "give_way.h"
#include "flee.h"
#include "race.h"
#include "rubber.h"
#include "racers.h"
#include "eyes.h"
#include "trip.h"
#include "helps.h"
#include "money.h"
#include "leon.h"
#include "handling.h"
#include "cine.h"
#include "phone.h"
#include "speedo.h"
#include "saves.h"
static int rc_moved(void) { return rc.moved; }
/* the car's speed: for the web page while that shows it and the way in is there (a button, or give_way=2). -1 = none */
static volatile int g_kmh = -1;
static volatile unsigned long g_kmh_asked;
static void sp_look(uint32_t pid, uint64_t base, unsigned long now) {
    static unsigned long next;
    struct ent me, car;
    uint64_t r[2];
    float v;
    int web = g_kmh_asked && now - g_kmh_asked <= 4000ul && sc.in > 0;
    if (!web) { g_kmh = -1; return; }
    if ((long)(now - next) < 0 && next - now < 5000ul) return;
    next = now + 600ul;
    if (sc_open(pid, base)) return;
    if (sc_car(&me, &car) || sc_ent(SC_SPEED, car, 0, r)) { g_kmh = -1; next = now + 1500ul; return; }
    memcpy(&v, r, 4);
    g_kmh = v >= 0.f && v < 300.f ? (int)(v * 3.6f + .5f) : -1;
}
static void calls_tick(uint32_t pid, uint64_t base, unsigned long now) {
    int a;
    if (ey.runs && ey.pid != pid) ey_stop();
    if (ad.pid && ad.pid != pid) { memset(&ad, 0, sizeof ad); g_ad_say[0] = 0; }
    if (ln.on && ln.pid != pid) ln.on = 0;
    if (pl.on && pl.pid != pid) { pl.on = 0; pl_log("== end: the game was closed, %d ways of driving ==", pl.n); }
    if (sc.pid && sc.pid != pid) { memset(&sc, 0, sizeof sc); g_va_say[0] = 0; }
    if (mo.pid && mo.pid != pid) { mo.pid = 0; g_mo_say[0] = 0; }
    if (!B3) { g_va_ask = g_ad_ask = g_tv_ask = 0; g_mo_ask = 0; g_sv_ask = 0; return; }
    if ((a = g_va_ask)) { g_va_ask = 0; va_do(pid, base, a == 1); }
    if (g_sv_ask) { g_sv_ask = 0; sv_do(pid, base, now); }
    sv_tick(pid, now);
    if ((a = g_mo_ask)) { g_mo_ask = 0; mo_do(pid, base, a < 0, a < 0 ? -a : a); }
    if (travel_tick(pid, base, now)) { g_ad_ask = 0; return; }
    if ((a = g_ad_ask)) {
        g_ad_ask = 0;
        if (a == 5) ln_ask(pid, base, now);
        else if (a == 6) pl_ask(pid, base, now);
        else if (a == 8 && ad.mode == AD_RACE && !ad.gave && !rc_moved() && ad.wants && ad_chosen() == (uint32_t)(ad.lead ? (int)ad.type : ad.wants) && (!ad.rp || ad.rp - 1 == (int)g_racer)) ad_say("OK", "ready, waits for the start"); /* once more on the grid: starting over would only cost the start */
        else if (a <= 2 || a == 7 || a == 8) { ln.on = 0; ad_as = 0; ad_start(pid, base, a == 7 ? AD_FLEE : a == 8 ? AD_RACE : a, now); ad_as = 0; }
        else if (ad.mode == AD_OFF) ;
        else if (a == 3) ad_end("OK", "off");
        else if (ad.mode == AD_STOPPING) ;
        else if (ad.mode == AD_FLEE) fl.type = (int)g_ad_type; /* for afterwards */
        else if (ad.mode == AD_RACE && ad.rp && ad.rp - 1 == (int)g_racer && !ad.gave) ; /* another setting: who drives the race stays */
        else if (!(ad.mode == AD_RACE && ad.rp) && ad.wants && g_ad_type == (uint32_t)(ad.lead ? (int)ad.type : ad.wants) && !ad.gave) ; /* that it does */
        else if (ad.mode == AD_RACE) { uint32_t t = ad_chosen(); ow_off(); ad.gave = ad.lead = 0; if (ad.rp) { ad.rp = 1 + (int)(g_racer % RP_N); logmsg("INFO", "race: driver: %s", RP[ad.rp - 1].name); } ad_set(t == AD_MAX || t == AD_OWN || t == AD_FOLLOW || AD_FAST(t) ? t : AD_PARTNER); if (ad.type == 2) ad.type = AD_PARTNER; ad_task(); }
        else if (g_ad_type == 6 && !g_pl_flags) ad_say("WARN", "read the police first");
        else if (g_ad_type == 4 && !g_tx_flags) ad_say("WARN", "learn from a driver first");
        else { ow_off(); ad.gave = 0; ad_set(g_ad_type); ad.straight = 0; ad.best = ad.mark; ad.moved = 0; ad_task(); }
    }
    sp_look(pid, base, now);
    nr_tick(pid, base, now);
    helps_tick(pid, base, now);
    sm_tick(pid, base, now);
    ni_tick(pid, base, now);
    ha_tick(pid, base, now);
    cn_tick(pid, base, now);
    ph_tick(pid, base, now);
    if (ln.on) ln_look(now);
    if (pl.on) pl_look(now);
    if (ad.mode != AD_OFF) { if (gw.pid == pid && (!g_way || !ad.type)) gw_quiet(now); ad_tick(now); }
    else if (ad.clear && (long)(now - ad.next) >= 0) {
        ad.next = now + 400ul;
        if (!ad_let_go()) { ad.clear = 0; logmsg("OK", "autodrive: the game let the car go"); }
    } else if (g_way == 2 && !ln.on && !pl.on) gw_own(pid, base, now);
    else if (gw.pid == pid && sc.in > 0) gw_quiet(now);
}
/* this ELF ends: the wheel and the controller back */
static void calls_off(uint32_t pid, uint64_t base) {
    if (sc.pid != pid || sc.in <= 0) return;
    ph_off(pid);
    travel_off();
    if (ad.mode != AD_OFF) ad_end("OK", "off");
    cn_off(pid);
    nr_off(pid);
    ni_off(pid);
    ha_off(pid);
    if (gw.pid == pid) { gw.next = 0; qs.next = 0; gw_quiet(1); qs_stop(); memset(&gw, 0, sizeof gw); }
    ey_stop();
    sm_off(pid, base);
    helps_off(pid);
    ey_out(pid, base);
    lx_switch(pid, base, SC_HOOKS, 1, 0);
    sc.in = 0;
}
