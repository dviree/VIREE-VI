/* flee.h - Auto Drive away from the police until the stars are gone (newer game update).
 * While Auto Drive runs, or from the button, the car drives to a road some way off, away from the patrol cars and from where the
 * police look for the player, and to a new one before it gets there. When the stars are gone it goes on as before.
 * While they see the player (FL_EVADE 1) it is the game's own flight: TASK_VEHICLE_MISSION_PED_TARGET, mission 8, from the driver
 * of the nearest police car, 100 km far, 45 m/s, ability and aggressiveness 1, style AD_RECKLESS - all as LPDFR (lpdfrmod) has
 * a driver flee, its driveFlee. The roads chosen here are for when they have lost the player (2, 3), and when no police car near
 * has a driver, or that does not get the car away (all of it as the user wants it, 2026-12-29).
 * Before all that comes the Rival AI (racers.h, gr_on; the user, 2026-12-30: "vid flee the cops så vill jag att race ska användas"): the driving that the
 * others in a race have, from one of the roads chosen here to the next. When the car does not keep it, or it does not get away, it goes as above.
 * The places are from the game's own program; each is checked by the id its code holds.
 */
#define FL_STARS 0x06adb5f0u  /* GET_PLAYER_WANTED_LEVEL(ped) */
#define FL_EVADE 0x06adc020u  /* _GET_EVASION_STATE_FOR_PED(ped, 0, 0). On the console: 1 after you, then 2, 3 lost and searched for, then no stars */
#define FL_WHICH 0x06adfbd0u  /* _GET_WANTED_INCIDENT_FOR_PED(ped, 0, 0): -1 = none */
#define FL_WHERE 0x06ae4da0u  /* _GET_WANTED_LAW_INCIDENT_POSITION(incident, 1) */
#define FL_WIDE 0x06ae4f80u   /* _GET_WANTED_INCIDENT_SEARCH_RADIUS(incident) */
#define FL_NODE 0x06bf7c70u   /* GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(place, place out, heading out, flags) */
#define FL_MODELS 0x0e674758u /* the list of vehicle models, and how big each is */
#define FL_ID_MISSION 0x0ea29a856babad72ull /* found by its id */
#define FL_COPS 24
#define FL_RANGE 450.f

static struct {
    uint32_t pid; int in, then, type, stars, none, evade, tries, picks, ncop, cops;
    unsigned long look, ask, picked;
    int mis, asked, lost; uint32_t fn; uint64_t obj[FL_COPS], from; /* mis: 0 = to be tried, 1 = it drives, 2 = given up this time, -1 = not in this game */
    float cop[FL_COPS][2], mid[2], wide, dir[2], was[2], begun; int known;
} fl;

static int fl_open(void) {
    static const struct { uint32_t fn, at; uint64_t id; } F[] = {
        { FL_STARS, 0x102, 0xf6740262543acd06ull }, { FL_EVADE, 0x1b8, 0x336ff3b161b9577aull }, { FL_WHICH, 0x1cb, 0xc6083b9eaaa46238ull },
        { FL_WHERE, 0xc5, 0x0ad17d3feacc4526ull }, { FL_WIDE, 0xf9, 0xcb05e36a4c6a877full }, { FL_NODE, 0x257, 0x34dbccabdc3002b3ull } };
    if (fl.pid != sc.pid) { memset(&fl, 0, sizeof fl); fl.pid = sc.pid; }
    if (fl.in) return fl.in;
    fl.in = 1;
    for (unsigned i = 0; i < sizeof F / sizeof *F; i++) if (!sc_is(F[i].fn, F[i].at, F[i].id)) { fl.in = -1; logmsg("WARN", "police: the function at %08x is not where it was", F[i].fn); }
    if (fl.in > 0) logmsg("OK", "police: the game's functions are where they should be");
    return fl.in;
}
/* a police car: what its model says, read as _IS_LAW_ENFORCEMENT_VEHICLE does */
static int fl_law(uint64_t obj) {
    uint64_t m = 0, list = 0, p = 0;
    uint32_t i = 0, each = 0;
    uint8_t b = 0;
    if (rd(sc.pid, obj + 0x20, &m, 8) || !m || rd(sc.pid, m + 0x5c, &i, 4) || (i &= 0x3fffff) == 0x3fffff) return 0;
    if (rd(sc.pid, sc.base + FL_MODELS, &list, 8) || !list || rd(sc.pid, sc.base + FL_MODELS + 8, &each, 4) || !each || each > 0x1000) return 0;
    if (rd(sc.pid, list + (uint64_t)i * each, &p, 8) || !p || rd(sc.pid, p + 0x407, &b, 1)) return 0;
    return b >> 2 & 1;
}
static void fl_cars(const float at[4]) {
    uint64_t s = 0, v[2], b[2], mine = ln_obj(ad.car);
    fl.ncop = 0;
    if (rd(sc.pid, sc.base + 0x0dbf7fe0, &s, 8) || !s || rd(sc.pid, s + 0x2c0, v, 16) || !v[0] || v[1] < 0x80 || v[1] > 0x10000) return;
    for (int i = 0; i < 400 && fl.ncop < FL_COPS; i++) {
        float p[3];
        uint32_t id;
        if (rd(sc.pid, v[0] + i * v[1], b, 16) || !b[1] || b[1] == mine || gw_place(b[1], &id, p)) continue;
        if (gw_len(p[0] - at[0], p[1] - at[1]) > FL_RANGE || !fl_law(b[1])) continue;
        fl.obj[fl.ncop] = b[1];
        fl.cop[fl.ncop][0] = p[0]; fl.cop[fl.ncop++][1] = p[1];
    }
    if (fl.ncop > fl.cops) fl.cops = fl.ncop;
}
/* where they look for the player. -1 = the game does not answer now */
static int fl_where(void) {
    uint64_t r[2], w[2];
    float p[4], q;
    fl.known = 0;
    if (sc_call(FL_WHICH, (uint64_t[10]){ ad.me.a, ad.me.b, 0, 0 }, r)) return -1;
    if ((int32_t)r[0] < 0) return 0;
    if (sc_call(FL_WHERE, (uint64_t[10]){ (uint32_t)r[0], 1 }, w) || sc_call(FL_WIDE, (uint64_t[10]){ (uint32_t)r[0] }, r)) return -1;
    memcpy(p, w, 16); memcpy(&q, r, 4);
    if (!__builtin_isfinite(p[0]) || !__builtin_isfinite(p[1]) || (p[0] == 0.f && p[1] == 0.f)) return 0;
    fl.mid[0] = p[0]; fl.mid[1] = p[1];
    fl.wide = q > 0.f && q < 5000.f ? q : 0.f;
    fl.known = 1;
    return 0;
}
/* how good it is to go from at towards the point: far from them, not past them, and rather on than back */
static float fl_worth(const float at[4], const float d[2], float far) {
    float x = at[0] + d[0] * far, y = at[1] + d[1] * far, near = 900.f, w;
    for (int i = 0; i < fl.ncop; i++) {
        float cx = fl.cop[i][0] - at[0], cy = fl.cop[i][1] - at[1], c = gw_len(cx, cy), t = gw_len(x - fl.cop[i][0], y - fl.cop[i][1]);
        if (t < near) near = t;
        if (c > 15.f && c < 300.f && (cx * d[0] + cy * d[1]) / c > .7f) near -= 300.f - c; /* one is that way */
    }
    w = near + 150.f * (d[0] * fl.dir[0] + d[1] * fl.dir[1]);
    if (fl.known) { float m = gw_len(x - fl.mid[0], y - fl.mid[1]); w += m > 1500.f ? 750.f : m * .5f; }
    return w;
}
static int fl_near(const float at[4], int skip) { /* the nearest of them but the bits in skip, -1 = none */
    int k = -1;
    float d, m = 0.f;
    for (int i = 0; i < fl.ncop; i++) if (!(skip >> i & 1) && ((d = gw_len(fl.cop[i][0] - at[0], fl.cop[i][1] - at[1])) < m || k < 0)) { k = i; m = d; }
    return k;
}
/* the game's own flight. 1 = asked for, 0 = not possible now, -1 = no answer */
static int fl_mission(const float at[4], unsigned long now) {
    struct ent car, drv = { 0, 0 };
    uint64_t r[2];
    int skip = 0, k = -1, bad;
    float d;
    if (fl.mis < 0 || fl.mis == 2 || fl.evade != 1 || gr_on()) return 0;
    if (!fl.fn) {
        gw_find((const uint64_t[]){ FL_ID_MISSION }, &fl.fn, 1);
        logmsg(fl.fn ? "OK" : "WARN", "police: the game's own flight is at %08x", fl.fn);
        if (!fl.fn) { fl.mis = -1; return 0; }
    }
    for (int n = 0; n < 4 && !drv.a && (k = fl_near(at, skip)) >= 0; n++) {
        skip |= 1 << k;
        if (gw_known(fl.obj[k], &car)) continue;
        if (sc_ent(SC_SEAT, car, 0xffffffffu, r)) return -1;
        if (r[0] && !(r[0] == ad.me.a && r[1] == ad.me.b)) { drv.a = r[0]; drv.b = r[1]; }
    }
    if (!drv.a) return 0; /* nobody at the wheel, or not known to scripts */
    if (ad.ap > 0) { sc_ent(SC_VCLEAR, ad.car, 0, NULL); ad.ap = 0; }
    bad = sc_ent(SC_ABILITY, ad.me, sc_f(1.f), NULL) | sc_ent(SC_AGGR, ad.me, sc_f(1.f), NULL);
    ad.hold = 0.f; ad.push = 0; ad.slow = 0;
    bad |= sc_call(fl.fn, (uint64_t[10]){ ad.me.a, ad.me.b, ad.car.a, ad.car.b, drv.a, drv.b, 8, sc_f(45.f), AD_RECKLESS, sc_f(100000.f) }, NULL);
    if (bad) return -1;
    float x = at[0] - fl.cop[k][0], y = at[1] - fl.cop[k][1], to[4] = { at[0], at[1], at[2], 0.f };
    if ((d = gw_len(x, y)) > 1.f) { to[0] += x / d * 600.f; to[1] += y / d * 600.f; } /* only for when this is given up */
    memcpy(ad.to, to, 16);
    ad.flags = AD_RECKLESS;
    fl.mis = 1; fl.from = fl.obj[k]; fl.picked = now;
    if (fl.asked++ < 40) logmsg("OK", "police: %d stars, %d police cars near: the game's own flight, from the one %.0f m away", fl.stars, fl.ncop, (double)d);
    return 1;
}
/* it stood still, or backed up: the same again. 0 = not that way (any more) */
static int fl_redo(void) {
    float at[4];
    uint64_t r[2];
    if (fl.mis != 1) return 0;
    if (ad.tries < 3 && !sc_ent(SC_POS, ad.car, 0, r)) {
        memcpy(at, r, 16);
        fl_cars(at);
        if (fl_mission(at, fl.picked) > 0) return 1;
    }
    logmsg("INFO", "police: the game's own flight does not get away: by roads of ours");
    sc_ent(SC_CLEAR, ad.me, 0, NULL);
    fl.mis = 2;
    fl.picked = 0; /* the next look chooses a road */
    return 0;
}
/* do they see the player? -1 = no answer */
static int fl_seen(void) {
    uint64_t r[2];
    if (sc_call(FL_EVADE, (uint64_t[10]){ ad.me.a, ad.me.b, 0, 0 }, r)) return -1;
    if ((int)r[0] != fl.evade) logmsg("INFO", "police: %d stars, state %d", fl.stars, (int)r[0]);
    fl.evade = (int)r[0];
    fl.lost = fl.evade == 1 ? 0 : fl.lost + 1;
    return fl.evade == 1;
}
/* a road to drive to. 0 = chosen, -1 = no answer */
static int fl_pick(const float at[4], unsigned long now) {
    static const float D[8][2] = { { 1, 0 }, { .7071f, .7071f }, { 0, 1 }, { -.7071f, .7071f }, { -1, 0 }, { -.7071f, -.7071f }, { 0, -1 }, { .7071f, -.7071f } };
    float to[4] = { at[0], at[1], at[2], 0.f }, far = fl.known && fl.wide + 250.f > 600.f ? fl.wide + 250.f : 600.f, w[8];
    int got = 0, first = -1, tries = ad.tries;
    if ((got = fl_mission(at, now))) return got < 0 ? -1 : 0;
    if (far > 1200.f) far = 1200.f;
    for (int half = 0; half < 2 && !got; half++, far *= .5f) {
        for (int k = 0; k < 8; k++) w[k] = fl_worth(at, D[k], far);
        for (int n = 0; n < 4 && !got; n++) {
            uint64_t q[2], r[2];
            float p[4] = { 0, 0, at[2], 0 }, o[4];
            int k = 0;
            for (int i = 1; i < 8; i++) if (w[i] > w[k]) k = i;
            w[k] = -1e9f;
            if (first < 0) first = k;
            p[0] = at[0] + D[k][0] * far; p[1] = at[1] + D[k][1] * far;
            memcpy(q, p, 16);
            if (sc_call(FL_NODE, (uint64_t[10]){ q[0], q[1], sc.base + SC_ARGS + 16, sc.base + SC_ARGS + 32, 1 }, r)) return -1;
            if (!(r[0] & 0xff) || rd(sc.pid, sc.base + SC_ARGS + 16, o, 16)) continue;
            if (!__builtin_isfinite(o[0]) || !__builtin_isfinite(o[1]) || !__builtin_isfinite(o[2]) || gw_len(o[0] - p[0], o[1] - p[1]) > far * .5f) continue; /* water, or not loaded */
            memcpy(to, o, 12);
            got = 1;
        }
    }
    if (!got) { to[0] = at[0] + D[first][0] * 300.f; to[1] = at[1] + D[first][1] * 300.f; }
    ad_target(to, at);
    ad.tries = tries; /* one that is stuck stays stuck */
    fl.picked = now; fl.begun = ad_dist(to, at);
    if (fl.picks++ < 40) logmsg("INFO", "police: %d stars, %d police cars near, search area %.0f m: away, %.0f m%s", fl.stars, fl.ncop, fl.known ? (double)fl.wide : 0., (double)ad_dist(to, at), got ? "" : " (no road found there)");
    return ad_task() ? -1 : 0;
}
/* -1 = no answer */
static int fl_ask(void) {
    uint64_t r[2];
    if (sc_ent(FL_STARS, ad.me, 0, r)) return -1;
    fl.stars = (int32_t)r[0] < 0 || (int32_t)r[0] > 6 ? 0 : (int)r[0];
    return fl.stars;
}
static int fl_go(int then, const float at[4], unsigned long now) {
    fl.then = then; fl.type = ad.wants ? ad.wants : ad.rival ? AD_RIVAL : (int)ad.type;
    ad.rlost = 0; ad.straight = 0;
    ow_off();
    if (fl.mis > 0) fl.mis = 0;
    fl.asked = 0;
    fl.none = fl.picks = fl.cops = fl.known = 0; fl.evade = -1;
    fl.dir[0] = fl.dir[1] = 0.f; fl.was[0] = at[0]; fl.was[1] = at[1];
    fl.look = now + 800ul; fl.ask = now + 2000ul;
    if (ad.type != AD_MAX) ad.type = AD_PARTNER;
    if (ad.ap < 0) ad.ap = 0;
    ad.mode = AD_FLEE;
    if (gr_on()) { ad.ap = 0; sc_ent(SC_ABILITY, ad.me, sc_f(1.f), NULL); sc_ent(SC_AGGR, ad.me, sc_f(1.f), NULL); logmsg("OK", "police: away from them with the Rival AI"); }
    ad_say("OK", "the police: away from them");
    fl.lost = 0;
    fl_seen();
    fl_cars(at);
    if (fl_where()) return -1;
    return fl_pick(at, now);
}
/* the stars are gone: on as before */
static void fl_done(const float at[4], unsigned long now) {
    float to[4];
    int c = 0;
    if (fl.then == AD_WAY && (c = ad_way(to)) < 0) return; /* paused: asked again */
    if (fl.mis == 1) sc_ent(SC_CLEAR, ad.me, 0, NULL);
    if (fl.mis > 0) fl.mis = 0;
    logmsg("OK", "police: gone (%d roads, at most %d police cars near)", fl.picks, fl.cops);
    ad_set((uint32_t)fl.type); ad.gave = 0; ad.ap = ad.ap > 0 ? ad.ap : 0; ad.straight = 0;
    if ((fl.then == AD_WAY && c) || fl.then == AD_AROUND) {
        ad.mode = fl.then;
        if (c) ad_target(to, at);
        ad_say("OK", "the police are gone: on again");
        ad_task();
        return;
    }
    ad.why = "the police are gone";
    sc_call(SC_TEMP, (uint64_t[10]){ ad.me.a, ad.me.b, ad.car.a, ad.car.b, 1, 3000 }, NULL);
    ad.mode = AD_STOPPING;
    ad.until = now + 4000ul;
}
/* while Auto Drive drives. 1 = nothing more to do in this look */
static int fl_tick(const float at[4], unsigned long now) {
    int s;
    if (ad.mode != AD_FLEE) {
        if (!g_flee || fl_open() < 0 || (long)(now - fl.ask) < 0) return 0;
        fl.ask = now + 2000ul;
        return fl_ask() > 0 ? (fl_go(ad.mode, at, now), 1) : 0;
    }
    if ((long)(now - fl.ask) >= 0) {
        fl.ask = now + 2000ul;
        if ((s = fl_ask()) < 0) return 1;
        fl.none = s ? 0 : fl.none + 1;
        if (fl.none >= 2) { fl_done(at, now); return 1; }
        int seen = fl_seen();
        if (!seen && fl.lost >= 2 && fl.mis > 0) { /* out of their sight: away from where they look, by roads chosen here */
            if (fl.mis == 1) {
                logmsg("OK", "police: they have lost you: by roads of ours");
                sc_ent(SC_CLEAR, ad.me, 0, NULL);
                fl.mis = 0;
                fl_cars(at);
                if (fl_where() || fl_pick(at, now)) fl.picked = now - 25000ul;
                return 1;
            }
            fl.mis = 0;
        } else if (seen > 0 && !fl.mis && !ad.backing) { fl_cars(at); if (fl_mission(at, now) > 0) return 1; }
    }
    if ((long)(now - fl.look) < 0) return 0;
    fl.look = now + 800ul;
    float x = at[0] - fl.was[0], y = at[1] - fl.was[1], d = gw_len(x, y), left = ad_dist(at, ad.to), tx = 0.f, ty = 0.f;
    int why = 0;
    if (d > 2.f) { fl.dir[0] = x / d; fl.dir[1] = y / d; fl.was[0] = at[0]; fl.was[1] = at[1]; }
    fl_cars(at);
    if (fl.mis == 1) { /* the game drives. Another one nearer by now: from that one */
        int k = fl_near(at, 0);
        if (!ad.backing && k >= 0 && fl.obj[k] != fl.from && now - fl.picked > 8000ul && fl_mission(at, now) < 1) fl.picked = now - 6000ul;
        return 0;
    }
    if (left > 1.f) { tx = (ad.to[0] - at[0]) / left; ty = (ad.to[1] - at[1]) / left; }
    for (int i = 0; i < fl.ncop && !why; i++) { /* one between here and there */
        float cx = fl.cop[i][0] - at[0], cy = fl.cop[i][1] - at[1], c = gw_len(cx, cy);
        why = c > 15.f && c < 120.f && c < left && (cx * tx + cy * ty) / c > .85f;
    }
    if (left > 130.f && now - fl.picked < 30000ul && !((why || ad.tries >= 3) && now - fl.picked > 7000ul)) return 0;
    if (ad.backing) return 0;
    if (gr_on() && (ad.tries >= 3 || (now - fl.picked >= 30000ul && left > fl.begun - 100.f))) { gr_lost(GR_TASK, "does not get away"); ad.tries = 0; }
    if (fl_where() || fl_pick(at, now)) fl.picked = now - 25000ul; /* paused: soon again */
    return 1;
}
