// Nitrous for Partner Drive (Speed-up) (payload/own/nitro.cpp) in a made-up game: somebody drives round Beach Blast and brakes for its bends.
// g++ -std=c++20 -O2 -fno-exceptions -fno-rtti -w -Ipayload tests/nitro_host.cpp payload/own/nitro.cpp -o /tmp/xp_nitro && /tmp/xp_nitro   (must print FAILS: 0)
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "own/nitro.h"
#include "own/pilot.h"
#include "beach_blast.h"
using gps::Vec;

static bool g_show;
static std::map<std::string, std::string> g_file;
struct Car { double s, d, v; };
static struct World {
    std::vector<Vec> way; std::vector<double> at; std::vector<Car> cars;
    bool there = true, round = true;
    double t = 0, x = 0, y = 0, nose = 0, v = 0, turns = 0, wheel = 0, gas = 0, brake = 0, holds = 13, stops = 13, pulls = 6.5;
    double gasTill = -1, brakeTill = -1, s = 0, d = 0, gone = 0, worst = 0, slid = 0, top = 0, lapAt = 0, lap = 0, wobble = 0;
    int laps = 0, hits = 0, since = 99;
    double length() const { return at.back(); }
    Vec point(double s, double d) const {
        s = std::fmod(s + length(), length());
        const size_t i = std::min(size_t(std::upper_bound(at.begin(), at.end(), s) - at.begin()), at.size() - 1) - 1;
        const Vec q = (way[i + 1] - way[i]) * (1 / (at[i + 1] - at[i]));
        return way[i] + q * (s - at[i]) + gps::leftOf(q) * d;
    }
    void find(Vec p, double* s, double* d) const {
        double best = 1e18;
        for (size_t i = 0; i + 1 < way.size(); i++) {
            const Vec q = way[i + 1] - way[i], to = p - way[i];
            const double l = gps::length(q), k = std::clamp(gps::dot(to, q) / (l * l), 0., 1.);
            const Vec e = to - q * k;
            if (const double n = gps::dot(e, e); n < best) best = n, *s = at[i] + k * l, *d = gps::dot(e, gps::leftOf(q)) / l;
        }
    }
} w;

extern "C" {
volatile float g_own_grip = 1;
int own_ask(own_op* o, int) {
    o[0].out[0][0] = -1, o[0].out[0][1] = -2.4f, o[0].out[0][2] = -.7f, o[0].out[1][0] = 1, o[0].out[1][1] = 2.4f, o[0].out[1][2] = .8f;
    const float top = 56; memcpy(o[1].ret, &top, 4);
    return 0;
}
uint64_t own_out(int i, int k) { return uint64_t(i * 0x100 + k * 16); }
int own_route(int slot, float (*p)[4], int, uint32_t* sum) {
    if (slot != 1 || !w.there) return 0;
    const int n = int(w.way.size());
    for (int i = 0; i < n; i++) p[i][0] = float(w.way[i].x), p[i][1] = float(w.way[i].y), p[i][2] = 3, p[i][3] = 0;
    return *sum = unsigned(n), n;
}
int own_cars(own_car* c, int most) {
    c[0] = {0x1000, 0x9000, 1, {float(w.x), float(w.y), 3}, {1, 0}};
    int n = 1;
    for (const Car& o : w.cars) if (n < most) { const Vec p = w.point(o.s, o.d); c[n] = {0x2000 + uint64_t(n), 1, 2, {float(p.x), float(p.y), 3}, {1, 0}}, n++; }
    return n;
}
int own_wheels(const uint64_t*, uint64_t*, int) { return 0; }
int own_peek(uint64_t, void*, int) { return -1; }
int own_model(uint64_t, uint64_t* key) { return *key = 0x77ull << 32, 0; }
void own_log(const char* lvl, const char* fmt, ...) { if (!g_show) return; va_list a; va_start(a, fmt); printf("%.1f [%s] ", w.t, lvl); vprintf(fmt, a); printf("\n"); va_end(a); }
int own_get(const char* key, char* text, size_t size) { const auto i = g_file.find(key); if (i == g_file.end()) return 0; snprintf(text, size, "%s", i->second.c_str()); return 1; }
void own_set(const char* key, const char* text) { g_file[key] = text; }
}

static int fails = 0;
#define CHECK(c, m) do { const bool ok_ = (c); printf("%s %s\n", ok_ ? "ok  " : "FAIL", m); fails += !ok_; } while (0)
static as_in I;
static bool g_lit, g_race = true;
static int g_now;
static double g_fill = 1;
static void start(double s, double d) {
    w = World();
    for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
    w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
    const Vec p = w.point(s, d), q = w.point(s + 2, d);
    w.x = p.x, w.y = p.y, w.nose = std::atan2(q.y - p.y, q.x - p.x), w.s = s, w.d = d;
    I = as_in(), I.ground = 1, g_lit = false, g_now = 0, g_fill = 1, g_race = true;
    own_trip t = {{1, 2}, {3, 4}, 5, 1, 1};
    as_begin(&t, 0);
}
// The fastest that the bends ahead let him go at, with some of the grip and the brakes to spare.
static double may() {
    double least = 1e3;
    for (double s = 0; s < 260; s += 4) {
        const Vec a = w.point(w.s + s - 10, 0), b = w.point(w.s + s, 0), c = w.point(w.s + s + 10, 0), p = b - a, q = c - b;
        const double k = std::fabs(std::remainder(std::atan2(q.y, q.x) - std::atan2(p.y, p.x), 2 * M_PI)) / 10;
        least = std::min(least, std::sqrt(0.6 * w.holds / std::max(k, 1e-4) + 2 * 0.6 * w.stops * std::max(s - 10, 0.)));
    }
    return least;
}
static void frame() {
    const double dt = 1 / 40.;
    static double next = 0;
    if (w.t < 0.01) next = 0;
    const double to = may();
    w.gas = w.v < to - 1, w.brake = std::clamp((w.v - to) / 3, 0., 1.);
    I.now = w.t, I.dt = float(dt), I.at[0] = float(w.x), I.at[1] = float(w.y), I.v[0] = float(std::cos(w.nose) * w.v), I.v[1] = float(std::sin(w.nose) * w.v);
    I.nose[0] = float(std::cos(w.nose)), I.nose[1] = float(std::sin(w.nose)), I.wheel = float(w.wheel), I.gas = float(w.gas), I.brake = float(w.brake);
    if (w.t >= next) next = w.t + 0.2, as_look(w.t, I.at, I.nose, g_race ? 1 : -1);
    g_now = as_nitro(&I, g_lit), g_lit = g_now && g_fill > 0, g_fill = std::clamp(g_fill + (g_lit ? -.4 : .05) / 40, 0., 1.);
    const Vec aim = w.point(w.s + 6 + 0.45 * w.v, 0) - Vec{w.x, w.y};
    const double off = std::remainder(std::atan2(aim.y, aim.x) - w.nose, 2 * M_PI), wants = 2 * std::sin(off) / std::max(gps::length(aim), 4.);
    w.wheel += (std::clamp(wants / pilot::Hands::turnsBy(w.v) / 1.6, -1., 1.) - w.wheel) * std::min(1., dt / 0.08);
    const double asked = w.wheel * pilot::Hands::turnsBy(w.v) * 1.6 * w.v, can = w.holds / std::max(w.v, 1.);
    w.turns += (std::clamp(asked, -can, can) - w.turns) * std::min(1., dt / 0.1);
    w.v += (w.gas * w.pulls * (1 - w.v / 62) + (g_lit ? 5 : 0)) * dt, w.v = std::max(0., w.v - (w.stops * w.brake + 0.02 * w.v) * dt), w.top = std::max(w.top, w.v);
    w.nose += w.turns * dt, w.x += std::cos(w.nose) * w.v * dt, w.y += std::sin(w.nose) * w.v * dt, w.t += dt;
    const double was = w.s;
    w.find({w.x, w.y}, &w.s, &w.d);
    if (w.s < was - w.length() / 2) w.laps++;
    w.worst = std::max(w.worst, std::fabs(w.d));
    for (Car& o : w.cars) o.s = std::fmod(o.s + o.v * dt, w.length());
}

int main(int argc, char**) {
    g_show = argc > 1;
    int lights = 0, late = 0, was = 0;
    double held = 0;
    start(5, 0);
    for (w.v = 20; w.t < 180;) { frame(), lights += g_now && !was, was = g_now, held += g_lit / 40.; if (g_now && I.brake > 0.05) late++; }
    printf("     lit %d times, %.1f s in all; %d laps, top %.0f km/h, %.1f m off the middle at most\n", lights, held, w.laps, w.top * 3.6, w.worst);
    CHECK(w.laps >= 1 && w.worst < 9, "he gets round"); CHECK(lights >= 3 && lights < 60 && held > 3 && !late, "nitrous on the straights, never while he brakes");
    // The same straight, alone, behind somebody, and without a course.
    const auto straight = [&](double by, double v, bool race) {
        double best = 0, at = 0;
        w = World(), start(5, 0);
        for (double s = 0; s < w.length(); s += 10) { w.s = s; const double m = may(); if (m > best) best = m, at = s; }
        start(at, 0), g_race = race, w.v = 30;
        if (v > 0) w.cars.push_back({at + by, 0, v});
        int n = 0;
        for (int i = 0; i < 60; i++) frame(), n += g_now && i > 11;  // how fast that one goes is known from the second look on
        return n;
    };
    const int alone = straight(0, 0, true), behind = straight(14, 28, true), none = straight(0, 0, false);
    printf("     frames with it: %d alone, %d behind somebody, %d without a course\n", alone, behind, none);
    CHECK(alone > 20, "a free straight: lit"); CHECK(!behind, "somebody right in front: not into him"); CHECK(!none, "no course: never");
    // He goes on at full speed into a bend, and into the back of somebody: held back for what he would miss, and for nothing else.
    const auto slows = [&](double v, double by, double d, double his) {
        double best = 0, at = 0, most = 0;
        w = World(), start(5, 0);
        for (double s = 0; s < w.length(); s += 10) { w.s = s; const double m = may(); if (m > best) best = m, at = s; }
        start(at, 0), w.v = v;
        if (by > 0) w.cars.push_back({at + by, d, his});
        for (int i = 0; i < 36; i++) { w.v = v; frame(); if (i > 11) most = std::max(most, double(as_slows())); }
        return most;
    };
    const double free = slows(30, 0, 0, 0), into = slows(33, 45, 0, 0), past = slows(33, 45, 3.6, 0), same = slows(30, 14, 0, 29);
    printf("     held back: %.1f on a free straight, %.1f into somebody, %.1f past him, %.1f behind one as fast\n", free, into, past, same);
    CHECK(!free && into > 5 && !past && !same, "Jason is held back from somebody he would run into, and from nobody else");
    double bend = 0; start(5, 0); w.v = 60; for (int i = 0; i < 400; i++) { w.v = 60; frame(); bend = std::max(bend, double(as_slows())); if (g_show && i % 20 == 0) printf("%d s %.0f d %.1f may %.1f slows %.1f\n", i, w.s, w.d, may(), as_slows()); }
    CHECK(bend > 5, "and for a bend that he would miss");
    w = World(), start(5, 0); double usual = 0; for (w.v = 20; w.t < 90;) frame(), usual += as_slows() / 40;
    printf("     %.1f m/s taken off in 90 s of his usual driving\n", usual); CHECK(usual < 3, "his usual driving is left alone");
    CHECK(g_file.empty(), "nothing is written about the car");
    printf("FAILS: %d\n", fails);
    return fails != 0;
}
