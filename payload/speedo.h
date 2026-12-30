/* The speed beside the minimap (newer game update), as gta-vi-minimap-speedometer by nvianin (MIT) does it on the PC: the game's own altimeter, which else only
 * aircraft have, shows it. asm/speed.s runs in the game's update of the minimap and does it there, on the game's thread; here the speed is asked for and written, and
 * the arrow beside the number is found (where a widget keeps its children is not known for this build: looked for, and without it only the arrow stays). */
#include "speed_code.h"
#define SM_AT 0x8f00u           /* its place in the block of eyes.h: behind the questions */
#define SM_ALT 0x2d8u           /* the minimap's text for the height */
static const uint32_t SM_ARROW[2] = { 0x20d9e1f5u, 0xd1258796u }; /* PAN_Arrow, in small letters and as written */
_Static_assert(0x100u + (OWN_OPS + OWN_HOLD + 1u) * 0x100u <= SM_AT && SM_AT + 0x40u <= EY_SIZE, "speedometer: its place");
struct sm_box { uint32_t left, no, shown, list, which, name, is, z; char text[16]; uint64_t map, z2; };
_Static_assert(sizeof(struct sm_box) == 0x40, "asm/speed.s");
static struct {
    uint32_t pid; int in, runs, looks, said; volatile int stop; volatile uint32_t metric;
    uint64_t at; pthread_t th; unsigned long next;
} sm;

static void sm_text(char s[16], float v, int metric) {
    memset(s, 0, 16);
    if (!(v >= .14f)) v = 0.f; /* it rolls a little where it stands */
    snprintf(s, 16, "%d %s", (int)(v * (metric ? 3.6f : 2.2369363f) + .5f), metric ? "km/h" : "mph");
}
static void *sm_thread(void *arg) {
    char last[16] = "", s[16];
    uint32_t no = 0, left = 0;
    (void)arg;
    rd(sm.pid, sm.at + 4, &no, 4); /* an ELF before this one counted already */
    while (!sm.stop) {
        double now = own_now();
        float v;
        if (!g_sp_sits) {
            if (left) { left = 0; wr(sm.pid, sm.at, &left, 4); }
            usleep(100000);
            continue;
        }
        if (now - g_sp_at < .3) v = g_sp_v; /* the driving helps know it */
        else {
            struct own_op o;
            float f[4];
            memset(&o, 0, sizeof o);
            o.fn = HS_VELOCITY; o.a[0] = g_sp_car.a; o.a[1] = g_sp_car.b;
            if (ey_ask(&o, 1, 0)) { usleep(100000); continue; } /* paused: what stands there ends by itself */
            memcpy(f, o.ret, 16);
            v = gw_len(gw_len(f[0], f[1]), f[2]);
        }
        if (v < 200.f) {
            sm_text(s, v, sm.metric == 1);
            if (strcmp(s, last)) { memcpy(last, s, 16); if (!++no) no = 1; wr(sm.pid, sm.at + 0x20, s, 16); wr(sm.pid, sm.at + 4, &no, 4); }
            left = 180;
            wr(sm.pid, sm.at, &left, 4);
        }
        usleep(ey.runs ? 200000 : 80000); /* our own driver needs the way into the game itself */
    }
    left = 0;
    wr(sm.pid, sm.at, &left, 4);
    return NULL;
}
static int sm_ptr(uint64_t p) { return p >= 0x10000 && !(p & 7) && !(p >> 47); }
/* 1 = the arrow is known now */
static int sm_arrow(void) {
    uint64_t map = 0, alt = 0, up = 0, list, kid[64];
    uint8_t w[0x200], k[0x180];
    if (rd(sm.pid, sm.at + 0x30, &map, 8) || !sm_ptr(map) || rd(sm.pid, map + SM_ALT, &alt, 8) || !sm_ptr(alt) || rd(sm.pid, alt + 0x70, &up, 8) || !sm_ptr(up) || rd(sm.pid, up, w, sizeof w)) return 0;
    for (uint32_t o = 0x78; o + 8 <= sizeof w; o += 8) {
        int n = 0, ours = 0;
        memcpy(&list, w + o, 8);
        if (!sm_ptr(list)) continue;
        for (; n < 64 && !rd(sm.pid, list + 8ul * (unsigned)n, &kid[n], 8) && sm_ptr(kid[n]); n++) ours |= kid[n] == alt;
        for (int i = 0; ours && i < n; i++) {
            if (kid[i] == alt || rd(sm.pid, kid[i], k, sizeof k)) continue;
            for (uint32_t a = 0x100; a + 4 <= sizeof k; a += 4) {
                uint32_t is, put[4];
                memcpy(&is, k + a, 4);
                if (is != SM_ARROW[0] && is != SM_ARROW[1]) continue;
                put[0] = o; put[1] = (uint32_t)i; put[2] = a; put[3] = is;
                if (wr(sm.pid, sm.at + 0x10, put + 1, 12) || wr(sm.pid, sm.at + 0x0c, put, 4)) return 0;
                logmsg("OK", "speedometer: the arrow is child %d of %d (+%x, its name +%x): hidden while the speed is shown", i, n, o, a);
                return 1;
            }
        }
    }
    return 0;
}
static int sm_open(uint32_t pid, uint64_t base) {
    uint8_t code[sizeof SM_CODE], look[2][16];
    static const uint8_t is[2][16] = { { 0x55,0x48,0x89,0xe5,0x53,0x50,0x48,0x89,0xfb,0xe8,0x42,0x00,0x00,0x00,0x84,0xc0 }, { 0x55,0x48,0x89,0xe5,0x41,0x56,0x53,0x48,0x81,0xec,0xf0,0x00,0x00,0x00,0x48,0x8b } };
    struct sm_box b;
    pthread_attr_t at;
    if (sc_open(pid, base) || ey_open()) return -1;
    if (rd(pid, base + SM_SETTEXT, look[0], 16) || rd(pid, base + SM_SETVIS, look[1], 16) || memcmp(look, is, sizeof is)) { sm.in = -1; logmsg("WARN", "speedometer: not the expected game code: off"); return -1; }
    sm.at = ey.b + SM_AT;
    memset(&b, 0, sizeof b);
    memcpy(code, SM_CODE, sizeof code);
    memcpy(code + SM_BLOCK, &sm.at, 8);
    if (lx_hooks(pid, base, SM_HOOKS, 1) != 1 && wr(pid, sm.at, &b, sizeof b)) return -1;
    if (lx_put(pid, base, "speedometer", SM_CAVE, code, sizeof code, 0, NULL, 0, SM_HOOKS, 1) != 1) { sm.in = -1; return -1; }
    sm.in = 1; sm.stop = 0; sm.looks = 0;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 1u << 17);
    sm.runs = !pthread_create(&sm.th, &at, sm_thread, NULL);
    pthread_attr_destroy(&at);
    logmsg("OK", "speedometer: beside the minimap while you drive");
    return 0;
}
static void sm_join(void) { if (sm.runs) { sm.stop = 1; pthread_join(sm.th, NULL); sm.runs = 0; } }
static void sm_off(uint32_t pid, uint64_t base) {
    if (sm.pid != pid || sm.in <= 0) return;
    sm_join();
    usleep(200000); /* the game takes its altimeter back */
    lx_switch(pid, base, SM_HOOKS, 1, 0);
    sm.in = 0;
    logmsg("OK", "speedometer: off");
}
static void sm_gone(void) { sm_join(); memset(&sm, 0, sizeof sm); g_sp_sits = 0; }
static void sm_tick(uint32_t pid, uint64_t base, unsigned long now) {
    if (sm.pid != pid) { sm_gone(); sm.pid = pid; }
    if (!g_speedo) { if (sm.in > 0) sm_off(pid, base); return; }
    if (sm.in < 0 || (long)(now - sm.next) < 0) return;
    sm.next = now + 1000ul;
    if (!sm.in && (!g_sp_sits || sm_open(pid, base))) return;
    uint32_t m = 0, no = 0;
    if (!rd(pid, base + SM_METRIC, &m, 4)) sm.metric = m;
    if (!g_sp_sits || sm.looks < 0 || rd(pid, sm.at + 8, &no, 4) || !no) return;
    if (!sm.said) { sm.said = 1; logmsg("OK", "speedometer: the game shows it (%s)", m == 1 ? "km/h" : "mph"); }
    if (sm.looks < 5) sm.looks = sm_arrow() ? -1 : sm.looks + 1;
    if (sm.looks == 5) { sm.looks = -1; logmsg("INFO", "speedometer: the arrow beside the number was not found: it stays"); }
}
