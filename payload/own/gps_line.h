// The GPS line, and where others are along it. Plain geometry, so it can be tested without the game. Metres, seconds, radians.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace gps {

struct Vec {
    double x = 0, y = 0;
};
inline Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y}; }
inline Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y}; }
inline Vec operator*(Vec a, double k) { return {a.x * k, a.y * k}; }
inline double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
inline double length(Vec a) { return std::hypot(a.x, a.y); }
inline Vec leftOf(Vec a) { return {-a.y, a.x}; }

// Another vehicle. Without a nose it isn't known which way that points: along the road then.
struct Other {
    Vec at, velocity, nose;
    double length = 4.8, width = 2;
};

constexpr double kStep = 5, kBehind = 40, kAhead = 1100, kTraffic = 600;
constexpr double kNotOnRoute = 60;  // further than this from the line, it isn't this car's route
constexpr double kBeforeBend = 10;  // it is slow enough for a bend that much before it
constexpr double kCuts = 1;         // m that a car cuts a bend of the line by: that has corners where the road only bends
constexpr double kTurn = 0.7;       // rad between the 30 m before and after a point: a turn as at a junction, and not only a bend

// The way ahead, a point every 5 m, from 40 m behind the car.
struct Path {
    std::vector<Vec> p;
    double side = 0;    // the car's own distance from the line (its lane)
    double behind = 0;  // m of the line behind the car. Where it hasn't got the 40, it is only guessed to go straight there

    // Which way it goes at a point, seen over `reach` points each way.
    Vec tangent(size_t i, size_t reach = 1) const {
        const Vec a = p[i - std::min(i, reach)], b = p[std::min(i + reach, p.size() - 1)];
        const double l = std::max(std::hypot(b.x - a.x, b.y - a.y), 1e-6);
        return {(b.x - a.x) / l, (b.y - a.y) / l};
    }
    // How far it turns at a point, seen over `reach` points each way, rad to the left.
    double turns(size_t i, size_t reach) const {
        const Vec in = p[i] - p[i - reach], out = p[i + reach] - p[i];
        return std::atan2(dot(leftOf(in), out), dot(in, out));
    }
};

// How fast something at a point moves to the left, off the way. The line has corners where the road only bends: what it does by one of two measures
// alone doesn't count.
inline double across(const Path& path, size_t i, Vec velocity) {
    const double a = dot(velocity, leftOf(path.tangent(i))), b = dot(velocity, leftOf(path.tangent(i, 3)));
    return a * b <= 0 ? 0 : std::fabs(a) < std::fabs(b) ? a : b;
}

inline Path straight(Vec car, Vec forward) {
    Path path;
    for (double s = -kBehind; s <= kTraffic; s += kStep) path.p.push_back({car.x + forward.x * s, car.y + forward.y * s});
    return path;
}

// Where a car is along a route: m from its start, m off it to the left, and whether it faces another way there.
struct Place {
    double along = 0, side = 0;
    bool wrongWay = false;
};

// The place on a route that is nearest to a car; false when the car isn't on it. A route can cross over itself, or pass by its own end, and the
// nearest stretch is then the wrong one: one that doesn't go the car's way counts as further off.
inline bool place(const std::vector<Vec>& route, Vec car, Vec forward, Place* out) {
    double best = kNotOnRoute, s = 0;
    for (size_t i = 0; i + 1 < route.size(); i++) {
        const Vec a = route[i], way = route[i + 1] - a;
        const double l = length(way);
        if (l < 0.01) continue;
        const double t = std::clamp(dot(car - a, way) / (l * l), 0., 1.);
        const bool wrongWay = length(forward) > 0 && dot(forward, way) <= 0.35 * l;
        const double off = length(a + way * t - car) + (wrongWay ? 25 : 0);
        if (off < best) best = off, *out = {s + t * l, dot(leftOf(way), car - a) / l, wrongWay};
        s += l;
    }
    return best < kNotOnRoute;
}

inline double lengthOf(const std::vector<Vec>& route) {
    double all = 0;
    for (size_t i = 0; i + 1 < route.size(); i++) all += length(route[i + 1] - route[i]);
    return all;
}

// Metres of route left from where the car is, or -1 when it isn't on it.
inline double remaining(const std::vector<Vec>& route, Vec car, Vec forward = {}) {
    Place here;
    return place(route, car, forward, &here) ? lengthOf(route) - here.along : -1;
}

// The first point of a route that is at least so many metres from its start, or its last one; how many that are, and which way the route goes there.
inline Vec pointAfter(const std::vector<Vec>& route, double* metres, Vec* goes) {
    Vec at;
    double s = 0;
    for (size_t i = 0; i + 1 < route.size(); i++) {
        const Vec way = route[i + 1] - route[i];
        const double l = length(way);
        if (l < 0.01) continue;
        s += l, at = route[i + 1], *goes = way * (1 / l);
        if (s >= *metres) break;
    }
    *metres = s;
    return at;
}

// The part of a route near the car and ahead of it. False when the car isn't on it.
inline bool along(const std::vector<Vec>& route, Vec car, Path* out, Vec forward = {}, double ahead = kAhead) {
    Place here;
    if (!place(route, car, forward, &here)) return false;
    out->p.clear();
    out->side = here.side, out->behind = here.along;
    double next = here.along - kBehind, s = 0;
    for (size_t i = 0; i + 1 < route.size() && next <= here.along + ahead; i++) {
        const Vec a = route[i], way = route[i + 1] - a;
        const double l = length(way);
        if (l < 0.01) continue;
        // Before its first point it goes on straight backwards, so the car is always 40 m along it.
        for (; next <= s + l && next <= here.along + ahead; next += kStep) out->p.push_back(a + way * ((next - s) / l));
        s += l;
    }
    return out->p.size() >= 2;
}

// The speed that still leaves room to slow to `v` in `room` metres.
inline double slowingTo(double v, double room, double brake) { return std::sqrt(v * v + 2 * brake * std::max(0., room)); }

// The bend the car is in or about to be in: its radius, and 1 to the left or -1 to the right. False on a straight.
inline bool bendAt(const Path& path, double ahead, double* radius, double* way) {
    const size_t i = size_t((kBehind + ahead) / kStep), reach = 3;
    if (i < reach || i + reach >= path.p.size()) return false;
    const auto heading = [&](size_t a, size_t b) { return std::atan2(path.p[b].y - path.p[a].y, path.p[b].x - path.p[a].x); };
    const double by = std::remainder(heading(i, i + reach) - heading(i - reach, i), 2 * 3.14159265358979323846);
    if (std::fabs(by) < 0.06) return false;
    *radius = reach * kStep / std::fabs(by);
    *way = by > 0 ? 1 : -1;
    return true;
}

// The fastest speed for the bends ahead, for a car that takes them with `grip` m/s2 across. It is down to that a little before each of them. Each is
// looked at over 10 to 150 m both ways, and what is tightest counts.
inline double forBends(const Path& path, double grip) {
    double limit = 1e9;
    for (size_t i = 6; i < path.p.size(); i++)  // from 10 m behind the car
        for (const size_t reach : {2, 3, 4, 6, 8, 12, 20, 30}) {
            if (i < reach || i + reach >= path.p.size()) break;
            const double metres = reach * kStep, angle = std::fabs(path.turns(i, reach)) - 2 * kCuts / metres;
            if (angle > 0) limit = std::min(limit, slowingTo(std::sqrt(grip * metres / angle), i * kStep - kBehind - kBeforeBend, 0.7 * grip));
        }
    return limit;
}

// Metres from the car to the next sharp turn, or to where the path ends.
inline double untilTurn(const Path& path) {
    for (size_t i = size_t(kBehind / kStep), reach = 6; i + reach < path.p.size(); i++)
        if (std::fabs(path.turns(i, reach)) > kTurn) return i * kStep - kBehind;
    return path.p.size() * kStep - kStep - kBehind;
}

// Another vehicle as seen along the path. To the left is positive.
struct Seen {
    double gap;            // m from this car's nose to its tail; below 0 it is level with this car or behind it
    double side, speed;    // m from the line; m/s along the road
    double across, width;  // m/s to the side; m
    double length = 4.8;   // m along the road
};

inline std::vector<Seen> see(const Path& path, const std::vector<Other>& others, double ownLength = 4.8) {
    std::vector<Seen> seen;
    const size_t end = std::min(path.p.size(), size_t((kBehind + kTraffic) / kStep));
    for (const Other& o : others) {
        double best = 1e9;
        size_t nearest = 0;
        for (size_t i = 0; i < end; i++) {
            const double d = std::hypot(path.p[i].x - o.at.x, path.p[i].y - o.at.y);
            if (d < best) best = d, nearest = i;
        }
        if (nearest == 0 || nearest + 1 >= end) continue;
        const Vec t = path.tangent(nearest), away = o.at - path.p[nearest];
        // One that stands across the road is wide and short.
        const Vec nose = length(o.nose) > 0 ? o.nose : t;
        const double along = std::fabs(dot(nose, t)), beside = std::fabs(dot(nose, leftOf(t)));
        const double takes = o.length * along + o.width * beside, wide = o.width * along + o.length * beside;
        seen.push_back({nearest * kStep - kBehind + dot(t, away) - (takes + ownLength) / 2, dot(leftOf(t), away), dot(o.velocity, t),
                        across(path, nearest, o.velocity), wide, takes});
    }
    return seen;
}

}  // namespace gps
