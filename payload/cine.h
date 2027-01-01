/* cine.h - Auto Drive in the cinematic camera (newer game update; cinematic_drive in config.txt).
 *  1 = "Partner Drive (Speed-up)" is a fourth speed there: R2 once more at Speed 3, L2 goes back to the game's Speed 3.
 *  2 = it drives at once, in place of the game's speeds.
 * As AutoDriveUnlocked 2.0 does it (EraSoftware, MIT; the ids are from it): the game's own auto drive is switched off first
 * (SET_PLAYER_AUTOPILOT_DISABLED), or it and ours take the car from each other; holding Circle stops ours as it stops the game's; what the game's says
 * of itself means nothing from then on. In the camera a stick or trigger does not end the drive; when the camera is left it drives on as ever.
 * Needs a waypoint. */
enum { CN_DRIVES, CN_CAMERA, CN_BLOCK, CN_MAY, CN_N };
static const uint64_t CN_ID[CN_N] = { 0xBD224F14ACBC17C1ull /* IS_PLAYER_IN_VEHICLE_USING_AUTO_DRIVE */, 0xCE552407408387F8ull /* IS_CINEMATIC_CAM_RENDERING */,
                                      0xDE8BEF85898FC871ull /* SET_PLAYER_AUTOPILOT_DISABLED */, 0xEC17F3A2877D9F8Full /* IS_PLAYER_VEHICLE_AUTO_DRIVE_ALLOWED */ };
#define CN_L2 0x100u
#define CN_R2 0x200u
#define CN_CIRCLE 0x2000u
#define CN_HOLD 500ul
static struct {
    uint32_t pid, fn[CN_N], kind, held, pace, style, saw; float speed, to[4]; /* kind .. to: the game's own task before ours; saw: what the last line of the log said */
    int in, on, wait, at, left, told, lines, block, calm, armed; /* on: the game's drives; wait: not again before it has stopped; at: its speed 1 .. 3; calm: its Speed 3, put in by us; armed: Circle was up since the start */
    unsigned long next, since, up; /* since: Circle down; up: seen last */
    struct ent car;
} cn;

static uint32_t cn_keys(unsigned long now) { /* L2, R2: only a new press; Circle: once it has been held */
    uint16_t v = 0, w;
    uint32_t was = cn.held, k;
    if (!ad.pad || rd(sc.pid, sc.base + SC_CTL + 2, &v, 2)) return 0;
    w = v & ~(ad.fourth && !ad.cine && ad.mode != AD_OFF ? CN_CIRCLE : CN_L2 | CN_R2 | CN_CIRCLE); /* the camera was left: L2 and R2 are for ad_taken */
    if (w != v) wr(sc.pid, sc.base + SC_CTL + 2, &w, 2);
    cn.held = v & (CN_L2 | CN_R2);
    k = cn.held & ~was;
    if (!(v & CN_CIRCLE)) { cn.armed = 1; cn.since = 0; return k; }
    cn.up = now;
    if (!cn.armed) return k;
    if (!cn.since) cn.since = now;
    if (now - cn.since >= CN_HOLD) { cn.armed = 0; k |= CN_CIRCLE; }
    return k;
}
static int cn_drives(void) { return cn.on; }
static int cn_is(int f) { uint64_t r[2]; return !cn.fn[f] ? 0 : sc_call(cn.fn[f], (uint64_t[10]){ 0 }, r) ? -1 : (r[0] & 0xff) != 0; }
static int cn_block(int on) {
    if (cn.block == on || !cn.fn[CN_BLOCK]) return 0;
    if (on) cn.block = 1; /* one without an answer may have gone through */
    if (sc_call(cn.fn[CN_BLOCK], (uint64_t[10]){ (uint64_t)on, (uint64_t)on }, NULL)) return -1;
    cn.block = on;
    return 0;
}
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
    if (!cn.calm) cn_look(car);
    float to[4];
    if (ad_way(to) != 1) { ad_say("WARN", "put a waypoint on the map first"); if (!cn.calm) { ad_pad(0); cn.wait = g_cine != 1; } return; }
    if (cn_block(1)) { cn_block(0); logmsg("WARN", "cinematic: the game did not answer"); cn.wait = 0; if (!cn.calm && !cn.block) ad_pad(0); return; }
    ad_as = AD_PARTNER;
    ad_start(pid, base, AD_WAY, now);
    ad_as = 0;
    if (ad.mode != AD_WAY) { logmsg("INFO", "cinematic: ours did not start"); if (cn.calm) ad_pad(1); return; }
    ad.cine = ad.fourth = 1; cn.calm = cn.left = cn.armed = 0; cn.since = 0; cn.up = now; cn.car = car;
    cn.held = CN_L2 | CN_R2;
    logmsg("OK", "cinematic: Partner Drive (Speed-up) drives now%s", cn.block ? ", the game's own is switched off" : "; the game's own cannot be switched off");
}
/* L2: the game's Speed 3 again: the task it had, given by us. Its own auto drive stays off until this one ends */
static int cn_back(void) {
    uint64_t q[2];
    if (cn.kind != AD_APTASK || !(cn.speed > 0.f) || cn.speed > 200.f || !__builtin_isfinite(cn.to[0]) || !__builtin_isfinite(cn.to[1])) return -1;
    memcpy(q, cn.to, 16);
    if (sc_call(SC_AUTO, (uint64_t[10]){ ad.car.a, ad.car.b, cn.pace, q[0], q[1], sc_f(cn.speed), cn.style }, NULL)) return -1;
    ow_off();
    ad_race(0);
    ad.ap = 0; ad.cine = 0; ad.mode = AD_OFF;
    cn.calm = 1; cn.at = 3;
    ad_say("OK", "Speed 3 again");
    return 0;
}
static void cn_done(const char *why) { /* Speed 3 of ours ends */
    sc_ent(SC_VCLEAR, cn.car, 0, NULL);
    cn.calm = 0;
    ad_say("OK", why);
}
static void cn_tick(uint32_t pid, uint64_t base, unsigned long now) {
    uint32_t k = 0, p[2], kind = 0;
    int on, cam;
    if (cn.pid != pid) { memset(&cn, 0, sizeof cn); cn.pid = pid; cn.next = now + 30000ul; }
    if (!g_cine && !cn.on && !ad.cine && !cn.block && !cn.calm) return;
    if (sc.pid == pid && sc.in > 0 && (cn.on || ad.cine || cn.block)) k = cn_keys(now);
    if (ad.cine && ad.mode != AD_OFF) {
        if (k & CN_CIRCLE) { ad_end("OK", "off"); if (cn.block) ad_pad(1); return; }
        if ((k & CN_L2) && ad.mode == AD_WAY && !ad.backing) { if (cn_back()) logmsg("INFO", "cinematic: the game's Speed 3 is not known: on as it is"); return; }
    } else if (ad.fourth && ad.mode != AD_OFF) { /* the camera was left */
        if (k & CN_CIRCLE) { ad_end("OK", "off"); if (cn.block) ad_pad(1); return; }
    } else if (cn.calm && ad.mode == AD_OFF) {
        if (k & CN_CIRCLE) { cn_done("off"); return; }
        if (k & CN_R2) { cn_take(pid, base, now); return; }
    } else if (cn.on && ad.mode == AD_OFF && g_cine == 1 && (k & (CN_L2 | CN_R2))) {
        if (k & CN_L2) { if (cn.at > 1) cn.at--; }
        else if (cn.at < 3) cn.at++;
        else { cn_take(pid, base, now); return; }
        logmsg("INFO", "cinematic: Speed %d", cn.at);
        if (cn.at == 3) notify_raw("VIREE VI | Speed 3. R2 once more: Partner Drive (Speed-up)");
    }
    if (cn.block && ad.mode == AD_OFF && !cn.calm && now - cn.up >= 800ul && !cn_block(0)) ad_pad(0); /* Circle is up: the game may have its own back */
    if ((long)(now - cn.next) < 0) return;
    cn.next = now + 400ul;
    if (sc_open(pid, base)) return;
    if (!cn.in) {
        gw_find(CN_ID, cn.fn, CN_N);
        cn.in = 1;
        logmsg(cn.fn[CN_DRIVES] && cn.fn[CN_CAMERA] && cn.fn[CN_BLOCK] ? "OK" : "WARN", "cinematic: the game's functions: auto drive on %08x, camera %08x, switch it off %08x, may it %08x (00000000 = not found)",
               cn.fn[CN_DRIVES], cn.fn[CN_CAMERA], cn.fn[CN_BLOCK], cn.fn[CN_MAY]);
    }
    if ((cam = cn_is(CN_CAMERA)) < 0) return;
    if ((ad.cine && ad.mode != AD_OFF) || cn.calm) {
        struct ent me, car;
        if (cn.calm) {
            int c = sc_car(&me, &car);
            if (c > 0 || (!c && (car.a != cn.car.a || car.b != cn.car.b))) { cn_done("off, you left the car"); return; }
            uint64_t ai;
            if (!c && ad_kind(ln_task(car, &ai), p) != AD_APTASK) { if (++cn.left >= 4) cn_done("off"); return; }
            cn.left = 0;
            if (!cam && cn.fn[CN_CAMERA] && ad_touched(0)) { cn_done("off, you are driving"); return; }
            if (cam) ad_touched(1);
            return;
        }
        if (cam || !cn.fn[CN_CAMERA]) { cn.left = 0; return; }
        if (++cn.left < 2) return;
        ad.cine = 0; ad.grace = now + 1500ul;
        ad_touched(1);
        logmsg("INFO", "cinematic: the camera was left: Partner Drive drives on; the stick, L2 or Circle ends it, R2 does not");
        return;
    }
    if ((on = cn_is(CN_DRIVES)) < 0) return;
    if (cam || on) { /* what the game says of itself; its task in the car counts too, when the player drives and the camera is on */
        struct ent me, car;
        uint64_t ai;
        if (!sc_car(&me, &car)) {
            kind = ad_kind(ln_task(car, &ai), p);
            if (!on && cam && kind == AD_APTASK && sc_drives(me, car) == 1) on = 2;
        }
        uint32_t saw = 1u << 31 | (uint32_t)cam << 20 | (uint32_t)on << 16 | kind;
        if (saw != cn.saw && cn.lines++ < 40) logmsg("INFO", "cinematic: camera %d, the game's auto drive %d%s, may drive %d, task 0x%x, pace %u of %u", cam, on, on == 2 ? " (by its task)" : "", cn_is(CN_MAY), kind, p[0], p[1]);
        cn.saw = saw;
    }
    if (ad.mode != AD_OFF) { cn.on = 0; if (on) cn.wait = 1; return; } /* started some other way */
    if (cn.block) return;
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
        notify_raw(g_cine == 1 ? "VIREE VI | R2 after Speed 3: Partner Drive (Speed-up)" : "VIREE VI | Partner Drive (Speed-up) takes over");
        return; /* its task gets a moment */
    }
    if (g_cine == 2) cn_take(pid, base, now);
}
static void cn_off(uint32_t pid) { /* this ELF ends */
    if (cn.pid != pid) return;
    if (cn.calm) cn_done("off");
    for (int i = 0; i < 3 && cn_block(0); i++) usleep(50000);
    if (cn.on || cn.block) ad_pad(0);
}
