// Racecraft (payload/own/racecraft.h): bends learned lap by lap, crests, the fight for a bend, the guard against being carried off.
// g++ -std=c++20 -O2 -fno-exceptions -fno-rtti -w -Ipayload tests/racecraft_host.cpp -o /tmp/xp_craft && /tmp/xp_craft   (must print FAILS: 0)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "own.h"
#include "own/racecraft.h"
using gps::Vec;
static std::map<std::string, std::string> g_file;
extern "C" {
int own_get(const char* key, char* text, size_t size) { const auto i = g_file.find(key); if (i == g_file.end()) return 0; snprintf(text, size, "%s", i->second.c_str()); return 1; }
void own_set(const char* key, const char* text) { g_file[key] = text; }
}
static int fails = 0;
#define CHECK(c, m) do { const bool ok_ = (c); printf("%s %s\n", ok_ ? "ok  " : "FAIL", m); fails += !ok_; } while (0)
static std::vector<Vec> road; static std::vector<double> z;
static void make(double turn) { // 300 m, a bend of 60 m, 300 m
    double h = 0; Vec p; road = {p}, z = {0};
    for (int i = 0; i < 165; i++) { if (i >= 75 && i < 90) h += turn / 15; p = p + Vec{std::cos(h), std::sin(h)} * 4, road.push_back(p), z.push_back(0); }
}
static pilot::Line lineAt(double s) { const int i = int(s / 4); const Vec w = road[size_t(i) + 1] - road[size_t(i)]; pilot::Line l; l.set(road, road[size_t(i)] + w * (s / 4 - i), w * 0.25, 420); return l; }
// Through the bend once: m to the left of the line, and whether something spoils it.
static bool through(racecraft::Bends& b, double d, double v = 20, double room = 3, bool spoilt = false, bool wall = false) {
    bool judged = false;
    for (double s = 200; s < 480; s += v * 0.1) {
        const pilot::Line l = lineAt(s);
        racecraft::Bends::Look k;
        k.v = v, k.d = d, k.grip = v * v / 38, k.dt = 0.1, k.room = room, k.spoilt = spoilt, k.wall = wall && s > 330 && s < 333;
        judged |= b.look(l, k);
    }
    return judged;
}
int main() {
    make(1.57);
    { const auto all = racecraft::bendsOf(lineAt(100)); CHECK(all.size() == 1 && all[0].turn > 0 && std::fabs(all[0].apex * 3 - 230) < 30, "finds the bend, and where it is tightest"); }
    racecraft::Bends b;
    b.open("x"); CHECK(through(b, 0) && b.known.size() == 1 && b.known[0].k > 1.02, "gone through as planned: a little faster the next time");
    for (int i = 0; i < 9; i++) through(b, 0);
    CHECK(b.known.size() == 1 && b.known[0].k <= 1.2 + 1e-9 && b.known[0].k > 1.18, "and never past its limit");
    { pilot::Line l = lineAt(100); b.into(&l); CHECK(std::fabs(l.gained(230) - b.known[0].k) < 1e-9 && l.gained(60) == 1 && l.takes(76, 9) > std::sqrt(9 / std::fabs(l.bends[76])), "only that bend is taken faster"); }
    b.close(); racecraft::Bends again; again.open("x"); CHECK(again.known.size() == 1 && std::fabs(again.known[0].k - b.known[0].k) < 0.006, "kept in the file"); printf("     %s\n", g_file["x"].c_str());
    const double was = b.known[0].k; CHECK(through(b, -3.5, 20, -0.5) && b.known[0].k < was - 0.04, "carried wide over the edge: slower");
    const double less = b.known[0].k; for (int i = 0; i < 12; i++) through(b, 0); CHECK(b.known[0].k > less && b.known[0].k <= was - 0.019, "and then not up to that again");
    { racecraft::Bends c; c.open("y"); CHECK(!through(c, 3.5) && c.known.empty(), "cut on the inside: neither slower nor faster"); }
    { racecraft::Bends c; c.open("y2"); CHECK(!through(c, 0, 20, 3, true) && c.known.empty(), "kept up by somebody: says nothing"); }
    { racecraft::Bends c; c.open("y3"); CHECK(through(c, -2, 20, 0, true, true) && c.known[0].k < 0.93, "into the wall by itself: slower"); }
    { g_file["bad"] = "1,2,900 x,,"; racecraft::Bends c; c.open("bad"); CHECK(c.known.empty(), "nonsense in the file"); }
    // A crest: 100 m radius, right before the bend.
    { pilot::Line flat = lineAt(200); racecraft::crestsOf(road, z, &flat);
      for (size_t i = 0; i < z.size(); i++) { const double x = i * 4. - 320; z[i] = -x * x / 200; }
      pilot::Line l = lineAt(200); racecraft::crestsOf(road, z, &l);
      CHECK(*std::max_element(flat.crest.begin(), flat.crest.end()) == 0, "a flat road has none");
      CHECK(std::fabs(l.crest[40] - 0.0094) < 0.001 && l.takes(40, 9) < 0.95 * flat.takes(40, 9), "a crest in a bend: slower");
      l = lineAt(400), racecraft::crestsOf(road, z, &l); CHECK(l.crest[20] < 1e-6, "on a straight it does not matter");
      for (double& h : z) h = -h; l = lineAt(200), racecraft::crestsOf(road, z, &l); CHECK(l.crest[40] == 0, "nor does a dip"); std::fill(z.begin(), z.end(), 0); }
    // The fight for the bend.
    { const pilot::Line l = lineAt(180); const pilot::Me me{0, 0, 40, 4.8, 2}; const auto is = [&](double s, double d, double vs) { racecraft::Duel u; u.look(10, l, {{s, d, vs, 0, 4.8, 2}}, me, 9); return u; };
      CHECK(is(20, 0, 36).attacks && is(20, 0, 36).push > 1, "somebody slower just ahead: outbraked");
      CHECK(!is(60, 0, 36).attacks && !is(20, 0, 42).attacks && !is(20, 0, 0).attacks, "not one far ahead, a faster one or one who stands");
      CHECK(is(-18, 0, 43).lean > 1 && !is(-18, 0, 43).attacks, "somebody close behind: the inside is kept, to the left here"); CHECK(is(-18, 3, 43).lean == 0, "he has the inside already: left alone"); CHECK(is(-60, 0, 30).lean == 0, "one who falls back is no worry");
      racecraft::Duel u; u.look(10, l, {{20, 0, 36, 0, 4.8, 2}}, me, 9), u.look(19, l, {{20, 0, 36, 0, 4.8, 2}}, me, 9); CHECK(!u.attacks && u.push == 1, "8 s at most"); u.look(20, l, {{20, 0, 36, 0, 4.8, 2}}, me, 9); CHECK(!u.attacks, "and a rest after it"); }
    { racecraft::Guard g; pilot::Pedals p{0.2, 1, 0}; g.look(true, 0.1), g.onto(&p); CHECK(p.gas < 1 && p.gas > 0 && !p.brake, "about to be carried off: the gas goes first"); for (int i = 0; i < 9; i++) g.look(true, 0.05); p = {0.2, 1, 0}, g.onto(&p); CHECK(!p.gas && p.brake > 0.2 && p.steer == 0.2, "then the brakes; the wheel is left alone"); for (int i = 0; i < 9; i++) g.look(false, 0.05); p = {0.2, 1, 0}, g.onto(&p); CHECK(p.gas == 1 && !p.brake, "and given back"); }
    printf("FAILS: %d\n", fails);
    return fails != 0;
}
