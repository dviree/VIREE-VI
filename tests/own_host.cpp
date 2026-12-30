// The own driver (payload/own/driver.cpp) in a made-up game: a road with walls, others on it, and a car that answers as the measured ones do.
// g++ -std=c++20 -O2 -fno-exceptions -fno-rtti -w -Ipayload tests/own_host.cpp payload/own/driver.cpp -o /tmp/xp_own && /tmp/xp_own   (must print FAILS: 0)
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "own.h"
#include "own/pilot.h"
#include "own/course.h"
#include "beach_blast.h"
using gps::Vec;

static const uint64_t OUT = 0x7000000000ull;
static bool g_show;
static std::map<std::string, std::string> g_file;
struct Other { double s, d, v; bool parked; double halts = 1e9, from = 0; };  // halts: where he brakes, and stays; from: when he drives off
static struct World {
    std::vector<Vec> way;            // the lane that the game's line is in; another one of the same direction at +3.7
    std::vector<double> at;          // m to each of its points
    std::vector<Other> cars;
    std::vector<Vec> folk;           // m along and beside: they stand there
    int ran = 0; double least = 99;  // over how many; the slowest it was near one
    int onIsle = 0;                  // frames on it
    bool bikes = false; int over_ = 0;  // all the others are motorcycles; how many it ran over
    bool over = false; int craft = 1; int nitro = 0; double burnt = 0;  // nitro: 0 none, 1 it has some, 2 it has, but the game says no
    double hill = 0, lo = -4.5, hi = 7.5, holds = 13, stops = 13;
    bool burns = false;
    double hills = 0, hardest = 0; double gives = 0, down = 0, back_ = 0; int presses = 0;  // of the weight that is added: how much is grip; what pushes it now
    double lap = 0, lapAt = 0; int laps = 0;
    int accept = 1, flip = 1; // which way of telling the car takes: 1 straight, 2 the script function
    int straight = 0, right = 0, lefts = 0, wrong = 0;  // frames with the indicators on
    bool race = false, back = false, held = false, twice = false;
    double t = 0, x = 0, y = 0, nose = 0, course = 0, v = 0, turns = 0, steer = 0, gas = 0, brake = 0, hand = 0, grid = 0;
    double pauseAt = 1e9, stopAt = 1e9;
    std::vector<own_op> hold, off; int left = 0, released = 0;
    int asks = 0, most = 0, bad = 0, cleared = 0;
    int walls = 0, hits = 0, sinceWall = 99, sinceHit = 99; double top = 0, s = 0, d = 0, far = 0, first = -1, gone = 0;
    std::map<int, int> states;
    double length() const { return at.back(); }
    Vec point(double s, double d) const {
        size_t i = 0;
        s = std::clamp(s, 0., length() - 0.01);
        i = size_t(std::upper_bound(at.begin(), at.end(), s) - at.begin()) - 1;
        const Vec w = (way[i + 1] - way[i]) * (1 / (at[i + 1] - at[i]));
        return way[i] + w * (s - at[i]) + gps::leftOf(w) * d;
    }
    double heading(double s) const { const Vec a = point(s, 0), b = point(s + 0.5, 0); return std::atan2(b.y - a.y, b.x - a.x); }
    void find(Vec p, double* s, double* d, double near = -1) const {
        double best = 1e18;
        for (size_t i = 0; i + 1 < way.size(); i++) {
            if (near >= 0 && std::fabs(at[i] - near) > 60 && !(race && (at[i] < 60 || at[i] > length() - 60))) continue;
            const Vec w = way[i + 1] - way[i], to = p - way[i];
            const double l = gps::length(w), raw = gps::dot(to, w) / (l * l), k = std::clamp(raw, i ? 0. : race ? 0. : raw, i + 2 < way.size() || race ? 1. : raw);
            const Vec e = to - w * k;
            if (const double q = gps::dot(e, e); q < best) best = q, *s = at[i] + k * l, *d = gps::dot(e, gps::leftOf(w)) / l;
        }
    }
    std::vector<double> bumps;  // at so many m it loses 10 km/h at once, on something small
    std::vector<double> ramps;  // only the rays meet them: 10 m wide, across the course at so many m
    bool yields = false;  // who is touched is pushed on
    bool paves = false; int beyond = 0; std::vector<course::Room> rooms;  // all looks like road; frames beyond the edges as they were measured
    double isle = 0, isleTo = 0;  // from so many m to there: the road ends at -1.8 m, and beside it stands a post at -3 m every 60 m that is seen from 25 m
    bool post(double s, double d) const { return s > isle && s < isleTo && std::fabs(d + 3) < 0.3 && std::fmod(s - isle, 60) < 0.6 && s > isle + 50; }
    bool ramp(Vec p) const {
        if (ramps.empty()) return false;
        double s = 0, d = 0;
        find(p, &s, &d);
        for (double r : ramps) if (std::fabs(s - r) < 0.6 && std::fabs(d) < 5) return true;
        return false;
    }
    double height(double s) const { return 10 + hill * std::sin(s / 60); }
    bool solid(Vec p, int* car) const {
        double s = 0, d = 0;
        for (size_t i = 0; i < cars.size(); i++) {
            const Vec c = point(cars[i].s, cars[i].d), h{std::cos(heading(cars[i].s)), std::sin(heading(cars[i].s))}, to = p - c;
            if (std::fabs(gps::dot(to, h)) < 2.4 && std::fabs(gps::dot(to, gps::leftOf(h))) < 1) return *car = int(i), true;
        }
        for (size_t i = 0; i < folk.size(); i++) if (gps::length(p - point(folk[i].x, folk[i].y)) < 0.35) return *car = 0x100 + int(i), true;
        find(p, &s, &d);
        *car = -1;
        if (isleTo > 0 && post(s, d) && s - this->s < 25) return true;
        return d < lo - 1 || d > hi + 1;
    }
} w;

// As the game has it: a script's name for a control has its number in the lower half, the function inside in the upper one. Any other: nothing happens
static uint32_t name(uint64_t key) { return key >> 32 ? 0 : uint32_t(key); }
static float asF(uint64_t v) { float f; uint32_t u = uint32_t(v); memcpy(&f, &u, 4); return f; }
static void told(uint32_t c, double v) {
    if (c == 0x74D5E091) w.steer = v * w.flip; else if (c == 0xEA0151DC) w.gas = v; else if (c == 0x0E83633C) w.brake = v; else if (c == 0x281E61A5) w.hand = v; else w.bad++;
}
static void runHold(const std::vector<own_op>& l) {
    bool found = false;
    for (const own_op& o : l) {
        if (o.fn == 0x001b34f0) { if (o.a[0] != 0x40007 || o.flags != 5) w.bad++; found = true; }
        else if (o.fn == 0x00780790) { if (!found || o.flags != 1 || o.a[2] != 100 || o.a[3] != 1) w.bad++; found = false; if (w.accept == 1) told(uint32_t(o.a[1]) ? 0 : uint32_t(o.a[1] >> 32), asF(o.a[4])); }
        else if (o.fn == 0x07bda160) { if (o.a[0] != 0x3E || o.a[1] != 0x3F) w.bad++; if (w.accept == 2 && !o.a[4]) told(name(o.a[2]), asF(o.a[3])); }
        else if (o.fn == 0x700) { if (o.a[0] != 0x3E || o.a[1] != 0x3F || o.a[6] != 1 || o.a[7] != 1 || o.a[8] != 1) w.bad++; float f[4]; memcpy(f, o.a + 3, 16); if (f[0] || f[1] > 0 || f[2] > 0) w.bad++; w.down = -f[2], w.hardest = std::max(w.hardest, w.down), w.back_ = -f[1], w.presses++; }
        else if (o.fn == 0x07bda250) w.burns = o.a[3] == 2;
        else if (o.fn && o.fn != 0x06cd4e20 && o.fn != 0x06cb0dc0 && o.fn != 0x07bda250) w.bad++;
    }
}

static void step(double dt) {
    w.t += dt;
    w.states[int(g_own_state)]++;
    if (g_own_state == OWN_DRIVES && w.s > 200 && w.s < 330) w.straight += g_own_turn != 0;
    if (g_own_state == OWN_DRIVES && w.s > 480 && w.s < 505) w.right += g_own_turn == -1, w.wrong += g_own_turn == 1;
    if (g_own_state == OWN_DRIVES && w.s > 805 && w.s < 830) w.lefts += g_own_turn == 1, w.wrong += g_own_turn == -1;
    const bool mine = g_own_state == OWN_TESTS || g_own_state == OWN_DRIVES || w.left > 0;
    w.steer = w.gas = w.brake = w.hand = 0;
    w.down = w.back_ = 0;
    if (w.left) runHold(w.hold);
    pilot::Car car;
    static const double measured[] = {1.1, 2.1, 2.4, 1.6};
    std::copy(measured, measured + 4, car.turns);
    double s = w.s, d = w.d;
    w.find({w.x, w.y}, &s, &d, w.s);
    if (w.race && s < w.s - w.length() / 2) w.gone += w.length(), w.laps++, w.lap = w.t - w.lapAt, w.lapAt = w.t;
    w.s = s, w.d = d, w.far = std::max(w.far, w.gone + s);
    if (w.t < w.grid) { w.v = 0; return; }
    if (!mine) { // the game's driver
        const double ahead = w.race && s + 8 > w.length() ? s + 8 - w.length() : s + 8;
        const Vec to = w.point(ahead, 0) - Vec{w.x, w.y};
        const double off = std::remainder(std::atan2(to.y, to.x) - w.nose, 2 * M_PI);
        w.v += std::clamp(16.6 - w.v, -4 * dt, 3 * dt), w.turns = std::clamp(off * 2, -0.6, 0.6);
    } else {
        const double v = std::fabs(w.v), grip = w.holds * (1 + w.gives * w.down / 9.81) / std::max(v, 1.), wants = std::clamp(w.steer * pilot::Hands::turnsBy(v) * car.turning(v) * w.v, -grip, grip);
        w.turns += (wants - w.turns) * std::min(1., dt / 0.12);
        // Less than no gas backs up, and the brakes stop it either way, as in the source's own test drive.
        const double pushes = w.gas >= 0 ? w.gas * 6.5 * (1 - v / 62) : w.v > -7 ? 4 * w.gas : 0, stops = (w.stops * std::max(w.brake, w.hand) + 0.02 * v + w.back_) * dt;
        if (w.burns && w.nitro) w.v += 5 * dt, w.burnt += dt;
        w.v += pushes * dt, w.v = w.gas == 0 && std::fabs(w.v) < stops ? 0 : w.v - std::copysign(std::min(stops, std::fabs(w.v)), w.v);
        if (w.hand > 0.5 && std::fabs(w.v) < 0.5) w.v = 0;
    }
    w.nose += w.turns * dt, w.course = w.nose;
    w.x += std::cos(w.course) * w.v * dt, w.y += std::sin(w.course) * w.v * dt, w.top = std::max(w.top, w.v);
    if (w.first < 0 && g_own_state == OWN_DRIVES) w.first = w.t;
    if (!w.bumps.empty() && w.s > w.bumps[0] && w.s < w.bumps[0] + 40) w.v = std::max(w.v - 2.8, 1.), w.bumps.erase(w.bumps.begin());
    w.sinceWall++, w.sinceHit++;
    if (!w.rooms.empty()) { const Vec at{w.x, w.y}, by{std::cos(w.nose), std::sin(w.nose)}; if (const course::Room* r = course::roomAt(w.rooms, at, by)) { const double e = gps::dot(at - r->at, gps::leftOf(r->way)); const bool out = e > r->left + 1 || e < -r->right - 1; w.beyond += out; if (out && g_show) printf("%.1f OUT s %.0f d %.1f e %.1f of %.1f %.1f v %.0f\n", w.t, w.s, w.d, e, r->left, r->right, w.v); } }
    if (w.isleTo > 0 && s > w.isle && s < w.isleTo) { w.onIsle += d < -2.4; for (double x : {-1., 0., 1.}) if (w.post(s + 2.2, d + x) && w.sinceHit > 45) { w.hits++, w.sinceHit = 0, w.v *= 0.3; if (g_show) printf("%.1f POST s %.0f d %.1f\n", w.t, s, d); } }
    if ((d > w.hi || d < w.lo) && std::fabs(w.v) > 1) {
        if (w.sinceWall > 45) { w.walls++; if (g_show) printf("%.1f WALL s %.0f d %.1f v %.1f\n", w.t, s, d, w.v); }
        w.sinceWall = 0, w.v *= 0.9;
        const Vec back = w.point(s, d > 0 ? w.hi - 0.2 : w.lo + 0.2); w.x = back.x, w.y = back.y;
    }
    if (w.bikes) for (const Other& o : w.cars) if (std::fabs(o.s - s) < 2.4) w.least = std::min(w.least, w.v), w.over_ += std::fabs(o.d - d) < 1.2;
    for (Other& o : w.cars) {
        if (!o.parked && w.t >= o.from) { if (o.s > o.halts) o.v = std::max(o.v - 9 * dt, 0.); o.s += o.v * dt; if (o.s > w.length()) o.s -= w.length(); }
        if (!w.bikes && std::fabs(o.s - s) < 4.8 && std::fabs(o.d - d) < 1.9) {
            if (w.sinceHit > 45) { w.hits++; if (g_show) printf("%.1f HIT s %.0f d %.1f v %.1f his %.1f d %.1f\n", w.t, s, d, w.v, o.v, o.d); }
            w.sinceHit = 0; if (w.yields && o.s > s) o.s = s + 4.8, w.v = std::min(w.v, 5.); else if (o.s > s) w.v = std::min(w.v, o.v - 0.5);
        }
    }
    for (const Vec& o : w.folk) if (std::fabs(o.x - s) < 2.4) w.least = std::min(w.least, w.v), w.ran += std::fabs(o.y - d) < 1.2;
    static double next = 0;
    if (w.t < next - 5) next = 0;
    if (g_show && w.t > next) next = w.t + 1, printf("%.1f s %.0f d %.1f v %.0f km/h state %d steer %.2f gas %.2f brake %.2f\n", w.t, s, d, w.v * 3.6, g_own_state, w.steer, w.gas, w.brake);
    if (w.t > w.stopAt) g_own_stop = 1;
}

extern "C" {
int own_ask(own_op* o, int n) {
    if (w.t > w.pauseAt && w.t < w.pauseAt + 3) { w.t += 0.4; return -1; }
    if (n > OWN_OPS) w.bad++;
    step(1. / 30);
    w.asks++, w.most = std::max(w.most, n);
    const auto out = [&](uint64_t a) -> float* { a -= OUT; if (a >= uint64_t(n) * 0x100 || a % 16) { w.bad++; static float no[4]; return no; } return o[a / 0x100].out[a % 0x100 / 16]; };
    for (int i = 0; i < n; i++) {
        own_op& q = o[i];
        const auto vec = [&](double a, double b, double c) { const float f[4] = {float(a), float(b), float(c), 0}; memcpy(q.ret, f, 16); };
        float p[4], e[4];
        memcpy(p, q.a, 16), memcpy(e, q.a + 2, 16);
        double s = 0, d = 0;
        q.ret[0] = q.ret[1] = 0;
        const bool car = q.a[0] == 0x3E && q.a[1] == 0x3F;
        switch (q.fn) {
        case 0: break;
        case 0x06a7eb20: if (!car) w.bad++; vec(w.x, w.y, w.height(w.s) + 0.5); break;
        case 0x06a81e80: vec(std::cos(w.course) * w.v, std::sin(w.course) * w.v, 0); { float z = float(w.hills / 25 * std::cos(w.s / 25) * w.v); memcpy(reinterpret_cast<char*>(q.ret) + 8, &z, 4); } break;
        case 0x06a8d820: vec(0, 0, w.turns); break;
        case 0x06a88f70: vec(std::cos(w.nose), std::sin(w.nose), 0); break;
        case 0x06cbba30: q.ret[0] = 1; break;
        case 0x07bd9a90: { const uint32_t c = name(q.a[2]); const double v = c == 0x74D5E091 ? w.steer * w.flip : c == 0xEA0151DC ? w.gas : c == 0x0E83633C ? w.brake : -9; if (v < -8) break; q.ret[0] = 1; out(q.a[3])[0] = float(v); } break;
        case 0x06af1040: w.find({p[0], p[1]}, &s, &d); q.ret[0] = w.height(s) < p[2]; if (q.ret[0]) out(q.a[2])[0] = float(w.height(s)); out(q.a[3])[2] = 1; break;
        case 0x06bf3dd0: w.find({p[0], p[1]}, &s, &d); q.ret[0] = w.paves ? 1 : w.isleTo > 0 && s > w.isle && s < w.isleTo ? d > -1.8 && d < 8 : d > -2 && d < 5.6; break;
        case 0x06beadf0: q.ret[0] = 77; if (uint32_t(q.a[4]) != 0xffffffff || q.a[7] != 7) w.bad++; {
            own_op& r = o[i + 1];
            if (r.fn != 0x06be9460 || q.flags != 4 || r.flags || r.a[5] != 1) w.bad++;
            const Vec a{p[0], p[1]}, b{e[0], e[1]};
            const double far = gps::length(b - a);
            uint32_t hit = 0;
            for (double k = 0.02; k <= far && !hit; k += 0.12) {
                const Vec at = a + (b - a) * (k / far);
                int which = -1, from = -1;
                if (!w.solid(at, &which) && !w.ramp(at)) continue;
                if (which >= 0 && q.a[5] == 0x500 + uint64_t(which)) continue;
                (void)from;
                hit = 1;
                float* f = out(r.a[2]); f[0] = float(at.x), f[1] = float(at.y), f[2] = float(p[2]);
                float* up = out(r.a[3]); up[0] = 1, up[2] = 0;
                uint64_t who[2] = {which >= 0 ? 0x500 + uint64_t(which) : 0, 0}; memcpy(out(r.a[4]), who, 16);
            }
            memcpy(out(r.a[1]), &hit, 4);
        } break;
        case 0x06be9460: q.ret[0] = 2; break;
        case 0x06a8d740: { float* a = out(q.a[2]), *b = out(q.a[3]); const bool bike = w.bikes && q.a[0] >= 0x500; a[0] = bike ? -0.4f : -1, a[1] = bike ? -1.1f : -2.4f, a[2] = -0.7f, b[0] = bike ? 0.4f : 1, b[1] = bike ? 1.1f : 2.4f, b[2] = 0.8f; } break;
        case 0x06cd0b60: { const float f = 56; memcpy(q.ret, &f, 4); } break;
        case 0x06cb55c0: q.ret[0] = w.nitro == 1; break;
        case 0x06cc14d0: q.ret[0] = w.nitro && w.burns; break;
        case 0x06c38560: if (q.a[0] != 0x1E) w.bad++; w.cleared++; break;
        case 0x06c4fd40: if (!car) w.bad++; w.cleared++; break;
        case 0x06a10cc0: q.ret[0] = q.a[0] < 0x600; break;
        case 0x06cb8560: q.ret[0] = 1; if (w.cars[size_t(q.a[0] - 0x500)].parked) q.ret[0] = 0; break;
        default: w.bad++; if (g_show) printf("unknown %x\n", q.fn);
        }
    }
    return 0;
}
void own_hold(const own_op* o, int n, const own_op* off, int m) { w.hold.assign(o, o + n), w.off.assign(off, off + m), w.left = 1; if (n > OWN_HOLD) w.bad++; }
void own_values(int i, uint64_t v, int at) { if (size_t(i) < w.hold.size()) w.hold[size_t(i)].a[at] = v; }
void own_push(int i, uint32_t fn) { if (size_t(i) < w.hold.size()) w.hold[size_t(i)].fn = fn; }
void own_release(void) { w.left = 0; w.released++; }
uint64_t own_out(int i, int k) { return OUT + uint64_t(i) * 0x100 + uint64_t(k) * 16; }
double own_load(void) { return 0.6; }
int own_route(int slot, float (*p)[4], int most, uint32_t* sum) {
    if (slot != w.race) w.bad++;
    const int n = int(w.way.size());
    for (int i = 0; i < n; i++) { const int k = w.back ? n - 1 - i : i; p[i][0] = float(w.way[k].x), p[i][1] = float(w.way[k].y), p[i][2] = float(w.height(w.at[k])), p[i][3] = 0; }
    return *sum = unsigned(n), n;
}
int own_cars(own_car* c, int) {
    c[0] = {0x1000, 0x9000, 0x40007, {float(w.x), float(w.y), float(w.height(w.s) + 0.5)}, {float(std::cos(w.nose)), float(std::sin(w.nose))}};
    int n = 1;
    for (size_t i = 0; i < w.cars.size(); i++, n++) {
        const Vec p = w.point(w.cars[i].s, w.cars[i].d);
        const double h = w.heading(w.cars[i].s) + (w.cars[i].v < 0 ? M_PI : 0);
        c[n] = {0x2000 + i * 0x100, (w.bikes ? 0x9100 : 0x9000) + i % 3, uint32_t(0x40010 + i), {float(p.x), float(p.y), float(w.height(w.cars[i].s) + 0.5)}, {float(std::cos(h)), float(std::sin(h))}};
    }
    return n;
}
int g_feet;  // Semi Auto Drive: what the player does
int own_feet(void) { return g_feet; }
int own_kind(const uint64_t e[2]) { return e[0] >= 0x600 && e[0] < 0x700 ? 3 : e[0] >= 0x500 && e[0] < 0x600 ? 2 : 0; }
int own_entity(uint64_t obj, uint64_t e[2]) { if (obj < 0x2000) return -1; e[0] = 0x500 + (obj - 0x2000) / 0x100, e[1] = 0; return 0; }
int own_model(uint64_t model, uint64_t* key) { return *key = model << 32, 0; }
double own_now(void) { return w.t; }
// four wheels that turn as the car goes, a little faster with gas and slower on the brakes
static std::map<int, std::string> g_courses;
int own_course(int i, void* b, int size, int write) {
    if (write) return g_courses[i].assign(static_cast<char*>(b), size_t(size)), size;
    if (!g_courses.count(i) || int(g_courses[i].size()) > size) return -1;
    return memcpy(b, g_courses[i].data(), g_courses[i].size()), int(g_courses[i].size());
}
int own_me(own_car*) { return 0; }
int own_wheels(const uint64_t*, uint64_t* at, int most) { for (int i = 0; i < 4 && i < most; i++) at[i] = 0x100000 + uint64_t(i) * 0x2000; return 4; }
int own_peek(uint64_t at, void* to, int n) {
    const int o = int((at - 0x100000) % 0x2000);
    const float r = 0.34f, turns = float(w.v / 0.34 * (1 + 0.03 * w.gas - 0.05 * w.brake));
    memset(to, 0, size_t(n));
    if (o <= 0x1290 && o + n >= 0x1294) memcpy(static_cast<char*>(to) + 0x1290 - o, &r, 4);
    if (o <= 0x9a0 && o + n >= 0x9a4) memcpy(static_cast<char*>(to) + 0x9a0 - o, &turns, 4);
    return 0;
}
void own_wait(int ms) { w.t += ms / 1000.; }
static double g_thinks = 0; // the longest that it took on average between two lines of the log, ms
void own_log(const char* lvl, const char* fmt, ...) {
    char l[600]; va_list a; va_start(a, fmt); vsnprintf(l, sizeof l, fmt, a); va_end(a);
    if (const char* k = strstr(l, "thinks for")) g_thinks = std::max(g_thinks, atof(k + 10));
    if (!g_show) return; va_list ap; va_start(ap, fmt); printf("%.1f [%s] ", w.t, lvl); vprintf(fmt, ap); printf("\n"); va_end(ap); }
int own_get(const char* key, char* text, size_t size) { const auto i = g_file.find(key); if (i == g_file.end()) return 0; snprintf(text, size, "%s", i->second.c_str()); return 1; }
void own_set(const char* key, const char* text) { g_file[key] = text; }
}

static int fails = 0;
#define CHECK(c, m) do { const bool ok_ = (c); printf("%s %s\n", ok_ ? "ok  " : "FAIL", m); fails += !ok_; } while (0)
static void road(const std::vector<std::pair<double, double>>& parts) { // m, and by how much it turns
    double h = 0.3;
    Vec p{1000, 2000};
    w = World(), w.way = {p}, w.at = {0};
    for (const auto& [m, turn] : parts)
        for (double done = 0; done < m - 1; done += 8) h += turn * 8 / m / 2, p = p + Vec{std::cos(h), std::sin(h)} * 8, h += turn * 8 / m / 2, w.way.push_back(p), w.at.push_back(w.at.back() + 8);
    w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = 0.3;
}
static void go(const char* what, double seconds) {
    own_trip t = {{0x1E, 0x1F}, {0x3E, 0x3F}, 0x40007, w.race, w.race, {float(w.way.back().x), float(w.way.back().y), 10}, w.over, w.craft};
    w.stopAt = seconds, g_own_stop = 0, g_thinks = 0;
    if (g_show) printf("==== %s\n", what);
    own_drive(&t);
    printf("     %s: %.0f s, %.0f of %.0f m, top %.0f km/h, %.0f km/h on average, walls %d, hits %d, first at %.0f s, asks %d (%d at most), state %d %s\n", what, w.t, w.far, w.length(), w.top * 3.6, w.far / w.t * 3.6, w.walls, w.hits, w.first, w.asks, w.most, g_own_state, own_why());
}
static int part = -1, now_ = 0;
#define PART if (now_++ == part || part < 0)
int main(int argc, char** argv) { // a number: only that part; a second argument: with the log
    g_show = argc > 2;
    if (argc > 1) part = atoi(argv[1]);
    if (getenv("CHASE")) g_own_chase = atof(getenv("CHASE"));
    const std::vector<std::pair<double, double>> town = {{400, 0}, {96, -1.57}, {304, 0}, {64, 1.57}, {504, 0}, {80, 0.8}, {80, -0.8}, {504, 0}, {56, -1.57}, {304, 0}};
    PART {
    road(town), go("an empty road, nothing known yet", 200);
    CHECK(w.first > 0 && w.states[OWN_NEEDS] && w.states[OWN_TESTS], "first the test: the game's driver takes it there");
    CHECK(g_own_state == OWN_AT_END && w.far > w.length() - 40, "drives to where the road ends");
    CHECK(!w.walls && w.top > 27, "no wall, and faster than the test");
    CHECK(!w.bad && w.cleared >= 2 && !w.left, "the arguments are right, the game's driver is sent away, the wheel is let go");
    CHECK(g_file["hands"] == "1", "what was found out is kept");
    }
    PART {
    g_file.clear(), g_file["hands"] = "1", road(town), w.hill = 3, w.back = true;
    for (int i = 0; i < 12; i++) w.cars.push_back({120. + i * 170, i % 3 ? 0 : 3.7, 11, false});
    go("traffic, hills, stored backwards", 240);
    CHECK(!w.states[OWN_TESTS] && w.first < 6 && w.far > w.length() - 40, "the second time without a test, and there");
    CHECK(w.walls + w.hits <= 1 && !w.bad, "past the others");
    CHECK(g_thinks > 1 && g_thinks < 400, "it does not ask anew because it moves: 0.4 s at a crawl at most");
    }
    PART {
    g_file.clear(), g_file["hands"] = "1", road(town);
    for (double s : {300., 620., 1000.}) w.cars.push_back({s, 0, 0, true});
    go("cars that stand in the lane", 240);
    CHECK(w.far > w.length() - 40 && w.walls + w.hits <= 1, "round what stands there");
    }
    PART {
    g_file.clear(), g_file["hands"] = "1", road(town), w.pauseAt = 20, go("paused for a while", 240);
    CHECK(w.far > w.length() - 40 && !w.walls, "a pause does no harm");
    }
    PART {
    g_file.clear(), road(town), w.accept = 2, go("a game that takes the second way", 300);
    CHECK(g_file["hands"] == "2" && w.far > w.length() - 40 && !w.bad, "finds the second way");
    }
    PART {
    g_file.clear(), road(town), w.flip = -1, go("a wheel the other way round", 300);
    CHECK(g_file["hands_flipped"] == "1" && w.far > w.length() - 40, "finds that too");
    }
    PART {
    g_file.clear(), road({{3000, 0}, {80, 0.4}}), w.accept = 9, go("a game that takes none", 400);
    CHECK(g_own_state == OWN_GAVE_UP && *own_why(), "gives up and says why");
    }
    PART {
    g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
    road({{400, 0}, {200, 3.1416}, {400, 0}, {200, 3.1416}}), w.race = true, w.grid = 5;
    go("a race, round and round", 150);
    CHECK(w.gone > 2 * w.length() && !w.walls && !w.bad, "a race: waits for the start, and goes round without a stop where it began");
    CHECK(w.top > 38, "a race: fast");
    }
    for (int known = 0; known < 2; known++) PART {  // Formula GTA's practised racing line, and the same course 3 km away, where nobody knows it
        int walls = 0, least = 99;  // one start says little where nobody knows the course: a tenth of a second earlier or later it is 0 or 2 walls
        for (const double grid : {5.29, 5.57, 5.}) {
        if (known && grid != 5) continue;
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        w = World(), w.race = true, w.grid = grid, w.lo = -7.5, w.hi = 7.5;
        for (const auto& p : BEACH) { const Vec at{p[0] + (known ? 0 : 3000), p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
        w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
        w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
        go(known ? "Beach Blast, its racing line" : "Beach Blast, as a course nobody knows", 260);
        walls += w.walls, least = std::min(least, int(w.laps));
        }
        printf("     the last lap: %.1f s\n", w.lap);
        CHECK(least >= 2 && !w.bad && walls <= (known ? 1 : 4), known ? "racing line: round and round, off the walls" : "no racing line: goes round all the same");
        CHECK(known ? w.lap < 87 : w.lap > 87, known ? "racing line: a faster lap" : "no racing line: the lap to compare with");
        bool kept = false; for (const auto& [k, v] : g_file) kept |= !k.compare(0, 6, "bends_") && v.size() > 40;
        CHECK(kept, "what it learned of the bends is kept");
    }
    PART {  // that same unknown course, learned in one race, in the next
        double laps[2] = {};
        g_courses.clear();
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        for (int again = 0; again < 2; again++) {
            w = World(), w.race = true, w.grid = 5, w.lo = -7.5, w.hi = 7.5;
            for (const auto& p : BEACH) { const Vec at{p[0] + 3000, p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
            w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
            w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
            go(again ? "the course that it learned" : "a course that nobody knows, to learn it", 200);
            laps[again] = w.lap;
            printf("     the last lap: %.1f s\n", w.lap);
            CHECK(w.laps >= 2 && !w.bad && w.walls <= 1, again ? "its own racing line: round and round, off the walls" : "it goes round, and learns");
            CHECK(g_courses.size() == 1, "one course kept");
        }
        CHECK(laps[1] < laps[0] - 1.5, "the next race on it is faster");
    }
    PART {  // and one of wide and narrow bends, 12 m of road
        double far[2] = {};
        g_courses.clear();
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        for (int again = 0; again < 2; again++) {
            road({{504, 0}, {120, 1.5708}, {200, 0}, {64, 1.5708}, {504, 0}, {120, 1.5708}, {200, 0}, {64, 1.5708}}), w.race = true, w.grid = 5, w.lo = -6, w.hi = 6;
            go(again ? "the oval that it learned" : "an oval that nobody knows", 95);
            far[again] = w.far;
            if (again) CHECK(!w.walls && !w.bad, "off the walls");
        }
        CHECK(far[1] > far[0] + 100, "and gets further");
    }
    for (int wide = 0; wide < 3; wide++) PART {  // v2.0.104 on the console: behind somebody who stands on the course, 10 s
        // Four abreast is a matter of luck: a metre more or less decides it. So five places evenly apart, of which most have to go well.
        int past = 0, of = 0;
        for (const int off : {-10, -5, 0, 5, 10}) {
        if (wide < 2 && off) continue;
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        w = World(), w.race = true, w.grid = 5, w.lo = -12, w.hi = 12;  // 22 m of free road there, as its log says
        for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
        w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
        w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
        double s = 0, d = 0; w.find({1798, 957}, &s, &d);
        for (int i = 0; i <= wide + 1; i++) w.cars.push_back({s - 640 + off + 3 * i, d - 3.3 + 3.3 * i, wide == 3 ? 0. : 21., false, s - 10});  // they drive there, brake and stay
        static const char* const what[] = {"two of the others halt in the way", "three of them", "four of them"};
        go(what[wide], 90);
        past += w.gone + w.s > 1200, of++;
        CHECK(!w.walls && w.hits <= 1 && !w.bad, "in a race: around others who halt there without more than a touch");
        }
        printf("     past them: %d of %d\n", past, of);
        CHECK(past * 2 > of, "in a race: past others who halt there");
        printf("     the last lap: %.1f s\n", w.lap);
    }
    PART {  // among the others: some it catches up with, some who come from behind
        double lost[2] = {};
        for (int less = 0; less < 2; less++) {  // the second time on a road that holds a third less than was learned before
            if (!less) g_file.clear(); g_file["hands"] = "1", g_file["hands_flipped"] = "0";
            w = World(), w.race = true, w.grid = 5, w.lo = -7.5, w.hi = 7.5;
            if (less) w.holds = 9.5;
            for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
            w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
            w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
            if (!less) for (int i = 0; i < 6; i++) w.cars.push_back({60. + i * 45, i % 2 ? 2.5 : -2.5, 19. + i % 3, false});
            go(less ? "less grip than the last time" : "among six others", 190);
            CHECK(w.hits <= 3 && w.walls <= (less ? 5 : 2) && !w.bad && w.gone + w.s > (less ? 4000 : 4500), less ? "less grip: gets round" : "past the others");
        }
    }
    PART {  // Beach Blast's grid as on the console: 26 m beside the course and 57 degrees off its way
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        w = World(), w.race = true, w.grid = 5, w.lo = -34, w.hi = 12;
        for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
        w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
        double s = 0, d = 0; w.find({1926, 296}, &s, &d);
        w.x = 1926, w.y = 296, w.s = s, w.d = d, w.nose = w.course = w.heading(s) + 1;
        printf("     the grid: %.0f m along, %.1f m beside, nose %.0f degrees\n", s, d, w.nose * 57.3);
        go("the grid beside the course", 13);
        w.find({w.x, w.y}, &s, &d);
        printf("     8 s after the start: %.0f m, %.1f m beside, %.0f km/h\n", w.gone + w.s, d, w.v * 3.6);
        CHECK(!w.walls && !w.bad && std::fabs(d) < 4 && w.v > 30, "from the grid straight into the course");
    }
    PART {  // AutoDrive 2.0: the same course without what AutoDrive V knows of racing
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        w = World(), w.race = true, w.grid = 5, w.lo = -7.5, w.hi = 7.5, w.craft = 0;
        for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
        w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
        w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
        go("AutoDrive 2.0 on its racing line", 260);
        printf("     the last lap: %.1f s\n", w.lap);
        bool kept = false; for (const auto& [k, v] : g_file) kept |= !k.compare(0, 6, "bends_");
        CHECK(!kept && !w.walls && !w.bad && w.lap > 86.5 && w.lap < 90, "AutoDrive 2.0: as before, and learns no bends");
    }
    PART {  // Airport Run on the console: ramps that looks take for a wall, on a practised line
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        w = World(), w.race = true, w.grid = 5, w.lo = -7.5, w.hi = 7.5, w.ramps = {500, 1100, 1700};
        for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
        w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
        w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
        go("ramps on the racing line", 190);
        printf("     the last lap: %.1f s\n", w.lap);
        CHECK(w.laps >= 1 && w.lap < 95 && !w.walls && !w.bad, "over them, along its line");
    }
    PART {  // v2.0.115 on the console: a bump from 114 to 107 km/h, and then it stood still before what lay on its line
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        w = World(), w.race = true, w.grid = 5, w.lo = -7.5, w.hi = 7.5, w.ramps = {500, 1100, 1700}, w.bumps = {440, 1030, 1640};
        for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
        w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
        w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
        go("a bump before each of them", 190);
        printf("     the last lap: %.1f s, %d bumps left\n", w.lap, int(w.bumps.size()));
        CHECK(w.laps >= 1 && w.bumps.empty() && w.lap < 95 && !w.walls && !w.bad, "a bump: it goes on along its line");
    }
    PART {  // up to v2.0.78 it thought for 2 s at a time here, and stood for good
    g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
    road({{800, 0}, {120, 0.5}, {600, 0}}), w.s = 60;
    for (int i = 0; i < 4; i++) w.cars.push_back({68 + i * 7., 0, 0.01, false});
    for (int i = 0; i < 3; i++) w.cars.push_back({64 + i * 9., 3.7, 1, false});
    const Vec at = w.point(w.s, 0); w.x = at.x, w.y = at.y;
    go("close behind a queue, and the other lane creeps on", 45);
    CHECK(w.far > 700 && !w.hits && !w.walls && !w.bad, "gets out of a queue and past it");
    CHECK(g_thinks < 500, "it does not wait for what the other roads are like");
    }
    PART {
    g_file.clear(), g_file["hands"] = "1", road({{500, 0}, {24, -1.57}, {300, 0}, {24, 1.57}, {300, 0}}), go("street corners", 120);
    printf("     indicators: %d on the straight, %d right, %d left, %d wrong\n", w.straight, w.right, w.lefts, w.wrong);
    CHECK(!w.straight && w.right > 10 && w.lefts > 10 && !w.wrong && !g_own_turn, "it signals the turns, the right way, and only them");
    }
    PART {
    for (int over = 0; over < 2; over++) {
        g_file.clear(), g_file["hands"] = "1", road({{1200, 0}}), w.over = over;
        for (double d : {-1.5, 0., 1.5}) w.folk.push_back({600, d}), w.folk.push_back({900, d});
        go(over ? "people on the road, type racing" : "people on the road, type own", 120);
        printf("     over them for %d frames, %.0f km/h at the slowest there\n", w.ran, w.least * 3.6);
        CHECK(w.far > w.length() - 40 && !w.walls && !w.bad, "gets there");
        CHECK(over ? w.ran > 0 && w.least > 25 : !w.ran, over ? "racing: straight on, without slowing down for them" : "own: round them");
    }
    g_file.clear(), g_file["hands"] = "1", road({{900, 0}}), w.over = true;
    for (double d : {-1., 0., 1.}) w.folk.push_back({4.5, d});
    go("they stand right in front of it", 60);
    CHECK(w.far > w.length() - 40 && !w.walls && w.t < 45, "racing: sets off all the same");
    }
    PART {  // Semi Auto Drive
    double far[4], top[4];
    for (int feet : {0, 1, 2, 3}) {
        g_file.clear(), g_file["hands"] = "1", road({{700, 0}, {200, 0.15}, {2500, 0}}), g_feet = feet;
        go(feet == 0 ? "by itself" : feet == 1 ? "the player holds R2" : feet == 2 ? "the player holds L2" : "the player steers", 14);
        far[feet] = w.far, top[feet] = w.top;
        printf("     %.0f m, %.0f km/h at most, %.0f now, steering told %.2f\n", w.far, w.top * 3.6, w.v * 3.6, w.steer);
        CHECK(!w.walls && !w.bad, "semi: stays on the road");
    }
    g_feet = 0;
    CHECK(far[1] >= far[0] - 5 && far[1] > 300, "semi: R2: all the gas, and it steers through the bend");
    CHECK(far[2] < 100 && far[3] < 200, "semi: L2: it stands; the stick: it leaves the car alone");
    }
    PART {  // v2.0.119 on the console: into the car in front of it before the start
        for (double from : {5., 9., 1e9}) {
            g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
            road({{600, 0}, {200, 0.6}, {600, 0}}), w.race = true, w.grid = 5, w.s = 60;
            const Vec at = w.point(60, 0); w.x = at.x, w.y = at.y;
            w.cars.push_back({69, 0, 30, false, 1e9, from});
            go(from > 99 ? "on the grid: the car in front never goes" : "on the grid behind a car that goes later", from > 99 ? 40 : 20);
            printf("     %.0f m, %.0f km/h at most\n", w.far, w.top * 3.6);
            CHECK(!w.hits && !w.walls && !w.bad && w.far > 200, "it waits for him, and gets away");
        }
    }
    PART {  // nitrous: the car has it, burns it though the game says that it has none, has none
        double far[3];
        for (int nitro : {0, 1, 2}) {
            g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
            road({{900, 0}, {200, 0.4}, {900, 0}}), w.race = true, w.grid = 5, w.craft = 2, w.nitro = nitro;
            go("AutoDrive Race and nitrous", 26), far[nitro] = w.far;
            printf("     nitrous %d: burnt %.1f s, %.0f m\n", nitro, w.burnt, w.far);
            CHECK(!w.walls && !w.bad && (nitro ? w.burnt > 1 : w.burnt == 0), "on the road, and burns what it has");
        }
        CHECK(far[1] > far[0] + 30 && far[2] > far[0] + 30, "it helps");
    }
    PART {  // AutoDrive Race on a known course: sooner round than AutoDrive V
        double lap[2] = {};
        for (int i : {0, 1}) {
            g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
            w = World(), w.race = true, w.grid = 5, w.lo = -7.5, w.hi = 7.5, w.craft = i + 1;
            for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
            w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
            w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
            go(i ? "AutoDrive Race" : "AutoDrive V", 190), lap[i] = w.lap;
            CHECK(!w.walls && !w.bad && w.lap > 60, "a lap without a wall"); printf("     %.1f s\n", w.lap);
        }
        CHECK(lap[1] < lap[0] - 1.5, "AutoDrive Race is sooner round");
    }
    PART {  // motorcycles that stand all over the road: over them in a race, round or behind them where nobody may be run over
        for (int over : {1, 0}) {
            g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
            road({{1400, 0}}), w.race = true, w.grid = 5, w.craft = 2, w.over = over, w.bikes = true;
            for (double d : {-3., -1.5, 0., 1.5, 3., 4.5, 6.}) w.cars.push_back({700, d, 0, true});
            go(over ? "motorcycles in the way" : "and where they count", 40);
            printf("     slowest near them %.0f km/h, touched for %d frames\n", w.least * 3.6, w.over_);
            CHECK(over ? w.least > 25 && w.over_ && !w.bad && w.far > 1200 : (w.far < 705 || w.least < 25) && !w.bad, "motorcycles");
        }
    }
    PART {  // Aggressive: three abreast who are slower. The others wait behind them; it pushes through
        double far[2] = {};
        for (int rough : {0, 1}) {
            g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
            road({{2600, 0}}), w.race = true, w.grid = 5, w.over = true, w.craft = rough ? 4 : 2;
            for (double d : {-3., 0.2, 3.4, 6.6}) w.cars.push_back({120, d, 15, false});
            go(rough ? "Aggressive behind a wall of cars" : "AutoDrive Race behind it", 70), far[rough] = w.far;
            printf("     %.0f m, %d touches\n", w.far, w.hits);
            CHECK(!w.walls && !w.bad && (rough ? w.hits > 0 : w.hits <= 2), "a wall of cars");
        }
    }
    PART {  // Aggressive and Formula GTA round a known course
        for (int craft : {2, 4}) {
            g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
            w = World(), w.race = true, w.grid = 5, w.lo = -7.5, w.hi = 7.5, w.craft = craft;
            for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
            w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
            w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
            if (craft == 4) for (int i = 0; i < 6; i++) w.cars.push_back({60. + i * 45, i % 2 ? 2.5 : -2.5, 19. + i % 3, false});
            go(craft == 4 ? "Aggressive among six others" : "Formula GTA", 190);
            printf("     the last lap: %.1f s\n", w.lap);
            CHECK(w.walls <= (craft == 4 ? 3 : 0) && !w.bad && w.lap > 60 && w.lap < 90, "a lap");
        }
    }
    PART {  // v2.0.121 on the console: slower cars in the way, and past them beside the road, into a post
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        road({{1500, 0}}), w.race = true, w.grid = 5, w.over = true, w.craft = 2, w.lo = -10, w.hi = 8, w.isle = 200, w.isleTo = 1300;
        for (int i = 0; i < 3; i++) for (double d : {0.3, 3.4, 6.4}) w.cars.push_back({130. + i * 180 + d, d, 14. + i, false});
        go("posts beside the road", 60);
        printf("     beside the road for %d frames, %.0f m\n", w.onIsle, w.far);
        CHECK(!w.hits && !w.bad && w.far > 700, "it stays on the road");
    }
    PART {  // Max Everything: as built, with it, and when what presses the car down gives it nothing
        double lap[3] = {};
        for (int max : {0, 1, 2}) {
            g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
            w = World(), w.race = true, w.grid = 5, w.lo = -7.5, w.hi = 7.5, w.craft = 2, w.gives = max == 1 ? 0.5 : 0;
            for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
            w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
            w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
            g_own_push = 0x700, g_own_grip = g_own_dirt = g_own_stops = max ? 3 : 1;
            go(max == 0 ? "as built" : max == 1 ? "Max Everything" : "and it gives no grip", 190);
            g_own_push = 0, g_own_grip = g_own_dirt = g_own_stops = 1, lap[max] = w.lap;
            printf("     the last lap: %.1f s, pushed in %d frames\n", w.lap, w.presses);
            CHECK(!w.bad && w.walls <= (max == 2 ? 4 : 0) && (max ? w.presses > 1000 : !w.presses), "a lap with it");
        }
        CHECK(lap[1] < lap[0] - 2 && lap[2] < lap[0] + 6, "faster with it");
    }
    PART {  // v2.0.122 on the console, Little Cuba Run: past slower cars over the road's edge, where the ground looks like road too
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        const race_lines::Track& c = race_lines::kTracks[std::size(race_lines::kTracks) - 1];
        w = World(), w.race = true, w.grid = 5, w.craft = 2, w.over = true, w.lo = -12, w.hi = 12, w.paves = true, w.rooms = course::roomsOf(c);
        for (const Vec& at : course::courseLine(c, nullptr, nullptr)) w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at);
        w.x = w.way[0].x, w.y = w.way[0].y, w.nose = w.course = w.heading(1);
        for (int i = 0; i < 12; i++) w.cars.push_back({150. + i * 200, i % 2 ? 1.2 : -1.2, 15. + i % 3, false});
        go("Little Cuba Run among slower cars", 90);
        printf("     %.0f m, %d frames a metre beyond the edges\n", w.gone + w.s, w.beyond);
        CHECK(!w.bad && w.gone + w.s > 1700 && w.beyond < 15, "not a metre beyond the edges, among others");
    }
    PART {  // and it stood 17 s behind cars that stood there
        g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
        road({{1500, 0}}), w.race = true, w.grid = 5, w.over = true, w.craft = 2, w.yields = true;
        for (double d : {-4.6, -1.9, 0.8, 3.5, 6.2}) w.cars.push_back({300, d, 0, false});
        go("behind cars that stand all over the road", 60);
        CHECK(!w.bad && !w.walls && w.far > 700, "it pushes one of them aside");
    }
    PART {  // Stick to ground: over hills it is pressed down on the crests, and not at all when it is off
        for (int stick : {0, 1, 2}) {
            g_file.clear(), g_file["hands"] = "1", g_file["hands_flipped"] = "0";
            road({{2600, 0}}), w.race = true, w.grid = 5, w.craft = 2, w.hills = 3;
            g_own_push = 0x700, g_own_stick = stick;
            go(stick ? "over hills, pressed down" : "over hills", 60);
            g_own_push = 0, g_own_stick = 0;
            printf("     %.0f m, pushed in %d frames, %.1f m/s2 at most\n", w.far, w.presses, w.hardest);
            CHECK(!w.bad && !w.walls && w.far > 1500 && (stick ? w.presses > 100 && w.hardest > 3 && w.hardest <= 8.01 * stick : !w.presses), "stick to ground");
        }
    }
    printf("FAILS: %d\n", fails);
    return fails != 0;
}
