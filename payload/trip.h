/* Fast travel (newer game update).
 *  - Hotels: into and out of the rooms, after Sprint Indoors & Hotel Fast Travel by Derksniff (MIT), with its places.
 *  - Skip Trip: the car and you are put down on the road by the waypoint, after AutoDriveUnlocked 2.0's (MIT).
 *  - The lights flash at a car ahead (auto_flash), with the game's functions as in NoseeMods' flash to pass (idea only).
 * All of it through the game's own script functions (calls.h), found by the id each holds in its code. What the screen shows
 * is a notification: nothing is drawn. The controller is only read (asm/calls.s): the game sees the press too. */
enum { TF_FADE, TF_REVOKE, TF_FADED, TF_FREEZE, TF_COORDS, TF_PLACE, TF_HEAD, TF_HEADING, TF_COLL,
       TF_GROUND, TF_STAND, TF_CLOCK, TF_CAM, TF_HIGH, TF_MODEL, TF_BOAT, TF_HELI, TF_PLANE, TF_TRAIN, TF_LIGHT, TF_LIGHTIS, TF_LIGHTBACK, TF_BLINK, TF_N };
static const struct { uint64_t id; const char *name; } TF[TF_N] = {
    { 0xF9D89F596FC8A650ull, "fade out" }, { 0x4CEEDCC24AA10604ull, "fade in" }, { 0x20D007B80AB8D37Full, "is it dark" }, { 0x294E68AB82610485ull, "hold still" },
    { 0xF9F5FD94F97BC258ull, "put a person" }, { 0x53E25C7ADC65CCAEull, "put a car" }, { 0xBA3B9AE430D463F9ull, "turn" }, { 0x91D0AAF83DCF226Aull, "which way" },
    { 0x9D5FCC36F5C8DF0Eull, "load the ground" }, { 0x9CE61954D5D63565ull, "the ground" }, { 0xFE1F80AD8D9CCCDAull, "onto the wheels" },
    { 0x88FE2CC95483DAE3ull, "the clock" }, { 0x19A22EB794602C16ull, "the camera" }, { 0x12754704D63DB404ull, "the map's height" }, { 0x6DEF2C9A2589560Cull, "the model" },
    { 0xA48BC4EA86630383ull, "a boat" }, { 0x6241EB3F464A92E9ull, "a helicopter" }, { 0x535078529427C5E3ull, "a plane" }, { 0x3E120E8B03F73707ull, "a train" },
    { 0x322DBCF7D628E999ull, "the lights" }, { 0x67AB7A0838693A63ull, "are they on" }, { 0xE4DD7ADCA161102Bull, "the lights back" }, { 0x1561A233A564614Aull, "the indicators" } };
#define TV_FULL 0xE3A0BAC9u /* the game's groups of lights */
#define TV_LOW 0xC6A2C4F2u
#define TV_FADE_ID 0x0AD5C1Fu
#define TV_FADE_MS 600u
#define PD_R3 0x4u
#define PD_UP 0x10u
#define PD_RIGHT 0x20u
#define PD_DOWN 0x40u
#define PD_LEFT 0x80u
#define PD_TRIANGLE 0x1000u

static struct { uint32_t pid, fn[TF_N]; int in; } tf;
static char g_tv_say[96] = "";       /* for the web page */
static volatile int g_tv_ask;        /* web page: 1 = skip the trip, 2 .. 5 = the hotel's choice 0 .. 3, 6 = back from it */
enum { TV_NONE, TV_DARK, TV_LOAD, TV_REST, TV_END };
static struct {
    uint32_t pid; int step, car, dark, held, moved, wait, home, was, alt, plain; /* was: Auto Drive drove when it was asked for */
    unsigned long at, next, since; struct ent who; float from[4], to[4], first[4], head, back, secs, end[4], ehead; int ends, side, seen; unsigned long asked; /* end: where the GPS line to the waypoint ends (ends: 1 = known, 2 = the car waits there); seen: a road was found near the waypoint, side: the car waits at it; plain: the game took the height as it was given; alt: places tried beside the first one */
    const char *say; char name[64];
} tv;

static int tf_open(void) {
    if (tf.pid != sc.pid) { memset(&tf, 0, sizeof tf); tf.pid = sc.pid; }
    if (tf.in) return tf.in;
    uint64_t id[TF_N];
    char no[300] = "";
    size_t k = 0;
    for (int i = 0; i < TF_N; i++) id[i] = TF[i].id;
    gw_find(id, tf.fn, TF_N);
    for (int i = 0; i < TF_N; i++) if (!tf.fn[i] && k < sizeof no - 40) k += (size_t)snprintf(no + k, sizeof no - k, "%s%s", k ? ", " : "", TF[i].name);
    tf.in = tf.fn[TF_FREEZE] && tf.fn[TF_HEAD] ? 1 : -1;
    logmsg(tf.in > 0 && !k ? "OK" : "WARN", "travel: the game's functions: put a person %08x, a car %08x, fade %08x, lights %08x, indicators %08x%s%s", tf.fn[TF_COORDS], tf.fn[TF_PLACE], tf.fn[TF_FADE],
           tf.fn[TF_LIGHT], tf.fn[TF_BLINK], k ? "; not found: " : "", no);
    return tf.in;
}
static void tv_vec(uint64_t w[2], const float p[3], float up) { float q[4] = { p[0], p[1], p[2] + up, 0.f }; memcpy(w, q, 16); }
static int tv_has(int f) { return tf.fn[f] != 0; }
/* yes or no; one that is not there says no */
static int tv_is(int f, const uint64_t a[10]) { uint64_t r[2]; return tv_has(f) && !sc_call(tf.fn[f], a, r) && (r[0] & 0xff); }
static int tv_freeze(int on) { return sc_ent(tf.fn[TF_FREEZE], tv.who, (uint64_t)on, NULL); }
/* Every height here is the middle of the body, and SET_ENTITY_COORDS takes that of the feet: it puts a person 1.03 m above what it is given. The console,
 * v2.0.88: in The Y Hotel's corridor, 2.70 m high, that was the head in the ceiling, and twice the player hung there and could not move. */
#define TV_FEET (-.9f)
static int tv_place(const float p[3], float head, int car) {
    uint64_t w[2];
    int bad;
    tv_vec(w, p, car || tv.plain ? 0.f : TV_FEET);
    if (car) bad = sc_call(tf.fn[TF_PLACE], (uint64_t[10]){ tv.who.a, tv.who.b, w[0], w[1], 0, 0, 0, 0 }, NULL);
    else bad = sc_call(tf.fn[TF_COORDS], (uint64_t[10]){ tv.who.a, tv.who.b, w[0], w[1], 0, 0, 0, 0, sc_f(-1.f) }, NULL);
    return bad | sc_ent(tf.fn[TF_HEAD], tv.who, sc_f(head), NULL);
}
/* the ground at most `down` m below, only where the game has loaded it */
static int tv_ground(const float p[3], float up, float down, float *z) {
    uint64_t w[2];
    float g;
    tv_vec(w, p, up);
    if (!tv_is(TF_GROUND, (uint64_t[10]){ w[0], w[1], sc.base + SC_ARGS + 16, sc.base + SC_ARGS + 32 }) || rd(sc.pid, sc.base + SC_ARGS + 16, &g, 4)) return 0;
    if (!__builtin_isfinite(g) || g > p[2] + up + .1f || g < p[2] - down) return 0;
    *z = g;
    return 1;
}
/* the road nearest to the waypoint: 1 = found, with its lane's direction */
static int tv_road(float road[3], float *head) {
    float high[3] = { tv.to[2], tv.from[2], 0.f }, best = 300.f, o[4], h, m;
    uint64_t w[2], r[2];
    int n = 2, got = 0;
    if (tv_has(TF_HIGH) && !sc_call(tf.fn[TF_HIGH], (uint64_t[10]){ sc_f(tv.to[0]), sc_f(tv.to[1]) }, r)) { memcpy(&m, r, 4); if (__builtin_isfinite(m) && m > -200.f && m < 2000.f) high[n++] = m; }
    for (int i = n - 1; i >= 0; i--) {
        float q[3] = { tv.to[0], tv.to[1], high[i] };
        tv_vec(w, q, 0.f);
        if (sc_call(FL_NODE, (uint64_t[10]){ w[0], w[1], sc.base + SC_ARGS + 16, sc.base + SC_ARGS + 32, 1, sc_f(3.f), 0 }, r) || !(r[0] & 0xff) ||
            rd(sc.pid, sc.base + SC_ARGS + 16, o, 16) || rd(sc.pid, sc.base + SC_ARGS + 32, &h, 4)) continue;
        if (!__builtin_isfinite(o[0]) || !__builtin_isfinite(o[1]) || !__builtin_isfinite(o[2]) || !__builtin_isfinite(h) || (m = ad_dist(o, tv.to)) >= best) continue;
        best = m; got = 1;
        memcpy(road, o, 12);
        *head = h > 6.3f || h < -6.3f ? h * .01745329f : h; /* this game's are radians */
    }
    return got;
}
/* where the GPS line to the waypoint ends: on a road, also where the search near the waypoint finds none (the console, v2.0.109: three
 * times at -637, 1944, while 97 m from there it went well) */
static void tv_line(void) {
    static float p[RC_MOST][4];
    uint32_t sum;
    int n = own_route(0, p, RC_MOST, &sum), e, b;
    if (n < 2) return;
    e = ad_dist(p[0], tv.to) < ad_dist(p[n - 1], tv.to) ? 0 : n - 1;
    if (ad_dist(p[e], tv.to) > 400.f) return;
    for (b = e; (e ? b > 0 : b < n - 1) && ad_dist(p[b], p[e]) < 4.f; b += e ? -1 : 1) ;
    float x = p[e][0] - p[b][0], y = p[e][1] - p[b][1];
    memcpy(tv.end, p[e], 12); tv.end[3] = 0.f;
    tv.ehead = tv.back;
    if (x != 0.f || y != 0.f) { x = -x; __asm__("fpatan" : "=t"(tv.ehead) : "0"(y), "u"(x) : "st(1)"); }
    tv.ends = 1;
}
static void tv_way(float h, float *x, float *y) { /* what a heading looks at: 0 = north, on to the west */
    __asm__("fsincos" : "=t"(*y), "=u"(*x) : "0"(h));
    *x = -*x;
}
static void tv_told(const char *lvl, const char *s) {
    snprintf(g_tv_say, sizeof g_tv_say, "%s", s);
    logmsg(lvl, "travel: %s", s);
    notify_raw("VIREE VI | %s", s);
}
static void tv_stop(const char *why) { tv.say = why; tv.step = TV_END; tv.next = 0; }
static void tv_begin(unsigned long now) {
    tv.pid = sc.pid; tv.step = TV_DARK; tv.at = tv.since = now; tv.next = 0;
    if (tv_has(TF_FADE) && tv_has(TF_REVOKE)) { /* counted before the call: one without an answer may have gone through */
        tv.dark = 1;
        sc_call(tf.fn[TF_FADE], (uint64_t[10]){ TV_FADE_ID, TV_FADE_MS, 0, 0, 0, 0, 0, 21 }, NULL);
    }
}
static int ph_open(void); /* phone.h: the phone is up, the buttons are for that */
static void tv_skip(uint32_t pid, uint64_t base, unsigned long now) {
    struct ent me, car;
    float to[4], at[4];
    uint64_t r[2], m[2];
    int c;
    if (tv.step) return;
    if (sc_open(pid, base)) { tv_told("WARN", "another mod is in the way"); return; }
    if (ph_open()) { tv_told("WARN", "put the phone away first"); return; }
    if (tf_open() < 0 || !tv_has(TF_PLACE) || fl_open() < 0) { tv_told("WARN", "not in this version of the game"); return; }
    if ((c = sc_car(&me, &car))) { tv_told("WARN", c < 0 ? "the game is paused" : "get in a car first"); return; }
    if ((c = sc_drives(me, car)) != 1) { tv_told("WARN", c < 0 ? "the game is paused" : "sit in the driver's seat first"); return; }
    if (tv_has(TF_MODEL) && !sc_ent(tf.fn[TF_MODEL], car, 0, m))
        for (int f = TF_BOAT; f <= TF_TRAIN; f++) if (tv_is(f, (uint64_t[10]){ m[0] })) { tv_told("WARN", "only with a car or a motorcycle"); return; }
    if ((c = ad_way(to)) != 1) { tv_told("WARN", c < 0 ? "the game is paused" : "put a waypoint on the map first"); return; }
    if (sc_ent(SC_POS, car, 0, r)) { tv_told("WARN", "the game is paused"); return; }
    memcpy(at, r, 16);
    float far = ad_dist(at, to);
    if (far < 100.f) { tv_told("INFO", "you are already there"); return; }
    memset(&tv, 0, sizeof tv);
    tv.was = ad.mode != AD_OFF;
    if (tv.was) ad_end("OK", "off");
    tv.car = 1; tv.who = car;
    memcpy(tv.from, at, 16); memcpy(tv.to, to, 16);
    if (tv_has(TF_HEADING) && !sc_ent(tf.fn[TF_HEADING], car, 0, r)) memcpy(&tv.back, r, 4);
    tv.secs = far * 1.3f / 25.f;
    tv_line();
    snprintf(tv.name, sizeof tv.name, "Skip Trip");
    logmsg("INFO", "travel: skip: %.0f m, from %.0f %.0f %.0f to %.0f %.0f", (double)far, (double)at[0], (double)at[1], (double)at[2], (double)to[0], (double)to[1]);
    tv_begin(now);
}
/* what is held goes back, each until the game has answered */
static int tv_back(void) {
    if (tv.held) { if (tv_freeze(0)) return -1; tv.held = 0; }
    if (tv.dark) { if (sc_call(tf.fn[TF_REVOKE], (uint64_t[10]){ TV_FADE_ID, TV_FADE_MS, 21 }, NULL)) return -1; tv.dark = 0; }
    return 0;
}
/* On foot: does the player stand inside something? The console, v2.0.88, The Y Hotel: hung in the ceiling, the "floor" over the
 * middle of the body, and nothing moved any more. 1 = yes, 0 = no, -1 = no answer */
static int tv_inside(struct ent me, const float to[4], float p[4]) {
    uint64_t r[2];
    float z;
    if (sc_ent(SC_POS, me, 0, r)) return -1;
    memcpy(p, r, 16);
    if (p[2] > to[2] + .6f) return 1;
    return tv_has(TF_GROUND) && tv_ground(p, 1.f, 3.f, &z) && z > p[2] - .4f;
}
/* The console, v2.0.98, The Y Hotel, D-pad Up to the gym: the phone opened on the same press, the trip went well and the screen stayed
 * black until the game was closed. So: is it light again afterwards? If not, the fade is taken back once more, and the log says it. */
static struct { uint32_t pid; int looks; unsigned long next; } li;
static void li_look(unsigned long now) {
    uint64_t r[2];
    if (!li.looks || li.pid != sc.pid || (long)(now - li.next) < 0) return;
    li.next = now + 1500ul;
    if (!tv_has(TF_FADED) || sc_call(tf.fn[TF_FADED], (uint64_t[10]){ 0 }, r)) return;
    if (!(r[0] & 0xff)) { if (li.looks < 6) logmsg("OK", "travel: the screen is light again"); li.looks = 0; return; }
    logmsg("WARN", "travel: the screen is still dark: the fade is taken back again%s", --li.looks ? "" : ", for the last time");
    sc_call(tf.fn[TF_REVOKE], (uint64_t[10]){ TV_FADE_ID, TV_FADE_MS, 21 }, NULL);
}
/* Skip Trip: does the car stay where it was put (the user, v2.0.123: "glitched", and the log ended there)? One that fell through a road that was not
 * there yet is put back on it. */
static struct { uint32_t pid; int looks, again; unsigned long next; struct ent car; float to[4], head; } cl;
static void cl_look(unsigned long now) {
    uint64_t r[2], w[2];
    float p[4], z = 0.f;
    if (!cl.looks || cl.pid != sc.pid || (long)(now - cl.next) < 0) return;
    cl.next = now + 2000ul;
    if (sc_ent(SC_POS, cl.car, 0, r)) return;
    memcpy(p, r, 16);
    cl.looks--;
    int under = !tv_has(TF_GROUND) || tv_ground(p, 2.f, 8.f, &z), fell = !under && p[2] < cl.to[2] - 4.f;
    logmsg("INFO", "travel: the car is at %.1f %.1f %.1f, put at %.1f %.1f %.1f; ground %s %.1f", (double)p[0], (double)p[1], (double)p[2], (double)cl.to[0], (double)cl.to[1], (double)cl.to[2], under ? "at" : "not seen", (double)z);
    if (!fell || cl.again >= 2 || tv.who.a != cl.car.a || tv.who.b != cl.car.b) return;
    tv_vec(w, cl.to, 0.f);
    if (tv_has(TF_COLL)) sc_call(tf.fn[TF_COLL], (uint64_t[10]){ w[0], w[1] }, NULL);
    if (!tv_ground(cl.to, 3.f, 8.f, &z)) { if (cl.looks < 1) cl.looks = 1; cl.next = now + 500ul; return; }
    float up[4] = { cl.to[0], cl.to[1], z + .8f, 0.f };
    cl.again++; cl.looks = 3;
    logmsg("WARN", "travel: the car fell through the road: put on it again");
    if (!tv_place(up, cl.head, 1) && tv_has(TF_STAND)) sc_call(tf.fn[TF_STAND], (uint64_t[10]){ cl.car.a, cl.car.b, 1, 0, 1 }, NULL);
}
static void ht_landed(void);
static void ht_home(uint32_t pid, uint64_t base, unsigned long now);
static void tv_tick(unsigned long now) {
    uint64_t w[2];
    float road[4] = { 0 }, z, head;
    unsigned long t = now - tv.at;
    if (tv.step == TV_NONE || (long)(now - tv.next) < 0) return;
    tv.next = now + 150ul;
    if (tv.step != TV_END && now - tv.since > 45000ul) tv_stop("the game did not answer: you are where you were");
    if (tv.step == TV_DARK) {
        if (tv.dark && t < 2000ul && !tv_is(TF_FADED, (uint64_t[10]){ 0 })) return;
        tv.held = 1;
        if (tv_freeze(1)) return;
        tv_vec(w, tv.to, 0.f);
        if (tv.car) { /* The car goes there at once, held still in the dark, and the game loads the world around you as it always does. The source
                       * has it load the far place instead (SET_FOCUS_POS_AND_VEL, LOAD_SCENE_START_SPHERE), and on the console it went on loading
                       * that place afterwards: no cars, no road to hit further away, the graphics memory full (v2.0.81's log). */
            float high[4] = { tv.to[0], tv.to[1], tv.to[2] + 2.f, 0.f }, m;
            uint64_t r[2];
            if (tv_has(TF_HIGH) && !sc_call(tf.fn[TF_HIGH], (uint64_t[10]){ sc_f(high[0]), sc_f(high[1]) }, r)) { memcpy(&m, r, 4); if (__builtin_isfinite(m) && m > -200.f && m < 2000.f) high[2] = m + 2.f; }
            tv.moved = 1;
            if (tv_place(high, tv.back, 1)) return;
        } else {
            if (tv_has(TF_COLL)) sc_call(tf.fn[TF_COLL], (uint64_t[10]){ w[0], w[1] }, NULL);
            tv.moved = 1;
            if (tv_place(tv.to, tv.head, 0)) return;
            if (tv_has(TF_CAM)) sc_call(tf.fn[TF_CAM], (uint64_t[10]){ 0, 0 }, NULL);
        }
        tv.at = now; tv.step = TV_LOAD;
    } else if (tv.step == TV_LOAD && !tv.car) { /* let go on the floor while it is still dark */
        if (!tv.plain) { /* not that high up in this game after all: never under the floor */
            uint64_t r[2];
            float p[4];
            if (sc_ent(SC_POS, tv.who, 0, r)) return;
            memcpy(p, r, 16);
            if (p[2] < tv.to[2] - .4f) {
                logmsg("WARN", "travel: put at %.2f, stands at %.2f: the height as it is", (double)tv.to[2], (double)p[2]);
                tv.plain = 1;
                tv_place(tv.to, tv.head, 0);
                tv.at = now;
                return;
            }
        }
        if (t < 1000ul || (t < 6000ul && tv_has(TF_GROUND) && !tv_ground(tv.to, 1.f, 3.f, &z))) return;
        if (t >= 6000ul) logmsg("WARN", "travel: no floor seen there: let go anyway");
        if (tv_freeze(0)) return;
        tv.held = 0; tv.at = now; tv.step = TV_REST;
    } else if (tv.step == TV_LOAD) {
        tv_vec(w, tv.to, 0.f);
        if (t > 16000ul) {
            logmsg("WARN", "travel: %s, the GPS line's end %s", !tv.seen ? "the game knows no road there" : "a road is known there, but no ground was seen under it", tv.ends ? "no better" : "not known");
            tv_stop("no road near the waypoint: you are where you were");
            return;
        }
        if (t < 2000ul) return;
        if (tv.ends == 2 || !tv_road(road, &head)) {
            if (tv.ends == 1 && t > 5000ul) { /* the car waits there from now on, and that part of the world comes in */
                logmsg("INFO", "travel: %s: to the end of the GPS line, %.0f m from the waypoint", tv.seen ? "no ground seen" : "no road known there", (double)ad_dist(tv.end, tv.to));
                float up[4] = { tv.end[0], tv.end[1], tv.end[2] + 2.f, 0.f };
                tv.ends = 2; tv.asked = now;
                tv_place(up, tv.ehead, 1);
                return;
            }
            if (tv.ends != 2 || now - tv.asked < 2500ul) return; /* the houses there come after the ground (the user, v2.0.123) */
            memcpy(road, tv.end, 12); head = tv.ehead;
        } else if (!tv.seen) { tv.seen = 1; tv.asked = now; }
        tv_vec(w, road, 0.f);
        if (tv_has(TF_COLL)) sc_call(tf.fn[TF_COLL], (uint64_t[10]){ w[0], w[1] }, NULL);
        if (tv_has(TF_GROUND) && !tv_ground(road, 3.f, 8.f, &z)) {
            if (tv.ends != 2 && !tv.side && now - tv.asked > 1200ul) { /* the road is there, its ground not yet: wait at the road itself */
                float up[4] = { road[0], road[1], road[2] + 2.f, 0.f };
                logmsg("INFO", "travel: a road %.0f m from the waypoint, no ground yet: waits there", (double)ad_dist(road, tv.to));
                tv.side = 1;
                tv_place(up, head, 1);
            } else if (tv.ends == 1 && t > 7000ul) {
                float up[4] = { tv.end[0], tv.end[1], tv.end[2] + 2.f, 0.f };
                logmsg("INFO", "travel: still no ground: to the end of the GPS line, %.0f m from the waypoint", (double)ad_dist(tv.end, tv.to));
                tv.ends = 2; tv.asked = now;
                tv_place(up, tv.ehead, 1);
            }
            return;
        }
        if (tv_has(TF_GROUND)) road[2] = z;
        road[2] += .8f;
        tv.moved = 1;
        if (tv_place(road, head, 1)) return;
        if (tv_has(TF_STAND)) sc_call(tf.fn[TF_STAND], (uint64_t[10]){ tv.who.a, tv.who.b, 1, 0, 1 }, NULL);
        if (tv_freeze(0)) return;
        tv.held = 0;
        logmsg("OK", "travel: put down %.0f m from the waypoint after %lu ms", (double)ad_dist(road, tv.to), t);
        cl.pid = sc.pid; cl.looks = 4; cl.again = 0; cl.next = now + 1500ul; cl.car = tv.who; cl.head = head; memcpy(cl.to, road, 12);
        tv.at = now; tv.step = TV_REST;
    } else if (tv.step == TV_REST) {
        if (t < (tv.car ? 700ul : 1600ul)) return;
        if (!tv.car) { /* still dark: one that stands in a door or a wall is put beside it: behind, in front, or back where the trip began */
            float p[4], s, c, step;
            int in = tv_inside(tv.who, tv.to, p);
            if (in < 0) return;
            if (in) {
                logmsg("WARN", "travel: stands inside something: at %.2f %.2f %.2f, put at %.2f %.2f %.2f", (double)p[0], (double)p[1], (double)p[2], (double)tv.to[0], (double)tv.to[1], (double)tv.to[2]);
                if (!tv.alt) memcpy(tv.first, tv.to, 16);
                if (tv.home || tv.alt >= 2) { tv_stop("no room to stand there: you are where you were"); return; }
                step = tv.alt++ ? 2.2f : -1.2f;
                tv_way(tv.head, &s, &c);
                tv.to[0] = tv.first[0] + s * step; tv.to[1] = tv.first[1] + c * step;
                tv.held = 1;
                tv_freeze(1);
                tv_place(tv.to, tv.head, 0);
                tv.at = now; tv.step = TV_LOAD;
                return;
            }
        }
        if (tv.car && tv_has(TF_CLOCK)) { /* as long as the trip would have taken, 30 seconds of the game for each */
            uint32_t s = (uint32_t)(tv.secs * 30.f);
            if (s > 6u * 3600u) s = 6u * 3600u;
            sc_call(tf.fn[TF_CLOCK], (uint64_t[10]){ s / 3600, s / 60 % 60, s % 60 }, NULL);
        }
        tv_stop(NULL);
    } else if (tv.step == TV_END) {
        if (tv.say && tv.moved) { if (tv_place(tv.from, tv.back, tv.car)) { tv.next = now + 500ul; return; } tv.moved = 0; tv.wait = tv.car && tv.held; tv.at = now; return; }
        if (tv.wait) { /* let go only on ground that is there again */
            tv_vec(w, tv.from, 0.f);
            if (tv_has(TF_COLL)) sc_call(tf.fn[TF_COLL], (uint64_t[10]){ w[0], w[1] }, NULL);
            if (t < 1500ul || (t < 8000ul && tv_has(TF_GROUND) && !tv_ground(tv.from, 1.f, 5.f, &z))) return;
            tv.wait = 0;
        }
        if (tv_back()) { tv.next = now + 300ul; return; } /* paused: again */
        tv.step = TV_NONE;
        if (tv_has(TF_FADE) && tv_has(TF_REVOKE)) { li.pid = sc.pid; li.looks = 6; li.next = now + 2000ul; }
        if (tv.say) tv_told("WARN", tv.say);
        else { snprintf(g_tv_say, sizeof g_tv_say, "there"); logmsg("OK", "travel: %s: there, %lu ms", tv.name, now - tv.since); }
        if (!tv.car) ht_landed();
    }
}

/* ---- the hotels: places and headings (radians) are Derksniff's hotel_table.inl ---- */
struct spot { float x, y, z, h; };
static const struct hotel {
    const char *name, *down, *up; /* down, up: what the room's door offers */
    struct spot in[13]; int nin;
    struct spot out[10]; int nout;
    struct spot land, room, top, floor[3]; int floors; /* room: past the door; top: what "up" goes to */
    uint32_t menu, away;          /* bit n: this way out offers the floors; it is away from the room (a gym) */
} HT[3] = {
    { "Bayside Apartments", "Parking lot", "Lobby", { { -467.80f, 1232.26f, 3.85f, 1.5f }, { -481.69f, 1223.68f, 3.84f, 5.4f }, { -479.83f, 1234.00f, 3.84f, 3.9f } }, 3,
      { { -476.02f, 1231.23f, 8.05f, 2.3f } }, 1, { -483.22f, 1222.09f, 3.83f, 2.191f }, { -476.02f, 1231.23f, 8.05f, 5.4416f }, { -465.72f, 1231.95f, 3.48f, 4.680f }, { { 0 } }, 0, 0, 0 },
    { "The Y Hotel", "Lobby", "Gym", { { 1960.37f, 1573.00f, 4.54f, 6.1f }, { 1893.18f, 1600.34f, 5.48f, 4.5f }, { 1995.89f, 1580.97f, 4.54f, 1.6f } }, 3,
      { { 1999.44f, 1585.73f, 25.72f, 3.2f }, { 1902.62f, 1593.14f, 10.71f, 5.635f }, { 1903.51f, 1582.33f, 10.71f, 1.864f } }, 3,
      { 1960.37f, 1568.60f, 4.54f, 3.329f }, { 1999.44f, 1585.73f, 25.72f, .058f } /* outside its door, facing it. The source's own, 2 m further, is behind a shut door: stuck (the console, v2.0.80) */, { 1905.50f, 1582.65f, 10.71f, 4.521f }, { { 0 } }, 0, 0, 0x6 },
    { "Pegassi Residences", "Lobby", NULL,
      { { -27.55f, -939.14f, 9.67f, 5.1f }, { -26.77f, -941.51f, 9.67f, 5.288f }, { -22.24f, -956.90f, 9.67f, 5.151f }, { -30.29f, -930.51f, 9.67f, 5.057f }, { -30.49f, -930.50f, 3.72f, 5.105f },
        { -27.67f, -939.13f, 3.72f, 4.923f }, { -26.94f, -941.38f, 3.72f, 4.902f }, { -22.06f, -956.96f, 3.72f, 4.824f }, { -12.90f, -924.93f, 14.67f, 5.352f }, { -12.82f, -924.82f, 18.67f, 5.134f },
        { -12.79f, -924.85f, 22.67f, 4.860f }, { -12.79f, -924.87f, 26.67f, 5.325f }, { -16.85f, -936.19f, 35.28f, 4.864f } }, 13,
      { { -16.21f, -948.58f, 189.16f, 1.707f }, { -13.15f, -953.75f, 184.36f, 3.074f }, { -13.13f, -953.75f, 189.36f, 2.920f }, { -13.01f, -953.71f, 194.36f, 2.919f }, { -16.22f, -948.67f, 184.36f, 1.383f },
        { -16.21f, -948.62f, 194.36f, 1.407f }, { -5.07f, -952.36f, 164.36f, 1.513f }, { -5.06f, -952.35f, 168.36f, 1.444f }, { -5.06f, -952.30f, 184.36f, 1.578f }, { -4.96f, -952.31f, 189.36f, 1.863f } }, 10,
      { -32.55f, -941.93f, 9.61f, 2.050f }, { 0 }, { 0 }, { { -14.25f, -948.64f, 184.36f, 5.998f }, { -14.56f, -948.86f, 189.16f, 5.981f }, { -14.44f, -949.01f, 194.36f, 0.027f } }, 3, 0xC0, 0 } };
static const struct { uint32_t bit; const char *key; } HK[4] = { { PD_DOWN, "Down" }, { PD_RIGHT, "Right" }, { PD_UP, "Up" }, { PD_LEFT, "Left" } };
static struct {
    uint32_t pid; int on, at, primed; /* on: 1 + the hotel whose choices are up; at: the place stood on, 0 = none */
    unsigned long next, quiet, stairs; struct ent me; float pos[4], head;
    const char *what[4]; struct spot to[4];
    uint32_t block; int kept; unsigned long upto; /* the buttons kept from the game; kept: still, after a choice */
} ht;
/* the last hotel trip: the way back when the place turns out to be a trap (the console, v2.0.80: stuck in the room), and where the player ended up */
static struct { uint32_t pid; int back, looks; unsigned long next; struct ent me; float from[4], head, to[4]; } lt;
static void ht_landed(void) {
    ht.primed = 0; ht.next = 0;
    if (tv.say) return;
    lt.pid = tv.pid; lt.back = tv.home ? 0 : 1; lt.looks = 3; lt.next = tv.since; lt.me = tv.who; lt.head = tv.back;
    memcpy(lt.from, tv.from, 16); memcpy(lt.to, tv.to, 16);
}
static void lt_look(unsigned long now) { /* three times: does the player stand where they were put? */
    uint64_t r[2];
    float p[4], z = 0.f;
    if (!lt.looks || lt.pid != sc.pid || (long)(now - lt.next) < 0) return;
    lt.next = now + 4000ul;
    if (sc_ent(SC_POS, lt.me, 0, r)) return;
    lt.looks--;
    memcpy(p, r, 16);
    int floor_ = tv_has(TF_GROUND) && tv_ground(p, 1.f, 3.f, &z);
    int in = tv_inside(lt.me, lt.to, p);
    logmsg("INFO", "travel: now at %.2f %.2f %.2f, put at %.2f %.2f %.2f; floor %s %.2f", (double)p[0], (double)p[1], (double)p[2], (double)lt.to[0], (double)lt.to[1], (double)lt.to[2], floor_ ? "at" : "not seen", (double)z);
    float x = p[0] - lt.to[0], y = p[1] - lt.to[1];
    if (in > 0 && lt.back && !tv.step && x * x + y * y < .01f) { /* the door came after the player: they cannot move */
        tv_told("WARN", "stuck there: back to the door you came from");
        lt.looks = 0;
        ht_home(sc.pid, sc.base, now);
    }
}
/* As the source: "D-pad Up is the phone", so the buttons of the choice are not the game's while it is up, and after a press not until the
 * button is let go. Not while the phone is up: they are the phone's then. */
static void ht_block(uint32_t m) { if (m != ht.block) { ht.block = m; pb_set(1, m); } }
static uint32_t ht_keys(void);
static void ht_free(void) { ht.kept = 0; ht_block(0); if (ad.mode == AD_OFF && sc.in > 0) ad_pad(0); }
static void ht_drop(void) {
    if (!ht.on) return;
    ht.on = 0;
    if (!ht.kept) ht_free();
}
static int ht_here(const struct spot *s, const float p[4], float h, int turned) {
    float x = p[0] - s->x, y = p[1] - s->y, z = p[2] - s->z, d = h - s->h;
    if (x * x + y * y > 4.f || z > 2.5f || z < -2.5f) return 0;
    while (d > 3.1415927f) d -= 6.2831853f;
    while (d < -3.1415927f) d += 6.2831853f;
    return !turned || (d <= 1.22f && d >= -1.22f);
}
static void ht_choice(int k, const char *what, struct spot to) { ht.what[k] = what; ht.to[k] = to; }
static void ht_offer(int h, int out, int i) {
    const struct hotel *t = &HT[h];
    char s[200];
    size_t k;
    memset(ht.what, 0, sizeof ht.what);
    if (!out || (t->menu >> i & 1)) { /* up to the room */
        if (t->floors) { ht_choice(0, "Lower floor", t->floor[0]); ht_choice(1, "Middle floor", t->floor[1]); ht_choice(2, "Upper floor", t->floor[2]); }
        else ht_choice(0, "Room", t->room);
        if (out) ht_choice(3, "Lobby", t->land);
    } else if (t->away >> i & 1) { ht_choice(0, "Room", t->room); ht_choice(2, "Lobby", t->land); }
    else { ht_choice(0, t->down, t->land); if (t->up) ht_choice(2, t->up, t->top); }
    ht.on = 1 + h;
    k = (size_t)snprintf(s, sizeof s, "%s", t->name);
    for (int q = 0; q < 4; q++) if (ht.what[q]) k += (size_t)snprintf(s + k, sizeof s - k, " | D-pad %s: %s", HK[q].key, ht.what[q]);
    ad_pad(1);
    ad_touched(1);
    ht_block(ph_open() ? 0 : ht_keys());
    logmsg("INFO", "travel: at %s", s);
    notify_raw("VIREE VI | %s", s);
}
static void ht_go(int q, unsigned long now) {
    uint64_t r[2];
    if (!ht.on || q < 0 || q > 3 || !ht.what[q]) return;
    if (ph_open()) { tv_told("WARN", "put the phone away first"); return; }
    if (tv.step || sc_ent(SC_VEH, ht.me, 0, r) || r[0]) return;
    if (sc_ent(SC_POS, ht.me, 0, r)) return;
    memset(&tv, 0, sizeof tv);
    memcpy(tv.from, r, 16);
    tv.who = ht.me; tv.back = ht.head;
    tv.to[0] = ht.to[q].x; tv.to[1] = ht.to[q].y; tv.to[2] = ht.to[q].z; tv.head = ht.to[q].h;
    snprintf(tv.name, sizeof tv.name, "%s, %s", HT[ht.on - 1].name, ht.what[q]);
    ht.kept = 1; ht.upto = 0;
    ht_drop();
    tv_begin(now);
}
static void ht_home(uint32_t pid, uint64_t base, unsigned long now) { /* back to the door the trip began at */
    uint64_t r[2];
    if (tv.step) return;
    if (!lt.back || lt.pid != pid) { tv_told("WARN", "there is no trip to go back from"); return; }
    if (sc_open(pid, base) || sc_call(SC_ME, (uint64_t[10]){ 0 }, r)) { tv_told("WARN", "the game is paused"); return; }
    if (r[0] != lt.me.a || r[1] != lt.me.b || sc_ent(SC_VEH, lt.me, 0, r) || r[0]) { tv_told("WARN", "only on foot, as the one who went there"); return; }
    if (sc_ent(SC_POS, lt.me, 0, r)) return;
    memset(&tv, 0, sizeof tv);
    memcpy(tv.from, r, 16); memcpy(tv.to, lt.from, 16);
    tv.who = lt.me; tv.back = ht.head; tv.head = lt.head; tv.home = 1;
    snprintf(tv.name, sizeof tv.name, "back");
    ht_drop();
    tv_begin(now);
}
static uint32_t ht_keys(void) { uint32_t m = 0; for (int q = 0; q < 4; q++) if (ht.what[q]) m |= HK[q].bit; return m; }
static uint32_t pd_down(void) { /* what has been pressed since the last look */
    uint16_t v = 0, w;
    if (!ad.pad || ph_open() || rd(sc.pid, sc.base + SC_CTL + 2, &v, 2) || !(v & ~0x6303)) return 0;
    w = v & 0x6303; /* 1 and 2 are the stick's and the triggers' (2 was lost here: the stick read as the brakes); L2, R2 and Circle are cine.h's, Cross is phone.h's */
    wr(sc.pid, sc.base + SC_CTL + 2, &w, 2);
    return v & ~0x6303u;
}
static void ht_tick(uint32_t pid, uint64_t base, unsigned long now) {
    uint64_t r[2];
    uint32_t b;
    float near = 1e9f, x, y;
    int at = 0, turned;
    if (ht.pid != pid) { memset(&ht, 0, sizeof ht); ht.pid = pid; ht.next = now + 30000ul; }
    if (ht.kept) { /* the trip is over: until the button is let go */
        if (!ht.upto) ht.upto = now + 5000ul;
        if ((pd_down() & ht.block) && (long)(now - ht.upto) < 0) return;
        ht_free();
    }
    if (!g_hotel || ad.mode != AD_OFF || tv.step) { ht_drop(); return; }
    if (ht.on) ht_block(ph_open() ? 0 : ht_keys());
    if (ht.on && (b = pd_down())) {
        if (b & PD_TRIANGLE) { ht.quiet = now + 20000ul; ht_drop(); return; } /* the game's own elevator: its floors are on the D-pad too */
        for (int q = 0; q < 4; q++) if ((b & HK[q].bit) && ht.what[q]) { ht_go(q, now); return; }
    }
    if ((long)(now - ht.next) < 0) return;
    ht.next = now + 1500ul;
    if (sc_open(pid, base)) return;
    if (sc_call(SC_ME, (uint64_t[10]){ 0 }, r)) { ht.next = now + 3000ul; return; }
    if (!r[0]) return;
    ht.me.a = r[0]; ht.me.b = r[1];
    if (sc_ent(SC_POS, ht.me, 0, r)) return;
    memcpy(ht.pos, r, 16);
    for (int h = 0; h < 3; h++) for (int i = 0; i < HT[h].nin + HT[h].nout; i++) {
        const struct spot *s = i < HT[h].nin ? &HT[h].in[i] : &HT[h].out[i - HT[h].nin];
        x = ht.pos[0] - s->x; y = ht.pos[1] - s->y;
        if (x * x + y * y < near) near = x * x + y * y;
        if (!at && ht_here(s, ht.pos, 0.f, 0)) at = 1 + h * 100 + i;
    }
    if (near > 60.f * 60.f) { ht_drop(); ht.at = 0; ht.primed = 1; return; }
    ht.next = now + 300ul;
    if (tf_open() < 0 || !tv_has(TF_COORDS)) { ht.next = now + 60000ul; return; }
    if (at) { /* on one: which of them is it turned to */
        turned = tv_has(TF_HEADING) && !sc_ent(tf.fn[TF_HEADING], ht.me, 0, r);
        if (turned) memcpy(&ht.head, r, 4);
        at = 0;
        for (int h = 0; h < 3 && !at; h++) for (int i = 0; i < HT[h].nin + HT[h].nout && !at; i++)
            if (ht_here(i < HT[h].nin ? &HT[h].in[i] : &HT[h].out[i - HT[h].nin], ht.pos, ht.head, turned)) at = 1 + h * 100 + i;
    }
    if (!at) ht_drop();
    else if (at != ht.at && ht.primed && (long)(now - ht.quiet) >= 0) {
        int h = (at - 1) / 100, i = (at - 1) % 100, out = i >= HT[h].nin;
        if (out) i -= HT[h].nin;
        if (h == 2 && out && i >= 1 && i <= 3) { /* a stair door: once in 30 s */
            if (ht.stairs && now - ht.stairs < 30000ul) { ht.at = at; return; }
            ht.stairs = now;
        }
        if (sc_ent(SC_VEH, ht.me, 0, r) || r[0]) return;
        ht_offer(h, out, i);
    }
    ht.at = at; ht.primed = 1;
}

/* ---- the lights: on for a tick, off for a tick, three times ---- */
static struct { uint32_t pid; int n, low, full; unsigned long next, again; struct ent car; } fp;
static void fp_flash(struct ent car, unsigned long now) { /* give_way.h: a car is ahead in the lane */
    if (!g_flash || fp.n || (long)(now - fp.again) < 0) return;
    tf_open();
    if (!tv_has(TF_LIGHT) && !tv_has(TF_BLINK)) return;
    fp.pid = sc.pid; fp.car = car; fp.n = 6; fp.next = now; fp.again = now + 3500ul;
    fp.low = tv_is(TF_LIGHTIS, (uint64_t[10]){ car.a, car.b, TV_LOW });
    fp.full = tv_is(TF_LIGHTIS, (uint64_t[10]){ car.a, car.b, TV_FULL });
}
static void fp_set(int on, int last) {
    struct ent c = fp.car;
    if (tv_has(TF_LIGHT)) {
        sc_call(tf.fn[TF_LIGHT], (uint64_t[10]){ c.a, c.b, TV_LOW, (uint64_t)(on || fp.low), 0, 0 }, NULL);
        sc_call(tf.fn[TF_LIGHT], (uint64_t[10]){ c.a, c.b, TV_FULL, (uint64_t)(on || (last && fp.full)), 0, 0 }, NULL);
        if (last && tv_has(TF_LIGHTBACK)) { /* the game decides again */
            sc_call(tf.fn[TF_LIGHTBACK], (uint64_t[10]){ c.a, c.b, TV_FULL, 0, 0, 0 }, NULL);
            sc_call(tf.fn[TF_LIGHTBACK], (uint64_t[10]){ c.a, c.b, TV_LOW, 0, 0, 0 }, NULL);
        }
    }
    if (g_flash == 2 && tv_has(TF_BLINK)) for (uint64_t left = 0; left < 2; left++) sc_call(tf.fn[TF_BLINK], (uint64_t[10]){ c.a, c.b, left, (uint64_t)on }, NULL);
}
static void fp_tick(unsigned long now) {
    static int told;
    if (!fp.n || fp.pid != sc.pid) { fp.n = 0; return; }
    if ((long)(now - fp.next) < 0) return;
    fp.next = now + 120ul;
    fp.n--;
    fp_set(fp.n & 1, !fp.n);
    if (!fp.n && told++ < 3) logmsg("OK", "traffic: flashed at the car ahead%s", g_flash == 2 ? ", the indicators too" : "");
}
/* D-pad Left and R3, within 700 ms of each other: a look every 200 ms used to have to see both at once, and while it fled from the police nobody looked */
static int sk_pressed(unsigned long now) {
    static unsigned long left, r3;
    static int one;
    uint32_t b = pd_down() & (PD_LEFT | PD_R3);
    if (!b) return 0;
    if (b & PD_LEFT) left = now;
    if (b & PD_R3) r3 = now;
    if (left && r3 && now - left <= 700ul && now - r3 <= 700ul) { left = r3 = 0; return 1; }
    if (one++ < 20) logmsg("INFO", "travel: only %s was pressed: Skip Trip is D-pad Left and R3 together", b & PD_LEFT ? "D-pad Left" : "R3");
    return 0;
}
/* everything here; 1 = a trip is on: nothing else is to be asked for now */
static int travel_tick(uint32_t pid, uint64_t base, unsigned long now) {
    int a = g_tv_ask;
    if (tv.pid && tv.pid != pid) { memset(&tv, 0, sizeof tv); g_tv_say[0] = 0; }
    g_tv_ask = 0;
    if (a == 1) tv_skip(pid, base, now);
    else if (a == 6) ht_home(pid, base, now);
    else if (a > 1) ht_go(a - 2, now);
    if (!tv.step) { lt_look(now); li_look(now); cl_look(now); }
    if (!tv.step && (ad.mode == AD_WAY || ad.mode == AD_FLEE) && sk_pressed(now)) tv_skip(pid, base, now);
    if (tv.step) { tv_tick(now); return 1; }
    ht_tick(pid, base, now);
    if (tv.step) return 1;
    fp_tick(now);
    return 0;
}
static void travel_off(void) { /* this ELF ends */
    if (tv.step) { if (tv.car && tv.moved && tv.held) tv_place(tv.from, tv.back, 1); for (int i = 0; i < 5 && tv_back(); i++) usleep(100000); tv.step = TV_NONE; }
    if (fp.n) { fp.n = 0; fp_set(0, 1); }
    if (ht.kept) ht_free();
    ht_drop();
}
