/* racers.h - who drives a race (calls.h, RP): a car that is a little faster, and what Speed it up Race gives the game's own driver (newer game update).
 * The others in a race drive with a task of another kind than Jason's, 0x1df (the console, v2.0.122); how it is made isn't known.
 */
#define RP_ABLE 0xb20u /* in the driver's block: ability, aggressiveness, ?, racing */
static struct { uint32_t pid; float plus, was[2]; struct ent car, me; int able, in; unsigned long next; } rp;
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
    if (rp_plus(plus) || ad.rp != RP_JASON + 1 || (long)(now - rp.next) < 0) return;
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
