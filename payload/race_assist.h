/* Race assistance for the driving-help worker. One session per car.
 * Use the sampled route and the vehicle's motion, never simulated steering. */
struct ra_cell { int x,y,used; float factor; double last; };
struct ra_state {
    struct ra_cell cells[128];
    float gas;
    double stamp, ready, manual, report;
    int boost, sent, mode;
};
static float ra_factor(struct ra_state *a, float x, float y, double now, float slip, int corner) {
    if (!(x > -100000.f && x < 100000.f && y > -100000.f && y < 100000.f)) return 1.f;
    int i = (int)(x / 32.f), j = (int)(y / 32.f);
    struct ra_cell *c = &a->cells[((unsigned)i * 37u + (unsigned)j) & 127u];
    if (!c->used || c->x != i || c->y != j) *c = (struct ra_cell){i,j,1,1.f,-100.};
    if (corner && now - c->last > 8.) {
        c->last = now;
        c->factor += slip > .105f ? -.06f : slip < .04f ? .01f : 0.f;
        if (c->factor < .82f) c->factor = .82f;
        if (c->factor > 1.03f) c->factor = 1.03f;
    }
    return c->factor;
}
static int ra_clear(int at, float speed) {
    int end = at + (int)((2.5f * speed + 15.f) / BN_STEP);
    if (at < 0 || end >= bn.n) return 0;
    for (int i = at; i <= end; ++i)
        if (!(bn.may[i] > speed + 8.f)) return 0;
    return 1;
}
static void ra_plan(struct ra_state *a, int partner, double now, float speed, float side,
                    float x, float y, float gone, float rain, int equipped, float steer,
                    float gas, float pedal, float *slows) {
    int i = (int)(gone / BN_STEP + .5f);
    if (i < 0 || i + 2 >= bn.n || !(speed > BN_LEAST && speed < 150.f)) return;
    float slip = __builtin_fabsf(side) / speed;
    if (!(slip < .35f)) return;
    if (partner) {
        if (equipped && speed > 16.f && slip < .035f && __builtin_fabsf(steer) < .08f &&
            gas > .9f && gas <= 1.f && pedal >= 0.f && pedal < .015f &&
            rain < .35f && ra_clear(i,speed)) a->boost = 1;
        return;
    }
    float target = bn.may[i] * ra_factor(a,x,y,now,slip,bn.may[i] < speed + 4.f) * (1.f - .15f * rain);
    if (!(target > 0.f && target <= 1100.f)) return;
    /* Stop accelerating at the last samples of a point-to-point route. */
    if (target > 90.f) target = 90.f;
    float gap = target - speed;
    if (gap < -.3f) {
        float decel = (-gap - .3f) * 6.f;
        *slows = decel < BN_PUSH ? decel : BN_PUSH;
    } else if (slip < .13f && (bn.n - i) * BN_STEP > speed * .7f + 12.f) {
        a->gas = gap > 5.f ? 1.f : gap > 0.f ? gap * .2f : 0.f;
        if (slip > .06f) a->gas *= .4f;
    }
    if (now >= a->report) {
        logmsg("INFO","race assist: %.0f km/h, target %.0f, throttle %.2f, slowing %.1f",
               (double)speed*3.6,(double)target*3.6,(double)a->gas,(double)*slows);
        a->report = now + 3.;
    }
}
static void ra_button(struct own_op *o, int down) {
    o->fn = 0x07bda250u; /* kSetInt from own/driver.cpp */
    o->a[0] = hs.car.a; o->a[1] = hs.car.b;
    o->a[2] = 0x0ED3880Eu; o->a[3] = down ? 2 : 0;
}
static int ra_partner(void) {
    return g_partner_nitro && ad.type == AD_PARTNER && !ad.wants && !ad.backing && !ad.slow &&
        (ad.mode == AD_WAY || (ad.mode == AD_RACE && rc_moved())) &&
        ad.car.a == hs.car.a && ad.car.b == hs.car.b;
}
