/* cine.h - the game's own auto drive in the cinematic camera (newer game update; cinematic_drive in config.txt).
 *  1 = "Speed it up (Jason)" is a fourth speed there: R2 once more at Speed 3, L2 goes back to the game's, as AutoDriveUnlocked's Speed 4
 *      (EraSoftware, MIT; the names and ids of the two functions are from it).
 *  2 = it drives at once, in place of the game's speeds.
 * The game goes on thinking that its own drives: its camera and its way to stop (hold the button) stay. In the camera a stick or trigger does not end
 * the drive; when the camera is left Auto Drive drives on as ever. Needs a waypoint. */
enum { CN_DRIVES, CN_CAMERA, CN_N };
static const uint64_t CN_ID[CN_N] = { 0xBD224F14ACBC17C1ull /* IS_PLAYER_IN_VEHICLE_USING_AUTO_DRIVE */, 0xCE552407408387F8ull /* IS_CINEMATIC_CAM_RENDERING */ };
#define CN_L2 0x100u
#define CN_R2 0x200u
static struct {
    uint32_t pid, fn[CN_N], kind, held, pace, style; float speed, to[4]; /* kind .. to: the game's own task before ours */
    int in, on, wait, at, gone, seen, told, again; /* on: the game's drives; wait: not again before it has stopped; at: its speed 1 .. 3; seen: it still said so after ours began */
    unsigned long next, took, put;
} cn;

static uint32_t cn_keys(void) { /* L2, R2: only a new press */
    uint16_t v = 0, w;
    uint32_t was = cn.held;
    if (!ad.pad || rd(sc.pid, sc.base + SC_CTL + 2, &v, 2)) return 0;
    w = v & ~(CN_L2 | CN_R2);
    if (w != v) wr(sc.pid, sc.base + SC_CTL + 2, &w, 2);
    cn.held = v & (CN_L2 | CN_R2);
    return cn.held & ~was;
}
static int cn_is(int f) { uint64_t r[2]; return sc_call(cn.fn[f], (uint64_t[10]){ 0 }, r) ? -1 : (r[0] & 0xff) != 0; }
static void cn_look(struct ent car) { /* what the game's own drive is made of */
    uint32_t p[2];
    uint64_t ai, t = ln_task(car, &ai);
    cn.kind = ad_kind(t, p); cn.pace = p[1]; cn.style = 0; cn.speed = 0.f;
    if (t && (rd(sc.pid, t + 0x140, &cn.style, 4) || rd(sc.pid, t + 0x1d4, &cn.speed, 4) || rd(sc.pid, t + 0x210, cn.to, 12))) cn.kind = 0;
    cn.to[3] = 0.f;
    if (cn.told++ < 12) logmsg("INFO", "cinematic: the game's auto drive, speed %d: task 0x%x, pace %u of %u, %.0f km/h, style 0x%08x", cn.at, cn.kind, p[0], p[1], (double)cn.speed * 3.6, cn.style);
}
static void cn_take(uint32_t pid, uint64_t base, unsigned long now) {
    struct ent me, car;
    int c = sc_car(&me, &car);
    if (c < 0) return; /* paused: again */
    cn.wait = 1; cn.on = 0;
    if (c) return;
    cn_look(car);
    ad_as = AD_PARTNER;
    ad_start(pid, base, AD_WAY, now);
    ad_as = 0;
    if (ad.mode != AD_WAY) { logmsg("INFO", "cinematic: the game's own drives on"); if (g_cine == 1) cn.wait = 0; return; }
    ad.cine = 1; cn.took = cn.put = now; cn.gone = cn.seen = cn.again = 0;
    logmsg("OK", "cinematic: Speed it up (Jason) drives now");
}
/* L2: the game's own at Speed 3 again, in the same task */
static void cn_back(void) {
    uint64_t q[2];
    if (cn.kind != AD_APTASK || !(cn.speed > 0.f) || cn.speed > 200.f || !__builtin_isfinite(cn.to[0]) || !__builtin_isfinite(cn.to[1])) return;
    memcpy(q, cn.to, 16);
    if (sc_call(SC_AUTO, (uint64_t[10]){ ad.car.a, ad.car.b, cn.pace, q[0], q[1], sc_f(cn.speed), cn.style }, NULL)) return;
    ow_off();
    ad_race(0);
    ad.ap = 0; ad.cine = 0; ad.mode = AD_OFF;
    cn.on = 1; cn.wait = 0; cn.at = 3;
    ad_say("OK", "off, the game's own drives on at Speed 3");
}
static void cn_tick(uint32_t pid, uint64_t base, unsigned long now) {
    uint32_t k = 0;
    int on, cam;
    if (cn.pid != pid) { memset(&cn, 0, sizeof cn); cn.pid = pid; cn.next = now + 30000ul; }
    if ((!g_cine && !cn.on && !ad.cine) || cn.in < 0) return;
    if (sc.pid == pid && sc.in > 0 && (cn.on || ad.cine)) k = cn_keys();
    if (cn.on && ad.mode == AD_OFF && g_cine == 1 && k) {
        if (k & CN_L2) { if (cn.at > 1) cn.at--; }
        else if (cn.at < 3) cn.at++;
        else { cn_take(pid, base, now); return; }
    } else if (ad.cine && (k & CN_L2) && ad.mode == AD_WAY && !ad.backing) { cn_back(); return; }
    if ((long)(now - cn.next) < 0) return;
    cn.next = now + (cn.on || ad.cine ? 400ul : 800ul);
    if (sc_open(pid, base)) return;
    if (!cn.in) {
        gw_find(CN_ID, cn.fn, CN_N);
        cn.in = cn.fn[CN_DRIVES] && cn.fn[CN_CAMERA] ? 1 : -1;
        logmsg(cn.in > 0 ? "OK" : "WARN", "cinematic: the game's functions: auto drive on %08x, camera %08x%s", cn.fn[CN_DRIVES], cn.fn[CN_CAMERA], cn.in > 0 ? "" : ": not both found, without it");
        if (cn.in < 0) return;
    }
    if ((on = cn_is(CN_DRIVES)) < 0) return;
    if (ad.mode != AD_OFF && ad.cine) {
        if (on) {
            uint64_t ai, t;
            uint32_t p[2];
            float v = 0.f;
            cn.gone = 0; cn.seen = 1;
            if (ad.mode != AD_WAY || ad.ap != 2 || ad.push || ad.backing || ad.slow || now - cn.put < 1500ul) return;
            t = ln_task(ad.car, &ai);
            if (ad_kind(t, p) != AD_APTASK || rd(sc.pid, t + 0x1d4, &v, 4) || (p[1] == AD_HURRY && v > ad_speed() * .9f)) return;
            cn.put = now; /* the game has set its own again */
            if (cn.again++ < 5) logmsg("INFO", "cinematic: the game asked for pace %u, %.0f km/h: ours again", p[1], (double)v * 3.6);
            ad_task();
            return;
        }
        if (++cn.gone < 2) return;
        if ((cam = cn_is(CN_CAMERA)) < 0) return;
        if (cam && cn.seen) { ad_end("OK", "off"); return; } /* stopped as the game has it */
        ad.cine = 0;
        ad_touched(1);
        logmsg("INFO", "cinematic: %s: Auto Drive drives on, a stick or trigger ends it", cam ? "the game let its own go" : "the camera was left");
        return;
    }
    if (ad.mode != AD_OFF) { cn.on = 0; if (on) cn.wait = 1; return; } /* started some other way */
    if (!on) { if (cn.on) { cn.on = 0; ad_pad(0); } cn.wait = 0; return; }
    if (cn.wait) return;
    if (!g_cine) { if (cn.on) { cn.on = 0; ad_pad(0); } return; }
    if (!cn.on) {
        struct ent me, car;
        if (sc_car(&me, &car)) return;
        cn.on = 1; cn.at = 2; /* the game begins at Speed 2 */
        ad_pad(1);
        cn.held = CN_L2 | CN_R2; /* one held from before is no press */
        cn_look(car);
        if (g_cine == 1) notify_raw("VIREE VI | R2 after Speed 3: Speed it up (Jason)");
        return; /* its task gets a moment */
    }
    if (g_cine == 2) cn_take(pid, base, now);
}
