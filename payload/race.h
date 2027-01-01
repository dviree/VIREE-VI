/* race.h - Auto Drive in a race: along the race's own course (newer game update).
 * The game keeps its routes in slots; 0 is the player's waypoint, 1 the mission's. A race's course is in slot 1 as a route of kind 3
 * (through points; after sephirods' Coil FSD, MIT, whose radar leaves such a one out). The slots are only read. The car is sent to a
 * point of the course some seconds ahead, and to the next before it gets there.
 */
#define RC_ROUTES 0x0e6876b0u /* +0x30 = the slots, as GET_POINTS_COUNT_OF_ROUTE_IN_GPS_SLOT and GET_POINT_OF_ROUTE_IN_GPS_SLOT read them */
#define RC_SLOT 0x2fb90u
#define RC_KIND 0x2f990u
#define RC_MOST 2559

static struct {
    int n, at, back, round, kind, moved, turns, off, goal, laps; uint32_t sum, type;
    int astray, found;
    unsigned long look, sent, gone, asked, slow;
    int fw, on, away; float held; /* follow: the way he is asked (rc_follow), whether he has been on the course since, looks beside it, metres on it */
    float p[RC_MOST][2], z[RC_MOST];
} rc;

static struct { uint32_t pid; int in, way, lost, held, away, again; } gr; /* Race AI, racers.h */

/* the course. Number of points; 0 = there is none; -1 = cannot be read now */
static int rc_read(void) {
    static float b[RC_MOST][4];
    uint64_t m = 0, s = 0;
    int32_t n = 0;
    uint8_t kind = 0;
    float e[3][4];
    uint32_t sum = 2166136261u;
    if (rd(sc.pid, sc.base + RC_ROUTES, &m, 8) || !m || rd(sc.pid, m + 0x30, &s, 8) || !s) return -1;
    s += RC_SLOT;
    if (rd(sc.pid, s + 0x10, &n, 4)) return -1;
    if (n < 2 || n > RC_MOST) return 0;
    rd(sc.pid, s + RC_KIND, &kind, 1);
    if (rd(sc.pid, s + 0xa0, e[0], 16) || rd(sc.pid, s + 0xa0 + 16ull * (uint32_t)(n / 2), e[1], 16) || rd(sc.pid, s + 0xa0 + 16ull * (uint32_t)(n - 1), e[2], 16)) return -1;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 8; k++) sum = (sum ^ ((uint8_t *)e[i])[k]) * 16777619u;
    sum = (sum ^ (uint32_t)n) * 16777619u;
    if (rc.n && sum == rc.sum) return rc.n;
    for (int i = 0; i < n; i += 256) if (rd(sc.pid, s + 0xa0 + 16ull * (uint32_t)i, b[i], (size_t)(n - i < 256 ? n - i : 256) * 16)) return -1;
    for (int i = 0; i < n; i++) if (!__builtin_isfinite(b[i][0]) || !__builtin_isfinite(b[i][1]) || !__builtin_isfinite(b[i][2])) return -1;
    for (int i = 0; i < n; i++) { rc.p[i][0] = b[i][0]; rc.p[i][1] = b[i][1]; rc.z[i] = b[i][2]; }
    rc.n = n; rc.sum = sum; rc.kind = kind; rc.at = -1;
    /* A course that ends where it begins is driven round and round: the grid stands before the line, so the end of the list is the start of
     * the lap (the console, v2.0.99: at 472 of 510 on the grid, sent to 509 and then 440 m off the course) */
    float all = 0.f;
    for (int i = 1; i < n && all < 1000.f; i++) all += gw_len(rc.p[i][0] - rc.p[i - 1][0], rc.p[i][1] - rc.p[i - 1][1]);
    rc.round = all > 800.f && gw_len(rc.p[0][0] - rc.p[n - 1][0], rc.p[0][1] - rc.p[n - 1][1]) < 40.f;
    return n;
}
#define RC(i) (rc.back ? rc.n - 1 - (i) % rc.n : (i) % rc.n) /* on a round course i may be past the end: the next lap */
/* Which way a course goes, told by the car on its grid and kept: started again in the middle of a race, a car that had spun read it backwards, and the
 * Race AI, first by then, was taken off as "beside the course" (the console, v2.0.128) */
static struct { uint32_t sum; int back; } rc_knows[8];
static int rc_known(void) { for (int i = 0; i < 8; i++) if (rc_knows[i].sum == rc.sum) return rc_knows[i].back; return -1; }
static void rc_learn(void) {
    static int next;
    for (int i = 0; i < 8; i++) if (rc_knows[i].sum == rc.sum) { rc_knows[i].back = rc.back; return; }
    rc_knows[next].back = rc.back; rc_knows[next].sum = rc.sum; next = (next + 1) % 8;
}
static int rc_dir(float dir[2]) { uint64_t r[2]; uint32_t fn = gw_ahead(); if (!fn) return 0; if (sc_ent(fn, ad.car, 0, r)) return -1; memcpy(dir, r, 8); return 1; }
/* where on it the car is. A course can cross itself and come back to its start: only a stretch ahead of the last place is looked at */
static float rc_place(const float at[4], const float dir[2]) {
    int from = rc.at < 0 ? 0 : rc.at, best = from, end = rc.round && rc.at >= 0 ? from + rc.n : rc.n;
    float least = 1e9f, len = 0.f;
    if (rc.at < 0) { /* new: which way does it go? as the car points, on the stretch next to it */
        float side = 0.f;
        for (int i = 0; i + 1 < rc.n; i++) {
            float x = rc.p[i][0] - at[0], y = rc.p[i][1] - at[1], d = gw_len(x, y), gx = rc.p[i + 1][0] - rc.p[i][0], gy = rc.p[i + 1][1] - rc.p[i][1];
            if (d < least - .01f) { least = d; side = gx * dir[0] + gy * dir[1]; }
        }
        int k = rc_known();
        rc.back = k >= 0 ? k : side < 0.f;
        least = 1e9f;
    }
    for (int i = from; i < end && len < 400.f; i++) {
        const float *q = rc.p[RC(i)];
        float d = gw_len(q[0] - at[0], q[1] - at[1]);
        if (d < least) { least = d; best = i; }
        if (rc.at >= 0 && i + 1 < end) len += gw_len(rc.p[RC(i + 1)][0] - q[0], rc.p[RC(i + 1)][1] - q[1]);
    }
    if (best >= rc.n) { best -= rc.n; rc.goal -= rc.n; if (rc.laps++ < 20) logmsg("INFO", "race: over the line, round again"); }
    rc.at = best;
    return least;
}
/* the point to send it to: far, as the game's driver slows down for the end of its way, but not so far that there is a shorter way than the course */
static int rc_ahead(const float at[4], float v) {
    float want = v * 14.f < 500.f ? 500.f : v * 14.f > 1200.f ? 1200.f : v * 14.f, len = 0.f;
    int i = rc.at, end = rc.round ? rc.at + rc.n : rc.n;
    for (; i + 1 < end && len < want; i++) {
        const float *p = rc.p[RC(i)], *q = rc.p[RC(i + 1)];
        len += gw_len(q[0] - p[0], q[1] - p[1]);
        if (len > 200.f && gw_len(q[0] - at[0], q[1] - at[1]) < .85f * len) return i + 1;
    }
    return i;
}
/* ---- the type Follow along the race's line by itself (asked for by the user, 2026-12-29) ----
 * The driving flag 0x4000000 lets the game's driver follow the route on the map; better-driving (sephirods, MIT) does it with a mission's too, and a
 * race's course is one. 2: the cruise task with that flag and Follow's own ones, which needs no goal. 1: Jason's driving with that flag, and a goal so far
 * ahead that he never slows down for it. 0: from one point of the course to the next, as Jason. When it leaves the course the next way takes over at once;
 * one that failed in two races isn't tried again until this ELF is started anew. */
#define FW_FAR 3000.f
#define FW_OFF 25.f
static int g_fw_bad[3];
static int rc_ended(void) { return rc.moved && rc.turns > 4 && rc.n > 40 && (rc.at > rc.n - 1 - rc.n / 20 || rc.at < rc.n / 20); } /* by the line, after a lap */
static int rc_follow(void) { return ad.type == AD_FOLLOW && !ad.wants ? rc.fw : 0; }
static void rc_way(void) { rc.fw = g_fw_bad[2] < 2 ? 2 : g_fw_bad[1] < 2 ? 1 : 0; rc.on = rc.away = 0; rc.held = 0.f; }
static float rc_len(int i, int e) { float l = 0.f; for (; i < e; i++) l += gw_len(rc.p[RC(i + 1)][0] - rc.p[RC(i)][0], rc.p[RC(i + 1)][1] - rc.p[RC(i)][1]); return l; }
static int rc_far(void) {
    int i = rc.at, end = rc.round ? rc.at + rc.n * 3 / 5 : rc.n;
    for (float len = 0.f; i + 1 < end && len < FW_FAR; i++) len += rc_len(i, i + 1);
    return i;
}
static int rc_send(const float at[4], float v, unsigned long now) {
    float to[4];
    int i = rc_follow() || gr_on() ? rc_far() : rc_ahead(at, v), tries = ad.tries;
    to[0] = rc.p[RC(i)][0]; to[1] = rc.p[RC(i)][1]; to[2] = rc.z[RC(i)]; to[3] = 0.f;
    ad_target(to, at);
    ad.tries = tries;
    rc.sent = now; rc.goal = i;
    if (rc.turns++ < 200) logmsg("INFO", "race: %.0f km/h, at %d of %d, on to %d, %.0f m away%s", (double)v * 3.6, rc.at, rc.n, i % rc.n, (double)ad_dist(at, to), rc_follow() == 1 ? ", Jason's driving follows the line" : rc_follow() ? ", follows the line" : "");
    return ad_task();
}
/* does he keep to it? 1 = the next way has taken over */
static int rc_holds(const float at[4], float v, float off, unsigned long now) {
    int w = rc_follow();
    if (!w || ad.own == 2) { rc.on = rc.away = 0; return 0; }
    if (off < 12.f) {
        if (rc.on && rc.held < 1000.f && (rc.held += v * .8f) >= 1000.f) logmsg("OK", "follow: it has kept to the race's line for a kilometre (way %d)", w);
        rc.on = 1; rc.away = 0;
    }
    else if (off > FW_OFF && !ad.hit) rc.away++;
    if (rc.away >= (rc.on ? 3 : 10)) { /* not on it yet, from a grid beside it or after the way before: 8 s to get there */
        g_fw_bad[w]++;
        rc.fw = w == 2 && g_fw_bad[1] < 2 ? 1 : 0; rc.on = rc.away = 0; rc.held = 0.f;
        if (w == 2) ad.ap = 0;
        logmsg("WARN", "follow: way %d left the race's line (%.0f m beside it): %s", w, (double)off, rc.fw ? "Jason's driving follows it now" : "from point to point now");
        rc_send(at, v, now);
        return 1;
    }
    if (w == 2 && now - rc.asked > 3000ul) { /* the game lets go of it at a race's start */
        uint64_t ai; uint32_t p[2];
        rc.asked = now;
        if (ad_kind(ln_task(ad.car, &ai), p) == 0x224) { rc_send(at, v, now); return 1; }
    }
    return 0;
}
/* a race with a course on the map now? */
static int rc_there(void) { rc.n = 0; return rc_read() > 1 && rc.kind == 3; }
/* and is the car at it? Then "to the waypoint" is along the course, whoever drives and whatever mark is still on the map (the console, v2.0.112:
 * Partner Drive (Speed-up) was started three times in a race, and made for a mark from before it) */
static int rc_near(const float at[4]) {
    if (!rc_there()) return 0;
    for (int i = 0; i + 1 < rc.n; i++) {
        float x = rc.p[i + 1][0] - rc.p[i][0], y = rc.p[i + 1][1] - rc.p[i][1], l = x * x + y * y, a = at[0] - rc.p[i][0], b = at[1] - rc.p[i][1], k = l > .01f ? (a * x + b * y) / l : 0.f;
        k = k < 0.f ? 0.f : k > 1.f ? 1.f : k;
        if (gw_len(a - k * x, b - k * y) < 120.f) return 1;
    }
    return 0;
}
/* not where it was looked for: the whole course again. The first time the way that the grid told, as a car can be turning round; then the way it drives */
static int rc_again(const float at[4]) {
    int was = rc.at, back = rc.back, goal = rc.goal, laps = rc.laps, slot = -1;
    float dir[2];
    uint32_t sum = rc.sum;
    if (rc_dir(dir) != 1) return 0;
    if (rc.found++) for (int i = 0; i < 8; i++) if (rc_knows[i].sum == sum) { slot = i; rc_knows[i].sum = 0; }
    rc.at = -1;
    float off = rc_place(at, dir);
    if (off < 30.f) { rc_learn(); logmsg("INFO", "race: found again on the course, at %d of %d, %s", rc.at, rc.n, rc.back ? "read backwards" : "forwards"); return 1; }
    if (slot >= 0) rc_knows[slot].sum = sum;
    rc.at = was; rc.back = back; rc.goal = goal; rc.laps = laps;
    return 0;
}
static int rc_go(const float at[4], unsigned long now) {
    float dir[2] = { 0.f, 1.f };
    rc.n = 0; rc.at = -1;
    if (rc_read() < 2) return 1;
    if (rc_dir(dir) < 0) return -1;
    float off = rc_place(at, dir);
    if (off < 30.f && (rc.at <= rc.n / 20 || rc.at >= rc.n - 1 - rc.n / 20)) rc_learn(); /* the grid */
    rc.astray = rc.found = 0;
    rc.moved = rc.turns = rc.off = rc.laps = 0; rc.gone = 0;
    ad.leads = 0; ad.leadto = 0;
    rc_way();
    nr_rank(1); gr_new();
    { /* in the middle of it: no grid, so standing still is being stuck (a log: 20 s behind a car) */
        float from = 0.f, left = 0.f;
        for (int i = 0; i + 1 < rc.n; i++) {
            float l = gw_len(rc.p[i + 1][0] - rc.p[i][0], rc.p[i + 1][1] - rc.p[i][1]);
            if (i < rc.at) from += l; else left += l;
        }
        rc.moved = from > 150.f && (!rc.round || left > 400.f);
    }
    rc.look = now + 800ul;
    logmsg("INFO", "race: a course of %d points, kind %d, %s, you are %.0f m from it, at %d", rc.n, rc.kind, rc.back ? "read backwards" : "forwards", (double)off, rc.at);
    return rc_send(at, 0.f, now);
}
/* Partner Drive (Speed-up), and Follow: the game's own driving takes a car over that rolls, but in a race it never got one going that stood (the console,
 * v2.0.104 to v2.0.109: 20 s in the middle of Beach Blast, 10 and 19 s on Little Cuba Run's grid; our own driver left that same grid). So
 * ours drives it off, and hands it over at 50 km/h. 1 = handed over in this look */
static int rc_lead(const float at[4], float v, unsigned long now) {
    if (ad.backing || ad.hands) return 0;
    if (ad.lead) {
        if (ad.gave) { /* it cannot: the game's after all */
            ad.lead = ad.wants = ad.gave = 0; ad.nolead = now + 15000ul;
            logmsg("INFO", "race: our own driver cannot drive it off: the game's has to");
            return 0;
        }
        if (v >= 3.f || !rc.moved || ad.own != 2) rc.slow = 0; else if (!rc.slow) rc.slow = now;
        /* ours stands between cars it finds no way round (the console, v2.0.133: 15 s, 6 s after the start): the rivals' driving got a car going that stood */
        int stuck = gr_on() && rc.slow && now - rc.slow > 8000ul;
        if (!stuck && (ad.own != 2 || v < 14.f || (long)(ad.leadto - now) > 0)) return 0;
        if (stuck) logmsg("INFO", "race: our own driver has stood for 8 s");
        rc.slow = 0;
        ad.lead = ad.wants = 0; ad.nolead = now + 5000ul;
        ow_off();
        ad.ap = 0; ad.still = 0; rc.moved = 1;
        logmsg("OK", "race: off at %.0f km/h: %s has it", (double)v * 3.6, ad_who());
        rc_send(at, v, now);
        return 1;
    }
    if (v >= 3.f) { rc.slow = 0; return 0; }
    if (!rc.slow) rc.slow = now;
    /* after a crash he stands still through every try to ask him again (the console, v2.0.122: 6 of them, 27 s), so ours is quick then */
    if (ad.wants || (ad.type != AD_PARTNER && ad.type != AD_FOLLOW) || (long)(now - ad.nolead) < 0 || (rc.moved && now - rc.slow <= (ad.hit || ad.tries ? 700ul : 2500ul))) return 0;
    ad.lead = 1; ad.gave = 0; ad.wants = AD_OWN; ad.still = 0; ad.push = 0;
    logmsg("INFO", "race: it stands: our own driver drives it off");
    return 0;
}
/* 1 = nothing more to do in this look */
static int rc_tick(const float at[4], float v, unsigned long now) {
    float left;
    uint32_t was = rc.sum;
    int n;
    if (v > 5.f) rc.moved = 1;
    if ((long)(now - rc.look) < 0) return !rc.moved;
    rc.look = now + (rc.moved ? 800ul : 400ul);
    if ((n = rc_read()) < 0) return 1;
    if (!n) { /* over, or between two courses */
        if (!rc.gone) rc.gone = now;
        if (now - rc.gone < 4000ul) return 1;
        logmsg("OK", "race: the course is gone (sent %d times)", rc.turns);
        ow_off();
        ad.why = "the race is over";
        sc_call(SC_TEMP, (uint64_t[10]){ ad.me.a, ad.me.b, ad.car.a, ad.car.b, 1, 3000 }, NULL);
        ad.mode = AD_STOPPING;
        ad.until = now + 4000ul;
        return 1;
    }
    rc.gone = 0;
    if (rc.sum != was) {
        float dir[2] = { 0.f, 1.f };
        if (rc_dir(dir) < 0) { rc.sum = 0; return 1; }
        rc_place(at, dir);
        if (rc.turns < 60) logmsg("INFO", "race: a new course, %d points, %s", rc.n, rc.back ? "read backwards" : "forwards");
        rc_send(at, v, now);
        return 1;
    }
    float off = rc_place(at, NULL);
    if (off > 60.f && rc.off++ < 10) logmsg("INFO", "race: %.0f m beside the course, at %d of %d", (double)off, rc.at, rc.n);
    if (off > 60.f && v > 8.f && rc.moved && !ad.backing) {
        if (++rc.astray >= 2) { rc.astray = 0; if (rc_again(at)) { gr.away = 0; rc_send(at, v, now); return 1; } }
    } else rc.astray = 0;
    if (!rc.moved) { /* on the grid: the game holds the car; asked again so that it goes when it may */
        if (ad.own != 2 && nr_gone()) { /* the race is on, and it still stands: the cruise task, and from now on as anywhere else */
            logmsg("INFO", "race: the others are off and this car stands: the cruise task instead");
            rc.moved = 1;
            if (ad.ap > 0) sc_ent(SC_VCLEAR, ad.car, 0, NULL);
            ad.ap = -1; ad.aplast = now;
            rc_send(at, v, now);
        } else if (now - rc.sent > 3000ul) rc_send(at, v, now);
        return 1;
    }
    nr_rank(0);
    rp_look(now);
    if (ad.backing) return 0;
    if (rc_holds(at, v, off, now)) return 1;
    if (gr_on() && ad.own != 2 && off > 40.f) { if (++gr.away >= 4 && !ad.hit) { gr_lost(GR_TASK, "leaves the course"); rc_send(at, v, now); return 1; } }
    else gr.away = 0;
    if (gr_on() || rc_follow()) { /* they know the course: only a goal, where one was given, has to stay far ahead */
        if ((gr_on() ? gr_goal() : rc_follow() == 1) && now - rc.sent > 1500ul && (rc.round || rc.goal < rc.n - 1) && rc_len(rc.at, rc.goal) < .5f * rc_len(rc.at, rc_far())) { rc_send(at, v, now); return 1; }
        return 0;
    }
    left = ad_dist(at, ad.to);
    if (left < (v * 9.f < 300.f ? 300.f : v * 9.f) && now - rc.sent > 1500ul && (rc.round || rc.goal < rc.n - 1)) {
        int i = rc_ahead(at, v);
        const float *p = rc.p[RC(i)];
        if (i > rc.goal && ((!rc.round && i == rc.n - 1) || left < 100.f || gw_len(p[0] - ad.to[0], p[1] - ad.to[1]) > 80.f)) { rc_send(at, v, now); return 1; }
    }
    return 0;
}
