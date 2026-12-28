/* Quiet siren (newer game update; quiet_siren in config.txt): while the traffic is to make way your car counts for the game as one with
 * its siren on, without sound or lights: SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON, name and use as in LPDFR's and ViceHook's sources (only the
 * fact: nothing of their code is here). What the drivers do then is the game's: it is said that they brake and stop. A car whose own siren
 * is on is left alone. */
enum { QS_ACT, QS_ISON, QS_N };
static const uint64_t QS_ID[QS_N] = { 0x313396396BBC68B5ull, 0x2BD8340A7E0612F6ull };
static struct { uint32_t pid, fn[QS_N]; int in, held, told; unsigned long next; struct ent car; } qs; /* held: this car counts as one now */
/* -1 = the game does not answer now: again later */
static int qs_stop(void) {
    uint64_t r[2];
    if (!qs.held) return 0;
    if (qs.pid == sc.pid && ln_obj(qs.car)) { /* else the car is gone */
        if (sc_ent(qs.fn[QS_ISON], qs.car, 0, r)) return -1;
        if (!(r[0] & 0xff) && sc_ent(qs.fn[QS_ACT], qs.car, 0, NULL)) return -1; /* with its own siren on it stays so */
    }
    qs.held = 0;
    return 0;
}
static void qs_quiet(unsigned long now) { /* nobody drives here any more */
    if (!qs.held || (long)(now - qs.next) < 0) return;
    qs.next = now + 400ul;
    if (!qs_stop()) logmsg("INFO", "quiet siren: off again");
}
static void qs_tick(struct ent car, unsigned long now) {
    uint64_t r[2];
    if (qs.pid != sc.pid) { memset(&qs, 0, sizeof qs); qs.pid = sc.pid; }
    if (!g_quiet) { qs_quiet(now); return; }
    if ((long)(now - qs.next) < 0) return;
    qs.next = now + 3000ul;
    if (!qs.in) {
        gw_find(QS_ID, qs.fn, QS_N);
        qs.in = qs.fn[QS_ACT] && qs.fn[QS_ISON] ? 1 : -1;
        logmsg(qs.in > 0 ? "OK" : "WARN", "quiet siren: the game's functions: act as if %08x, is it on %08x%s", qs.fn[QS_ACT], qs.fn[QS_ISON], qs.in > 0 ? "" : ": not both found, without it");
    }
    if (qs.in < 0) return;
    if (qs.held && (car.a != qs.car.a || car.b != qs.car.b) && qs_stop()) { qs.next = now + 400ul; return; }
    qs.car = car;
    if (sc_ent(qs.fn[QS_ISON], car, 0, r) || (r[0] & 0xff)) return;
    qs.held = 1; /* before the call: one without an answer may have gone through. Again every 3 s: the game may take it back */
    if (!sc_ent(qs.fn[QS_ACT], car, 1, NULL) && qs.told++ < 3) logmsg("OK", "quiet siren: this car counts as one with its siren on");
}
