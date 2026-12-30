/* handling.h - Steering Lock and Slide Grip: how far the front wheels turn, and what a sliding tyre still holds. Where they are was read in Leonida Menu
 * v0.7.1's ELF (none of its code is used), and tools/match_builds.py on the user's two eboots gave the newer game update's address (2026-12-30).
 * A vehicle's block (the one of its gears: +0x24 how many, +0x28 a list) has its parts, each beginning with its kind; HA_KIND is the handling: +8 the lock in
 * radians and +0xc one divided by it, +0x1f8 a list of up to 4 tyres (+0x200 how many), 0x34 bytes each, +0x28 the slide grip. Only numbers in the game's
 * data are written, and only when all of that looks right. The lock is for the player's own driving only: Auto Drive's drivers know how much this car turns. Slide
 * grip is for them too (auto_slide_grip: x1.5 at least, for everybody): it changes nothing as long as the tyres hold, so what they plan with stays true. The game may share a record
 * between cars of one model.
 */
#define HA_KIND 0x0a20e5b0u
#define HA_TYRE 0x34u
static const float HA_LOCK[4] = { 1.f, .75f, 1.25f, 1.5f }, HA_SLIDE[4] = { 1.f, 1.25f, 1.5f, 2.f };
#define HA_MOST 1.2f /* radians; the wheels never turn further than that */
static struct {
    uint32_t pid; struct ent car; uint64_t rec, tyres; int n, told; unsigned long next;
    float lock, slide[4], setl, sets[4]; /* as built, and as it was written; setl 0 = not written */
} ha;
static int ha_ok(float v, float lo, float hi) { return __builtin_isfinite(v) && v >= lo && v <= hi; }
/* Which of a vehicle's blocks has the list is another number in each game update, and the one that match_builds.py took for it (0x10) was not it: "this vehicle
 * has no such record" for every car (the console, v2.0.128). So every block of the car is looked at once, only read, until one has the handling in its list. */
static uint64_t ha_in(uint64_t b, uint32_t *n, uint64_t *first) { /* the record in this block's list */
    uint64_t list = 0, p[64], kind;
    *n = 0; *first = 0;
    if (!b || rd(sc.pid, b + 0x24, n, 4) || !*n || *n > 64 || rd(sc.pid, b + 0x28, &list, 8) || list < 0x10000 || list & 7 || list >> 47 || rd(sc.pid, list, p, *n * 8ul)) { *n = 0; return 0; }
    for (uint32_t i = 0; i < *n; i++) {
        if (p[i] < 0x10000 || p[i] & 7 || p[i] >> 47 || rd(sc.pid, p[i], &kind, 8)) continue;
        if (!*first) *first = kind;
        if (kind == sc.base + HA_KIND) return p[i];
    }
    return 0;
}
static int ha_block; static uint32_t ha_blockpid; /* 1 + the block's number, once it is known */
static uint64_t ha_record(struct ent car) {
    uint64_t obj = ln_obj(car), t = 0, s = 0, v[2], first, r;
    uint32_t id = 0, m = 0, n;
    uint16_t at[96];
    if (ha_blockpid != sc.pid) { ha_blockpid = sc.pid; ha_block = 0; }
    if (!obj || rd(sc.pid, obj + 0x9c, &id, 4) || (id & 0x3e0000) != 0x40000 || rd(sc.pid, sc.base + 0x0dbf7fc4, &m, 4) || !m || m > 1024 ||
        rd(sc.pid, sc.base + 0x0dbf7fd0, &t, 8) || rd(sc.pid, sc.base + 0x0dbf7fe0, &s, 8) || !t || !s) return 0;
    uint32_t most = m < 96 ? m : 96;
    if (rd(sc.pid, t + 2ull * ((id & 0x1ffff) * m), at, 2 * most)) return 0;
    if (ha_block) {
        uint32_t c = (uint32_t)ha_block - 1;
        return at[c] != 0xffff && !rd(sc.pid, s + 0x10ull * c, v, 16) && v[0] ? ha_in(v[0] + at[c] * v[1], &n, &first) : 0;
    }
    char say[200] = ""; size_t k = 0;
    for (uint32_t c = 0; c < most; c++) {
        if (at[c] == 0xffff || rd(sc.pid, s + 0x10ull * c, v, 16) || v[0] < 0x10000 || v[0] >> 47 || v[1] < 0x30 || v[1] > 0x10000) continue;
        if ((r = ha_in(v[0] + at[c] * v[1], &n, &first))) { ha_block = 1 + (int)c; logmsg("OK", "handling: found in block 0x%x of the car, %u parts in its list", c, n); return r; }
        if (n && first > sc.base && k < sizeof say - 40) k += (size_t)snprintf(say + k, sizeof say - k, " %x:%u,%llx", c, n, (unsigned long long)(first - sc.base));
    }
    if (ha.told < 10) logmsg("WARN", "handling: in none of the car's %u blocks; lists (block:parts,first kind):%s", most, k ? say : " none");
    return 0;
}
/* as built: only what still is as this wrote it, and only while the record is still one */
static void ha_back(void) {
    uint64_t kind = 0;
    float v[2];
    if (ha.rec && !rd(sc.pid, ha.rec, &kind, 8) && kind == sc.base + HA_KIND) {
        if (ha.setl > 0.f && !rd(sc.pid, ha.rec + 8, v, 8) && v[0] == ha.setl) { v[0] = ha.lock; v[1] = 1.f / ha.lock; wr(sc.pid, ha.rec + 8, v, 8); }
        uint64_t t = 0;
        rd(sc.pid, ha.rec + 0x1f8, &t, 8);
        for (int i = 0; t && t == ha.tyres && i < ha.n; i++)
            if (ha.sets[i] > 0.f && !rd(sc.pid, t + HA_TYRE * (uint32_t)i + 0x28, v, 4) && v[0] == ha.sets[i]) wr(sc.pid, t + HA_TYRE * (uint32_t)i + 0x28, &ha.slide[i], 4);
    }
    ha.rec = 0; ha.n = 0; ha.car.a = ha.car.b = 0; ha.setl = 0.f; memset(ha.sets, 0, sizeof ha.sets);
}
/* a new car: what it has. 0 = nothing that can be used */
static int ha_read(struct ent car) {
    float v[2] = { 0.f, 0.f };
    uint16_t n = 0;
    ha.car = car; ha.n = 0; ha.lock = 0.f;
    if (!(ha.rec = ha_record(car))) return 0;
    if (!rd(sc.pid, ha.rec + 8, v, 8) && ha_ok(v[0], .1f, 1.5f) && ha_ok(v[0] * v[1], .98f, 1.02f)) ha.lock = v[0];
    if (!rd(sc.pid, ha.rec + 0x1f8, &ha.tyres, 8) && ha.tyres && !rd(sc.pid, ha.rec + 0x200, &n, 2) && n >= 1 && n <= 4) {
        for (ha.n = 0; ha.n < n; ha.n++) if (rd(sc.pid, ha.tyres + HA_TYRE * (uint32_t)ha.n + 0x28, &ha.slide[ha.n], 4) || !ha_ok(ha.slide[ha.n], .05f, 20.f)) { ha.n = 0; break; }
    }
    if (ha.told++ < 10) logmsg(ha.lock > 0.f || ha.n ? "OK" : "WARN", "handling: this car's wheels turn %.0f degrees, %d tyres, slide grip %.2f%s", (double)ha.lock * 57.29578, ha.n, ha.n ? (double)ha.slide[0] : 0., ha.lock > 0.f && ha.n ? "" : ": not all of it looks right, that part is left alone");
    { /* what our own driver could plan with instead of getting to know it: first the log has to say what the numbers mean */
        float g = 0.f, b[2] = { 0.f, 0.f };
        if (ha.n) rd(sc.pid, ha.tyres + 0x24, &g, 4);
        rd(sc.pid, ha.rec + 0xb4, b, 4); rd(sc.pid, ha.rec + 0xcc, b + 1, 4);
        if (ha.told <= 10) logmsg("INFO", "handling: as built: tyre grip %.3f, brakes %.3f, handbrake %.3f", (double)g, (double)b[0], (double)b[1]);
    }
    return ha.lock > 0.f || ha.n;
}
static void ha_tick(uint32_t pid, uint64_t base, unsigned long now) {
    struct ent me, car;
    int c;
    if (ha.pid != pid) { memset(&ha, 0, sizeof ha); ha.pid = pid; ha.next = now + 30000ul; }
    int drives = ad.mode != AD_OFF && !ad.hands, less = g_ai_slide && !(drives && ad.mode == AD_RACE && RP_GAMES(ad.rp)); /* not on Race AI in a race: as in v2.0.128 */
    int on = g_slide || less || (!drives && g_lock);
    float slide = HA_SLIDE[g_slide & 3];
    if (less && slide < 1.5f) slide = 1.5f;
    if ((!on && !ha.car.a) || (long)(now - ha.next) < 0) return;
    ha.next = now + 1000ul;
    if (sc_open(pid, base)) return;
    if (!on) { ha_back(); return; }
    if ((c = sc_car(&me, &car)) < 0) return;
    if (c || sc_drives(me, car) != 1) return;
    if (car.a != ha.car.a || car.b != ha.car.b) {
        ha_back();
        if (!ha_read(car) && !ha.rec && ha.told++ < 10) logmsg("INFO", "handling: this vehicle has no such record");
    } else if (ha.rec && ha_record(car) != ha.rec) { ha_back(); return; } /* the game has another one for it now */
    if (!ha.rec) return;
    if (ha.lock > 0.f) {
        float v[2], to = ha.lock * HA_LOCK[drives ? 0 : g_lock & 3];
        if (to > HA_MOST) to = ha.lock > HA_MOST ? ha.lock : HA_MOST;
        if (to != (ha.setl > 0.f ? ha.setl : ha.lock)) { v[0] = to; v[1] = 1.f / to; if (!wr(sc.pid, ha.rec + 8, v, 8)) ha.setl = to; }
    }
    for (int i = 0; i < ha.n; i++) {
        float to = ha.slide[i] * slide;
        if (to != (ha.sets[i] > 0.f ? ha.sets[i] : ha.slide[i]) && !wr(sc.pid, ha.tyres + HA_TYRE * (uint32_t)i + 0x28, &to, 4)) ha.sets[i] = to;
    }
}
static void ha_off(uint32_t pid) { if (ha.pid == pid && sc.pid == pid && ha.car.a) ha_back(); }
