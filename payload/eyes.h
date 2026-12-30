/* eyes.h - the own driver's way into the game (asm/eyes.s, newer game update): a list of questions a frame, and with it what the wheel and
 * the pedals are told. What own.h asks for. The list is in memory that the game's malloc gave; the code goes in with the first drive of the
 * type "own". When the ELF is gone nobody tells the wheel anything any more, and it is the player's again. */
#include <pthread.h>
#include <stdarg.h>
#include <time.h>
#include "eyes_code.h"
#include "own.h"

#ifndef XP_COURSE_PATH
#define XP_COURSE_PATH "/data/viree_vi/course_%d.bin"
#endif
#define EY_MAGIC 0x4e574f56u
#define EY_SIZE 0x9000u
#ifndef EY_WAIT
#define EY_WAIT 1         /* times 300 ms for an answer */
#endif
#ifndef XP_OWN_PATH
#define XP_OWN_PATH "/data/viree_vi/own_driver.txt"
#endif
static struct {
    uint32_t pid; int in, n, m; uint64_t b; pthread_t th; int runs, told; double asked, load, book;
    struct own_trip t;
    struct own_op hold[OWN_HOLD], off[OWN_HOLD], all[OWN_OPS + OWN_HOLD + 1];
    struct { volatile uint32_t fn; uint64_t car[2]; volatile float x; } power; /* helps.h: with every list */
} ey;

static pthread_mutex_t ey_lock = PTHREAD_MUTEX_INITIALIZER; /* one list at a time: the driver, the helps and money.h */

static int ey_wr(uint64_t a, const void *v, uint32_t n) {
    for (uint32_t k = 0; k < n; k += 0x800) if (wr(ey.pid, a + k, (const uint8_t *)v + k, n - k < 0x800 ? n - k : 0x800)) return -1;
    return 0;
}
static int ey_rd(uint64_t a, void *v, uint32_t n) {
    for (uint32_t k = 0; k < n; k += 0x4000) if (rd(ey.pid, a + k, (uint8_t *)v + k, n - k < 0x4000 ? n - k : 0x4000)) return -1;
    return 0;
}
static int ey_u32(uint32_t at, uint32_t v) { return wr(ey.pid, ey.b + at, &v, 4); }
/* the jump goes to calls.s again; also before that one is looked for, after an ELF that is gone */
static void ey_out(uint32_t pid, uint64_t base) {
    if (lx_hooks(pid, base, EY_HOOKS, 1) == 1) { lx_switch(pid, base, EY_HOOKS, 1, 0); logmsg("OK", "own driver: its way into the game is out"); }
    if (ey.pid == pid) ey.in = 0;
}
static int ey_put(uint32_t at, const uint8_t *code, uint32_t n) {
    uint8_t cur[128];
    return wr(ey.pid, sc.base + at, code, n) || rd(ey.pid, sc.base + at, cur, n) || memcmp(cur, code, n) ? -1 : 0;
}
static int ey_free(uint32_t at, const uint8_t *ours, uint32_t n) { /* 1 = ours, 0 = free, -1 = somebody's */
    uint8_t cur[128];
    if (rd(ey.pid, sc.base + at, cur, n)) return -1;
    if (!memcmp(cur, ours, n)) return 1;
    if (all_byte(cur, n, 0) || all_byte(cur, n, 0xcc)) return 0;
    logmsg("WARN", "own driver: its place at %08x is used by another mod (%02x %02x %02x %02x): left alone", at, cur[0], cur[1], cur[2], cur[3]);
    return -1;
}
/* 0 = in */
static int ey_open(void) {
    uint8_t code[sizeof EY_CODE], none[sizeof EY_CODE] = { 0 };
    uint64_t b = 0, mal = 0, r[2] = { 0, 0 };
    uint32_t magic = 0;
    int main_, plain;
    if (ey.pid != sc.pid) { ey.pid = sc.pid; ey.in = ey.n = ey.m = 0; ey.b = 0; }
    if (ey.in) return ey.in > 0 ? 0 : -1;
    memcpy(code, EY_CODE, sizeof code);
    if (rd(ey.pid, sc.base + EY_CAVE + EY_BLOCK, &b, 8)) return -1;
    memcpy(code + EY_BLOCK, &b, 8);
    main_ = ey_free(EY_CAVE, code, sizeof code);
    plain = ey_free(EY_PLAIN, EY_PLAIN_CODE, sizeof EY_PLAIN_CODE);
    if (main_ < 0 || plain < 0) { ey.in = -1; return -1; }
    if (!main_ || rd(ey.pid, b, &magic, 4) || magic != EY_MAGIC) b = 0;
    if (!b) { /* the stub that asks for the memory stands where the code will be, for that one call */
        uint32_t h[2] = { EY_MAGIC, 0 };
        int bad;
        if (xp_malloc_of(ey.pid, &mal) || !mal) { ey.in = -1; logmsg("WARN", "own driver: the game's malloc was not found"); return -1; }
        if (ey_put(EY_CAVE, none, sizeof none) || ey_put(EY_CAVE, EY_MEMORY_CODE, sizeof EY_MEMORY_CODE)) { logmsg("WARN", "own driver: could not be written"); return -1; }
        bad = sc_call(EY_CAVE, (uint64_t[10]){ mal, EY_SIZE }, r);
        if (bad && sc_state() == 2) { ey.in = -1; logmsg("WARN", "own driver: the game does not come back with its memory"); return -1; } /* it may still run there */
        ey_put(EY_CAVE, none, sizeof none);
        if (bad) { logmsg("WARN", "own driver: no answer from the game: paused?"); return -1; }
        b = r[0];
        if (b < 0x10000 || b & 7 || b >> 47) { logmsg("WARN", "own driver: the game gave no memory"); return -1; }
        if (ey_wr(b, h, sizeof h)) { logmsg("WARN", "own driver: its memory cannot be written"); return -1; }
        memcpy(code + EY_BLOCK, &b, 8);
    }
    ey.b = b;
    if (ey_u32(8, 0) || ey_put(EY_PLAIN, EY_PLAIN_CODE, sizeof EY_PLAIN_CODE) || ey_put(EY_CAVE, code, sizeof code) ||
        (lx_hooks(ey.pid, sc.base, EY_HOOKS, 1) != 1 && lx_switch(ey.pid, sc.base, EY_HOOKS, 1, 1))) { logmsg("WARN", "own driver: could not be written"); return -1; }
    ey.in = 1;
    logmsg("OK", "own driver: its way into the game is in");
    return 0;
}

/* ---- what own.h asks for; from the driver's thread ---- */

double own_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
void own_wait(int ms) { usleep((unsigned)ms * 1000u); }
double own_load(void) { return ey.load; }
uint64_t own_out(int i, int k) { return ey.b + 0x100 + (uint64_t)i * 0x100 + 0x80 + (uint64_t)k * 16; }
/* the calls, and what is held after them */
static int ey_run(const struct own_op *o, int n, const struct own_op *h, int m) {
    uint32_t s = 0, w[2] = { 1, (uint32_t)(n + m) }, took = 0;
    int p = ey.power.fn != 0;
    if (n + m + p < 1 || n > OWN_OPS || m > OWN_HOLD || ey.in <= 0) return -1;
    w[1] += (uint32_t)p;
    for (int i = 0; i < 20 && own_now() - ey.asked < .014; i++) usleep(1000); /* no more than once a frame */
    if (rd(ey.pid, ey.b + 8, &s, 4) || s == 1 || s == 2) return -1; /* the one before still runs */
    if (n) memcpy(ey.all, o, (size_t)n * sizeof *o);
    if (m) memcpy(ey.all + n, h, (size_t)m * sizeof *h);
    if (p) {
        struct own_op *q = ey.all + n + m;
        float x = ey.power.x;
        memset(q, 0, sizeof *q);
        q->fn = ey.power.fn; q->a[0] = ey.power.car[0]; q->a[1] = ey.power.car[1];
        memcpy(&q->a[2], &x, 4);
    }
    for (int i = 0; i < n + m + p; i++) {
        uint64_t at = ey.b + 0x100 + (uint64_t)i * 0x100;
        struct own_op *q = ey.all + i;
        q->args = at + 0x20; q->many = 12;
        q->back = q->flags & 4 && i + 1 < n + m ? at + 0x120 : at + 0xc0;
        if (!q->fn) q->flags = 0;
    }
    if (ey_wr(ey.b + 0x100, ey.all, (uint32_t)(n + m + p) * 0x100u) || wr(ey.pid, ey.b + 0xc, w + 1, 4) || wr(ey.pid, ey.b + 8, w, 4)) return -1;
    for (int i = 0; i < 300 * EY_WAIT; i++) {
        usleep(i < 40 ? 500 : 1000);
        if (rd(ey.pid, ey.b + 8, &s, 4)) return -1;
        if (s == 3) break;
    }
    if (s == 1) { /* nobody took it: taken back */
        ey_u32(8, 0);
        usleep(2000);
        if (rd(ey.pid, ey.b + 8, &s, 4)) return -1;
        for (int i = 0; i < 50 && s == 2; i++) { usleep(1000); if (rd(ey.pid, ey.b + 8, &s, 4)) return -1; }
    }
    ey.asked = own_now();
    if (s != 3) return -1;
    if (!rd(ey.pid, ey.b + 0x30, &took, 4)) ey.load = (double)took / 1.6e6;
    return 0;
}
static int ey_ask(struct own_op *o, int n, int hold) {
    pthread_mutex_lock(&ey_lock);
    int bad = ey_run(o, n, ey.hold, hold ? ey.n : 0) || ey_rd(ey.b + 0x100, o, (uint32_t)n * 0x100u);
    pthread_mutex_unlock(&ey_lock);
    return bad ? -1 : 0;
}
static int ey_only(const struct own_op *h, int m) { /* no questions, only what is held */
    pthread_mutex_lock(&ey_lock);
    int bad = ey_run(NULL, 0, h, m);
    pthread_mutex_unlock(&ey_lock);
    return bad;
}
int own_ask(struct own_op *o, int n) { return ey_ask(o, n, 1); }
static void ey_quiet(void) { /* nothing is held any more. What does not end by itself is ended, also when the game was paused just then */
    int m = ey.m;
    ey.n = ey.m = 0;
    for (int i = 0; m && i < 5 && ey_only(ey.off, m); i++) usleep(20000);
}
void own_hold(const struct own_op *o, int n, const struct own_op *off, int m) {
    ey_quiet();
    if (n > OWN_HOLD || m > OWN_HOLD) return;
    memcpy(ey.hold, o, (size_t)n * sizeof *o);
    if (m) memcpy(ey.off, off, (size_t)m * sizeof *off);
    ey.n = n; ey.m = m;
}
void own_values(int i, uint64_t v, int at) { if (i < ey.n) ey.hold[i].a[at] = v; }
void own_push(int i, uint32_t fn) { if (i < ey.n) ey.hold[i].fn = fn; }
void own_release(void) { ey_quiet(); }
int own_route(int slot, float (*p)[4], int most, uint32_t *sum) {
    uint64_t m = 0, s = 0;
    int32_t n = 0;
    uint32_t h = 2166136261u;
    if (rd(sc.pid, sc.base + RC_ROUTES, &m, 8) || !m || rd(sc.pid, m + 0x30, &s, 8) || !s) return -1;
    s += (uint64_t)slot * RC_SLOT;
    if (rd(sc.pid, s + 0x10, &n, 4)) return -1;
    if (n < 2 || n > most || n > RC_MOST) return 0;
    if (ey_rd(s + 0xa0, p, (uint32_t)n * 16u)) return -1;
    for (int i = 0; i < n; i++) {
        uint32_t w[3];
        if (!__builtin_isfinite(p[i][0]) || !__builtin_isfinite(p[i][1]) || !__builtin_isfinite(p[i][2])) return -1;
        memcpy(w, p[i], 12);
        for (int k = 0; k < 3; k++) h = (h ^ w[k]) * 16777619u;
    }
    *sum = h ^ (uint32_t)n;
    return n;
}
static int ey_vehicle(uint64_t o, struct own_car *c, int book) {
    uint8_t b[0x80]; /* from +0x20 */
    int16_t sq[2];
    if ((!book || ptwalk_read_book(o + 0x20, b, sizeof b) != PTWALK_OK) && rd(sc.pid, o + 0x20, b, sizeof b)) return -1;
    if (b[0x10] != 2) return -1;
    memcpy(&c->id, b + 0x7c, 4);
    if ((c->id & 0x3e0000) != 0x40000) return -1;
    c->obj = o;
    memcpy(&c->model, b, 8); memcpy(c->way, b + 0x30, 8); memcpy(c->at, b + 0x50, 12); memcpy(sq, b + 0x5c, 4);
    c->at[0] += 32.f * sq[0]; c->at[1] += 32.f * sq[1];
    return __builtin_isfinite(c->at[0]) && __builtin_isfinite(c->at[1]) && __builtin_isfinite(c->at[2]) && __builtin_isfinite(c->way[0]) && __builtin_isfinite(c->way[1]) ? 0 : -1;
}
/* the game's list of vehicles, as gw_behind reads it: only when it has this car where it should be; else those with a driver */
int own_cars(struct own_car *c, int most) {
    uint64_t me = ln_obj((struct ent){ ey.t.car[0], ey.t.car[1] }), pool = 0, s = 0, v[2] = { 0, 0 }, b[2], o;
    uint32_t h[2] = { 0, 0 }, places = 0;
    int n = 1, real = 0, book;
    if (!me || most < 2 || ey_vehicle(me, c, 0)) return 0;
    if (!rd(sc.pid, sc.base + GW_POOLS + 8 * 2, &pool, 8) && pool && !rd(sc.pid, pool, &s, 8) && s && !rd(sc.pid, pool + 8, h, 8) && h[0] >= 0xa0 && h[0] < 0x8000 && h[1] && h[1] <= 4096)
        real = s + (uint64_t)(c->id & 0x1ffff) * h[0] == me;
    if (real) places = h[1];
    else if (!rd(sc.pid, sc.base + 0x0dbf7fe0, &s, 8) && s && !rd(sc.pid, s + 0x2c0, v, 16) && v[0] && v[1] >= 0x80 && v[1] <= 0x10000) places = 400;
    if (ey.told != 1 + real) { ey.told = 1 + real; logmsg("INFO", "own driver: sees the others in the game's %s, %u places", real ? "list of vehicles" : "list of drivers", places); }
    book = real && ptwalk_book(sc.pid, own_now() >= ey.book); /* 700 places in each look: that took 50 ms of it (the console, v2.0.76) */
    if (own_now() >= ey.book) ey.book = own_now() + 2;
    for (uint32_t i = 0; i < places && n < most; i++) {
        if (real) o = s + (uint64_t)i * h[0];
        else if (rd(sc.pid, v[0] + i * v[1], b, 16) || !(o = b[1])) continue;
        if (o == me || ey_vehicle(o, c + n, book) || (real && (c[n].id & 0x1ffff) != i)) continue;
        n++;
    }
    return n;
}
int own_kind(const uint64_t e[2]) {
    uint64_t o = ln_obj((struct ent){ e[0], e[1] });
    uint32_t id = 0;
    if (!o || rd(sc.pid, o + 0x9c, &id, 4)) return 0;
    id &= 0x3e0000;
    return id == 0x40000 ? 2 : id == 0x60000 ? 3 : 1;
}
int own_entity(uint64_t obj, uint64_t e[2]) {
    struct ent x;
    if (gw_ent(obj, &x)) return -1;
    e[0] = x.a; e[1] = x.b;
    return 0;
}
int own_model(uint64_t model, uint64_t *key) { return !model || rd(sc.pid, model + 0x60, key, 8) || !(*key >> 32) ? -1 : 0; }
int own_peek(uint64_t at, void *to, int n) { return at < 0x10000 || rd(sc.pid, at, to, (size_t)n) ? -1 : 0; }
/* the wheels' block (ViceHook's C32): +94 how many, +98 their list; a wheel: +1190 its state, bit 38 = broken off */
int own_wheels(const uint64_t car[2], uint64_t *at, int most) {
    struct ent c = { car[0], car[1] };
    uint64_t b = ln_block(ln_obj(c), 0x40000, 0x0dbf7fc4, 0x32, 0x328), list = 0, p[10];
    uint32_t n = 0, state;
    int k = 0;
    if (!b || rd(sc.pid, b + 0x94, &n, 4) || !n || n > 10 || rd(sc.pid, b + 0x98, &list, 8) || !list || rd(sc.pid, list, p, 8ul * n)) return 0;
    for (uint32_t i = 0; i < n && k < most; i++)
        if (p[i] && !(p[i] & 7) && !rd(sc.pid, p[i] + 0x1194, &state, 4) && !(state & 0x40)) at[k++] = p[i];
    return k;
}
void own_log(const char *lvl, const char *fmt, ...) {
    char s[640];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s, sizeof s, fmt, ap);
    va_end(ap);
    logmsg(lvl, "%s", s);
}
/* what was learned: lines of key=text */
int own_get(const char *key, char *text, size_t size) {
    char l[700];
    size_t n = strlen(key);
    int got = 0;
    FILE *f = fopen(XP_OWN_PATH, "r");
    if (!f) return 0;
    while (!got && fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0;
        if (!strncmp(l, key, n) && l[n] == '=') { snprintf(text, size, "%s", l + n + 1); got = 1; }
    }
    fclose(f);
    return got;
}
void own_set(const char *key, const char *text) {
    char l[700];
    size_t n = strlen(key);
    int bad;
    FILE *f = fopen(XP_OWN_PATH, "r"), *o = fopen(XP_OWN_PATH ".new", "w");
    if (!o) { if (f) fclose(f); return; }
    fprintf(o, "%s=%s\n", key, text); /* the newest first; no more than 200 are kept */
    for (int i = 0; f && i < 200 && fgets(l, sizeof l, f); ) if (strncmp(l, key, n) || l[n] != '=') { fputs(l, o); i++; }
    if (f) fclose(f);
    bad = ferror(o);
    if (fclose(o) || bad) remove(XP_OWN_PATH ".new");
    else rename(XP_OWN_PATH ".new", XP_OWN_PATH);
}

int own_me(struct own_car *c) { uint64_t o = ln_obj((struct ent){ ey.t.car[0], ey.t.car[1] }); return o && !ey_vehicle(o, c, 0); }
/* rubber.h keeps them */
int own_rivals(struct own_car *c, int most) {
    int n = 0;
    if (nr.pid != sc.pid || !nr.on) return 0;
    for (int i = 0; i < nr.n && i < NR_N && n < most; i++) if (nr.c[i].state > 0 && ln_obj(nr.c[i].e) == nr.c[i].obj && !ey_vehicle(nr.c[i].obj, c + n, 0)) n++;
    return n;
}
int own_course(int i, void *b, int size, int write) {
    char at[80], to[88];
    size_t n;
    FILE *f;
    snprintf(at, sizeof at, XP_COURSE_PATH, i);
    snprintf(to, sizeof to, "%s.new", at);
    if (!(f = fopen(write ? to : at, write ? "wb" : "rb"))) return -1;
    n = write ? fwrite(b, 1, (size_t)size, f) : fread(b, 1, (size_t)size, f);
    if (fclose(f) || (write && (n != (size_t)size || rename(to, at)))) { if (write) remove(to); return -1; }
    return (int)n;
}

/* ---- calls.h's side ---- */

static void *ey_thread(void *x) { (void)x; own_drive(&ey.t); return NULL; }
static void ey_stop(void) {
    if (!ey.runs) return;
    g_own_stop = 1;
    pthread_join(ey.th, NULL);
    ey.runs = 0;
    ey_quiet();
}
static void hs_stop(int keep); /* helps.h */
static int ey_start(int race) {
    pthread_attr_t at;
    uint64_t obj = ln_obj(ad.car);
    int bad;
    ey_stop();
    hs_stop(1);
    if (ey_open()) return -1;
    memset(&ey.t, 0, sizeof ey.t);
    if (!obj || rd(sc.pid, obj + 0x9c, &ey.t.id, 4)) { logmsg("WARN", "own driver: the car was not found"); return -1; }
    ey.t.me[0] = ad.me.a; ey.t.me[1] = ad.me.b; ey.t.car[0] = ad.car.a; ey.t.car[1] = ad.car.b;
    ey.t.race = ey.t.slot = race;
    ey.t.over = AD_FAST(ad.wants);
    ey.t.craft = ad.mode == AD_RACE && ad.rp && AD_FAST(ad.wants) ? RP[ad.rp - 1].craft : ad.wants == AD_RACER ? 2 : ad.wants == AD_FIVE;
    memcpy(ey.t.to, ad.to, 12);
    g_own_stop = 0; g_own_state = OWN_IDLE;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 1u << 20);
    bad = pthread_create(&ey.th, &at, ey_thread, NULL);
    pthread_attr_destroy(&at);
    ey.runs = !bad;
    return bad ? -1 : 0;
}
/* a look at it from ad_tick. 1 = it has the car, and nothing is left to do in this look */
static int ow_tick(const float at[4], unsigned long now) {
    float to[4], left;
    int s, c;
    if (ad.gave || ad.backing) return 0;
    if (!ad.own) {
        if (ey_start(ad.mode == AD_RACE)) { ad.gave = 1; if (!ad.lead) ad_say("WARN", "the own driver cannot start: the game's drives"); return 0; }
        ad.own = 1;
        return 0;
    }
    s = g_own_state;
    if (s == OWN_GAVE_UP || s == OWN_AT_END) {
        int had = ad.own == 2 || ad.test;
        ow_off();
        ad.gave = 1;
        logmsg(s == OWN_AT_END ? "INFO" : "WARN", "autodrive: the own driver stops: %s: the game's drives on", own_why());
        if (s == OWN_GAVE_UP && !ad.lead) notify_raw("VIREE VI | Auto Drive: %s: the game's driver drives", own_why());
        ad.still = 0; ad.ap = 0;
        if (had) ad_task();
        return 1;
    }
    if (s != OWN_TESTS && s != OWN_DRIVES) {
        int task = ad.own == 2 || ad.test != (s == OWN_NEEDS);
        ad.own = 1;
        ad.test = s == OWN_NEEDS;
        if (task) { ad.still = 0; ad.ap = 0; ad_task(); } /* only then: a car that stands is still to be noticed */
        return 0;
    }
    if (ad.own != 2) { ad.own = 2; ad.ap = 0; ad.test = ad.push = ad.slow = 0; ad.hit = ad.still = 0; ad.tries = 0; }
    if (ad.mode != AD_WAY) return 1;
    if ((c = ad_way(to)) < 0) return 1;
    left = ad_dist(at, ad.to);
    if (c && ad_dist(to, ad.to) > 25.f) { ad_target(to, at); memcpy(ey.t.to, to, 12); return 1; }
    if (!c && left >= 80.f) { ad_end("OK", "off, the waypoint is gone"); return 1; }
    if (c && left >= 15.f) return 1;
    ow_off();
    sc_call(SC_TEMP, (uint64_t[10]){ ad.me.a, ad.me.b, ad.car.a, ad.car.b, 1, 3000 }, NULL);
    ad.mode = AD_STOPPING;
    ad.until = now + 4000ul;
    return 1;
}
