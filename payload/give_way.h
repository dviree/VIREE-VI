/* Traffic makes way for the player's car (newer game update). The idea and its measures from Make Way by nilszh and SirenMod by
 * Doffo-1 (both MIT); that a car aside keeps its speed and stays there until it is passed: PartnerDrive's notes by kazby.
 * Cars are followed by reading only: place now and at the look before = speed and direction. One ahead in the way gets a
 * task to drive 2.5 m to the side (its own driver, the game's TASK_VEHICLE_DRIVE_STRAIGHT_TO_POINT), and after it is
 * passed its driver is sent back into the traffic. Only ordinary street cars: no police, no story, no player. */
#define GW_STRAIGHT 0x06c50ad0u
#define GW_ID_STRAIGHT 0x69a0f5d6f7600d04ull
#define GW_ID_NEAR 0x05def27d30079634ull /* GET_PED_NEARBY_VEHICLES: gives the cars around the player their Entity */
#define GW_ID_POP 0x492847a4521d779dull  /* GET_ENTITY_POPULATION_TYPE */
#define GW_FROM 0x06a00000u
#define GW_TO 0x07000000u
#define GW_N 96
#define GW_MOST 10
struct gw_car {
    uint64_t obj;
    uint32_t id;
    unsigned long seen, since, free;
    struct ent car, drv;
    float at[3], go[2], v, from[2], dir[2], lead, done, home, side;
    int on, moved, onc;
};
static struct {
    uint32_t pid, near, pop;
    int in, asked, room, back, no, on, said, told; /* in: 1 = ready, -1 = not in this game */
    unsigned long next, seen;
    uint64_t mine;
    float at[3], dir[2], v;
    struct gw_car c[GW_N];
} gw;

/* a script function by the id its own code holds: back from there to where it begins */
static uint32_t gw_start(uint32_t at) {
    uint8_t b[0x1000];
    uint32_t from = (at - 0xff0) & ~15u;
    if (rd(sc.pid, sc.base + from, b, at - from)) return 0;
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
static float gw_len(float x, float y) { float d = x * x + y * y; __asm__("sqrtss %0, %0" : "+x"(d)); return d; }

/* on to the point ahead, on the same line beside its old one */
static int gw_go(struct gw_car *c, float z) {
    float d = c->done + c->lead, q[4] = { c->from[0] + c->dir[0] * d + c->dir[1] * 2.5f * c->side, c->from[1] + c->dir[1] * d - c->dir[0] * 2.5f * c->side, z, 0.f };
    uint64_t w[2];
    memcpy(w, q, 16);
    return sc_call(GW_STRAIGHT, (uint64_t[10]){ c->drv.a, c->drv.b, c->car.a, c->car.b, w[0], w[1], sc_f(c->onc ? (c->home * .3f < 3.f ? 3.f : c->home * .3f) : c->home), sc_f(2.f), 0, 0 }, NULL);
}
/* back into the traffic. -1 = the game does not answer now */
static int gw_free(struct gw_car *c, unsigned long now) {
    uint64_t r[2];
    if (ln_obj(c->car) == c->obj) { /* else the car is gone */
        if (sc_ent(SC_SEAT, c->car, 0xffffffffu, r)) return -1;
        if (r[0] == c->drv.a && r[1] == c->drv.b) {
            if (sc_call(SC_WANDER, (uint64_t[10]){ c->drv.a, c->drv.b, c->car.a, c->car.b, sc_f(c->onc && c->home < 10.f ? 10.f : c->home), 0x104083, 0 }, NULL)) return -1;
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
    return *kind >= 1 && *kind <= 6 && *kind != 3; /* 3 = patrols */
}
static void gw_ask(struct gw_car *c, uint64_t task, struct ent me, struct ent car, int onc, float side, unsigned long now) {
    static uint32_t w[0x400 / 4];
    uint64_t mine[3] = { me.a, car.a, gw.mine }, r[2];
    uint32_t kind = 99;
    const char *why = NULL;
    int k;
    c->free = now + 10000ul; /* one that is no good now: not asked again at once */
    if (rd(sc.pid, task, w, sizeof w) || memcmp(w + 4, &c->obj, 8)) return;
    if (!(w[0x140 / 4] & 0x80)) why = "does not drive by the lights";
    for (k = 4; k < 0x100 - 1 && !why; k += 2)
        for (int q = 0; q < 3; q++) if (mine[q] > 0xffff && !memcmp(w + k, &mine[q], 8)) why = "is after you";
    if (!why) {
        if (gw_ent(c->obj, &c->car)) { c->free = now + 800ul; return; }
        if ((k = gw_street(c->car, &kind)) < 0) return;
        if (!k) why = "no street car";
        else {
            if (sc_ent(SC_SEAT, c->car, 0xffffffffu, r) || !r[0] || r[0] == me.a) return;
            c->drv.a = r[0]; c->drv.b = r[1];
            if ((k = gw_street(c->drv, &kind)) < 0) return;
            if (!k) why = "no street driver";
        }
    }
    if (why) {
        if (gw.no++ < 12) logmsg("INFO", "traffic: left alone: %s (kind %u, style 0x%08x)", why, kind, w[0x140 / 4]);
        return;
    }
    c->onc = onc; c->home = c->v; c->moved = 0; c->done = 0.f;
    memcpy(c->from, c->at, 8); memcpy(c->dir, c->go, 8);
    c->lead = c->v * 1.6f < 15.f ? 15.f : c->v * 1.6f > (onc ? 30.f : 90.f) ? (onc ? 30.f : 90.f) : c->v * 1.6f;
    c->side = onc || side > -1.5f ? 1.f : -1.f;
    /* counted before the call: one without an answer may have gone through */
    c->on = 1; c->since = now; gw.on++;
    k = gw_go(c, c->at[2]);
    if (gw.asked++ < 12) logmsg(k ? "WARN" : "OK", "traffic: %s, %.0f m ahead, %.0f km/h (you %.0f): to the %s%s", onc ? "oncoming" : "a car", (double)ad_dist(c->at, gw.at), (double)c->v * 3.6, (double)gw.v * 3.6,
                                c->side > 0.f ? "right" : "left", k ? ": no answer" : "");
}
/* one that was asked: further along its line, or back. -1 = no answer */
static int gw_keep(struct gw_car *c, float along, unsigned long now) {
    float x = c->at[0] - c->from[0], y = c->at[1] - c->from[1], f = x * c->dir[0] + y * c->dir[1], s = (x * c->dir[1] - y * c->dir[0]) * c->side;
    if (s >= 1.7f && !c->moved) { c->moved = 1; gw.room++; }
    if (along < -8.f || now - c->since > (c->moved || c->onc ? 10000ul : 4500ul)) return gw_free(c, now);
    if (c->onc) return 0;
    if (s > 4.5f || s < -1.25f || f < c->done - 1.f || (!c->moved && f > c->lead * 1.8f) || c->dir[0] * gw.dir[0] + c->dir[1] * gw.dir[1] < .7f) return gw_free(c, now);
    if (f - c->done >= c->lead / 8.f) { c->done = f; return gw_go(c, c->at[2]); }
    return 0;
}
/* all of them back: nobody drives here any more. 0 = done */
static void gw_quiet(unsigned long now) {
    if (!gw.on && !gw.asked && !gw.no) return;
    if ((long)(now - gw.next) < 0) return;
    gw.next = now + 400ul;
    for (int i = 0; i < GW_N; i++) if (gw.c[i].on && gw_free(&gw.c[i], now)) return; /* paused: later */
    logmsg("INFO", "traffic: %d asked, %d made room, %d sent back into the traffic, %d left alone", gw.asked, gw.room, gw.back, gw.no);
    gw.asked = gw.room = gw.back = gw.no = gw.on = 0;
    gw.seen = 0;
    memset(gw.c, 0, sizeof gw.c);
}
static void gw_look(struct ent me, struct ent car, unsigned long now) {
    uint64_t s = 0, v[2], b[16], task;
    float at[3], d, range;
    uint32_t id;
    int asked = 0, cars = 0, ahead = 0;
    if (gw.pid != sc.pid) { memset(&gw, 0, sizeof gw); gw.pid = sc.pid; }
    if ((long)(now - gw.next) < 0 || gw_open() < 0) return;
    gw.next = now + 350ul;
    gw.mine = ln_obj(car);
    if (gw_place(gw.mine, &id, at)) return;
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
    if (gw.v >= 2.f && sc_call(gw.near, (uint64_t[10]){ me.a, me.b, sc.base + SC_ARGS + 16 }, NULL)) return;
    range = gw.v * 3.f < 25.f ? 25.f : gw.v * 3.f > 120.f ? 120.f : gw.v * 3.f;
    if (rd(sc.pid, sc.base + 0x0dbf7fe0, &s, 8) || !s || rd(sc.pid, s + 0x2c0, v, 16) || !v[0] || v[1] < 0x80 || v[1] > 0x10000) return;
    for (int i = 0; i < 400; i++) {
        struct gw_car *c = NULL, *old = NULL;
        int32_t n = -1;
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
            if (c->v > 160.f) c->v = 0.f;
            if (c->v >= 1.f) { c->go[0] = mx / m; c->go[1] = my / m; }
        }
        memcpy(c->at, at, 12);
        c->seen = now;
        float along = x * gw.dir[0] + y * gw.dir[1], side = x * gw.dir[1] - y * gw.dir[0], same = c->go[0] * gw.dir[0] + c->go[1] * gw.dir[1];
        ahead += along >= 4.f && along <= range && side < 7.f && side > -7.f;
        if (c->on) { if (gw_keep(c, along, now)) return; continue; }
        if (asked >= 3 || gw.on >= GW_MOST || gw.v < 4.f || c->v < 1.f || (c->free && (long)(now - c->free) < 0) || along < 4.f || along > range || d > 5.f || d < -5.f) continue;
        if (side > 7.f || side < -7.f || !(same >= .7f || (same <= -.7f && side > -3.5f && side < 3.5f)) || (same > 0.f && c->v > gw.v + 3.f)) continue;
        if (!b[15] || rd(sc.pid, b[15] + 0x10, &n, 4) || n < 0 || n > 15 || rd(sc.pid, b[15] + 0x20 + 8 * n, &task, 8) || !task) continue;
        asked++;
        gw_ask(c, task, me, car, same < 0.f, side, now);
        if (sc.lost) return;
    }
    if (gw.v >= 4.f && gw.said < 60 && ++gw.said % 15 == 0) logmsg("INFO", "traffic: %d cars around you, %d ahead, %d asked so far", cars, ahead, gw.asked);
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
