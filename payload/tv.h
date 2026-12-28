/* tv.h - the car's speed on the TV (newer game update): the game's own line of subtitles. TV_ADD(the subtitles, ms, text) copies the text;
 * found in the game's program by what letilav0/VISE (MIT) says of the PC's. One line lasts as long as it takes to the next one, so
 * that they never queue up. */
#define TV_ADD 0x052448d0u
#define TV_DATA 0x0c283690u
static struct { uint32_t pid; int in, shown; } tv;

static int tv_open(void) {
    uint8_t cur[sizeof TV_CODE];
    static const uint8_t is[] = { 0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x53, 0x48, 0x83, 0xec, 0x18, 0x49, 0x89, 0xd4, 0x41, 0x89, 0xf5, 0x48, 0x89, 0xfb };
    if (tv.pid != sc.pid) { memset(&tv, 0, sizeof tv); tv.pid = sc.pid; }
    if (tv.in) return tv.in > 0 ? 0 : -1;
    tv.in = -1;
    if (rd(sc.pid, sc.base + TV_ADD, cur, sizeof is) || memcmp(cur, is, sizeof is)) { logmsg("WARN", "speed on the TV: the game's subtitles are not where they were"); return -1; }
    if (rd(sc.pid, sc.base + TV_CAVE, cur, sizeof cur) || (memcmp(cur, TV_CODE, sizeof cur) && !all_byte(cur, sizeof cur, 0) && !all_byte(cur, sizeof cur, 0xcc))) {
        logmsg("WARN", "speed on the TV: its place is used by another mod: left alone");
        return -1;
    }
    if (memcmp(cur, TV_CODE, sizeof cur) && (wr(sc.pid, sc.base + TV_CAVE, TV_CODE, sizeof TV_CODE) || rd(sc.pid, sc.base + TV_CAVE, cur, sizeof cur) || memcmp(cur, TV_CODE, sizeof cur))) {
        logmsg("WARN", "speed on the TV: could not be written");
        return -1;
    }
    tv.in = 1;
    return 0;
}
static void tv_show(int kmh, uint32_t ms) {
    uint64_t data = 0, a[10] = { 0 }, r[2] = { 0, 0 };
    if (tv_open() || rd(sc.pid, sc.base + TV_DATA, &data, 8) || data < 0x10000 || data >> 47) return;
    a[0] = sc.base + TV_ADD; a[1] = data; a[2] = ms; a[3] = sc.base + SC_ARGS + 32;
    snprintf((char *)(a + 4), 16, "%d km/h", kmh);
    if (sc_call(TV_CAVE, a, r)) return;
    if (!tv.shown++) logmsg("OK", "speed on the TV: asked for (%d km/h, line %u)", kmh, (uint32_t)r[0]);
}
