/* stick.h - Stick to ground: the car is pressed down where the road falls away under it, so that it keeps its wheels on a crest, and for a moment once they are
 * off, so that it comes back sooner. Nothing on an even road. Our own; Leonida Menu has a setting of that name, how it does it was not looked at.
 * helps.h asks and pushes for the player and the game's drivers, own/driver.cpp for its own. */
#ifndef VI_STICK_H
#define VI_STICK_H
#define ST_LEAST 8.f /* m/s: slower than that nothing is pressed */
struct st_car {
    double when, off;          /* the frame before, and when the wheels came off */
    float vz, az, from;        /* m/s up, m/s2 up (smoothed), m/s up when they came off */
    int on;                    /* 0 = begins, 1 = on its wheels, 2 = off them, 3 = off them and left alone until it stands again */
    int frames, hops; float most; /* for the log */
};
/* m/s2 downwards. level: 0 off, 1 light, 2 strong; v: m/s, vz: of it upwards */
static inline float st_press(struct st_car *s, unsigned level, int wheels, float v, float vz, double now) {
    static const float back[3] = { 0.f, .7f, 1.3f }, cap[3] = { 0.f, 8.f, 16.f }, air[3] = { 0.f, 8.f, 16.f }, whiles[3] = { 0.f, .35f, .6f }, falls[3] = { 0.f, 1.5f, 2.5f };
    float dt = (float)(now - s->when), p = 0.f;
    if (!level || level > 2 || !(vz > -100.f && vz < 100.f) || !(v < 200.f)) { s->on = 0; s->when = now; return 0.f; }
    if (dt < .002f && s->on) return 0.f;
    if (dt > .15f || !s->on) { s->on = wheels ? 1 : 3; s->az = 0.f; s->vz = vz; s->when = now; return 0.f; }
    s->az += .35f * ((vz - s->vz) / dt - s->az);
    s->vz = vz; s->when = now;
    if (wheels) {
        float falling = -s->az - 1.5f; /* the road falls away faster and faster: that much less weight is on the wheels */
        if (s->on != 1) { s->on = 1; s->az = 0.f; return 0.f; } /* it has just landed */
        p = back[level] * falling;
        if (p > cap[level]) p = cap[level];
    } else {
        if (s->on == 1) { s->on = 2; s->off = now; s->from = vz < 0.f ? vz : 0.f; if (v > ST_LEAST) s->hops++; }
        /* a moment only, and not once it falls: a long jump is left as it is, and it does not land harder for it */
        if (s->on == 2 && (now - s->off > whiles[level] || vz < s->from - falls[level])) s->on = 3;
        if (s->on == 2) p = air[level];
    }
    if (!(v > ST_LEAST) || !(p > .5f)) return 0.f;
    s->frames++;
    if (p > s->most) s->most = p;
    return p;
}
#endif
