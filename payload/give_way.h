/* Traffic makes way for the player's car (newer game update). The idea and its measures from Make Way by nilszh and SirenMod by
 * Doffo-1 (both MIT); that a car aside keeps its speed and stays there until it is passed: PartnerDrive's notes by kazby.
 * Cars are followed by reading only: place now and at the look before = speed and direction. One ahead in the way gets a
 * task to drive 2.5 m to the side (its own driver, the game's TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT), and after it is
 * passed its driver is sent back into the traffic. Every car with a driver, the police too and those that stand still;
 * not the story's own (a mission would fail) and not the player's. */
#define GW_STRAIGHT 0x06c50ad0u
#define GW_ID_STRAIGHT 0x69a0f5d6f7600d04ull
#define GW_ID_NEAR 0x05def27d30079634ull /* GET_PED_NEARBY_VEHICLES: gives the cars around the player their Entity */
#define GW_ID_POP 0x492847a4521d779dull  /* GET_ENTITY_POPULATION_TYPE */
#define GW_FROM 0x06a00000u
#define GW_TO 0x07000000u
#define GW_MISSION 0x0c2a6698u /* one byte, 1 while a mission runs: what SET_MISSION_FLAG (0xA57D0A7C46C570F5, at 0x06aee7e0) writes, read out of the user's eboot */
#define GW_N 96
#define GW_MOST 16
#define GW_FAST 60.f /* m/s: a car going your way floors it until it is aside (the user's wish, 2026-12-29), then its own speed, so that you get past */
#define GW_FAR 10 /* further off than Make Way's 3 s: only while this few are asked, so that those near you always have room */
struct gw_car {
    uint64_t obj;
    uint32_t id;
    unsigned long seen, since, free;
    struct ent car, drv;
    float at[3], go[2], v, from[2], dir[2], lead, done, home, side;
    int on, moved, onc, twice; /* twice: its speed is known, not only its place */
};
static struct {
    uint32_t pid, near, pop;
    int in, asked, room, back, no, on, said, told; /* in: 1 = ready, -1 = not in this game */
    unsigned long next, seen;
    uint64_t mine;
    float at[3], dir[2], v;
    struct gw_car c[GW_N];
    struct { uint64_t obj; struct ent e; } list[32]; /* what the game's own list of the cars around said last */
    int listed, shy, empty, mute, cross, high, blind, mine2, rest;       /* shy: without an Entity, empty: without a driver, mute: a call without an answer, cross: another direction, high: another level, blind: nothing says which way it points, mine2: you are its driver */
} gw;

/* a script function by the id its own code holds: back from there to where it begins */
static uint32_t gw_start(uint32_t at) {
    uint8_t b[0x1000], t[18];
    uint32_t from = (at - 0xff0) & ~15u, end = at;
    /* the id is stored on the side and the code jumps back right behind the function's first check: at most 0x2f from the start in all that were
     * looked at. Some functions begin without push rbp, and what is found before one of those is another function: better none than that */
    if (!rd(sc.pid, sc.base + at + 10, t, 8) && t[0] == 0x48 && t[1] == 0x89 && (t[2] & 0xc7) <= 7 && (t[3] == 0xe9 || t[3] == 0xeb)) {
        int32_t d = (int8_t)t[4];
        if (t[3] == 0xe9) memcpy(&d, t + 4, 4);
        uint32_t back = at + 10 + (t[3] == 0xe9 ? 8 : 5) + (uint32_t)d;
        if (back < at && at - back < 0x100000 && back > 0x1000) { from = (back - 0x80) & ~15u; end = at = back; }
    }
    if (rd(sc.pid, sc.base + from, b, end - from)) return 0;
    for (uint32_t a = at & ~15u; a > from; a -= 16)
        if (a + 4 <= at && !memcmp(b + (a - from), "\x55\x48\x89\xe5", 4)) return a;
    return 0;
}
static void gw_find(const uint64_t *id, uint32_t *at, int n) {
    static uint8_t b[0x1000 + 9];
    int left = n;
    memset(at, 0, (size_t)n * 4);
    for (uint32_t a = GW_FROM; a < GW_TO && left; a += 0x1000) {
        if (rd(sc.pid, sc.base + a, b, sizeof b)) continue;
        for (uint32_t i = 0; i < 0x1000; i++) {
            if (b[i] != 0x48 || b[i + 1] != 0xb9) continue; /* mov rcx, id */
            for (int k = 0; k < n; k++)
                if (!at[k] && !memcmp(b + i + 2, &id[k], 8) && (at[k] = gw_start(a + i))) left--;
        }
    }
}
/* a crash can stop the engine: on again, only when the game says it is off */
static void gw_engine(struct ent car) {
    static uint32_t pid, at[2];
    uint64_t r[2];
    if (pid != sc.pid) {
        gw_find((const uint64_t[]){ 0xd33613cfe552cf8aull, 0x3465d18749b305ebull }, at, 2); /* is it running; START_ENGINE */
        pid = sc.pid;
        logmsg(at[0] && at[1] ? "OK" : "WARN", "autodrive: engine running %08x, engine on %08x", at[0], at[1]);
    }
    if (!at[0] || !at[1] || sc_ent(at[0], car, 0, r) || (uint32_t)r[0]) return;
    sc_call(at[1], (uint64_t[10]){ car.a, car.b, 1, 1, 0 }, NULL);
    logmsg("INFO", "autodrive: the engine was off: on again");
}
#define GW_ID_AHEAD 0xa44f6468dbed263full /* GET_ENTITY_FORWARD_VECTOR */
#define GW_AHEAD 0x06a88f70u
static uint32_t gw_ahead(void) {
    static uint32_t pid, fn;
    if (pid == sc.pid) return fn;
    pid = sc.pid;
    fn = sc_is(GW_AHEAD, 0x9d, GW_ID_AHEAD) ? GW_AHEAD : 0;
    if (!fn) logmsg("WARN", "autodrive: a car's direction is not where it was: cannot look behind");
    return fn;
}
static int gw_open(void) {
    const uint64_t straight = GW_ID_STRAIGHT;
    uint32_t at[2];
    uint64_t have = 0;
    if (gw.in) return gw.in;
    gw.in = -1;
    if (rd(sc.pid, sc.base + GW_STRAIGHT + 0x74, &have, 8) || have != straight) { logmsg("WARN", "traffic: the driving task is not where it was"); return -1; }
    gw_find((const uint64_t[]){ GW_ID_NEAR, GW_ID_POP }, at, 2);
    gw.near = at[0]; gw.pop = at[1];
    if (gw.near && gw.pop) gw.in = 1;
    logmsg(gw.in > 0 ? "OK" : "WARN", "traffic: nearby cars %08x, kind of car %08x%s", gw.near, gw.pop, gw.in > 0 ? "" : ": not all found, the traffic does not make way");
    return gw.in;
}
/* a place is kept as metres within a square of 32 m; the square's number is beside it (GET_ENTITY_COORDS, 0x06a7ebb5) */
static int gw_place(uint64_t obj, uint32_t *id, float p[3]) {
    uint8_t b[0x70];
    if (!obj || rd(sc.pid, obj + 0x30, b, sizeof b) || b[0] != 2) return -1; /* 2 = vehicle */
    memcpy(id, b + 0x6c, 4);
    int16_t sq[2];
    memcpy(p, b + 0x40, 12);
    memcpy(sq, b + 0x4c, 4);
    p[0] += 32.f * sq[0]; p[1] += 32.f * sq[1];
    return (*id & 0x3e0000) == 0x40000 && __builtin_isfinite(p[0]) && __builtin_isfinite(p[1]) && __builtin_isfinite(p[2]) ? 0 : -1;
}
/* object to Entity: in the list at +0x10, once a script has asked for it; the game's own table has to agree */
static int gw_ent(uint64_t obj, struct ent *e) {
    uint64_t l = 0, n[2], x[3];
    if (rd(sc.pid, obj + 0x10, &l, 8)) return -1;
    for (int i = 0; i < 12 && l; i++, l = n[1]) {
        if (rd(sc.pid, l, n, 16)) return -1;
        if (!n[0] || rd(sc.pid, n[0], x, 24) || !x[1]) continue;
        e->a = x[1]; e->b = x[2];
        if (ln_obj(*e) == obj) return 0;
    }
    return -1;
}
/* The cars around the player with their Entity: a script's array that the game made (+8 how many, +0x10 how big each is, from +0x28 on).
 * It is only sure to be there in the moment that it was made: what is read has to be cars. Which layout: VISE by letilav0 (MIT) */
static void gw_list(void) {
    uint64_t p = 0, self = sc.base + SC_ARGS + 16;
    uint32_t h[10], id;
    struct ent e[32];
    float at[3];
    if (rd(sc.pid, self, &p, 8) || p == self || p < 0x10000 || p >> 47 || rd(sc.pid, p, h, sizeof h) || h[4] != 16 || (h[2] & 0xffff) > 32) return;
    uint32_t n = h[2] & 0xffff;
    if (!n || rd(sc.pid, p + 0x28, e, n * 16u)) return;
    gw.listed = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint64_t o = e[i].a ? ln_obj(e[i]) : 0;
        if (!o || gw_place(o, &id, at)) continue;
        gw.list[gw.listed].obj = o;
        gw.list[gw.listed++].e = e[i];
    }
}
static int gw_known(uint64_t obj, struct ent *e) {
    for (int i = 0; i < gw.listed; i++) if (gw.list[i].obj == obj && ln_obj(gw.list[i].e) == obj) { *e = gw.list[i].e; return 0; }
    return gw_ent(obj, e);
}
static float gw_len(float x, float y) { float d = x * x + y * y; __asm__("sqrtss %0, %0" : "+x"(d)); return d; }

/* on to the point ahead, on the same line beside its old one */
static int gw_go(struct gw_car *c, float z) {
    if (c->onc == 2) return sc_call(SC_TEMP, (uint64_t[10]){ c->drv.a, c->drv.b, c->car.a, c->car.b, 27, 8000 }, NULL); /* 27 = brake and stand, Make Way's */
    int fast = !c->onc && !c->moved; /* and turns sharper: aims two thirds as far ahead */
    float d = c->done + (fast && c->lead > 14.f ? c->lead * .65f : c->lead), q[4] = { c->from[0] + c->dir[0] * d + c->dir[1] * 2.5f * c->side, c->from[1] + c->dir[1] * d - c->dir[0] * 2.5f * c->side, z, 0.f };
    uint64_t w[2];
    memcpy(w, q, 16);
    return sc_call(GW_STRAIGHT, (uint64_t[10]){ c->drv.a, c->drv.b, c->car.a, c->car.b, w[0], w[1], sc_f(c->onc ? (c->home * .3f < 3.f ? 3.f : c->home * .3f) : fast ? GW_FAST : c->home), sc_f(2.f), 0, 0 }, NULL);
}
/* a car where this one would back into, parked ones too. The game's list of vehicles is the one at 0x0e6b5c20 for their kind,
 * taken only when it has this car where it should be; else the cars that have a driver's block (as in gw_look) */
#define GW_POOLS 0x0e6b5c20u
static int gw_behind(struct ent car, uint32_t ms) {
    static uint32_t pid;
    static int told;
    uint32_t fn = gw_ahead();
    uint64_t me = ln_obj(car), r[2], pool = 0, s = 0, v[2] = { 0, 0 }, o, b[2];
    uint32_t id, h[2] = { 0, 0 }, n = 0;
    float at[3], p[3], f[2], len, reach = 5.f + (float)ms * .002f;
    int real = 0;
    if (pid != sc.pid) {
        pid = sc.pid; told = 0;
    }
    if (!fn || gw_place(me, &id, at) || sc_ent(fn, car, 0, r)) return 0;
    memcpy(f, r, 8);
    len = gw_len(f[0], f[1]);
    if (!(len > .3f && len < 1.1f)) return 0;
    f[0] /= len; f[1] /= len;
    if (!rd(sc.pid, sc.base + GW_POOLS + 8 * 2, &pool, 8) && pool && !rd(sc.pid, pool, &s, 8) && s && !rd(sc.pid, pool + 8, h, 8) && h[0] >= 0xa0 && h[0] < 0x8000 && h[1] && h[1] <= 4096)
        real = s + (uint64_t)(id & 0x1ffff) * h[0] == me;
    if (real) n = h[1];
    else if (!rd(sc.pid, sc.base + 0x0dbf7fe0, &s, 8) && s && !rd(sc.pid, s + 0x2c0, v, 16) && v[0] && v[1] >= 0x80 && v[1] <= 0x10000) n = 400;
    if (told != 1 + real) { told = 1 + real; logmsg("INFO", "autodrive: looks behind in the game's %s, %u places", real ? "list of vehicles" : "list of drivers", n); }
    for (uint32_t i = 0; i < n; i++) {
        if (real) o = s + (uint64_t)i * h[0];
        else if (rd(sc.pid, v[0] + i * v[1], b, 16) || !(o = b[1])) continue;
        if (o == me || gw_place(o, &id, p) || (real && (id & 0x1ffff) != i)) continue;
        float x = p[0] - at[0], y = p[1] - at[1], z = p[2] - at[2], along = x * f[0] + y * f[1], side = x * f[1] - y * f[0];
        if (along < -1.5f && along > -reach && side < 2.f && side > -2.f && z < 3.f && z > -3.f) return 1;
    }
    return 0;
}
/* the way it points: beside its place, as the own driver reads it (eyes.h: ey_vehicle; seen to fit on the console, v2.0.69) */
static int gw_nose(uint64_t obj, float go[2]) {
    float f[2], m;
    if (rd(sc.pid, obj + 0x50, f, 8)) return -1;
    m = gw_len(f[0], f[1]);
    if (!(m > .3f && m < 1.1f)) return -1;
    go[0] = f[0] / m; go[1] = f[1] / m;
    return 0;
}
/* back into the traffic. -1 = the game does not answer now */
static int gw_free(struct gw_car *c, unsigned long now) {
    uint64_t r[2];
    if (ln_obj(c->car) == c->obj) { /* else the car is gone */
        if (sc_ent(SC_SEAT, c->car, 0xffffffffu, r)) return -1;
        if (r[0] == c->drv.a && r[1] == c->drv.b) {
            if (sc_call(SC_WANDER, (uint64_t[10]){ c->drv.a, c->drv.b, c->car.a, c->car.b, sc_f(c->home < 10.f ? 10.f : c->home), 0x104083, 0 }, NULL)) return -1;
            gw.back++;
        }
    }
    c->on = 0; gw.on--;
    c->free = now + 4000ul;
    return 0;
}
static int gw_street(struct ent e, uint32_t *kind) {
    uint64_t r[2];
    if (sc_ent(gw.pop, e, 0, r)) return -1;
    *kind = (uint32_t)r[0];
    return *kind != 7; /* 7 = of the story */
}
static void gw_ask(struct gw_car *c, struct ent me, int onc, float side, unsigned long now) {
    uint64_t r[2];
    uint32_t kind = 99;
    const char *why = NULL;
    int k;
    c->free = now + 10000ul; /* one that is no good now: not asked again at once */
    {
        if (gw_known(c->obj, &c->car)) { gw.shy++; c->free = now + 600ul; return; }
        if ((k = gw_street(c->car, &kind)) < 0) { gw.mute++; return; }
        if (!k) why = "a car of the story";
        else {
            if (sc_ent(SC_SEAT, c->car, 0xffffffffu, r)) { gw.mute++; return; }
            if (r[0] == me.a && r[1] == me.b) { gw.mine2++; return; } /* both halves: on the console the first is the same for others too (v2.0.81: every car "yours") */
            if (!r[0]) { gw.empty++; return; }
            c->drv.a = r[0]; c->drv.b = r[1];
            if ((k = gw_street(c->drv, &kind)) < 0) { gw.mute++; return; }
            if (!k) why = "a driver of the story";
        }
    }
    if (why) {
        if (gw.no++ < 12) logmsg("INFO", "traffic: left alone: %s (kind %u)", why, kind);
        return;
    }
    c->onc = onc; c->home = c->v < 5.f ? 5.f : c->v; c->moved = 0; c->done = 0.f;
    memcpy(c->from, c->at, 8); memcpy(c->dir, c->go, 8);
    c->lead = c->v < 1.f ? 10.f : c->v * 1.6f < 15.f ? 15.f : c->v * 1.6f > (onc ? 30.f : 90.f) ? (onc ? 30.f : 90.f) : c->v * 1.6f;
    c->side = onc || side > -1.5f ? 1.f : -1.f;
    /* counted before the call: one without an answer may have gone through */
    c->on = 1; c->since = now; gw.on++;
    k = gw_go(c, c->at[2]);
    if (gw.asked++ < 12) logmsg(k ? "WARN" : "OK", "traffic: %s, %.0f m ahead, %.0f km/h (you %.0f): %s%s", onc == 2 ? "one that crosses" : onc ? "oncoming" : "a car", (double)ad_dist(c->at, gw.at), (double)c->v * 3.6, (double)gw.v * 3.6,
                                onc == 2 ? "brakes" : c->side > 0.f ? "to the right" : "to the left", k ? ": no answer" : "");
}
/* one that was asked: further along its line, or back. -1 = no answer */
static int gw_keep(struct gw_car *c, float along, unsigned long now) {
    float x = c->at[0] - c->from[0], y = c->at[1] - c->from[1], f = x * c->dir[0] + y * c->dir[1], s = (x * c->dir[1] - y * c->dir[0]) * c->side;
    if (c->onc == 2) { /* it stands until you are through */
        if (!c->moved && now - c->since > 1400ul && c->v < 2.f) { c->moved = 1; gw.room++; }
        return along < -3.f || now - c->since > 8000ul ? gw_free(c, now) : 0;
    }
    int aside = s >= 1.7f && !c->moved;
    if (aside) { c->moved = 1; gw.room++; }
    if (along < -8.f || now - c->since > (c->moved || c->onc ? 16000ul : 4500ul)) return gw_free(c, now);
    if (c->onc) return 0;
    if (s > 4.5f || s < -1.25f || f < c->done - 1.f || (!c->moved && f > c->lead * 1.8f) || c->dir[0] * gw.dir[0] + c->dir[1] * gw.dir[1] < .3f) return gw_free(c, now);
    if (aside || f - c->done >= c->lead / 8.f) { /* aside: at once back to its own speed */ c->done = f; return gw_go(c, c->at[2]); }
    return 0;
}
#include "siren.h"
/* all of them back: nobody drives here any more. 0 = done */
static void gw_quiet(unsigned long now) {
    qs_quiet(now);
    if (!gw.on && !gw.asked && !gw.no) return;
    if ((long)(now - gw.next) < 0) return;
    gw.next = now + 400ul;
    for (int i = 0; i < GW_N; i++) if (gw.c[i].on && gw_free(&gw.c[i], now)) return; /* paused: later */
    logmsg("INFO", "traffic: %d asked, %d made room, %d sent back into the traffic, %d left alone", gw.asked, gw.room, gw.back, gw.no);
    gw.asked = gw.room = gw.back = gw.no = gw.on = 0;
    gw.seen = 0;
    memset(gw.c, 0, sizeof gw.c);
}
/* a mission of the story: nobody is asked. Not in a race: there Drive the Race was chosen */
static int gw_mission(void) {
    uint8_t b = 0;
    return B3 && ad.mode != AD_RACE && !rd(sc.pid, sc.base + GW_MISSION, &b, 1) && b == 1;
}
static void gw_look(struct ent me, struct ent car, unsigned long now) {
    uint64_t s = 0, v[2], b[2];
    float at[3], d, range, near;
    uint32_t id;
    int asked = 0, cars = 0, ahead = 0;
    if (gw.pid != sc.pid) { memset(&gw, 0, sizeof gw); gw.pid = sc.pid; }
    if ((long)(now - gw.next) < 0 || gw_open() < 0) return;
    gw.next = now + 350ul;
    gw.mine = ln_obj(car);
    if (gw_place(gw.mine, &id, at)) return;
    int rest = gw_mission();
    if (rest != gw.rest) { gw.rest = rest; logmsg("OK", rest ? "traffic: a mission: it drives as usual" : "traffic: the mission is over: it makes way again"); }
    qs_tick(car, now);
    if (!gw.told) { /* does the place read here agree with what the game says? */
        float p[4];
        if (sc_ent(SC_POS, car, 0, b)) return;
        gw.told = 1;
        memcpy(p, b, 16);
        d = gw_len(p[0] - at[0], p[1] - at[1]);
        logmsg(d < 40.f ? "OK" : "WARN", "traffic: the car's place agrees within %.0f m", (double)d);
    }
    unsigned long dt = now - gw.seen;
    int fresh = !gw.seen || dt > 1500ul || !dt;
    float x = at[0] - gw.at[0], y = at[1] - gw.at[1];
    d = gw_len(x, y);
    gw.v = fresh ? 0.f : d / ((float)dt / 1000.f);
    if (gw.v > 160.f) gw.v = 0.f; /* moved by the game */
    if (gw.v >= 2.f) { gw.dir[0] = x / d; gw.dir[1] = y / d; }
    memcpy(gw.at, at, 12);
    gw.seen = now;
    if (gw.v >= 2.f) {
        if (sc_call(gw.near, (uint64_t[10]){ me.a, me.b, sc.base + SC_ARGS + 16 }, NULL)) return;
        gw_list();
    }
    near = gw.v * 3.f < 25.f ? 25.f : gw.v * 3.f > 120.f ? 120.f : gw.v * 3.f; /* Make Way's, for those that cross */
    range = gw.v * 5.f < 40.f ? 40.f : gw.v * 5.f > 170.f ? 170.f : gw.v * 5.f; /* the user wants them to move earlier (2026-12-29) */
    if (rd(sc.pid, sc.base + 0x0dbf7fe0, &s, 8) || !s || rd(sc.pid, s + 0x2c0, v, 16) || !v[0] || v[1] < 0x80 || v[1] > 0x10000) return;
    for (int i = 0; i < 400; i++) {
        struct gw_car *c = NULL, *old = NULL;
        if (rd(sc.pid, v[0] + i * v[1], b, sizeof b)) continue;
        if (!b[1] || b[1] == gw.mine || gw_place(b[1], &id, at)) continue;
        x = at[0] - gw.at[0]; y = at[1] - gw.at[1]; d = at[2] - gw.at[2];
        if (x * x + y * y > 180.f * 180.f) continue;
        cars++;
        for (int k = 0; k < GW_N; k++) {
            if (gw.c[k].obj == b[1] && gw.c[k].id == id) { c = &gw.c[k]; break; }
            if (!gw.c[k].on && (!old || (long)(gw.c[k].seen - old->seen) < 0)) old = &gw.c[k];
        }
        if (!c) {
            if (!(c = old)) continue;
            memset(c, 0, sizeof *c);
            c->obj = b[1]; c->id = id;
        } else {
            if (c->seen == now) continue; /* two blocks for one car */
            float mx = at[0] - c->at[0], my = at[1] - c->at[1], m = gw_len(mx, my), t = (float)(now - c->seen) / 1000.f;
            c->v = t > .1f && t < 1.5f ? m / t : 0.f;
            c->twice = t > .1f && t < 1.5f;
            if (c->v > 160.f) c->v = 0.f;
            if (c->v >= 1.f) { c->go[0] = mx / m; c->go[1] = my / m; }
        }
        memcpy(c->at, at, 12);
        c->seen = now;
        float along = x * gw.dir[0] + y * gw.dir[1];
        if (!c->twice && !c->on) continue;
        if (!c->on && gw_nose(c->obj, c->go) && c->go[0] == 0.f && c->go[1] == 0.f && x * x + y * y < 90.f * 90.f) { /* else as it was seen to move */
            struct ent e;
            uint32_t fn = gw_ahead();
            float f[2];
            if (fn && !gw_known(c->obj, &e) && !sc_ent(fn, e, 0, b)) { memcpy(f, b, 8); if ((d = gw_len(f[0], f[1])) > .3f && d < 1.1f) { c->go[0] = f[0] / d; c->go[1] = f[1] / d; } }
            if (c->go[0] == 0.f && c->go[1] == 0.f) { gw.blind++; memcpy(c->go, gw.dir, 8); } /* taken as going your way */
            d = at[2] - gw.at[2];
        }
        float side = x * gw.dir[1] - y * gw.dir[0], same = c->go[0] * gw.dir[0] + c->go[1] * gw.dir[1];
        int in = along >= -6.f && along <= range && side < 9.f && side > -9.f; /* the limits to the side are Make Way's */
        ahead += in;
        if (in && gw.v >= 8.f && along > 5.f && side < 2.8f && side > -2.8f && same > .3f && c->v < gw.v + 1.f && d < 5.f && d > -5.f) fp_flash(car, now);
        if (c->on) { if (rest ? gw_free(c, now) : gw_keep(c, along, now)) return; continue; }
        if (rest) continue;
        if (asked >= 3 || gw.on >= GW_MOST || gw.v < 4.f || (c->go[0] == 0.f && c->go[1] == 0.f) || (c->free && (long)(now - c->free) < 0)) continue;
        float lat = c->go[0] * gw.dir[1] - c->go[1] * gw.dir[0]; /* one that is about to cross your way: at least 30 degrees towards it, 4 to 40 m beside it */
        int cross = !(in && (same >= .3f || same <= -.3f)) && (lat >= .5f || lat <= -.5f) && along >= 0.f && along <= near && side * lat < 0.f && side < 40.f && side > -40.f && (side >= 4.f || side <= -4.f);
        if (!in && !cross) continue;
        if (along > near && (asked >= 2 || gw.on >= GW_FAR)) continue;
        if (d > 5.f || d < -5.f) { gw.high++; continue; }
        if (cross) { asked++; gw_ask(c, me, 2, side, now); if (sc.lost) return; continue; }
        if (!(same >= .3f || (same <= -.3f && along >= 0.f))) { gw.cross++; continue; }
        asked++;
        gw_ask(c, me, same < 0.f, side, now);
        if (sc.lost) return;
    }
    if (gw.v >= 4.f && gw.said < 900 && ++gw.said % 15 == 0) logmsg("INFO", "traffic: %d cars around you (%d in the game's own list), %d ahead; so far %d asked, %d made room, %d without an id, %d without a driver, %d left alone, %d calls without an answer, %d looks at one going another way, %d on another level, %d without a direction, %d with you in it", cars, gw.listed, ahead, gw.asked, gw.room, gw.shy, gw.empty, gw.no, gw.mute, gw.cross, gw.high, gw.blind, gw.mine2);
    for (int i = 0; i < GW_N; i++) if (gw.c[i].on && gw.c[i].seen != now && gw_free(&gw.c[i], now)) return; /* gone, or far behind */
}
/* give_way=2: the player drives */
static void gw_own(uint32_t pid, uint64_t base, unsigned long now) {
    static unsigned long next;
    struct ent me, car;
    int c;
    if (next && (long)(now - next) < 0 && next - now < 5000ul) return;
    next = now + 400ul;
    if (sc_open(pid, base)) return;
    if ((c = sc_car(&me, &car)) < 0 || (!c && (c = sc_drives(me, car) - 1) < -1)) { next = now + 3000ul; return; } /* paused, or loading */
    if (c) { next = now + 1200ul; gw_quiet(now); return; } /* on foot, or a passenger */
    gw_look(me, car, now);
}
