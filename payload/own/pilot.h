// The plugin's own driver for Speed 4. Ten times a second it thinks up some eighty ways through the next five seconds, each to another place across the
// road and in another time, drives them in its head among the walls and the other vehicles, and takes the one that gets furthest without touching anything.
// In between, on every frame, it steers along that way and gives gas or brakes. No two cars are alike, so it starts out carefully in each, and learns while
// it drives how much this one turns for how much steering, how well it holds the road, how hard it brakes and how fast it speeds up.
// The weights were found by practice in a simulation (test/pilot_check.cpp). Plain arithmetic, so it can be tested without the game.
// Metres, seconds, radians; to the left is positive.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "gps_line.h"

namespace pilot {

using gps::Vec;

// ---- What it knows of the road ----

constexpr double kCell = 0.25;                      // m
constexpr int kCells = 125, kMiddle = kCells / 2;   // across the road: 15.5 m to each side of the line
constexpr double kSlice = 6;                        // m from one slice of the road to the next

__extension__ typedef unsigned __int128 Cells;     // one bit for each of them

struct Slice {
    Cells solid = 0;         // the cells that something stands in which stops a car
    Cells maybe = 0;         // and those where it only looked like that from afar, where the game often hasn't loaded everything yet
    Cells paved = ~Cells(0);  // and those that are road
    Cells verge = 0;         // what isn't road and has to count in a hurry too: posts and signs stand there, and they are seen late
    Cells outside = 0;       // on a practised course: beyond the road's edges as they were measured, however the ground looks there
    bool known = false;
};

inline Cells between(Cells paved) {  // what isn't road for 1 to 5 cells, between two that have 3 cells of it or more
    Cells all = 0;
    for (int c = 0, begins = -1, wide = 0; c < kCells; c++) {
        if (!(paved >> c & 1)) { if (wide >= 3) begins = c; wide = 0; continue; }
        if (++wide == 3 && begins >= 0 && c - 2 - begins <= 5) all |= ((Cells(1) << (c - 2 - begins)) - 1) << begins;
        if (wide == 3) begins = -1;
    }
    return all;
}

inline Cells cells(double from, double to) {  // the cells whose middle lies between two places across the road
    const int a = std::max(int(std::ceil(from / kCell - 1e-6)) + kMiddle, 0), b = std::min(int(std::floor(to / kCell + 1e-6)) + kMiddle, kCells - 1);
    return b < a ? 0 : ((Cells(1) << (b - a + 1)) - 1) << a;
}

// The road's middle line ahead of the car, without the corners that the GPS line has where the road only bends. Its point 0 is beside the car.
// m/s in a bend of so many 1/m, for a car that is pressed onto the road: g (1 + press (v / 20)^2) up to 20 m/s, and from there on all of it.
inline double bendAt(double g, double bend, double press) {
    const double k = std::max(bend, 1e-4), all = g * (1 + press) / k;
    return std::sqrt(press <= 0 ? g / k : all >= 400 ? all : g / (k - g * press / 400));
}
struct Line {
    static constexpr double kStep = 3;
    std::vector<Vec> p;
    std::vector<double> bends;  // 1/m, to the left
    std::vector<Vec> ways;      // and which way it goes at each point, from the one before to the one after
    std::vector<double> gain;   // how fast each place is taken against what is thought, from the laps before (racecraft.h). Empty: as thought
    std::vector<double> crest;  // 1/m that the road falls away under it. Empty: not known
    std::vector<double> pace;   // on a practised racing line: how fast each place is taken against what the grip gives. Else empty

    // From points with any distances between them, of which `at` is where the car is.
    void set(const std::vector<Vec>& route, Vec car, Vec nose, double ahead) {
        p.clear(), bends.clear(), ways.clear(), pace.clear(), gain.clear(), crest.clear();
        gps::Place here;
        if (!gps::place(route, car, nose, &here)) return;
        std::vector<Vec> all;
        constexpr int kBack = 8;
        double next = here.along - kBack * kStep, s = 0;
        for (size_t i = 0; i + 1 < route.size() && next <= here.along + ahead; i++) {
            const Vec way = route[i + 1] - route[i];
            const double l = gps::length(way);
            if (l < 0.01) continue;
            for (; next <= s + l && next <= here.along + ahead; next += kStep) all.push_back(route[i] + way * ((next - s) / l));
            s += l;
        }
        if (all.size() < size_t(kBack) + 8) return;
        for (int round = 0; round < 12; round++) {
            Vec before = all[0];
            for (size_t i = 1; i + 1 < all.size(); i++) {
                const Vec now = all[i];
                all[i] = (before + now * 2 + all[i + 1]) * 0.25, before = now;
            }
        }
        p.assign(all.begin() + kBack, all.end());
        for (size_t i = 0; i < p.size(); i++) {
            const size_t j = i + kBack, reach = 4, a = j - std::min(j, reach), b = std::min(j + reach, all.size() - 1);
            const Vec in = all[j] - all[a], out = all[b] - all[j];
            const double l = (gps::length(in) + gps::length(out)) / 2;
            const Vec way = all[std::min(j + 1, all.size() - 1)] - all[j - 1];
            ways.push_back(way * (1 / std::max(gps::length(way), 1e-6)));
            bends.push_back(l > 1 && j > a && b > j ? std::atan2(gps::dot(gps::leftOf(in), out), gps::dot(in, out)) / l : 0);
        }
    }

    double gained(double s) const { return gain.empty() ? 1 : gain[size_t(std::clamp(int(s / kStep + 0.5), 0, int(gain.size()) - 1))]; }
    // m/s that a step of it can be taken at with so much grip, m/s2. Over a crest the wheels carry less, and hold less for it.
    // `press`: what the car's own weight is added to at speed (Car::press).
    double takes(size_t i, double grip, double press = 0) const {
        const double g = grip * (i < gain.size() ? gain[i] * gain[i] : 1);
        return bendAt(g, std::fabs(bends[i]) + (i < crest.size() ? g * crest[i] / 9.8 : 0), press);
    }
    double length() const { return p.empty() ? 0 : (p.size() - 1) * kStep; }
    double bend(double s) const { return bends.empty() ? 0 : bends[std::clamp(int(s / kStep + 0.5), 0, int(bends.size()) - 1)]; }
    Vec goes(double s) const {
        const int i = std::clamp(int(s / kStep), 0, int(p.size()) - 2);
        const double x = std::clamp(s / kStep - i, 0., 1.);
        const Vec way = ways[size_t(i)] * (1 - x) + ways[size_t(i) + 1] * x;
        return way * (1 / std::max(gps::length(way), 1e-6));
    }
    Vec at(double s, double d) const {
        const int i = std::clamp(int(s / kStep), 0, int(p.size()) - 2);
        return p[i] + (p[i + 1] - p[i]) * (s / kStep - i) + gps::leftOf(goes(s)) * d;
    }
    // Where a point is: m along it, and m to the left of it.
    void find(Vec at, double* s, double* d) const {
        double best = 1e18;
        for (size_t i = 0; i + 1 < p.size(); i++) {
            const Vec way = p[i + 1] - p[i], to = at - p[i];
            const double l2 = std::max(gps::dot(way, way), 1e-6), raw = gps::dot(to, way) / l2;
            const double k = std::clamp(raw, i == 0 ? -20. : 0., 1.);
            const Vec off = to - way * k;
            const double away = gps::dot(off, off);
            if (away < best) best = away, *s = (i + k) * kStep, *d = gps::dot(gps::leftOf(way), to) / std::sqrt(l2);
        }
    }
};

// Another vehicle, along the line: m ahead of the car's middle, m to the left of the line, and how fast it goes both ways.
struct Other {
    double s = 0, d = 0, vs = 0, vd = 0, length = 4.8, width = 2;
};

struct Me {
    double d = 0, vd = 0, v = 0, length = 4.8, width = 2;
};

// ---- What matters to it, from practice ----

struct Weights {
    double end = 0.6;        // for each m/s at the end of the five seconds
    double beside = 30;      // for each second off the road
    double verge = 60;       // for each second beside the road or on a strip between two lanes, in a hurry too
    double outside = 120;    // and beyond the edges of a practised course: walls and posts stand there
    double close = 7;        // for each second with less than 0.7 m to something
    double swerve = 0.15;    // for the sideways acceleration
    double change = 2;       // for each m between this plan's place and the last one's
    double oncoming = 6;     // for each second in the lanes of oncoming traffic
    double grip = 0.64;      // of what the car holds: with that much it takes bends
    double brake = 0.65;     // of what its brakes are good for: so hard it plans to brake
    double room = 0.55;      // m to each side of the car that has to be free
    double follow = 0.3;     // s behind somebody it can't get past
    double away = 0.3;      // for each second and m that it isn't yet where it means to go
    double late = 0.7;      // of its brakes: so hard it means to brake for somebody ahead, and so late it begins to
    double on = 0.5;        // for each m that the lane it ends in lets it go on in the four seconds after those five
    double cut = 150;       // for ending where there is no way back to the line's own road
    double line = 0.6;       // for each m beside the line, which is as good a place as any when nothing speaks for another
    double back = 40;       // for going elsewhere before it has got to where it meant to go
    double meet = 90;       // for ending in somebody's way who comes towards the car, without the time to get out of it
    double again = 15;      // for changing its mind once more right after it did, and less so the longer ago that is
};

inline double gasGives(double v) {  // m/s2 with full gas, as the cars were seen to do in the game
    static const double k[] = {5.5, 5.5, 5.8, 5.3, 4.7, 3.4, 2.8, 2.0, 1.6, 0.8, 0.5, 0.2};  // each 5 m/s
    const double x = std::clamp(v / 5, 0., 10.99);
    const int i = int(x);
    return k[i] + (k[i + 1] - k[i]) * (x - i);
}

// The brakes aren't as strong as they are pressed: a quarter of the way down gave 0.4 of all they have in the first recorded drives and 0.3 in the later ones, and
// half of it 0.85 and 0.6. This is in between.
constexpr double kPressed[] = {0, 0.08, 0.25, 0.5, 1}, kGives[] = {0, 0.14, 0.35, 0.72, 1};
inline double between(const double (&from)[5], const double (&to)[5], double x) {
    int i = 0;
    while (i < 3 && x > from[i + 1]) i++;
    return to[i] + (to[i + 1] - to[i]) * std::clamp((x - from[i]) / (from[i + 1] - from[i]), 0., 1.);
}
inline double brakesGive(double pressed) { return between(kPressed, kGives, pressed); }
inline double pressFor(double share) { return between(kGives, kPressed, share); }  // the other way round

// What it knows of the car that it is in. It begins with a middling car that holds and brakes worse than most, and gets to know this one from there.
struct Car {
    static constexpr int kAt = 4;
    static constexpr double kSpeeds[kAt] = {5, 14, 25, 40};  // m/s
    double turns[kAt] = {1, 1, 1, 1};  // for the same steering, against turnsBy(): at each of these speeds
    double holds = 13;                 // m/s2 across
    double brakes = 9;                 // m/s2 with the brakes all the way down
    double pulls = 0.9;                // with full gas, against gasGives()
    double press = 0, stops = 0;       // what was added to it (more()): of its grip, from 20 m/s on, and m/s2 of its brakes
    static constexpr double kPress = 0.3;  // how much of the weight that is added is taken to be grip: a first step, more when a log says that it holds
    double more(double v) const { const double x = std::min(std::fabs(v) / 20, 1.); return 1 + press * x * x; }
    double most = 26;                  // m/s2 across that it is never taken for more than: what is high for its width falls over
    double length = 4.8, width = 2;

    // The first guess, from the top speed (m/s) that the game says it has: what is built to be fast holds, brakes and pulls better too. The two cars that were
    // measured are the 56 m/s one, which pulls 1.3 and brakes with 13, and the 81 m/s one, with 2.2 and 13. Rather a little less than too much.
    void guess(double top) {
        pulls = std::clamp(1.15 * std::pow(top / 56, 1.4), 0.35, 2.2), brakes = std::clamp(9 + 0.14 * (top - 50), 9., 12.5);
        holds = std::min(std::clamp(13 + 0.2 * (top - 56), 13., 18.), 0.9 * most);
    }
    // How much more it can gain by a risk than an ordinary fast car: 1 up to that, and more for what pulls harder.
    double bold() const { return std::clamp(pulls / 1.4, 1., 1.4); }

    double turning(double v) const {
        int i = 0;
        while (i < kAt - 2 && v > kSpeeds[i + 1]) i++;
        const double x = std::clamp((v - kSpeeds[i]) / (kSpeeds[i + 1] - kSpeeds[i]), 0., 1.);
        return turns[i] + (turns[i + 1] - turns[i]) * x;
    }
    // It turned as the pickup would have with the wheel at `did`, and its own was at `told`, which would have been `pull` m/s2 across for the pickup. All that was
    // seen at about this speed is taken together, as one look alone is far off, and newer looks count for more. What was seen at all speeds together is the
    // first guess for those that it wasn't driven at yet.
    void turned(double v, double told, double did, double pull, double dt) {
        const double much = std::fabs(told) > 1e-4 ? pull / std::fabs(told) : 0;  // m/s2 for all of the steering: small moves matter as much as big ones when it is fast
        all.saw(told * much, did * much, dt), first = all.ratio(kStart, kPrior, first);
        for (int i = 0; i < kAt; i++) at[i].saw(told * much, did * much, share(i, v) * dt), turns[i] = at[i].ratio(first, prior(i), turns[i]);
    }
    static constexpr double kStart = 1, kPrior = 3, kKeeps = 40;  // what is thought at first; how much that counts, in (m/s2)2 s; and s that are kept in mind
    static double share(int i, double v) {  // how much the speed `v` is that one, as turning() has it
        const double from = i ? kSpeeds[i - 1] : -1e9, to = i < kAt - 1 ? kSpeeds[i + 1] : 1e9;
        return v < kSpeeds[i] ? i ? std::max((v - from) / (kSpeeds[i] - from), 0.) : 1 : i < kAt - 1 ? std::max((to - v) / (to - kSpeeds[i]), 0.) : 1;
    }
    static double prior(int i) { return kPrior * std::min(kSpeeds[i] * kSpeeds[i] / 196, 1.); }  // a slow car can't turn as hard
    struct Seen {
        double told = 0, both = 0, did = 0;
        void saw(double a, double b, double share) {
            const double old = 1 - share / kKeeps;
            told = told * old + share * a * a, both = both * old + share * a * b, did = did * old + share * b * b;
        }
        // Both have errors of their own: bumps and other things turn a car as well. So it is neither how much of the one is in the other nor the other way round,
        // but nearly the middle of those. Where they hardly go together it says nothing.
        double ratio(double guess, double prior, double was) const {
            const double a = told + prior, b = did + prior * guess * guess, fits = (both + prior * guess) / std::sqrt(a * b);
            return fits > 0.4 ? std::clamp(std::sqrt(fits) * std::sqrt(b / a), 0.3, 3.5) : was;
        }
    } all, at[kAt];
    double first = kStart;
    void knows(int i, double x) { turns[i] = x, at[i] = {10 * prior(i), 10 * prior(i) * x, 10 * prior(i) * x * x}, first += (x - first) / (i + 1); }
};

// Gets to know a car by watching what it does with what its wheel and pedals are told. Whoever drives it: the player, the game's driver or this one.
class Feel {
public:
    // s until the car does what it is told to, from the recorded drives: longer when it is fast.
    static double lag(double v) { return std::clamp(0.12 + 0.0028 * v, 0.12, 0.25); }

    struct Look {
        double v = 0, turns = 0, slides = 0;      // m/s; rad/s to the left; how far its nose points away from where it goes, rad
        double steer = 0, gas = 0, brake = 0;     // what its controls are told
        bool odd = false;                         // something else moves it as well: nitrous, a handbrake, a hit, or a wheel that is off the ground
    };

    double strays = 0;             // for which share of the last moments the car didn't go where it was steered
    void forget() { past_.fill(0), strays = held_ = since_ = gained_ = asked_ = pull_ = told_ = did_ = wide_ = shock_ = 0, was_ = -1; }
    double gained() const { return gained_; }  // m/s2
    double told(double ago, double now) const { return ago <= 0 ? now : past_[size_t(std::max(int(past_.size()) - 1 - int(ago / kSlot + 0.5), 0))]; }  // how it was steered then

    void watch(Car& car, const Look& l, double turnsBy, double dt) {
        for (since_ += dt; since_ >= kSlot; since_ -= kSlot) std::rotate(past_.begin(), past_.begin() + 1, past_.end()), past_.back() = l.steer;
        const double then = past_[size_t(std::max(int(past_.size()) - 1 - int(lag(l.v) / kSlot + 0.5), 0))];
        const double like = then * turnsBy, wants = like * car.turning(l.v), does = l.turns / std::max(l.v, 3.);  // 1/m
        const double v2 = l.v * l.v, asked = std::fabs(wants) * v2 / car.more(l.v), pull = std::fabs(does) * v2 / car.more(l.v);                      // m/s2 across
        // Over a third of a second, as the answer comes a little sooner or later each time.
        const double some = std::min(1., dt / 0.3);
        asked_ += (wants * v2 / car.more(l.v) - asked_) * some, pull_ += (does * v2 / car.more(l.v) - pull_) * some, told_ += (then - told_) * some, did_ += (does / turnsBy - did_) * some;
        const double a = std::fabs(asked_), p = asked_ * pull_ > 0 ? std::fabs(pull_) : 0;
        // No brakes slow a car down like that, and no engine pushes it so: it was hit, or it hit something. That says nothing for a moment.
        const double gains = was_ >= 0 ? (l.v - was_) / std::max(dt, 1e-3) : 0;
        was_ = l.v, shock_ = std::fabs(gains) > 19 ? 0.6 : std::max(shock_ - dt, 0.);
        const bool odd = l.odd || shock_ > 0, calm = !odd && std::fabs(l.slides) < 0.12;
        if (calm && l.v > 3 && std::max(std::fabs(told_), std::fabs(did_)) > 0.015 && a < 0.7 * car.holds && std::max(asked, pull) < 0.9 * car.holds) car.turned(l.v, told_, did_, std::fabs(told_) * turnsBy * v2, dt);
        // Somebody else moves the wheel, or nobody at all, when the car is clearly steered and goes straight on or the other way. That it turns more or less than was
        // thought is something to learn from, and in a slide it is steered against the way that it turns.
        if (l.v > 8 && calm) strays += ((a > 2.5 && p < 0.15 * a) - strays) * std::min(1., dt / (a < 2.5 ? 3 : asked_ * pull_ < -2 ? 0.4 : 0.8));
        // It holds more than was thought when it goes where it is steered, and less when it goes on straight for a while.
        const bool grips = l.v > 8 && !odd;
        if (grips && std::fabs(pull_) > car.holds && std::fabs(l.slides) < 0.2) car.holds = std::min(car.holds + 4 * dt, car.most);
        if (grips && a > 0.6 * car.holds && p > 0.8 * a) car.holds = std::max(car.holds, std::min({car.holds + 2 * dt, car.most, p / 0.62}));
        // Below what it is thought to hold it never gets to know that it holds more. But how little it slides there says so: near its limit the nose of any car points
        // clearly further in than it goes. Bit by bit, and never to twice what it was seen to hold.
        if (grips && a > 0.55 * car.holds && p > 0.85 * a && std::fabs(l.slides) < 0.035) car.holds = std::max(car.holds, std::min({car.holds + 0.5 * dt, car.most, p / 0.55}));
        wide_ = grips && a > 0.9 * car.holds && p < 0.7 * a ? wide_ + dt : 0;
        if (wide_ > 0.35) car.holds += (std::max(p / 0.9, 6.) - car.holds) * std::min(1., 0.5 * dt);
        // And its brakes and its engine, once they have been at it for a moment.
        gained_ += (std::clamp(gains, -19., 19.) - gained_) * std::min(1., dt / 0.12);
        const int pushes = l.gas > 0.85 && l.brake < 0.05 ? 1 : l.brake > 0.2 && l.gas < 0.05 ? -1 : 0;
        held_ = pushes && pushes == pushed_ && !odd ? held_ + dt : 0.001, pushed_ = pushes;
        if (held_ < 0.4 || l.v < 5 || pull > 0.4 * car.holds) return;
        if (pushes < 0 && gained_ < -1) {
            const double all = -(gained_ + 0.6) / brakesGive(l.brake);  // with a light foot that is a guess: then it hardly counts
            car.brakes = std::clamp(car.brakes + (all - car.stops - car.brakes) * std::min(1., (l.brake > 0.8 ? 2.5 : l.brake > 0.45 ? 0.4 : 0.06) * dt), 4., 18.);
        }
        if (pushes > 0 && l.v < 40 && gained_ > -0.5) car.pulls = std::clamp(car.pulls + ((gained_ + 0.6) / l.gas / gasGives(l.v) - car.pulls) * std::min(1., 0.8 * dt), 0.15, 3.2);
    }

private:
    static constexpr double kSlot = 0.02;  // s
    std::array<double, 16> past_{};
    double since_ = 0, held_ = 0, was_ = -1, shock_ = 0, gained_ = 0, asked_ = 0, pull_ = 0, told_ = 0, did_ = 0, wide_ = 0;
    int pushed_ = 0;

};

constexpr double kNarrow = 20;  // m/s where there is less than half a metre to something solid
constexpr double kSure = 90;    // m: from so near it is certain what stands there and what doesn't

struct Plan {
    static constexpr double kTick = 0.2, kFor = 5;
    static constexpr int kTicks = int(kFor / kTick + 0.5);
    bool ok = false;           // there is a way that touches nothing
    double to = 0;             // m to the left of the line that it moves over to
    double cost = 1e18;
    double least = 0;          // the lowest speed on it
    const char* why = "";      // what keeps it from going faster
    std::array<double, kTicks + 1> s{}, d{}, v{};
    double brakes = 0;         // m/s2 that it brakes with at most
};

class Planner {
public:
    Weights w;
    double chase = 0;            // from 0 to 1, how much harder it drives because it is behind (AutoDrive V)
    bool feels = false;          // how its wheels turn is known (wheels.h)
    bool eager = false;          // AutoDrive Race: nearer to what the car can do
    bool rough = false;          // Aggressive: whoever drives the same way may be pushed (the user, 2026-12-30: the others in a race do it to us)
    bool shove = false;          // it has stood in a race for seconds with somebody in the way who stands too: he is pushed aside, gently
    static constexpr double kPush = 6;  // m/s faster than he is, at most, when they touch
    double push = 1, lean = 0;   // racecraft.h's Duel: how much harder it brakes, and m to the left of a practised line that it would rather drive
    bool race = false;           // under way in a race: to stand behind somebody who doesn't go on is no way
    double every = 0.1;          // s since the plan before this one: what is counted in plans here is meant for ten a second
    double grip = 9, brake = 5;  // m/s2: with those the last plan was made

    // `knownFor`: m ahead that have been looked at. `oncoming`: from so many m left of the line on, others come towards the car. `stopIn`: m until it should
    // be down to `stopAt` m/s, for the end of the trip. `hurry`: from 0 to 1, how little it minds the roadside and the lanes of oncoming traffic by now, as it
    // has been behind somebody slow for a while.
    Plan plan(const Car& car, const Line& line, const std::vector<Slice>& road, const std::vector<Other>& others, const Me& me, double knownFor, double oncoming, double stopIn,
              double stopAt, double hurry = 0) {
        const double by = moved(line);
        last_ += by, other_ += by;
        hurry_ = std::clamp(hurry, 0., 1.), car_ = car, bold_ = car.bold(), course_ = !line.pace.empty(), grip = (course_ ? feels ? kFeltGrip : kCourseGrip : w.grip) * (eager ? kEagerGrip : 1) * (1 + kChase * chase) * car.holds, brake = (course_ ? feels ? kFeltBrake : kCourseBrake : w.brake) * (eager ? kEagerBrake : 1) * std::fmin(push * (1 + kChase * chase), std::fmax(push, 1.25)) * (car.brakes + car.stops);
        late_ = w.late * std::clamp(1.4 - 0.08 * me.length, 0.6, 1.) * (car_.brakes + car_.stops);  // what is long and heavy is given more time
        limits(line, stopIn, stopAt), waysBack(road, me);
        near_.clear(), passes_ = !race, minds_ = false;
        for (const Other& o : others)
            if (o.s > -60 && o.s < 60 + 8 * std::max(me.v, 10.) && std::fabs(o.d) < 16) near_.push_back(o), minds_ |= o.s > 0 && o.vs > 4, passes_ |= o.s > 0 && o.s < 25 + 2 * me.v && o.vs > 4;
        // It goes through with what it has begun: somewhere else has to be better several times running, unless there is no way any more to where it meant to go.
        Plan best;
        if (had_ && std::fabs(last_ - me.d) < 11) for (const double hard : kHard) consider(&best, line, road, me, knownFor, oncoming, last_, hard);
        const Plan keep = best;
        for (int i = -12; i <= 12; i++) {
            const double to = 0.9 * i;
            if (std::fabs(to - me.d) > 9) continue;
            for (const double hard : kHard) consider(&best, line, road, me, knownFor, oncoming, to, hard);
        }
        consider(&best, line, road, me, knownFor, oncoming, me.d, kHard[2]);  // and straight on
        for (const double to : gaps(road, me))
            for (const double hard : kHard) consider(&best, line, road, me, knownFor, oncoming, to, hard);
        if (std::fabs(best.to - last_) > 1.5 && keep.ok) {
            asked_ = std::fabs(best.to - other_) < 1.5 ? asked_ + every / 0.1 : every / 0.1, other_ = best.to;
            if (asked_ + 0.01 < (std::fabs(me.d - last_) > 1 ? 5 : 3) && best.cost > keep.cost - 100) best = keep;
            else since_ = 0;
        } else asked_ = 0;
        since_ += every / 0.1;
        last_ = best.to, had_ = true;
        marks_[0] = line.at(std::min(best.s[8] + 4, line.length() - 4), last_), marks_[1] = line.at(std::min(best.s[16] + 8, line.length() - 4), last_);
        return best;
    }

    void forget() { had_ = false, asked_ = 0, since_ = 99; }

    // The line may have gone over to another lane since the last plan, as the game's GPS line does now and then. What the plan meant to do was for the road, not for
    // the line. Says how many m further to the left of the line the same places of the road are now. To be asked before the next plan is made.
    double moved(const Line& line) const {
        if (!had_ || line.p.size() < 2) return 0;
        double now[2] = {last_, last_};
        for (int i : {0, 1}) {
            double s = 0;
            line.find(marks_[i], &s, &now[i]);
            if (s < 1 || s > line.length() - 2) now[i] = i ? now[0] : last_;
        }
        const double by = (std::fabs(now[0] - now[1]) < 1 ? (now[0] + now[1]) / 2 : now[0]) - last_;
        return std::fabs(by) < 12 ? by : 0;
    }

private:
    static constexpr double kShove = 4;  // m/s
    // one that stands is as solid as ever, unless it has been in the way for long; one that comes towards it always
    bool pushes(const Other& o) const { return race && ((rough && o.vs > 4) || (shove && std::fabs(o.vs) < 2)); }
    Car car_;
    // On a course whose racing line is known (Formula GTA's) the whole way is known, and it is driven nearer to what the car can do. What stands there for certain
    // and who drives there counts as everywhere else.
    static constexpr double kCourseGrip = 0.7, kCourseBrake = 0.65, kCourseLine = 1.5;
    static constexpr double kFeltGrip = 0.76, kFeltBrake = 0.72;  // with its wheels known (wheels.h): a first step, more when a log says that it holds
    static constexpr double kChase = 0.15, kEagerGrip = 1.15, kEagerBrake = 1.15;  // measured in the tests' races: 77.4 s a lap in place of 79.3 with 1, and no more walls
    bool course_ = false;
    double hurry_ = 0, bold_ = 1;  // a car that gains more by the same risk would take any: so each costs it more
    std::vector<double> limit_;  // m/s, every step of the line
    std::vector<Other> near_;
    bool passes_ = false;  // somebody is just ahead
    bool minds_ = false;   // somebody drives ahead, further on too: past him it stays between the edges. Alone it uses all of the width, and past one who stands any way will do
    double last_ = 0, late_ = 6;
    double other_ = 0;           // where it would rather go
    double asked_ = 0;           // and for how many plans running
    double since_ = 99;             // plans since it last changed its mind
    Vec marks_[2];
    bool had_ = false;

    // From where there is a way back to the line's own road, slice by slice: an exit lane is as good as any other until something solid divides it from the road.
    std::vector<Cells> back_;
    static Cells wider(Cells c, int by) {
        for (; by > 0; by--) c |= c << 1 | c >> 1;
        return c & kAllCells;
    }
    static constexpr Cells kAllCells = (Cells(1) << kCells) - 1;
    void waysBack(const std::vector<Slice>& road, const Me& me) {
        back_.clear();
        size_t many = 0;
        while (many < road.size() && road[many].known) many++;
        if (many < 4) return;
        const int half = int(me.width / 2 / kCell + 0.5), moves = std::max(int(kSlice / std::max(me.v, 8.) * 2.5 / kCell), 1);
        const auto fits = [&](size_t i) { return ~wider(road[i].solid, half) & kAllCells; };
        // At its end: all of the road that the line is on, up to where that is divided.
        const Cells free = fits(many - 1), paved = wider(road[many - 1].paved, 2) & kAllCells;
        int from = -1;
        for (int i = 0; i <= 16 && from < 0; i++) for (const int c : {kMiddle + i, kMiddle - i}) if (free >> c & 1) { from = c; break; }
        if (from < 0) return;
        const Cells on = paved >> from & 1 ? free & paved : free;
        Cells good = Cells(1) << from;
        for (Cells was = 0; was != good;) was = good, good = wider(good, 1) & on;
        back_.assign(many, 0), back_[many - 1] = good;
        for (size_t i = many - 1; i-- > 0;) back_[i] = wider(back_[i + 1], moves) & fits(i);
    }
    bool wayBack(double s, double d) const {
        const size_t i = size_t(std::max(s, 0.) / kSlice);
        const int c = std::clamp(int(std::lround(d / kCell)) + kMiddle, 0, kCells - 1);
        return i >= back_.size() || (wider(back_[i], 2) >> c & 1);
    }

    // m that it gets on in the lane it ends in, in the next few seconds.
    double goesOn(double s, double d, double v, const Me& me) const {
        // As fast as it could go there, and not only as fast as it goes by now: behind somebody it is as slow as he is, and a free lane beside him would seem no better.
        constexpr double kThen = 4;
        double all = 0, u = std::max(v, 5.);
        for (double t = 0; t < kThen; t += 0.5) u = std::min(u + 0.9 * car_.pulls * gasGives(u) * 0.5, std::max(limitAt(s + all), std::min(u, 8.))), all += u * 0.5;
        double most = all;
        for (const Other& o : near_) {
            const double gap = o.s + o.vs * Plan::kFor - s - (o.length + me.length) / 2;
            const double in = std::clamp(((o.width + me.width) / 2 + 0.7 - std::fabs(o.d + o.vd * 1.2 - d)) / 0.8, 0., 1.);  // how much he is in the way
            if (gap < -me.length || in <= 0) continue;
            const double gets = o.vs < -2 ? std::max(gap, 0.) * v / std::max(v - o.vs, 1.) : std::max(gap - 0.3 * std::max(o.vs, 0.), 0.) + std::max(o.vs, 0.) * kThen;
            most = std::min(most, all + (std::min(gets, all) - all) * in);
        }
        return std::max(most, 0.);
    }
    // The lanes of the others are fine to get past somebody, as long as there is time to get out of them again before anybody is there.
    double meets(double s, double d, double v, const Me& me) const {
        double worst = 0;
        for (const Other& o : near_) {
            if (o.vs > -2) continue;
            const double off = std::fabs(o.d + o.vd * 1.2 - d) - (o.width + me.width) / 2, gap = o.s + o.vs * Plan::kFor - s - (o.length + me.length) / 2;
            if (off > 0.8 || gap < 0) continue;
            const double in = gap / std::max(v - o.vs, 1.), needs = 3;  // s
            worst = std::max(worst, w.meet * std::clamp(1 - in / needs, 0., 1.) * std::clamp((0.8 - off) / 0.8, 0., 1.));
        }
        return worst;
    }
    static constexpr double kHard[] = {2, 4.5, 9};  // m/s2 across: how hard it may move over

    // The middles of narrow ways through, such as between toll booths.
    static std::vector<double> gaps(const std::vector<Slice>& road, const Me& me) {
        std::vector<double> all;
        Cells last = 0;
        for (const Slice& r : road) {
            if (!r.known || !r.solid || r.solid == last) continue;
            last = r.solid;
            for (int i = 0, from = -1; i <= kCells; i++) {
                const bool free = i < kCells && !(r.solid >> i & 1);
                if (free && from < 0) from = i;
                if (free || from < 0) continue;
                const double wide = (i - from + 1) * kCell, middle = ((from + i - 1) / 2. - kMiddle) * kCell;
                from = -1;
                if (wide < me.width + 0.4 || wide > 5.5 || std::fabs(middle - me.d) > 9) continue;
                if (std::none_of(all.begin(), all.end(), [&](double d) { return std::fabs(d - middle) < 0.2; })) all.push_back(middle);
            }
            if (all.size() > 10) break;
        }
        return all;
    }

    void limits(const Line& line, double stopIn, double stopAt) {
        limit_.assign(line.p.size(), 1e9);
        for (size_t i = 0; i < limit_.size(); i++) {
            limit_[i] = line.takes(i, grip, car_.press) * (course_ && i < line.pace.size() ? line.pace[i] : 1);
            if (i * Line::kStep >= stopIn) limit_[i] = std::min(limit_[i], stopAt);
        }
        for (size_t i = limit_.size(); i-- > 1;) limit_[i - 1] = std::min(limit_[i - 1], std::sqrt(limit_[i] * limit_[i] + 2 * brake * Line::kStep));
    }

    double limitAt(double s) const { return limit_.empty() ? 1e9 : limit_[std::clamp(int(s / Line::kStep), 0, int(limit_.size()) - 1)]; }

    void consider(Plan* best, const Line& line, const std::vector<Slice>& road, const Me& me, double knownFor, double oncoming, double to, double hard) const {
        // Across the road: fast while it is far away and slower the nearer it gets, so that it doesn't get there with a swing. There is a new plan ten times a second,
        // from where the car is by then. As this only depends on that and on how the car moves, the next plan goes on just like this one, and what the car is off its
        // way is made good at once. (A smooth curve over a fixed time isn't like that: it begins gently, so with each new plan it only ever began.)
        const double A = std::min(hard, 0.8 * grip), kNearing = 2.3, begins = A / (kNearing * kNearing);
        struct { double d, vd, a; } is = {me.d, me.vd, 0};
        const auto across = [&](double dt, double* a) {
            for (int i = 0; i < 4; i++) {
                const double left = to - is.d, way = std::fabs(left), wants = std::copysign(way < begins ? kNearing * way : std::sqrt(2 * A * (way - begins / 2)), left);
                is.a += (std::clamp(5 * (wants - is.vd), -1.4 * A, 1.4 * A) - is.a) * std::min(1., dt / 4 / 0.12), is.vd += is.a * dt / 4, is.d += is.vd * dt / 4;
            }
            return *a = is.a, is.d;
        };
        std::array<double, Plan::kTicks + 1> ds, as;
        ds[0] = me.d, as[0] = 0;
        // A slow car gets to the side only as fast as it gets ahead.
        const auto pace = [&](double v) { return std::min(1., v / (2.2 * std::max(std::sqrt(std::fabs(to - me.d) * A) / 2, 1.))); };

        double wall = 1e9, narrow = 1e9;  // m until something solid is in the way, and until it gets so narrow that it has to slow down
        double doubt = 1e9;               // and until something may be in the way
        Plan p;
        // First to find out where that is, and then once more, slowing down for it.
        for (int round = 0; round < 2; round++) {
            p = Plan(), p.to = to, p.s[0] = 0, p.d[0] = me.d, p.v[0] = p.least = me.v;
            double cost = 0, stays = 0, s = 0, v = me.v, hit = 1e9, slim = 1e9, unsure = 1e9;
            is = {me.d, me.vd, 0};
            for (int k = 0; k < Plan::kTicks; k++) {
                const double t = k * Plan::kTick, d = ds[k];
                // In a bend it isn't as exact.
                const double sway = 0.3 * std::min(std::fabs(line.bend(s)) * v * v / 8, 1.), half = me.width / 2 + 0.12 + std::min(v, 10.) * 0.013 + sway;
                // Further in on a bend the way is shorter and turns tighter, and further out it is the other way round.
                const double inside = std::max(1 - line.bend(s) * d, 0.3);
                double may = limitAt(s + v * 0.1) * std::sqrt(inside);
                const char* why = may < 90 ? "bend" : "";
                const auto atMost = [&](double x, const char* because) { if (x < may) may = x, why = because; };
                if (!course_) atMost(std::sqrt(2 * 1.2 * brake * std::max(knownFor + 20 - s, 1.)), "unknown");
                if (round) atMost(std::sqrt(2 * brake * std::max(wall - s - me.length / 2 - std::clamp(v, 2.5, 8.), 0.)), "solid");
                // By the time it is near enough to be certain it has to be slow enough to stop there, and no slower.
                if (round && doubt < 1e8 && !course_) atMost(std::sqrt(2 * 1.4 * brake * kSure + 2 * brake * std::max(doubt - s - kSure, 0.)), "unknown");
                if (round && narrow < 1e8) atMost(std::sqrt(kNarrow * kNarrow + 2 * brake * std::max(narrow - s - me.length / 2, 0.)), "narrow");
                double tight = 9;
                bool squeezed = false;
                for (const Other& o : near_) {
                    const double ahead = o.s + o.vs * t - s, od = o.d + o.vd * std::min(t, 1.2), off = std::fabs(od - d) - (o.width + me.width) / 2;
                    const double gap = std::fabs(ahead) - (o.length + me.length) / 2;
                    if (gap < 1.5 && off < 0.7 && !pushes(o)) tight = std::min(tight, off);
                    const bool pushed = pushes(o);
                    if (off >= w.room * (pushed ? 0.4 : 1) + 0.25 * (bold_ - 1) + 0.1 * std::max(me.length - 4.8, 0.) + sway) continue;
                    if (gap < (ahead > 0 ? 0.5 : 2.5 + 0.4 * std::max(o.vs - v, 0.)) && off < 0.25 + sway) {  // they touch. What is behind the car now and drives into it does so by itself, unless the car gets in its way
                        const bool mine = ahead > 0 || std::fabs(d - me.d) > 0.8 || std::fabs(o.d - me.d) > 1.5;
                        cost += (pushed ? 15 : mine ? 400 : 20) * (1 + 0.1 * std::fabs(v - o.vs)) / (0.5 + t);
                    }
                    if (ahead <= 0) continue;
                    const double leads = std::max(o.vs, 0.), free = std::max(gap - (std::fabs(o.vs) < 1 ? 4 : 1.5) - w.follow * leads - 0.15 * std::max(v - leads, 0.), 0.);
                    if (o.vs < -2) atMost(std::max(0., std::sqrt(brake * std::max(gap - 5, 0.)) + o.vs / 2), "oncoming");
                    else atMost((pushed ? o.vs > 4 ? kPush : kShove : 0) + leads + std::min(std::sqrt(2 * late_ * free), free / 0.8) - (gap < 1 && !pushed ? 2 : 0), "car");  // he goes on meanwhile. Gently for the last metres
                }
                const double in = std::fabs(may - v) < 1 ? 0.6 : Plan::kTick;  // no hurry for the last bit
                const double a = v < may ? std::min((car_.pulls * gasGives(v)), (may - v) / in) : std::max(-car_.brakes - car_.stops, (may - v) / in);
                const double next = std::max(v + a * Plan::kTick, 0.), on = s + (v + next) / 2 * Plan::kTick / inside;
                ds[k + 1] = across(Plan::kTick * pace((v + next) / 2), &as[k + 1]);
                p.brakes = std::max(p.brakes, -a);
                if (next < p.least) p.least = next;
                if (next < v + (car_.pulls * gasGives(v)) * Plan::kTick * 0.5 && !*p.why) p.why = why;
                // What stands on the way of this tick, and whether that is road.
                if (std::fabs(ds[k + 1]) + half > kMiddle * kCell && std::fabs(ds[k + 1]) > std::fabs(d)) hit = std::min(hit, on);  // where it hasn't looked
                const Cells mine = cells(d - half, d + half) | cells(ds[k + 1] - half, ds[k + 1] + half), close = cells(d - half - 0.5, d + half + 0.5);
                for (int i = std::max(int((s - me.length / 2) / kSlice), 0); i <= int((on + me.length / 2) / kSlice) + 1 && i < int(road.size()); i++) {
                    const Slice& r = road[i];
                    if (!r.known) continue;
                    if ((r.maybe & mine) && i * kSlice > s + 1) unsure = std::min(unsure, i * kSlice);
                    // The one the car is beside right now can't be helped any more where it only just touches.
                    if ((r.solid & (k ? mine : cells(d - me.width / 2 + 0.3, d + me.width / 2 - 0.3))) && i * kSlice - kSlice / 2 < hit) hit = std::max(i * kSlice - kSlice / 2, s + (k ? me.length / 2 : 0));
                    if (r.solid & close) tight = std::min(tight, 0.3), slim = std::min(slim, i * kSlice), squeezed = true;
                }
                const int here = int(s / kSlice);
                if (here >= 0 && here < int(road.size()) && road[here].known) {
                    const Cells under = cells(d - me.width / 2 + 0.25, d + me.width / 2 - 0.25);
                    int off = 0, all = 0;
                    for (Cells c = under; c; c &= c - 1) all++;
                    for (Cells c = under & ~road[here].paved; c; c &= c - 1) off++;
                    cost += w.beside * bold_ * (1 - 0.8 * hurry_ / bold_) * Plan::kTick * off / std::max(all, 1);
                    if (const Cells bad = (passes_ ? under & road[here].verge : 0) | (minds_ ? under & road[here].outside : 0)) {
                        int over = 0;
                        for (Cells c = under & (~road[here].paved | (minds_ ? road[here].outside : 0)); c; c &= c - 1) over++;
                        cost += (bad & road[here].outside ? w.outside : w.verge) * Plan::kTick * std::min(v / 12, 1.) * (0.4 + 0.6 * over / std::max(all, 1));
                    }
                }
                if (squeezed && v > kNarrow) cost += 0.25 * bold_ * (v - kNarrow) * Plan::kTick;
                if (tight < 0.7) cost += w.close * bold_ * Plan::kTick * (0.7 - std::max(tight, 0.)) / 0.7;
                if (inside < 0.8) cost += 40 * (0.8 - inside) * Plan::kTick;
                if (d > oncoming) cost += w.oncoming * (1 - 0.6 * hurry_) * Plan::kTick * std::min(d - oncoming, 2.);
                const double pull = as[k] + line.bend(s) / inside * v * v;
                const double fine = 1.15 * grip * car_.more(v) * line.gained(s) * line.gained(s);
                if (std::fabs(pull) > fine) cost += 6 * (std::fabs(pull) - fine) * Plan::kTick;
                cost += w.swerve * as[k] * as[k] * Plan::kTick + w.away * std::min(std::fabs(ds[k] - to), 4.) * Plan::kTick;
                if (round && hit < 1e9 && on + me.length / 2 > hit) return better(best, p, cost + 300 * (1 + 0.1 * v) / (0.5 + t), false, s, v, k, ds);
                s = on, v = next;
                p.s[k + 1] = s, p.d[k + 1] = ds[k + 1], p.v[k + 1] = v;
            }
            if (round || (hit > 1e8 && slim > 1e8 && unsure > 1e8)) {
                if (had_) cost += w.change * std::min(std::fabs(to - last_), 3.) + (std::fabs(to - last_) > 1.5 ? (std::fabs(me.d - last_) > 1 ? w.back : 0) + w.again * std::max(1 - since_ / 30., 0.) : 0);
                cost += (course_ ? kCourseLine : w.line) * bold_ * std::fabs(to - lean);
                cost += meets(s, to, v, me);
                { const double on = goesOn(s, to, v, me); cost -= w.on * on; stays = race && v < 3 && on < 15 ? 80 : 0; }
                if (!wayBack(s, to)) cost += w.cut;
                return better(best, p, cost + stays - s - w.end * v, cost < 100 + w.cut, s, v, Plan::kTicks, ds);
            }
            wall = hit, narrow = slim, doubt = unsure;
        }
    }

    static void better(Plan* best, Plan& p, double cost, bool ok, double s, double v, int ticks, const std::array<double, Plan::kTicks + 1>& ds) {
        if (cost >= best->cost) return;
        for (int k = ticks + 1; k <= Plan::kTicks; k++) s += v * Plan::kTick, p.s[k] = s, p.d[k] = ds[size_t(std::min(ticks + 1, Plan::kTicks))], p.v[k] = 0;
        p.cost = cost, p.ok = ok, *best = p;
    }
};

// ---- Its hands and feet ----

struct Pose {
    Vec at;
    double course = 0, nose = 0;  // the way the car goes, and the way it points
    double v = 0, turns = 0;      // m/s, and rad/s that its course turns by
};

struct Pedals {
    double steer = 0, gas = 0, brake = 0;  // steer: -1 to 1
};

class Hands {
public:
    Car car;
    Feel feel;

    // 1/m that a car turns with all of the steering: a pickup in the recorded drives. Others turn more or less, see Car.
    static double turnsBy(double v) {
        static const double k[] = {0.2, 0.18, 0.15, 0.085, 0.065, 0.06, 0.057, 0.055, 0.052, 0.05, 0.05, 0.05};
        const double x = std::clamp(v / 5, 0., 10.99);
        const int i = int(x);
        return k[i] + (k[i + 1] - k[i]) * (x - i);
    }

    void take(const Plan& plan, const Line& line, double now) {
        made_ = now, path_.clear(), gone_.clear(), at_.clear();
        for (int k = 0; k <= Plan::kTicks; k++)
            if (path_.empty() || plan.s[k] > gone_.back() + 0.3) path_.push_back(line.at(plan.s[k], plan.d[k])), gone_.push_back(plan.s[k]), at_.push_back(plan.v[k]);
            else at_.back() = plan.v[k];
        if (path_.size() < 2) path_.push_back(line.at(plan.s[0] + 3, plan.d[0])), gone_.push_back(plan.s[0] + 3), at_.push_back(0);
    }
    void start() { feel.forget(), steer_ = 0, wrong_ = 0, gas_ = brake_ = 0, slower_ = faster_ = 0; }
    bool has(double now) const { return path_.size() > 1 && now - made_ < 0.6; }

    // `odd`: something else moves the car as well just now, such as nitrous. `wheel`: somebody else steers (Race Assist): what the wheel says then.
    Pedals look(const Pose& p, double grip, double dt, bool odd = false, const double* wheel = nullptr) {
        if (wheel) steer_ = *wheel;
        // Where the car will be when it does what it is told now, as it still does what it was told before; and the point of the plan that it is to head for from
        // there. The nose turns first, and the way that the car goes follows it.
        const double kLate = 0.25, kNose = 0.08, kDead = 0.04;
        Vec from = p.at;
        double nose = 0, course = -std::remainder(p.nose - p.course, 2 * 3.14159265358979323846), turns = p.turns, till = 0;
        const double bend = turnsBy(p.v) * car.turning(p.v) * p.v;
        for (; till < kLate; till += 0.02) {
            turns += (feel.told(kDead - till, steer_) * bend - turns) * 0.02 / (kLate - kDead);
            nose += turns * 0.02, course += (nose - course) * 0.02 / kNose;
            const double way = p.nose + course;
            from = from + Vec{std::cos(way), std::sin(way)} * (p.v * 0.02);
        }
        size_t i = 0;
        double k = 0, best = 1e18;
        for (size_t j = 0; j + 1 < path_.size(); j++) {
            const Vec way = path_[j + 1] - path_[j], to = from - path_[j];
            const double x = std::clamp(gps::dot(to, way) / std::max(gps::dot(way, way), 1e-6), 0., 1.), away = gps::length(to - way * x);
            if (away < best) best = away, i = j, k = x;
        }
        off = best;
        const auto speedAt = [&](size_t j, double x) { return at_[j] + (at_[j + 1] - at_[j]) * x; };
        double reach = std::max(0.5 * p.v, 5.), left = reach;
        const Vec first = path_[i + 1] - path_[i];
        size_t j = i;
        double x = k, l = gps::length(first) * (1 - k);
        while (left > l && j + 2 < path_.size()) left -= l, j++, x = 0, l = gps::length(path_[j + 1] - path_[j]);
        const Vec way = path_[j + 1] - path_[j];
        const Vec aim = path_[j] + way * (x + left / std::max(gps::length(way), 1e-6));
        const double ahead = p.nose + course;
        const Vec goes{std::cos(ahead), std::sin(ahead)}, to = aim - from;
        const double far2 = std::max(gps::dot(to, to), 9.);
        double wants = 2 * gps::dot(gps::leftOf(goes), to) / far2;  // 1/m: the circle that leads there
        const double most = 1.25 * grip / std::max(p.v * p.v, 25.);
        wants = std::clamp(wants, -most, most);

        // What it has told the car to do a moment ago, against what the car does: a car that turns less for it gets more.
        const double slides = std::remainder(p.nose - p.course, 2 * 3.14159265358979323846);
        feel.watch(car, {p.v, p.turns, slides, steer_, gas_, brake_, odd}, turnsBy(p.v), dt);
        const double gives = turnsBy(p.v) * car.turning(p.v), does = p.turns / std::max(p.v, 3.);
        wrong_ += (std::clamp(wants - does, -0.01, 0.01) - wrong_) * std::min(1., dt / 0.3);
        double steer = (wants + 0.35 * wrong_) / gives;
        // The tail comes out: into the slide.
        if (std::fabs(slides) > 0.09 && p.v > 6) steer -= 1.1 * (slides - std::copysign(0.09, slides));
        steer = std::clamp(steer, -1., 1.);
        if (!wheel) steer_ += std::clamp(steer - steer_, -5 * dt, 5 * dt);

        // The speed that the plan has a moment later.
        double s = 0.35 * p.v + 0.5, v = 0;
        size_t m = i;
        x = k, l = gps::length(first) * (1 - k);
        while (s > l && m + 2 < path_.size()) s -= l, m++, x = 0, l = gps::length(path_[m + 1] - path_[m]);
        v = speedAt(m, std::min(1., x + s / std::max(gps::length(path_[m + 1] - path_[m]), 1e-6)));
        wantsSpeed = v;
        const double needs = (v - p.v) / 0.35;
        Pedals out;
        out.steer = steer_;
        const double used = std::min(1., std::fabs(does) * p.v * p.v / (1.3 * grip)), spare = std::sqrt(1 - used * used);  // of the grip that the bend leaves
        // From one pedal to the other only when it means it, or when it is urgent.
        slower_ = needs < -1 ? slower_ + dt : 0, faster_ = needs > -0.4 ? faster_ + dt : 0;
        const bool brakes = brake_ > 0 ? needs < -0.6 : needs < -4 || slower_ > 0.15, pushes = gas_ > 0 ? needs > -0.6 : needs > 3 || faster_ > 0.25;
        // What it takes to hold the speed is little for a strong engine: with as much gas as an ordinary car needs for that, it crept into whoever it followed.
        const double strong = std::max(car.pulls * gasGives(p.v), 0.5);
        if (pushes) out.gas = std::clamp(needs / strong + std::min(0.15, 0.6 / strong), 0., 1.) * std::max(spare, 0.35);
        else if (brakes) out.brake = pressFor(-needs / (car.brakes + car.stops) * std::max(spare, 0.45));
        if (std::fabs(slides) > 0.25) out.gas = std::min(out.gas, 0.3), out.brake = std::min(out.brake, 0.3);
        gas_ = out.gas, brake_ = out.brake;
        return out;
    }

    double off = 0, wantsSpeed = 0;  // m from its plan; m/s

private:
    double made_ = -9, steer_ = 0, wrong_ = 0;
    double gas_ = 0, brake_ = 0;  // what it told them last
    double slower_ = 0, faster_ = 0;  // s for which it has wanted to be
    std::vector<Vec> path_;
    std::vector<double> gone_, at_;
};

// How little it minds what is risky by now: after a few seconds behind somebody slow it takes the roadside or the other lanes sooner.
struct Hurry {
    double is = 0;  // 0 to 1
    void look(const Plan& plan, double v, double dt) {
        const bool held = plan.why[0] == 'c' && plan.v[Plan::kTicks] < std::max(v + 3, 45.);  // by a car
        is = std::clamp(is + (held ? dt / 4 : -dt / 2), 0., 1.);
    }
};

// ---- Out of trouble ----

// Gets the car back to where the planner can drive it: from standing in front of something, from beside the road, or from facing the wrong way. It backs up
// with the wheel turned the other way, and then goes slowly for the line.
class Rescue {
public:
    bool on = false;
    int tries = 0;       // since it last got anywhere

    struct Look {
        double now = 0, v = 0;          // s; m/s along its nose, below 0 backwards
        double aim = 0;                 // rad to the left from its nose to a point of the line a little ahead
        double ahead = 99, behind = 99; // m free there
        double comes = 99;              // s until somebody from behind is where it would back up to
        double passes = 99;             // s until somebody drives past close by
        double d = 0, aside = 0;        // m to the left of the line; rad from the line's way to its nose
        bool ok = true;                 // the planner has a way
        bool waits = false;             // it stands behind somebody who may well go on
        double patience = 9;            // s that it waits there
        bool race = false;              // nobody waits for the others there: it backs off as far as it takes to get past them
        bool tight = false;             // it has a way, but stands too close to something to steer past that
        double gets = 99;               // m that the plan gets on in its five seconds
        bool straight = false;          // something solid is right beside it, where its tail would swing to
        double between = 0;             // it stands between two things, too close to both to back off: 1 where the way out is on the left, -1 on the right
    };

    // Whether it has the car now.
    bool wanted(const Look& l) {
        if (std::fabs(l.v) > 1.2 || (l.waits && !on)) { if (!on) still_ = l.now; }
        if (l.v > 8 && !on) tries = 0;
        const bool lost = std::fabs(l.d) > (std::fabs(l.v) > 10 ? 15 : 14) || std::fabs(l.aside) > 1.1, stuck = l.now - still_ > (l.waits ? l.patience : l.tight || l.ahead < 2.5 ? 0.5 : 2);
        if (!on) {
            waited_ = l.waits && std::fabs(l.v) < 1.2 ? (waited_ < 0 ? l.now : waited_) : -1;
            if (!lost && !stuck && !(waited_ >= 0 && l.now - waited_ > l.patience)) return false;
            // The first few metres are often enough, and more each time that they weren't.
            on = true, tries++, far_ = lost ? 3.5 : std::min(4. + 3 * tries, 16.), held_ = 0, begin(l, stuck || waited_ >= 0 || l.tight || l.ahead < 4);
        }
        // Done: it is back, and has backed off far enough from what it stood in front of.
        if (!back_ && std::fabs(l.d) < 9 && std::fabs(l.aside) < 0.8 && l.ok && !l.tight && !l.between && (!l.race || std::fabs(l.aim) < 0.2)) {  // and in a race its nose points at the way past
            // A way that ends right in front of where it stood is none: a little further back then, but not for ever.
            if (l.gets < (l.race ? 9 : 4) && (!l.waits || l.race) && tries < 5 && l.behind > 2.5 && std::fabs(l.v) < 3) return tries++, far_ = std::min(far_ + 3, 16.), begin(l, true), true;
            on = false, still_ = l.now, waited_ = -1;
        }
        return on;
    }

    Pedals look(const Look& l, double dt) {
        moved_ += l.v * dt;
        const double wheel = std::clamp(1.6 * l.aim, -1., 1.);
        // Out of a gap between two parked cars: ahead with the wheel turned one way, back with it turned the other way, slowly, until the nose is out.
        if (l.between != 0) {
            const double v = 1.7;
            if (l.passes < 3 && std::fabs(l.v) < 0.5 && held_ < 20) return held_ += dt, since_ += dt, Pedals{0, 0, 0.5};
            if (back_ ? l.behind < 0.6 - 0.45 * std::min(l.v, 0.) : l.ahead < 0.6 + 0.45 * std::max(l.v, 0.)) {
                if (std::fabs(l.v) > 0.4) return {0, 0, 0.8};
                back_ = !back_, since_ = l.now, moved_ = 0;
            }
            const double out = l.aside * l.between;  // rad that its nose points out by now
            if (back_) return {out < 0.8 ? -l.between : 0, l.v > -v ? -0.5 : 0, l.v < -v - 0.8 ? 0.3 : 0};
            return {out < 0.6 ? l.between : 0, std::clamp(0.4 * (v - l.v), 0., 0.6), l.v > v + 0.8 ? 0.3 : 0};
        }
        // To turn round it waits for a gap in the traffic.
        if (std::fabs(l.aim) > 1.9 && std::fabs(l.v) < 2 && l.passes < 5 && held_ < 15) return held_ += dt, since_ += dt, Pedals{0, 0, 0.5};
        // Nobody expects a car that comes backwards: it lets those from behind pass first, or goes on ahead where there is some room.
        if (back_ && l.comes < 3.5) {
            if (l.v > -0.5 && l.ahead > 3.5 && l.now - since_ > 1) back_ = false, moved_ = 0;
            since_ = std::max(since_, l.now - 1.2);
            if (back_ || l.v < -0.5) return {0, 0, l.v < -0.5 ? 1. : 0.5};
        }
        if (back_ && ((moved_ < -std::max(far_, 7.) && (l.ahead > 9.5 || moved_ < -15)) || l.behind < 1.2 - 0.5 * std::min(l.v, 0.) || l.now - since_ > 5 + 0.4 * far_ || (moved_ < -far_ && std::fabs(l.aim) < 0.12 && !l.tight))) {
            if (l.v < -0.8) return {0, 0, 0.8};
            back_ = false, since_ = l.now, moved_ = 0;
        }
        if (!back_ && (l.ahead < 2.5 || l.tight || (l.now - since_ > 3 && std::fabs(moved_) < 1.5)) && l.behind > 2.5) {
            if (l.v > 0.8) return {0, 0, 0.6};
            begin(l, true), tries++;
        }
        // First it has to get slow, and in its lane where it is to turn round.
        if (l.v > 9) return {std::fabs(l.aim) > 1.2 ? 0 : std::clamp(0.25 * l.aim, -0.15, 0.15), 0, 0.45};
        if (back_) return l.v > 0.8 ? Pedals{0, 0, 0.6} : Pedals{l.straight ? 0 : -wheel, l.v > -4 && l.behind > 2 - l.v ? -0.7 : 0, 0};
        const double wants = std::min(std::fabs(l.aim) > 0.6 ? 4. : 7., std::sqrt(5 * std::max(l.ahead - 0.8, 0.)));
        if (wants < 0.5) return {0, 0, 0.5};
        return {wheel, std::clamp(0.35 * (wants - l.v), 0., 0.8), l.v > wants + 1.5 ? 0.4 : 0};
    }

    void forget(double now) { on = false, tries = 0, still_ = now, waited_ = -1; }

private:
    bool back_ = false;
    double since_ = 0, moved_ = 0, still_ = 0, waited_ = -1, far_ = 5, held_ = 0;
    void begin(const Look& l, bool back) { back_ = back && l.behind > 2.5, since_ = l.now, moved_ = 0; }
};

}  // namespace pilot
