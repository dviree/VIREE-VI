/* Run indoors (newer game update). After Sprint Indoors & Hotel Fast Travel by Derksniff (MIT): the player's flag "can
 * sprint in an interior" stays on and "shop speed restrictions" stays off. The game's scripts set them again (a safe house,
 * a mission), so they are looked at four times a second. Asked for through calls.h; the flags' numbers are from the
 * newer update's own list of names (tools/find_natives.py's way, on its eboot). */
#define SI_GET 0x06b5a8a0u /* GET_ and SET_PED_CONFIG_FLAG, each with its own id in its code */
#define SI_SET 0x06b5be00u
static const uint32_t SI_FLAG[2] = { 535, 507 }; /* PCF_CanSprintInInterior, PCF_EnableShopSpeedRestrictions: the eboot's list at 09d16ad4, 09d16984 */
static struct {
    uint32_t pid;
    int in, had, said, took, asked; /* in: 1 = ready, -1 = not in this game; took: how often a script had set them back */
    uint8_t own[2];
    struct ent me;
    unsigned long next, tell;
} si;

static int si_open(uint32_t pid, uint64_t base) {
    uint64_t a = 0, b = 0;
    if (si.in) return si.in;
    si.in = rd(pid, base + 0x06b5a986u, &a, 8) || rd(pid, base + 0x06b5beb2u, &b, 8) || a != 0x376d4aec811acee7ull || b != 0x40be3b9ce6ec01b3ull || sc_open(pid, base) ? -1 : 1;
    if (si.in < 0) logmsg("WARN", "sprint: the game's functions are not where they were, or in use: off");
    return si.in;
}
/* flag k to v. -1 = no answer */
static int si_put(int k, uint8_t v) {
    uint64_t r[2];
    if (sc_ent(SI_GET, si.me, SI_FLAG[k], r)) return -1;
    if ((uint8_t)r[0] == v) return 0;
    return sc_call(SI_SET, (uint64_t[10]){ si.me.a, si.me.b, SI_FLAG[k], v }, NULL) ? -1 : 1;
}
static int si_back(void) {
    uint64_t r[2];
    if (!si.had) return 0;
    if (sc_call(SC_ME, (uint64_t[10]){ 0 }, r)) return -1;
    if (r[0] == si.me.a && r[1] == si.me.b && (si_put(0, si.own[0]) < 0 || si_put(1, si.own[1]) < 0)) return -1;
    si.had = 0;
    logmsg("INFO", "sprint: off, the game decides again");
    return 0;
}
static void sprint_tick(uint32_t pid, uint64_t base, unsigned long now) {
    uint64_t r[2];
    if (si.pid != pid) {
        memset(&si, 0, sizeof si);
        si.pid = pid; si.next = now + 30000ul;
    }
    if (!B3 || si.in < 0 || (!g_sprint && !si.had) || (long)(now - si.next) < 0) return;
    si.next = now + 250ul;
    if (sc.pid && sc.pid != pid) memset(&sc, 0, sizeof sc);
    if (si_open(pid, base) < 0) return;
    if (!g_sprint) { if (si_back()) si.next = now + 3000ul; return; }
    if (sc_call(SC_ME, (uint64_t[10]){ 0 }, r)) { si.next = now + 3000ul; return; } /* paused, or loading */
    if (!r[0]) return;
    if (!si.had || r[0] != si.me.a || r[1] != si.me.b) { /* the other of the two: their own flags first */
        struct ent me = { r[0], r[1] };
        uint8_t own[2] = { 0, 1 };
        for (int k = 0; k < 2; k++) {
            if (sc_ent(SI_GET, me, SI_FLAG[k], r)) { si.next = now + 3000ul; return; }
            own[k] = (uint8_t)r[0] != 0;
        }
        si.me = me; memcpy(si.own, own, 2); si.had = 1;
    }
    int a = si_put(0, 1), b = a < 0 ? -1 : si_put(1, 0);
    if (b < 0) { si.next = now + 3000ul; return; }
    if ((a || b) && si.said++ < 6) logmsg("OK", "sprint: running indoors is allowed%s", b ? ", in shops too" : "");
    si.took += a || b; si.asked++;
    if (!si.tell) si.tell = now + 60000ul;
    if ((long)(now - si.tell) >= 0) { /* does it hold? */
        uint64_t q[2] = { 0, 0 };
        si.tell = now + 120000ul;
        if (!sc_ent(SI_GET, si.me, SI_FLAG[0], r) && !sc_ent(SI_GET, si.me, SI_FLAG[1], q))
            logmsg("INFO", "sprint: %d looks, set back by the game %d times; now %u (1 = may run indoors) and %u (0 = may run in shops)", si.asked, si.took, (unsigned)(r[0] & 0xff), (unsigned)(q[0] & 0xff));
        si.asked = si.took = 0;
    }
}
/* this ELF ends */
static void sprint_off(uint32_t pid) { if (si.pid == pid && si.in > 0) si_back(); }
