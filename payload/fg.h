/* fg.h -- running beside FGNG (FrameGen NextGeneration, ps5-fg-ng.elf, Swordpdf; after LPZ Framegen by HSgod and
 * Lilpez), sent as its own payload. This ELF has no frame generation of its own. When a
 * process ps5-fg-ng.elf runs, this ELF
 *  - hands the patches that are on to FGNG as an XML file (fg_hand): FGNG writes them while the game is stopped at its
 *    launch, before the game runs, so ours are in from the first moment,
 *  - keeps out of the game for 45 s after it appears (FGNG stops the game at its launch and writes its code then), and
 *    writes its own patches after that (a cave FGNG holds is skipped, never written over),
 *  - but goes in at once when FGNG says it leaves this start alone (g_fg_left_pid),
 *  - mirrors FGNG's log into ours.
 * Included by main.c after radio.h. */

#ifndef XP_FG_DIR
#define XP_FG_DIR "/data/ps5-fg-ng"
#endif
#define XP_FG_PROC "ps5-fg-ng.elf"

/* g_fg_on (main.c): its process runs (looked at while no game is attached) */

#ifdef HOST_TEST
static int xp_test_fgng_running;
static int fgng_running(void) { return xp_test_fgng_running; }
#else
static int fgng_running(void) { return ps5_proc_named(XP_FG_PROC); }
#endif

static void fg_look(void) {
    int on = fgng_running();
    if (on != g_fg_on)
        logmsg("INFO", on ? "FGNG (" XP_FG_PROC ") runs: our patches go in through it at the "
                            "game's start, the rest 45 s later"
                          : "FGNG not running");
    g_fg_on = on;
}

/* the console: 1 = PS5 Pro, 0 = base PS5, -1 = not known. The direct memory (FGNG's test: 12438 MiB on a base PS5,
 * 13654 MiB on a Pro) is the console's only while a game runs; else what FGNG kept (state/console.txt: pro / base) */
#ifdef HOST_TEST
static long long xp_test_direct_mem = 12438ll << 20; /* base PS5 unless a test says otherwise */
static long long xp_direct_mem(void) { return xp_test_direct_mem; }
#else
int64_t sceKernelGetDirectMemorySize(void);
static long long xp_direct_mem(void) { return (long long)sceKernelGetDirectMemorySize(); }
#endif
static int xp_is_pro(void) {
    long long b = xp_direct_mem();
    if (b >= (8ll << 30)) return b >= (13056ll << 20);
    char w[16] = "";
    FILE *f = fopen(XP_FG_DIR "/state/console.txt", "r");
    if (f) {
        if (!fgets(w, sizeof w, f)) w[0] = 0;
        fclose(f);
    }
    return !strncmp(w, "pro", 3) ? 1 : !strncmp(w, "base", 4) ? 0 : -1;
}

/* Our patches first: FGNG holds the game at its launch and then writes the XML files of its patches folder, each entry
 * all or none. An entry on a place FGNG needs itself is refused there; this ELF writes that one 45 s later. Two of us
 * writing at the launch took the console down (test3), so FGNG does the writing. Entries carry no AppVer: FGNG refuses
 * every one but its own version's, and checks the game's code itself. */
#ifndef XP_FG_XML_DIR
#define XP_FG_XML_DIR XP_FG_DIR "/patches"
#endif
#define XP_FG_XML XP_FG_XML_DIR "/viree_vi.xml"
#define XP_FG_XML_OLD XP_FG_XML_DIR "/gtavi_xml_patch.xml"
#define XP_FG_SET XP_FG_DIR "/settings.txt"

static int fg_other_xml(void) {
    DIR *d = opendir(XP_FG_XML_DIR);
    struct dirent *e;
    int n = 0;
    if (!d) return 0;
    while ((e = readdir(d))) {
        size_t l = strlen(e->d_name);
        if (l > 4 && !strcasecmp(e->d_name + l - 4, ".xml") && strcmp(e->d_name, "viree_vi.xml") && e->d_name[0] != '.') n++;
    }
    closedir(d);
    return n;
}

/* FGNG reads its patches folder only with xml_patches 1 or 2 (default 0). 0 -> 1, unless the folder has the player's own
 * XML files: those would come on too. 1 = on (already or now), 0 = left off, -1 = no settings file yet / not written */
static int fg_settings_xml(void) {
    static char text[32768], out[32900];
    FILE *f = fopen(XP_FG_SET, "r");
    if (!f) return -1;
    size_t n = fread(text, 1, sizeof text - 1, f), o = 0;
    fclose(f);
    if (n >= sizeof text - 1) return -1;
    text[n] = 0;
    int found = 0;
    for (char *l = text; *l;) {
        char *e = strchr(l, '\n');
        size_t len = e ? (size_t)(e - l) + 1 : strlen(l);
        const char *v = l + 11;
        if (!strncmp(l, "xml_patches", 11)) {
            while (*v == ' ') v++;
            if (*v == '=') {
                if (atoi(v + 1) >= 1) return 1;
                found = 1;
                memcpy(out + o, "xml_patches=1\n", 14);
                o += 14; l += len;
                continue;
            }
        }
        memcpy(out + o, l, len);
        o += len; l += len;
    }
    if (fg_other_xml()) return 0;
    if (!found) o += (size_t)snprintf(out + o, sizeof out - o, "%sxml_patches=1\n", o && out[o - 1] != '\n' ? "\n" : "");
    if (!(f = fopen(XP_FG_SET ".viree", "w"))) return -1;
    size_t w = fwrite(out, 1, o, f);
    if (fclose(f) != 0 || w != o || rename(XP_FG_SET ".viree", XP_FG_SET) != 0) { remove(XP_FG_SET ".viree"); return -1; }
    logmsg("INFO", "FGNG: xml_patches=1 set in " XP_FG_SET " (so it puts our patches in)");
    return 1;
}

/* v2.0.9 and v2.0.10 set FGNG's Frame Rates from 30 to 60 to 40 to 120 (mode=1); started like that the game closed 3 s
 * after FGNG's start on the newer update (user's logs 2026-12-26, 2 of 2). Put back once; a choice made after that is
 * the player's own. 1 = set back now, 0 = nothing to do, -1 = not written */
#ifndef XP_FG_MODE_DONE
#define XP_FG_MODE_DONE XP_DATA_DIR "/fgng_mode_back.done"
#endif
static int fg_mode_back(void) {
    static char text[32768], out[32900];
    if (access(XP_FG_MODE_DONE, F_OK) == 0) return 0;
    FILE *f = fopen(XP_FG_SET, "r");
    if (!f) return 0;
    size_t n = fread(text, 1, sizeof text - 1, f), o = 0;
    fclose(f);
    if (n >= sizeof text - 1) return -1;
    text[n] = 0;
    int back = 0;
    for (char *l = text; *l;) {
        char *e = strchr(l, '\n'), *v = l;
        size_t len = e ? (size_t)(e - l) + 1 : strlen(l), k;
        while (*v == ' ' || *v == '\t') v++;
        k = strcspn(v, " \t=\r\n");
        const char *q = v + k + strspn(v + k, " \t");
        if (*q == '=' && k == 4 && !strncmp(v, "mode", 4) && atoi(q + 1) == 1) {
            back = 1;
            memcpy(out + o, "mode=0\n", 7);
            o += 7;
        } else {
            memcpy(out + o, l, len);
            o += len;
        }
        l += len;
    }
    if (back) {
        if (!(f = fopen(XP_FG_SET ".viree", "w"))) return -1;
        size_t w = fwrite(out, 1, o, f);
        if (fclose(f) != 0 || w != o || rename(XP_FG_SET ".viree", XP_FG_SET) != 0) { remove(XP_FG_SET ".viree"); return -1; }
        logmsg("INFO", "FGNG set back from 40 to 120 to 30 to 60: the game closed at the start with it");
    }
    if ((f = fopen(XP_FG_MODE_DONE, "w"))) fclose(f);
    return back;
}

/* fgng_hidden (the user, 2026-12-30: no QR code of FGNG's everywhere, nor its name in the menu): its own two settings for that. web_qr = the card "Settings
 * on your phone", game_menu = its tabs in the game's Settings. Its web page (port 8111) stays, and so does what it does. Only this turned off again puts
 * them back. 1 = written, 0 = nothing to do, -1 = not written */
#ifndef XP_FG_HID
#define XP_FG_HID XP_DATA_DIR "/fgng_hidden.done"
#endif
static int fg_hide(void) {
    static const char *const key[2] = { "web_qr", "game_menu" };
    static char text[32768], out[32900];
    int want = !g_fg_hide, had = access(XP_FG_HID, F_OK) == 0, seen[2] = { 0, 0 }, change = 0;
    if (want && !had) return 0;
    FILE *f = fopen(XP_FG_SET, "r");
    if (!f) return -1;
    size_t n = fread(text, 1, sizeof text - 1, f), o = 0;
    fclose(f);
    if (n >= sizeof text - 1) return -1;
    text[n] = 0;
    for (char *l = text; *l;) {
        char *e = strchr(l, '\n'), *v = l;
        size_t len = e ? (size_t)(e - l) + 1 : strlen(l), k;
        int i;
        while (*v == ' ' || *v == '\t') v++;
        k = strcspn(v, " \t=\r\n");
        const char *q = v + k + strspn(v + k, " \t");
        for (i = 0; i < 2 && !(*q == '=' && k == strlen(key[i]) && !strncmp(v, key[i], k)); i++) {}
        if (i < 2) {
            seen[i] = 1;
            if (atoi(q + 1) != want) {
                if (o + 20 > sizeof out) return -1;
                change = 1;
                o += (size_t)snprintf(out + o, sizeof out - o, "%s=%d\n", key[i], want);
                l += len;
                continue;
            }
        }
        if (o + len + 40 > sizeof out) return -1;
        memcpy(out + o, l, len);
        o += len; l += len;
    }
    for (int i = 0; i < 2 && !want; i++) if (!seen[i]) { /* both are 1 when the file does not name them */
        change = 1;
        o += (size_t)snprintf(out + o, sizeof out - o, "%s%s=0\n", o && out[o - 1] != '\n' ? "\n" : "", key[i]);
    }
    if (change) {
        if (!(f = fopen(XP_FG_SET ".viree", "w"))) return -1;
        size_t w = fwrite(out, 1, o, f);
        if (fclose(f) != 0 || w != o || rename(XP_FG_SET ".viree", XP_FG_SET) != 0) { remove(XP_FG_SET ".viree"); return -1; }
        logmsg("INFO", want ? "FGNG: its tabs in the game's Settings and its QR code are back from the next start of the game" : "FGNG: its QR code and its tabs in the game's Settings are off (fgng_hidden=1); its settings: port 8111 of this PS5");
    }
    if (want) remove(XP_FG_HID);
    else if (!had && (f = fopen(XP_FG_HID, "w"))) fclose(f);
    return change;
}

static void fg_xml_line(FILE *f, uint32_t rva, const uint8_t *b, uint32_t len) {
    fprintf(f, "      <Line Type=\"bytes\" Address=\"0x%08x\" Value=\"", rva + 0x400000u);
    for (uint32_t k = 0; k < len; k++) fprintf(f, "%02x", b[k]);
    fprintf(f, "\"/>\n");
}

/* Written while no game runs, at start and after a config change. Returns the patches handed over, -1 = not written.
 * The patches of both of the game's updates go into the file, each named for the update it is made for: FGNG takes those of the build that it finds in the
 * game itself (its loader/patch.c, entry_rules). FGNG 1.0.2 takes nothing that names none: "it names no game version (AppVer): not used on 01.003.001", none
 * of our 13 was in at the start and the intro was not skipped (the user's status.txt, 2027-01-02). And what the console says of a game that does not run
 * yet can be another one's: the older update was read at 12:13, the newer one was started at 12:38. The names are those that FGNG has for its two tables,
 * whatever the last digit of the game's own is. */
static const char *const XP_FG_VER[2] = { "01.002.001", "01.003.001" };
static int fg_hand(void) {
    uint8_t on[XP_GROUP_COUNT];
    char ver[16];
    int n[2] = { 0, 0 };
    unlink(XP_FG_XML_OLD);
    if (!g_fg_on) { unlink(XP_FG_XML); return 0; }
    if (fg_hide() < 0) logmsg("WARN", "FGNG: " XP_FG_SET " not there or not written: its QR code and tabs stay");
    xp_game_version(0, ver); /* only for what FGNG is set to */
    if (!strncmp(ver + 3, "003", 3) && fg_mode_back() < 0) logmsg("WARN", "FGNG: " XP_FG_SET " not written: choose 30 to 60 in its Frame Rates");
    effective_on(on, 0, NULL);
    mkdir(XP_FG_XML_DIR, 0777);
    FILE *f = fopen(XP_FG_XML ".tmp", "w");
    if (!f) { logmsg("WARN", "FGNG: " XP_FG_XML " not written"); return -1; }
    fprintf(f, "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<!-- written by VIREE VI v" XP_VERSION ": the patches it has on. "
               "Change them in its config.txt or web UI, not here. -->\n<Patch>\n"
               /* an FGNG with tables for more than one game version reads only files that name the game */
               "  <TitleID>\n    <ID>" XP_TITLE "</ID>\n  </TitleID>\n");
    for (int b3 = 1; b3 >= 0; b3--) for (uint32_t g = 0; g < XP_GROUP_COUNT; g++) {
        const struct xp3_group *g3 = b3 ? xp3_find(XP_GROUPS[g].key) : NULL;
        if (!on[g] || (b3 && (!g3 || xp3_late(g3->key)))) continue; /* the late ones: this ELF writes them after 45 s */
        fprintf(f, "  <Metadata Title=\"VIREE VI\" Name=\"VIREE VI: %s\" Author=\"VIREE VI\" AppVer=\"%s\" AppElf=\"eboot.bin\">\n    <PatchList>\n", XP_GROUPS[g].name, XP_FG_VER[b3]);
        if (b3) for (uint32_t i = 0; i < g3->count; i++) fg_xml_line(f, g3->lines[i].rva, g3->lines[i].patch, g3->lines[i].len);
        else for (uint32_t i = 0; i < XP_GROUPS[g].count; i++) fg_xml_line(f, XP_GROUPS[g].lines[i].rva, XP_GROUPS[g].lines[i].data, XP_GROUPS[g].lines[i].len);
        fprintf(f, "    </PatchList>\n  </Metadata>\n");
        n[b3]++;
    }
    fprintf(f, "</Patch>\n");
    int bad = ferror(f);
    if (fclose(f) != 0 || bad || rename(XP_FG_XML ".tmp", XP_FG_XML) != 0) {
        remove(XP_FG_XML ".tmp");
        logmsg("WARN", "FGNG: " XP_FG_XML " not written");
        return -1;
    }
    int s = fg_settings_xml();
    if (s == 1) logmsg("OK", "FGNG: %d patches handed over (%d on the older game update): it puts them in at the game's start, before the game runs", n[1], n[0]);
    else if (s == 0) logmsg("WARN", "FGNG: xml_patches=0 left as it is (your own XML files are in " XP_FG_XML_DIR "): ours go in 45 s after the start. Set XML Patches on in FGNG for the start");
    else logmsg("WARN", "FGNG: " XP_FG_SET " not there or not written: our patches go in 45 s after the start");
    return n[strncmp(ver + 3, "002", 3) != 0];
}

/* FGNG's own log (its black box, /data/ps5-fg-ng/blackbox.txt) into ours, line by line as "FGNG" lines: one log tells
 * what both did, in order. Only lines written after this ELF started; its "<ms> ms <date> <time> " head is left out
 * (our lines have the time). Called once a second from the main loop. */
#ifndef XP_FG_BB
#define XP_FG_BB XP_FG_DIR "/blackbox.txt"
#endif
static long g_fg_bb_off = -1;
static char g_fg_bb_part[512];
static size_t g_fg_bb_plen;

/* The game start FGNG leaves alone (its launch code 11 = nothing touched: Auto-Launch Off, or the start after one that
 * went wrong): no reason to wait, and FGNG's own Close game fix is not in that game. Not when ps5-mvfg is
 * the reason: that one hooks the same start. */
static uint32_t g_fg_left_pid;
static uint32_t fg_left_pid(const char *l) {
    int code = 0, hooked = 1;
    unsigned p = 0;
    if (sscanf(l, "launch ended: code %d, pid %u, hooked %d", &code, &p, &hooked) != 3) return 0;
    return code == 11 && !hooked && !strstr(l, "mvfg") ? p : 0;
}

static void fg_bb_line(char *l) {
    char *p = strstr(l, " ms ");
    if (p && p - l < 14) { /* "<ms> ms YYYY-MM-DD HH:MM:SS " */
        p += 4;
        for (int sp = 0; *p && sp < 2; p++) if (*p == ' ') sp++;
        l = p;
    }
    if (*l) logmsg("FGNG", "%s", l);
    uint32_t lp = fg_left_pid(l);
    if (lp) g_fg_left_pid = lp;
}

static void fg_bb_tick(void) {
    struct stat st;
    if (stat(XP_FG_BB, &st) != 0) return;
    if (g_fg_bb_off < 0 || st.st_size < g_fg_bb_off) { /* first look: from its end; shorter: started anew */
        g_fg_bb_off = g_fg_bb_off < 0 ? (long)st.st_size : 0;
        g_fg_bb_plen = 0;
        if (g_fg_bb_off) return;
    }
    if (st.st_size == g_fg_bb_off) return;
    FILE *f = fopen(XP_FG_BB, "r");
    if (!f) return;
    char buf[2048];
    size_t n;
    fseek(f, g_fg_bb_off, SEEK_SET);
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        g_fg_bb_off += (long)n;
        for (size_t i = 0; i < n; i++) {
            if (buf[i] == '\n') {
                g_fg_bb_part[g_fg_bb_plen] = 0;
                fg_bb_line(g_fg_bb_part);
                g_fg_bb_plen = 0;
            } else if (g_fg_bb_plen < sizeof g_fg_bb_part - 1) {
                g_fg_bb_part[g_fg_bb_plen++] = buf[i];
            }
        }
    }
    fclose(f);
}
