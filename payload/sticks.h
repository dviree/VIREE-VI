/* The two Manifesticks in the game's shops, newer game update only. Ported from Leonida Enhanced Edition 3.1.0 (lowbit,
 * github.com/lowbit/leonida-enhanced-edition, GPL-3.0), src/stickshop.h. No shop sells them; the shops that sell the Driip
 * Vape over a counter sell them too while this is on. None of the game's data is written over: a list gets a longer copy
 * in memory of ours, and the list's {pointer, how many} is pointed there. Off: the game's own pointer is put back.
 *   menu places   the shop types' menus: a node's items, 0x18 each. The new entries are the vape's with another item number
 *   shops' lists  what one shop has: {item, menu place}, 8 each
 *   prices        every price of the game, sorted by item, 0x28 each. Vitality is in it, Pure is not
 * The pointer goes in before the longer count and out after it. The prices are 1 MB: asm/stick_mem.s asks the game's malloc
 * for that, once. asm/stick_ask.s says that a stick may be shown and bought, as long as its price is not 0; that is written
 * last and taken out first. The game's own flags of the sticks stay 0: they go into the save.
 * Included by extras.h, which calls sp_tick once a second. */
#define SP_SHOPS  0x0dc0b800u     /* +0x10 shop types with their menus, +0x20 what a type has, +0x30 what one shop has; the u64 before: the file it came from */
#define SP_PRICES 0x0dc0c460u     /* +0x30 the price of each item; the same before it */
#define SP_S      SK_STATE        /* struct sp_state, then what asm/stick_mem.s uses */
#define SP_FN     (SK_STATE + 0x210u) /* u64 malloc (taken once), u64 its answer, 1 before that */
#define SP_MAGIC  0x504f48534b495453ull
#define SP_LISTS  0x2000u         /* our longer lists, behind the prices */
#define SP_MEM    (SK_SIZE - SP_LISTS)
#define SP_PRICE_LIST 0x30
#define SP_VAPE   0xDBECA8C0u
#define SP_VIT    0x06210773u
#define SP_PURE   0x38586BE1u
#define SP_VIT_COSTS  5
#define SP_PURE_COSTS 5
#define SP_CASH   0x7C407083u
#define SP_BUY    0xC96FEC6Bu     /* cost_shop_default */
#define SP_ACTIONS 8
#define SP_SLOTS  12
#define SP_MOST   64              /* a longer list is not one we know */
#define SP_TRIES  5
#define SP_SETTLE 20000           /* us between pointer and count: whoever read the one has read the other by then */
struct sp_list { uint64_t at; uint16_t n, room; uint32_t pad; };   /* the game's {pointer, how many, room} */
struct sp_slot { uint64_t at; struct sp_list game, ours; };        /* where it stands, what stood there, what we put */
struct sp_state { uint64_t magic, mem, shops, prices; uint32_t price[2], n, used; struct sp_slot slot[SP_SLOTS]; };   /* price: what Vitality and Pure are sold for now, 0 = not sold */
struct sp_node { uint32_t key, w[5]; struct sp_list kids, items; };
struct sp_item { uint32_t item, w[5]; };
struct sp_type { uint32_t type, pad; struct sp_list nodes, items; };
struct sp_shop { uint32_t list, type; struct sp_list items, never; };          /* besides what its type has, and what of that it does not have */
struct sp_price { uint32_t item, pad; uint64_t a; uint32_t item2, pad2; struct sp_list actions; };
struct sp_action { uint32_t action, many; uint64_t a; struct sp_list costs; uint64_t b[2]; };
struct sp_own { struct sp_action action[SP_ACTIONS]; uint32_t cost[2]; };       /* ours, behind our price table: the actions and the price of a stick */
_Static_assert(sizeof(struct sp_state) == 0x210 && offsetof(struct sp_state, price) == 0x20 && sizeof(struct sp_node) == 0x38 && sizeof(struct sp_item) == 0x18 && sizeof(struct sp_type) == 0x28 &&
               sizeof(struct sp_shop) == 0x28 && sizeof(struct sp_price) == 0x28 && sizeof(struct sp_action) == 0x30, "the game's shop data");
static struct { uint32_t pid; uint64_t base; const char *said; int tries, had, none, asks; uint64_t shops, prices; } g_sp; /* tries: that failed in this game; had: our state was there; none: looks without it */
static struct sp_state g_sps;

static int sp_gone(void) { return xp_kill(g_sp.pid, 0) != 0; }
/* 64 KB at a time, and a closed game is seen before every write */
static int sp_rd(uint64_t a, void *v, size_t n) {
    for (size_t o = 0; o < n; o += 0x10000) if (rd(g_sp.pid, a + o, (uint8_t *)v + o, (uint32_t)(n - o < 0x10000 ? n - o : 0x10000))) return -1;
    return 0;
}
static int sp_wr(uint64_t a, const void *v, size_t n) {
    for (size_t o = 0; o < n; o += 0x10000) if (sp_gone() || wr(g_sp.pid, a + o, (const uint8_t *)v + o, (uint32_t)(n - o < 0x10000 ? n - o : 0x10000))) return -1;
    return 0;
}
static int sp_keep(void) { return sp_wr(g_sp.base + SP_S, &g_sps, sizeof g_sps); }
/* a list as the game's own reader takes it, all of it */
static int sp_all(const struct sp_list *l, void *v, size_t size, int most) {
    return l->n && (!l->at || l->at & 3 || l->n > most || sp_rd(l->at, v, l->n * size)) ? -1 : l->n;
}
static void sp_say(const char *why) {
    if (g_sp.said != why) logmsg("INFO", "manifesticks: %s", why);
    g_sp.said = why;
}
/* our list over the game's, or the game's back: never a count that is longer than what the pointer beside it has */
static int sp_swap(uint64_t at, const struct sp_list *l, int longer) {
    if (longer) return sp_wr(at, &l->at, 8) || (usleep(SP_SETTLE), sp_wr(at + 8, &l->n, 4)) ? -1 : 0;
    return sp_wr(at + 8, &l->n, 4) || (usleep(SP_SETTLE), sp_wr(at, &l->at, 8)) ? -1 : 0;
}
static int sp_stands(const struct sp_slot *t, const struct sp_list *l) { struct sp_list now; return !sp_rd(t->at, &now, 12) && now.at == l->at && now.n == l->n; }
/* data = ours, already written at to and read back; the note first, so that a Leonida after this one can put the game's back */
static int sp_put(uint64_t at, const struct sp_list *game, uint64_t to, int n) {
    if (g_sps.n >= SP_SLOTS) return -1;
    struct sp_slot *t = &g_sps.slot[g_sps.n];
    t->at = at; t->game = *game; t->ours = (struct sp_list){ to, (uint16_t)n, (uint16_t)n, 0 };
    if (!sp_stands(t, game)) return -1;
    g_sps.n++;
    return sp_keep() || sp_swap(at, &t->ours, 1) ? -1 : 0;
}
/* a longer copy of a short list: the game's entries, then the vape's again for each stick that is not in it. 1 = put, 0 = not wanted, -1 = failed */
static int sp_longer(uint64_t at, const struct sp_list *l, size_t size, int pure) {
    static uint8_t v[(SP_MOST + 2) * sizeof(struct sp_item)], back[sizeof v];
    int n = sp_all(l, v, size, SP_MOST), vape = -1, vit = 0, own_pure = 0;
    if (n < 0) return -1;
    for (int i = 0; i < n; i++) {
        uint32_t item; memcpy(&item, v + i * size, 4);
        if (item == SP_VAPE) vape = i;
        vit |= item == SP_VIT; own_pure |= item == SP_PURE;
    }
    if (vape < 0) return 0;
    for (int k = 0; k < 2; k++) {
        const uint32_t item = k ? SP_PURE : SP_VIT;
        if (k ? own_pure || !pure : vit) continue;
        memcpy(v + n * size, v + vape * size, size); memcpy(v + n * size, &item, 4); n++;
    }
    if (n == l->n) return 0;
    uint64_t to = g_sps.mem + SP_MEM + g_sps.used;
    if (!g_sps.mem || g_sps.used + n * size > SP_LISTS || sp_wr(to, v, n * size) || sp_rd(to, back, n * size) || memcmp(v, back, n * size)) return -1;
    g_sps.used += (uint32_t)(n * size + 15) & ~15u;
    return sp_put(at, l, to, n) ? -1 : 1;
}
/* the menu places with the vape under a node; places < 0 = something in it is not as we know it */
static void sp_walk(uint64_t node, int depth, int pure, int *seen, int *places) {
    struct sp_node d; uint64_t kids[SP_MOST];
    if (*places < 0 || !node || node & 7 || depth > 8 || ++*seen > 2000 || sp_rd(node, &d, sizeof d)) { *places = -1; return; }
    if (d.items.n && d.items.n <= SP_MOST) {
        int r = sp_longer(node + offsetof(struct sp_node, items), &d.items, sizeof(struct sp_item), pure);
        if (r < 0) { *places = -1; return; }
        *places += r;
    }
    int n = sp_all(&d.kids, kids, 8, SP_MOST);
    if (n < 0) *places = -1;
    for (int i = 0; i < n && *places >= 0; i++) sp_walk(kids[i], depth + 1, pure, seen, places);
}
/* the action that sells an item for cash; its index, -1 = none */
static int sp_sale(const struct sp_action *a, int n, uint32_t cost[2]) {
    for (int i = 0; i < n; i++)
        if (a[i].action == SP_BUY && a[i].costs.n == 1 && !sp_rd(a[i].costs.at, cost, 8) && cost[0] == SP_CASH) return i;
    return -1;
}
/* the prices: a copy of the whole table with Pure in it, both sticks with our price. price = what they will cost. NULL = ok */
static const char *sp_prices(uint64_t db, uint32_t price[2]) {
    static const uint32_t item[2] = { SP_VIT, SP_PURE }, costs[2] = { SP_VIT_COSTS, SP_PURE_COSTS };
    struct sp_list l; struct sp_price *p; struct sp_action act[SP_ACTIONS]; uint32_t cost[2]; const char *why = NULL; int vit = -1, pure = -1, at = 0, sale = 0, na = 0;
    if (sp_rd(db + SP_PRICE_LIST, &l, sizeof l) || !l.at || l.at & 7 || l.n < 1000) return "the game's prices are not as we know them";
    size_t n = l.n, table = (n + 1) * sizeof *p, size = table + 2 * sizeof(struct sp_own);
    if (!(p = calloc(2, size))) return "no memory for the prices";
    if (sp_rd(l.at, p, n * sizeof *p)) why = "the game's prices could not be read";
    for (size_t i = 0; i < n && !why; i++) {
        if (i && p[i].item <= p[i - 1].item) why = "the game's prices are not in the order we know";
        if (p[i].item == SP_VIT) vit = (int)i;
        if (p[i].item == SP_PURE) pure = (int)i;
        if (p[i].item < SP_PURE) at = (int)i + 1;
    }
    if (!why && (vit < 0 || (na = sp_all(&p[vit].actions, act, sizeof *act, SP_ACTIONS)) <= 0 || (sale = sp_sale(act, na, cost)) < 0)) why = "the Vitality Manifestick has no price in this copy";
    else if (!why && pure >= 0) why = "the Pure Manifestick has a price already";
    else if (!why && (!g_sps.mem || size > SP_MEM)) {
        logmsg("INFO", "manifesticks: Pure stays out, %s", g_sps.mem ? "there are more prices than we have room for" : "the game gave no memory for its price");
        price[0] = cost[1];
    } else if (!why) {
        struct sp_own *o = (struct sp_own *)((uint8_t *)p + table);
        memmove(p + at + 1, p + at, (n - at) * sizeof *p);
        p[at] = p[vit];                                                       /* Vitality's number is the smaller one: it has not moved */
        p[at].item = p[at].item2 = SP_PURE;
        for (int k = 0; k < 2; k++) {
            uint64_t to = g_sps.mem + table + k * sizeof *o;
            memcpy(o[k].action, act, na * sizeof *act);
            o[k].cost[0] = SP_CASH; o[k].cost[1] = price[k] = costs[k];
            o[k].action[sale].costs.at = to + offsetof(struct sp_own, cost);
            p[item[k] == SP_VIT ? vit : at].actions.at = to;
        }
        if (sp_wr(g_sps.mem, p, size) || sp_rd(g_sps.mem, (uint8_t *)p + size, size) || memcmp(p, (uint8_t *)p + size, size)) why = "our price list could not be written";
        else if (sp_put(db + SP_PRICE_LIST, &l, g_sps.mem, (int)n + 1)) why = "the price list could not be put in";
    }
    free(p);
    return why;
}
/* everything back as the game had it; a place that holds something else by now is the game's */
static void sp_undo(void) {
    int back = 0, n = (int)g_sps.n;
    g_sps.price[0] = g_sps.price[1] = 0;           /* first of all nobody sees a stick any more */
    if (sp_keep()) return;
    while (g_sps.n && !sp_gone()) {
        const struct sp_slot *t = &g_sps.slot[g_sps.n - 1];
        struct sp_list now;
        if (!sp_rd(t->at, &now, 12) && now.at == t->ours.at) {
            if (sp_swap(t->at, &t->game, 0)) return;
            back++;
        }
        g_sps.n--;
    }
    if (sp_gone()) return;
    if (n) usleep(SP_SETTLE);                      /* our lists are written anew next time */
    g_sps.used = 0; sp_keep();
    if (n) logmsg("INFO", "manifesticks: taken out again, %d of %d places", back, n);
}
/* The code that answers for the sticks; it stays in until the game ends and changes nothing while they are not sold. NULL = in */
static const char *sp_code(void) {
    return lx_put(g_sp.pid, g_sp.base, "manifesticks", SK_ASK, SK_ASK_CODE, sizeof SK_ASK_CODE, 0, NULL, 0, SK_HOOKS, 3) == 1 ? NULL : "the code that says that they may be sold is not in";
}
/* Memory, once per game: a jump over one instruction that runs every frame, till the game has answered. 1 = there */
static int sp_memory(void) {
    struct { uint64_t fn, mem; } m = { 0, 1 };
    uint64_t base = g_sp.base, mal = 0;
    uint8_t cur[sizeof SK_MEM_CODE];
    int yt, had, ok = 0;
    if (g_sp.asks > 1) return 0;
    if (!g_sp.asks++) return 0;                      /* one more look first: the game is not at its very start then */
    yt = lx_hooks(g_sp.pid, base, YT_HOOKS, 1) == 1; /* No Yellow Tint has the same place: it steps aside for a moment */
    if (yt) lx_switch(g_sp.pid, base, YT_HOOKS, 1, 0);
    had = !sp_rd(base + SK_MEM, cur, sizeof cur) && (!memcmp(cur, SK_MEM_CODE, sizeof cur) || all_byte(cur, sizeof cur, 0) || all_byte(cur, sizeof cur, 0xcc));
    if (!had || lx_hooks(g_sp.pid, base, SK_ONCE, 1) != 0) sp_say("no way to ask the game for memory (another mod?)");
    else if (xp_malloc_of(g_sp.pid, &mal) || !mal) sp_say("the game's malloc was not found");
    else if (m.fn = mal, sp_wr(base + SK_MEM, SK_MEM_CODE, sizeof SK_MEM_CODE) || sp_rd(base + SK_MEM, cur, sizeof cur) || memcmp(cur, SK_MEM_CODE, sizeof cur) ||
             sp_wr(base + SP_FN, &m, 16) || lx_switch(g_sp.pid, base, SK_ONCE, 1, 1)) sp_say("the game's memory cannot be written");
    else {
        for (int i = 0; i < 40 && m.mem == 1; i++) { usleep(25000); if (sp_rd(base + SP_FN, &m, 16)) break; }
        if (lx_switch(g_sp.pid, base, SK_ONCE, 1, 0)) logmsg("WARN", "manifesticks: the way to the game's malloc could not be taken out (it does nothing more)");
        if (m.mem == 1) { m.fn = 0; sp_wr(base + SP_FN, &m.fn, 8); sp_say("the game did not answer (paused or loading): again later"); g_sp.asks = 0; }
        else if (!m.mem || m.mem >> 47) sp_say("the game gave no memory");
        else { g_sps.mem = m.mem; ok = !sp_keep(); if (ok) logmsg("INFO", "manifesticks: %u KB for the price list", SK_SIZE >> 10); }
    }
    if (yt) lx_switch(g_sp.pid, base, YT_HOOKS, 1, 1);
    return ok;
}
/* the shops' data as they are loaded now. NULL = in */
static const char *sp_in(uint64_t shops, uint64_t prices) {
    static const uint32_t sells[2] = { 0x154B9850u, 0x2F2D35E0u };   /* st_food_drink, st_kiosk */
    static struct sp_shop shop[2048]; struct sp_type type[SP_MOST]; struct { struct sp_list types, of_type, shops; } h; uint64_t nodes[SP_MOST];
    int seen = 0, places = 0, lists = 0; uint32_t price[2] = { 0, 0 };
    if (sp_rd(shops + 0x10, &h, sizeof h) || sp_all(&h.types, type, sizeof *type, SP_MOST) <= 0 || sp_all(&h.shops, shop, sizeof *shop, 2048) <= 0) return "the game's shops are not as we know them";
    g_sps.shops = shops; g_sps.prices = prices;
    const char *why = sp_code();
    if (why || (why = sp_prices(prices, price))) return why;
    for (int i = 0; i < h.types.n; i++) {
        if (type[i].type != sells[0] && type[i].type != sells[1]) continue;
        int n = sp_all(&type[i].nodes, nodes, 8, SP_MOST);
        if (n < 0) places = -1;
        for (int k = 0; k < n; k++) sp_walk(nodes[k], 0, price[1] != 0, &seen, &places);
    }
    if (places <= 0) return places ? "a shop's menu is not as we know it" : "no menu has the Driip Vape";
    for (int i = 0; i < h.shops.n; i++) {
        if ((shop[i].type != sells[0] && shop[i].type != sells[1]) || shop[i].items.n > SP_MOST) continue;
        int r = sp_longer(h.shops.at + i * sizeof *shop + offsetof(struct sp_shop, items), &shop[i].items, 8, price[1] != 0);
        if (r < 0) return "a shop's list could not be made longer";
        if (r) logmsg("INFO", "manifesticks: shop list %08x has the Driip Vape: %d things in it, %d now", shop[i].list, shop[i].items.n, g_sps.slot[g_sps.n - 1].ours.n);
        lists += r;
    }
    if (!lists) return "no shop has the Driip Vape";
    memcpy(g_sps.price, price, sizeof price);
    if (sp_keep()) return "the prices could not be noted";
    char pure[16] = "not sold";
    if (price[1]) snprintf(pure, sizeof pure, "$%u", price[1]);
    logmsg("INFO", "manifesticks: in, %d menu places and %d shop lists; Vitality $%u, Pure %s", places, lists, price[0], pure);
    return NULL;
}
/* are the shops' tables there? */
static int sp_loaded(uint32_t pid, uint64_t base) {
    uint64_t a = 0, b = 0;
    return !rd(pid, base + SP_SHOPS, &a, 8) && a && !rd(pid, base + SP_PRICES, &b, 8) && b;
}
static void sp_tick(uint32_t pid, uint64_t base, int on) {
    static const char in[] = "on sale beside the Driip Vape: Basic Beach, The Lock Box", off[] = "off", none[] = "the game's shops are not loaded";
    uint64_t shops = 0, prices = 0, file = 0, price_file = 0;
    if (g_sp.pid != pid) { memset(&g_sp, 0, sizeof g_sp); g_sp.pid = pid; g_sp.base = base; }
    if (g_sp.tries >= SP_TRIES || sp_rd(g_sp.base + SP_S, &g_sps, sizeof g_sps)) return;
    if (g_sps.magic != SP_MAGIC) {
        static const uint8_t none_there[SK_LEN];
        uint8_t was[SK_LEN];
        if (!on || g_sp.had || !g_sp.none++) return;          /* one wrong read must not cost us the notes of what was changed */
        if (sp_rd(g_sp.base + SP_S, was, sizeof was) || memcmp(was, none_there, sizeof was)) { g_sp.tries = SP_TRIES; sp_say("their memory is used by another mod"); return; }
        memset(&g_sps, 0, sizeof g_sps); g_sps.magic = SP_MAGIC;
        if (sp_keep()) return;
    }
    g_sp.had = 1;
    /* only data that came from the game's files: the game drops such data as a whole, it never frees a single list of it */
    if (sp_rd(g_sp.base + SP_SHOPS, &shops, 8) || sp_rd(g_sp.base + SP_SHOPS - 8, &file, 8) || sp_rd(g_sp.base + SP_PRICES, &prices, 8) || sp_rd(g_sp.base + SP_PRICES - 8, &price_file, 8)) return;
    if (on && !g_sps.mem && shops && prices && file && price_file && !sp_memory()) return;
    int again = shops == g_sp.shops && prices == g_sp.prices;
    g_sp.shops = shops; g_sp.prices = prices;
    if (g_sps.n && (shops != g_sps.shops || prices != g_sps.prices)) {
        if (!again) return;                                   /* only what two looks in a row say */
        logmsg("INFO", "manifesticks: the game loaded its shops again");
        /* the list that did not change place still has ours in it, and gets the game's back like the rest; the other's place is gone */
        uint32_t k = 0;
        for (uint32_t i = 0; i < g_sps.n; i++) {
            int price = g_sps.slot[i].at == g_sps.prices + SP_PRICE_LIST;
            if (price ? prices == g_sps.prices : shops == g_sps.shops) g_sps.slot[k++] = g_sps.slot[i];
        }
        g_sps.n = k;
        if (sp_keep()) return;
        sp_undo();
        return;                                               /* in again at the next look */
    }
    const char *why = !on ? off : !shops || !prices || !file || !price_file ? none : in;
    if (!on || !shops || !prices) { if (g_sps.n) sp_undo(); }
    else if (why == in) {
        int whole = g_sps.n > 0;
        for (uint32_t i = 0; i < g_sps.n; i++) whole &= sp_stands(&g_sps.slot[i], &g_sps.slot[i].ours);
        if (!whole) {
            sp_undo();
            if (sp_gone() || g_sps.n) return;
            if ((why = sp_in(shops, prices)) != NULL) { sp_undo(); g_sp.tries++; }
            else why = in;
        }
    }
    if (sp_gone()) return;
    sp_say(why);
}
