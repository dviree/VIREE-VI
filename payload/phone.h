/* phone.h - VIREE VI in the game's phone, in the place of News (newer game update; phone_menu in config.txt).
 * After gta6-phone-menu by gabeparra (MIT): how the phone's movie and the News tile are found, what is drawn on them and the way
 * buttons are kept from the game are from there; the addresses of this update are from OpenLeonidaMenu by jamesst20 (MIT).
 * Different: the game runs a list of calls that is made here (asm/phone.s), as there is next to no room for code in the game.
 * D-pad Up opens the phone, Cross on our icon the menu: Up and Down a row, Left and Right change, Cross does it, Circle goes back. */
#include "phone_code.h"

#define PH_MAGIC 0x4e4f4850u
enum { PH_NOPS = 560, PH_NARGS = 500, PH_NVALS = 37, PH_NSLOTS = 32, PH_HTML = 192,
       PH_OPS = 0x40, PH_STR = 0x8c80, PH_CELL = 0x8f40, PH_VAL = 0x9080, PH_ARG = 0x9780, PH_TXT = 0xf600, PH_HEAD = 0x10f00, PH_SIZE = 0x11000 };
enum { PB_UP = 0x10, PB_RIGHT = 0x20, PB_DOWN = 0x40, PB_LEFT = 0x80, PB_CIRCLE = 0x2000, PB_CROSS = 0x4000, PB_ALL = 0x60f0 };
enum { PS_X, PS_Y, PS_W, PS_H, PS_ALPHA, PS_BGC, PS_SCALEX, PS_ROOT, PS_TEXT, PS_ADD, PS_REMOVE, PS_VISIBLE, PS_BG, PS_EMBED, PS_HTML,
       PS_MULTI, PS_SELECT, PS_MOUSE, PS_TAB, PS_SHAPE, PS_GFX, PS_CLEAR, PS_FILL, PS_ELLIPSE, PS_END, PS_MOVE, PS_LINE, PS_STRS };
static const char *const PH_WORDS[PS_STRS] = { "x", "y", "width", "height", "alpha", "backgroundColor", "scaleX", "root", "flash.text.TextField",
    "addChild", "removeChild", "visible", "background", "embedFonts", "htmlText", "multiline", "selectable", "mouseEnabled", "tabEnabled",
    "flash.display.Shape", "graphics", "clear", "beginFill", "drawEllipse", "endFill", "moveTo", "lineTo" };
enum { PV_ROOT, PV_SHAPE, PV_GFX, PV_FIELD = 5 };
/* the News tile: the 23 first children of the home screen are fixed, then the icons; News is the tenth (gta6-phone-menu) */
enum { PH_ICONS = 23, PH_NEWS = 9, PH_MOST = 17, PH_ROWS = 5 };
#define PH_SX (512.f / 864.f)
#define PH_SY (1024.f / 1536.f)
#define PH_GRACE 120ul
#define PH_UP 90ul               /* ms without a button: it is up (the game asks for the buttons once a frame) */

struct ph_val { uint64_t near[3]; uint32_t type, pad; uint64_t v, more; };
struct ph_op { uint64_t fn, a[6], pad; };
struct ph_slot { float num[7]; uint8_t on, bg, embed, pad; char html[PH_HTML]; };
static struct {
    uint32_t pid; int in, stop, runs; uint64_t b, was, base; pthread_t th; unsigned long next, from, told; int tries;
    /* the thread's */
    uint64_t obj, movie; int gone, paused, bound, drawn, opens;
    uint32_t seq, block; int busy; unsigned long busy_at, find_at;
    struct ph_op op[PH_NOPS]; struct ph_val arg[PH_NARGS]; int nop, narg;
    struct ph_slot want[PH_NSLOTS], have[PH_NSLOTS]; uint8_t made[PH_NSLOTS], left[PH_NSLOTS];
    int nwant, shape, label; unsigned long shape_at; float shape_box[4]; int shape_sel;
    /* the home screen */
    int apps, sel; float box[4]; unsigned long home, focus, told_at, other_at, search_at; int other, shown; unsigned long since_open;
    /* the menu */
    int open, row, top, armour; uint32_t held, wait; unsigned long seen[16], since, again, type_at;
} ph;

/* ---- the block ---- */
static int ph_wr(uint64_t a, const void *v, uint32_t n) {
    for (uint32_t k = 0; k < n; k += 0x800) if (wr(ph.pid, a + k, (const uint8_t *)v + k, n - k < 0x800 ? n - k : 0x800)) return -1;
    return 0;
}
static int ph_u32(uint32_t at, uint32_t v) { return wr(ph.pid, ph.b + at, &v, 4); }
static uint64_t ph_ptr(uint64_t a) { uint64_t v = 0; return a < 0x100000 || a >> 47 || rd(ph.pid, a, &v, 8) || v < 0x100000 || v >> 47 ? 0 : v; }
static void ph_vals(void) { /* nothing made yet */
    struct ph_val v[PH_NVALS];
    memset(v, 0, sizeof v);
    for (int i = 0; i < PH_NVALS; i++) v[i].near[0] = v[i].near[1] = ~0ull;
    ph_wr(ph.b + PH_VAL, v, sizeof v);
    memset(ph.made, 0, sizeof ph.made); memset(ph.have, 0, sizeof ph.have);
    ph.shape = ph.label = 0;
}
static int ph_fill(void) { /* the words, and where the values are */
    char s[PS_STRS][24];
    uint64_t c[PH_NVALS];
    memset(s, 0, sizeof s);
    for (int i = 0; i < PS_STRS; i++) snprintf(s[i], sizeof s[i], "%s", PH_WORDS[i]);
    for (int i = 0; i < PH_NVALS; i++) c[i] = ph.b + PH_VAL + (uint64_t)i * sizeof(struct ph_val);
    return ph_wr(ph.b + PH_STR, s, sizeof s) || ph_wr(ph.b + PH_CELL, c, sizeof c);
}

/* ---- a list of the game's drawing calls ---- */
static void ph_begin(void) { ph.nop = ph.narg = 0; }
static uint64_t ph_val(int i) { return ph.b + PH_VAL + (uint64_t)i * sizeof(struct ph_val); }
static uint64_t ph_str(int s) { return ph.b + PH_STR + (uint64_t)s * 24; }
static void ph_put(uint32_t fn, uint64_t obj_at, uint64_t c, uint64_t d, uint64_t e, uint64_t f) {
    if (ph.nop >= PH_NOPS) return;
    struct ph_op *o = &ph.op[ph.nop++];
    memset(o, 0, sizeof *o);
    o->fn = ph.base + fn; o->a[0] = ph.movie; o->a[1] = obj_at; o->a[2] = c; o->a[3] = d; o->a[4] = e; o->a[5] = f;
}
static uint64_t ph_args(const struct ph_val *v, int n) { /* n of them in a row; one that is there already is used again */
    if (n == 1) for (int i = 0; i < ph.narg; i++) if (ph.arg[i].type == v->type && ph.arg[i].v == v->v) return ph.b + PH_ARG + (uint64_t)i * sizeof *v;
    if (ph.narg + n > PH_NARGS) { ph.narg = PH_NARGS + 1; return ph.b + PH_ARG; }
    memcpy(ph.arg + ph.narg, v, (size_t)n * sizeof *v);
    ph.narg += n;
    return ph.b + PH_ARG + (uint64_t)(ph.narg - n) * sizeof *v;
}
static struct ph_val ph_is(uint32_t type, uint64_t v) { struct ph_val x = { { ~0ull, ~0ull, 0 }, type, 0, v, 0 }; return x; }
static struct ph_val ph_num(double d) { uint64_t u; memcpy(&u, &d, 8); return ph_is(5, u); }
#define PH_OF(i) (ph_val(i) + __builtin_offsetof(struct ph_val, v))
static void ph_set(int i, int name, struct ph_val v) { ph_put(PH_F_SET, PH_OF(i), ph_str(name), ph_args(&v, 1), 0, 0); }
static void ph_do(int i, int name, const float *x, int n) {
    struct ph_val v[4];
    for (int k = 0; k < n; k++) v[k] = ph_num((double)x[k]);
    ph_put(PH_F_DO, PH_OF(i), 0, ph_str(name), n ? ph_args(v, n) : 0, (uint64_t)n);
}
static void ph_child(int i) { ph_put(PH_F_DO, PH_OF(PV_ROOT), 0, ph_str(PS_ADD), ph_val(i), 1); }
static void ph_new(int i, int name) { ph_put(PH_F_NEW, ph.b + PH_CELL + (uint64_t)i * 8, ph_str(name), 0, 0, 0); }
static void ph_send(unsigned long now) {
    uint32_t n = (uint32_t)ph.nop;
    if (!n || ph.narg > PH_NARGS) return;
    if (ph_wr(ph.b + PH_ARG, ph.arg, (uint32_t)ph.narg * sizeof ph.arg[0]) || ph_wr(ph.b + PH_OPS, ph.op, n * sizeof ph.op[0]) ||
        rd(ph.pid, ph.b + 0x14, &ph.seq, 4) || ph_u32(0x20, n) || ph_u32(0x10, n)) return;
    ph.busy = 1; ph.busy_at = now;
}
static int ph_wait(void) { /* 1 = the last list has not run yet */
    uint32_t s = 0;
    if (ph.busy && !rd(ph.pid, ph.b + 0x14, &s, 4) && s != ph.seq) ph.busy = 0;
    return ph.busy;
}

/* ---- the phone's movie ---- */
static uint64_t ph_node(uint64_t child) { uint64_t r = ph_ptr(child + 0x48); return r ? ph_ptr(r + 0x28) : 0; }
static int ph_home_in(uint64_t d, unsigned long now);
/* The number in the movie's name is the size of its file, and that was read in the older game update. When no movie has it, the phone is the
 * movie that has the home screen's icons in it (stage and root: OpenLeonidaMenu's places for this update). Only read, nothing is called. */
static char ph_size[16];
static int ph_told; /* lines about movies */
static uint64_t ph_root(uint64_t desc) { uint64_t s = ph_ptr(desc + 0x58), a = s ? ph_ptr(s + 0xd8) : 0; return a ? ph_ptr(a) : 0; }
static void ph_parts(const char *what, uint64_t arr, uint64_t m) { /* for the log: where each part is */
    char l[1000]; int o = 0;
    l[0] = 0;
    for (uint64_t i = 0; i < m && i < 160 && o < 950; i++) {
        uint64_t c = ph_ptr(arr + i * 16), nd = c ? ph_node(c) : 0;
        float b[4];
        if (!nd || rd(ph.pid, nd + 0x50, b, 16) || !(b[2] > b[0]) || !(b[2] - b[0] < 1e6f) || !(b[3] - b[1] < 1e6f) || !(b[0] > -1e6f) || !(b[1] > -1e6f)) continue;
        o += snprintf(l + o, sizeof l - (size_t)o, " %d:%d,%d,%dx%d", (int)i, (int)(b[0] * .05f), (int)(b[1] * .05f), (int)((b[2] - b[0]) * .05f), (int)((b[3] - b[1]) * .05f));
    }
    logmsg("INFO", "phone: %s, %d parts:%s", what, (int)m, l);
}
static uint64_t ph_biggest(uint64_t root, uint64_t *arr) { /* the child with the most parts */
    uint64_t list = ph_ptr(root + 0xd8), n = 0, most = 0;
    *arr = 0;
    if (!list || rd(ph.pid, root + 0xe0, &n, 8) || n > 128) return 0;
    for (uint64_t i = 0; i < n; i++) {
        uint64_t c = ph_ptr(list + i * 16), vt = c ? ph_ptr(c) : 0, m = 0, a;
        if (vt < ph.base || vt > ph.base + 0x0e7c8000u || !(a = ph_ptr(c + 0xd8)) || rd(ph.pid, c + 0xe0, &m, 8) || m > 1024 || m <= most) continue;
        most = m; *arr = a;
    }
    return most;
}
static int ph_guess(uint64_t desc, const char *name, unsigned long now) { /* 1 = it is the phone: its number is kept */
    const char *a = strchr(name, ','), *z = a ? strchr(a + 1, ',') : NULL;
    uint64_t root;
    if (!z || z - a < 4 || z - a > 12 || strstr(name, ",824569,") || strstr(name, ",314637,") || strstr(name, ",777088,")) return 0; /* the HUD, the map, the menu */
    if (!(root = ph_root(desc)) || !ph_home_in(root, now)) return 0;
    snprintf(ph_size, sizeof ph_size, "%.*s", (int)(z - a) + 1, a);
    logmsg("OK", "phone: found by its icons: \"%s\"", name);
    return 1;
}
static int ph_find(uint64_t *obj, uint64_t *movie, int *paused, unsigned long now) { /* -1 = not all of the list could be read */
    static struct { uint64_t entry, obj, desc; int kind, told; unsigned long at, since; char name[96]; } seen[64]; /* the names are read every other second only */
    static uint32_t pid;
    static unsigned long guess;
    uint64_t list = ph_ptr(ph.base + PH_MOVIES), at[64], entries;
    uint32_t n = 0;
    *obj = *movie = 0; *paused = 0;
    if (pid != ph.pid) { memset(seen, 0, sizeof seen); pid = ph.pid; ph_told = 0; guess = 0; }
    if (!list || rd(ph.pid, list + 0x1c, &n, 4)) return -1;
    if (!n) return 0;
    if (n > 64) n = 64;
    if (!(entries = ph_ptr(list + 0x20)) || rd(ph.pid, entries, at, n * 8)) return -1;
    for (uint32_t i = 0; i < n; i++) {
        uint64_t o = at[i] < 0x100000 ? 0 : ph_ptr(at[i] + 0x1348), d, name;
        char s[96];
        if (!o || !(d = ph_ptr(o + 0xc0))) { seen[i].entry = 0; continue; }
        if (seen[i].entry != at[i] || seen[i].obj != o || seen[i].desc != d || seen[i].kind || now - seen[i].at >= 2000ul + i * 16ul) { /* a holder may get another movie */
            if (seen[i].obj != o || seen[i].desc != d) { seen[i].since = now; seen[i].told = 0; }
            seen[i].entry = at[i]; seen[i].obj = o; seen[i].desc = d; seen[i].at = now; seen[i].kind = 0;
            memset(s, 0, sizeof s);
            if (!(d = ph_ptr(d + 0x48)) || !(name = ph_ptr(d + 0x68)) || rd(ph.pid, name, s, sizeof s - 1)) { seen[i].entry = 0; continue; }
            memcpy(seen[i].name, s, sizeof s);
            seen[i].kind = strstr(s, ",1379793,") || (ph_size[0] && strstr(s, ph_size)) ? 1 : strstr(s, ",777088,") && strstr(s, "(1063842)") ? 2 : 0;
        }
        if (seen[i].kind == 2) *paused = 1;
        if (seen[i].kind == 1 && !*obj && (d = ph_ptr(o + 0xc0)) && (*movie = ph_ptr(d + 0x18))) *obj = o;
    }
    if (*obj || (guess && now - guess < 300ul)) return 0;
    guess = now;
    for (uint32_t i = 0; i < n; i++) {
        uint64_t root, arr, m;
        if (!seen[i].entry || seen[i].entry != at[i] || seen[i].kind) continue;
        if (ph_guess(seen[i].desc, seen[i].name, now)) { seen[i].kind = 1; if ((*movie = ph_ptr(seen[i].desc + 0x18))) *obj = seen[i].obj; return 0; }
        if (seen[i].told || now - seen[i].since < 1500ul || ph_told >= 40) continue; /* each once, when it has been there a while */
        seen[i].told = 1; ph_told++;
        root = ph_root(seen[i].desc); arr = 0;
        m = root ? ph_biggest(root, &arr) : 0;
        if (m >= 24 && arr) ph_parts(seen[i].name, arr, m); else logmsg("INFO", "phone: another movie: \"%s\", root %s, %d parts", seen[i].name, root ? "read" : "not read", (int)m);
    }
    return 0;
}

/* ---- the home screen: which icon has the focus and where News is. 1 = it is there ---- */
static int ph_look(uint64_t arr, int n, unsigned long now) {
    uint64_t e[PH_MOST * 2], d;
    float b[PH_MOST][4], best = 0.f, second = 0.f;
    int ok[PH_MOST] = { 0 }, icons = 0, sel = -1;
    n -= PH_ICONS;
    if (n <= PH_NEWS || n > PH_MOST || rd(ph.pid, arr + PH_ICONS * 16, e, (uint32_t)n * 16)) return 0;
    for (int i = 0; i < n; i++) ok[i] = e[i * 2] >= 0x100000 && (d = ph_node(e[i * 2])) && !rd(ph.pid, d + 0x50, b[i], 16);
    while (n > PH_NEWS + 1 && ok[n - 1] && b[n - 1][0] == 0.f && b[n - 1][1] == 0.f && b[n - 1][2] == 0.f && b[n - 1][3] == 0.f) n--; /* the map leaves an empty one behind */
    for (int i = 0; i < n; i++) {
        float w = (b[i][2] - b[i][0]) * .05f, h = (b[i][3] - b[i][1]) * .05f;
        if (!ok[i]) continue;
        if (i == n - 1 && (w >= 200.f || h >= 200.f)) return 0; /* an app over the whole screen */
        if (!(w > 100.f && w < 200.f && h > 100.f && h < 200.f)) { ok[i] = 0; continue; }
        icons++;
        if (w > 144.3f && w < 170.f && h > 144.3f && h < 170.f) { /* the focused one grows */
            if (w > best) { second = best; best = w; sel = i; } else if (w > second) second = w;
        }
    }
    if (!ok[0] || !ok[PH_NEWS] || !ok[n - 1] || icons < PH_NEWS) return 0;
    if (ph.apps != n) logmsg("OK", "phone: %d icons on its home screen, ours is number %d", n, PH_NEWS + 1);
    ph.apps = n; ph.sel = best > second + .25f ? sel : -1; ph.home = now;
    for (int k = 0; k < 4; k++) ph.box[k] = b[PH_NEWS][k] * ((k & 1 ? PH_SY : PH_SX) / 20.f);
    return 1;
}
/* Another mod has parts of its own on the home screen (FruitBasket: a card, a name, a second page of 16 tiles), so nothing is where it
 * is counted from. Then the icons are looked for by their shape: a run of squares in rows of four. The game makes its own last, so the
 * last run is its; when that one is hidden and another is not, the second page is up and News is not there. Not seen on a console. */
enum { PH_WIDE = 320, PH_OTHER = 0x032643f0 }; /* PH_OTHER: where FruitBasket's jump stands when it is in */
static uint64_t ph_label;
static int ph_search(uint64_t arr, int n, unsigned long now) {
    static uint64_t e[PH_WIDE * 2], nd[PH_WIDE];
    static float b[PH_WIDE][4];
    static int told, runs_told;
    int at = -1, many = 0, runs = 0, seen = 0, lit = 0, sel = -1;
    float best = 0.f, second = 0.f;
    if (!ph.other && (!ph.other_at || now - ph.other_at >= 2000ul)) {
        uint8_t c = 0;
        ph.other_at = now;
        ph.other = !rd(ph.pid, ph.base + PH_OTHER, &c, 1) && c == 0xe9;
        if (ph.other) logmsg("INFO", "phone: FruitBasket is in the phone too");
    }
    if (!ph.other || now < ph.search_at) return 0;
    ph.search_at = now + 200ul; /* nothing found: not at every look, it is a lot to read */
    if (n > PH_WIDE) n = PH_WIDE;
    for (int i = 0; i < n; i += 64) if (rd(ph.pid, arr + (uint64_t)i * 16, e + i * 2, (uint32_t)(n - i < 64 ? n - i : 64) * 16)) return 0;
    for (int i = 0; i < n; i++) {
        nd[i] = e[i * 2] < 0x100000 ? 0 : ph_node(e[i * 2]);
        if (!nd[i] || rd(ph.pid, nd[i] + 0x50, b[i], 16)) { nd[i] = 0; memset(b[i], 0, sizeof b[i]); }
        for (int k = 0; k < 4; k++) b[i][k] *= .05f;
    }
#define PH_CX(i) ((b[i][0] + b[i][2]) * .5f)
#define PH_CY(i) ((b[i][1] + b[i][3]) * .5f)
#define PH_NEAR(x, y) ((x) - (y) < 16.f && (y) - (x) < 16.f)
#define PH_TILE(i) (nd[i] && b[i][2] - b[i][0] > 100.f && b[i][2] - b[i][0] < 200.f && PH_NEAR(b[i][2] - b[i][0], b[i][3] - b[i][1]))
    for (int i = 0; i < n;) {
        int k = 0;
        while (i + k < n && PH_TILE(i + k) && (!k || (k & 3 ? PH_NEAR(PH_CY(i + k), PH_CY(i + k - 1)) && PH_CX(i + k) > PH_CX(i + k - 1) + 100.f
                                                            : PH_NEAR(PH_CX(i + k), PH_CX(i + k - 4)) && PH_CY(i + k) > PH_CY(i + k - 4) + 100.f))) k++;
        if (k > PH_NEWS) {
            uint32_t f = 0;
            rd(ph.pid, nd[i + PH_NEWS] + 0x40, &f, 4);
            lit = f >> 16 & 1; seen |= lit; at = i; many = k; runs++;
        }
        i += k ? k : 1;
    }
    if (at >= 0) for (int i = at + many; i < n; i++) if (b[i][2] - b[i][0] >= 800.f && b[i][3] - b[i][1] >= 1200.f) return 0; /* an app over the whole screen */
    if ((at < 0 && told < 3 && now - ph.told_at > 3000ul) || (at >= 0 && runs_told < 3 && ph.apps != many)) { /* for the log: what is there */
        char l[900]; int o = 0;
        if (at < 0) told++; else runs_told++;
        ph.told_at = now;
        for (int i = 0; i < n && o < 860; i++) if (nd[i] && b[i][2] > b[i][0]) o += snprintf(l + o, sizeof l - (size_t)o, " %d:%d,%d,%dx%d", i, (int)b[i][0], (int)b[i][1], (int)(b[i][2] - b[i][0]), (int)(b[i][3] - b[i][1]));
        l[o] = 0;
        logmsg("INFO", "phone: another home screen: %d parts, %d rows of icons, the last at %d with %d:%s", n, runs, at, many, l);
    }
    if (at < 0 || (seen && !lit)) return 0;
    for (int i = 0; i < many; i++) {
        float w = b[at + i][2] - b[at + i][0];
        if (w > 144.3f && w < 170.f) { if (w > best) { second = best; best = w; sel = i; } else if (w > second) second = w; }
    }
    if (ph.apps != many) logmsg("OK", "phone: %d icons on its home screen beside another mod's, ours is number %d", many, PH_NEWS + 1);
    ph.apps = many; ph.sel = best > second + .25f ? sel : -1; ph.home = now;
    for (int k = 0; k < 4; k++) ph.box[k] = b[at + PH_NEWS][k] * (k & 1 ? PH_SY : PH_SX);
    ph.search_at = 0;
    ph_label = 0;
    for (int i = 0; i < n && !ph_label; i++) /* the game's word: the first flat thing where ours is written */
        if (nd[i] && b[i][2] - b[i][0] > 10.f && b[i][2] - b[i][0] < 500.f && b[i][3] - b[i][1] > 10.f && b[i][3] - b[i][1] < 100.f && PH_CX(i) > 380.f && PH_CX(i) < 484.f && PH_CY(i) > 1290.f && PH_CY(i) < 1370.f) ph_label = nd[i];
    return 1;
}
/* ph_label: the game's own word under the icons: "News" */
static int ph_home(unsigned long now) {
    struct ph_val root;
    uint64_t d;
    return rd(ph.pid, ph_val(PV_ROOT), &root, sizeof root) || !root.type || !(d = ph_ptr(root.v + 0x88)) ? 0 : ph_home_in(d, now);
}
static int ph_home_in(uint64_t d, unsigned long now) {
    uint64_t arr, n, e[128], m;
    if (!(arr = ph_ptr(d + 0xd8)) || rd(ph.pid, d + 0xe0, &n, 8) || !n || n > 128) return 0;
    if (n > 64) n = 64;
    if (rd(ph.pid, arr, e, (uint32_t)n * 16)) return 0;
    for (uint64_t i = 0; i < n; i++) {
        uint64_t c = e[i * 2], vt = c < 0x100000 ? 0 : ph_ptr(c);
        if (vt < ph.base || vt > ph.base + 0x0e7c8000u || !(arr = ph_ptr(c + 0xd8)) || rd(ph.pid, c + 0xe0, &m, 8) || m < 24 || m > 1024) continue;
        if (m > 64 || !ph_look(arr, (int)m, now)) { if (ph_search(arr, (int)m, now)) return 1; continue; }
        ph_label = rd(ph.pid, arr + 14 * 16, &d, 8) || d < 0x100000 ? 0 : ph_node(d);
        return 1;
    }
    return 0;
}
static void ph_word(int hide) { /* ours stands there instead */
    uint32_t f = 0, g;
    if (!ph_label || rd(ph.pid, ph_label + 0x40, &f, 4)) return;
    g = hide ? f & ~0x10000u : f | 0x10000u;
    if (g != f) wr(ph.pid, ph_label + 0x40, &g, 4);
    ph.label = hide;
}

/* ---- what is shown ---- */
static void ph_box(float x, float y, float w, float h, uint32_t color, float alpha) {
    struct ph_slot *s = &ph.want[ph.nwant++];
    memset(s, 0, sizeof *s);
    s->num[0] = x; s->num[1] = y; s->num[2] = w; s->num[3] = h; s->num[4] = alpha; s->num[5] = (float)color; s->num[6] = 1.f;
    s->on = s->bg = 1;
}
static void ph_text(float x, float y, float w, float h, const char *align, int size, const char *color, const char *t) {
    char c[96];
    size_t k = 0;
    for (; *t && k < sizeof c - 6; t++) {
        if (*t == '<') k += (size_t)snprintf(c + k, sizeof c - k, "&lt;");
        else if (*t == '>') k += (size_t)snprintf(c + k, sizeof c - k, "&gt;");
        else c[k++] = *t == '&' ? '+' : *t;
    }
    c[k] = 0;
    ph_box(x, y, w, h, 0, 1.f);
    struct ph_slot *s = &ph.want[ph.nwant - 1];
    s->bg = 0; s->embed = 1;
    snprintf(s->html, sizeof s->html, "<p align=\"%s\"><font face=\"$font30\" size=\"%d\" color=\"#%s\">%s</font></p>", align, size, color, c);
}
enum { PR_WAY, PR_TYPE, PR_AROUND, PR_RACE, PR_FLEE, PR_ARMOUR, PR_GIVE, PR_FAIR, PR_STOP, PR_N };
static const char *const PR_NAME[PR_N] = { "Drive to Waypoint", "Driving Type", "Drive Around", "Drive the Race", "Flee the Cops", "Armour", "Traffic Yields", "Fair Races", "Stop" };
static const struct { uint8_t t; const char *name; } PR_T[] = { { AD_RACING, "2.0" }, { AD_PARTNER, "Jason" } };
#define PR_TN ((int)(sizeof PR_T / sizeof PR_T[0]))
static int pr_type(void) { uint32_t t = g_ad_type; for (int i = 0; i < PR_TN; i++) if (PR_T[i].t == t) return i; return 0; }
static int pr_value(int r, char *s, size_t n) { /* 1 = on: its box is green */
    static const char *const way[3] = { "Off", "Auto", "Always" };
    int m = ad.mode, on = 0;
    switch (r) {
    case PR_WAY: on = m == AD_WAY; break;
    case PR_TYPE: snprintf(s, n, "%s", PR_T[pr_type()].name); return 0;
    case PR_AROUND: on = m == AD_AROUND; break;
    case PR_RACE: on = m == AD_RACE; break;
    case PR_FLEE: on = m == AD_FLEE; break;
    case PR_ARMOUR: snprintf(s, n, "%s", ph.armour ? "Remove" : "Fit"); return 0;
    case PR_GIVE: snprintf(s, n, "%s", way[g_way > 2 ? 1 : g_way]); return g_way != 0;
    case PR_FAIR: snprintf(s, n, "%s", g_fair ? "On" : "Off"); return g_fair != 0;
    }
    snprintf(s, n, "%s", on ? "On" : "Now");
    return on;
}
static void ph_back(uint32_t color) { struct ph_slot *s = &ph.want[ph.nwant - 1]; s->bg = 1; s->num[5] = (float)color; } /* a box behind the text */
static void ph_page(void) { /* as the source's: a head with a count, five rows, a bar beside them, what goes on, the buttons */
    static const char *const hint[PR_N] = { "X Start   O Back", "L/R Change   O Back", "X Start   O Back", "X Start   O Back", "X Start   O Back",
        "L/R Pick   X Do   O Back", "L/R Change   O Back", "L/R Change   O Back", "X Stop   O Back" };
    char v[64];
    int run = ad.mode != AD_OFF;
    if (ph.row < ph.top) ph.top = ph.row;
    if (ph.row >= ph.top + PH_ROWS) ph.top = ph.row - PH_ROWS + 1;
    ph.nwant = 0;
    ph_box(0, 0, 512, 1024, 0x0e0f13, .99f);
    ph_box(0, 0, 512, 162, 0x16171d, 1.f);
    ph_box(0, 162, 512, 2, 0x2c2e38, 1.f);
    ph_text(24, 68, 340, 64, "left", 42, "F5F5F7", "VIREE VI");
    ph_text(364, 66, 124, 84, "right", 26, "A1A5B0", "");
    snprintf(ph.want[ph.nwant - 1].html, PH_HTML, "<p align=\"right\"><font face=\"$font30\" size=\"26\" color=\"#A1A5B0\">%d / %d<br><font size=\"22\" color=\"#%s\">%s</font></font></p>",
             ph.row + 1, PR_N, run ? "34C759" : "8E919B", run ? "Driving" : "Ready");
    for (int i = 0; i < PH_ROWS; i++) {
        int r = ph.top + i, sel = r == ph.row, on = pr_value(r, v, sizeof v);
        size_t len = strlen(v);
        float y = 180.f + (float)i * 122.f;
        ph_box(20, y, 456, 114, sel ? 0xeceef2 : 0x17181f, 1.f);
        size_t nl = strlen(PR_NAME[r]);
        int size = nl >= 18 ? 27 : nl >= 16 ? 29 : nl >= 14 ? 32 : 34;
        ph_text(38, y + 33 + (float)(34 - size) * .55f, 294, 54, "left", size, sel ? "111216" : "E5E7EB", PR_NAME[r]);
        ph_text(346, y + 26, 114, 62, "center", len >= 8 ? 22 : len >= 6 ? 26 : 30, on ? "FFFFFF" : sel ? "111216" : "A1A5B0", v);
        ph_back(on ? 0x157443 : sel ? 0xc8ccd6 : 0x2c2e38);
    }
    ph_box(484, 180, 6, 602, 0x262830, 1.f);
    ph_box(484, 180.f + 602.f * (float)ph.top / PR_N, 6, 602.f * PH_ROWS / PR_N, 0xa1a5b0, 1.f);
    ph_box(0, 798, 512, 2, 0x2c2e38, 1.f);
    if (ph.row == PR_ARMOUR) snprintf(v, sizeof v, "Armour: %.48s", !g_va_say[0] ? "-" : !strncmp(g_va_say, "on ", 3) ? "on" : !strcmp(g_va_say, "off") ? "off" : g_va_say);
    else snprintf(v, sizeof v, "%.56s", g_ad_say[0] ? g_ad_say : "Auto Drive: off");
    size_t len = strlen(v);
    ph_text(20, 816, 472, 68, "center", len >= 46 ? 18 : len >= 36 ? 20 : len >= 30 ? 23 : 26, run ? "34C759" : "8E919B", v);
    ph_back(0x16171d);
    ph_text(20, 896, 472, 62, "center", 26, "A1A5B0", hint[ph.row]);
    ph_back(0x16171d);
}
static void ph_shape(int sel) { /* our icon over the one of News: a disc with VI in it */
    static const float P[4][8] = { { 2.f, 5.f, 5.6f, 5.f, 10.6f, 19.f, 7.4f, 19.f }, { 11.6f, 5.f, 15.2f, 5.f, 10.6f, 19.f, 7.4f, 19.f },
                                   { 17.6f, 5.f, 21.f, 5.f, 21.f, 19.f, 17.6f, 19.f } };
    float x = ph.box[0], y = ph.box[1], w = ph.box[2] - x, h = ph.box[3] - y, p[2];
    #define DISC(by, color) do { ph_do(PV_GFX, PS_FILL, (float[2]){ (float)(color), 1.f }, 2); \
        ph_do(PV_GFX, PS_ELLIPSE, (float[4]){ x + (by), y + (by) * 1.125f, w - 2.f * (by), h - 2.25f * (by) }, 4); ph_do(PV_GFX, PS_END, NULL, 0); } while (0)
    uint32_t out = ad.mode != AD_OFF ? 0x1f7a38 : 0xc2225c, in = ad.mode != AD_OFF ? 0x2fb350 : 0xe83677; /* green while it drives */
    if (sel) { DISC(-1.5f, 0xf5f5f7); DISC(2.5f, out); DISC(6.5f, in); }
    else { DISC(-.5f, out); DISC(4.f, in); }
    #undef DISC
    for (int k = 0; k < 3; k++) {
        ph_do(PV_GFX, PS_FILL, (float[2]){ (float)0xffffff, 1.f }, 2);
        for (int q = 0; q <= 4; q++) {
            p[0] = x + w * (.24f + .52f * P[k][(q & 3) * 2] / 23.f); p[1] = y + h * (.24f + .52f * P[k][(q & 3) * 2 + 1] / 24.f);
            ph_do(PV_GFX, q ? PS_LINE : PS_MOVE, p, 2);
        }
        ph_do(PV_GFX, PS_END, NULL, 0);
    }
}
static int ph_moved(void) { for (int k = 0; k < 4; k++) { float d = ph.box[k] - ph.shape_box[k]; if (d > .5f || d < -.5f) return 1; } return 0; }
/* what differs from what is there, as much as goes into one list */
static void ph_draw(int home, unsigned long now) {
    int sel = home && ph.focus && now - ph.focus < PH_GRACE;
    ph.nwant = 0;
    if (ph.open) ph_page();
    else if (sel) { ph_text(155, 864, 202, 46, "center", 30, "FFFFFF", "VIREE VI"); }
    for (int i = ph.nwant; i < PH_NSLOTS; i++) memset(&ph.want[i], 0, sizeof ph.want[i]);
    ph_begin();
    int shape = home && !ph.open;
    if (shape ? !ph.shape || now - ph.shape_at >= 250ul || sel != ph.shape_sel || ph_moved() : ph.shape) {
        ph_do(PV_GFX, PS_CLEAR, NULL, 0);
        if (shape) { ph_shape(sel); ph_set(PV_SHAPE, PS_VISIBLE, ph_is(2, 1)); ph_child(PV_SHAPE); } /* on top again */
        ph.shape = shape; ph.shape_at = now; ph.shape_sel = sel; memcpy(ph.shape_box, ph.box, sizeof ph.box);
    }
    for (int i = 0; i < PH_NSLOTS; i++) {
        struct ph_slot *w = &ph.want[i];
        int f = PV_FIELD + i;
        if (!memcmp(w, &ph.have[i], sizeof *w)) continue;
        if (ph.nop + 17 > PH_NOPS || ph.narg + 12 > PH_NARGS) break; /* the rest in the next one */
        if (!w->on) { if (ph.made[i]) ph_set(f, PS_VISIBLE, ph_is(2, 0)); ph.have[i] = *w; continue; }
        if (!ph.made[i]) {
            ph_new(f, PS_TEXT); ph_child(f);
            for (int k = PS_MULTI; k <= PS_TAB; k++) ph_set(f, k, ph_is(2, k == PS_MULTI));
            ph.made[i] = 1;
        }
        for (int k = 0; k < 7; k++) if (!ph.have[i].on || ph.have[i].num[k] != w->num[k]) ph_set(f, PS_X + k, ph_num((double)w->num[k]));
        ph_set(f, PS_VISIBLE, ph_is(2, 1)); ph_set(f, PS_BG, ph_is(2, w->bg)); ph_set(f, PS_EMBED, ph_is(2, w->embed));
        uint64_t t = ph.b + PH_TXT + (uint64_t)i * PH_HTML;
        if (ph_wr(t, w->html, (uint32_t)strlen(w->html) + 1)) break;
        ph_set(f, PS_HTML, ph_is(6, t));
        ph.have[i] = *w;
    }
    ph_send(now);
}

/* ---- buttons ---- */
static void ph_block(uint32_t m) { if (m != ph.block) { wr(ph.pid, ph.base + SC_PADBLK, &m, 4); ph.block = m; } }
static uint32_t ph_keys(unsigned long now) { /* the ones pressed since the last look */
    uint16_t v = 0, w;
    uint32_t was = ph.held, up;
    if (rd(ph.pid, ph.base + SC_CTL + 2, &v, 2)) return 0;
    w = v & ~PB_ALL;
    if (w != v) wr(ph.pid, ph.base + SC_CTL + 2, &w, 2);
    ph.held = 0;
    for (int i = 0; i < 16; i++) {
        up = 1u << i;
        if (!(up & PB_ALL)) continue;
        if (v & up) ph.seen[i] = now;
        if (ph.seen[i] && now - ph.seen[i] < PH_UP) ph.held |= up;
    }
    ph.wait &= ph.held;
    was = ph.held & ~was;
    if (was) { ph.since = now; ph.again = now + 350ul; }
    else if ((ph.held & (PB_UP | PB_DOWN)) && now >= ph.again && ph.held == (ph.held & (PB_UP | PB_DOWN))) { ph.again = now + 150ul; return ph.held; }
    return was & ~ph.wait;
}
static void pr_keep(const char *key, uint32_t v) { char s[4]; snprintf(s, sizeof s, "%u", v); cfg_set(key, s); }
static void pr_typed(void) { /* the type that was chosen counts */
    if (!ph.type_at) return;
    ph.type_at = 0;
    cfg_set("autodrive_type", ad_key(g_ad_type));
    if (ad.mode != AD_OFF && !g_ad_ask) g_ad_ask = 4;
}
static void ph_press(uint32_t k, unsigned long now) {
    int d = k & PB_RIGHT ? 1 : k & PB_LEFT ? -1 : 0;
    if (k & PB_UP) ph.row = (ph.row + PR_N - 1) % PR_N;
    else if (k & PB_DOWN) ph.row = (ph.row + 1) % PR_N;
    if (k & (PB_UP | PB_DOWN)) { pr_typed(); return; }
    if (!d && !(k & PB_CROSS)) return;
    switch (ph.row) {
    case PR_TYPE: g_ad_type = PR_T[(pr_type() + (d < 0 ? PR_TN - 1 : 1)) % PR_TN].t; ph.type_at = now; return;
    case PR_GIVE: g_way = (g_way + (d < 0 ? 2u : 1u)) % 3u; pr_keep("give_way", g_way); return;
    case PR_FAIR: g_fair = !g_fair; pr_keep("fair_races", g_fair); return;
    case PR_ARMOUR: if (d) ph.armour = !ph.armour; else g_va_ask = ph.armour ? 2 : 1; break;
    case PR_WAY: if (!d) g_ad_ask = 1; break;
    case PR_AROUND: if (!d) g_ad_ask = 2; break;
    case PR_RACE: if (!d) g_ad_ask = 8; break;
    case PR_FLEE: if (!d) g_ad_ask = 7; break;
    case PR_STOP: if (!d) g_ad_ask = 3; break;
    }
    if (!d) logmsg("INFO", "phone: %s", PR_NAME[ph.row]);
}

/* ---- one look; the thread's. Says how long until the next one, ms ---- */
static void ph_closed(void) {
    uint64_t none = 0;
    wr(ph.pid, ph.b, &none, 8); /* first of all: nothing is drawn any more */
    ph_u32(0x10, 0);
    ph_block(0);
    pr_typed();
    ph.obj = ph.movie = 0; ph.bound = ph.open = ph.busy = ph.apps = 0; ph.focus = ph.home = 0; ph.sel = -1; ph_label = 0; ph.held = 0; ph.wait = PB_ALL;
}
static int ph_step(unsigned long now) {
    uint64_t obj, movie;
    int paused, c, home;
    if (!ph.obj || (long)(now - ph.find_at) >= 0) {
        ph.find_at = now + 100ul;
        c = ph_find(&obj, &movie, &paused, now);
        if (!obj && ph.obj && (c < 0 || !ph.gone++)) return 5; /* once more */
        if (c >= 0 || obj) ph.gone = 0;
        ph.paused = paused;
        if (obj != ph.obj || movie != ph.movie) {
            if (ph.obj) ph_closed();
            if (obj) {
                usleep(20000); /* a list for the one before is over by then */
                ph.obj = obj; ph.movie = movie; ph.since_open = now;
                ph_vals();
                if (ph_u32(0x10, 0) || wr(ph.pid, ph.b + 8, &movie, 8) || wr(ph.pid, ph.b, &obj, 8)) { ph.obj = 0; return 100; }
                ph_keys(now);
                if (ph.opens++ < 20) logmsg("INFO", "phone: open");
            }
        }
    }
    if (!ph.obj) { ph_block(0); return 100; }
    if (!ph.bound) {
        ph_begin();
        ph_put(PH_F_FIND, ph.b + PH_CELL, ph_str(PS_ROOT), 0, 0, 0);
        ph_new(PV_SHAPE, PS_SHAPE); ph_child(PV_SHAPE);
        ph_put(PH_F_GET, PH_OF(PV_SHAPE), ph_str(PS_GFX), ph_val(PV_GFX), 0, 0);
        ph_send(now);
        ph.bound = ph.busy;
        return 20;
    }
    c = ph_wait();
    if (!c && ph.bound == 1) { /* what the first list made */
        struct ph_val v[3];
        if (rd(ph.pid, ph_val(0), v, sizeof v)) return 100;
        ph.bound = 2;
        if (ph.opens <= 5) logmsg(v[0].v && v[1].v && v[2].v ? "OK" : "WARN", "phone: its movie: root 0x%x, shape 0x%x, graphics 0x%x", v[0].type, v[1].type, v[2].type);
    }
    if (c && now - ph.busy_at > 3000ul && ph.told != ph.busy_at) { ph.told = ph.busy_at; if (ph.opens < 20) logmsg("WARN", "phone: the game has not drawn for 3 s"); }
    home = ph_home(now);
    if (!home && !ph.home && !ph.paused && (long)(now - ph.since_open) > 3000l && ph.shown < 3) { /* up, and no home screen that is known: for the log */
        struct ph_val v;
        uint64_t d, arr = 0, m = 0;
        ph.shown++; ph.since_open = now + 5000ul;
        if (!rd(ph.pid, ph_val(PV_ROOT), &v, sizeof v) && v.type && (d = ph_ptr(v.v + 0x88))) m = ph_biggest(d, &arr);
        ph_parts("it is up, its icons are not found", arr, m);
    }
    uint32_t k = ph_keys(now), m = ph.wait & (PB_CIRCLE | PB_CROSS);
    if (ph.paused) { ph_block(0); ph.wait = PB_ALL; return 40; } /* the map or the menu is over it: the buttons are the game's */
    if (!home && now - ph.home >= PH_GRACE && !ph.open) ph.focus = 0;
    if (home && !ph.open) {
        if (ph.sel == PH_NEWS) ph.focus = now;
        else if (ph.sel >= 0) ph.focus = 0;
    }
    if (ph.open) {
        if (k & PB_CIRCLE) { ph.open = 0; ph.wait |= PB_CIRCLE; pr_typed(); }
        else if (k) ph_press(k, now);
        if (ph.type_at && now - ph.type_at >= 700ul) pr_typed();
    } else if (ph.focus && now - ph.focus < PH_GRACE && (k & PB_CROSS)) {
        ph.open = 1; ph.row = ph.top = 0; ph.wait |= PB_CROSS;
        if (ph.opens < 20) logmsg("OK", "phone: the menu is open");
    }
    m |= ph.wait & (PB_CIRCLE | PB_CROSS);
    ph_block(ph.open ? PB_ALL | 0x8000 : m | (ph.focus ? PB_CROSS : 0)); /* square too, as there */
    if (home) { int hide = !ph.open && ph.focus; if (hide || ph.label) ph_word(hide); }
    if (!c) ph_draw(home || (ph.home && now - ph.home < PH_GRACE), now);
    return 25;
}
static void *ph_thread(void *x) {
    (void)x;
    while (!ph.stop) usleep((unsigned)ph_step(elapsed_ms()) * 1000u);
    return NULL;
}

/* ---- in and out; the main loop's ---- */
static int ph_holds(void) { return ph.in > 0 && ph.pid == sc.pid; } /* the controller's way in stays */
static int ph_open(void) { return ph_holds() && ph.obj; }
static int ph_place(void) { /* is it the function that it was made for: the slot of the table, and what each begins with */
    static const uint8_t look[12] = { 0x4c, 0x8b, 0xb7, 0xc0, 0, 0, 0, 0x4d, 0x85, 0xf6, 0x74, 0 };
    static const uint32_t f[5] = { PH_F_FIND, PH_F_NEW, PH_F_SET, PH_F_GET, PH_F_DO };
    uint8_t b[12], n[5] = { 0 };
    int bad = rd(ph.pid, ph.base + PH_ROUTINE + 0x23, b, 11) || memcmp(b, look, 11);
    for (int i = 0; i < 5; i++) if (rd(ph.pid, ph.base + f[i], &n[i], 1) || (n[i] != 0x55 && n[i] != 0x41 && n[i] != 0x48 && n[i] != 0x53)) bad = 1;
    if (bad) logmsg("WARN", "phone: the game's drawing functions are not where they were (%02x %02x %02x %02x %02x): no menu there", n[0], n[1], n[2], n[3], n[4]);
    return bad ? -1 : 0;
}
static void ph_out(void);
static int ph_in(uint32_t pid, uint64_t base, unsigned long now) { /* 1 = in, 0 = again later, -1 = not in this game */
    uint8_t code[sizeof PH_CODE], cur[sizeof PH_CODE], none[sizeof PH_CODE] = { 0 };
    uint64_t slot = 0, b = 0, mal = 0, r[2] = { 0, 0 }, own = base + PH_CAVE;
    uint32_t magic = 0;
    pthread_attr_t at;
    if (sc_open(pid, base)) return sc.in < 0 ? -1 : 0;
    if (sc_call(SC_ME, (uint64_t[10]){ 0 }, r) || !r[0]) return 0; /* paused, or loading */
    memset(&ph, 0, sizeof ph);
    ph.pid = pid; ph.base = base; ph.next = now; ph.sel = -1;
    if (ph_place() || rd(pid, base + PH_SLOT, &slot, 8) || rd(pid, own, cur, sizeof cur)) return -1;
    memcpy(code, PH_CODE, sizeof code);
    memcpy(&b, cur + PH_BLOCK, 8); memcpy(code + PH_BLOCK, &b, 8);
    int ours = !memcmp(cur, code, sizeof code);
    if (!ours && !all_byte(cur, sizeof cur, 0) && !all_byte(cur, sizeof cur, 0xcc)) { logmsg("WARN", "phone: the place for its code is used by another mod: no menu there"); return -1; }
    if (!ours || rd(pid, b + PH_HEAD, &magic, 4) || magic != PH_MAGIC) {
        if (slot == own) return -1;
        if (xp_malloc_of(pid, &mal) || !mal) { logmsg("WARN", "phone: the game's malloc was not found"); return -1; }
        if (wr(pid, own, none, sizeof none) || wr(pid, own, EY_MEMORY_CODE, sizeof EY_MEMORY_CODE)) return -1;
        int bad = sc_call(PH_CAVE, (uint64_t[10]){ mal, PH_SIZE }, r);
        if (bad && sc_state() == 2) { logmsg("WARN", "phone: the game does not come back with its memory"); return -1; } /* it may still run there */
        wr(pid, own, none, sizeof none);
        if (bad) return 0;
        b = r[0];
        if (b < 0x10000 || b & 7 || b >> 47) { logmsg("WARN", "phone: the game gave no memory"); return -1; }
    }
    ph.b = b;
    uint64_t head[8] = { 0 };
    magic = PH_MAGIC;
    if (slot == own) rd(pid, b + 0x18, &slot, 8); /* an ELF before this one left it in */
    if (slot != base + PH_ROUTINE) logmsg("INFO", "phone: another mod draws too: it stays behind ours");
    head[3] = slot;
    memcpy(code + PH_BLOCK, &b, 8);
    if (!slot || slot >> 47 || wr(pid, b, head, sizeof head) || ph_fill() || wr(pid, b + PH_HEAD, &magic, 4) || wr(pid, own, code, sizeof code) ||
        rd(pid, own, cur, sizeof cur) || memcmp(cur, code, sizeof cur) || wr(pid, base + PH_SLOT, &own, 8)) { logmsg("WARN", "phone: could not be written"); return -1; }
    ph.was = slot; ph.wait = PB_ALL; ph.in = 1;
    int had = ad.pad;
    ad_pad(1); ad.pad = had;
    if (rd(pid, base + SC_PAD_SLOT, &slot, 8) || slot != base + SC_PADR) { ph_out(); return -1; }
    logmsg("OK", "phone: VIREE VI is in it, in the place of News");
#ifndef PH_BY_HAND
    notify_raw("VIREE VI | the menu in the phone is ready");
#endif
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 1u << 18);
#ifndef PH_BY_HAND
    ph.runs = !pthread_create(&ph.th, &at, ph_thread, NULL);
#endif
    pthread_attr_destroy(&at);
    return 1;
}
static void ph_out(void) { /* what we drew away, the game's own way back */
    uint64_t cur = 0, own = ph.base + PH_CAVE;
    if (ph.in <= 0) return;
    if (ph.runs) { ph.stop = 1; pthread_join(ph.th, NULL); ph.runs = 0; }
    ph_block(0);
    if (ph.obj && ph.bound) {
        for (int i = 0; i < 10 && ph_wait(); i++) usleep(20000);
        if (!ph.busy) {
            if (ph.label) ph_word(0);
            ph_begin();
            for (int i = 0; i < PH_NSLOTS; i++) if (ph.made[i]) ph_put(PH_F_DO, PH_OF(PV_ROOT), 0, ph_str(PS_REMOVE), ph_val(PV_FIELD + i), 1);
            ph_put(PH_F_DO, PH_OF(PV_ROOT), 0, ph_str(PS_REMOVE), ph_val(PV_SHAPE), 1);
            ph_send(elapsed_ms());
            for (int i = 0; i < 20 && ph_wait(); i++) usleep(20000);
        }
    }
    ph_closed();
    if (!rd(ph.pid, ph.base + PH_SLOT, &cur, 8) && cur == own) wr(ph.pid, ph.base + PH_SLOT, &ph.was, 8); /* the code stays: a thread may be in it */
    ph.in = 0;
    if (!ad.pad) ad_pad(0);
    logmsg("OK", "phone: News is back");
}
static void ph_gone(void) { /* the game was closed */
    if (ph.runs) { ph.stop = 1; pthread_join(ph.th, NULL); }
    memset(&ph, 0, sizeof ph);
}
static void ph_tick(uint32_t pid, uint64_t base, unsigned long now) {
    if (ph.pid != pid) {
        ph_gone();
        ph.pid = pid; ph.next = now + 35000ul;
    }
    if (ph.in > 0 && !g_phone) { ph_out(); ph.next = now; return; }
    if (!g_phone || ph.in || (long)(now - ph.next) < 0) return;
    int r = ph_in(pid, base, now);
    ph.pid = pid; ph.in = r; ph.next = now + 5000ul;
}
static void ph_off(uint32_t pid) { if (ph.pid == pid) ph_out(); } /* this ELF ends */
