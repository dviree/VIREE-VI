/* Max Focus in play, newer game update only (part of max_focus_save; focus.h writes the level in the story's data).
 * The level in the story's data does not reach the game's own code, which keeps the old size of the Focus meter. Two steps:
 *  1. Once per start, after focus.h has seen 4/4: the game's own script function for a new skill level is called on the
 *     game's thread (asm/focus.s), 10 s later the one for the statistic behind it. The place used for the call gets its
 *     own code back right after.
 *  2. The meter itself: if the game still gives it less than FM_FULL, its limit is raised to that. Full at level 1 is 13
 *     (Kerosene's notes). Undone when the option is switched off.
 * The game shows us the meter only while it changes, so the raise comes in the middle of using Focus with little left:
 * it is filled at the same time (console log 2026-12-26: 50 with 7.7 in it was no longer than before).
 * Functions and the meter's layout: read from the game's code; the class: Pouya's Infinite Focus (CustomPatch 2.0.0),
 * matched between both builds. Written only when everything read there adds up. */
#include "focus_code.h"
#define FM_FULL  50.0f            /* our choice; the game gave 15 (console log 2026-12-26) */
#define FM_SITE  0x0434a7dbu            /* call REL, or our jmp to the Max Relationship cave */
#define FM_RELCAVE 0x08ecad20u
#define FM_BARS  8
static const struct { uint32_t at; uint8_t is[12]; } FM_LOOK[] = { /* the start of what we call */
    { FM_SKILL, { 0x55,0x48,0x89,0xe5,0x53,0x50,0x83,0x7f,0x10,0x00,0x48,0x89 } },
    { FM_STAT, { 0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54 } },
};
static const uint8_t FM_HOOK_OLD[7] = { 0x4c,0x8b,0xad,0x78,0xfd,0xff,0xff }; /* mov r13, [rbp - 0x288] */
struct fm_bar { uint64_t at; uint32_t key[2], was[2], now[2]; }; /* maximum, limit */
static struct {
    uint32_t pid;
    int in, stop, phase, raised, fill;        /* phase 0 wait, 1 level asked, 2 pause, 3 statistic asked, 4 done */
    unsigned who;                       /* bit 0 Lucia, bit 1 Jason */
    uint32_t site, site_is;             /* where the call is swapped, 0 = not now */
    unsigned long start, t, next, note;
    uint64_t meter, fill_at;
    float cap;
    struct { uint64_t meter; uint32_t n; struct fm_bar b[FM_BARS]; } own[4]; /* what was raised, for undo */
    unsigned own_n;
} fm;

static uint32_t fm_ror(uint32_t v, unsigned n) { n &= 31; return n ? v >> n | v << (32 - n) : v; }
static float fm_f(uint32_t v) { float f; memcpy(&f, &v, 4); return f; }
/* the game keeps these numbers scrambled with a key beside them; r, s differ per field */
static float fm_get(uint32_t v, uint32_t key, unsigned r, unsigned s) {
    uint32_t k = fm_ror(key, r);
    return fm_f(~fm_ror(fm_ror(v ^ k, 32 - ((k & 15) + s)), 16));
}
static uint32_t fm_set(float f, uint32_t key, unsigned r, unsigned s) {
    uint32_t k = fm_ror(key, r), v;
    memcpy(&v, &f, 4);
    return fm_ror(fm_ror(~v, 16), (k & 15) + s) ^ k;
}
#define FM_NOW(b)  fm_get((b)[1], (b)[2], 18, 2)
#define FM_MAX(b)  fm_get((b)[3], (b)[4], 18, 3)
#define FM_LIM(b)  fm_get((b)[5], (b)[6], 17, 4)
#define FM_PART(b) fm_get((b)[7], (b)[8], 17, 5)
static int fm_nolimit(const uint32_t *b) {
    uint8_t k = ((const uint8_t *)b)[0x3f], v;
    k = (uint8_t)(k << 1 | k >> 7);
    v = ((const uint8_t *)b)[0x3e] ^ k;
    k = (uint8_t)((k & 3) + 1);
    return (uint8_t)(v << k | v >> (8 - k)) >> 4 & 1;
}
static int fm_near(float a, float b) { float d = a - b; return d < 0.02f && d > -0.02f; }
static int fm_ok(float v) { return v >= 0.f && v < 10000.f; }

/* The whole meter, only if its class is Focus and its sums are what its parts say. Returns the number of parts */
static int fm_read(uint32_t pid, uint64_t base, uint64_t at, uint64_t *arr, uint32_t b[FM_BARS][17], float *cap, float *now) {
    uint8_t h[0x58];
    uint64_t own, cls;
    uint32_t n;
    float m = 0, c = 0, v = 0, hm, hc, hv;
    if (!at || at & 7 || rd(pid, at, h, sizeof h)) return 0;
    memcpy(&n, h + 4, 4); memcpy(arr, h + 8, 8); memcpy(&own, h + 0x10, 8);
    memcpy(&hm, h + 0x44, 4); memcpy(&hc, h + 0x48, 4); memcpy(&hv, h + 0x50, 4);
    if (!n || n > FM_BARS || !*arr || *arr & 3 || !own || own & 7) return 0;
    if (rd(pid, own, &cls, 8) || cls != base + FM_FCLASS || rd(pid, *arr, b, n * 0x44u)) return 0;
    for (uint32_t i = 0; i < n; i++) {
        float mx = FM_MAX(b[i]), li = FM_LIM(b[i]), pa = FM_PART(b[i]), nw = FM_NOW(b[i]), u = mx * pa;
        if (!fm_ok(mx) || !fm_ok(nw) || !(pa > 0.f && pa < 100.f)) return 0;
        if (!fm_nolimit(b[i])) { if (!fm_ok(li)) return 0; if (li < u) u = li; }
        m += mx; c += u; v += nw;
    }
    if (!fm_near(m, hm) || !fm_near(c, hc) || !fm_near(v, hv)) return 0;
    *cap = c; *now = v;
    return (int)n;
}

/* one number, only while its key is the one it was made for */
static int fm_word(uint32_t pid, uint64_t at, uint32_t v, uint32_t key) {
    uint32_t w[2];
    if (rd(pid, at, w, 8) || w[1] != key || proc_write(pid, at, (const uint8_t *)&v, 4)) return -1;
    if (rd(pid, at, w, 8) || w[1] != key) return -1;
    return 0;
}

/* what one part can hold */
static float fm_room(const uint32_t *b) {
    float u = FM_MAX(b) * FM_PART(b), li = FM_LIM(b);
    return !fm_nolimit(b) && li < u ? li : u;
}

static void fm_raise(uint32_t pid, uint64_t base, unsigned long now) {
    uint32_t b[FM_BARS][17];
    uint64_t at = 0, arr;
    float cap, left;
    if (rd(pid, base + FM_METER, &at, 8) || !at) return;
    int n = fm_read(pid, base, at, &arr, b, &cap, &left);
    if (!n) return;
    if (at != fm.meter || !fm_near(cap, fm.cap)) {
        if (now - fm.note >= 1000ul) {
            fm.note = now;
            logmsg("INFO", "max_focus: the Focus meter holds %d.%02d (%d.%02d left, %d part(s): full %d.%02d, limit %d.%02d%s)", (int)cap,
                   (int)(cap * 100) % 100, (int)left, (int)(left * 100) % 100, n, (int)FM_MAX(b[0]), (int)(FM_MAX(b[0]) * 100) % 100,
                   (int)FM_LIM(b[0]), (int)(FM_LIM(b[0]) * 100) % 100, fm_nolimit(b[0]) ? " not used" : "");
        }
        fm.meter = at; fm.cap = cap;
    }
    if (fm.fill && at == fm.fill_at) {  /* only while it is the one we raised: the game makes a new one now and then */
        unsigned o = 0;
        while (o < fm.own_n && fm.own[o].meter != at) o++;
        if (o == fm.own_n || fm.own[o].b[0].at != arr || fm.own[o].b[0].key[0] != b[0][4] || fm.own[o].b[0].now[0] != b[0][3]) fm.fill = 0;
    }
    if (fm.fill && at == fm.fill_at) {  /* the game counts down meanwhile and may win: a few tries */
        if (left >= cap * 0.9f) { logmsg("OK", "max_focus: meter filled"); fm.fill = 0; }
        else {
            for (int i = 0; i < n; i++) fm_word(pid, arr + (uint32_t)i * 0x44u + 4, fm_set(fm_room(b[i]), b[i][2], 18, 2), b[i][2]);
            if (!--fm.fill) logmsg("INFO", "max_focus: the meter was not filled: it fills as you play");
        }
    }
    if (cap >= FM_FULL - 0.02f || cap < 0.5f || (fm.phase != 4 && now - fm.start < 180000ul)) return; /* the game's own way first */
    float k = FM_FULL / cap;
    unsigned o = 0;
    while (o < fm.own_n && fm.own[o].meter != at) o++;
    if (o == 4) { memmove(fm.own, fm.own + 1, sizeof fm.own - sizeof fm.own[0]); o = 3; fm.own_n = 3; }
    if (o == fm.own_n) fm.own_n++;
    fm.own[o].meter = at; fm.own[o].n = (uint32_t)n;
    int bad = 0;
    for (int i = 0; i < n; i++) {
        struct fm_bar *q = &fm.own[o].b[i];
        uint64_t p = arr + (uint32_t)i * 0x44u;
        float pa = FM_PART(b[i]), mx = FM_MAX(b[i]), li = FM_LIM(b[i]), use = mx * pa;
        if (!fm_nolimit(b[i]) && li < use) use = li;
        q->at = p; q->key[0] = b[i][4]; q->key[1] = b[i][6]; q->was[0] = q->now[0] = b[i][3]; q->was[1] = q->now[1] = b[i][5];
        if (mx * pa < use * k) q->now[0] = fm_set(use * k / pa, q->key[0], 18, 3);
        if (!fm_nolimit(b[i]) && li < use * k) q->now[1] = fm_set(use * k, q->key[1], 17, 4);
        if (q->now[0] != q->was[0]) bad |= fm_word(pid, p + 0xc, q->now[0], q->key[0]);
        if (q->now[1] != q->was[1]) bad |= fm_word(pid, p + 0x14, q->now[1], q->key[1]);
    }
    if (bad) { logmsg("INFO", "max_focus: the meter changed while it was raised: again in a moment"); return; }
    fm.fill = 10; fm.fill_at = at;
    for (int i = 0; i < n; i++) { /* at once too, for a meter at rest */
        b[i][3] = fm.own[o].b[i].now[0]; b[i][5] = fm.own[o].b[i].now[1];
        fm_word(pid, arr + (uint32_t)i * 0x44u + 4, fm_set(fm_room(b[i]), b[i][2], 18, 2), b[i][2]);
    }
    if (fm.raised++ < 5) logmsg("OK", "max_focus: meter raised from %d.%02d to %d", (int)cap, (int)(cap * 100) % 100, (int)FM_FULL);
    if (fm.raised == 1) notify_raw("VIREE VI | Max Focus: the meter is raised");
}

/* what is still ours gets its own value back */
static void fm_lower(uint32_t pid) {
    static const uint32_t off[2] = { 0xc, 0x14 };
    for (unsigned o = 0; o < fm.own_n; o++)
        for (uint32_t i = 0; i < fm.own[o].n; i++)
            for (int j = 0; j < 2; j++) {
                struct fm_bar *q = &fm.own[o].b[i];
                uint32_t w[2];
                if (q->now[j] == q->was[j] || rd(pid, q->at + off[j], w, 8) || w[0] != q->now[j] || w[1] != q->key[j]) continue;
                proc_write(pid, q->at + off[j], (const uint8_t *)&q->was[j], 4);
            }
    for (unsigned o = 0; o < fm.own_n; o++)
        for (uint32_t i = 0; i < fm.own[o].n; i++) { /* not more in it than it holds */
            uint32_t b[17];
            if (rd(pid, fm.own[o].b[i].at, b, sizeof b) || b[4] != fm.own[o].b[i].key[0] || b[3] != fm.own[o].b[i].was[0] || b[5] != fm.own[o].b[i].was[1]) continue;
            if (FM_NOW(b) > fm_room(b)) fm_word(pid, fm.own[o].b[i].at + 4, fm_set(fm_room(b), b[2], 18, 2), b[2]);
        }
    if (fm.own_n) logmsg("OK", "max_focus: off: the meter has its own size back");
    fm.own_n = 0; fm.raised = 0; fm.meter = 0; fm.fill = 0;
}

static int fm_code(uint32_t pid, uint64_t base) {
    static const uint32_t site[2] = { FM_BACK1 - 7u, FM_BACK2 - 7u }, to[2] = { FM_CAVE + 0x180u, FM_CAVE + 0x190u };
    uint8_t cur[sizeof FM_CODE], h[2][7], want[7];
    if (rd(pid, base + FM_CAVE, cur, sizeof cur)) return -1;
    int have = !memcmp(cur, FM_CODE, sizeof cur);
    if (!have && !all_byte(cur, sizeof cur, 0) && !all_byte(cur, sizeof cur, 0xcc)) { logmsg("WARN", "max_focus: the free place in the game is taken by something else"); return -1; }
    for (unsigned i = 0; i < 2; i++) {
        if (rd(pid, base + FM_LOOK[i].at, want, 7) || memcmp(want, FM_LOOK[i].is, 7)) { logmsg("WARN", "max_focus: not the expected game code at 0x%08x", FM_LOOK[i].at); return -1; }
        want[0] = 0xe9; put32(want + 1, to[i] - (site[i] + 5u)); want[5] = want[6] = 0x90;
        if (rd(pid, base + site[i], h[i], 7) || (memcmp(h[i], FM_HOOK_OLD, 7) && !(have && !memcmp(h[i], want, 7)))) {
            logmsg("WARN", "max_focus: not the expected game code at 0x%08x", site[i]);
            return -1;
        }
    }
    if (!have && (proc_write(pid, base + FM_CAVE, FM_CODE, sizeof FM_CODE) || rd(pid, base + FM_CAVE, cur, sizeof cur) || memcmp(cur, FM_CODE, sizeof cur))) return -1;
    uint8_t zero[16] = { 0 };
    if (proc_write(pid, base + FM_METER, zero, 16)) return -1;
    fs.wrote = elapsed_ms();        /* the game gone within a minute of this: rests (focus_gone) */
    int stop = !xp_kill(pid, SIGSTOP), bad = 0;
    for (unsigned i = 0; i < 2; i++) {
        want[0] = 0xe9; put32(want + 1, to[i] - (site[i] + 5u)); want[5] = want[6] = 0x90;
        bad |= proc_write(pid, base + site[i], want, 7);
    }
    if (bad) for (unsigned i = 0; i < 2; i++) proc_write(pid, base + site[i], FM_HOOK_OLD, 7);
    if (stop) xp_kill(pid, SIGCONT);
    return bad ? -1 : 0;
}

/* the call to REL made to go through our code, and back */
static int fm_swap(uint32_t pid, uint64_t base, int on) {
    uint8_t c[5];
    uint32_t at = FM_SITE, v, own, ours;
    if (on) {
        if (rd(pid, base + at, c, 5)) return -1;
        memcpy(&v, c + 1, 4);
        if (c[0] == 0xe9 && v == FM_RELCAVE - (at + 5u)) { at = FM_RELCAVE; if (rd(pid, base + at, c, 5)) return -1; memcpy(&v, c + 1, 4); }
        own = FM_REL - (at + 5u); ours = FM_CAVE - (at + 5u);
        if (c[0] != 0xe8 || (v != own && v != ours)) { logmsg("WARN", "max_focus: not the expected game code at 0x%08x", at); return -1; }
        fm.site = at; fm.site_is = own;
    } else {
        if (!fm.site) return 0;
        at = fm.site; ours = fm.site_is; fm.site = 0;
    }
    if (on) fs.wrote = elapsed_ms();
    int stop = !xp_kill(pid, SIGSTOP), r = proc_write(pid, base + at + 1, (const uint8_t *)&ours, 4);
    if (stop) xp_kill(pid, SIGCONT);
    return r;
}

static void fm_off(uint32_t pid, uint64_t base) {
    uint32_t zero = 0;
    if (fm.site) { proc_write(pid, base + FM_ASK, (const uint8_t *)&zero, 4); fm_swap(pid, base, 0); }
    if (fm.phase == 1 || fm.phase == 3) fm.phase = 0;
    fm_lower(pid);
}

/* after focus_tick; top = focus.h has seen 4/4 in the story's data */
static void fm_tick(uint32_t pid, uint64_t base, int on, const int top[2], unsigned long now) {
    uint32_t done = 0;
    if (fm.pid != pid) { memset(&fm, 0, sizeof fm); fm.pid = pid; fm.start = now; fm.next = now + 60000ul; return; }
    if (!B3 || fm.stop || (long)(now - fm.next) < 0) return;
    fm.next = now + 200ul;
    if (!on) { if (fm.site || fm.own_n) fm_off(pid, base); return; }
    if (!fm.in) {
        if (fm_code(pid, base)) { fm.stop = 1; logmsg("WARN", "max_focus: the meter is left alone until the next start"); return; }
        fm.in = 1;
        logmsg("OK", "max_focus: following the Focus meter");
    }
    fm_raise(pid, base, now);
    unsigned who = (top[0] ? 1u : 0u) | (top[1] ? 2u : 0u);
    if (fm.phase == 4 && who & ~fm.who) fm.phase = 0;       /* the other one's level came later */
    if (fm.phase == 0 || fm.phase == 2) {
        if (fm.phase == 0 ? !who : now - fm.t < 10000ul) return;
        uint32_t ask[2];
        if (!fm.phase) fm.who = who;
        ask[0] = fm.phase ? fm.who << 2 : fm.who; ask[1] = 0;
        if (proc_write(pid, base + FM_ASK, (const uint8_t *)ask, 8) || fm_swap(pid, base, 1)) { fm.phase = 4; fm.t = now; return; }
        fm.phase++; fm.t = now;
        return;
    }
    if (fm.phase != 1 && fm.phase != 3) return;
    if (!rd(pid, base + FM_DONE, &done, 4) && done) {
        fm_swap(pid, base, 0);
        logmsg("OK", fm.phase == 1 ? "max_focus: the game was told: Focus level 4/4" : "max_focus: the game's own Focus statistic set to 4/4");
        fm.phase++; fm.t = now;
    } else if (now - fm.t >= 300000ul) {
        uint32_t zero = 0;
        proc_write(pid, base + FM_ASK, (const uint8_t *)&zero, 4);
        fm_swap(pid, base, 0);
        logmsg("WARN", "max_focus: the game did not pass our place in 5 minutes: only the meter is raised");
        fm.phase = 4; fm.t = now;
    }
}
