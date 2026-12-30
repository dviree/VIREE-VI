/* leon.h - the driving type Leonida: the call that Leonida Menu v0.7.1's "Auto-drive to waypoint" makes (read by the user and here in its ELF, 2026-12-30;
 * none of its code is used). It is the game's TASK_VEHICLE_DRIVE_TO_DESTINATION: driver, vehicle, place, 50 m/s, style 0x104083, 1, 10, 10, 0, 0. The
 * function is looked up by its id in the running game, so no address of another game update is needed; not found, or a car that does not get off with it: the
 * usual way to the waypoint with the same style. And Unlimited Nitrous, as Kerosene has it (ACDevkit, MIT, src/vehcustom.cpp).
 */
#define LE_STYLE 0x104083u
enum { LE_DRIVE, LE_HAS, LE_LEVEL, LE_ROOM, LE_N };
static struct { uint32_t pid, fn[LE_N]; int in; uint32_t kmh, style; } le; /* kmh, style: as it was asked last */
static uint32_t le_style(void) { /* the menu's own; without the lights and the road's speed (RydeMe's); Jason's */
    return g_le_style == 1 ? 0x110003u : g_le_style == 2 ? AD_PT_FLAGS & ~AD_GPS & ~AD_JOIN : LE_STYLE;
}
static void le_open(void) {
    if (le.pid != sc.pid) { memset(&le, 0, sizeof le); le.pid = sc.pid; }
    if (le.in) return;
    le.in = 1;
    gw_find((const uint64_t[]){ 0xEBCABA7C80DBE5F2ull, 0xCAC43A3DF62352DDull, 0xF8608BD96BB7A1E7ull, 0x20040CD6E8318D64ull }, le.fn, LE_N);
    logmsg(le.fn[LE_DRIVE] && le.fn[LE_LEVEL] ? "OK" : "WARN", "leonida: drive to a destination %08x, nitrous %08x, its level %08x, its room %08x (0 = not found)", le.fn[0], le.fn[1], le.fn[2], le.fn[3]);
}
static void le_asked(void) { le.kmh = g_le_kmh; le.style = g_le_style; }
/* to the waypoint. 1 = the usual way has to */
static int le_go(void) {
    uint64_t p[2];
    le_open();
    le_asked();
    if (!le.fn[LE_DRIVE] || ad.tries >= 3) return 1; /* it did not get off with it three times */
    memcpy(p, ad.to, 16);
    ad.flags = le_style(); ad.push = 0;
    int no = sc_call(le.fn[LE_DRIVE], (uint64_t[10]){ ad.me.a, ad.me.b, ad.car.a, ad.car.b, p[0], p[1], sc_f(ad_speed()), ad.flags, 1, sc_f(10.f) }, NULL); /* asm/calls.s: 10, 0, 0 after it */
    logmsg(no ? "WARN" : "OK", "autodrive: Leonida's drive to the waypoint, %.0f km/h, style 0x%x%s", (double)ad_speed() * 3.6, ad.flags, no ? ": no answer" : "");
    return no ? -1 : 0;
}
/* the speed or the style was changed on the web page */
static int le_other(void) { return ad.type == AD_LEON && (ad.mode == AD_WAY || ad.mode == AD_AROUND) && (le.kmh != g_le_kmh || le.style != g_le_style); }

/* ---- Unlimited Nitrous ---- */
#define NI_SLOT 0xCF237743u
#define NI_ITEM 0x587B20F4u
static struct { uint32_t pid; struct ent car; int fitted, room, told; unsigned long next, at; } ni;
static int ni_fit(struct ent car) { /* as va_do */
    uint64_t p = va_part(NI_ITEM);
    uint8_t own = 1, yes = 1;
    if (!p || rd(sc.pid, p + 0x19, &own, 1) || (own != 1 && wr(sc.pid, p + 0x19, &yes, 1))) return 1;
    int bad = sc_ent(SC_FIT, car, NI_ITEM, NULL);
    if (own != 1) wr(sc.pid, p + 0x19, &own, 1);
    return bad;
}
static int ni_back(void) { /* what it gave the car; not 0 = again later */
    uint64_t r[2] = { 0, 0 };
    if (ni.car.a && ln_obj(ni.car)) {
        if (ni.room && sc_ent(le.fn[LE_ROOM], ni.car, sc_f(0.f), NULL)) return -1;
        ni.room = 0;
        if (ni.fitted && (sc_ent(SC_PART, ni.car, NI_SLOT, r) || ((uint32_t)r[0] == NI_ITEM && sc_ent(SC_REMOVE, ni.car, NI_ITEM, NULL)))) return -1;
    }
    ni.fitted = ni.room = 0; ni.car.a = ni.car.b = 0;
    return 0;
}
static void ni_tick(uint32_t pid, uint64_t base, unsigned long now) {
    struct ent me, car;
    uint64_t r[2] = { 0, 0 };
    if (ni.pid != pid) { memset(&ni, 0, sizeof ni); ni.pid = pid; ni.next = now + 30000ul; }
    if ((!g_nitrous && !ni.car.a) || (long)(now - ni.next) < 0) return;
    ni.next = now + 1500ul;
    if (sc_open(pid, base)) return;
    if (!g_nitrous) { if (!ni_back()) logmsg("OK", "nitrous: the car as it was"); return; }
    le_open();
    if (!le.fn[LE_HAS] || !le.fn[LE_LEVEL]) { ni.next = now + 60000ul; return; }
    if (sc_car(&me, &car) || sc_drives(me, car) != 1) return;
    if (car.a != ni.car.a || car.b != ni.car.b) { if (ni_back()) return; ni.car = car; ni.at = 0; }
    if (sc_ent(le.fn[LE_HAS], car, 0, r)) return;
    if (!(r[0] & 0xff)) {
        if (!ni.fitted && !ni.room && !sc_ent(SC_PART, car, NI_SLOT, r) && (int32_t)r[0] <= 0) {
            ni.fitted = 1; ni.at = now;
            int bad = ni_fit(car);
            if (ni.told++ < 10) logmsg(bad ? "WARN" : "OK", "nitrous: fitted to a car that had none%s", bad ? ": it did not take" : "");
            return;
        }
        if (!ni.room && le.fn[LE_ROOM]) {
            ni.room = 1;
            sc_ent(le.fn[LE_ROOM], car, sc_f(100.f), NULL);
            if (ni.told++ < 10) logmsg("INFO", "nitrous: no part took: room for it in the car itself");
        }
    }
    sc_ent(le.fn[LE_LEVEL], car, sc_f(1.f), NULL);
}
static void ni_off(uint32_t pid) { if (ni.pid == pid && sc.pid == pid && sc.in > 0 && ni.car.a) ni_back(); }
