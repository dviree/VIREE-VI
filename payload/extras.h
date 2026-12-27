/* No Yellow Tint, Coke Baggie and heavier thunderstorms, newer game update only. From Leonida Enhanced Edition 3.1.0
 * (lowbit, github.com/lowbit/leonida-enhanced-edition, GPL-3.0): asm/yellow_tint.asm, baggie/baggie.c, storm_sky.h and
 * the choice of weather types in world_rows.h. Its code is moved by tools/leonida.py. Included by main.c after rain.h.
 *
 *  no_yellow_tint  the picture's colour temperature and tint keep a limit on hot, dry, clear days
 *  coke_baggie     the baggie's own animation is missing in this copy, so using one did nothing: it gets the smelling
 *                  salts' one. The items themselves come back through remove_regional_censorship, which has to be in
 *                  before the game makes its region word at the start
 *  manifesticks    sticks.h
 *  heavy_thunder   weather_lock thunderstorm = the game's tropical storm under a closed sky, and the game's own
 *                  thunder storm rains as much as that one: only the rain level in its modifier is changed */
#include "leonida_code.h"
#define LX_REGION   0x0df82a78u     /* u32, 0 until the game has set it */
#define LX_HIDDEN   0x00040200u     /* AU/NZ release, the items are hidden */
#define LX_KEY      0x152d08a3u     /* the smelling salts' animation */
#define LX_OURS     0x594b5358u     /* LX_SKY and LX_NOTE (leonida_code.h) have our storm sky in them */
#define LX_MAPS     0x154u          /* two u32 cloud map names in a cloud record */
#define LX_HURRICANE 0x03653f47u    /* am_hurricane */
#define LX_TROPICAL  0x06695aa4u    /* am_tropical_storm */
#define LX_THUNDER   0xfa4d667fu    /* am_thunder_storm */
static const uint32_t LX_MAP[2] = { 0x3a07eb48u, 0xc7b2069eu }; /* the hurricane's, which cover nearly the whole sky */
struct lx_note { uint64_t own; uint32_t type, ours; }; /* what the type had, its number + 1 (0 = none), LX_OURS */

static struct {
    uint32_t pid;
    unsigned long next, start, since; /* since: when the part that is being tried went in */
    unsigned rest, passed;          /* bits of LX_PARTS */
    int now_in;                     /* the part that is being tried + 1 */
    int yt, bg;                     /* 0 = out, 1 = in, -1 = not possible in this game */
    int word_said, needs_said, sky_bad, rain_said;
    uint32_t used, told;
    uint64_t rain_at; float rain_own, rain_ours; /* the rain level in the thunder storm's modifier */
} lx;

/* 1 = all in, 0 = the game's own code there, -1 = something else */
static int lx_hooks(uint32_t pid, uint64_t base, const struct lx_hook *h, unsigned n) {
    unsigned in = 0, out = 0;
    uint8_t b[8];
    for (unsigned i = 0; i < n; i++) {
        if (rd(pid, base + h[i].rva, b, h[i].len)) return -1;
        in += !memcmp(b, h[i].ours, h[i].len);
        out += !memcmp(b, h[i].orig, h[i].len);
    }
    return in == n ? 1 : out == n ? 0 : -1;
}
static int lx_switch(uint32_t pid, uint64_t base, const struct lx_hook *h, unsigned n, int on) {
    int stop = !xp_kill(pid, SIGSTOP), bad = 0;
    for (unsigned i = 0; i < n && !bad; i++) bad = proc_write(pid, base + h[i].rva, on ? h[i].ours : h[i].orig, h[i].len);
    if (bad && on) for (unsigned i = 0; i < n; i++) proc_write(pid, base + h[i].rva, h[i].orig, h[i].len);
    if (stop) xp_kill(pid, SIGCONT);
    return bad ? -1 : 0;
}
/* The code in its place, then the ways to it. 1 = in, -1 = not */
static int lx_put(uint32_t pid, uint64_t base, const char *who, uint32_t cave, const uint8_t *code, uint32_t len,
                  uint32_t state, const uint8_t *init, uint32_t slen, const struct lx_hook *h, unsigned n) {
    uint8_t cur[400];
    int st = lx_hooks(pid, base, h, n);
    if (st < 0) { logmsg("WARN", "%s: not the expected game code (another mod?): left alone", who); return -1; }
    if (rd(pid, base + cave, cur, len)) return -1;
    int have = !memcmp(cur, code, len);
    if (st == 1) {
        if (!have) { logmsg("WARN", "%s: another mod's code is in the game: left alone", who); return -1; }
        logmsg("OK", "%s: already in", who);
        return 1;
    }
    if (!have) {
        if (!all_byte(cur, len, 0) && !all_byte(cur, len, 0xcc)) { logmsg("WARN", "%s: its place is used by another mod: left alone", who); return -1; }
        if (slen && (rd(pid, base + state, cur, slen) || !all_byte(cur, slen, 0))) { logmsg("WARN", "%s: its memory is used by another mod: left alone", who); return -1; }
    }
    if ((slen && proc_write(pid, base + state, init, slen)) || proc_write(pid, base + cave, code, len) ||
        rd(pid, base + cave, cur, len) || memcmp(cur, code, len) || lx_switch(pid, base, h, n, 1)) {
        logmsg("WARN", "%s: could not be written", who);
        return -1;
    }
    logmsg("OK", "%s: in", who);
    return 1;
}

#include "sticks.h"

/* The storm's type gets its own cloud record back; with "keep" >= 0 that type keeps the copy */
static void lx_sky_off(uint32_t pid, uint64_t base, int keep) {
    struct lx_note no;
    uint64_t types = 0, cur = 0;
    uint32_t nt = 0, none = 0;
    if (rd(pid, base + LX_NOTE, &no, sizeof no) || no.ours != LX_OURS || !no.type || (int)no.type - 1 == keep) return;
    if (rd(pid, base + WX_TCNT_RVA, &nt, 4) || rd(pid, base + WX_TTBL_RVA, &types, 8)) return;
    if (no.type <= nt && types) {
        uint64_t at = types + (no.type - 1) * 56ull + 0x28;
        if (rd(pid, at, &cur, 8)) return;
        if (cur == base + LX_SKY && wr(pid, at, &no.own, 8)) return;
    }
    wr(pid, base + LX_NOTE + 8, &none, 4);
}
/* 1 = the type has a closed sky, 0 = not now, -1 = the records are not the ones we know, -2 = our place is not free */
static int lx_sky_on(uint32_t pid, uint64_t base, int type) {
    static struct rf_type t[RF_MAXT];
    uint8_t rec[0x170], back[0x170];
    struct lx_note no, nb;
    uint32_t n[2], map[2] = { 0 };
    uint64_t types = 0, recs = 0, ours = base + LX_SKY;
    if (rd(pid, base + WX_TCNT_RVA, n, 8) || !n[0] || n[0] > RF_MAXT || !n[1] || n[1] > 64 || (uint32_t)type >= n[0] ||
        rd(pid, base + WX_TTBL_RVA, &types, 8) || !types || rd(pid, base + RF_RECS, &recs, 8) || !recs || rd(pid, types, t, n[0] * 56u)) return 0;
    if (t[type].cloud == ours) return 1;
    if (rd(pid, base + LX_NOTE, &no, sizeof no) || rd(pid, ours, back, sizeof back)) return 0;
    if (no.ours != LX_OURS && !(all_byte(back, sizeof back, 0) && all_byte((const uint8_t *)&no, sizeof no, 0))) return -2; /* v2.0.24 wrote over FGNG's block */
    lx_sky_off(pid, base, -1);
    #define LX_REC(p) ((p) >= recs && (p) - recs < n[1] * 0x170ull && !(((p) - recs) % 0x170u))
    for (uint32_t i = 0; i < n[0]; i++)
        if (t[i].name == LX_HURRICANE && (!LX_REC(t[i].cloud) || rd(pid, t[i].cloud + LX_MAPS, map, 8))) return -1;
    if (memcmp(map, LX_MAP, 8) || !LX_REC(t[type].cloud)) return -1;
    #undef LX_REC
    if (rd(pid, t[type].cloud, rec, sizeof rec)) return 0;
    memcpy(rec + LX_MAPS, LX_MAP, 8);
    no.own = t[type].cloud; no.type = (uint32_t)type + 1; no.ours = LX_OURS;
    if (wr(pid, base + LX_NOTE, &no, sizeof no) || rd(pid, base + LX_NOTE, &nb, sizeof nb) || memcmp(&no, &nb, sizeof no) ||
        wr(pid, ours, rec, sizeof rec) || rd(pid, ours, back, sizeof back) || memcmp(rec, back, sizeof rec)) return 0;
    return wr(pid, types + (uint32_t)type * 56ull + 0x28, &ours, 8) ? 0 : 1; /* the copy is whole: now the type points to it */
}

static void lx_rain_off(uint32_t pid) {
    float cur = 0;
    if (lx.rain_at && !rd(pid, lx.rain_at, &cur, 4) && cur == lx.rain_ours) wr(pid, lx.rain_at, &lx.rain_own, 4);
    lx.rain_at = 0;
}
/* The game's own thunder storm rains at a part of the most there is: it gets the level of the tropical storm */
static void lx_rain_on(uint32_t pid, uint64_t base) {
    static struct rf_type t[RF_MAXT];
    struct rf_key k;
    int th = -1, tr = -1;
    float a, b;
    if (rf.pid != pid || rf_tables(base, &k) || rf_rd(k.types, t, k.nt * (uint32_t)sizeof *t)) return;
    for (uint32_t i = 0; i < k.nt; i++) {
        if (t[i].name == LX_THUNDER) th = (int)i;
        if (t[i].name == LX_TROPICAL) tr = (int)i;
    }
    if (th < 0 || tr < 0 || rf_level(&k, t[tr].modifier, &b) || rf_level(&k, t[th].modifier, &a) || !(b > a && a > 0) || !rf_level_at) return;
    if (wr(pid, rf_level_at, &b, 4)) return;
    lx.rain_at = rf_level_at; lx.rain_own = a; lx.rain_ours = b;
    if (!lx.rain_said) logmsg("OK", "heavy_thunder: the game's own thunder storm: rain %d %% -> %d %%", (int)(a * 100 + .5f), (int)(b * 100 + .5f));
    lx.rain_said = 1;
}

/* One new part at a time, 15 s apart. While a part is new there is a file for it: still there at the next game start = the
 * game went down right after it, and that part rests until it is switched off and on (or a new version comes). */
#ifndef LX_TRY
#define LX_TRY XP_DATA_DIR "/%s-" XP_VERSION ".trying"
#endif
#define LX_NEW_MS 15000ul
static const char *const LX_PARTS[5] = { "no_yellow_tint", "coke_baggie", "manifesticks", "heavy_thunder", "heavy_thunder_sky" };
static void lx_try_path(int i, char p[128]) { snprintf(p, 128, LX_TRY, LX_PARTS[i]); }
static void lx_try_look(void) {
    char p[128];
    for (int i = 0; i < 5; i++) {
        lx_try_path(i, p);
        if (access(p, F_OK)) continue;
        lx.rest |= 1u << i;
        logmsg("WARN", "%s: the game went down right after it went in: rests (switch it off, save, and on to try again)", LX_PARTS[i]);
        notify_raw("VIREE VI | %s rests: the game closed right after it", LX_PARTS[i]);
    }
}
/* May part i be in the game now? done = it is in (or has given up): its time counts from there */
static int lx_may(int i, int on, int done, unsigned long now) {
    char p[128];
    unsigned b = 1u << i;
    FILE *f;
    if (!on) {
        if (lx.rest & b || lx.now_in == i + 1) { lx_try_path(i, p); unlink(p); }
        if (lx.now_in == i + 1) lx.now_in = 0;
        lx.rest &= ~b; lx.passed &= ~b;
        return 0;
    }
    if (lx.rest & b) return 0;
    if (lx.passed & b) return 1;
    if (lx.now_in == i + 1) {
        if (!done) lx.since = now;
        else if (now - lx.since >= LX_NEW_MS) { lx_try_path(i, p); unlink(p); lx.passed |= b; lx.now_in = 0; }
        return 1;
    }
    if (lx.now_in) return 0;
    lx_try_path(i, p);
    if ((f = fopen(p, "w"))) fclose(f);
    lx.now_in = i + 1; lx.since = now;
    return 1;
}
/* This ELF ends while the game runs on: that is no crash */
static void lx_try_end(void) {
    char p[128];
    if (lx.now_in) { lx_try_path(lx.now_in - 1, p); unlink(p); }
}

/* Everything of the weather back: at the end of this ELF (the two code patches stay, they need nobody) */
static void lx_off(uint32_t pid, uint64_t base) {
    if (lx.pid != pid || !B3) return;
    lx_sky_off(pid, base, -1);
    lx_rain_off(pid);
}

static void lx_tick(uint32_t pid, uint64_t base, int region, unsigned long now) {
    uint32_t w = 0, s[4];
    if (lx.pid != pid) { memset(&lx, 0, sizeof lx); lx.pid = pid; lx.start = now; lx_try_look(); }
    if (!B3 || (long)(now - lx.next) < 0) return;
    lx.next = now + 1000ul;
    if (now - lx.start < (g_fg_on ? 10000ul : 45000ul)) return; /* beside FGNG this ELF comes 45 s late already */

    if (lx_may(0, g_yellow, lx.yt, now) && !lx.yt)
        lx.yt = lx_put(pid, base, "no_yellow_tint", YT_CAVE, YT_CODE, sizeof YT_CODE, YT_STATE, YT_INIT, YT_STATE_LEN, YT_HOOKS, sizeof YT_HOOKS / sizeof YT_HOOKS[0]);
    else if (!g_yellow && lx_hooks(pid, base, YT_HOOKS, 1) == 1 && !lx_switch(pid, base, YT_HOOKS, 1, 0)) {
        lx.yt = 0;
        logmsg("OK", "no_yellow_tint: off, the game's own colors are back");
    }

    if (!rd(pid, base + LX_REGION, &w, 4) && w) {
        int hidden = (w & LX_HIDDEN) != 0;
        if (!lx.word_said) {
            lx.word_said = 1;
            logmsg(hidden ? "WARN" : "OK", "region word 0x%x: the regional items are %s", w,
                   !hidden ? "not hidden" : region ? "HIDDEN: the patch came too late for this start" : "hidden");
        }
        if ((g_baggie || g_sticks) && hidden && !lx.needs_said) {
            lx.needs_said = 1;
            logmsg("WARN", "coke_baggie, manifesticks: wait: %s", region > 1 ? "remove_regional_censorship rests after a failed start: switch it off, save, and on again" : region ? "start the game again with VIREE VI running first" : "needs remove_regional_censorship=1");
            notify_raw("VIREE VI | Coke Baggie and Manifesticks are hidden this time: do not save over a game that has some");
        }
        if ((!g_baggie || !hidden) && lx_may(1, g_baggie, lx.bg, now) && !lx.bg) {
            uint8_t init[BG_STATE_LEN] = { 0 };
            uint32_t key = LX_KEY;
            memcpy(init, &key, 4);
            lx.bg = lx_put(pid, base, "coke_baggie", BG_CAVE, BG_CODE, sizeof BG_CODE, BG_STATE, init, BG_STATE_LEN, BG_HOOKS, sizeof BG_HOOKS / sizeof BG_HOOKS[0]);
        } else if (!g_baggie && lx_hooks(pid, base, BG_HOOKS, sizeof BG_HOOKS / sizeof BG_HOOKS[0]) == 1 &&
                 !lx_switch(pid, base, BG_HOOKS, sizeof BG_HOOKS / sizeof BG_HOOKS[0], 0)) { lx.bg = 0; logmsg("OK", "coke_baggie: off"); }
        if (!hidden) sp_tick(pid, base, (!g_sticks || lx.passed & 4u || sp_loaded(pid, base)) && lx_may(2, g_sticks, g_sps.price[0] || g_sp.tries >= SP_TRIES || g_sp.asks > 1, now));
    }
    if (lx.bg == 1 && !rd(pid, base + BG_STATE, s, 16) && (s[1] != lx.used || s[2] != lx.told)) {
        lx.used = s[1]; lx.told = s[2];
        logmsg("INFO", "coke_baggie: %u used, the game gave the effect for %u", s[1], s[2]);
    }

    int storm = g_thunder && !g_snow_live && (g_markov || g_wx_lock) && wx.pid == pid && wx.res && wx.storm >= 0 && wx.applied == WXP_THUNDERSTORM ? wx.storm : -1;
    if (storm < 0 ? g_thunder : !lx_may(4, g_thunder, 1, now)) storm = -1;
    lx_sky_off(pid, base, storm);
    if (storm >= 0 && !lx.sky_bad) {
        uint64_t types = 0, cur = 0;
        int had = !rd(pid, base + WX_TTBL_RVA, &types, 8) && types && !rd(pid, types + (uint32_t)storm * 56ull + 0x28, &cur, 8) && cur == base + LX_SKY;
        int r = had ? 1 : lx_sky_on(pid, base, storm);
        if (r > 0 && !had) logmsg("OK", "heavy_thunder: thunderstorm: the tropical storm's rain under a closed sky (weather type %d)", storm);
        if (r < 0) { lx.sky_bad = 1; logmsg("WARN", "heavy_thunder: %s: the storm keeps its own sky", r == -2 ? "its place is used by another mod" : "the cloud records are not the expected ones"); }
    }
    if (!lx_may(3, g_thunder, 1, now)) lx_rain_off(pid);
    else if (!g_snow_live) {
        float lv = 0;
        if (lx.rain_at && (rd(pid, lx.rain_at, &lv, 4) || lv != lx.rain_ours)) lx.rain_at = 0; /* the game filled its table again */
        if (!lx.rain_at) lx_rain_on(pid, base);
    }
}
