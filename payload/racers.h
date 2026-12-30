/* racers.h - who drives a race (calls.h, RP): what the game's own racers are given, and a car that is a little faster (newer game update).
 * "Game Racer (Hard)", a test the user asked for: the game's own driving, the way the others in the race have it. What that is isn't known, so their drivers are read
 * and written to the log: the kind of task, its style and speed, and the driver's ability, aggressiveness and racing. Where the task is one of the two kinds
 * that are known (the car's autopilot, the cruise task) its style is taken over.
 */
#define RP_ABLE 0xb20u /* in the driver's block: ability, aggressiveness, ?, racing */
static struct { uint32_t pid, style; float plus, was[2]; struct ent car, me; int able, turn, said, dumped, in; unsigned long next; } rp;
static void rp_pid(void) { if (rp.pid != sc.pid) { memset(&rp, 0, sizeof rp); rp.pid = sc.pid; } }
/* so many per cent more top speed and pull for the own car; 0 = as built. It stays in the car once told */
static int rp_plus(float want) {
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
    return 0;
}
/* Formula GTA's own numbers: 5 % on the ovals, 4 % on the full loop, 3 % elsewhere. There it fades in bends; here it is the same all the way round */
static float rp_formula(void) {
    float x = rc.n > 1 ? rc.p[0][0] : 0.f, y = rc.n > 1 ? rc.p[0][1] : 0.f, l = 0.f;
    if (x < -6500.f && x > -7100.f && y > 1700.f && y < 2700.f) { for (int i = 1; i < rc.n; i++) l += gw_len(rc.p[i][0] - rc.p[i - 1][0], rc.p[i][1] - rc.p[i - 1][1]); return l > 8000.f ? 4.f : 5.f; }
    return (float)RP[RP_FORMULA].plus;
}
static uint32_t rp_style(uint32_t usual) { return ad.mode == AD_RACE && ad.rp == RP_GAME + 1 && rp.pid == sc.pid && rp.style ? rp.style : usual; }
/* one of the others in each look */
static void rp_rival(void) {
    for (int i = 0; i < nr.n && nr.pid == sc.pid; i++) {
        int k = (rp.turn + i) % nr.n;
        uint64_t r[2], ai = 0, t, p;
        uint32_t f = 0, pc[2], kind;
        float v = 0.f, d[4] = { -1.f, -1.f, -1.f, -1.f };
        if (nr.c[k].state <= 0 || ln_obj(nr.c[k].e) != nr.c[k].obj) continue;
        rp.turn = k + 1;
        if (sc_ent(SC_SEAT, nr.c[k].e, 0xffffffffu, r) || !r[0]) return;
        t = ln_task(nr.c[k].e, &ai);
        kind = ad_kind(t, pc);
        if (t) { rd(sc.pid, t + 0x140, &f, 4); rd(sc.pid, t + 0x1d4, &v, 4); }
        if ((p = ln_block(ln_obj((struct ent){ r[0], r[1] }), 0x60000, 0x0dc0927c, 0x47, 0x478))) rd(sc.pid, p + RP_ABLE, d, 16);
        if (rp.said++ < 40) logmsg("INFO", "racers: car %d: task 0x%x, pace %u of %u, style 0x%08x, %.0f km/h asked for, ability %.2f, aggressiveness %.2f, racing %.2f", k + 1, kind, pc[0], pc[1], f, (double)v * 3.6, (double)d[0], (double)d[1], (double)d[3]);
        if (t && rp.dumped < 2) { rp.dumped++; ln_dump("racer", t, ai); }
        /* 16384: keeps to the speed of the road, no racer's */
        if ((kind == AD_APTASK || kind == 0x224) && f && !(f & 16384) && v > 12.f && v < 200.f && rp.style != (f & ~AD_GPS)) {
            rp.style = f & ~AD_GPS;
            logmsg("OK", "racers: their style, 0x%08x, is ours too", rp.style);
        }
        return;
    }
}
/* race.h, in a race, every 800 ms */
static void rp_look(unsigned long now) {
    float plus = !ad.rp ? 0.f : ad.rp == RP_FORMULA + 1 ? rp_formula() : (float)RP[ad.rp - 1].plus;
    rp_pid();
    if (rp_plus(plus) || ad.rp != RP_GAME + 1 || (long)(now - rp.next) < 0) return;
    rp.next = now + 2500ul;
    if (!rp.able) {
        uint64_t p = ln_block(ln_obj(ad.me), 0x60000, 0x0dc0927c, 0x47, 0x478);
        float d[2];
        if (!p || rd(sc.pid, p + RP_ABLE, d, 8) || !(d[0] >= 0.f && d[0] <= 1.f && d[1] >= 0.f && d[1] <= 1.f)) d[0] = d[1] = .5f;
        rp.was[0] = d[0]; rp.was[1] = d[1]; rp.me = ad.me; rp.able = 1;
        if (sc_ent(SC_ABILITY, ad.me, sc_f(1.f), NULL) || sc_ent(SC_AGGR, ad.me, sc_f(1.f), NULL)) return;
        logmsg("OK", "racers: ability and aggressiveness 1 (before %.2f and %.2f)", (double)d[0], (double)d[1]);
    }
    rp_rival();
}
