/* saves.h - one save into an empty manual slot (newer game update; the user, 2026-12-30: the last three manual slots by a timer. First this, by a button).
 * The game's own autosave is asked for, which packs the game's state; asm/saves.s starts its writing as the game's save menu does it. Nothing the
 * player saved is written over: the slot has to be empty in the game's list, and there may be no file for it on the disk. The slots are 0 to 15, the last is
 * the autosave's; the game's menu counts from 1. */
#include "saves_code.h"
#define SV_AT 0x8f40u              /* its place in the block of eyes.h: behind the speedometer's */
#define SV_REQUEST 0x06be01e0u     /* the scripts' way to ask for an autosave */
#define SV_JOB 0x0bf9ff60u         /* -> +8: 1 while it runs, 0 = done, 2 = failed */
#define SV_STATE 0x0bfba7c8u
#define SV_RESULT 0x0a87e12cu      /* 0 = written, 2 = not; SV_WHY the reason */
#define SV_WHY 0x0a87e100u
#define SV_NOT1 0x0bfa00c1u        /* no saving now */
#define SV_NOT2 0x0c2a68d2u
#define SV_LONGEST 90000ul         /* ms */
_Static_assert(SV_AT >= SM_AT + 0x40u && SV_AT + 8u <= EY_SIZE, "saves: its place");
/* the game's code that this counts on, as numbers: how the job starts a save, how the menu does, the request, and how a save begins and ends */
static struct { uint32_t at, len, is; } SV_KNOWN[] = { { 0x064a4185, 47, 0x955e0d73 }, { 0x064a41ba, 105, 0x47d1146d }, { 0x052393a7, 212, 0xaef3c413 },
    { 0x06be01e0, 89, 0xf90728e0 }, { 0x0647e918, 22, 0x591bb958 }, { 0x0647e130, 89, 0x6dfa1f1e } };
static char g_sv_say[112] = "";    /* for the web page */
static volatile int g_sv_ask;
static struct { uint32_t pid; int in, slot, disk; uint64_t job; unsigned long from, next, over; } sv;

static uint32_t sv_sum(const uint8_t *b, uint32_t n) { uint32_t h = 2166136261u; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static void sv_told(const char *lvl, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_sv_say, sizeof g_sv_say, fmt, ap);
    va_end(ap);
    logmsg(lvl, "manual save: %s", g_sv_say);
}
/* The files of the game's saves, of every user: a bit for each slot from 0 to 15, bit 16 = one was seen at all */
static uint32_t sv_files(int say) {
    uint32_t have = 0;
    struct dirent *u, *e;
    DIR *home = opendir(XP_SAVE_HOME), *d;
    while (home && (u = readdir(home))) {
        char dir[400];
        if (u->d_name[0] == '.') continue;
        snprintf(dir, sizeof dir, XP_SAVE_HOME "/%s/savedata_prospero/" XP_TITLE, u->d_name);
        if (!(d = opendir(dir))) continue;
        while ((e = readdir(d))) {
            const char *p = strstr(e->d_name, "SARC");
            char *end;
            if (say) logmsg("INFO", "manual save: on the disk: %s", e->d_name);
            if (!p) continue;
            unsigned long n = strtoul(p + 4, &end, 10);
            if (end != p + 4 && n < 16) have |= 1u << n | 1u << 16;
        }
        closedir(d);
    }
    if (home) closedir(home);
    return have;
}
static int sv_u32(uint32_t at, uint32_t *v) { return rd(sc.pid, sc.base + at, v, 4); }
/* in the game's list: 1 = empty */
static int sv_empty(int slot) { uint8_t c = 1; return !rd(sc.pid, sc.base + SV_FILES + (uint32_t)slot * 0x138u + 0x108u, &c, 1) && !c; }
/* 1 = the game saves something */
static int sv_busy(void) {
    uint32_t st = 1, op = 1, run = 1;
    return sv_u32(SV_STATE, &st) || sv_u32(SV_OPERATION, &op) || st || op || rd(sc.pid, sv.job + 8, &run, 4) || run == 1;
}
static int sv_open(void) {
    uint8_t code[sizeof SV_CODE], b[256];
    uint64_t at = ey.b + SV_AT, none = 0;
    if (sv.pid != sc.pid) { memset(&sv, 0, sizeof sv); sv.pid = sc.pid; }
    if (sv.in) return sv.in > 0 ? 0 : -1;
    sv.in = -1;
    for (unsigned i = 0; i < sizeof SV_KNOWN / sizeof *SV_KNOWN; i++)
        if (rd(sc.pid, sc.base + SV_KNOWN[i].at, b, SV_KNOWN[i].len) || sv_sum(b, SV_KNOWN[i].len) != SV_KNOWN[i].is) { logmsg("WARN", "manual save: other code at %08x", SV_KNOWN[i].at); return -1; }
    memcpy(code, SV_CODE, sizeof code);
    memcpy(code + SV_BLOCK, &at, 8);
    if (wr(sc.pid, at, &none, 8) || lx_put(sc.pid, sc.base, "manual save", SV_CAVE, code, sizeof code, 0, NULL, 0, SV_HOOKS, 1) != 1) return -1;
    sv.in = 1;
    return 0;
}
static void sv_do(uint32_t pid, uint64_t base, unsigned long now) {
    uint8_t no[3] = { 1, 1, 1 };
    uint32_t files, slot = 0, w[2] = { 0, 0 };
    uint64_t r[2] = { 0, 0 };
    if (sv.from) { sv_told("WARN", "wait, the save before is not done"); return; }
    if (sc_open(pid, base) || ey_open()) { sv_told("WARN", "another mod is in the way, or the game is paused"); return; }
    if (sv_open()) { sv_told("WARN", "not for this version of the game, or another mod is in the way"); return; }
    if (rd(pid, base + SV_JOB, &sv.job, 8) || sv.job < 0x10000 || sv.job & 7 || sv.job >> 47) { sv_told("WARN", "load your game first"); return; }
    if (rd(pid, base + SV_NOT1, no, 1) || rd(pid, base + SV_NOT2, no + 1, 1) || no[0] || no[1]) { sv_told("WARN", "the game allows no saving now"); return; }
    if (rd(pid, base + GW_MISSION, no + 2, 1) || no[2] == 1) { sv_told("WARN", "not in a mission"); return; }
    if (sv_busy()) { sv_told("WARN", "the game is saving: press again in a moment"); return; }
    files = sv_files(0);
    if (!(files >> 16)) { sv_files(1); sv_told("WARN", "your saves cannot be seen on the disk: nothing is written"); return; }
    for (int s = 12; !slot && s <= 14; s++) if (!(files >> s & 1) && sv_empty(s)) slot = (uint32_t)s;
    logmsg("INFO", "manual save: slots with a file: %04x, empty in the game's list: %d %d %d", files & 0xffff, sv_empty(12), sv_empty(13), sv_empty(14));
    if (!slot) { sv_told("WARN", "slots 13, 14 and 15 are all taken: nothing is written"); return; }
    w[0] = slot;
    if (wr(pid, ey.b + SV_AT, w, 8)) { sv_told("WARN", "could not be written"); return; }
    if (sc_call(SV_REQUEST, (uint64_t[10]){ 0 }, r) || !(r[0] & 0xffffffff)) {
        w[0] = 0;
        wr(pid, ey.b + SV_AT, w, 4);
        sv_told("WARN", "the game said no, or is paused: nothing is written");
        return;
    }
    sv.slot = (int)slot; sv.from = sv.next = now ? now : 1; sv.over = 0;
    sv_told("INFO", "saving in manual slot %u ...", slot + 1);
}
static void sv_end(void) {
    uint32_t none = 0;
    wr(sv.pid, ey.b + SV_AT, &none, 4);
    sv.from = 0;
    notify_raw("VIREE VI | Manual save: %s", g_sv_say);
}
static void sv_tick(uint32_t pid, unsigned long now) {
    uint32_t took = 0, left = 2, why = 0, failed = 2;
    if (sv.pid && sv.pid != pid) { memset(&sv, 0, sizeof sv); g_sv_say[0] = 0; }
    if (!sv.from || (long)(now - sv.next) < 0) return;
    sv.next = now + 500ul;
    if (rd(pid, ey.b + SV_AT + 4, &took, 4)) return;
    if (sv_busy()) {
        sv.over = 0;
        if (now - sv.from > SV_LONGEST) { sv_told("WARN", "not done after %lu seconds: look in the game's menu", SV_LONGEST / 1000); sv_end(); }
        return;
    }
    if (!sv.over) { sv.over = now; if (took == (uint32_t)sv.slot) return; } /* seen twice */
    if (took != (uint32_t)sv.slot) {
        if (now - sv.over < 3000ul) return;
        sv_told("WARN", took ? "slot %d is not empty after all: the game made an autosave instead" : "the game did not get as far as slot %d: nothing is written", sv.slot + 1);
        sv_end();
        return;
    }
    if (sv_u32(SV_RESULT, &left) || rd(pid, sv.job + 8, &failed, 4)) return;
    sv_u32(SV_WHY, &why);
    if (left || failed == 2) { sv_told("WARN", "the game could not write slot %d (reason %u)", sv.slot + 1, why); sv_end(); return; }
    if (!(sv_files(0) >> sv.slot & 1)) { /* the file is there, too */
        if (now - sv.over < 10000ul) return;
        sv_files(1);
        sv_told("WARN", "the game says slot %d is written, but there is no file", sv.slot + 1);
    }
    else sv_told("OK", "saved in manual slot %d (%lu s, in the game's list: %s)", sv.slot + 1, (now - sv.from) / 1000, sv_empty(sv.slot) ? "not yet" : "yes");
    sv_end();
}
