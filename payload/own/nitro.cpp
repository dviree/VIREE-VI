// Nitrous for Partner Drive (Speed-up): on a straight, free road with speed to gain, or to get past somebody. What the car can do is what the own driver learned of it
// (pilot.h, after AutoDriveUnlocked 2.0, MIT), and the practised racing lines are course.h's (after Formula GTA).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "course.h"
#include "nitro.h"
#include "pilot.h"
#include "racecraft.h"

namespace {

using gps::Vec;
constexpr uint32_t kBox = 0x06a8d740, kTop = 0x06cd0b60;  // as driver.cpp has them
constexpr double kSees = 520, kPlans = 0.1;

constexpr double kGrip = 0.7, kBrake = 0.64;  // the shares of what the car holds and brakes with; the own driver's on a practised line are 0.7 and 0.65

struct Seen { uint64_t obj; Vec at, v; double when; bool moves; };

float asFloat(uint64_t v) { float f; const uint32_t u = uint32_t(v); return memcpy(&f, &u, 4), f; }
bool good(double x) { return std::isfinite(x) && std::fabs(x) < 1e6; }

struct Nitro {
    own_trip trip{};
    pilot::Hands hands;
    pilot::Pose pose;
    pilot::Line line;
    std::vector<Vec> route, games;      // the way, and the game's own one where that is a practised line
    std::vector<double> z, pace;
    std::vector<Seen> seen;
    std::vector<double> raw, limit;     // m/s, every step of the line: what the bend gives, and with the braking for what comes after it
    uint32_t sum = 0;
    uint64_t model = 0;
    double planned = -9, courseAt = -9, hitAt = -9;
    int first = -1;                     // which practised line; -1: the game's own

    void begin(const own_trip& t) {
        *this = Nitro(), trip = t;
        own_car me;
        if (own_cars(&me, 2) > 0) own_model(me.model, &model);
        own_op o[2] = {};
        o[0].fn = kBox, o[0].a[0] = t.car[0], o[0].a[1] = t.car[1], o[0].a[2] = own_out(0, 0), o[0].a[3] = own_out(0, 1);
        o[1].fn = kTop, o[1].a[0] = t.car[0], o[1].a[1] = t.car[1];
        pilot::Car& car = hands.car;
        if (!own_ask(o, 2)) {
            const double a = o[0].out[1][0] - o[0].out[0][0], b = o[0].out[1][1] - o[0].out[0][1], c = o[0].out[1][2] - o[0].out[0][2], top = asFloat(o[1].ret[0]);
            if (good(a) && good(b) && good(c) && a > 0.3 && b > 0.8 && c > 0.4 && a < 8 && b < 30 && c < 10) {
                car.length = std::fmax(a, b), car.width = std::fmin(a, b);
                car.most = std::clamp(1.15 * 9.8 * car.width / (0.8 * c), 7., 26.), car.holds = std::fmin(car.holds, 0.9 * car.most);
            }
            if (good(top) && top > 10) car.guess(top);
        }
        char key[40], text[160];
        double n[7] = {};
        snprintf(key, sizeof key, "car_%016llx", static_cast<unsigned long long>(model));
        const bool knows = model && own_get(key, text, sizeof text) && sscanf(text, "%lf %lf %lf %lf %lf %lf %lf", n, n + 1, n + 2, n + 3, n + 4, n + 5, n + 6) == 7 &&
                           std::all_of(n, n + 7, [](double x) { return std::isfinite(x) && x > 0.1 && x < 30; });
        if (knows) {
            for (int i = 0; i < pilot::Car::kAt; i++) car.knows(i, std::clamp(n[i], 0.3, 3.));
            car.holds = std::clamp(n[4], 5., car.most), car.brakes = std::clamp(n[5], 4., 18.), car.pulls = std::clamp(n[6], 0.15, 3.2);
        }
        hands.start();
    }

    void look(double now, Vec me, Vec nose, int slot) {
        static float p[2559][4];
        uint32_t is = 0;
        const int n = slot >= 0 ? own_route(slot, p, 2559, &is) : 0;
        is += uint32_t(slot);
        if (n < 0) return;
        if (n < 2) {
            return void((route.clear(), games.clear(), line = pilot::Line(), sum = 0, seen.clear()));
        }
        if (is != sum) take(p, n, me, nose), sum = is;
        // Who is near, and how fast: from two looks, as the game's list only says where they are.
        static own_car c[400];
        const int many = own_cars(c, 400);
        std::vector<Seen> next;
        for (int i = 1; i < many; i++) {
            const Vec at{c[i].at[0], c[i].at[1]};
            if (std::fabs(at.x - me.x) + std::fabs(at.y - me.y) > 260 || c[i].obj == c[0].obj) continue;
            Seen s{c[i].obj, at, {}, now, false};
            for (const Seen& old : seen)
                if (old.obj == s.obj && now - old.when > 0.05 && now - old.when < 1.5) s.v = (at - old.at) * (1 / (now - old.when)), s.moves = gps::length(s.v) < 130;
            next.push_back(s);
        }
        seen.swap(next);
    }

    void take(const float (*p)[4], int n, Vec me, Vec nose) {
        const auto at = [&](int i) { return Vec{p[i][0], p[i][1]}; };
        double least = 1e9, side = 0, off = 0;
        for (int i = 0; i + 1 < n; i++) {
            const Vec way = at(i + 1) - at(i);
            const double k = std::clamp(gps::dot(me - at(i), way) / std::max(gps::dot(way, way), 1e-6), 0., 1.), away = gps::length(at(i) + way * k - me);
            if (away < least - 0.01) least = away, side = gps::dot(way, nose);
        }
        route.clear(), z.clear(), pace.clear(), first = -1;
        for (int i = 0; i < n; i++) {
            const int k = side < 0 ? n - 1 - i : i;
            if (!route.empty() && gps::length(at(k) - route.back()) < 0.05) continue;
            route.push_back(at(k)), z.push_back(p[k][2]);
        }
        if (route.size() < 2) return void(route.clear());
        const double metres = gps::lengthOf(route);
        const bool round = gps::length(route.front() - route.back()) < 40 && metres > 400;
        games = route;
        if (round) for (double more = 0; more < 900 && games.size() < 2 * route.size() - 1;) more += gps::length(route[games.size() - route.size() + 1] - games.back()), games.push_back(route[games.size() - route.size() + 1]);
        first = course::practised(&route, &z, &pace, &off);
        const size_t once = route.size();
        if (gps::length(route.front() - route.back()) < 40 && metres > 400) {  // round: it goes on where it begins
            double more = 0;
            for (size_t i = 1; more < 900 && i < once; i++) {
                more += gps::length(route[i] - route[i - 1]), route.push_back(route[i]);
                if (!pace.empty()) pace.push_back(pace[i]);
            }
        }
    }

    // The line ahead, and how fast each place of it can be taken by this car, from where it is across the road.
    void lines(double grip, double brake, double d) {
        line.set(route, pose.at, Vec{std::cos(pose.course), std::sin(pose.course)}, kSees);
        if (line.length() < 24) return;
        if (pace.size() == route.size()) {
            gps::Place at;
            if (gps::place(route, line.p[0], line.ways[0], &at)) {
                double s = 0;
                size_t i = 0;
                for (size_t k = 0; k < line.p.size(); k++) {
                    const double wants = at.along + double(k) * pilot::Line::kStep;
                    while (i + 2 < route.size() && s + gps::length(route[i + 1] - route[i]) < wants) s += gps::length(route[i + 1] - route[i]), i++;
                    line.pace.push_back(pace[i]);
                }
            }
        }
        racecraft::crestsOf(route, z, &line);
        const size_t n = line.p.size();
        raw.assign(n, 1e3), limit.assign(n, 1e3);
        for (size_t i = 0; i < n; i++) {
            const double k = line.bends[i], s = double(i) * pilot::Line::kStep;
            const double there = d * std::clamp(1 - s / 120, 0., 1.);  // the car comes back to the line by and by
            const double is = std::fabs(k) / std::clamp(1 - k * there, 0.6, 1.6);
            const double g = grip;
            raw[i] = pilot::bendAt(g, is + (i < line.crest.size() ? g * line.crest[i] / 9.8 : 0), hands.car.press) * (line.pace.empty() ? 1 : std::clamp(line.pace[i], 0.4, 1.));
        }
        // The practised line is as fast as it is because it uses all of the road. Who drives beside it gets what the middle of the road gives.
        if (first >= 0 && strays > 0.05) {
            pilot::Line middle;
            middle.set(games, pose.at, Vec{std::cos(pose.course), std::sin(pose.course)}, kSees);
            for (size_t i = 0; i < n && middle.p.size() > 8; i++) {
                double k = 1e-4;
                for (size_t j = i < 2 ? 0 : i - 2; j <= i + 2 && j < middle.p.size(); j++) k = std::max(k, std::fabs(middle.bends[j]));
                if (const double is = 0.94 * pilot::bendAt(grip, k, hands.car.press); is < raw[i]) raw[i] += (is - raw[i]) * strays;
            }
        }
        limit = raw;
        for (size_t i = n; i-- > 1;) limit[i - 1] = std::min(limit[i - 1], std::sqrt(limit[i] * limit[i] + 2 * brake * pilot::Line::kStep));
    }
    double limitAt(double s) const {
        const double x = std::clamp(s / pilot::Line::kStep, 0., double(limit.size()) - 1.001);
        const size_t i = size_t(x);
        return limit[i] + (limit[i + 1] - limit[i]) * (x - double(i));
    }

    void plan(double now, double rain) {
        const double wet = 1 - 0.22 * std::clamp(rain, 0., 1.);
        double s = 0, d = 0;
        hands.car.press = pilot::Car::kPress * std::clamp(g_own_grip - 1., 0., 2.);
        line = pilot::Line();
        lines(kGrip * hands.car.holds * wet, kBrake * hands.car.brakes * wet, was);
        if (line.length() < 24) return;
        line.find(pose.at, &s, &d);
        const Vec goes = line.goes(0), moves{std::cos(pose.course), std::sin(pose.course)};
        was = d, aside = std::fabs(std::atan2(gps::dot(gps::leftOf(goes), moves), gps::dot(goes, moves)));
        strays += (std::clamp((std::fabs(d) - 1.2) / 1.5, 0., 1.) - strays) * (std::fabs(d) > 2 ? 0.08 : 0.006);  // soon, and back over some bends
    }
    bool lights = false;
    int told = 0;
    double litAt = -99, goodAt = -99, restTill = -99, begun = -99;
    double strays = 0.5;  // 1: he doesn't keep to the practised line
    double was = 0, aside = 0;

    // Where the car is and how it goes, from the frame before.
    double follow(const as_in& in) {
        const Vec v{in.v[0], in.v[1]};
        const double dt = std::clamp(double(in.dt), 0.002, 0.1);
        pose.at = {in.at[0], in.at[1]}, pose.v = gps::length(v), pose.nose = std::atan2(in.nose[1], in.nose[0]);
        const double to = pose.v > 2 ? std::atan2(v.y, v.x) : pose.nose;
        if (in.now - courseAt < 0.3 && pose.v > 2) pose.turns += (std::clamp(std::remainder(to - pose.course, 6.283185307179586) / std::max(in.now - courseAt, 0.002), -4., 4.) - pose.turns) * std::min(1., dt / 0.06);
        else pose.turns = 0;
        pose.course = to, courseAt = in.now;
        if (in.hit) hitAt = in.now;
        return dt;
    }

    // He drives into the back of others at 118 km/h and misses bends (the console, v2.0.121), as the car's autopilot is asked for no brakes. Only what he can't make
    // any more is slowed down for: he goes as fast as before everywhere else.
    double slows() const {
        constexpr double kMost = 12;
        double all = 0;
        if (!on || pose.v < 9) return 0;
        // The limits are for 0.7 of what the car holds and 0.64 of its brakes; this is for nearly all of it.
        if (line.length() > 24 && std::fabs(was) < 9 && aside < 0.5) {
            const double over = pose.v - 1.17 * limitAt(pose.v * 0.12);
            if (over > 0.5) all = std::min((over - 0.5) * 6, kMost);
        }
        const Vec to{std::cos(pose.course), std::sin(pose.course)};
        for (const Seen& o : seen) {
            if (!o.moves) continue;
            const Vec at = o.at + o.v * std::clamp(clock - o.when, 0., 0.4) - pose.at;
            const double along = gps::dot(at, to), theirs = gps::dot(o.v, to), closing = pose.v - theirs, gap = along - (hands.car.length + 4.6) / 2;
            if (along < 2 || theirs < -3 || closing < 4 || gap > closing * 1.1) continue;
            const double t = std::max(gap, 0.) / closing, turned = 0.5 * pose.turns * pose.v * t * t;
            if (std::fabs(gps::dot(at + o.v * t, gps::leftOf(to)) - turned) > (hands.car.width + 1.9) / 2 - 0.15) continue;  // past him
            const double needs = closing * closing / (2 * std::max(gap - 0.5, 0.5));
            if (needs > 5) all = std::max(all, std::min(needs * 1.1, kMost));
        }
        return all;
    }
    bool on = false;
    double clock = 0;

    // Nitrous while the game's own driver (Partner Drive (Speed-up)) has the car. The rules are the own driver's (OwnDriver::boosts): a straight, free road, the
    // car straight on it, and speed to gain; once lit it is held down for as long as that is so. Sooner, where he is getting past somebody.
    bool nitro(const as_in& in, bool lit) {
        follow(in);
        const bool was = lights;
        lights = false;
        on = in.ground && !in.handbrake && in.now - hitAt > 0.5, clock = in.now;
        if (!route.empty() && pose.v > 8 && in.now - planned > kPlans) planned = in.now, plan(in.now, in.rain);
        if (route.empty() || !in.ground || in.now - hitAt < 1 || in.brake > 0.05 || in.handbrake || pose.v < (was ? 11. : 50 / 3.6)) return quit(in.now, was, lit);
        if (line.length() < 24 || std::fabs(this->was) > 12 || aside > (was ? 0.3 : 0.15)) return quit(in.now, was, lit);
        const double slides = std::fabs(std::remainder(pose.nose - pose.course, 6.283185307179586));
        if (slides > (was ? 0.12 : 0.05) || std::fabs(in.wheel) > (was ? 0.3 : 0.12)) return quit(in.now, was, lit);
        bool past = false;
        for (const Seen& o : seen) {
            if (!o.moves) continue;
            double s = -99, d = 0;
            line.find(o.at, &s, &d);
            const double gap = s - (hands.car.length + 4.8) / 2, beside = std::fabs(d - this->was), closing = pose.v - gps::dot(o.v, line.goes(std::clamp(s, 0., line.length())));
            if (s < 1 || std::fabs(d) > 14) continue;
            if (beside < (hands.car.width + 2) / 2 + 0.3 && closing > -3 && (gap < 15 || gap < closing * 3)) return quit(in.now, was, lit);  // he would run into that one
            past |= gap < 60 && beside < 7 && closing > -4;
        }
        const double seconds = was ? 1.2 : past ? 1.6 : 2.5, over = was ? 0.5 : 3;
        for (double s = 0; s <= pose.v * seconds + 2; s += 3)
            if (limitAt(s) < pose.v + over) {
                if (was && in.now - goodAt < 0.4 && limitAt(s) > pose.v - 1) return lights = true;  // one look is no reason to put it out
                return quit(in.now, was, lit);
            }
        // How full it is cannot be read here. When it goes out by itself it is empty, and gets half of the 20 s that it takes to fill up.
        if (lit) litAt = in.now;
        if (in.now < restTill) return false;
        goodAt = in.now;
        if (!was) begun = in.now;
        if (in.now - begun > 0.6 && in.now - litAt > 0.4) {
            if (told++ < 20) own_log("INFO", litAt > begun ? "nitrous: it is empty after %.1f s" : "nitrous: it does not light (%.1f s)", in.now - begun);
            restTill = in.now + 10;
            return false;
        }
        if (!was && told++ < 20) own_log("OK", "nitrous: the partner lights it at %.0f km/h%s", pose.v * 3.6, past ? ", to get past" : "");
        return lights = true;
    }
    bool quit(double now, bool was, bool) {
        // Lit nine times in 1.7 s, it gave nothing (the console, v2.0.121): a while without it after each
        if (was) restTill = std::max(restTill, now + (now - begun > 1.5 ? std::min(2 * (now - begun), 10.) : 1));
        return false;
    }

} g_as;

}  // namespace

void as_begin(const own_trip* t, double) { g_as.begin(*t); }
void as_look(double now, const float at[2], const float nose[2], int slot) { g_as.look(now, {at[0], at[1]}, {nose[0], nose[1]}, slot); }
float as_slows(void) { return float(g_as.slows()); }
int as_nitro(const as_in* in, int lit) { return g_as.nitro(*in, lit != 0); }
