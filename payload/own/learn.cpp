// Learns a race's course while the player drives it, or the game's own driver (learned.h). helps.h's thread asks for a look ten times a second.
#include "learn.h"

#include "ghost.h"

namespace {
using gps::Vec;
learned::Course g_course;
uint64_t g_first = 0;  // the one of the others whose way is taken where we have none
double g_firstWhen = 0;
Vec g_firstAt;
double g_routeAt = -9, g_last = -9, g_saved = 0;
Vec g_at;
bool g_was = false, g_practised = false;
uint32_t g_sum = 0;

void route(int slot, Vec me, Vec nose) {
    static float p[2560][4];
    uint32_t sum = g_sum;
    const int n = own_route(slot, p, 2560, &sum);
    if (n < 0 || (n >= 2 && sum == g_sum)) return;
    g_sum = sum;
    if (n < 3) return;
    std::vector<Vec> way;
    std::vector<double> z;
    double least = 1e9, side = 0;
    for (int i = 0; i + 1 < n; i++) {
        const Vec a{p[i][0], p[i][1]}, to = Vec{p[i + 1][0], p[i + 1][1]} - a;
        const double k = std::clamp(gps::dot(me - a, to) / std::max(gps::dot(to, to), 1e-6), 0., 1.), off = gps::length(a + to * k - me);
        if (off < least - 0.01) least = off, side = gps::dot(to, nose);
    }
    for (int i = 0; i < n; i++) {
        const int k = side < 0 ? n - 1 - i : i;
        const Vec a{p[k][0], p[k][1]};
        if (!way.empty() && gps::length(a - way.back()) < 0.05) continue;
        way.push_back(a), z.push_back(p[k][2]);
    }
    { ghost::Held h; ghost::g_ghost.open(way, z); }
    std::vector<Vec> known = way;
    std::vector<double> knownZ = z, pace;
    double off = 0;
    g_practised = course::practised(&known, &knownZ, &pace, &off) >= 0;
    if (!g_practised) g_course.open(way, z), g_was = g_course.ready();
}
void saveTheirs() { ghost::Held h; ghost::g_ghost.save(); }
}  // namespace

void lc_begin(void) { g_course.forget(), g_first = 0, g_routeAt = g_last = -9, g_sum = 0, g_practised = false, g_saved = own_now(); }
void lc_look(double now, int slot) {
    own_car me;
    if (!own_me(&me)) return;
    const Vec at{me.at[0], me.at[1]};
    if (now - g_routeAt > 2) g_routeAt = now, route(slot, at, {me.way[0], me.way[1]});
    static own_car rivals[8];
    const int n = own_rivals(rivals, 8);
    bool first = false;
    {
        ghost::Held h;
        for (int i = 0; i < n; i++) ghost::g_ghost.saw(rivals[i].obj, {rivals[i].at[0], rivals[i].at[1]}, now);
    }
    for (int i = 0; i < n && !g_practised; i++) {
        if (g_first && rivals[i].obj != g_first) continue;
        const Vec is{rivals[i].at[0], rivals[i].at[1]};
        const double dt = now - g_firstWhen, v = g_first && dt > 0.01 && dt < 0.8 ? gps::length(is - g_firstAt) / dt : 0;
        if (v > 110) g_course.theirsLost(); else g_course.theirs(is, v);
        g_first = rivals[i].obj, g_firstWhen = now, g_firstAt = is, first = true;
        break;
    }
    if (!first && g_first && now - g_firstWhen > 2) g_first = 0, g_course.theirsLost();
    if (g_practised) { if (now - g_saved > 60) { ghost::Held h; g_saved = now, ghost::g_ghost.save(); } return; }
    const double dt = now - g_last, v = dt > 0.01 && dt < 0.6 ? gps::length(at - g_at) / dt : 0;
    if (v > 150) g_course.lost();
    else g_course.drove(at, v);
    g_last = now, g_at = at;
    if (!g_was && g_course.ready()) g_was = true, g_course.save(), own_log("OK", "course: this one is known now (number %d, %.0f m): AutoDrive V has a racing line of its own for it", g_course.slot, g_course.metres());
    if (now - g_saved > 60) g_saved = now, g_course.save(), saveTheirs();
}
void lc_end(void) {
    if (g_course.changed) own_log("INFO", "course: number %d, %.0f m: %.0f%% of it driven, %.0f%% of its edges seen", g_course.slot, g_course.metres(), 100 * g_course.known(), 100 * g_course.seen());
    g_course.save(), g_course.forget();
    ghost::Held h;
    if (ghost::g_ghost.changed) own_log("INFO", "course: the others' way and speed are known on %.0f%% of it (number %d)", 100 * ghost::g_ghost.known(), ghost::g_ghost.slot);
    ghost::g_ghost.save(), ghost::g_ghost.forget();
}
