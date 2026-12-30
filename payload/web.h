/* web.h -- web UI on http://<PS5 IP>:4206/ (own thread).
 *   GET  /               the page (web_ui.html, built into web_ui.h)
 *   GET  /api/status     JSON: version, game, patches, radio status
 *   GET  /api/patches    JSON {game, build, p: {key: [state, why, with]}}: what became of each patch
 *   GET  /api/config     config.txt as text
 *   POST /api/config     body "key=value" lines: changes those keys in config.txt
 *   GET  /api/log        the end of viree_vi.log   ?all=1: 120 KB of it, and the end of the run before and of police.log   ?police=1: police.log
 *   POST /api/radio      ?c=next|prev|pause|resume|start|stop  ?vol=0..100  ?mode=car|always  ?c=nextlist|prevlist  ?list=0..  ?shuffle=0|1
 *   GET  /api/songs      JSON list of the songs in /data/vi-patch/radio
 *   POST /api/upload     ?folder=&name= body = the file
 *   POST /api/delete     ?folder=&name=
 * Included by main.c after radio.h. */
#include "web_ui.h"

#ifndef XP_WEB_PORT
#define XP_WEB_PORT 4206
#endif
#define XP_WEB_MAX_UPLOAD (512ul * 1024ul * 1024ul)

static volatile uint32_t g_st_pid;
static volatile int g_st_patches;
static volatile int g_web_fd = -1;

static int web_write(int fd, const void *b, size_t n) {
    const char *p = (const char *)b;
    while (n) {
        ssize_t k = write(fd, p, n);
        if (k <= 0) return -1;
        p += k;
        n -= (size_t)k;
    }
    return 0;
}

static void web_reply(int fd, int code, const char *type, const char *body, size_t n) {
    char h[256];
    int hn = snprintf(h, sizeof(h),
                      "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %lu\r\nCache-Control: no-store\r\n"
                      "Connection: close\r\n\r\n",
                      code, code == 200 ? "OK" : code == 404 ? "Not Found" : "Bad Request", type, (unsigned long)n);
    if (web_write(fd, h, (size_t)hn) == 0 && n) web_write(fd, body, n);
}

static void web_text(int fd, int code, const char *t) { web_reply(fd, code, "text/plain; charset=utf-8", t, strlen(t)); }

static int web_hex(int c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* Value of name in a query string, URL-decoded. 1 = found. */
static int web_q(const char *q, const char *name, char *out, size_t n) {
    size_t nl = strlen(name), o = 0;
    while (q && *q) {
        if (!strncmp(q, name, nl) && q[nl] == '=') {
            q += nl + 1;
            while (*q && *q != '&' && o + 1 < n) {
                int a, b;
                if (*q == '%' && (a = web_hex(q[1])) >= 0 && (b = web_hex(q[2])) >= 0) { out[o++] = (char)(a * 16 + b); q += 3; }
                else { out[o++] = *q == '+' ? ' ' : *q; q++; }
            }
            out[o] = 0;
            return 1;
        }
        q = strchr(q, '&');
        if (q) q++;
    }
    out[0] = 0;
    return 0;
}

/* A file or folder name we accept: no path, no hidden names, no control characters. */
static int web_name_ok(const char *s, int empty_ok) {
    if (!*s) return empty_ok;
    if (s[0] == '.' || strlen(s) > 120) return 0;
    for (; *s; s++)
        if ((unsigned char)*s < 32 || *s == '/' || *s == '\\' || *s == ':' || *s == '"') return 0;
    return 1;
}

static int web_file_ok(const char *n) {
    return web_name_ok(n, 0) && (rd_is_audio(n) || !strcasecmp(n, "cover.jpg") || !strcasecmp(n, "cover.png"));
}

/* Changes "key=value" lines of config.txt to the values in body. Only keys already in the file;
 * values only [A-Za-z0-9_.-]. Returns the number of keys changed, -1 if the file can't be written. */
static int cfg_update(const char *body) {
    static char in[32768], out[36000];
    size_t n = 0, o = 0;
    int changed = 0;
    FILE *f;
    pthread_mutex_lock(&g_cfg_mx);
    if (!(f = fopen(XP_CONFIG_PATH, "r"))) { pthread_mutex_unlock(&g_cfg_mx); return -1; }
    n = fread(in, 1, sizeof(in) - 1, f);
    fclose(f);
    in[n] = 0;
    for (char *l = in; *l;) {
        char *e = strchr(l, '\n');
        size_t len = e ? (size_t)(e - l) + 1 : strlen(l);
        char *eq = memchr(l, '=', len);
        int done = 0;
        if (l[0] != '#' && eq && eq > l) {
            size_t kl = (size_t)(eq - l);
            for (const char *b = body; b && *b && !done;) {
                const char *be = strchr(b, '\n');
                size_t bl = be ? (size_t)(be - b) : strlen(b);
                if (bl > kl && !strncmp(b, l, kl) && b[kl] == '=') {
                    char v[32];
                    size_t vl = 0;
                    for (const char *p = b + kl + 1; p < b + bl && vl < sizeof(v) - 1; p++)
                        if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ||
                            *p == '_' || *p == '.' || *p == '-')
                            v[vl++] = *p;
                    v[vl] = 0;
                    if (vl && o + kl + vl + 2 < sizeof(out)) {
                        size_t ol = (size_t)(eq + 1 - l);
                        char *oe = memchr(eq + 1, '\n', len - ol);
                        size_t cur = oe ? (size_t)(oe - eq - 1) : len - ol;
                        if (cur != vl || memcmp(eq + 1, v, vl)) changed++;
                        memcpy(out + o, l, kl + 1);
                        o += kl + 1;
                        memcpy(out + o, v, vl);
                        o += vl;
                        out[o++] = '\n';
                        done = 1;
                    }
                }
                b = be ? be + 1 : NULL;
            }
        }
        if (!done && o + len < sizeof(out)) { memcpy(out + o, l, len); o += len; }
        l += len;
    }
    if (changed) {
        if (!(f = fopen(XP_CONFIG_PATH ".tmp", "w"))) { pthread_mutex_unlock(&g_cfg_mx); return -1; }
        fwrite(out, 1, o, f);
        fclose(f);
        rename(XP_CONFIG_PATH ".tmp", XP_CONFIG_PATH);
    }
    pthread_mutex_unlock(&g_cfg_mx);
    return changed;
}

static void cfg_set(const char *key, const char *val) {
    char b[96];
    snprintf(b, sizeof(b), "%s=%s\n", key, val);
    cfg_update(b);
}

/* Applies radio keys of a config body right away. */
static void web_radio_keys(const char *body) {
    const char *p;
    char c[32];
    if ((p = strstr(body, "radio_volume=")) && (p == body || p[-1] == '\n')) {
        uint32_t v = (uint32_t)strtoul(p + 13, NULL, 10);
        g_radio_vol = v > 100 ? 100 : v;
        snprintf(c, sizeof(c), "vol %u", g_radio_vol);
        rd_cmd(c);
    }
    if ((p = strstr(body, "radio_mode=")) && (p == body || p[-1] == '\n')) {
        g_radio_mode = !strncmp(p + 11, "always", 6);
        rd_cmd(rd_always() ? "mode always" : "mode car");
    }
    if ((p = strstr(body, "radio_station=")) && (p == body || p[-1] == '\n')) {
        uint32_t on = p[14] == '1';
        if (on != g_station) {
            g_station = on;
            if (on && g_radio && g_st_pid && st_wanted()) rd_start("station on"); /* off: st_tick starts it again */
        }
    }
    if ((p = strstr(body, "custom_radio=")) && (p == body || p[-1] == '\n')) {
        uint32_t on = p[13] == '1';
        if (on != g_radio) {
            g_radio = on;
            if (on) { if (g_st_pid) rd_start("web UI"); }
            else rd_cmd("stop");
        }
    }
}

static size_t json_str(char *o, size_t n, const char *s) {
    size_t k = 0;
    if (n < 3) return 0;
    o[k++] = '"';
    for (; *s && k + 8 < n; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { o[k++] = '\\'; o[k++] = (char)c; }
        else if (c < 32) k += (size_t)snprintf(o + k, n - k, "\\u%04x", c);
        else o[k++] = (char)c;
    }
    o[k++] = '"';
    o[k] = 0;
    return k;
}

static void web_status(int fd) {
    char rs[400], js[4000], t[500], ln_[120];
    size_t k;
    struct rd_list li[RD_LISTS];
    int nl = rd_lists(li);
    json_str(ln_, sizeof(ln_), nl ? li[rd_list_now(li, nl)].name : "");
    int run = rd_running();
    if (run) rd_status(rs, sizeof(rs));
    else rs[0] = 0;
    json_str(t, sizeof(t), rs);
    int hn = g_st_pid ? ht.on : 0;
    k = (size_t)snprintf(js, sizeof(js),
                         "{\"version\":\"%s\",\"playlists\":%d,\"playlist\":%s,\"list\":%d,\"game\":%d,\"build\":%d,\"game_version\":\"%s\",\"patches\":%d,\"radio_on\":%u,\"station\":\"%s\",\"radio_running\":%d,"
                         "\"songs\":%d,\"radio\":%s,\"weather_lock\":\"%s\",\"snow\":%u,\"armour\":\"%s\",\"money\":\"%s\",\"drive\":\"%s\",\"driving\":%d,\"learning\":%d,\"police\":%d,\"learned\":%u,\"cops\":%u,\"way_asked\":%d,\"way_room\":%d,\"travel\":\"%s\",\"hotel\":\"%s\",\"back\":%d,\"to\":[\"%s\",\"%s\",\"%s\",\"%s\"]}",
                         XP_VERSION, nl, ln_, nl ? rd_list_now(li, nl) : 0, g_st_pid ? 1 : 0, g_st_pid ? g_build : 0, g_st_pid ? g_game_ver : "", g_st_patches, g_radio, g_st_pid || !g_station ? st_text() : "waiting", run, rd_music(), t, wx_lock_name(g_wx_lock),
                         g_snow, g_st_pid ? g_va_say : "", g_st_pid ? g_mo_say : "", g_st_pid ? g_ad_say : "", g_st_pid && ad.mode != AD_OFF, g_st_pid && ln.on, pl.on, g_tx_flags ? g_tx_kmh : 0, g_pl_flags ? g_pl_kmh : 0, gw.asked, gw.room, g_st_pid ? g_tv_say : "", hn ? HT[hn - 1].name : "", g_st_pid && lt.back && lt.pid == g_st_pid, hn && ht.what[0] ? ht.what[0] : "", hn && ht.what[1] ? ht.what[1] : "", hn && ht.what[2] ? ht.what[2] : "", hn && ht.what[3] ? ht.what[3] : "");
    web_reply(fd, 200, "application/json", js, k);
}

/* state: off, wait (no game yet), on, skip; restart (saved after the game started, not in the game yet), stays (turned
 * off after the game started, still in the game). The page has the words. */
static void web_patches(int fd) {
    static char js[8192]; /* one web thread */
    uint8_t on[XP_GROUP_COUNT];
    struct patch_state plan[XP_GROUP_COUNT];
    int game = g_st_pid != 0, build = game ? g_build : 0;
    size_t k = (size_t)snprintf(js, sizeof(js), "{\"game\":%d,\"build\":%d,\"p\":{", game, build);
    /* what config.txt says now: the main thread reads the patch keys again only when a game starts */
    uint8_t want[XP_GROUP_COUNT];
    int pro = (int)g_pro_auto, rain = (int)g_rain, water = (int)g_water, bag = (int)g_baggie, stk = (int)g_sticks, thu = (int)g_thunder, stuck = (int)g_stuck, foc = (int)g_focus, spr = (int)g_sprint, spd = (int)g_speedo, hot = (int)g_hotel, own = g_markov || g_wx_lock;
    char line[256], *eq;
    FILE *f;
    memcpy(want, g_on, sizeof(want));
    pthread_mutex_lock(&g_cfg_mx);
    if ((f = fopen(XP_CONFIG_PATH, "r"))) {
        while (fgets(line, sizeof(line), f)) {
            int g;
            if (line[0] == '#' || !(eq = strchr(line, '='))) continue;
            *eq++ = 0;
            if (!strcmp(line, "pro_auto")) pro = atoi(eq) != 0;
            else if (!strcmp(line, "leonida_weather_fix")) stuck = atoi(eq) != 0;
            else if (!strcmp(line, "sprint_indoors")) spr = atoi(eq) != 0;
            else if (!strcmp(line, "speedometer")) spd = atoi(eq) != 0;
            else if (!strcmp(line, "hotel_travel")) hot = atoi(eq) != 0;
            else if (!strcmp(line, "max_focus_save")) foc = atoi(eq) != 0;
            else if (!strcmp(line, "rain_fix")) rain = atoi(eq) != 0;
            else if (!strcmp(line, "coke_baggie")) bag = atoi(eq) != 0;
            else if (!strcmp(line, "manifesticks")) stk = atoi(eq) != 0;
            else if (!strcmp(line, "heavy_thunder")) thu = atoi(eq) != 0;
            else if (!strcmp(line, "water_sun_fix")) water = atoi(eq) != 0;
            else if ((g = group_index(line)) >= 0) want[g] = atoi(eq) != 0;
        }
        fclose(f);
    }
    pthread_mutex_unlock(&g_cfg_mx);
    effective_from(want, pro, on, 0, plan);
    for (uint32_t i = 0; i < XP_GROUP_COUNT && k < sizeof(js) - 300; i++) {
        const struct patch_state *s = &plan[i];
        const char *st;
        if (!game) st = s->st == PS_SKIP ? "skip" : on[i] ? "wait" : "off";
        else if (!build) { st = on[i] || s->st == PS_SKIP ? "skip" : "off"; k += (size_t)snprintf(js + k, sizeof(js) - k, "\"%s\":[\"%s\",\"build\",\"\"],", XP_GROUPS[i].key, st); continue; }
        else if (g_ps[i].st == PS_ON) { s = &g_ps[i]; st = on[i] ? "on" : "stays"; }
        else if (s->st == PS_SKIP) st = "skip";
        else if (!on[i]) st = "off";
        else if (g_ps[i].st == PS_SKIP && strcmp(g_ps[i].why, "conflict")) { s = &g_ps[i]; st = "skip"; }
        else st = "restart";
        k += (size_t)snprintf(js + k, sizeof(js) - k, "\"%s\":[\"%s\",\"%s\",\"%s\"],", XP_GROUPS[i].key, st,
                              s->why ? s->why : "", s->with ? s->with : "");
    }
    int run = game && build, nob = game && !build, no_ws = run && !ws.done && ws.tries >= WS_TELL;
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"rain_fix\":[\"%s\",\"%s\",\"\"],\"water_sun_fix\":[\"%s\",\"%s\",\"\"],",
                          !rain ? "off" : nob ? "skip" : run && rf.on ? "on" : "wait",
                          !rain ? "" : nob ? "build" : run && !rf.on ? "tables" : "",
                          !water ? "off" : nob || no_ws ? "skip" : run && ws.done ? "on" : "wait",
                          !water ? "" : nob ? "build" : no_ws ? "shader" : run && !ws.done ? "search" : "");
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"leonida_weather_fix\":[\"%s\",\"%s\",\"%s\"],",
                          !stuck ? "off" : nob || own ? "skip" : run && wf.on ? "on" : "wait",
                          !stuck ? "" : nob ? "build" : own ? "conflict" : run && !wf.on ? "tables" : "",
                          stuck && !nob && own ? g_markov ? "weather_markov" : "weather_lock" : "");
    int lxr = run && lx.pid == (uint32_t)g_st_pid, old = nob || (run && g_build != 3);
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"coke_baggie\":[\"%s\",\"%s\",\"\"],\"heavy_thunder\":[\"%s\",\"%s\",\"\"],",
                          !bag ? "off" : old || (lxr && (lx.bg < 0 || lx.needs_said)) ? "skip" : lxr && lx.bg > 0 ? "on" : "wait",
                          !bag ? "" : old ? "build" : lxr && lx.bg < 0 ? "code" : lxr && lx.needs_said ? "region" : "",
                          !thu ? "off" : old ? "skip" : lxr && lx.rain_said ? "on" : "wait", !thu ? "" : old ? "build" : "");
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"manifesticks\":[\"%s\",\"%s\",\"\"],", !stk ? "off" : old || (lxr && (g_sp.tries >= SP_TRIES || lx.needs_said)) ? "skip" : lxr && g_sps.price[0] ? "on" : "wait",
                          !stk ? "" : old ? "build" : lxr && lx.needs_said ? "region" : lxr && g_sp.tries >= SP_TRIES ? "code" : "");
    int sir = run && si.pid == (uint32_t)g_st_pid;
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"sprint_indoors\":[\"%s\",\"%s\",\"\"],", !spr ? "off" : old || (sir && si.in < 0) ? "skip" : sir && si.said ? "on" : "wait",
                          !spr ? "" : old ? "build" : sir && si.in < 0 ? "code" : "");
    int smr = run && sm.pid == (uint32_t)g_st_pid;
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"speedometer\":[\"%s\",\"%s\",\"\"],", !spd ? "off" : old || (smr && sm.in < 0) ? "skip" : smr && sm.said ? "on" : "wait",
                          !spd ? "" : old ? "build" : smr && sm.in < 0 ? "code" : "");
    int tfr = run && tf.pid == (uint32_t)g_st_pid && tf.in < 0;
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"hotel_travel\":[\"%s\",\"%s\",\"\"],", !hot ? "off" : old || tfr ? "skip" : run ? "on" : "wait", !hot ? "" : old ? "build" : tfr ? "code" : "");
    int same = run && fs.pid == (uint32_t)g_st_pid, undo = same && !foc && (fs_bk.have[0] || fs_bk.have[1]), bad = same && fs.stop;
    int searching = same && (fs.said & 2) && (!fs.at[0] || !fs.at[1]);
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"max_focus_save\":[\"%s\",\"%s\",\"\"],",
                          foc ? nob || bad ? "skip" : same && !searching && fs.top[0] && fs.top[1] ? "on" : "wait" : undo ? bad ? "skip" : fs.did[0] || fs.did[1] ? "off" : "wait" : "off",
                          foc ? nob ? "build" : bad ? "stats" : searching ? "focus_search" : "" : undo ? bad ? "stats" : fs.did[0] || fs.did[1] ? "undone" : "undo" : "");
    if (js[k - 1] == ',') k--;
    k += (size_t)snprintf(js + k, sizeof(js) - k, "}}");
    web_reply(fd, 200, "application/json", js, k);
}

/* The last `most` bytes of a file, from the start of a line. */
static size_t web_tail(const char *path, char *b, size_t most) {
    size_t n = 0;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    int cut = sz > (long)most;
    fseek(f, cut ? sz - (long)most : 0, SEEK_SET);
    n = fread(b, 1, most, f);
    fclose(f);
    char *nl = cut ? (char *)memchr(b, '\n', n) : NULL;
    if (nl) { n -= (size_t)(nl + 1 - b); memmove(b, nl + 1, n); }
    return n;
}

static void web_log(int fd, const char *q) {
    static char b[256 * 1024];
    char v[8] = "", prev[256];
    size_t n = 0;
    if (web_q(q, "all", v, sizeof v) && v[0] == '1') {
        xp_log_prev_path(XP_LOG_PATH, prev, sizeof prev);
        n = (size_t)snprintf(b, sizeof b, "== the run before ==\n");
        n += web_tail(prev, b + n, 30 * 1024);
        n += (size_t)snprintf(b + n, sizeof b - n, "\n== this run ==\n");
        n += web_tail(XP_LOG_PATH, b + n, 120 * 1024);
        if (!access(XP_POLICE_LOG, F_OK)) {
            n += (size_t)snprintf(b + n, sizeof b - n, "\n== police.log ==\n");
            n += web_tail(XP_POLICE_LOG, b + n, 80 * 1024);
        }
    } else if (web_q(q, "police", v, sizeof v) && v[0] == '1') {
        if (!(n = web_tail(XP_POLICE_LOG, b, 200 * 1024))) n = (size_t)snprintf(b, sizeof b, "Nothing yet: press Read the police on the page Car.\n");
    } else n = web_tail(XP_LOG_PATH, b, 32 * 1024);
    web_reply(fd, 200, "text/plain; charset=utf-8", b, n);
}

static void web_config(int fd) {
    static char b[32768];
    size_t n = 0;
    FILE *f;
    pthread_mutex_lock(&g_cfg_mx);
    if ((f = fopen(XP_CONFIG_PATH, "r"))) { n = fread(b, 1, sizeof(b), f); fclose(f); }
    pthread_mutex_unlock(&g_cfg_mx);
    web_reply(fd, 200, "text/plain; charset=utf-8", b, n);
}

/* Songs: root of the radio folder and one level of subfolders. */
static void web_songs(int fd) {
    static char b[65536];
    size_t k = 0;
    DIR *d = opendir(XP_RADIO_DIR);
    struct dirent *e;
    b[k++] = '[';
    while (d && (e = readdir(d)) && k < sizeof(b) - 1200) {
        char sub[512];
        struct stat st;
        if (e->d_name[0] == '.') continue;
        snprintf(sub, sizeof(sub), XP_RADIO_DIR "/%s", e->d_name);
        if (rd_is_audio(e->d_name)) {
            k += (size_t)snprintf(b + k, sizeof(b) - k, "%s{\"folder\":\"\",\"name\":", k > 1 ? "," : "");
            k += json_str(b + k, sizeof(b) - k, e->d_name);
            b[k++] = '}';
        } else if (!stat(sub, &st) && S_ISDIR(st.st_mode)) {
            DIR *d2 = opendir(sub);
            struct dirent *e2;
            while (d2 && (e2 = readdir(d2)) && k < sizeof(b) - 1200) {
                if (e2->d_name[0] == '.' || !web_file_ok(e2->d_name)) continue;
                k += (size_t)snprintf(b + k, sizeof(b) - k, "%s{\"folder\":", k > 1 ? "," : "");
                k += json_str(b + k, sizeof(b) - k, e->d_name);
                k += (size_t)snprintf(b + k, sizeof(b) - k, ",\"name\":");
                k += json_str(b + k, sizeof(b) - k, e2->d_name);
                b[k++] = '}';
            }
            if (d2) closedir(d2);
        }
    }
    if (d) closedir(d);
    b[k++] = ']';
    web_reply(fd, 200, "application/json", b, k);
}

static int web_path(const char *q, char *path, size_t n, char *name, size_t nn) {
    char folder[128];
    web_q(q, "folder", folder, sizeof(folder));
    web_q(q, "name", name, nn);
    if (!web_name_ok(folder, 1) || !web_file_ok(name)) return -1;
    mkdir("/data/vi-patch", 0777);
    mkdir(XP_RADIO_DIR, 0777);
    if (folder[0]) {
        snprintf(path, n, XP_RADIO_DIR "/%s", folder);
        mkdir(path, 0777);
        snprintf(path, n, XP_RADIO_DIR "/%s/%s", folder, name);
    } else snprintf(path, n, XP_RADIO_DIR "/%s", name);
    return 0;
}

/* Body bytes already read are in pre (np bytes). */
static void web_upload(int fd, const char *q, const char *pre, size_t np, unsigned long len) {
    static char buf[65536];
    char path[400], tmp[420], name[128];
    unsigned long got = 0;
    FILE *f;
    if (web_path(q, path, sizeof(path), name, sizeof(name))) { web_text(fd, 400, "bad name (mp3 flac ogg wav, cover.jpg/png)"); return; }
    if (!len || len > XP_WEB_MAX_UPLOAD) { web_text(fd, 400, "bad size"); return; }
    snprintf(tmp, sizeof(tmp), "%s.part", path);
    if (!(f = fopen(tmp, "wb"))) { web_text(fd, 400, "cannot write"); return; }
    if (np > len) np = len;
    if (np) fwrite(pre, 1, np, f);
    got = np;
    while (got < len) {
        size_t want = len - got < sizeof(buf) ? (size_t)(len - got) : sizeof(buf);
        ssize_t r = read(fd, buf, want);
        if (r <= 0 || fwrite(buf, 1, (size_t)r, f) != (size_t)r) break;
        got += (unsigned long)r;
    }
    fclose(f);
    if (got != len) { remove(tmp); web_text(fd, 400, "upload cut off"); return; }
    rename(tmp, path);
    logmsg("INFO", "web: uploaded %s (%lu bytes)", path, len);
    web_text(fd, 200, "ok");
}

static void web_radio(int fd, const char *q) {
    char v[32];
    if (web_q(q, "vol", v, sizeof(v))) {
        char b[48];
        uint32_t n = (uint32_t)strtoul(v, NULL, 10);
        g_radio_vol = n > 100 ? 100 : n;
        snprintf(b, sizeof(b), "vol %u", g_radio_vol);
        rd_cmd(b);
        snprintf(b, sizeof(b), "%u", g_radio_vol);
        cfg_set("radio_volume", b);
    } else if (web_q(q, "mode", v, sizeof(v))) {
        g_radio_mode = !strcmp(v, "always");
        rd_cmd(rd_always() ? "mode always" : "mode car");
        cfg_set("radio_mode", g_radio_mode ? "always" : "car");
    } else if (web_q(q, "shuffle", v, sizeof(v)) && (v[0] == '0' || v[0] == '1')) {
        v[1] = 0;
        if (g_shuffle != (uint32_t)(v[0] - '0')) {
            g_shuffle = (uint32_t)(v[0] - '0');
            cfg_set("radio_shuffle", v);
            if (rd_running()) rd_start("shuffle"); /* it reads that at its start only */
        }
    } else if (web_q(q, "list", v, sizeof(v))) {
        if (rd_list_go(atoi(v), 0) < 0) { web_text(fd, 400, "The player is not running"); return; }
    } else if (web_q(q, "c", v, sizeof(v))) {
        if (!strcmp(v, "nextlist") || !strcmp(v, "prevlist")) {
            if (rd_list_go(0, v[0] == 'n' ? 1 : -1) < 0) { web_text(fd, 400, "The player is not running"); return; }
        } else if (!strcmp(v, "start")) {
            if (!g_radio) { g_radio = 1; cfg_set("custom_radio", "1"); }
            if (rd_start("web UI")) { web_text(fd, 400, "radio not started: see the log"); return; }
        } else if (!strcmp(v, "next") || !strcmp(v, "prev") || !strcmp(v, "pause") || !strcmp(v, "resume") ||
                   !strcmp(v, "stop"))
            rd_cmd(v);
        else { web_text(fd, 400, "bad command"); return; }
    } else { web_text(fd, 400, "bad request"); return; }
    web_text(fd, 200, "ok");
}

/* the playlists that have songs, [[name, songs], ...] */
static void web_lists(int fd) {
    struct rd_list l[RD_LISTS];
    char b[RD_LISTS * 330 + 8];
    size_t k = 1;
    int n = rd_lists(l);
    b[0] = '[';
    for (int i = 0; i < n; i++) {
        k += (size_t)snprintf(b + k, sizeof(b) - k, "%s[", i ? "," : "");
        k += json_str(b + k, sizeof(b) - k, l[i].name);
        k += (size_t)snprintf(b + k, sizeof(b) - k, ",%d]", l[i].songs);
    }
    b[k++] = ']';
    web_reply(fd, 200, "application/json", b, k);
}

/* c = speed (km/h, -1 = none), armour, unarmour, cash, bank, way, around, stop, set, police; type and speed go with way, around and set */
/* page Race: ?k=<key of config.txt>&v=<number> sets one */
static void web_race(int fd, const char *q) {
    char k[40], v[16];
    if (web_q(q, "k", k, sizeof(k)) && web_q(q, "v", v, sizeof(v))) {
        for (int i = 0; i < RA_N; i++) {
            char *e;
            unsigned long x = strtoul(v, &e, 10);
            if (strcmp(k, RA_CFG[i].key)) continue;
            if (e == v || *e || x < RA_CFG[i].least || x > RA_CFG[i].most) break;
            *RA_CFG[i].v = (uint32_t)x;
            snprintf(v, sizeof(v), "%lu", x);
            cfg_set(k, v);
            logmsg("INFO", "web: %s=%s", k, v);
            web_text(fd, 200, v);
            return;
        }
    }
    web_text(fd, 400, "bad value");
}
static void web_car(int fd, const char *q) {
    char c[16], v[32];
    int t;
    if (!web_q(q, "c", c, sizeof(c))) { web_text(fd, 400, "bad request"); return; }
    if (!strcmp(c, "speed")) {
        g_kmh_asked = elapsed_ms();
        snprintf(v, sizeof(v), "%d", g_st_pid ? g_kmh : -1);
        web_text(fd, 200, v);
        return;
    }
    if (web_q(q, "type", v, sizeof(v))) {
        if ((t = ad_type(v)) < 0 || (uint32_t)t != ad_pick(t)) { web_text(fd, 400, "bad type"); return; }
        if (g_ad_type != (uint32_t)t) { g_ad_type = (uint32_t)t; cfg_set("autodrive_type", ad_key(g_ad_type)); }
    }
    if (web_q(q, "speed", v, sizeof(v))) {
        uint32_t s = (uint32_t)strtoul(v, NULL, 10);
        s = s < 30 ? 30 : s > 200 ? 200 : s;
        if (g_ad_kmh != s) { g_ad_kmh = s; snprintf(v, sizeof(v), "%u", s); cfg_set("autodrive_speed", v); }
    }
    if (web_q(q, "way", v, sizeof(v)) && v[0] >= '0' && v[0] <= '2' && g_way != (uint32_t)(v[0] - '0')) {
        g_way = (uint32_t)(v[0] - '0');
        v[1] = 0;
        cfg_set("give_way", v);
    }
    if (web_q(q, "flee", v, sizeof(v)) && (v[0] == '0' || v[0] == '1') && g_flee != (uint32_t)(v[0] - '0')) {
        g_flee = (uint32_t)(v[0] - '0');
        v[1] = 0;
        cfg_set("police_evasion", v);
    }
    if (web_q(q, "semi", v, sizeof(v)) && (v[0] == '0' || v[0] == '1') && g_semi != (uint32_t)(v[0] - '0')) {
        g_semi = (uint32_t)(v[0] - '0');
        v[1] = 0;
        cfg_set("semi_auto_drive", v);
    }
    if (web_q(q, "fair", v, sizeof(v)) && (v[0] == '0' || v[0] == '1') && g_fair != (uint32_t)(v[0] - '0')) {
        g_fair = (uint32_t)(v[0] - '0');
        v[1] = 0;
        cfg_set("fair_races", v);
    }
    if (web_q(q, "rival", v, sizeof(v)) && v[0] >= '0' && v[0] <= '4' && g_rival != (uint32_t)(v[0] - '0')) {
        g_rival = (uint32_t)(v[0] - '0');
        v[1] = 0;
        cfg_set("race_difficulty", v);
    }
    if (web_q(q, "quiet", v, sizeof(v)) && (v[0] == '0' || v[0] == '1') && g_quiet != (uint32_t)(v[0] - '0')) {
        g_quiet = (uint32_t)(v[0] - '0');
        v[1] = 0;
        cfg_set("quiet_siren", v);
    }
    if (web_q(q, "cine", v, sizeof(v)) && v[0] >= '0' && v[0] <= '2' && g_cine != (uint32_t)(v[0] - '0')) {
        g_cine = (uint32_t)(v[0] - '0');
        v[1] = 0;
        cfg_set("cinematic_drive", v);
    }
    if (web_q(q, "phone", v, sizeof(v)) && (v[0] == '0' || v[0] == '1') && g_phone != (uint32_t)(v[0] - '0')) {
        g_phone = (uint32_t)(v[0] - '0');
        v[1] = 0;
        cfg_set("phone_menu", v);
    }
    if (web_q(q, "flash", v, sizeof(v)) && v[0] >= '0' && v[0] <= '2' && g_flash != (uint32_t)(v[0] - '0')) {
        g_flash = (uint32_t)(v[0] - '0');
        v[1] = 0;
        cfg_set("auto_flash", v);
    }
    if (web_q(q, "help", v, sizeof(v)) && strlen(v) >= 18) /* helps.h: one digit each; new ones come last, so an older or a newer app than this ELF gets through what both know (18: the first that was out) */
        for (int i = 0; i < HP_N && v[i]; i++) {
            char d[2] = { v[i], 0 };
            uint32_t to = (uint32_t)(v[i] - '0');
            if (to > HP_CFG[i].most || to == *HP_CFG[i].v) continue;
            *HP_CFG[i].v = to;
            if (HP_CFG[i].v == &g_max && to && g_st_pid && B3) g_va_ask = 1; /* the armour with it */
            cfg_set(HP_CFG[i].key, d);
        }
    if (!strcmp(c, "nocheats")) { /* all of CHEATS off, with or without a game; the armour that is on the car stays */
        int n = 0;
        for (unsigned k = 0; k < sizeof CHEATS / sizeof *CHEATS; k++) {
            if (!*CHEATS[k]) continue;
            *CHEATS[k] = 0; n++;
            for (int i = 0; i < HP_N; i++) if (HP_CFG[i].v == CHEATS[k]) cfg_set(HP_CFG[i].key, "0");
            for (int i = 0; i < RA_N; i++) if (RA_CFG[i].v == CHEATS[k]) cfg_set(RA_CFG[i].key, "0");
        }
        logmsg("INFO", "web: all cheats of the car off, %d were on", n);
        web_text(fd, 200, n ? "All car cheats are off" : "No car cheat was on");
        return;
    }
    if (strcmp(c, "set") && !g_st_pid) { web_text(fd, 400, "The game is not running"); return; }
    if (strcmp(c, "set") && g_build != 3) { web_text(fd, 400, "Not for this version of the game"); return; }
    if (!strcmp(c, "armour")) g_va_ask = 1;
    else if (!strcmp(c, "unarmour")) g_va_ask = 2;
    else if (!strcmp(c, "cash") || !strcmp(c, "bank")) { /* n = dollars */
        int b = c[0] == 'b', n = web_q(q, "n", v, sizeof(v)) ? (int)strtol(v, NULL, 10) : 0;
        if (n < 1 || n > MO[b].most) { web_text(fd, 400, "bad amount"); return; }
        g_mo_ask = b ? -n : n;
    }
    else if (!strcmp(c, "way")) g_ad_ask = 1;
    else if (!strcmp(c, "around")) g_ad_ask = 2;
    else if (!strcmp(c, "stop")) g_ad_ask = 3;
    else if (!strcmp(c, "police")) g_ad_ask = 6;
    else if (!strcmp(c, "flee")) g_ad_ask = 7;
    else if (!strcmp(c, "race")) g_ad_ask = 8;
    else if (!strcmp(c, "skip")) g_tv_ask = 1;
    else if (!strncmp(c, "hotel", 5) && c[5] >= '0' && c[5] <= '3') g_tv_ask = 2 + c[5] - '0';
    else if (!strcmp(c, "back")) g_tv_ask = 6;
    else if (!strcmp(c, "set")) { if (ad.mode != AD_OFF) g_ad_ask = 4; }
    else { web_text(fd, 400, "bad command"); return; }
    web_text(fd, 200, "ok");
}

static int tile_setup(int again); /* tile.h */
static void web_handle(int fd) {
    static char req[16384];
    char *hend = NULL, *q, *path, *sp;
    size_t n = 0;
    unsigned long clen = 0;
    struct timeval tv = { 10, 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    while (n < sizeof(req) - 1) {
        ssize_t r = read(fd, req + n, sizeof(req) - 1 - n);
        if (r <= 0) break;
        n += (size_t)r;
        req[n] = 0;
        if ((hend = strstr(req, "\r\n\r\n"))) break;
    }
    if (!hend) { web_text(fd, 400, "bad request"); return; }
    *hend = 0;
    for (char *h = req; (h = strstr(h, "\r\n")); h += 2)
        if (!strncasecmp(h + 2, "Content-Length:", 15)) { clen = strtoul(h + 17, NULL, 10); break; }
    char *body = hend + 4;
    size_t have = n - (size_t)(body - req);
    if (!(sp = strchr(req, ' '))) { web_text(fd, 400, "bad request"); return; }
    *sp = 0;
    path = sp + 1;
    if ((sp = strchr(path, ' '))) *sp = 0;
    if ((q = strchr(path, '?'))) *q++ = 0;
    int post = !strcmp(req, "POST") || !strcmp(req, "PUT");

    if (post && !strcmp(path, "/api/upload")) { web_upload(fd, q, body, have, clen); return; }
    if (post && clen && clen < sizeof(req) - (size_t)(body - req)) { /* small body: read it all */
        while (have < clen) {
            ssize_t r = read(fd, body + have, clen - have);
            if (r <= 0) break;
            have += (size_t)r;
        }
        body[have] = 0;
    } else body[0] = 0;

    if (!strcmp(path, "/") || !strcmp(path, "/index.html"))
        web_reply(fd, 200, "text/html; charset=utf-8", XP_WEB_HTML, sizeof(XP_WEB_HTML) - 1);
    else if (!strcmp(path, "/icon-180.png") || !strcmp(path, "/apple-touch-icon.png") || !strcmp(path, "/favicon.ico"))
        web_reply(fd, 200, "image/png", (const char *)XP_WEB_ICON180, sizeof(XP_WEB_ICON180));
    else if (!strcmp(path, "/icon-512.png")) web_reply(fd, 200, "image/png", (const char *)XP_WEB_ICON512, sizeof(XP_WEB_ICON512));
    else if (!strcmp(path, "/manifest.json"))
        web_reply(fd, 200, "application/manifest+json", XP_WEB_MANIFEST, sizeof(XP_WEB_MANIFEST) - 1);
    else if (!strcmp(path, "/api/status")) web_status(fd);
    else if (!strcmp(path, "/api/patches")) web_patches(fd);
    else if (!strcmp(path, "/api/log")) web_log(fd, q);
    else if (!strcmp(path, "/api/songs")) web_songs(fd);
    else if (!strcmp(path, "/api/lists")) web_lists(fd);
    else if (!strcmp(path, "/api/config") && !post) web_config(fd);
    else if (!strcmp(path, "/api/config")) {
        char m[64];
        int c = cfg_update(body);
        if (c < 0) { web_text(fd, 400, "config.txt not writable"); return; }
        web_radio_keys(body);
        g_cfg_ms = 0; /* weather_snow / weather_lock: re-read within 0.5 s */
        snprintf(m, sizeof(m), c ? "Saved (%d changed)" : "Nothing changed", c);
        web_text(fd, 200, m);
    } else if (post && !strcmp(path, "/api/radio")) web_radio(fd, q);
    else if (post && !strcmp(path, "/api/car")) web_car(fd, q);
    else if (!strcmp(path, "/api/race")) web_race(fd, post ? q : NULL);
    else if (post && !strcmp(path, "/api/tile")) {
        if (tile_setup(1) < 0) web_text(fd, 400, "The PS5 did not take the app, see the log");
        else web_text(fd, 200, "Done: VIREE VI is in the Media tab");
    }
    else if (post && !strcmp(path, "/api/delete")) {
        char p2[400], name[128];
        if (web_path(q, p2, sizeof(p2), name, sizeof(name)) || remove(p2)) web_text(fd, 400, "not deleted");
        else { logmsg("INFO", "web: deleted %s", p2); web_text(fd, 200, "ok"); }
    } else web_text(fd, 404, "not found");
}

static void *web_thread(void *arg) {
    int ls = (int)(intptr_t)arg;
    while (g_running) {
        int fd = accept(ls, NULL, NULL);
        if (fd < 0) { usleep(100000); continue; }
        web_handle(fd);
        close(fd);
    }
    return NULL;
}

#ifndef XP_WEB_BIND_TRIES
#define XP_WEB_BIND_TRIES 20
#endif
static int web_start(void) {
    struct sockaddr_in a;
    int one = 1, ls = socket(AF_INET, SOCK_STREAM, 0);
    pthread_t th;
    if (ls < 0) return -1;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(XP_WEB_PORT);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    /* a replaced older ELF may still hold the port for a moment while it ends: up to 10 s */
    int tries = 0;
    while (bind(ls, (struct sockaddr *)&a, sizeof(a)) && ++tries < XP_WEB_BIND_TRIES) usleep(500000);
    if (tries >= XP_WEB_BIND_TRIES || listen(ls, 8) || pthread_create(&th, NULL, web_thread, (void *)(intptr_t)ls)) {
        logmsg("WARN", "web UI: port %u busy after %d tries, no web UI", XP_WEB_PORT, tries);
        close(ls);
        return -1;
    }
    pthread_detach(th);
    g_web_fd = ls;
    logmsg("OK", "web UI on port %u (http://<PS5 IP>:%u/)", XP_WEB_PORT, XP_WEB_PORT);
    return 0;
}
