/* Max Focus in play, newer game update only (part of max_focus_save; focus.h writes the level in the story's data).
 * When a level is earned by playing, the game also raises a maximum on the character ("reward"); a level that is only
 * written skips that. For Focus that maximum is attribute 33, PA_SpecialAbilityMax (names of all 37: VIper). So, after
 * focus.h has seen 4/4:
 *  1. the game's own script function for a new skill level, 10 s later the one for the statistic behind it;
 *  2. attribute 33 of both characters to the attribute's own upper limit, by the game's own setter (it takes points,
 *     clamps them to the limits and works out the rank). Looked at again all the time: a loaded save, a new character
 *     object after a death or a switch gets it again, at most once a minute. Own points go to a file first and come back
 *     when the option is switched off.
 * All of it runs on the game's thread (asm/focus.s). The meter itself is only read, for the log: using and regaining
 * Focus stay the game's. Attributes 3 (what is left), 27 (regeneration), 28 (not known) and 35 (shooting) are only logged.
 * Setter, table and layout: read from the game's code (HEN Cheats' Max Focus, k4k0gh0st / TeeKay87, uses the same). */
#include "focus_code.h"
#define FM_SITE  0x0434a7dbu            /* call REL, or our jmp to the Max Relationship cave */
#define FM_RELCAVE 0x08ecad20u
#define FM_BARS  8
#define FM_ATTR  33u
#ifndef XP_FOCUS_ATTR
#define XP_FOCUS_ATTR XP_DATA_DIR "/max_focus_points.txt"
#endif
static const struct { uint32_t at; uint8_t is[12]; } FM_LOOK[] = { /* the start of what we call */
    { FM_SKILL, { 0x55,0x48,0x89,0xe5,0x53,0x50,0x83,0x7f,0x10,0x00,0x48,0x89 } },
    { FM_STAT, { 0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54 } },
    { FM_SETATTR + 14u, { 0x44,0x8b,0x47,0x28,0x8b,0x47,0x20,0x44,0x39,0xc0,0x44,0x89 } },
    { FM_SETATTR + 0x70u, { 0x44,0x3b,0x5f,0x2c,0x0f,0x84,0xd8,0x00,0x00,0x00,0x44,0x89 } },
};
static const uint8_t FM_HOOK_OLD[7] = { 0x4c,0x8b,0xad,0x78,0xfd,0xff,0xff }; /* mov r13, [rbp - 0x288] */
struct fm_attr { uint64_t obj; uint32_t slot; uint32_t points, rank, low, top; }; /* limits in points */
static struct {
    uint32_t pid;
    int in, stop, phase, meter_off;     /* phase 0 wait, 1 level asked, 2 pause, 3 statistic asked, 4 done, 5 attribute asked */
    unsigned who;                       /* bit 0 Jason, bit 1 Lucia */
    uint32_t site, site_is;             /* where the call is swapped, 0 = not now */
    unsigned long start, t, next, note;
    uint64_t meter;
    float cap;
    struct { uint64_t obj; uint32_t points, want, before; int calm, said, bad; unsigned long t; } a[2]; /* attribute 33 */
    unsigned asked;                     /* which of them now */
    int blind;                          /* looks without a character */
    float cap_was; unsigned long check; /* the meter before the last raise, looked at 2 min later */
} fm;
static struct { int read, have[2]; uint32_t own[2]; } fm_bk;

static uint32_t fm_ror(uint32_t v, unsigned n) { n &= 31; return n ? v >> n | v << (32 - n) : v; }
static float fm_f(uint32_t v) { float f; memcpy(&f, &v, 4); return f; }
/* the game keeps these numbers scrambled with a key beside them; r, s differ per field */
static float fm_get(uint32_t v, uint32_t key, unsigned r, unsigned s) {
    uint32_t k = fm_ror(key, r);
    return fm_f(~fm_ror(fm_ror(v ^ k, 32 - ((k & 15) + s)), 16));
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

/* The meter as the game keeps it: only read */
static void fm_look(uint32_t pid, uint64_t base, unsigned long now) {
    uint32_t b[FM_BARS][17];
    uint64_t at = 0, arr;
    float cap, left;
    int n;
    if (fm.meter_off || rd(pid, base + FM_METER, &at, 8) || !at || !(n = fm_read(pid, base, at, &arr, b, &cap, &left))) return;
    if ((at != fm.meter || !fm_near(cap, fm.cap)) && now - fm.note >= 1000ul) {
        fm.note = now;
        logmsg("INFO", "max_focus: the Focus meter holds %d.%02d (before %d.%02d), %d.%02d left, %d part(s)", (int)cap, (int)(cap * 100) % 100,
               (int)fm.cap, (int)(fm.cap * 100) % 100, (int)left, (int)(left * 100) % 100, n);
        fm.meter = at; fm.cap = cap;
    }
    if (fm.check && (long)(now - fm.check) >= 0) {
        fm.check = 0;
        logmsg("INFO", "max_focus: 2 minutes after the raise: the meter holds %d.%02d, before it %d.%02d (0 = not seen), %d.%02d left", (int)cap,
               (int)(cap * 100) % 100, (int)fm.cap_was, (int)(fm.cap_was * 100) % 100, (int)left, (int)(left * 100) % 100);
    }
}

/* One attribute of character 0 / 1, checked: its object must say it is this one */
static int fm_step; static uint32_t fm_val; /* how far fm_attr_get came, for the log */
static int fm_attr_get(uint32_t pid, uint64_t base, unsigned w, uint32_t attr, struct fm_attr *a) {
    uint64_t t = 0, tab[2], e, used = 0, def, list, thr;
    uint8_t o[0x38];
    uint32_t id = 0, stride;
    uint16_t n = 0;
    int32_t mn, mx;
    fm_step = 1; fm_val = 0;
    if (rd(pid, base + FM_CHARTAB, &t, 8) || !t || t & 7 || rd(pid, t, tab, 16) || !tab[0] || tab[0] & 7) return 0;
    stride = (uint32_t)tab[1];
    fm_step = 2; fm_val = stride;
    if (stride < 0x150 || stride > 0x10000 || stride & 7) return 0;
    e = tab[0] + (uint64_t)w * stride;
    fm_step = 3; fm_val = w;
    if (rd(pid, e + 8, &used, 8) || !used) return 0;
    uint64_t slot = 0x28u + 8u * attr;
retry_slot:
    if (rd(pid, e + slot, &a->obj, 8) || !a->obj || a->obj & 7 || rd(pid, a->obj, o, sizeof o)) return 0;
    memcpy(&def, o + 0x10, 8);
    fm_step = 4; fm_val = 0;
    if (!def || def & 7 || rd(pid, def + 0x18, &id, 4)) return 0;
    /* 003 console reported id 32 at +0x130. Only try the adjacent
     * pointer for this specific mismatch. The definition must still say 33. */
    if (attr == FM_ATTR && id == 32 && slot == 0x130) {
        slot = 0x138;
        fm_step = 8; fm_val = id;
        goto retry_slot;
    }
    fm_step = slot == 0x138 ? 9 : 5; fm_val = id;
    if (id != attr || rd(pid, def + 0x10, &list, 8) || !list || list & 7) return 0;
    fm_step = 6; fm_val = 0;
    if (rd(pid, list + 8, &thr, 8) || !thr || thr & 3 || rd(pid, list + 0x10, &n, 2) || !n) return 0;
    memcpy(&a->rank, o + 0x18, 4); memcpy(&mn, o + 0x20, 4); memcpy(&mx, o + 0x28, 4); memcpy(&a->points, o + 0x2c, 4);
    if (mx < 0) mx = 0;                 /* as the setter does it */
    if (mn > mx) mn = mx;
    if (mn < 0) mn = 0;
    if (mx > n - 1) mx = n - 1;
    if (mn > n - 1) mn = n - 1;
    if (rd(pid, thr + 4u * (uint32_t)mx, &a->top, 4) || rd(pid, thr + 4u * (uint32_t)mn, &a->low, 4)) return 0;
    a->slot = (uint32_t)slot;
    fm_step = 7; fm_val = a->top;
    return a->top <= 1000 && a->low <= a->top && a->points <= a->top;
}

static void fm_attr_log(uint32_t pid, uint64_t base, unsigned w, const char *when) {
    static const uint8_t all[5] = { 33, 3, 27, 28, 35 };
    char s[200];
    int k = 0;
    for (int i = 0; i < 5; i++) {
        struct fm_attr a;
        if (fm_attr_get(pid, base, w, all[i], &a)) k += snprintf(s + k, sizeof s - (size_t)k, " #%u=%u (rank %u, limit %u)", all[i], a.points, a.rank, a.top);
        else k += snprintf(s + k, sizeof s - (size_t)k, " #%u=?", all[i]);
        if (k >= (int)sizeof s) break;
    }
    logmsg("INFO", "max_focus: character %u attributes %s:%s", w + 1, when, s);
}

static void fm_bk_read(void) {
    char line[160];
    FILE *f = fopen(XP_FOCUS_ATTR, "r");
    fm_bk.read = 1; fm_bk.have[0] = fm_bk.have[1] = 0;
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        unsigned w, v;
        if (sscanf(line, "%u %u", &w, &v) == 2 && w - 1 < 2 && v <= 1000) { fm_bk.have[w - 1] = 1; fm_bk.own[w - 1] = v; }
    }
    fclose(f);
}
static int fm_bk_write(void) {
    FILE *f = fopen(XP_FOCUS_ATTR ".tmp", "w");
    if (!f) return -1;
    fprintf(f, "# your own maximum Focus (attribute 33) before max_focus_save: character, points. Needed to put it back: keep this file\n");
    for (unsigned w = 0; w < 2; w++) if (fm_bk.have[w]) fprintf(f, "%u %u\n", w + 1, fm_bk.own[w]);
    int bad = fflush(f) || fsync(fileno(f));
    return fclose(f) || bad || rename(XP_FOCUS_ATTR ".tmp", XP_FOCUS_ATTR) ? -1 : 0;
}

static int fm_code(uint32_t pid, uint64_t base) {
    static const uint32_t site[2] = { FM_BACK1 - 7u, FM_BACK2 - 7u }, to[2] = { FM_CAVE + 0x1c0u, FM_CAVE + 0x1d0u };
    uint8_t cur[sizeof FM_CODE], h[7], want[12], zero[24] = { 0 };
    if (rd(pid, base + FM_CAVE, cur, sizeof cur)) return -1;
    int have = !memcmp(cur, FM_CODE, sizeof cur);
    if (!have && !all_byte(cur, sizeof cur, 0) && !all_byte(cur, sizeof cur, 0xcc)) { logmsg("WARN", "max_focus: the free place in the game is taken by something else"); return -1; }
    for (unsigned i = 0; i < sizeof FM_LOOK / sizeof FM_LOOK[0]; i++)
        if (rd(pid, base + FM_LOOK[i].at, want, 12) || memcmp(want, FM_LOOK[i].is, 12)) { logmsg("WARN", "max_focus: not the expected game code at 0x%08x", FM_LOOK[i].at); return -1; }
    fm.meter_off = 0;
    for (unsigned i = 0; i < 2; i++) {
        want[0] = 0xe9; put32(want + 1, to[i] - (site[i] + 5u)); want[5] = want[6] = 0x90;
        if (rd(pid, base + site[i], h, 7) || (memcmp(h, FM_HOOK_OLD, 7) && !(have && !memcmp(h, want, 7)))) {
            logmsg("WARN", "max_focus: not the expected game code at 0x%08x: the meter is not logged", site[i]);
            fm.meter_off = 1;
        }
    }
    if (!have && (proc_write(pid, base + FM_CAVE, FM_CODE, sizeof FM_CODE) || rd(pid, base + FM_CAVE, cur, sizeof cur) || memcmp(cur, FM_CODE, sizeof cur))) return -1;
    if (proc_write(pid, base + FM_METER, zero, sizeof zero)) return -1; /* METER, ASK, DONE, VAL0, VAL1 */
    if (fm.meter_off) return 0;
    fs.wrote = elapsed_ms();        /* the game gone within a minute of this: rests (focus_gone) */
    int stop = !xp_kill(pid, SIGSTOP), bad = 0;
    for (unsigned i = 0; i < 2; i++) {
        want[0] = 0xe9; put32(want + 1, to[i] - (site[i] + 5u)); want[5] = want[6] = 0x90;
        bad |= proc_write(pid, base + site[i], want, 7);
    }
    if (bad) for (unsigned i = 0; i < 2; i++) proc_write(pid, base + site[i], FM_HOOK_OLD, 7);
    if (stop) xp_kill(pid, SIGCONT);
    fm.meter_off = bad;
    return 0;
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
    if (fm.phase == 5) { fm.phase = 4; fm.asked = 0; }
}

static int fm_ask(uint32_t pid, uint64_t base, unsigned bits, const uint32_t val[2], unsigned long now) {
    uint32_t a[4] = { bits, 0, val ? val[0] : 0, val ? val[1] : 0 };
    fm.t = now;
    return proc_write(pid, base + FM_ASK, (const uint8_t *)a, sizeof a) || fm_swap(pid, base, 1) ? -1 : 0;
}

/* Attribute 33 of both: up when on, back to the own points when off. Asks for at most one round at a time */
static void fm_attrs(uint32_t pid, uint64_t base, int on, unsigned long now) {
    uint32_t val[2] = { 0, 0 };
    unsigned bits = 0;
    for (unsigned w = 0; w < 2; w++) {
        struct fm_attr a;
        if (!fm_attr_get(pid, base, w, FM_ATTR, &a)) { fm.a[w].obj = 0; fm.a[w].calm = 0; continue; }
        if (a.obj != fm.a[w].obj || a.points != fm.a[w].points) { fm.a[w].obj = a.obj; fm.a[w].points = a.points; fm.a[w].calm = 0; continue; }
        if (++fm.a[w].calm < 3 || fm.a[w].bad >= 3 || (fm.a[w].t && now - fm.a[w].t < 60000ul)) continue;
        if (!fm.a[w].said) { logmsg("INFO", "max_focus: character %u confirmed ID 33 at +0x%x", w+1, a.slot); fm.a[w].said = 1; fm_attr_log(pid, base, w, "now"); }
        if (on) {
            if (a.points >= a.top) {
                if (fm.a[w].said < 2) { fm.a[w].said = 2; logmsg("OK", "max_focus: character %u has the most the game allows (%u): nothing to raise", w + 1, a.points); }
                continue;
            }
            if (!fm_bk.have[w] || a.points > fm_bk.own[w]) { /* lower: an older save, the higher is kept */
                int had = fm_bk.have[w]; uint32_t was = fm_bk.own[w];
                fm_bk.have[w] = 1; fm_bk.own[w] = a.points;
                if (fm_bk_write()) {
                    fm_bk.have[w] = had; fm_bk.own[w] = was; fm.a[w].bad = 3;
                    logmsg("WARN", "max_focus: cannot keep your own points in %s: character %u is left alone", XP_FOCUS_ATTR, w + 1);
                    continue;
                }
            }
            val[w] = a.top;
        } else {
            if (!fm_bk.have[w] || a.points != a.top || fm_bk.own[w] >= a.top) continue;
            val[w] = fm_bk.own[w];
        }
        fm.a[w].before = a.points; fm.a[w].want = val[w];
        bits |= 16u << w;
    }
    if (!fm.a[0].obj && !fm.a[1].obj && fm.blind >= 0 && ++fm.blind == 120) {
        fm.blind = -1;
        logmsg("WARN", "max_focus: attribute 33 not found for 2 minutes (step %d, value %u): nothing raised so far", fm_step, fm_val);
    }
    if (!bits) return;
    fm.asked = bits >> 4;
    for (unsigned w = 0; w < 2; w++) if (fm.asked >> w & 1) fm.a[w].t = now ? now : 1;
    fm.cap_was = fm.cap;
    if (fm_ask(pid, base, bits, val, now)) { for (unsigned w = 0; w < 2; w++) if (fm.asked >> w & 1) fm.a[w].bad++; fm.asked = 0; return; }
    fm.phase = 5;
}

static void fm_attrs_done(uint32_t pid, uint64_t base, int on, unsigned long now) {
    int good = 0;
    for (unsigned w = 0; w < 2; w++) {
        struct fm_attr a;
        if (!(fm.asked >> w & 1)) continue;
        if (!fm_attr_get(pid, base, w, FM_ATTR, &a)) { logmsg("INFO", "max_focus: character %u is gone (loading or switched): again later", w + 1); continue; }
        if (a.points != fm.a[w].want) {
            fm.a[w].bad++;
            logmsg("WARN", "max_focus: character %u: asked for %u, the game has %u (%s)", w + 1, fm.a[w].want, a.points, fm.a[w].bad < 3 ? "again in a minute" : "left alone until the next start");
            continue;
        }
        fm.a[w].bad = 0; good = 1;
        logmsg("OK", "max_focus: character %u: maximum Focus %u -> %u (%s)", w + 1, fm.a[w].before, a.points, on ? "the most the game allows" : "your own back; save the game to keep it");
        fm_attr_log(pid, base, w, "after");
    }
    if (good) { fm.check = now + 120000ul; notify_raw(on ? "VIREE VI | Max Focus: raised by the game's own setter" : "VIREE VI | Max Focus off: your own maximum is back. Save the game"); }
    fm.asked = 0;
}

/* after focus_tick; top = focus.h has seen 4/4 in the story's data */
static void fm_tick(uint32_t pid, uint64_t base, int on, const int top[2], unsigned long now) {
    uint32_t done = 0;
    if (fm.pid != pid) { memset(&fm, 0, sizeof fm); fm.pid = pid; fm.start = now; fm.next = now + 60000ul; fm_bk_read(); return; }
    if (!B3 || fm.stop || (long)(now - fm.next) < 0) return;
    fm.next = now + (fm.site ? 200ul : 1000ul);
    if (fs_hold || (!on && !fm_bk.have[0] && !fm_bk.have[1])) { if (fm.site) fm_off(pid, base); return; }
    if (!on && (fm.phase == 1 || fm.phase == 3)) fm_off(pid, base);
    if (!fm.in) {
        if (fm_code(pid, base)) { fm.stop = 1; logmsg("WARN", "max_focus: left alone until the next start"); return; }
        fm.in = 1;
        logmsg("OK", "max_focus: our code is in");
    }
    fm_look(pid, base, now);
    unsigned who = (top[0] ? 1u : 0u) | (top[1] ? 2u : 0u);
    if (fm.phase == 4 && on && who & ~fm.who) fm.phase = 0;  /* the other one's level came later */
    if (on && (fm.phase == 0 || fm.phase == 2)) {
        if (fm.phase == 0 ? !who : now - fm.t < 10000ul) return;
        if (!fm.phase) fm.who = who;
        if (fm_ask(pid, base, fm.phase ? fm.who << 2 : fm.who, NULL, now)) { fm.phase = 4; fm.stop = 1; logmsg("WARN", "max_focus: left alone until the next start"); return; }
        fm.phase++;
        return;
    }
    if (fm.phase == 4 || !on) { if (fm.phase != 5) { fm_attrs(pid, base, on, now); return; } }
    if (!rd(pid, base + FM_DONE, &done, 4) && done) {
        fm_swap(pid, base, 0);
        fm.t = now;
        if (fm.phase == 5) { fm_attrs_done(pid, base, on, now); fm.phase = 4; return; }
        logmsg("OK", fm.phase == 1 ? "max_focus: the game was told: Focus level 4/4" : "max_focus: the game's own Focus statistic set to 4/4");
        fm.phase++;
    } else if (now - fm.t >= 300000ul) {
        uint32_t zero = 0;
        proc_write(pid, base + FM_ASK, (const uint8_t *)&zero, 4);
        fm_swap(pid, base, 0);
        logmsg("WARN", "max_focus: the game did not pass our place in 5 minutes: again later");
        if (fm.phase == 5) for (unsigned w = 0; w < 2; w++) if (fm.asked >> w & 1) fm.a[w].bad++;
        fm.asked = 0; fm.phase = 4; fm.t = now;
    }
}
