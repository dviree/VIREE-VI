/* bends.h - braking for bends while you drive yourself (newer game update; asked for by the user, 2026-12-29). Where the way goes is known from
 * the race's course or the map's GPS line, the route slots that race.h and the own driver read. How fast each bend can be taken is worked out as
 * our own driver does it (own/pilot.h, after AutoDriveUnlocked 2.0, MIT): the way in steps of 3 m, smoothed, sqrt(grip / bend), and back from
 * there how early it has to brake. helps.h's thread pushes the car back by as much as it is too fast, with the push that steadies it.
 * It never steers, never brakes below 25 km/h, and rests with the handbrake, in the air, after a hit, off the way, and while Auto Drive drives. */
#include <xmmintrin.h>
#define BN_STEP 3.f
#define BN_BACK 8                 /* points behind the car, for the smoothing */
#define BN_MOST 150
#define BN_LEAST 7.f              /* m/s */
#define BN_PUSH 12.f              /* m/s2 at most: the slowing below, and what the engine pulls with the gas floored */
static const float BN_GRIP[3] = { 0.f, 11.5f, 8.5f }, BN_SLOWS[3] = { 0.f, 6.5f, 5.f }; /* light: late and quick; strong: early and slow */
static struct { float p[BN_MOST + BN_BACK][2], may[BN_MOST]; int n; } bn;

static float bn_root(float x) { return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(x))); }
/* the way ahead of the car out of a route, and how fast each 3 m of it can be taken. 0 = it is not on it, or not along it */
static int bn_look(const float (*r)[4], int n, float x, float y, const float v[2], float speed, int level) {
    float best = 1e9f, ux = v[0] / speed, uy = v[1] / speed, all = 0.f, want = 60.f + speed * speed / (2.f * BN_SLOWS[level]) + speed;
    int at = -1, dir = 1, round, i, m = 0, back = 0;
    float k = 0.f;
    bn.n = 0;
    if (n < 2) return 0;
    for (i = 0; i + 1 < n; i++) {
        float dx = r[i + 1][0] - r[i][0], dy = r[i + 1][1] - r[i][1], l = gw_len(dx, dy), t, off, along;
        if (all < 1000.f) all += l;
        if (l < .05f) continue;
        t = ((x - r[i][0]) * dx + (y - r[i][1]) * dy) / (l * l);
        t = t < 0.f ? 0.f : t > 1.f ? 1.f : t;
        off = gw_len(r[i][0] + dx * t - x, r[i][1] + dy * t - y);
        along = (dx * ux + dy * uy) / l;
        if (off < best && (along > .7f || along < -.7f)) { best = off; at = i; k = t; dir = along > 0.f ? 1 : -1; }
    }
    if (at < 0 || best > 14.f) return 0;
    round = all > 800.f && gw_len(r[0][0] - r[n - 1][0], r[0][1] - r[n - 1][1]) < 40.f;
    /* back a little first, then ahead, every 3 m */
    float px = r[at][0] + (r[at + 1][0] - r[at][0]) * k, py = r[at][1] + (r[at + 1][1] - r[at][1]) * k;
    float b[BN_BACK][2];
    for (int pass = 0; pass < 2; pass++) {
        int d = pass ? dir : -dir, j = d > 0 ? at + 1 : at, steps = 0;
        float cx = px, cy = py, left = BN_STEP;
        if (pass) {
            for (i = back; i-- > 0; m++) { bn.p[m][0] = b[i][0]; bn.p[m][1] = b[i][1]; }
            bn.p[m][0] = px; bn.p[m++][1] = py;
        }
        while (steps++ < 2 * n + 400 && (pass ? m < BN_MOST + BN_BACK && (float)(m - back) * BN_STEP < want : back < BN_BACK)) {
            if (j < 0 || j >= n) { if (!round) break; j = j < 0 ? n - 1 : 0; }
            float dx = r[j][0] - cx, dy = r[j][1] - cy, l = gw_len(dx, dy);
            if (l < left) { left -= l; cx = r[j][0]; cy = r[j][1]; j += d; continue; }
            cx += dx * left / l; cy += dy * left / l; left = BN_STEP;
            if (pass) { bn.p[m][0] = cx; bn.p[m++][1] = cy; }
            else { b[back][0] = cx; b[back++][1] = cy; }
        }
    }
    if (m < back + 8) return 0;
    for (int go = 0; go < 12; go++) { /* the corners that a route has where the road only bends */
        float wx = bn.p[0][0], wy = bn.p[0][1];
        for (i = 1; i + 1 < m; i++) {
            float ox = bn.p[i][0], oy = bn.p[i][1];
            bn.p[i][0] = (wx + 2.f * ox + bn.p[i + 1][0]) * .25f; bn.p[i][1] = (wy + 2.f * oy + bn.p[i + 1][1]) * .25f;
            wx = ox; wy = oy;
        }
    }
    for (i = 0; i < m - back; i++) {
        int c = i + back, a = c < 4 ? 0 : c - 4, e = c + 4 > m - 1 ? m - 1 : c + 4;
        float ax = bn.p[c][0] - bn.p[a][0], ay = bn.p[c][1] - bn.p[a][1], ex = bn.p[e][0] - bn.p[c][0], ey_ = bn.p[e][1] - bn.p[c][1];
        float l = (gw_len(ax, ay) + gw_len(ex, ey_)) * .5f, side = ax * ey_ - ay * ex, on = ax * ex + ay * ey_, turn;
        bn.may[i] = 1e3f;
        if (l < 1.f || c == a || c == e) continue;
        turn = on > 0.f ? hs_deg(side < 0.f ? -side : side, on) : 90.f;
        turn = turn / 57.29578f / l;
        if (turn > 1e-4f) bn.may[i] = bn_root(BN_GRIP[level] / turn);
        if (bn.may[i] < BN_LEAST) bn.may[i] = BN_LEAST;
    }
    bn.n = m - back;
    for (i = bn.n; i-- > 1;) { float q = bn_root(bn.may[i] * bn.may[i] + 2.f * BN_SLOWS[level] * BN_STEP); if (q < bn.may[i - 1]) bn.may[i - 1] = q; }
    return bn.n;
}
/* m/s2 to push it back with, gone metres after that look */
static float bn_push(float gone, float speed) {
    int i = (int)(gone / BN_STEP + .5f);
    float over;
    if (!bn.n || i < 0 || i >= bn.n) return 0.f;
    over = speed - bn.may[i];
    if (over <= .3f) return 0.f;
    over = (over - .3f) * 8.f; /* 1.8 m/s too fast: all of it */
    return over > BN_PUSH ? BN_PUSH : over;
}
