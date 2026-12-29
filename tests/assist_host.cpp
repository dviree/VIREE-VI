// Race Assist (payload/own/assist.cpp) in a made-up game: somebody steers along Beach Blast, not too well, and never touches a pedal.
// g++ -std=c++20 -O2 -fno-exceptions -fno-rtti -w -Ipayload tests/assist_host.cpp payload/own/assist.cpp -o /tmp/xp_assist && /tmp/xp_assist   (must print FAILS: 0)
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "own/assist.h"
#include "own/pilot.h"
#include "own/course.h"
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
int own_model(uint64_t, uint64_t* key) { return *key = 0x77ull << 32, 0; }
void own_log(const char* lvl, const char* fmt, ...) { if (!g_show) return; va_list a; va_start(a, fmt); printf("%.1f [%s] ", w.t, lvl); vprintf(fmt, a); printf("\n"); va_end(a); }
int own_get(const char* key, char* text, size_t size) { const auto i = g_file.find(key); if (i == g_file.end()) return 0; snprintf(text, size, "%s", i->second.c_str()); return 1; }
void own_set(const char* key, const char* text) { g_file[key] = text; }
}

static int fails = 0;
#define CHECK(c, m) do { const bool ok_ = (c); printf("%s %s\n", ok_ ? "ok  " : "FAIL", m); fails += !ok_; } while (0)
static as_set S;
static as_in I;
static as_out O;
static void start(double s, double d) {
    w = World();
    for (const auto& p : BEACH) { const Vec at{p[0], p[1]}; w.at.push_back(w.way.empty() ? 0 : w.at.back() + gps::length(at - w.way.back())), w.way.push_back(at); }
    w.at.push_back(w.at.back() + gps::length(w.way[0] - w.way.back())), w.way.push_back(w.way[0]);
    const Vec p = w.point(s, d), q = w.point(s + 2, d);
    w.x = p.x, w.y = p.y, w.nose = std::atan2(q.y - p.y, q.x - p.x), w.s = s, w.d = d;
    S = {3, 0, 1, 1, 95, 10, 1, 1, 1, 1, 1, 0}, I = as_in(), O = as_out(), I.pad = I.race = I.ground = 1;
    own_trip t = {{1, 2}, {3, 4}, 5, 1, 1};
    as_begin(&t, 0);
}
// One frame of the game. The driver looks 0.45 s ahead at the middle of the road; the pedals do what was told until 100 ms after, then what the player's own say.
static bool g_racer = false; // he steers along the practised line
static double g_hand = 0;  // what else the player does with the wheel
static void frame(double own_gas = 0, double own_brake = 0) {
    const double dt = 1 / 40.;
    static double next = 0;
    if (w.t < 0.01) next = 0;
    I.now = w.t, I.dt = float(dt), I.at[0] = float(w.x), I.at[1] = float(w.y), I.v[0] = float(std::cos(w.nose) * w.v), I.v[1] = float(std::sin(w.nose) * w.v);
    I.nose[0] = float(std::cos(w.nose)), I.nose[1] = float(std::sin(w.nose)), I.wheel = float(w.wheel), I.gas = float(w.gas), I.brake = float(w.brake), I.l2 = own_brake > 0, I.r2 = own_gas > 0;
    if (w.t >= next) next = w.t + 0.2, as_look(w.t, I.at, I.nose, I.race ? 1 : -1, &S);
    as_step(&I, &S, &O);
    static double toldGas = 0, toldBrake = 0;
    if (O.tell_gas) toldGas = O.gas, w.gasTill = w.t + 0.1;
    if (O.tell_brake) toldBrake = O.brake, w.brakeTill = w.t + 0.1;
    w.gas = w.t < w.gasTill ? toldGas : own_gas, w.brake = w.t < w.brakeTill ? toldBrake : own_brake;
    Vec aim = w.point(w.s + 6 + 0.45 * w.v, w.wobble * std::sin(w.t * 0.7));
    if (g_racer) {
        static std::vector<Vec> line;
        if (line.empty()) { std::vector<Vec> r = w.way; std::vector<double> z(r.size()), pace; double off; course::practised(&r, &z, &pace, &off), line = r; }
        double least = 1e9; Vec best;
        for (const Vec& q : line) if (const double l = gps::length(q - aim); l < least) least = l, best = q;
        aim = best;
    }
    aim = aim - Vec{w.x, w.y};
    const double off = std::remainder(std::atan2(aim.y, aim.x) - w.nose, 2 * M_PI), wants = 2 * std::sin(off) / std::max(gps::length(aim), 4.);
    w.wheel += (std::clamp(wants / pilot::Hands::turnsBy(w.v) / 1.6 + g_hand, -1., 1.) - w.wheel) * std::min(1., dt / 0.08);
    const double asked = w.wheel * pilot::Hands::turnsBy(w.v) * 1.6 * w.v, can = w.holds / std::max(w.v, 1.);
    w.slid += std::fabs(asked) > 1.05 * can ? dt : 0;
    w.turns += (std::clamp(asked, -can, can) - w.turns) * std::min(1., dt / 0.1);
    w.v += w.gas * w.pulls * (1 - w.v / 62) * dt, w.v = std::max(0., w.v - (w.stops * w.brake + 0.02 * w.v) * dt), w.top = std::max(w.top, w.v);
    w.nose += w.turns * dt, w.x += std::cos(w.nose) * w.v * dt, w.y += std::sin(w.nose) * w.v * dt, w.t += dt;
    const double was = w.s;
    w.find({w.x, w.y}, &w.s, &w.d);
    if (w.s < was - w.length() / 2) w.laps++, w.lap = w.t - w.lapAt, w.lapAt = w.t;
    w.worst = std::max(w.worst, std::fabs(w.d)), w.since++;
    for (Car& o : w.cars) {
        o.s = std::fmod(o.s + o.v * dt, w.length());
        const double by = o.s - w.s;
        if (std::fabs(by) < 4.8 && std::fabs(o.d - w.d) < 2) { if (w.since > 40) w.hits++; w.since = 0; if (by > 0) w.v = std::min(w.v, std::max(o.v - 1, 0.)); }
    }
    static double said = 0;
    if (w.t < 0.05) said = 0;
    if (g_show && w.t > said) said = w.t + 1, printf("%.1f s %.0f d %.1f %.0f km/h wants %.0f corner %.0f in %.0f gas %.2f brake %.2f %s (%s) grip %.1f brakes %.1f\n", w.t, w.s, w.d, w.v * 3.6, O.wants, O.corner, O.corner_at, w.gas, w.brake, O.state, O.why, O.grip, O.brakes);
}
static void go(double seconds) { for (const double till = w.t + seconds; w.t < till;) frame(); }
static void lapped(const char* what) { printf("     %s: lap %.1f s, top %.0f km/h, %.1f m off the middle at most, %.1f s beyond the grip, hits %d\n", what, w.lap, w.top * 3.6, w.worst, w.slid, w.hits); }

int main(int argc, char**) {
    g_show = argc > 1;
    double laps[9] = {};
    start(5, 0), go(3); CHECK(w.v == 0 && !O.drives && !strcmp(O.state, "waits for the start"), "on the grid: nothing before the start");
    w.cars.push_back({12, 3, 15}), go(1.5); CHECK(O.drives && w.v > 3, "the others go: so does it");
    for (int mode = 1; mode <= 8; mode++) {
        g_racer = mode > 4;
        start(5, 0), S.mode = (mode - 1) % 4 + 1, w.v = 3, go(260), laps[mode] = w.lap;
        const char* const names[] = {"", "comfort", "sport", "racing", "aggressive racing", "comfort, on the racing line", "sport, on the racing line", "racing, on the racing line", "aggressive racing, on the racing line"};
        lapped(names[mode]);
        CHECK(w.laps >= 2 && w.worst < 7 && true, "round and round, without a pedal of the player's");
    }
    CHECK(laps[1] > laps[2] && laps[2] > laps[3] && laps[3] > laps[4], "each mode is faster than the one before");
    g_racer = false;
    CHECK(g_file.empty(), "nothing is kept before it ends"); as_end(); CHECK(g_file.count("car_0000007700000000"), "and then what it learned of the car");
    { double n[7]; sscanf(g_file.begin()->second.c_str(), "%lf %lf %lf %lf %lf %lf %lf", n, n + 1, n + 2, n + 3, n + 4, n + 5, n + 6); printf("     learned: %s\n", g_file.begin()->second.c_str());
      CHECK(n[0] == 1 && n[3] == 1, "not how it steers: that is the player's hand"); CHECK(n[5] > 7 && n[5] < 15 && n[4] < 16, "how it brakes and holds: 13 there, rather a little less than too much"); }
    start(5, 0), S.line = 0, w.v = 3, go(260), lapped("the game's own line"); CHECK(w.laps >= 2 && w.worst < 7 && !O.line, "along the game's line too");
    start(5, 0), w.wobble = 3.5, w.v = 3, go(260), lapped("a driver who weaves"); CHECK(w.laps >= 2 && w.worst < 10, "a driver who weaves gets round");
    g_file.clear(), start(5, 0), w.holds = 9, w.stops = 9, I.rain = 1, w.v = 3, go(260), lapped("rain, a third less grip"); CHECK(w.laps >= 1 && w.worst < 9, "rain: earlier and slower");
    start(5, 0), S.most = 100, w.v = 3, go(120); CHECK(w.top * 3.6 < 104, "a limit of 100 km/h holds");
    // The pedals are the player's at once.
    start(5, 0), w.v = 3;
    while (!(O.drives && O.brake > 0.2)) frame();
    { int told = 0; const double from = w.v; for (int i = 0; i < 20; i++) frame(0, 1), told += O.tell_gas || O.tell_brake; CHECK(told == 1 && w.v < from - 4, "L2 while it brakes: told once, then nothing of ours"); }
    go(1); CHECK(O.drives, "L2 let go: it goes on");
    while (O.gas < 0.8) frame();
    { double gas = 1; for (int i = 0; i < 5; i++) frame(0, 1), gas = std::min(gas, w.gas); CHECK(gas == 0 && w.brake == 1, "L2 while it gives gas: gas off in the same frame"); }
    go(1); while (O.brake < 0.2) frame();
    { int told = 0; for (int i = 0; i < 20; i++) frame(1, 0), told += O.tell_gas || O.tell_brake; CHECK(told == 1 && w.brake == 0 && w.gas == 1 && !strcmp(O.state, "you give gas"), "R2: the player's gas counts, and its brakes let go"); }
    I.r2 = 0, S.hands = 0, go(1); { int told = 0; for (int i = 0; i < 20; i++) frame(1, 0), told += O.drives; CHECK(told == 20, "R2 without that setting: it goes on"); }
    S.hands = 1, go(1);
    S.gas = 0, frame(); CHECK(!O.tell_gas && O.tell_brake, "gas off in the settings"); S.gas = 1, S.brake = 0, frame(); CHECK(O.tell_gas && !O.tell_brake, "brakes off in the settings"); S.brake = 1;
    I.pad = 0, frame(); CHECK(!O.tell_gas && !O.tell_brake, "no controller: hands off"); I.pad = 1;
    I.handbrake = 1, frame(); CHECK(!O.tell_gas && !O.tell_brake, "the handbrake: hands off"); I.handbrake = 0, go(1);
    I.race = 0, go(0.3); CHECK(!O.tell_gas && !O.tell_brake && !O.route, "the race is over while it brakes or not: hands off"); I.race = 1;
    // Off the road, the other way, against a wall.
    start(400, 0), w.v = 25, go(1); { const Vec p = w.point(w.s, 24); w.x = p.x, w.y = p.y; } go(0.4); CHECK(!O.tell_gas && !strcmp(O.state, "off the course"), "off the course: hands off");
    start(400, 0), w.v = 10, go(1), w.nose += M_PI; frame(); go(0.3); CHECK(!O.tell_gas, "turned round: hands off");
    start(400, 0), w.v = 10, go(1); for (int i = 0; i < 200; i++) w.v = 0, frame(); CHECK(!O.tell_gas && strstr(O.state, "it stands"), "against a wall: lets go, and does not back up"); for (int i = 0; i < 4; i++) frame(1, 0); CHECK(!strcmp(O.state, "you give gas"), "R2 there"); 
    // Others.
    start(400, 0), w.v = 40, w.cars.push_back({520, 0, 15}); { bool for_him = false; for (int i = 0; i < 40; i++) frame(), for_him |= !strncmp(O.why, "car", 3), g_show && printf("%.2f s %.1f v %.1f his %.1f %.1f why %s\n", w.t, w.s, w.v, w.cars[0].s, w.cars[0].v, O.why); CHECK(!for_him, "somebody slow far ahead, room beside him: no braking"); }
    start(500, 0), w.v = 45; for (double d : {-8., -5.4, -2.7, 0., 2.7, 5.4, 8.}) w.cars.push_back({620, d, 12}); go(5); CHECK(!w.hits && w.v < 20, "a road full of them: brakes and stays behind");
    S.avoid = 0; start(500, 0), S.avoid = 0, w.v = 45; for (double d : {-5.4, -2.7, 0., 2.7, 5.4}) w.cars.push_back({620, d, 12}); go(10); CHECK(w.hits, "with that off: it does not");
    { double g = 0, d = 0; start(5, 0); w.find({1926, 296}, &g, &d); start(g, d); w.nose += 1; // Beach Blast's grid
      go(2); const bool waits = w.v < 0.5 && !O.drives;
      { const Vec p = w.point(g + 6, d + 6); (void)p; w.cars.push_back({g + 12, d, 8}); } go(2.5);
      const bool off = O.drives && w.v > 5; w.cars.clear(); go(6);
      printf("     the grid 26 m beside the course: %.0f km/h, %.1f m beside it, %s\n", w.v * 3.6, w.d, O.state);
      CHECK(waits, "the grid beside the course: waits"); CHECK(off, "the others go: so does it"); CHECK(O.drives && std::fabs(w.d) < 5 && w.v > 15, "and it helps all the way onto the course"); }
    // Nitrous for the game's driver: round the course at what the bends give.
    { start(5, 0); int lights = 0, bends = 0, all = 0, was = 0; double fill = 1; bool lit = false;
      for (w.v = 20; w.t < 120;) {
          frame(); all++;
          const int now = as_nitro(&I, &S, lit);
          lights += now && !was, was = now; lit = now && fill > 0; fill = std::clamp(fill + (lit ? -.4 : .05) / 40, 0., 1.);
          if (now && I.brake > 0.05) bends++;
          if (lit) w.v += 5 / 40.;
      }
      printf("     nitrous: lit %d times\n", lights); CHECK(lights >= 3 && lights < 40 && !bends, "nitrous on the straights, never while it brakes"); }
    printf("FAILS: %d\n", fails);
    return fails != 0;
}
