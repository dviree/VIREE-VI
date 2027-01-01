/* main.c -- VIREE VI: the patches of src/PPSA38500.xml as a PS5 payload,
 * plus a Markov weather controller.
 *
 * - Waits for PPSA38500, reads /data/viree_vi/config.txt (created with
 *   defaults on first run) and writes the enabled XML patches into the game.
 * - Markov weather (weather_markov=1): installs a small mailbox cave on the
 *   weather update (same mechanism as ViceTuner's weather_fix, hardware-
 *   confirmed) and every weather_interval_min minutes moves to the next weather
 *   cycle (Sunny, Rain, Fog, Storm) by a Markov chain. It respects mission and
 *   script weather, and re-asserts the cycle (3 tries, 15 s apart) if the game
 *   overrides it.
 * - Real Snow (weather_snow=1, snow_intensity 1..3): snowfall, snow on the ground
 *   and snow weather FX, ported from GTAVI CustomPatch v1.6.0-test (snow.h).
 * - Auto update (auto_update=1) through itsPLK's PS5 Payload Manager Payload API (update.h).
 * Core I/O (core/) is from GTAVI CustomPatch by Pouyatalebian; ptwalk.c is GPL-3.0 (THIRD_PARTY_NOTICES.md). */
#define _DEFAULT_SOURCE
#include "core/ps5_sys.h"
#include "core/logrot.h"
#include "core/proc_io.h"
#include "core/ptwalk.h"
#include "patches.h"
#include "patches_b3.h"

#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/types.h>
#ifndef HOST_TEST
#include <ps5/kernel.h>
#endif

#ifndef XP_VERSION
#define XP_VERSION     "dev" /* set by the release build: make XP_VERSION=1.0.5 */
#endif
#define XP_TITLE       "PPSA38500"
#define XP_DATA_DIR    "/data/viree_vi"
#define XP_OLD_DIR     "/data/gtavi_xml" /* the name up to v2.0.1 */
#ifndef XP_POLICE_LOG
#define XP_POLICE_LOG  XP_DATA_DIR "/police.log" /* only added to: no restart takes it away */
#endif
#ifndef XP_LOG_PATH
#define XP_LOG_PATH    XP_DATA_DIR "/viree_vi.log"
#endif
#ifndef XP_CONFIG_PATH
#define XP_CONFIG_PATH XP_DATA_DIR "/config.txt"
#endif
#define XP_LOCK_PORT   47981
#ifndef XP_FG_WAIT_MS
#define XP_FG_WAIT_MS  45000ul
#endif
#define XP_SNOW_DELAY_MS 20000ul

/* Cave area of the XML (RVA): a cave line is only written over 0x00/0xCC. */
#define XP_CAVE_LO 0x08f692dcu
#define XP_CAVE_HI 0x08f6c000u

static volatile sig_atomic_t g_running = 1;
static void on_sig(int sig) { (void)sig; g_running = 0; }

/* ------------------------------------------------------------------ config */

static uint8_t  g_on[XP_GROUP_COUNT];
static uint32_t g_markov = 0, g_interval_min = 10, g_seed = 0;
/* Weather presets (name, weather-type hash), as in GTAVI CustomPatch v1.6.0-test. */
#define WXP_N 13
static const struct { const char *name; uint32_t hash; } WXP[WXP_N] = {
    { "sunny",         0x614a1f91u }, { "clouds",       0x30fdaf5cu }, { "overcast",  0xbb898d2du },
    { "dark_overcast", 0x19d4f1d9u }, { "misty",        0x5974e8e5u }, { "fog",       0xd61bde01u },
    { "drizzle",       0x995c7f44u }, { "shower",       0xe72679d5u }, { "rain",      0x54a69840u },
    { "thunder",       0xb677829fu }, { "thunderstorm", 0x7c1c4a13u }, { "hurricane", 0x320d0951u },
    { "sandstorm",     0xb17f6111u },
};
enum { WXP_SUNNY = 0, WXP_FOG = 5, WXP_RAIN = 8, WXP_THUNDERSTORM = 10 };
/* weather_lock: 0 = off (Markov chooses), 1..13 = WXP[lock - 1] */
static uint32_t g_wx_lock = 0;
/* weather_hold_hours: game hours each weather lasts (game clock); 0 = use weather_interval_min (real minutes) */
static uint32_t g_hold_h = 48;
/* u32 0..23, the game clock hour (from GTAVI CustomPatch). Newer build: worked out from the data around it, which
 * moved by the same amount on both sides; only read, and a value above 23 falls back to real minutes */
#define WX_CLOCK_STILL_MS 600000ul /* no hour change for this long = the clock can't be trusted */
/* game clock: i32 weekday, day, month 0-11, year, hour, minute, second, ms (address and layout: Leonida Enhanced Edition) */
#define WX_CLOCK_RVA (B3 ? 0x0dc08a20u : 0x0dcec6d0u)
static const char *wx_lock_name(uint32_t l) { return l && l <= WXP_N ? WXP[l - 1].name : "off"; }
static uint32_t wx_lock_parse(const char *q) {
    char w[24]; size_t n = 0;
    while (*q == ' ' || *q == '\t') q++;
    while (n < sizeof(w) - 1 && q[n] && q[n] != ' ' && q[n] != '\t' && q[n] != '\r' && q[n] != '\n' && q[n] != '#') {
        w[n] = (char)(q[n] >= 'A' && q[n] <= 'Z' ? q[n] + 32 : q[n]); n++;
    }
    w[n] = 0;
    if (!strcmp(w, "storm")) return WXP_THUNDERSTORM + 1;
    for (uint32_t i = 0; i < WXP_N; i++) if (!strcmp(w, WXP[i].name)) return i + 1;
    uint32_t v = (uint32_t)strtoul(w, NULL, 10);
    return v <= WXP_N ? v : 0;
}
/* Real Snow: on, level 3 (heavy) */
static uint32_t g_snow = 1, g_snow_lv = 3;
/* rain_fix (rain.h) on, water_sun_fix (water_sun.h) off */
static uint32_t g_focus; /* max_focus_save (focus.h): writes the level in the save, so off by default */
static uint32_t g_rain = 1, g_water = 0, g_stuck = 1; /* g_stuck: leonida_weather_fix (stuck.h) */
/* extras.h: coke_baggie, manifesticks, heavy_thunder, on */
static uint32_t g_baggie = 1, g_sticks = 1, g_thunder = 1;
/* calls.h: Auto Drive's type (calm, fast, aggressive, offroad) and km/h */
static uint32_t g_semi; /* Semi Auto Drive: calls.h, se_look */
static uint32_t g_ad_type = 10 /* AD_RACING */, g_ad_kmh = 90, g_tx_flags = 0x110003, g_tx_kmh = 180; /* tx: the game's own driver in a hurry */
static uint32_t g_sprint = 1; /* sprint.h */
static uint32_t g_speedo = 1; /* speedo.h: speedometer, on until the user turns it off */
static uint32_t g_hotel = 1, g_flash = 2; /* trip.h: hotel_travel; auto_flash: 0 no, 1 the headlights, 2 the indicators too */
/* helps.h: page Car, Driving help; the order is the web page's */
static uint32_t g_launch = 1, g_corner = 1, g_bikes, g_wet = 1, g_power, g_strong, g_tyres, g_belt = 1, g_ind = 1, g_bend = 1, g_tc, g_sc, g_brakes, g_lc, g_revs = 1, g_times, g_back, g_tail, g_gear, g_grip, g_topup, g_max, g_dirt, g_lock, g_slide, g_stick = 1;
#define HP_N 26
static const struct { const char *key; uint32_t *v, most, own; const char *what; } HP_CFG[HP_N] = {
    { "steady_launch", &g_launch, 2, 1, "steady launches: 0 = off, 1 = light, 2 = strong" }, { "steady_corner", &g_corner, 2, 1, "steady cornering: 0 = off, 1 = light, 2 = strong" },
    { "steady_bikes", &g_bikes, 1, 0, "1 = motorcycles too, half the push" }, { "steady_rain", &g_wet, 1, 1, "1 = up to half as much again in the rain" },
    { "engine_power", &g_power, 5, 0, "0 = the game's own, 1 = x1.25, 2 = x1.5, 3 = x2, 4 = x3, 5 = x5" }, { "sturdy_vehicle", &g_strong, 1, 0, "1 = axles hold, wheels stay on, the engine does not wear out" },
    { "tyres_never_burst", &g_tyres, 1, 0, "1 = bullets and kerbs leave the tyres whole" }, { "seatbelt", &g_belt, 1, 1, "1 = never thrown off a bike or out through the windscreen" },
    { "auto_indicators", &g_ind, 1, 1, "1 = our own driver signals turns and lane changes" },
    { "brake_for_bends", &g_bend, 2, 1, "brakes for you before bends, along a race's course or the way to your waypoint: 0 = off, 1 = light, 2 = strong" },
    { "traction_control", &g_tc, 2, 0, "less engine power while the wheels spin: 0 = off, 1 = normal, 2 = sport (lets it spin more)" },
    { "stability_control", &g_sc, 2, 0, "less engine power while the car slides: 0 = off, 1 = normal (from 5 degrees), 2 = sport (from 9)" },
    { "brake_strength", &g_brakes, 5, 0, "0 = the car's own, 1 = x1.25, 2 = x1.5, 3 = x2, 4 = x2.5, 5 = x3" },
    { "launch_control", &g_lc, 1, 0, "1 = hold L2 and R2 at a standstill: the revs are held; let go of L2 to go" },
    { "launch_revs", &g_revs, 3, 1, "held at: 0 = 45, 1 = 60, 2 = 75, 3 = 90 % of the fastest the engine turns" },
    { "driving_times", &g_times, 1, 0, "1 = a notification with the time of each launch and each stop from over 95 km/h" },
    { "fast_reverse", &g_back, 2, 0, "you reverse faster: 0 = the car's own, 1 = up to about 60 km/h, 2 = up to about 90" },
    { "catch_slides", &g_tail, 2, 0, "when the back of the car slides out it is pushed back in: 0 = off, 1 = light, 2 = strong" },
    { "gearbox", &g_gear, 1, 0, "0 = the car's own, 1 = sport: each gear is held longer, the more throttle the longer" },
    { "grip", &g_grip, 3, 0, "0 = the car's own, 1 = x1.5, 2 = x2, 3 = x3: the car is pressed onto the road, the faster the more" },
    { "top_speed", &g_topup, 4, 0, "0 = the car's own, 1 = 10, 2 = 20, 3 = 30, 4 = 40 % more" },
    { "max_performance", &g_max, 1, 0, "1 = engine x5, 40 % more top speed, grip and brakes x3, sturdy, tyres that never burst, whatever is set above" },
    { "grip_offroad", &g_dirt, 3, 0, "the same beside the road: 0 = the car's own, 1 = x1.5, 2 = x2, 3 = x3" },
    { "steering_lock", &g_lock, 3, 0, "how far the front wheels turn while you drive (handling.h): 0 = the car's own, 1 = x0.75 (calmer), 2 = x1.25, 3 = x1.5" },
    { "slide_grip", &g_slide, 3, 0, "what the tyres still hold when they slide: 0 = the car's own, 1 = x1.25, 2 = x1.5, 3 = x2" },
    { "stick_to_ground", &g_stick, 2, 1, "the car is pressed down over crests and right after its wheels came off, for you and for Auto Drive: 0 = off, 1 = light, 2 = strong" } };
/* own/nitro.h: what belongs to Auto Drive in a race, set on the page Race */
static uint32_t g_jn = 1, g_le_kmh = 180, g_le_style, g_le_nitro = 1, g_nitrous /* leon.h */, g_ai_slide = 1; /* handling.h */
#define RA_N 6
/* what counts: Max Performance leaves the settings themselves as they are */
#define MX_POWER (g_max ? 5u : g_power)
#define MX_BRAKES (g_max ? 5u : g_brakes)
#define MX_GRIP (g_max ? 3u : g_grip)
#define MX_DIRT (g_max ? 3u : g_dirt)
#define MX_TOP (g_max ? 4u : g_topup)
#define MX_STRONG (g_max || g_strong)
#define MX_TYRES (g_max || g_tyres)
static const struct { const char *key; uint32_t *v, least, most, own; const char *what; } RA_CFG[RA_N] = {
    { "partner_nitro", &g_jn, 0, 1, 1, "1 = Partner Drive (Sped-up) uses nitrous on straights and to overtake" },
    { "leonida_speed", &g_le_kmh, 40, 432, 180, "driving type Leonida: km/h" }, { "leonida_style", &g_le_style, 0, 2, 0, "how it drives: 0 = by the rules, 1 = hurried, through red lights, 2 = as Partner Drive" },
    { "leonida_nitro", &g_le_nitro, 0, 1, 1, "1 = it uses nitrous on straights" }, { "unlimited_nitrous", &g_nitrous, 0, 1, 0, "1 = the vehicle you drive has nitrous, and it never runs out" },
    { "auto_slide_grip", &g_ai_slide, 0, 1, 1, "1 = the car slides less, for you and for Auto Drive (slide grip x1.5 at least)" } };
static uint32_t ra_in(int i, uint32_t v) { return v < RA_CFG[i].least || v > RA_CFG[i].most ? RA_CFG[i].own : v; }
static uint32_t g_fair = 1; /* rubber.h: the others in a race get no help */
static uint32_t g_racer = 3; /* calls.h, RP: who drives the race: RP_RACER, Race AI, and nobody else to choose (the user, 2026-12-30) */
static uint32_t g_rival = 1; /* rubber.h: how fast they may be: 0 very easy, 1 easy, 2 medium, 3 normal, 4 hard (easy: the user, 2026-12-29) */
static uint32_t g_flee; /* Auto Drive drives away from the police by itself when there are stars. Always 0: out of Drive at the user's wish (2026-12-30), Flee the Cops is a button. Its key stays: the apps ask for it */
static uint32_t g_phone = 1; /* phone.h: phone_menu: VIREE VI in the game's phone, in the place of News */
static uint32_t g_cine = 1; /* cine.h: cinematic_drive: 0 no, 1 a fourth speed, 2 in place of the game's */
static uint32_t g_quiet = 0; /* siren.h: quiet_siren */
static uint32_t g_way = 1; /* traffic makes way: 0 never, 1 Auto Drive, 2 the player's own driving too */
/* the police after the player at 250 km/h: read on the console, v2.0.56 */
#define PL_MEASURED() (g_pl_flags = 0x170214u, g_pl_kmh = 250, g_pl_race = 1)
static uint32_t g_pl_flags = 0x170214u, g_pl_kmh = 250, g_pl_race = 1;
static int ad_type(const char *s);
static uint32_t ad_pick(int t);
static const char *ad_key(uint32_t t);
/* auto update through Payload Manager */
static uint32_t g_auto_update = 1;
/* Custom radio (radio.h): on, volume 0..100, mode 0 = in vehicles only, 1 = always */
static uint32_t g_radio = 1, g_radio_vol = 70, g_radio_mode = 0;
static uint32_t rd_had_shuffle(void); /* radio.h */
static uint32_t g_shuffle = 1; /* radio_shuffle: the songs of a playlist in a random order */
/* radio_station: the music as a station on the radio wheel (station.h), on */
static uint32_t g_station = 1;
/* pro_auto: on a PS5 Pro the PSSR sky flash fix is applied too (fg.h xp_is_pro) */
static uint32_t g_pro_auto = 1;
static uint32_t g_fg_hide = 1; /* fgng_hidden: fg.h, fg_hide */
static int xp_is_pro(void);
/* 1 while FGNG (ps5-fg-ng.elf) runs beside this ELF (fg.h) */
static int g_fg_on;
/* web UI (web.h) */
static uint32_t g_web = 1;
/* config.txt is also written by the web UI thread */
static pthread_mutex_t g_cfg_mx = PTHREAD_MUTEX_INITIALIZER;
/* 1 while snow is written into the game: Markov weather waits (a weather change then crashed the game) */
static int g_snow_live;
/* Game build of the attached game (xp_build_detect): 2 = the build this ELF was made for, 3 = the newer update,
 * 0 = not known (nothing is written). */
static int g_build;
#define B3 (g_build == 3)
/* Full version of the running game from its param.json, for the log and the web UI only; "" = not readable */
static char g_game_ver[16];

/* Default on: the user's own PS Patch System settings (screenshots 2026-12-19). */
static const char *const DEFAULT_ON[] = {
    "remove_regional_censorship", "autosave_every_5_minutes",
    "close_game_fix", "remote_play_vibration_fix", "skip_intro_logos",
    "no_dark_edges", "no_motion_blur", "no_depth_of_field", "no_vignette",
    "max_relationship", "max_criminal_profile", "smooth_steering", NULL
};

/* Pairs that must not be on together (shared bytes or shared hook). */
static const char *const EXCLUSIVE[][2] = {
    { "sky_and_side_lighting_fix", "no_dark_edges" },
};

static int group_index(const char *key) {
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++)
        if (!strcmp(XP_GROUPS[i].key, key))
            return (int)i;
    return -1;
}

static void config_defaults(void) {
    memset(g_on, 0, sizeof(g_on));
    for (int i = 0; DEFAULT_ON[i]; i++) {
        int g = group_index(DEFAULT_ON[i]);
        if (g >= 0) g_on[g] = 1;
    }
    g_markov = 0; g_interval_min = 10; g_seed = 0; g_wx_lock = 0; g_hold_h = 48;
    g_snow = 1; g_snow_lv = 3;
    g_focus = 0;
    g_rain = 1; g_water = 0; g_stuck = 1;
    g_baggie = 1; g_sticks = 1; g_thunder = 1;
    g_ad_type = ad_pick(-1); g_semi = 0; g_ad_kmh = 90; g_tx_flags = 0x110003; g_tx_kmh = 180; PL_MEASURED(); g_quiet = 0; g_cine = 1; g_phone = 1; g_way = 1; g_flee = 0; g_fair = 1; g_rival = 1; g_racer = 3; g_speedo = 1; g_sprint = 1; g_hotel = 1; g_flash = 2;
    for (int i = 0; i < HP_N; i++) *HP_CFG[i].v = HP_CFG[i].own;
    for (int i = 0; i < RA_N; i++) *RA_CFG[i].v = RA_CFG[i].own;
    g_auto_update = 1;
    g_radio = 1; g_radio_vol = 70; g_radio_mode = 0; g_station = 1; g_shuffle = 1;
    g_web = 1;
    g_pro_auto = 1; g_fg_hide = 1;
}

/* the page Car, Cheats: all off until the user turns them on (the user, 2026-12-30) */
#define SPEEDO_LINE "# the speed in km/h beside the minimap is on until you turn it off"
#define CHEATS_LINE "# the car's cheats are off until you turn them on"
static uint32_t *const CHEATS[] = { &g_power, &g_topup, &g_grip, &g_dirt, &g_brakes, &g_strong, &g_tyres, &g_nitrous, &g_max };

static int config_save(void) {
    pthread_mutex_lock(&g_cfg_mx);
    FILE *f = fopen(XP_CONFIG_PATH, "w");
    if (!f) { pthread_mutex_unlock(&g_cfg_mx); return -1; }
    fprintf(f, "# VIREE VI v" XP_VERSION " -- 1 = on, 0 = off. Restart the game after a change.\n"
               "# sky_and_side_lighting_fix or no_dark_edges, not both.\n\n");
    fprintf(f, "# --- Markov weather: this ELF chooses the weather instead of the game ---\nweather_markov=%u\nweather_interval_min=%u\n"
               "# 0 = random seed every game start\nweather_seed=%u\n"
               "# weather_lock: off = Markov chooses; or always one weather: sunny clouds overcast dark_overcast misty fog\n"
               "#   drizzle shower rain thunder thunderstorm (storm) hurricane sandstorm. Can be changed while playing.\n"
               "weather_lock=%s\n"
               "# weather_hold_hours: each weather lasts this many hours on the game clock (1..240); 0 = weather_interval_min real minutes\n"
               "weather_hold_hours=%u\n\n# --- XML patches ---\n",
            g_markov, g_interval_min, g_seed, wx_lock_name(g_wx_lock), g_hold_h);
    fprintf(f, "# --- Real Snow (from GTAVI CustomPatch v1.6.0-test) ---\n"
               "# weather_snow: snowfall, snow on the ground and snow weather FX; 1 = on, 0 = off (can be changed while playing)\n"
               "weather_snow=%u\n# snow_intensity: 1 = light, 2 = normal, 3 = heavy\nsnow_intensity=%u\n\n",
            g_snow, g_snow_lv);
    fprintf(f, "# --- Weather fix and Rain fix (Leonida Enhanced Edition), Water Sun Fix (Diner0l); can be changed while playing ---\n"
               "# leonida_weather_fix: 1 = weather a mission left stuck is let go, the season follows the story (rests while\n"
               "# weather_markov or weather_lock choose the weather)\nleonida_weather_fix=%u\n"
               "# rain_fix: 1 = rain days really rain (the seasons' rain weather has no rain clouds in the game)\n"
               "rain_fix=%u\n# water_sun_fix: 1 = the sun's path on water dims when clouds cover the sun (takes a minute or so to show)\n"
               "water_sun_fix=%u\n\n", g_stuck, g_rain, g_water);
    fprintf(f, "# --- From Leonida Enhanced Edition 3.1.0, newer game update only; can be changed while playing ---\n"
               "# coke_baggie: 1 = a used Coke Baggie works; needs remove_regional_censorship=1. A save loaded while the items are hidden loses them\ncoke_baggie=%u\n"
               "# manifesticks: 1 = Basic Beach and The Lock Box sell the Vitality and the Pure Manifestick, $5 each; needs remove_regional_censorship=1\nmanifesticks=%u\n"
               "# heavy_thunder: 1 = heavier rain in thunderstorms, also for weather_lock=thunderstorm\nheavy_thunder=%u\n\n", g_baggie, g_sticks, g_thunder);
    fprintf(f, "# --- Auto Drive (Kerosene), started on the web page ---\n# autodrive_type: racing (AutoDrive 2.0), partner (Partner Drive, Sped-up) or leonida\nautodrive_type=%s\n"
               "# autodrive_speed: 30 to 200 km/h\nautodrive_speed=%u\n# read from the game's own driver (button on the web page), for autodrive_type=driver\n"
               "driver_style=%u\ndriver_speed=%u\n# read from the police (button on the web page), for autodrive_type=police; 0 = not yet\n"
               "police_style=%u\npolice_speed=%u\npolice_race=%u\n# give_way: the traffic makes way for you. 0 = no, 1 = while Auto Drive drives (not calm), 2 = also when you drive\ngive_way=%u\n"
               "# police_evasion: always 0: only the button Flee the Cops drives away from the police\npolice_evasion=%u\n"
               "# fair_races: 1 = the others in a race get no help from the game (no rubber banding)\nfair_races=%u\n"
               "# race_difficulty: how fast the others in a race are. 0 very easy, 1 easy, 2 medium, 3 normal, 4 hard; all but 3 turn the rubber banding off too\nrace_difficulty=%u\n"
               "# race_driver: always 3: the rivals' own driving\nrace_driver=%u\n"
               "# auto_flash: flash at the car ahead when the traffic is to make way. 0 = no, 1 = the headlights, 2 = the indicators too\nauto_flash=%u\n"
               "# quiet_siren: 1 = when the traffic is to make way your car counts as one with its siren on, without sound or lights (the game's own way)\nquiet_siren=%u\n"
               "# cinematic_drive: the game's own auto drive in the cinematic camera. 0 = as it is, 1 = R2 after Speed 3 gives Partner Drive (Sped-up), 2 = that at once\ncinematic_drive=%u\n\n"
               "# phone_menu: VIREE VI in the game's phone, in the place of News: 1 = yes, 0 = no\nphone_menu=%u\n"
               "# semi_auto_drive: 1 = you can help Auto Drive with the stick and the triggers without ending it\nsemi_auto_drive=%u\n\n", ad_key(g_ad_type), g_ad_kmh, g_tx_flags, g_tx_kmh, g_pl_flags, g_pl_kmh, g_pl_race, g_way, g_flee, g_fair, g_rival, g_racer, g_flash, g_quiet, g_cine, g_phone, g_semi);
    fprintf(f, "# auto_update: 1 = update this ELF through Payload Manager (Payload API) when it was installed from our source: at start, after a game, every 10 min\n"
               "auto_update=%u\n\n", g_auto_update);
    fprintf(f, "# --- Custom radio (VI-Patch's radio player): your music from /data/vi-patch/radio/ or USB:/radio/ ---\n"
               "# custom_radio: 1 = play it (starts 15 s after the game); set the game radio to Off while it plays\n"
               "custom_radio=%u\n# radio_volume: 0..100\nradio_volume=%u\n"
               "# radio_mode: car = only in vehicles, always = everywhere\nradio_mode=%s\n"
               "# radio_station: 1 = your music as a station on the car radio's wheel, always on unless you turn it off (needs custom_radio=1, radio_mode is not used)\n"
               "radio_station=%u\n"
               "# radio_shuffle: 1 = the songs of a playlist (a folder) in a random order, 0 = by name\nradio_shuffle=%u\n"
               "# web_ui: 1 = settings, radio and log on http://<PS5 IP>:4206/\nweb_ui=%u\n\n",
            g_radio, g_radio_vol, g_radio_mode ? "always" : "car", g_station, g_shuffle, g_web);
    fprintf(f, "# --- FGNG (ps5-fg-ng.elf), its own payload: while it runs, our patches go in through it at the\n"
               "# game's start ---\n"
               "# pro_auto: 1 = on a PS5 Pro the PSSR sky flash fix is applied too\n"
               "pro_auto=%u\n"
               "# fgng_hidden: 1 = FGNG's QR code and its tabs in the game's Settings are off; its settings are on http://<PS5 IP>:8111/\nfgng_hidden=%u\n\n", g_pro_auto, g_fg_hide);
    fprintf(f, "# max_focus_save: 1 = Focus 4/4 for Jason and Lucia in the stats menu; the game saves it. 0 = your own level (kept\n"
               "# in max_focus_backup.txt) is put back, while playing or about two minutes after the next game start; then save\nmax_focus_save=%u\n\n", g_focus);
    fprintf(f, "# sprint_indoors: 1 = run in hotels, safe houses and shops (newer game update)\nsprint_indoors=%u\n"
               "# hotel_travel: 1 = fast travel into and out of three hotels, with the D-pad at their doors (newer game update)\nhotel_travel=%u\n"
               SPEEDO_LINE "\n# speedometer: 1 = the speed beside the minimap while you drive (newer game update)\nspeedometer=%u\n\n", g_sprint, g_hotel, g_speedo);
    fprintf(f, "# --- the vehicle you drive, after better-driving (newer game update) ---\n" CHEATS_LINE "\n");
    for (int i = 0; i < HP_N; i++) fprintf(f, "# %s\n%s=%u\n", HP_CFG[i].what, HP_CFG[i].key, *HP_CFG[i].v);
    for (int i = 0; i < RA_N; i++) fprintf(f, "# %s\n%s=%u\n", RA_CFG[i].what, RA_CFG[i].key, *RA_CFG[i].v);
    fputc('\n', f);
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++)
        fprintf(f, "# %s\n%s=%u\n", XP_GROUPS[i].name, XP_GROUPS[i].key, g_on[i]);
    fclose(f);
    pthread_mutex_unlock(&g_cfg_mx);
    return 0;
}

static int help_key(const char *key, uint32_t v) {
    for (int i = 0; i < RA_N; i++) if (!strcmp(key, RA_CFG[i].key)) { *RA_CFG[i].v = ra_in(i, v); return 1; }
    for (int i = 0; i < HP_N; i++) if (!strcmp(key, HP_CFG[i].key)) { *HP_CFG[i].v = v <= HP_CFG[i].most ? v : HP_CFG[i].own; return 1; }
    return 0;
}
static int config_load(void) {
    char line[256];
    FILE *f = fopen(XP_CONFIG_PATH, "r");
    int missing = (int)XP_GROUP_COUNT + 57 + RA_N, old_keys = 0, seen_wf = 0, old_st = 0, cheats = 0, speedo = 0, shuf = 0;
    if (!f) return -1;
    config_defaults();
    while (fgets(line, sizeof(line), f)) {
        char *eq, *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (strstr(p, "radio's wheel (test;")) old_st = 1; /* written up to v2.0.16 */
        if (!strncmp(p, CHEATS_LINE, sizeof CHEATS_LINE - 1)) cheats = 1;
        if (!strncmp(p, SPEEDO_LINE, sizeof SPEEDO_LINE - 1)) speedo = 1;
        if (*p == '#' || !(eq = strchr(p, '='))) continue;
        *eq = 0;
        for (char *e = eq - 1; e >= p && (*e == ' ' || *e == '\t'); e--) *e = 0;
        uint32_t v = (uint32_t)strtoul(eq + 1, NULL, 10);
        if (!strcmp(p, "weather_markov")) { g_markov = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "weather_interval_min")) { g_interval_min = v < 1 ? 1 : (v > 120 ? 120 : v); missing--; }
        else if (!strcmp(p, "weather_seed")) { g_seed = v; missing--; }
        else if (!strcmp(p, "weather_hold_hours")) { g_hold_h = v > 240 ? 240 : v; missing--; }
        else if (!strcmp(p, "weather_lock")) { g_wx_lock = wx_lock_parse(eq + 1); missing--; }
        else if (!strcmp(p, "auto_update")) { g_auto_update = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "custom_radio")) { g_radio = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "radio_volume")) { g_radio_vol = v > 100 ? 100 : v; missing--; }
        else if (!strcmp(p, "radio_mode")) { g_radio_mode = strstr(eq + 1, "always") != NULL; missing--; }
        else if (!strcmp(p, "radio_shuffle")) { g_shuffle = v ? 1 : 0; shuf = 1; missing--; }
        else if (!strcmp(p, "radio_station")) { g_station = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "web_ui")) { g_web = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "frame_gen")) { } /* old key: no frame generation in this ELF any more */
        else if (!strcmp(p, "fgng_hidden")) { g_fg_hide = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "pro_auto")) { g_pro_auto = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "weather_snow")) { g_snow = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "snow_intensity")) { g_snow_lv = v >= 1 && v <= 3 ? v : 2; missing--; }
        else if (!strcmp(p, "rain_fix")) { g_rain = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "no_yellow_tint")) old_keys = 1; /* was in v2.0.24 and v2.0.25: out of the file */
        else if (!strcmp(p, "coke_baggie")) { g_baggie = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "manifesticks")) { g_sticks = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "heavy_thunder")) { g_thunder = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "water_sun_fix")) { g_water = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "autodrive_type")) { g_ad_type = ad_pick(ad_type(eq + 1)); missing--; }
        else if (!strcmp(p, "autodrive_speed")) { g_ad_kmh = v < 30 ? 30 : v > 200 ? 200 : v; missing--; }
        else if (!strcmp(p, "driver_style")) { g_tx_flags = v & ~0x40000000u; if (!g_tx_flags || g_tx_flags & 16384) g_tx_flags = 0x110003; missing--; }
        else if (!strcmp(p, "fair_races")) { g_fair = v != 0; missing--; }
        else if (!strcmp(p, "race_difficulty")) { g_rival = v > 4 ? 1 : v; missing--; }
        else if (!strcmp(p, "race_driver")) { g_racer = 3; missing--; }
        else if (!strcmp(p, "semi_auto_drive")) { g_semi = v != 0; missing--; }
        else if (!strcmp(p, "police_evasion")) { g_flee = 0; missing--; }
        else if (!strcmp(p, "give_way")) { g_way = v > 2 ? 2 : v; missing--; }
        else if (!strcmp(p, "police_style")) { g_pl_flags = v & ~0x40000000u; missing--; }
        else if (!strcmp(p, "police_speed")) { g_pl_kmh = v < 54 ? 54 : v > 250 ? 250 : v; missing--; }
        else if (!strcmp(p, "police_race")) { g_pl_race = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "driver_speed")) { g_tx_kmh = v < 11 ? 180 : v > 540 ? 540 : v; missing--; }
        else if (!strcmp(p, "refresh_hz") || !strcmp(p, "fps") || !strcmp(p, "res_pct") || !strcmp(p, "max_stats") ||
                 !strcmp(p, "max_strength") || !strcmp(p, "max_cardio") ||
                 !strcmp(p, "weather_fix") || !strcmp(p, "weather_fix_classic")) old_keys = 1; /* gone: the file is written again without them */
        else if (help_key(p, v)) missing--;
        else if (!strcmp(p, "hotel_travel")) { g_hotel = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "phone_menu")) { g_phone = v != 0; missing--; }
        else if (!strcmp(p, "cinematic_drive")) { g_cine = v <= 2 ? v : 1; missing--; }
        else if (!strcmp(p, "quiet_siren")) { g_quiet = v == 1; missing--; }
        else if (!strcmp(p, "auto_flash")) { g_flash = v <= 2 ? v : 2; missing--; }
        else if (!strcmp(p, "speedometer")) { g_speedo = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "sprint_indoors")) { g_sprint = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "max_focus_save")) { g_focus = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "leonida_weather_fix")) { g_stuck = v ? 1 : 0; seen_wf = 1; missing--; }
        else if (!strncmp(p, "race_assist", 11) || !strcmp(p, "race_advantage")) old_keys = 1; /* taken out in v2.0.116 */
        else { int g = group_index(p); if (g >= 0) { g_on[g] = v ? 1 : 0; missing--; } }
    }
    fclose(f);
    if (!g_pl_flags) PL_MEASURED(); /* a file from before it was known */
    /* a config from before leonida_weather_fix: Markov was on by default there and would keep the fix resting */
    if (!seen_wf && g_markov) { g_markov = 0; logmsg("INFO", "weather_markov=0: Leonida's weather fix is the default now (set it to 1 again if you want it)"); }
    if (!shuf) g_shuffle = rd_had_shuffle(); /* a config.txt from before it */
    /* up to v2.0.16 the ELF itself wrote radio_station=0 when the game ended early: on again, once */
    /* a file from up to v2.0.130: what was on there goes off, once */
    if (!speedo) { /* up to v2.0.139 it was written as 0 without anybody having chosen that */
        g_speedo = 1; old_keys = 1;
        logmsg("INFO", "speedometer: km/h beside the minimap is on by default now (page Game turns it off)");
    }
    if (!cheats) {
        int on = 0;
        for (unsigned i = 0; i < sizeof CHEATS / sizeof *CHEATS; i++) { on += *CHEATS[i] != 0; *CHEATS[i] = 0; }
        if (on) logmsg("INFO", "the car's cheats: %d were on, all off now: turn on what you want (page Car, Cheats)", on);
        old_keys = 1;
    }
    if (old_st) {
        if (!g_station) { g_station = 1; logmsg("INFO", "radio_station=1: always on by default now (turn it off in the web UI if you don't want it)"); }
        old_keys = 1;
    }
    if (missing > 0 || old_keys) config_save(); /* add keys of new patches */
    return 0;
}

/* ----------------------------------------------------------------- patches */

static int all_byte(const uint8_t *b, uint32_t n, uint8_t v) {
    for (uint32_t i = 0; i < n; i++) if (b[i] != v) return 0;
    return 1;
}

/* What became of each patch at the last attach, for the web UI (/api/patches). */
enum { PS_OFF, PS_ON, PS_SKIP };
struct patch_state { uint8_t st; const char *why, *with; }; /* why: read busy code write unmapped conflict pro */
static struct patch_state g_ps[XP_GROUP_COUNT];
static const char *g_why = ""; /* set where apply_group / apply_group3 give up */

/* 1 applied, 2 already, 0 skipped */
static int apply_group(uint32_t pid, uint64_t base, const struct xp_group *g) {
    uint8_t cur[2048];
    int already = 1;
    for (uint32_t i = 0; i < g->count; i++) {
        const struct xp_line *l = &g->lines[i];
        if (l->len > sizeof(cur) || proc_read(pid, base + l->rva, cur, l->len)) {
            logmsg("WARN", "patch=%s RVA=0x%08x read failed: SKIPPED", g->key, l->rva);
            g_why = "read";
            return 0;
        }
        if (!memcmp(cur, l->data, l->len)) continue;
        already = 0;
        if (l->rva >= XP_CAVE_LO && l->rva < XP_CAVE_HI &&
            !all_byte(cur, l->len, 0x00) && !all_byte(cur, l->len, 0xcc)) {
            logmsg("WARN", "patch=%s cave 0x%08x busy (another mod? there: %02x%02x%02x%02x%02x%02x%02x%02x): SKIPPED", g->key, l->rva,
                   cur[0], cur[1], cur[2], cur[3], cur[4], cur[5], cur[6], cur[7]);
            g_why = "busy";
            return 0;
        }
    }
    if (already) return 2;
    for (uint32_t i = 0; i < g->count; i++) {
        const struct xp_line *l = &g->lines[i];
        if (proc_write(pid, base + l->rva, l->data, l->len) ||
            proc_read(pid, base + l->rva, cur, l->len) || memcmp(cur, l->data, l->len)) {
            logmsg("WARN", "patch=%s RVA=0x%08x write failed", g->key, l->rva);
            g_why = "write";
            return 0;
        }
    }
    return 1;
}

/* the patches that go in: g_on, then the exclusive pairs and pro_auto; log = say why; ps (may be NULL) =
 * the same for the web UI */
static void effective_from(const uint8_t *cfg_on, int pro_auto, uint8_t on[XP_GROUP_COUNT], int log, struct patch_state *ps) {
    if (ps) memset(ps, 0, sizeof(*ps) * XP_GROUP_COUNT);
    memcpy(on, cfg_on, XP_GROUP_COUNT);
    for (unsigned e = 0; e < sizeof(EXCLUSIVE) / sizeof(EXCLUSIVE[0]); e++) {
        int a = group_index(EXCLUSIVE[e][0]), b = group_index(EXCLUSIVE[e][1]);
        if (a >= 0 && b >= 0 && on[a] && on[b]) {
            if (log) logmsg("WARN", "%s and %s are both on: %s SKIPPED", EXCLUSIVE[e][0], EXCLUSIVE[e][1], EXCLUSIVE[e][1]);
            on[b] = 0;
            if (ps) ps[b] = (struct patch_state){ PS_SKIP, "conflict", EXCLUSIVE[e][0] };
        }
    }
    int sky = group_index("pssr_sky_flash_fix_ps5_pro");
    if (pro_auto && sky >= 0 && !on[sky] && xp_is_pro() == 1) {
        if (log) logmsg("INFO", "PS5 Pro: pssr_sky_flash_fix_ps5_pro on (pro_auto=1)");
        on[sky] = 1;
        if (ps) ps[sky].why = "pro";
    }
}

static void effective_on(uint8_t on[XP_GROUP_COUNT], int log, struct patch_state *ps) {
    effective_from(g_on, (int)g_pro_auto, on, log, ps);
}

/* ------------------------------------------------------------ game build */

/* mov [r15+0x130],1.0f / mov [rbp-0x48],FLAGS / mov qword [rbp-0x5c],0: immediates only, the same bytes in both
 * builds (Maksio2019/gta6-sky-fix-pssr); byte 14 is the PSSR flag a patch may have set to 03 */
static const uint8_t XP_SITE[26] = { 0x41,0xc7,0x87,0x30,0x01,0x00,0x00,0x00,0x00,0x80,0x3f, 0xc7,0x45,0xb8,0x01,0x00,
                                     0x00,0x00, 0x48,0xc7,0x45,0xa4,0x00,0x00,0x00,0x00 };
/* the newer build: unpatched code at the entry path, weather update and profile update (Leonida Enhanced Edition) */
static const struct { uint32_t rva; uint8_t b[16]; } XP_SIG3[] = {
    { 0x0421af88u, { 0xe8,0x53,0xb5,0xca,0x04,0xe8,0x7e,0x50,0xde,0xfb,0x44,0x89,0xf7,0x4c,0x89,0xfe } },
    { 0x014ca532u, { 0x80,0x3d,0xe7,0xb8,0x1e,0x0d,0x00,0x75,0x16,0x80,0x3d,0x70,0xa8,0x1a,0x0d,0x00 } },
    { 0x05d32e7au, { 0x48,0x8b,0x05,0xaf,0xfc,0x54,0x06,0x48,0x85,0xc0,0x0f,0x84,0x35,0x0a,0x00,0x00 } },
};
/* the older build: Skip intro logos' place, stock or patched */
static const uint8_t XP_SIG2_STOCK[16] = { 0xe9,0x4b,0xe8,0xff,0xff,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc };
static const uint8_t XP_SIG2_PATCH[16] = { 0x81,0x7f,0x04,0xa4,0x5f,0x0e,0x05,0x75,0x02,0xeb,0xe8,0xe9,0x40,0xe8,0xff,0xff };

static int xp_site_at(uint32_t pid, uint64_t base, uint32_t rva) {
    uint8_t b[sizeof XP_SITE];
    if (proc_read(pid, base + rva, b, sizeof b)) return 0;
    if (b[14] == 0x03) b[14] = 0x01;
    return !memcmp(b, XP_SITE, sizeof b);
}

/* 3 when all of the newer build's windows match; 2 when the older build's PSSR site or its Skip intro logos place
 * (stock or patched) is there (either: another mod may have changed one); 0 = neither (another update: nothing is
 * written) */
static int xp_build_detect(uint32_t pid, uint64_t base) {
    uint8_t b[16];
    unsigned m3 = 0;
    for (unsigned i = 0; i < sizeof XP_SIG3 / sizeof XP_SIG3[0]; i++)
        if (!proc_read(pid, base + XP_SIG3[i].rva, b, 16) && !memcmp(b, XP_SIG3[i].b, 16)) m3++;
    if (m3 == sizeof XP_SIG3 / sizeof XP_SIG3[0]) return 3;
    if (xp_site_at(pid, base, 0x062e6fb5u)) return 2;
    if (!proc_read(pid, base + 0x04477f50u, b, 16) && (!memcmp(b, XP_SIG2_STOCK, 16) || !memcmp(b, XP_SIG2_PATCH, 16)))
        return 2;
    return 0;
}

#ifndef XP_PARAM_ROOT
#define XP_PARAM_ROOT ""
#endif
/* "contentVersion" of one param.json (NN.NNN.NNN); it must belong to the build the code was recognised as */
static int xp_param_version(const char *path, int build, char out[16]) {
    static char b[65536];
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t n = fread(b, 1, sizeof(b) - 1, f);
    fclose(f);
    b[n] = 0;
    const char *p = strstr(b, "\"contentVersion\"");
    if (!p) return 0;
    p += 16;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ':') p++;
    if (*p++ != '"') return 0;
    for (int i = 0; i < 10; i++)
        if (i == 2 || i == 6 ? p[i] != '.' : p[i] < '0' || p[i] > '9') return 0;
    if (p[10] != '"') return 0;
    if (build && (p[3] != '0' || p[4] != '0' || p[5] != '0' + build)) return 0;
    memcpy(out, p, 10);
    out[10] = 0;
    return 1;
}

/* The mounted game first, then the console's own copies. */
static void xp_game_version(int build, char out[16]) {
    static const char *const at[] = {
        "/user/appmeta/" XP_TITLE "/param.json", "/system_data/priv/appmeta/" XP_TITLE "/param.json",
        "/user/patch/" XP_TITLE "/sce_sys/param.json", "/user/app/" XP_TITLE "/sce_sys/param.json",
    };
    char path[160];
    out[0] = 0;
    for (int i = 0; i < 10; i++) {
        snprintf(path, sizeof(path), XP_PARAM_ROOT "/mnt/sandbox/" XP_TITLE "_%03d/app0/sce_sys/param.json", i);
        if (xp_param_version(path, build, out)) return;
    }
    for (unsigned i = 0; i < sizeof(at) / sizeof(at[0]); i++) {
        snprintf(path, sizeof(path), XP_PARAM_ROOT "%s", at[i]);
        if (xp_param_version(path, build, out)) return;
    }
}

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static const struct xp3_group *xp3_find(const char *key) {
    for (uint32_t i = 0; i < XP3_GROUP_COUNT; i++)
        if (!strcmp(XP3_GROUPS[i].key, key)) return &XP3_GROUPS[i];
    return NULL;
}

/* Newer build: these go in 45 s after the game's start, not at it. Up to v2.0.8 FGNG had their places and they were
 * left out: no start of 4 died. In from the start: 3 of 7 with FGNG died about 5 s in (user's logs 2026-12-26), with
 * 120 Hz off too. Which of them, if any, is not known. The region patch has no code place of its own any more and must be
 * in at the start: it goes in then, always (no guard: closing the game early looked like a crash to it, v2.0.45). */
#define XP_LATE_MS 45000ul
static int xp_kill(uint32_t pid, int sig);
static int g_late_hold; /* 1 = apply_all leaves them for later */
static int g_late_n;    /* how many wait */
static int xp3_late(const char *key) {
    if (!strcmp(key, "no_clothing_nearby_npcs")) return 1; /* never hand the NPC hook to FGNG */
    static const char *const k[] = { "autosave_every_5_minutes", "first_person", "max_criminal_profile" };
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) if (!strcmp(k[i], key)) return 1;
    return 0;
}

/* newer build: every line must hold orig (a cave: all 00 or all CC) or patch, else nothing is written.
 * 1 applied, 2 already, 0 skipped */
static int apply_group3(uint32_t pid, uint64_t base, const struct xp3_group *g) {
    uint8_t cur[2048];
    int already = 1;
    for (uint32_t i = 0; i < g->count; i++) {
        const struct xp3_line *l = &g->lines[i];
        if (l->len > sizeof cur || proc_read(pid, base + l->rva, cur, l->len)) {
            logmsg("WARN", "patch=%s 0x%08x read failed: SKIPPED", g->key, l->rva);
            g_why = "read";
            return 0;
        }
        if (!memcmp(cur, l->patch, l->len)) continue;
        already = 0;
        int cave = all_byte(l->orig, l->len, 0x00);
        if (cave ? !(all_byte(cur, l->len, 0x00) || all_byte(cur, l->len, 0xcc)) : memcmp(cur, l->orig, l->len) != 0) {
            logmsg("WARN", "patch=%s 0x%08x %s: SKIPPED", g->key, l->rva,
                   cave ? "cave busy (another mod?)" : "not the expected game code (another mod, or not this build)");
            g_why = cave ? "busy" : "code";
            return 0;
        }
    }
    if (already) return 2;
    if (!strcmp(g->key, "no_clothing_nearby_npcs")) {
        /* Private list of 20 handles and their state, after the steering block.
         * Never clear someone else's data or reset an already active list. */
        if (proc_read(pid, base + 0x0dba3240u, cur, 0xa8) || !all_byte(cur, 0xa8, 0)) {
            g_why = "busy";
            logmsg("WARN", "NPC list unavailable: SKIPPED");
            return 0;
        }
    }
    for (uint32_t i = 0; i < g->count; i++) {
        const struct xp3_line *l = &g->lines[i];
        if (proc_write(pid, base + l->rva, l->patch, l->len) ||
            proc_read(pid, base + l->rva, cur, l->len) || memcmp(cur, l->patch, l->len)) {
            logmsg("WARN", "patch=%s 0x%08x write failed", g->key, l->rva);
            g_why = "write";
            return 0;
        }
    }
    return 1;
}

/* The game mounts its save test slot about 8 s after it starts (Leonida's console test): Close game fix written later
 * than this has no effect on that start. g_close_wrote: this ELF wrote it now (0 = it was in already, from FGNG) */
#define XP_SAVE_MOUNT_MS 6000ul
static int g_close_wrote;

static int apply_all(uint32_t pid, uint64_t base) {
    int n = 0;
    uint8_t on[XP_GROUP_COUNT];
    struct patch_state ps[XP_GROUP_COUNT];
    effective_on(on, 1, ps);
    int want = 0;
    g_late_n = 0;
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++) want += on[i];
    logmsg("INFO", "patches: writing %d into the game (pid %u); each line below once it is in", want, pid);
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++) {
        if (!on[i]) continue;
        int r;
        g_why = "";
        if (B3) {
            const struct xp3_group *g3 = xp3_find(XP_GROUPS[i].key);
            if (!g3) {
                logmsg("WARN", "patch=%s not mapped on this game update yet: SKIPPED", XP_GROUPS[i].key);
                ps[i].st = PS_SKIP; ps[i].why = "unmapped";
                continue;
            }
            if (g_late_hold && xp3_late(g3->key)) {
                g_late_n++;
                ps[i].st = PS_SKIP; ps[i].why = "later";
                continue;
            }
            r = apply_group3(pid, base, g3);
            logmsg(r ? "OK" : "WARN", "patch=%s %s%s%s", XP_GROUPS[i].key,
                   r == 1 ? "APPLIED" : r == 2 ? "APPLIED(already)" : "SKIPPED", g3->note[0] ? ": " : "", g3->note);
            ps[i].st = r ? PS_ON : PS_SKIP;
            if (!r) ps[i].why = g_why;
            if (r) n++;
            if (r == 1 && !strcmp(XP_GROUPS[i].key, "close_game_fix")) g_close_wrote = 1;
            continue;
        }
        r = apply_group(pid, base, &XP_GROUPS[i]);
        logmsg(r ? "OK" : "WARN", "patch=%s %s", XP_GROUPS[i].key,
               r == 1 ? "APPLIED" : r == 2 ? "APPLIED(already)" : "SKIPPED");
        ps[i].st = r ? PS_ON : PS_SKIP;
        if (!r) ps[i].why = g_why;
        if (r) n++;
        if (r == 1 && !strcmp(XP_GROUPS[i].key, "close_game_fix")) g_close_wrote = 1;
    }
    memcpy(g_ps, ps, sizeof(g_ps)); /* read by the web thread only once g_st_pid is set */
    return n;
}

/* The ones that waited, with the game stopped for a few ms. Returns how many went in. */
static int apply_late(uint32_t pid, uint64_t base) {
    int n = 0, stop = !xp_kill(pid, SIGSTOP);
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++) {
        const struct xp3_group *g3 = xp3_find(XP_GROUPS[i].key);
        if (!g3 || g_ps[i].st != PS_SKIP || !g_ps[i].why || strcmp(g_ps[i].why, "later")) continue;
        g_why = "";
        if (g_fg_on && !strcmp(g3->key, "no_clothing_nearby_npcs")) {
            if (!stop) {
                g_ps[i].why = "busy";
                logmsg("WARN", "NPCs: game could not be paused, skipped");
                continue;
            }
            g3 = &npc_fg;
            logmsg("INFO", "NPCs: checking seven blocks after FGNG");
        }
        int r = apply_group3(pid, base, g3);
        g_ps[i].why = r ? NULL : g_why;
        g_ps[i].st = r ? PS_ON : PS_SKIP;
        logmsg(r ? "OK" : "WARN", "patch=%s %s", g3->key, r ? "APPLIED (45 s after the start)" : "SKIPPED");
        n += !!r;
    }
    if (stop) xp_kill(pid, SIGCONT);
    g_late_n = 0;
    return n;
}

#ifdef HOST_TEST
static int xp_test_gone;
#endif
static int xp_kill(uint32_t pid, int sig) {
#ifndef HOST_TEST
    return kill((pid_t)pid, sig);
#else
    (void)pid; (void)sig;
    return xp_test_gone;
#endif
}

#ifndef HOST_TEST
/* the game's malloc */
static int xp_malloc_of(uint32_t pid, uint64_t *fn) {
    static const char *const libs[] = { "libSceLibcInternal.sprx", "libc.prx", "libSceLibcInternal.prx" };
    *fn = 0;
    kmem_lock();
    for (int i = 0; i < 3 && !*fn; i++) {
        uint32_t h = 0;
        if (kernel_dynlib_handle((pid_t)pid, libs[i], &h) || !h) continue;
        *fn = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, h, "malloc");
        if ((int64_t)*fn < 0x10000) *fn = 0;
    }
    kmem_unlock();
    return *fn ? 0 : -1;
}
#else
int xp_malloc_of(uint32_t pid, uint64_t *fn);
#endif

/* ------------------------------------------------------------ Markov weather */

/* Weather cycles (set hash, cycle hash), as used by ViceTuner's weather_fix. */
enum { WX_SUNNY, WX_RAIN, WX_FOG, WX_STORM, WX_N };
static const struct { uint32_t set_h, cyc_h; const char *name; } WX[WX_N] = {
    { 0x91f6d955u, 0xe402eeeau, "Sunny" },
    { 0x6a4fdbc9u, 0x6f9d6d8au, "Rain"  },
    { 0x3eac282au, 0xd74c17e3u, "Fog"   },
    { 0x6c51f409u, 0xb0f34e0cu, "Storm" },
};
/* Transition weights out of 256 (row = current weather). */
static const uint8_t WX_P[WX_N][WX_N] = {
    /*            Sunny Rain Fog Storm */
    /* Sunny */ {  64,   96,  48,  48 },
    /* Rain  */ {  96,   48,  48,  64 },
    /* Fog   */ { 112,   80,  32,  32 },
    /* Storm */ {  80,  112,  32,  32 },
};

static struct {
    uint32_t pid;
    int      hooked;
    int      state;
    uint32_t rng;
    unsigned long next_switch, next_try;
    unsigned retries;
    int      started;
    int      last_hour;  /* -1 = unknown */
    uint32_t hours;      /* game hours on the current weather */
    unsigned long hour_ms; /* real time of the last hour change */
    unsigned long tick_ms; /* real time of the last counted hour (clock or fallback) */
    unsigned long seen_ms; /* last look at the clock */
    int      clk;        /* 0 = not seen moving yet, 1 = moves, 2 = stands still: fallback */
    unsigned long wait_ms; /* last "waiting" log; 0 = not waiting */
    int      cur;        /* WXP preset in force */
    int      res;        /* 1 = weather-type indices resolved: direct method (no mailbox) */
    int32_t  tidx[WXP_N], storm; /* storm: am_tropical_storm, -1 = not there */
    unsigned long res_ms;
    int      applied;    /* WXP preset last logged as set; -1 = none */
    unsigned fights;     /* times the game changed the weather back (logged every 100) */
} wx;

/* Markov state -> preset, preset -> mailbox state (fallback) */
static const uint8_t WX_MK2P[WX_N] = { WXP_SUNNY, WXP_RAIN, WXP_FOG, WXP_THUNDERSTORM };
static const uint8_t WX_P2MK[WXP_N] = { WX_SUNNY, WX_SUNNY, WX_SUNNY, WX_RAIN, WX_FOG, WX_FOG, WX_RAIN,
                                        WX_RAIN, WX_RAIN, WX_STORM, WX_STORM, WX_STORM, WX_STORM };

/* The weather block. Newer build: CWeather state at 0x0d6b2750 (HSgod/ViceTuner v2.4.1), the block around it
 * assumed unchanged (wx_resolve must find the weather table there before anything is written). */
#define WX_B        (B3 ? 0x0d6b2440u : 0x0d796a00u)
#define WX_TCNT_RVA (WX_B + 0x000u) /* u32: weather types */
#define WX_TTBL_RVA (WX_B + 0x038u) /* ptr: weather types, 56 B each, u32 hash at +0 */
#define WX_TCUR_RVA (WX_B + 0x310u) /* {prev idx, next idx, float blend} */

static uint32_t wx_rand(void) {
    wx.rng ^= wx.rng << 13; wx.rng ^= wx.rng >> 17; wx.rng ^= wx.rng << 5;
    return wx.rng;
}

static int wx_next(int cur) {
    uint32_t r = wx_rand() & 0xffu, acc = 0;
    for (int i = 0; i < WX_N; i++) { acc += WX_P[cur][i]; if (r < acc) return i; }
    return WX_N - 1;
}

static int wx_install(uint32_t pid, uint64_t base) {
    uint8_t cur[sizeof(XP_WX_CAVE)], site[sizeof(XP_WX_HOOK)], zero[12] = {0};
    if (proc_read(pid, base + XP_WX_HOOK_RVA, site, sizeof(site))) return 0;
    if (!memcmp(site, XP_WX_HOOK, sizeof(site)) &&
        !proc_read(pid, base + XP_WX_CAVE_RVA, cur, sizeof(cur)) && !memcmp(cur, XP_WX_CAVE, sizeof(cur))) {
        logmsg("OK", "weather_markov: mailbox hook already in place");
        return 1;
    }
    if (memcmp(site, XP_WX_STOCK, sizeof(site))) {
        logmsg("WARN", "weather_markov: hook 0x%08x is not stock (ViceTuner weather_fix or VI-Patch Weather fix on?): off",
               XP_WX_HOOK_RVA);
        return -1;
    }
    if (proc_read(pid, base + XP_WX_CAVE_RVA, cur, sizeof(cur)) ||
        (!all_byte(cur, sizeof(cur), 0) && !all_byte(cur, sizeof(cur), 0xcc))) {
        logmsg("WARN", "weather_markov: cave 0x%08x busy: off", XP_WX_CAVE_RVA);
        return -1;
    }
    if (proc_write(pid, base + XP_WX_MBOX_RVA, zero, sizeof(zero)) ||
        proc_write(pid, base + XP_WX_CAVE_RVA, XP_WX_CAVE, sizeof(XP_WX_CAVE)) ||
        proc_write(pid, base + XP_WX_HOOK_RVA, XP_WX_HOOK, sizeof(XP_WX_HOOK)) ||
        proc_read(pid, base + XP_WX_HOOK_RVA, site, sizeof(site)) || memcmp(site, XP_WX_HOOK, sizeof(site))) {
        logmsg("WARN", "weather_markov: hook write failed: off");
        return -1;
    }
    logmsg("OK", "weather_markov: mailbox hook installed (cave 0x%08x)", XP_WX_CAVE_RVA);
    return 1;
}

static int rd(uint32_t pid, uint64_t a, void *o, uint32_t n) { return proc_read(pid, a, (uint8_t *)o, n); }

/* Current weather cycle hash, or 0 if it cannot be read. */
static uint32_t wx_current_cycle(uint32_t pid, uint64_t base) {
    uint32_t idx0 = 0, idx1 = 0, cyc = 0;
    uint16_t cnt0 = 0, cnt1 = 0;
    uint64_t arr0 = 0, arr1 = 0;
    if (rd(pid, base + 0xd7970c8u, &idx0, 4) || rd(pid, base + 0xd7970c0u, &cnt0, 2) ||
        rd(pid, base + 0xd7970b8u, &arr0, 8) || idx0 >= cnt0 || !arr0) return 0;
    uint64_t e0 = arr0 + (uint64_t)idx0 * 24u;
    if (rd(pid, base + 0xd7970ccu, &idx1, 4) || rd(pid, e0 + 0x10u, &cnt1, 2) ||
        rd(pid, e0 + 0x08u, &arr1, 8) || idx1 >= cnt1 || !arr1) return 0;
    if (rd(pid, arr1 + (uint64_t)idx1 * 40u, &cyc, 4)) return 0;
    return cyc;
}

static int wr(uint32_t pid, uint64_t a, const void *v, uint32_t n) { return proc_write(pid, a, (const uint8_t *)v, n); }

/* Find the weather-type index of every preset (GTAVI CustomPatch method). */
static int wx_resolve(uint32_t pid, uint64_t base) {
    static uint8_t buf[0x100 * 56];
    uint32_t cnt = 0; uint64_t tbl = 0;
    if (rd(pid, base + WX_TCNT_RVA, &cnt, 4) || !cnt || cnt > 0x100) return 0;
    if (rd(pid, base + WX_TTBL_RVA, &tbl, 8) || !tbl || rd(pid, tbl, buf, cnt * 56u)) return 0;
    int found = 0;
    wx.storm = -1;
    for (uint32_t i = 0; i < cnt; i++) { uint32_t h; memcpy(&h, buf + i * 56u, 4); if (h == 0x06695aa4u) wx.storm = (int32_t)i; }
    for (int p = 0; p < WXP_N; p++) {
        wx.tidx[p] = -1;
        for (uint32_t i = 0; i < cnt; i++) {
            uint32_t h; memcpy(&h, buf + i * 56u, 4);
            if (h == WXP[p].hash) { wx.tidx[p] = (int32_t)i; found++; break; }
        }
    }
    if (wx.tidx[WXP_SUNNY] < 0 || found < 4) return 0;
    logmsg("OK", "weather: %d of %d weathers found in the game's weather table (%u types): direct method", found, WXP_N, cnt);
    return 1;
}

/* Hold one weather type, every tick (as GTAVI CustomPatch): clear the game's own
 * transition / forced / script weather and set {idx, idx, 0.0}. */
static void wx_hold(uint32_t pid, uint64_t base) {
    int p = wx.cur;
    if (wx.tidx[p] < 0) p = WX_MK2P[WX_P2MK[p]];   /* preset missing in this game build */
    if (wx.tidx[p] < 0) p = WXP_SUNNY;
    int32_t idx = B3 && g_thunder && p == WXP_THUNDERSTORM && wx.storm >= 0 ? wx.storm : wx.tidx[p], v = 0, m1 = -1; /* extras.h */
    uint8_t b = 0, one = 1;
    if (!rd(pid, base + WX_B + 0x368u, &v, 4) && v != -1) {
        uint8_t z[20]; int32_t a[2] = { -1, -1 }; float f[2] = { 0.0f, 45.0f }; uint32_t zero = 0;
        memcpy(z, a, 8); memcpy(z + 8, f, 8); memcpy(z + 16, &zero, 4);
        wr(pid, base + WX_B + 0x368u, z, 20);
    }
    if (!rd(pid, base + WX_B + 0x330u, &v, 4) && v != -1) wr(pid, base + WX_B + 0x330u, &m1, 4);
    if (!rd(pid, base + WX_B + 0x34cu, &v, 4) && v != -1) wr(pid, base + WX_B + 0x34cu, &m1, 4);
    if (!rd(pid, base + WX_B + 0x598u, &v, 4) && v != -1) wr(pid, base + WX_B + 0x598u, &m1, 4);
    if (!rd(pid, base + WX_B + 0x350u, &b, 1) && b != 1) wr(pid, base + WX_B + 0x350u, &one, 1);
    uint8_t cur[12], want[12]; float zf = 0.0f;
    memcpy(want, &idx, 4); memcpy(want + 4, &idx, 4); memcpy(want + 8, &zf, 4);
    int rf = rd(pid, base + WX_TCUR_RVA, cur, 12);
    if (rf || memcmp(cur, want, 12)) {
        if (wr(pid, base + WX_TCUR_RVA, want, 12)) {
            if (wx.applied != -2) { wx.applied = -2; logmsg("WARN", "weather: write failed"); }
            return;
        }
        if (wx.applied == wx.cur && ++wx.fights % 100 == 1)
            logmsg("INFO", "weather: the game changed the weather, %s set again (%u times)", WXP[wx.cur].name, wx.fights);
    }
    if (wx.applied != wx.cur) {
        wx.applied = wx.cur; wx.fights = 0;
        logmsg("OK", "weather: %s set (weather type %d)%s", WXP[wx.cur].name, idx, p != wx.cur ? ", not in this game: nearest used" : "");
    }
}

static void wx_tick(uint32_t pid, uint64_t base, unsigned long now) {
    static int paused_logged;
    if (!g_markov && !g_wx_lock) return;
    if (g_snow_live) {
        if (!paused_logged) { paused_logged = 1; logmsg("INFO", "weather_markov: paused while snow is on"); }
        return;
    }
    paused_logged = 0;
    if (wx.pid != pid) {
        memset(&wx, 0, sizeof(wx));
        wx.pid = pid;
        wx.rng = g_seed ? g_seed : ((uint32_t)now * 2654435761u) | 1u;
        wx.state = (int)(wx_rand() % WX_N);
        wx.cur = g_wx_lock ? (int)g_wx_lock - 1 : WX_MK2P[wx.state];
        wx.next_switch = now + 30000ul;      /* first weather 30 s after attach */
        wx.last_hour = -1;
        wx.hour_ms = wx.tick_ms = wx.seen_ms = now;
        wx.clk = 0;
        wx.applied = -1;
        wx.res_ms = now - 5000ul;
    }
    if (!wx.res && now - wx.res_ms >= 5000ul) { wx.res_ms = now; wx.res = wx_resolve(pid, base); }
    if (!wx.res) { /* mailbox fallback until the weather table is readable (older build only) */
        if (B3) return;
        if (wx.hooked < 0) return;
        if (!wx.hooked) {
            wx.hooked = wx_install(pid, base);
            if (wx.hooked <= 0) { if (!wx.hooked) wx.hooked = 0; return; }
        }
    }
    /* game clock: count hours on the current weather (also during missions) */
    {
        uint32_t h = 99;
        unsigned long gap = now - wx.seen_ms;
        wx.seen_ms = now;
        if (gap > 60000ul) { wx.hour_ms += gap; wx.tick_ms += gap; } /* rest mode: that time does not count */
        int32_t c[8];
        int ok = !rd(pid, base + WX_CLOCK_RVA, c, sizeof(c)) && c[0] >= 0 && c[0] <= 7 && c[1] >= 1 && c[1] <= 31 &&
                 c[2] >= 0 && c[2] <= 11 && c[3] >= 1970 && c[3] <= 2038 && c[4] >= 0 && c[4] <= 23 &&
                 c[5] >= 0 && c[5] <= 59 && c[6] >= 0 && c[6] <= 59;
        if (ok) h = (uint32_t)c[4];
        if (ok && (int)h != wx.last_hour) {
            if (wx.last_hour >= 0) {
                if (wx.clk != 1) logmsg("INFO", "game clock: moves (hour %d -> %u, %04d-%02d-%02d)", wx.last_hour, h, c[3], c[2] + 1, c[1]);
                wx.clk = 1;
                wx.hours += (uint32_t)((h + 24 - (uint32_t)wx.last_hour) % 24); /* also a jump (sleep, skip) */
                wx.retries = 0; /* re-assert at most 3 times per game hour */
            }
            wx.last_hour = (int)h;
            wx.hour_ms = wx.tick_ms = now;
        } else if (ok && wx.clk != 2 && now - wx.hour_ms >= WX_CLOCK_STILL_MS) {
            wx.clk = 2;
            logmsg("WARN", "game clock: hour %u has not changed for 10 minutes (paused, or wrong address): counting 2 real minutes per game hour", h);
        }
        if ((!ok || wx.clk == 2) && now - wx.tick_ms >= 120000ul) { /* no clock: 1 game hour = 2 real minutes */
            wx.hours++;
            wx.tick_ms = now;
            wx.retries = 0;
        }
    }
    if ((long)(now - wx.next_try) < 0) return;
    wx.next_try = now + 1000ul;

    /* Mailbox method: respect mission / script weather (the direct method overrides it, as GTAVI CustomPatch) */
    uint8_t ovr = 0; int32_t force_w = -1, script_w = -1;
    int rf = rd(pid, base + WX_B + 0x350u, &ovr, 1) | rd(pid, base + WX_B + 0x368u, &force_w, 4) |
             rd(pid, base + WX_B + 0x34cu, &script_w, 4);
    if (!wx.res && (rf || ovr || force_w != -1 || script_w >= 0)) {
        if (!wx.wait_ms || now - wx.wait_ms >= 300000ul) {
            wx.wait_ms = now ? now : 1;
            logmsg("INFO", "weather_markov: waiting, game weather is set by a mission/script (override=%u forced=%d script=%d%s, game hour %d)",
                   ovr, force_w, script_w, rf ? ", read failed" : "", wx.last_hour);
        }
        return;
    }
    if (wx.wait_ms) { wx.wait_ms = 0; logmsg("INFO", "weather_markov: mission/script weather ended"); }

    int due = g_hold_h ? (wx.started ? wx.hours >= g_hold_h : (long)(now - wx.next_switch) >= 0)
                       : (long)(now - wx.next_switch) >= 0;
    if (!wx.started && g_wx_lock) wx.cur = (int)g_wx_lock - 1;
    if (due) {
        wx.hours = 0;
        if (!wx.started) {
            wx.started = 1;
            logmsg("INFO", "weather_markov: start with %s (holds %u %s)", WXP[wx.cur].name,
                   g_hold_h ? g_hold_h : g_interval_min, g_hold_h ? "game hours" : "minutes");
        } else {
            int nxt;
            if (g_wx_lock) nxt = (int)g_wx_lock - 1;
            else { wx.state = wx_next(wx.state); nxt = WX_MK2P[wx.state]; }
            if (g_hold_h) logmsg("INFO", "weather_markov: %s -> %s (after %u game hours)", WXP[wx.cur].name, WXP[nxt].name, g_hold_h);
            else logmsg("INFO", "weather_markov: %s -> %s", WXP[wx.cur].name, WXP[nxt].name);
            wx.cur = nxt;
        }
        wx.retries = 0;
        wx.next_switch = now + (unsigned long)g_interval_min * 60000ul;
    }
    if (!wx.started) return;
    if (wx.res) { wx_hold(pid, base); return; }
    int mk = WX_P2MK[wx.cur];
    if (wx_current_cycle(pid, base) == WX[mk].cyc_h) return;
    if (wx.retries >= 3) return;

    uint32_t req[2] = { WX[mk].set_h, WX[mk].cyc_h }, pending = 1;
    if (!proc_write(pid, base + XP_WX_MBOX_RVA + 4u, (const uint8_t *)req, 8) &&
        !proc_write(pid, base + XP_WX_MBOX_RVA, (const uint8_t *)&pending, 4)) {
        wx.retries++;
        wx.next_try = now + 15000ul;
        logmsg("INFO", "weather_markov: requested %s (mailbox, try %u/3)", WX[mk].name, wx.retries);
    }
}

/* -------------------------------------------------------------------- main */

static uint32_t find_gtavi(void) {
    struct eboot_proc procs[MAX_EBOOTS];
    unsigned count = 0;
    if (list_eboot_procs(procs, &count) != 0) return 0;
    for (unsigned i = 0; i < count; i++)
        if (!strcmp(procs[i].titleid, XP_TITLE)) return procs[i].pid;
    return 0;
}

/* -------------------------------------------------------------- real snow */

#include "snow.h"
#include "rain.h"
#include "stuck.h"
#include "focus.h"
#include "focus_meter.h"
#include "relation.h"
#include "water_sun.h"
#include "update.h"

static unsigned long g_attach_ms, g_snow_ms, g_cfg_ms;

static void snow_tick(uint32_t pid, uint64_t base, unsigned long now) {
    if (!g_build) return;
    if (now - g_attach_ms < XP_SNOW_DELAY_MS || now - g_snow_ms < 500ul) return;
    g_snow_ms = now;
    /* weather_snow and snow_intensity can be changed in the config while playing */
    if (now - g_cfg_ms >= 5000ul) {
        char line[128];
        FILE *f = fopen(XP_CONFIG_PATH, "r");
        g_cfg_ms = now;
        while (f && fgets(line, sizeof(line), f)) {
            if (!strncmp(line, "weather_snow=", 13)) g_snow = strtoul(line + 13, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "rain_fix=", 9)) g_rain = strtoul(line + 9, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "coke_baggie=", 12)) g_baggie = strtoul(line + 12, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "manifesticks=", 13)) g_sticks = strtoul(line + 13, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "heavy_thunder=", 14)) g_thunder = strtoul(line + 14, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "leonida_weather_fix=", 20)) g_stuck = strtoul(line + 20, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "hotel_travel=", 13)) g_hotel = strtoul(line + 13, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "speedometer=", 12)) g_speedo = strtoul(line + 12, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "sprint_indoors=", 15)) g_sprint = strtoul(line + 15, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "max_focus_save=", 15)) g_focus = strtoul(line + 15, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "water_sun_fix=", 14)) g_water = strtoul(line + 14, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "weather_lock=", 13)) {
                uint32_t l = wx_lock_parse(line + 13);
                if (l != g_wx_lock) { /* apply now */
                    g_wx_lock = l;
                    if (l && wx.started) { wx.cur = (int)l - 1; wx.retries = 0; wx.hours = 0; wx.next_switch = now + (unsigned long)g_interval_min * 60000ul; }
                    logmsg("INFO", "weather_lock=%s", wx_lock_name(l));
                }
            }
            else if (!strncmp(line, "snow_intensity=", 15)) {
                uint32_t v = (uint32_t)strtoul(line + 15, NULL, 10);
                g_snow_lv = v >= 1 && v <= 3 ? v : 2;
            }
        }
        if (f) fclose(f);
    }
    {
        sn_tick(pid, base, (int)g_snow, g_snow_lv, now);
        g_snow_live = sn.active;
    }
}

#include "radio.h"
#include "fg.h"
#include "extras.h"
/* the quick way for what is asked many times a second (calls.h and what is in it), the usual one where that fails. A word of up to
 * 4 bytes may be changed by the game between being written and being read back: that is no failure */
static int rdq(uint32_t pid, uint64_t a, void *o, uint32_t n) { return ptwalk_read_quick(pid, a, o, n) == PTWALK_OK ? 0 : rd(pid, a, o, n); }
static int wrq(uint32_t pid, uint64_t a, const void *v, uint32_t n) {
    int r = ptwalk_write_quick(pid, a, v, n);
    return r == PTWALK_OK || (r == PTWALK_VERIFY_FAILED && n <= 4) ? 0 : wr(pid, a, v, n);
}
#define rd(...) rdq(__VA_ARGS__)
#define wr(...) wrq(__VA_ARGS__)
#include "calls.h"
#undef rd
#undef wr
#include "sprint.h"
#include "web.h"
#include "tile.h"

static int region_on(void) { int g = group_index("remove_regional_censorship"); return g >= 0 && g_on[g]; }

int main(void) {
    uint32_t pid = 0;
    uint64_t base = 0;
    int replaced = 0;
    unsigned long last_scan = 0, last_update = 0;
    time_t cfg_mtime = 0;
    uint32_t fg_wait_pid = 0;
    unsigned long fg_wait_since = 0;
    uint32_t seen_pid = 0;          /* the game process and when it was first seen; running = already there at our first look */
    unsigned long seen_at = 0;
    int seen_running = 0, first_scan = 1;
    int update_checked = 0;

    ps5_set_name(XP_PROC_NAME);
    ps5_sys_init_clock();
    int moved = xp_move_old_data(XP_OLD_DIR, XP_DATA_DIR, "/xmlpatch.log", "/viree_vi.log"); /* before the log opens */
    mkdir(XP_DATA_DIR, 0777);
    /* first the older ELF ends, so that its last lines are in its own log, and only then that log is put aside */
    int busy = lock_instance("VIREE_VI", (uint16_t)XP_LOCK_PORT, &replaced) != 0;
    if (busy) { logmsg("ERR", "lock port %u busy; exiting", XP_LOCK_PORT); return 1; }
    ps5_log_open(XP_DATA_DIR, XP_LOG_PATH);
    if (moved) logmsg(moved > 0 ? "OK" : "WARN", moved > 0 ? "settings moved from %s to %s" : "cannot move %s to %s: default settings", XP_OLD_DIR, XP_DATA_DIR);
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);
    signal(SIGPIPE, SIG_IGN);

    if (config_load() != 0) {
        config_defaults();
        if (config_save() == 0) logmsg("INFO", "created default config at %s", XP_CONFIG_PATH);
    }
    if (g_web && !web_start()) tile_setup(0);
    {
        uint8_t on[XP_GROUP_COUNT];
        char list[1024];
        size_t L = 0;
        effective_on(on, 0, NULL);
        list[0] = 0;
        for (uint32_t i = 0; i < XP_GROUP_COUNT; i++)
            if (on[i] && L < sizeof list - 64) L += (size_t)snprintf(list + L, sizeof list - L, "%s%s", L ? " " : "", XP_GROUPS[i].key);
        int pro = xp_is_pro();
        logmsg("INFO", "start: v" XP_VERSION ", console %s, weather_markov=%u lock=%s, snow=%u, radio=%u, station=%u, web=%u",
               pro == 1 ? "PS5 Pro" : pro == 0 ? "base PS5" : "not known", g_markov, wx_lock_name(g_wx_lock), g_snow,
               g_radio, g_station, g_web);
        logmsg("INFO", "start: patches on: %s", L ? list : "none");
    }
    fg_look();
    fg_hand();
    notify_raw("VIREE VI v" XP_VERSION " | ready%s", g_web && g_web_fd >= 0 ? " | web UI port 4206" : "");
    logmsg("INFO", "daemon started (%u patches, replaced=%d)", XP_GROUP_COUNT, replaced);

    while (g_running) {
        unsigned long now = elapsed_ms();
        /* auto update only while no game runs: at start, 5 s after a game, and every 10 minutes */
        if (g_upd_new) break;
        if (pid) { update_checked = 1; last_update = now - XP_UPDATE_EVERY_MS + 5000ul; }
        else if (g_auto_update && !g_upd_game && (!update_checked || now - last_update >= XP_UPDATE_EVERY_MS)) {
            if (!update_checked) g_upd_game = find_gtavi() != 0;
            update_checked = 1;
            last_update = now;
            if (!g_upd_game) pm_check();
        }
        /* 50 ms while waiting for the game: some patches work only from its first moment */
        if (now - last_scan >= (pid ? 500ul : (g_fg_on ? 100ul : 50ul))) {
            uint32_t p = find_gtavi();
            g_upd_game = p || pid;
            last_scan = now;
            if (!pid) {
                int was = g_fg_on;
                fg_look();
                if (g_fg_on != was && !p) fg_hand();
            }
            if (g_fg_on) fg_bb_tick();
            /* FGNG runs: it stops the game at its launch and writes its code then; this ELF
             * keeps out of the game until that is long done (test3 on hardware: both in the game at once at its
             * start, then the console went down). 45 s, as the ELF attached when FGNG ran beside it without trouble */
            int fg_in = g_fg_on && !(p && p == g_fg_left_pid); /* FGNG is, or may come, in this game */
            if (p && p != pid && p != seen_pid) { seen_pid = p; seen_at = now; seen_running = first_scan; }
            first_scan = 0;
            if (g_fg_on && !fg_in && p != pid) logmsg("INFO", "FGNG leaves this start alone: patches go in now");
            if (fg_in && p && p != pid) {
                if (p != fg_wait_pid) {
                    fg_wait_pid = p; fg_wait_since = now;
                    logmsg("INFO", "FGNG runs: GTA VI pid %u seen; waiting %lu s for FGNG's start before attaching",
                           p, XP_FG_WAIT_MS / 1000ul);
                }
                if (now - fg_wait_since < XP_FG_WAIT_MS) p = 0;
            }
            /* config.txt changed while no game runs: read again for the next start */
            struct stat cst;
            if (!pid && !p && !stat(XP_CONFIG_PATH, &cst) && cst.st_mtime != cfg_mtime) {
                if (cfg_mtime) {
                    if (config_load() != 0) { config_defaults(); config_save(); }
                    if (g_fg_on) fg_hand();
                }
                if (!stat(XP_CONFIG_PATH, &cst)) cfg_mtime = cst.st_mtime;
            }
            if (p != pid) {
                if (pid) {
                    logmsg("INFO", "GTA VI pid %u exited %lu s after its start%s", pid, (now - seen_at) / 1000ul,
                           g_late_n ? ", before the patches that wait 45 s" : "");
                    focus_gone(pid, now);
                    ph_gone();
                    if (ey.runs) ey_stop();
                    sm_gone();
                    helps_gone();
                }
                g_late_n = 0;
                pid = 0; base = 0;
                g_st_pid = 0; g_st_patches = 0;
                if (p) {
                    int frozen = 0, close_late = 0;
                    if (config_load() != 0) { config_defaults(); config_save(); }
                    if (!fg_in && !xp_kill(p, SIGSTOP)) frozen = 1; /* until the patches are in */
                    if (eboot_base(p, &base) == 0 && base) {
                        pid = p;
                        g_attach_ms = now;
                        logmsg("INFO", "attached PPSA38500 pid=%u base=0x%llx%s", pid, (unsigned long long)base,
                               frozen ? " (stopped while the patches go in)" : "");
                        g_build = xp_build_detect(pid, base);
                        logmsg(g_build ? "INFO" : "WARN", "game build: %s", g_build == 3 ? "newer update (003): its own patch table"
                               : g_build == 2 ? "the build the patches were made for (002)"
                               : "not known (another game update?): no patch is written");
                        xp_game_version(g_build, g_game_ver);
                        logmsg("INFO", "game version: %s", g_game_ver[0] ? g_game_ver : "param.json not readable");
                        int n = 0;
                        if (!g_build) notify_raw("VIREE VI | unknown game update: patches off");
                        else {
                            g_close_wrote = 0;
                            g_late_hold = B3;
                            n = apply_all(pid, base);
                            if (g_late_n) logmsg("INFO", "patches: %d more go in 45 s after the game's start", g_late_n);
                            close_late = g_close_wrote && (seen_running || elapsed_ms() - seen_at >= XP_SAVE_MOUNT_MS);
                        }
                        logmsg("INFO", "patch pass complete: %d patch(es) active", n);
                        g_st_pid = pid; g_st_patches = n;
                        notify_raw("VIREE VI | %d patch(es) active%s", n, g_markov ? " + Markov weather" : "");
                        if (close_late) {
                            logmsg("WARN", "close_game_fix came too late for this start (it must be in within about 6 s): closing the game may hang or end in CE-108255-1. Save first; the next start is covered when this ELF runs before the game");
                            notify_raw("VIREE VI | Close game fix came too late this time: save before you close the game");
                        }
                    }
                    if (frozen) xp_kill(p, SIGCONT);
                }
            }
        }
        if (pid && g_late_n && now - seen_at >= XP_LATE_MS) {
            g_st_patches += apply_late(pid, base);
            notify_raw("VIREE VI | %d patch(es) active", g_st_patches);
        }
        if (pid && g_build) {
            /* The NPC patch records handles, not the visual result of the game's outfit call. */
            if (B3) {
                static unsigned long next_npc_read;
                static uint32_t last_pid, last_count;
                int idx = group_index("no_clothing_nearby_npcs");
                if (idx >= 0 && g_ps[idx].st == PS_ON && now >= next_npc_read) {
                    uint32_t count;
                    next_npc_read = now + 500;
                    if (!rd(pid, base + 0x0dba3240u, &count, sizeof count)
                        && (pid != last_pid || count != last_count)) {
                        logmsg(count <= 20 ? "INFO" : "WARN", "NPCs: stored handles %u/20", count);
                        last_pid = pid;
                        last_count = count;
                    }
                }
            }
            wx_tick(pid, base, now);
            snow_tick(pid, base, now);
            rain_tick(pid, base, (int)g_rain, now);
            stuck_tick(pid, base, g_stuck && !g_markov && !g_wx_lock, now);
            focus_tick(pid, base, (int)g_focus, now);
            fm_tick(pid, base, g_focus, fs.pid == pid ? fs.top : (const int[2]){ 0, 0 }, now);
            ws_tick(pid, now);
            lx_tick(pid, base, region_on(), now);
            relation_tick(pid, base, now);
            calls_tick(pid, base, now);
            sprint_tick(pid, base, now);
        }
        if (pid) {
            radio_tick(pid, base, now);
        }
        usleep(pid ? 200000 : 20000);
    }
    if (pid && sn.active) sn_off(pid, base);
    if (pid && st.pid == pid && (st.in || st.have)) st_undo(base);
    if (pid && fm.pid == pid) fm_off(pid, base);
    if (pid) sprint_off(pid);
    if (pid) calls_off(pid, base);
    if (pid) lx_off(pid, base);
    if (pid && rf.nundo) rf_undo(pid); /* a new copy of this ELF plans it again */
    logmsg("INFO", "daemon shutting down");
    ps5_sys_cleanup();
    return 0;
}
