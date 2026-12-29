/* money.h - Add Money (newer game update), after OpenLeonidaMenu by James St-Pierre (MIT): base/core/src/money.cpp. The game's own deposit
 * is asked for, on its script thread (asm/eyes.s): nothing is written into a balance, so the game counts, shows and saves it itself. */
enum { MO_ADD = 0x0207f930, MO_OF = 0x01a43bc0, MO_BALANCE = 0x01a477c0, MO_CLASS = 0x0a1a3f10, MO_REFUSED = 0x0d6b1ca0 };
#define MO_KIND 0x7c407083u
#define MO_REWARDED 0xbc9403c8u
#define MO_BANK_MOST 2000000 /* the game's own limit */
static const struct { const char *name; uint32_t balance, reward, source; int dollars, most; } MO[2] = { /* most: at once */
    { "cash", 0x96f2de61u, 0x64c35a35u, 0xe9458527u, 1, 100000 }, { "bank", 0x545aa73au, 0x5a4bcfc9u, 0x42b5aa6au, 2, 300000 } };
static char g_mo_say[96] = "";   /* for the web page and the phone */
static volatile int g_mo_ask;    /* dollars; below 0 = to the bank */
static struct { uint32_t pid; uint64_t inv; } mo;

static int mo_balance(int bank, int64_t *v) {
    struct own_op o[1];
    memset(o, 0, sizeof o);
    o[0].fn = MO_BALANCE; o[0].flags = 1; o[0].a[0] = mo.inv; o[0].a[1] = MO_KIND; o[0].a[2] = MO[bank].balance;
    if (ey_ask(o, 1, 0)) return -1;
    *v = (int64_t)o[0].ret[0];
    return *v < 0 || *v > 1000000000000ll ? -2 : 0;
}
/* Do functions start there? */
static int mo_code(void) {
    static const uint32_t F[3] = { MO_ADD, MO_OF, MO_BALANCE };
    int ok = 1;
    for (int i = 0; i < 3; i++) {
        uint8_t c[13]; /* from one byte before */
        if (rd(sc.pid, sc.base + F[i] - 1, c, sizeof c)) return 0;
        int starts = (c[1] == 0x55 && c[2] == 0x48 && c[3] == 0x89 && c[4] == 0xe5) || c[0] == 0xcc || c[0] == 0xc3 || c[0] == 0x90;
        logmsg(starts ? "INFO" : "WARN", "money: %08x: %02x | %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x", F[i], c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9], c[10], c[11], c[12]);
        ok &= starts;
    }
    return ok;
}
static const char *mo_try(uint32_t pid, uint64_t base, int bank, int want, int64_t *was, int64_t *now) {
    struct own_op o[1];
    uint64_t me[2] = { 0, 0 }, obj, comp, dep[8] = { 0 };
    uint32_t num = 0, no = 0, answer;
    float items;
    if (sc_open(pid, base) || ey_open()) return "another mod is in the way, or the game is paused";
    if (mo.pid != pid) { mo.inv = 0; if (!mo_code()) return "not for this version of the game"; mo.pid = pid; }
    if (sc_call(SC_ME, (uint64_t[10]){ 0 }, me)) return "the game is paused";
    if (!me[0] || !(obj = ln_obj((struct ent){ me[0], me[1] })) || rd(pid, obj + 0x9c, &num, 4) || !num) return "you were not found in the game";
    memset(o, 0, sizeof o);
    o[0].fn = MO_OF; o[0].flags = 1; o[0].a[0] = num;
    if (ey_ask(o, 1, 0)) return "the game is paused";
    comp = o[0].ret[0];
    if (comp < 0x10000 || comp >> 47 || rd(pid, comp + 0x18, &mo.inv, 8) || mo.inv < 0x10000 || mo.inv >> 47) return "your inventory was not found";
    int c = mo_balance(bank, was);
    if (c) return c == -1 ? "the game is paused" : "the balance makes no sense: left alone";
    if (want > MO[bank].most) want = MO[bank].most;
    if (bank && want > MO_BANK_MOST - *was) want = (int)(MO_BANK_MOST - *was);
    if (want <= 0) return "the bank is full";
    if (rd(pid, base + MO_REFUSED, &no, 4)) return "the game's answer cannot be read";
    /* what it is given stands in the call's own room: the deposit in out, the reward and the request behind the answer */
    items = (float)((want + MO[bank].dollars - 1) / MO[bank].dollars);
    memset(o, 0, sizeof o);
    o[0].fn = MO_ADD; o[0].flags = 1;
    o[0].a[0] = own_out(0, 6); o[0].a[1] = mo.inv; o[0].a[2] = own_out(0, 0);
    dep[0] = base + MO_CLASS; dep[2] = MO_REWARDED; dep[3] = MO[bank].source; dep[4] = 1ull | 1ull << 32; dep[5] = own_out(0, 5);
    memcpy(o[0].out, dep, sizeof dep);
    memcpy(o[0].rest, &MO[bank].reward, 4); memcpy(o[0].rest + 4, &items, 4);
    if (ey_ask(o, 1, 0)) return "no answer from the game: look at your money before you press again";
    memcpy(&answer, o[0].rest + 0x10, 4);
    if (!answer || answer == no) return "the game said no";
    for (int i = 0; i < 20; i++) { /* it may arrive some frames later */
        if (!mo_balance(bank, now) && *now > *was) return NULL;
        usleep(100000);
    }
    return "asked for, but the balance has not changed yet";
}
static void mo_do(uint32_t pid, uint64_t base, int bank, int want) {
    int64_t was = -1, now = -1;
    const char *why = mo_try(pid, base, bank, want, &was, &now);
    if (why) snprintf(g_mo_say, sizeof g_mo_say, "%s", why);
    else snprintf(g_mo_say, sizeof g_mo_say, "+$%lld, %s now $%lld", (long long)(now - was), MO[bank].name, (long long)now);
    logmsg(why ? "WARN" : "OK", "money: %s, $%d asked: %s (before %lld, after %lld)", MO[bank].name, want, g_mo_say, (long long)was, (long long)now);
    notify_raw("VIREE VI | Money: %s", g_mo_say);
}
