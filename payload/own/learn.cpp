// Learns a race's course while the player drives it, or the game's own driver (learned.h). helps.h's thread asks for a look ten times a second.
#include "learn.h"

#include "learned.h"

namespace {
using gps::Vec;
learned::Course g_course;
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
    std::vector<Vec> known = way;
    std::vector<double> knownZ = z, pace;
    double off = 0;
    g_practised = course::practised(&known, &knownZ, &pace, &off) >= 0;
    if (!g_practised) g_course.open(way, z), g_was = g_course.ready();
}
}  // namespace

void lc_begin(void) { g_course.forget(), g_routeAt = g_last = -9, g_sum = 0, g_practised = false, g_saved = own_now(); }
void lc_look(double now, int slot) {
    own_car me;
    if (!own_me(&me)) return;
    const Vec at{me.at[0], me.at[1]};
    if (now - g_routeAt > 2) g_routeAt = now, route(slot, at, {me.way[0], me.way[1]});
    if (g_practised) return;
    const double dt = now - g_last, v = dt > 0.01 && dt < 0.6 ? gps::length(at - g_at) / dt : 0;
    if (v > 150) g_course.lost();
    else g_course.drove(at, v);
    g_last = now, g_at = at;
    if (!g_was && g_course.ready()) g_was = true, g_course.save(), own_log("OK", "course: this one is known now (number %d, %.0f m): AutoDrive V has a racing line of its own for it", g_course.slot, g_course.metres());
    if (now - g_saved > 60) g_saved = now, g_course.save();
}
void lc_end(void) {
    if (g_course.changed) own_log("INFO", "course: number %d, %.0f m: %.0f%% of it driven, %.0f%% of its edges seen", g_course.slot, g_course.metres(), 100 * g_course.known(), 100 * g_course.seen());
    g_course.save(), g_course.forget();
}
