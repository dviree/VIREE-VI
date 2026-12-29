// Race Assist: the player steers, and this does the gas and the brakes along a race's course (asked for by the user, 2026-12-29).
// What the car can do, how hard which pedal has to be pressed and how that is learned is the own driver's (pilot.h, after AutoDriveUnlocked 2.0, MIT), and so
// are the practised racing lines (course.h, after Formula GTA). New is the plan: the own driver chooses its way and its speed, here the way is the player's.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "assist.h"
#include "course.h"
#include "pilot.h"
#include "racecraft.h"

namespace {

using gps::Vec;
constexpr uint32_t kBox = 0x06a8d740, kTop = 0x06cd0b60;  // as driver.cpp has them
constexpr double kSees = 520, kOff = 18, kPlans = 0.1;

struct Mode { double grip, brake; };  // the shares of what the car holds and brakes with that are used; 95 % and 10 % in the settings leave them as they are
constexpr Mode kModes[4] = {{0.46, 0.42}, {0.58, 0.52}, {0.7, 0.64}, {0.82, 0.78}};  // the own driver's on a practised line are 0.7 and 0.65

struct Seen { uint64_t obj; Vec at, v; double when; bool moves; };

float asFloat(uint64_t v) { float f; const uint32_t u = uint32_t(v); return memcpy(&f, &u, 4), f; }
bool good(double x) { return std::isfinite(x) && std::fabs(x) < 1e6; }

struct Assist {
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
    double turnsWere[pilot::Car::kAt]{};
    double planned = -9, metres = 0, course = 0, courseAt = -9, stood = -1, lastV = 0, hitAt = -9;
    double cornerV = -1, cornerAt = 0;
    int first = -1;                     // which practised line; -1: the game's own
    uint32_t lined = 9;
    bool started = false, stuck = false, l2 = false, r2 = false, asked = false;
    bool stronger = false;
    const char* why = "";

    void begin(const own_trip& t) {
        *this = Assist(), trip = t, bends.least = 0.82, bends.most = 1.06, bends.up = 0.02;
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
        std::copy(car.turns, car.turns + pilot::Car::kAt, turnsWere);
        hands.start();
        own_log("INFO", "race assist: this car %s: holds %.0f m/s2, brakes with %.0f, pulls %.2f", knows ? "is known from before" : "is new", car.holds, car.brakes, car.pulls);
    }

    racecraft::Bends bends;
    double pinned = 0, judged = -9;
    bool theirs = false;                // the player had a pedal since the bend was looked at last
    // The player's own line says little about a bend. The wheel at its end, or a slide, does: that was too fast for this hand.
    void judge(const as_in& in, const as_set& set, double dt) {
        pinned = std::fabs(in.wheel) > 0.95 ? pinned + dt : 0, theirs |= in.l2 || in.r2 || in.handbrake || !in.ground || in.now - hitAt < 4 || why[0] == 'c' || why[0] == 's';
        if (in.now - judged < 0.1 || line.length() < 24 || !set.learn) return;
        racecraft::Bends::Look l;
        l.v = pose.v, l.d = pinned > 0.35 ? 3.5 * bends.outside() : 0, l.slides = std::remainder(pose.nose - pose.course, 6.283185307179586), l.grip = graspNow;
        l.dt = std::min(in.now - judged, 0.3), l.spoilt = theirs, judged = in.now, theirs = false;
        if (std::fabs(l.slides) > 0.25) l.d = 3.5 * bends.outside();
        if (bends.look(line, l) && told++ < 60) own_log("INFO", "race assist: %s", bends.said);
    }

    // How it answers the wheel is the own driver's to learn: the player's hand is no measure for that.
    void end() {
        bends.close();
        if (metres < 300 || !model) return;
        const pilot::Car& c = hands.car;
        char key[40], text[160], was[160] = "";
        double n[7] = {};
        snprintf(key, sizeof key, "car_%016llx", static_cast<unsigned long long>(model));
        const bool had = own_get(key, was, sizeof was) && sscanf(was, "%lf %lf %lf %lf %lf %lf %lf", n, n + 1, n + 2, n + 3, n + 4, n + 5, n + 6) == 7;
        if (stronger && !had) return;
        snprintf(text, sizeof text, "%.2f %.2f %.2f %.2f %.1f %.1f %.2f", turnsWere[0], turnsWere[1], turnsWere[2], turnsWere[3], c.holds, stronger ? n[5] : c.brakes, stronger ? n[6] : c.pulls);
        if (strcmp(was, text)) own_set(key, text);
        own_log("INFO", "race assist: this car so far: holds %.0f m/s2, brakes with %.0f, pulls %.2f", c.holds, c.brakes, c.pulls);
        metres = 0;
    }

    void look(double now, Vec me, Vec nose, int slot, const as_set& set) {
        static float p[2559][4];
        uint32_t is = 0;
        const int n = slot >= 0 ? own_route(slot, p, 2559, &is) : 0;
        is += uint32_t(slot);
        if (n < 0) return;
        if (n < 2) {
            if (!route.empty() && drove) own_log("INFO", "race assist: the course is gone");
            drove = false;
            return void((route.clear(), games.clear(), line = pilot::Line(), sum = 0, started = stuck = joined = false, seen.clear()));
        }
        if (is != sum || lined != set.line) take(p, n, me, nose, set.line != 0), sum = is, lined = set.line;
        // Who is near, and how fast: from two looks, as the game's list only says where they are.
        static own_car c[400];
        const int many = set.avoid || !started ? own_cars(c, 400) : 0;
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

    void take(const float (*p)[4], int n, Vec me, Vec nose, bool practised) {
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
        if (practised) first = course::practised(&route, &z, &pace, &off);
        const size_t once = route.size();
        if (gps::length(route.front() - route.back()) < 40 && metres > 400) {  // round: it goes on where it begins
            double more = 0;
            for (size_t i = 1; more < 900 && i < once; i++) {
                more += gps::length(route[i] - route[i - 1]), route.push_back(route[i]);
                if (!pace.empty()) pace.push_back(pace[i]);
            }
        }
        if (std::fabs(metres - toldOf) > 500 && told++ < 20) toldOf = metres, own_log("INFO", "race assist: a way of %.0f m, %d points; %s", metres, n, first < 0 ? "along the game's own line" : race_lines::kTracks[first].name);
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
        racecraft::crestsOf(route, z, &line), bends.into(&line);
        const size_t n = line.p.size();
        raw.assign(n, 1e3), limit.assign(n, 1e3);
        for (size_t i = 0; i < n; i++) {
            const double k = line.bends[i], s = double(i) * pilot::Line::kStep;
            const double there = d * std::clamp(1 - s / 120, 0., 1.);  // the player comes back to the line by and by
            const double is = std::fabs(k) / std::clamp(1 - k * there, 0.6, 1.6);
            const double g = grip * line.gain[i] * line.gain[i];
            raw[i] = std::sqrt(g / std::max(is + (i < line.crest.size() ? g * line.crest[i] / 9.8 : 0), 1e-4)) * (line.pace.empty() ? 1 : std::clamp(line.pace[i], 0.4, 1.));
        }
        // The practised line is as fast as it is because it uses all of the road. Whoever drives beside it gets what the middle of the road gives.
        if (first >= 0 && strays > 0.05) {
            pilot::Line middle;
            middle.set(games, pose.at, Vec{std::cos(pose.course), std::sin(pose.course)}, kSees);
            for (size_t i = 0; i < n && middle.p.size() > 8; i++) {
                double k = 1e-4;
                for (size_t j = i < 2 ? 0 : i - 2; j <= i + 2 && j < middle.p.size(); j++) k = std::max(k, std::fabs(middle.bends[j]));
                if (const double is = 0.94 * std::sqrt(grip / k); is < raw[i]) raw[i] += (is - raw[i]) * strays;
            }
        }
        limit = raw;
        for (size_t i = n; i-- > 1;) limit[i - 1] = std::min(limit[i - 1], std::sqrt(limit[i] * limit[i] + 2 * brake * pilot::Line::kStep));
        cornerV = -1;
        for (size_t i = 1; i + 1 < n; i++)
            if (raw[i] <= raw[i - 1] && raw[i] < raw[i + 1] && raw[i] < std::max(pose.v + 5, 45.) && raw[i] < 80) { cornerV = raw[i], cornerAt = double(i) * pilot::Line::kStep; break; }
    }
    double limitAt(double s) const {
        const double x = std::clamp(s / pilot::Line::kStep, 0., double(limit.size()) - 1.001);
        const size_t i = size_t(x);
        return limit[i] + (limit[i + 1] - limit[i]) * (x - double(i));
    }

    // Somebody whom the player will hit if nothing changes, and cannot get round any more: how fast it may go for him, by the time t. Where there is still room
    // and time to pull out nobody is slowed down for.
    struct Threat { double s = 1e9, v = 0; bool is = false; };
    Threat threat(double d, double vd) const {
        Threat worst;
        double soonest = 1e9;
        std::vector<pilot::Other> others;
        for (const Seen& o : seen) {
            if (!o.moves) continue;
            pilot::Other x;
            x.s = -99, line.find(o.at, &x.s, &x.d);
            if (x.s < -15 || x.s > line.length() - 4 || std::fabs(x.d) > 14) continue;
            const Vec goes = line.goes(std::clamp(x.s, 0., line.length()));
            x.vs = gps::dot(o.v, goes), x.vd = gps::dot(o.v, gps::leftOf(goes)), others.push_back(x);
        }
        const double wide = hands.car.width, need = (hands.car.length + 4.8) / 2 + 1;
        for (const pilot::Other& o : others) {
            const double closing = pose.v - o.vs, gap = o.s - need;
            if (o.s < 1 || closing < 1) continue;
            const double when = std::max(gap, 0.) / closing;
            if (when > 4 || when > soonest) continue;
            const double mine = d + vd * std::min(when, 0.8), his = o.d + o.vd * std::min(when, 1.5), touch = (wide + o.width) / 2 + 0.2;
            if (std::fabs(his - mine) >= touch) continue;
            bool room = false;
            for (const double side : {-1., 1.}) {
                const double to = his + side * (touch + 0.2), far = std::fabs(to - mine);
                bool free = std::fabs(to) < 9;
                for (const pilot::Other& e : others)
                    if (&e != &o && std::fabs(e.d + e.vd * std::min(when, 1.5) - to) < touch - 0.2 && std::fabs(e.s + e.vs * when - o.s - o.vs * when) < 9) free = false;
                room |= free && when > std::sqrt(2 * far / (0.45 * hands.car.holds)) + 0.35;
            }
            if (!room) soonest = when, worst.is = true, worst.s = gap, worst.v = std::max(o.vs, 0.);
        }
        return worst;
    }

    void plan(const as_set& set, double now, double rain) {
        const Mode m = kModes[std::clamp(set.mode, 1u, 4u) - 1];
        const double wet = set.rain ? 1 - 0.22 * std::clamp(rain, 0., 1.) : 1;
        const double grip = m.grip * hands.car.holds * wet * std::clamp(set.grip, 50u, 120u) / 95., brake = m.brake * hands.car.brakes * wet * (100 - std::min(set.margin, 60u)) / 90.;
        double s = 0, d = 0;
        char key[60];
        snprintf(key, sizeof key, first >= 0 ? "handbends_%016llx_%d" : "handbends_%016llx", static_cast<unsigned long long>(model), first);
        bends.open(set.learn && model ? key : "");
        line = pilot::Line();
        lines(grip, brake, was);
        if (line.length() < 24) return;
        line.find(pose.at, &s, &d);
        const Vec goes = line.goes(0), moves{std::cos(pose.course), std::sin(pose.course)};
        const double vd = pose.v * gps::dot(gps::leftOf(goes), moves), most = set.most ? set.most / 3.6 : 1e3;
        was = d, aside = std::fabs(std::atan2(gps::dot(gps::leftOf(goes), moves), gps::dot(goes, moves)));
        strays += (std::clamp((std::fabs(d) - 1.2) / 1.5, 0., 1.) - strays) * (std::fabs(d) > 2 ? 0.08 : 0.006);  // soon, and back over some bends
        // From beside the course into it: as fast as that turn can be taken.
        const double in = !joined && aside > 0.25 ? std::sqrt(grip * std::max(std::fabs(d), 8.) / (1 - std::cos(std::min(aside, 1.6)))) : 1e3;
        const Threat t = set.avoid ? threat(d, vd) : Threat();
        pilot::Plan p;
        double v = pose.v, at = 0;
        const char* what = "";
        for (int k = 0; k <= pilot::Plan::kTicks; k++) {
            if (k) {
                const double after = k * pilot::Plan::kTick, bend = limitAt(at + v * pilot::Plan::kTick);
                double may = bend;
                const char* by = "bend";
                if (in < may && k < 10) may = in;
                if (most < may) may = most, by = "speed limit";
                if (t.is) if (const double c = t.v + std::sqrt(2 * brake * std::max(t.s + t.v * after - at, 0.)); c < may) may = c, by = "car ahead";
                const double next = std::clamp(may, v - 0.95 * hands.car.brakes * pilot::Plan::kTick, v + hands.car.pulls * pilot::gasGives(v) * pilot::Plan::kTick);
                if (k <= 3 && next < v - 0.05 && !*what) what = by;
                if (k <= 3 && next < v + 0.05 && by[0] == 's' && !*what) what = by;
                v = std::max(next, 0.), at += v * pilot::Plan::kTick;
            }
            p.s[size_t(k)] = at, p.d[size_t(k)] = d, p.v[size_t(k)] = v;
        }
        p.ok = true, why = what;
        hands.take(p, line, now), graspNow = grip;
    }
    bool drove = false, lights = false;
    bool joined = false;  // it has been on the course: the grid may be beside it (Beach Blast: 26 m, and 57 degrees off its way)
    static constexpr double kGrid = 45;
    int told = 0;
    double toldOf = -1e9;  // the way's length in the log's last line: a way to a waypoint gets shorter all the time
    double litAt = -99, restTill = -99, begun = -99;
    double strays = 0.5;  // 1: the player doesn't keep to the practised line
    double was = 0, aside = 0, graspNow = 9, pulled = 0, surely = 0;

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

    // Nitrous while the game's own driver (Speed it up (Jason)) has the car. The rules are the own driver's (OwnDriver::boosts): a straight, free road, the
    // car straight on it, and speed to gain; once lit it is held down for as long as that is so. Sooner, where he is getting past somebody.
    bool nitro(const as_in& in, const as_set& set, bool lit) {
        follow(in);
        const bool was = lights;
        lights = false;
        if (route.empty() || !in.ground || in.now - hitAt < 1 || in.brake > 0.05 || in.handbrake || pose.v < (was ? 11. : 50 / 3.6)) return quit(in.now, was, lit);
        if (in.now - planned > kPlans) planned = in.now, plan(set, in.now, in.rain);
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
        for (double s = 0; s <= pose.v * seconds + 2; s += 3) if (limitAt(s) < pose.v + over) return quit(in.now, was, lit);
        // How full it is cannot be read here. When it goes out by itself it is empty, and gets half of the 20 s that it takes to fill up.
        if (lit) litAt = in.now;
        if (in.now < restTill) return false;
        if (!was) begun = in.now;
        if (in.now - begun > 0.6 && in.now - litAt > 0.4) {
            if (told++ < 20) own_log("INFO", litAt > begun ? "nitrous: it is empty after %.1f s" : "nitrous: it does not light (%.1f s)", in.now - begun);
            restTill = in.now + 10;
            return false;
        }
        if (!was && told++ < 20) own_log("OK", "nitrous: Jason lights it at %.0f km/h%s", pose.v * 3.6, past ? ", to get past" : "");
        return lights = true;
    }
    bool quit(double now, bool was, bool) {
        if (was && now - begun > 1.5) restTill = std::max(restTill, now + std::min(2 * (now - begun), 10.));
        return false;
    }

    void step(const as_in& in, const as_set& set, as_out* out) {
        const double dt = follow(in), ahead = gps::dot({in.v[0], in.v[1]}, {in.nose[0], in.nose[1]});
        metres += started ? pose.v * dt : 0, stronger |= set.stronger != 0;
        *out = as_out();
        out->speed = float(pose.v * 3.6), out->wants = out->corner = -1, out->grip = float(hands.car.holds), out->brakes = float(hands.car.brakes), out->why = "";
        out->route = !route.empty(), out->line = first >= 0, out->steering = std::fabs(in.wheel) > 0.03;
        const bool pressed = in.l2 && !l2, gave = in.r2 && !r2, had = asked;
        l2 = in.l2, r2 = in.r2, asked = false;
        const auto rest = [&](const char* s) { out->state = s; };
        if (!in.pad) return rest("the controller cannot be read");
        if (route.empty()) return rest("no race with a course");
        if (in.now - planned > kPlans) planned = in.now, plan(set, in.now, in.rain);
        const pilot::Car knew = hands.car;
        const double wheel = std::clamp(double(in.wheel), -1., 1.);
        const bool ready = line.length() >= 24 && hands.has(in.now);
        // It learns while the player has the pedals too: then from what those read.
        const bool odd = !in.ground || in.handbrake || in.now - hitAt < 1 || ahead < 0;
        pilot::Pedals p;
        if (ready) p = hands.look(pose, graspNow, dt, odd, &wheel);
        if (!set.learn) hands.car = knew;
        // The own driver may take it that a car holds nearly twice what it was seen to hold: it steers for that itself. A hand on the stick doesn't.
        pulled = std::max(pulled + (std::fabs(pose.turns) * pose.v - pulled) * std::min(1., dt / 0.3), pulled - 0.02 * dt);
        if (!odd) surely = std::max(surely, pulled / 0.85);
        hands.car.holds = std::min(hands.car.holds, std::max(knew.holds, surely));
        out->wants = ready ? float(hands.wantsSpeed * 3.6) : -1;
        if (cornerV > 0 && ready) out->corner = float(cornerV * 3.6), out->corner_at = float(cornerAt);
        // Yours first. What was told just before still holds for 100 ms: the press itself is told once, so that nothing of ours is left in it.
        if (in.l2) {
            if (pressed && had) out->tell_gas = out->tell_brake = 1, out->brake = 1;
            return rest("you brake");
        }
        if (in.handbrake) return rest("you pull the handbrake");
        if (!started) { // the grid: nothing before the others go, or the player says so
            bool go = pose.v > 1.5 || in.r2;
            double s = 0, d = 0;
            for (const Seen& o : seen)
                if (o.moves && gps::length(o.at - pose.at) < 45 && gps::length(o.v) > 4 && line.length() >= 24 && (s = -99, line.find(o.at, &s, &d), s > -40 && std::fabs(d) < (joined ? 9 : kGrid)) && gps::dot(o.v, line.goes(std::clamp(s, 0., line.length()))) > 4) go = true;
            if (!go) return rest("waits for the start");
            started = true, stood = -1, own_log("OK", "race assist: off it goes");
        }
        if (in.r2 && set.hands) {
            stuck = false;
            if (gave && had) out->tell_brake = 1;
            return rest("you give gas");
        }
        if (!ready) return rest("the course is not here");
        if (std::fabs(was) < 6) joined = true;
        if (std::fabs(was) > (joined ? kOff : kGrid)) return rest("off the course");
        if (pose.v > 3 && aside > 1.3) return rest("the other way");
        if (ahead < -0.5) return rest("you back up");
        if (!in.ground) return rest("in the air");
        // It stands against something: that is the player's to get out of.
        if (pose.v > 3) stuck = false, stood = -1;
        else if (pose.v < 1 && stood < 0) stood = in.now;
        else if (pose.v < 1 && in.now - stood > 3 && why[0] != 'c') stuck = true;
        if (stuck) return rest("it stands: back up with L2, or press R2");
        drove = true;
        judge(in, set, dt);
        out->drives = 1, asked = true, out->state = "drives";
        out->tell_gas = set.gas != 0, out->tell_brake = set.brake != 0;
        out->gas = float(p.gas), out->brake = float(p.brake);
        if (p.brake > 0.02) out->why = *why ? why : "too fast for the bend";
        else if (*why && p.gas < 0.5) out->why = why;
        lastV = pose.v;
    }
} g_as;

}  // namespace

void as_begin(const own_trip* t, double) { g_as.begin(*t); }
void as_look(double now, const float at[2], const float nose[2], int slot, const as_set* s) { g_as.look(now, {at[0], at[1]}, {nose[0], nose[1]}, slot, *s); }
int as_nitro(const as_in* in, const as_set* s, int lit) { return g_as.nitro(*in, *s, lit != 0); }
void as_step(const as_in* in, const as_set* s, as_out* out) { g_as.step(*in, *s, out); }
void as_end(void) { g_as.end(); }
