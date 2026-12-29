/* rubber.h - the others in a race get no help (newer game update). The idea is No Rubberbanding's (GPL-3: nothing of its code is here).
 * The game's scripts hold on to who drives ahead or behind: a switch for all, more power, a higher top speed, and a car that is
 * left far behind is put back near you. In a race the switch is turned off, and the cars of the race get their usual power and top
 * speed. Your own car and the ordinary traffic are left alone.
 * race_difficulty: how fast they may be: a part of the top speed their car is built for, and as much less or more pull (NR_TOP). Both
 * stay in the car once set. NR_POWER does not (it counts for one frame), so it is no help here.
 */
#define NR_ON 0x0c922140u    /* the switch: _RACE_SET_GLOBAL_RUBBER_BANDING sets it, _RACE_CLEAR_... takes it away */
#define NR_CLEAR 0x06cf0d10u
#define NR_MAX 0x06cc9aa0u   /* SET_VEHICLE_MAX_SPEED: m/s, 0 = none */
#define NR_TOP 0x06cbf030u   /* MODIFY_VEHICLE_TOP_SPEED: percent more */
#define NR_POWER 0x06cd4af0u /* SET_VEHICLE_CHEAT_POWER_INCREASE: 1 = as built */
#define NR_EST 0x06cd0b60u   /* GET_VEHICLE_ESTIMATED_MAX_SPEED */
#define NR_WARP 0x06cc52b0u  /* REMOVE_VEHICLE_STUCK_CHECK */
#define NR_LAW 0x06cc4a70u   /* is it a car of the law */
extern volatile float g_own_chase; /* own.h */
#define NR_N 32
#define NR_LEAST 58.f        /* 209 km/h: Easy is 130 */
#define NR_MOST 90.f         /* 324 km/h: Easy is 200 */
#define NR_LEVELS 5
#define NR_NORMAL 3
static const struct { const char *name; float most, pull; } NR_L[NR_LEVELS] = {
    { "Very Easy", .5f, -25.f }, { "Easy", .62f, -15.f }, { "Medium", .8f, -5.f }, { "Normal", 1.05f, 0.f }, { "Hard", 1.15f, 10.f } };
static struct {
    uint32_t pid;
    int in, on, n, turn, cars, off, mute, from, seen, script, told, said, ranks; /* seen, script: in this round through the list; vehicles near, and those of a script */
    unsigned long next, race;
    struct { uint64_t obj; struct ent e; int state, lvl, went, side; float max, est, p[2]; unsigned long again; } c[NR_N]; /* state: 0 new, 1 held, -1 not one of them */
} nr;

/* is there a race? Read only: nothing is asked of the game outside of one */
static int nr_race(uint32_t pid, uint64_t base, uint8_t *on) {
    uint64_t m = 0, s = 0;
    int32_t n = 0;
    uint8_t kind = 0;
    *on = 0;
    if (rd(pid, base + NR_ON, on, 1)) return 0;
    if (*on == 1) return 1;
    *on = 0;
    if (rd(pid, base + RC_ROUTES, &m, 8) || !m || rd(pid, m + 0x30, &s, 8) || !s) return 0;
    s += RC_SLOT;
    return !rd(pid, s + 0x10, &n, 4) && n > 1 && n <= RC_MOST && !rd(pid, s + RC_KIND, &kind, 1) && kind == 3;
}
static int nr_open(void) {
    if (nr.in) return nr.in;
    nr.in = sc_is(NR_CLEAR, 0x16b, 0xfddb022b453e91adull) && sc_is(NR_MAX, 0xbe, 0xd264ee6c33562751ull) && sc_is(NR_TOP, 0xe4, 0x8b353295ca526c73ull) &&
            sc_is(NR_POWER, 0x123, 0xad41e5e73182066bull) && sc_is(NR_WARP, 0x471, 0x52d51748927c61ddull) && sc_is(NR_LAW, 0x157, 0x1a222320871fded3ull) ? 1 : -1;
    logmsg(nr.in > 0 ? "OK" : "WARN", nr.in > 0 ? "fair races: the others get no help" : "fair races: a function is not where it was: the game does as it likes");
    return nr.in;
}
/* -1 = the game does not answer now */
static int nr_hold(int i, struct ent me, unsigned long now) {
    uint64_t r[2];
    float v;
    if (!nr.c[i].state) {
        if (gw_known(nr.c[i].obj, &nr.c[i].e)) { nr.mute++; nr.c[i].again = now + 3000ul; return 0; }
        if (sc_ent(SC_SEAT, nr.c[i].e, 0xffffffffu, r)) return -1;
        if (!r[0]) { nr.c[i].again = now + 5000ul; return 0; }
        if (r[0] == me.a && r[1] == me.b) { /* both halves: others can have the same first one */ nr.c[i].state = -1; return 0; }
        if (sc_ent(NR_LAW, nr.c[i].e, 0, r)) return -1;
        if ((uint32_t)r[0] & 1) { nr.c[i].state = -1; return 0; }
        if (sc_ent(NR_EST, nr.c[i].e, 0, r)) return -1;
        memcpy(&v, r, 4);
        /* what the game says is far off at times (the console, v2.0.114: 113 to 177 km/h, then 309 to 551, for the cars of one race: held to 70 km/h they
         * were in everybody's way) */
        nr.c[i].est = !(v >= 12.f) || v >= 200.f ? 0.f : v < NR_LEAST ? NR_LEAST : v > NR_MOST ? NR_MOST : v;
        if (sc_ent(NR_WARP, nr.c[i].e, 0, NULL)) return -1;
        nr.c[i].lvl = -1;
    }
    int l = (int)g_rival;
    if (nr.c[i].lvl != l) {
        float most = nr.c[i].est * NR_L[l].most;
        if (most > 0.f && sc_ent(NR_MAX, nr.c[i].e, sc_f(most), NULL)) return -1;
        nr.c[i].max = most; nr.c[i].lvl = l;
        if (!nr.c[i].state) nr.cars++;
        nr.c[i].state = 1;
        if (nr.said++ < 60) logmsg("OK", "fair races: car %d of the race: %.0f km/h at most (%s; built for %.0f)", i + 1, (double)most * 3.6, NR_L[l].name, (double)nr.c[i].est * 3.6);
    }
    nr.c[i].again = now + 3000ul;
    if (sc_ent(NR_TOP, nr.c[i].e, sc_f(NR_L[l].pull), NULL) || sc_ent(NR_POWER, nr.c[i].e, sc_f(1.f), NULL)) return -1;
    return 0;
}
/* its own top speed and pull again */
static int nr_back(int i) {
    if (ln_obj(nr.c[i].e) != nr.c[i].obj) return 0;
    return sc_ent(NR_TOP, nr.c[i].e, sc_f(0.f), NULL) || (nr.c[i].max > 0.f && sc_ent(NR_MAX, nr.c[i].e, sc_f(0.f), NULL));
}
/* race.h, on the grid, every 400 ms: are the others off? One that drives in three looks after each other; a jump is a car put in its place */
static int nr_gone(void) {
    int off = 0;
    if (nr.pid != sc.pid) return 0;
    for (int i = 0; i < nr.n; i++) {
        uint32_t id;
        float p[3], d;
        if (nr.c[i].state < 0 || !nr.c[i].obj || gw_place(nr.c[i].obj, &id, p)) continue;
        d = gw_len(p[0] - nr.c[i].p[0], p[1] - nr.c[i].p[1]);
        nr.c[i].went = d > 1.5f && d < 60.f ? nr.c[i].went + 1 : 0;
        nr.c[i].p[0] = p[0]; nr.c[i].p[1] = p[1];
        if (nr.c[i].went >= 3) off = 1;
    }
    return off;
}
/* race.h, in a race, every 800 ms: who of them is ahead of us along the course and who behind, up to 1500 m each way; one that got further away stays
 * where it was seen last. AutoDrive V drives harder for it (g_own_chase). fresh: a new race */
static void nr_rank(int fresh) {
    static int was;
    int ahead = 0, behind = 0;
    if (fresh) { for (int i = 0; i < NR_N; i++) nr.c[i].side = 0; was = -1; g_own_chase = 0.f; return; }
    if (nr.pid != sc.pid || rc.n < 2) { g_own_chase = 0.f; return; }
    for (int i = 0; i < nr.n; i++) {
        uint32_t id;
        float p[3], least = 40.f, off = 0.f;
        int side = 0;
        if (nr.c[i].state > 0 && ln_obj(nr.c[i].e) == nr.c[i].obj && !gw_place(nr.c[i].obj, &id, p)) {
            for (int way = 1; way >= -1; way -= 2) {
                float len = 0.f;
                for (int k = rc.at, j = 0; j < (rc.round ? rc.n / 2 : rc.n) && len < 1500.f; j++) {
                    float d = gw_len(rc.p[RC(k)][0] - p[0], rc.p[RC(k)][1] - p[1]);
                    int to = k + way;
                    if (d < least) { least = d; off = way * len; side = 1; }
                    if (to < 0 || to >= rc.n) { if (!rc.round) break; to = to < 0 ? rc.n - 1 : 0; }
                    len += gw_len(rc.p[RC(to)][0] - rc.p[RC(k)][0], rc.p[RC(to)][1] - rc.p[RC(k)][1]);
                    k = to;
                }
            }
            if (side && (off > 6.f || off < -6.f)) nr.c[i].side = off > 0.f ? 1 : -1;
        }
        ahead += nr.c[i].side > 0; behind += nr.c[i].side < 0;
    }
    g_own_chase = !ahead ? 0.f : behind ? .5f : 1.f;
    if (was != ahead * 100 + behind) {
        was = ahead * 100 + behind;
        if (nr.ranks++ < 60) logmsg("INFO", "race: %d ahead, %d behind%s", ahead, behind, !ahead ? "" : behind ? ": a little harder" : ": last, so harder");
    }
}
static void nr_tick(uint32_t pid, uint64_t base, unsigned long now) {
    uint8_t on;
    uint32_t id, pop;
    uint32_t h[2] = { 0, 0 };
    uint64_t s = 0, pool = 0, o, mine;
    struct ent me, car;
    float at[3], p[3];
    if (nr.pid != pid) { memset(&nr, 0, sizeof nr); nr.pid = pid; }
    if ((long)(now - nr.next) < 0 && nr.next - now < 5000ul) return;
    nr.next = now + 500ul;
    if (nr.in < 0) return;
    int want = g_fair || g_rival != NR_NORMAL;
    if (want && nr_race(pid, base, &on)) nr.race = now;
    else {
        if (!nr.on || (want && now - nr.race < 5000ul)) return; /* between two courses */
        if (sc_open(pid, base)) return;
        for (int i = 0; i < nr.n; i++) if (nr.c[i].state > 0) { /* its own again, one in each look */
            if (nr_back(i)) return;
            nr.c[i].state = -1;
            return;
        }
        logmsg("INFO", "fair races: over: %d cars held, the help for all turned off %d times, %d times without an id", nr.cars, nr.off, nr.mute);
        nr.on = nr.n = nr.cars = nr.off = nr.mute = nr.from = nr.seen = nr.script = nr.said = 0;
        return;
    }
    if (sc_open(pid, base) || nr_open() < 0) return;
    int c = sc_car(&me, &car);
    if (c < 0) nr.next = now + 1500ul; /* paused */
    if (c) return;
    nr.on = 1;
    if (on) {
        if (sc_call(NR_CLEAR, (uint64_t[10]){ 0 }, NULL)) return;
        if (!nr.off++) logmsg("OK", "fair races: the game's help for the others was on: turned off");
    }
    mine = ln_obj(car);
    /* the game's list of all vehicles (give_way.h: gw_behind), a part of it in each look; new ones into ours. Up to v2.0.74: those with a driver's
     * block, and in a race on the console none of a script was among them */
    if (gw_place(mine, &id, at) || rd(sc.pid, sc.base + GW_POOLS + 8 * 2, &pool, 8) || !pool || rd(sc.pid, pool, &s, 8) || !s || rd(sc.pid, pool + 8, h, 8) || h[0] < 0x100 || h[0] >= 0x8000 ||
        !h[1] || h[1] > 4096 || s + (uint64_t)(id & 0x1ffff) * h[0] != mine) {
        if (!nr.told++) logmsg("WARN", "fair races: the game's list of vehicles is not where it was");
        return;
    }
    for (uint32_t i = (uint32_t)nr.from, e = i + 350; i < h[1] && i < e; i++) {
        int k = 0;
        nr.from = (int)i + 1;
        o = s + (uint64_t)i * h[0];
        if (o == mine || rd(sc.pid, o + 0x9c, &id, 4) || (id & 0x3fffff) != (0x40000 | i) || gw_place(o, &id, p) || gw_len(p[0] - at[0], p[1] - at[1]) > 450.f) continue;
        nr.seen++;
        if (rd(sc.pid, o + 0xe8, &pop, 4) || (pop & 0x380000) != 0x180000) continue; /* of a script, as a race's cars are */
        nr.script++;
        for (; k < nr.n && nr.c[k].obj != o; k++) ;
        if (k < nr.n) continue;
        for (k = 0; k < nr.n; k++) if (nr.c[k].state > 0 ? ln_obj(nr.c[k].e) != nr.c[k].obj : nr.n == NR_N && nr.c[k].state < 0) break; /* a place that is free again */
        if (k == NR_N) break;
        memset(&nr.c[k], 0, sizeof nr.c[k]);
        nr.c[k].obj = o;
        if (k == nr.n) nr.n++;
    }
    if (nr.from >= (int)h[1]) { /* once round */
        if (nr.told < 200 && nr.told++ % 10 == 0) logmsg("INFO", "fair races: %d vehicles near, %d of a script, %d held", nr.seen, nr.script, nr.cars);
        nr.from = nr.seen = nr.script = 0;
    }
    for (int i = 0; i < nr.n; i++) { /* one in each look: a call takes a frame of the game */
        int k = (nr.turn + i) % nr.n;
        if (nr.c[k].state < 0 || (nr.c[k].again && (long)(now - nr.c[k].again) < 0)) continue;
        if (nr.c[k].state > 0 && ln_obj(nr.c[k].e) != nr.c[k].obj) { nr.c[k].state = -1; nr.c[k].obj = 0; continue; }
        nr.turn = k + 1;
        nr_hold(k, me, now);
        return;
    }
}
/* this ELF ends */
static void nr_off(uint32_t pid) {
    if (nr.pid != pid || !nr.on) return;
    for (int i = 0; i < nr.n; i++) if (nr.c[i].state > 0 && nr_back(i)) break;
    memset(&nr, 0, sizeof nr);
}
