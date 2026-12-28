/* Quiet siren (newer game update; quiet_siren in config.txt, off unless turned on). The game's own traffic reacts to a siren: while the
 * traffic is to make way, your car gets the game's siren state with its sound turned off. Which function turns it on was seen in game
 * by letilav0's VISE (MIT), on an ambulance; whether the game takes it on a car that has no siren is not known: it is read back and logged.
 * A car of the law, and one whose siren is on already, are left alone: that siren is yours. */
enum { QS_LAW, QS_ISON, QS_SOUND, QS_MUTE, QS_ON, QS_STATE, QS_N };
static const uint64_t QS_ID[QS_N] = { 0x1A222320871FDED3ull, 0x2BD8340A7E0612F6ull, 0xC32047AEEAF9E21Bull, 0xA8F21F3C1960BF50ull, 0x1B9107B9A2DDFF65ull, 0x23E82748BCEE97B8ull };
static struct {
    uint32_t pid, fn[QS_N]; int in, held, way, again, told, off; /* held: the state and the mute are ours; way: 1 = the switch, 2 = the state itself; off: not on this car */
    unsigned long next; struct ent car;
} qs;
static int qs_is(int f, struct ent e) { uint64_t r[2]; return sc_ent(qs.fn[f], e, 0, r) ? -1 : (r[0] & 0xff) != 0; }
static int qs_put(int way, int on) {
    return sc_call(qs.fn[way == 1 ? QS_ON : QS_STATE], (uint64_t[10]){ qs.car.a, qs.car.b, (uint64_t)on, 0, 0 }, NULL);
}
/* -1 = the game does not answer now: again later */
static int qs_stop(void) {
    if (!qs.held) return 0;
    if (qs.pid != sc.pid) { qs.held = 0; return 0; }
    if (ln_obj(qs.car)) { /* else the car is gone */
        if (qs_put(qs.way, 0) || sc_ent(qs.fn[QS_MUTE], qs.car, 0, NULL)) return -1;
    }
    qs.held = 0;
    logmsg("INFO", "quiet siren: off again");
    return 0;
}
static void qs_quiet(unsigned long now) { /* nobody drives here any more */
    if (!qs.held || (long)(now - qs.next) < 0) return;
    qs.next = now + 400ul;
    qs_stop();
}
static void qs_tick(struct ent car, unsigned long now) {
    int on;
    if (qs.pid != sc.pid) { memset(&qs, 0, sizeof qs); qs.pid = sc.pid; }
    if ((long)(now - qs.next) < 0) return;
    qs.next = now + 700ul;
    if (!g_quiet) { qs_stop(); return; }
    if (!qs.in) {
        gw_find(QS_ID, qs.fn, QS_N);
        qs.in = 1;
        for (int i = 0; i < QS_N; i++) if (!qs.fn[i]) qs.in = -1;
        logmsg(qs.in > 0 ? "OK" : "WARN", "quiet siren: the game's functions: law %08x, is it on %08x, its sound %08x, mute %08x, on %08x, state %08x%s", qs.fn[QS_LAW], qs.fn[QS_ISON], qs.fn[QS_SOUND],
               qs.fn[QS_MUTE], qs.fn[QS_ON], qs.fn[QS_STATE], qs.in > 0 ? "" : ": not all found, without it");
    }
    if (qs.in < 0) return;
    if (car.a != qs.car.a || car.b != qs.car.b) { /* another car */
        if (qs_stop()) return;
        qs.car = car; qs.off = qs.again = qs.told = qs.way = 0;
    }
    if (qs.off) return;
    if ((on = qs_is(QS_ISON, car)) < 0) return;
    if (!qs.held) {
        int law = on ? 0 : qs_is(QS_LAW, car);
        if (law < 0) return;
        if (on || law) { qs.off = 1; logmsg("INFO", "quiet siren: left alone: %s", on ? "its siren is on" : "a car of the law has its own"); return; }
        if (!qs.way) qs.way = 1;
        qs.held = 1; /* before the calls: one without an answer may have gone through */
        if (sc_ent(qs.fn[QS_MUTE], car, 1, NULL)) return;
        qs_put(qs.way, 1);
        return;
    }
    if (on) {
        if (!qs.told) { qs.told = 1; logmsg("OK", "quiet siren: on (way %d), its sound says %d", qs.way, qs_is(QS_SOUND, car)); }
        qs.next = now + 2000ul;
        return;
    }
    /* it is not on: the other way once, else this car does not take it */
    if (!qs.told && qs.way == 2) {
        if (qs_stop()) return;
        qs.off = 1;
        logmsg("WARN", "quiet siren: this car does not take it");
        return;
    }
    if (!qs.told) qs.way = 2;
    else if (++qs.again == 5) logmsg("WARN", "quiet siren: the game keeps turning it off (5 times)");
    if (sc_ent(qs.fn[QS_MUTE], car, 1, NULL)) return;
    qs_put(qs.way, 1);
}
