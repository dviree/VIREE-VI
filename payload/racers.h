/* racers.h - who drives a race (calls.h, RP): a car that is a little faster, and what Partner Drive Race gives the game's own driver (newer game update).
 * The others in a race drive with a task of another kind than Jason's, 0x1df (the console, v2.0.122). tools/find_race_task.py found on the user's eboot
 * who makes it (2026-12-30): two script functions do nothing else. 0x1F53806E0A62C08E(vehicle, style) puts it in a car, with 100 m/s and no goal, which is
 * what the rivals' tasks look like, with style 0; 0xCAB5B4FC7CB24446(driver, vehicle, place, style, 0..30) gives it to a driver, with a goal. Whether the
 * player's car keeps either isn't known: the log says it.
 */
#define RP_ABLE 0xb20u /* in the driver's block: ability, aggressiveness, ?, racing */
static struct { uint32_t pid; float plus, was[2]; struct ent car, me; int able, in; unsigned long next; } rp;
/* ---- Race AI: way 0 = in the car, way 1 = to the driver. One that does not hold makes room for the other; after four, Partner Drive's for the rest of this race ---- */
#define GR_CAR 0x06cf0290u
#define GR_DRIVER 0x06c4f540u
#define GR_TRIES 4
/* On the road, to the waypoint (driving type Race AI): only the one with a goal, as nothing else tells it where to. First with Jason's style, which has the GPS
 * route in it, then with the rivals' own; after both, Jason for the rest of that drive. Whether it follows roads without a race isn't known.
 * Away from the police it is the first choice whatever the type for the road is (the user, 2026-12-30), from one road of flee.h to the next. */
#define GR_ROAD 2
static int gr_goal(void) { return ad.mode != AD_RACE || gr.way == 1; }
static int gr_on(void) {
    if (ad.mode == AD_RACE ? ad.rp != RP_RACER + 1 : !((ad.mode == AD_FLEE || (ad.mode == AD_WAY && ad.rival && !ad.slow)) && !ad.straight && !ad.hands && ad.rlost < GR_ROAD)) return 0;
    if (gr.pid != sc.pid) { memset(&gr, 0, sizeof gr); gr.pid = sc.pid; }
    if (!gr.in) {
        gr.in = sc_is(GR_CAR, 0x23a, 0x1f53806e0a62c08eull) && sc_is(GR_DRIVER, 0x349, 0xcab5b4fc7cb24446ull) ? 1 : -1;
        if (gr.in < 0) logmsg("WARN", "race AI: its functions are not where they were: Partner Drive's driving instead");
    }
    return gr.in > 0 && (ad.mode != AD_RACE || gr.lost < GR_TRIES);
}
static void gr_new(void) { gr.lost = gr.held = gr.away = gr.again = 0; } /* a race begins; the way that held the last time stays */
static int gr_ask(void) {
    uint64_t q[2], ai;
    uint32_t p[2];
    uint32_t style = ad.mode == AD_RACE || ad.rlost ? 0 : ad.mode == AD_FLEE ? AD_PT_FLAGS & ~AD_GPS : AD_PT_FLAGS;
    if (!gr_goal() && ad.ap == 2 && ad_kind(ln_task(ad.car, &ai), p) == GR_TASK) return 0; /* it goes on by itself */
    memcpy(q, ad.to, 16);
    int no = gr_goal() ? sc_call(GR_DRIVER, (uint64_t[10]){ ad.me.a, ad.me.b, ad.car.a, ad.car.b, q[0], q[1], style, 0 }, NULL) : sc_ent(GR_CAR, ad.car, 0, NULL);
    logmsg(no ? "WARN" : "OK", "race AI: asked for the rivals' own driving, %s, style 0x%x%s", gr_goal() ? "for the driver" : "for the car", style, no ? ": no answer" : "");
    return no;
}
/* The game takes the task out of the car over the start line of a rolling start (the console, v2.0.133: eight starts of nine on one course, 7 to 9 s after it was
 * given, at the same place). It had the car before, so it is asked for again at once and every 800 ms for 5 s. Our own driver, who knew no road ahead yet, braked from 160 to
 * 70 km/h there and drove into the others. 1 = asked */
#define GR_NONE 0x224u
static int gr_back(uint32_t kind, float v, unsigned long now) {
    if (ad.mode != AD_RACE || kind != GR_NONE || !gr.held || gr.again >= 6 || rc_ended()) return 0;
    if (!gr.again++) logmsg("INFO", "race AI: the game took it out of the car at %.0f km/h: asked for again", (double)v * 3.6);
    ad.ap = 1; ad.aplost = 0; ad.apat = now - 400ul;
    gr_ask();
    return 1;
}
static void gr_held(float v) {
    if (gr.again && ad.ap == 1) logmsg("OK", "race AI: has it again after %d", gr.again);
    if (ad.ap == 2) gr.again = 0;
    if (ad.ap == 1) logmsg("OK", "race AI: the rivals' own driving is in the car (way %d), %.0f km/h", gr_goal(), (double)v * 3.6);
    if (++gr.held == 25) logmsg("OK", "race AI: it has held for %d looks (way %d), %.0f km/h", gr.held, gr_goal(), (double)v * 3.6);
}
/* the other way from now on: whoever calls this asks again, or gives the car to our own driver first */
static void gr_lost(uint32_t kind, const char *why) {
    int long_ = gr.held >= 25, had = gr.held > 0;
    gr.held = gr.away = 0;
    if (ad.mode == AD_FLEE && had) { /* away from the police it stays (the user, 2026-12-30: "flee the cops med race ai"): with the other of its two styles */
        ad.rlost = !ad.rlost;
        logmsg("INFO", "race AI: away from the police it %s (task 0x%x): Race AI again, %s", why, kind, ad.rlost ? "the rivals' own style" : "Jason's style");
        sc_ent(SC_VCLEAR, ad.car, 0, NULL);
        ad.ap = 0; ad.aplost = 0;
        return;
    }
    if (ad.mode != AD_RACE) {
        ad.rlost++;
        logmsg("WARN", "race AI: on the road it %s (task 0x%x), %d of %d%s", why, kind, ad.rlost, GR_ROAD, ad.rlost < GR_ROAD ? ": the rivals' own style now" : ad.mode == AD_FLEE ? ": the game's own flight and Partner Drive (Speed-up)" : ": Partner Drive (Speed-up) for this drive");
        if (ad.rlost == GR_ROAD && ad.mode != AD_FLEE) notify_raw("VIREE VI | Race AI does not hold here: Partner Drive drives");
        sc_ent(SC_VCLEAR, ad.car, 0, NULL);
        ad.ap = 0; ad.aplost = 0;
        return;
    }
    gr.lost++;
    logmsg("WARN", "race AI: way %d %s (task 0x%x), %d of %d", gr.way, why, kind, gr.lost, GR_TRIES);
    if (!long_) gr.way = !gr.way; /* it held for half a race, and was lost at its end (the console, v2.0.128): the same one the next time */
    if (gr.lost == GR_TRIES) { logmsg("WARN", "race AI: the rivals' driving does not work in this car: Partner Drive's for this race"); notify_raw("VIREE VI | Race AI does not hold: Partner Drive drives"); }
    sc_ent(SC_VCLEAR, ad.car, 0, NULL);
    ad.ap = 0; ad.aplost = 0;
}
static void rp_pid(void) { if (rp.pid != sc.pid) { memset(&rp, 0, sizeof rp); rp.pid = sc.pid; } }
/* so many per cent more top speed and pull for the own car; 0 = as built. It stays in the car once told */
static int rp_plus(float want) {
    if (want > 0.f && want < 10.f * (float)MX_TOP) want = 10.f * (float)MX_TOP; /* the user's own setting is more */
    rp_pid();
    if (rp.able && want <= 0.f) {
        if (sc_ent(SC_ABILITY, rp.me, sc_f(rp.was[0]), NULL) || sc_ent(SC_AGGR, rp.me, sc_f(rp.was[1]), NULL)) return 1;
        rp.able = 0;
    }
    if (rp.plus > 0.f && (want <= 0.f || rp.car.a != ad.car.a || rp.car.b != ad.car.b)) {
        if (ln_obj(rp.car) && sc_ent(NR_TOP, rp.car, sc_f(0.f), NULL)) return 1;
        rp.plus = 0.f;
    }
    if (want <= 0.f || want == rp.plus) return 0;
    if (!rp.in) rp.in = sc_is(NR_TOP, 0xe4, 0x8b353295ca526c73ull) ? 1 : -1;
    if (rp.in < 0) return 0;
    if (sc_ent(NR_TOP, ad.car, sc_f(want), NULL)) return 1;
    rp.plus = want; rp.car = ad.car;
    logmsg("OK", "race: this car has %.0f%% more top speed and pull until the drive ends", (double)want);
    notify_raw("VIREE VI | Race car: %.0f%% more top speed and pull", (double)want);
    return 0;
}
/* Formula GTA's own numbers: 5 % on the ovals, 4 % on the full loop, 3 % elsewhere. There it fades in bends; here it is the same all the way round */
static float rp_formula(void) {
    float x = rc.n > 1 ? rc.p[0][0] : 0.f, y = rc.n > 1 ? rc.p[0][1] : 0.f, l = 0.f;
    if (x < -6500.f && x > -7100.f && y > 1700.f && y < 2700.f) { for (int i = 1; i < rc.n; i++) l += gw_len(rc.p[i][0] - rc.p[i - 1][0], rc.p[i][1] - rc.p[i - 1][1]); return l > 8000.f ? 4.f : 5.f; }
    return 3.f;
}
/* race.h, in a race, every 800 ms */
static void rp_look(unsigned long now) {
    float plus = !ad.rp ? 0.f : RP[ad.rp - 1].plus == RP_LINES ? rp_formula() : (float)RP[ad.rp - 1].plus;
    rp_pid();
    if (rp_plus(plus) || !RP_GAMES(ad.rp) || (long)(now - rp.next) < 0) return;
    rp.next = now + 2500ul;
    if (!rp.able) {
        uint64_t p = ln_block(ln_obj(ad.me), 0x60000, 0x0dc0927c, 0x47, 0x478);
        float d[2];
        if (!p || rd(sc.pid, p + RP_ABLE, d, 8) || !(d[0] >= 0.f && d[0] <= 1.f && d[1] >= 0.f && d[1] <= 1.f)) d[0] = d[1] = .5f;
        rp.was[0] = d[0]; rp.was[1] = d[1]; rp.me = ad.me; rp.able = 1;
        if (sc_ent(SC_ABILITY, ad.me, sc_f(1.f), NULL) || sc_ent(SC_AGGR, ad.me, sc_f(1.f), NULL)) return;
        logmsg("OK", "racers: ability and aggressiveness 1 (before %.2f and %.2f)", (double)d[0], (double)d[1]);
    }
}
