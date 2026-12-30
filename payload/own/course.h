// The practised racing line of a course (race_lines.h) in place of the game's own line, where that course is the one that is raced: for the own driver and
// for the nitrous (nitro.cpp).
#pragma once
#include <vector>

#include "gps_line.h"
#include "race_lines.h"

namespace course {
using gps::Vec;

inline std::vector<Vec> courseLine(const race_lines::Track& c, std::vector<double>* z, std::vector<double>* pace) {
    std::vector<Vec> all;
    int32_t x = c.x, y = c.y;
    for (int i = c.from; i < c.from + c.many; i++) {
        const race_lines::Point& p = race_lines::kPoints[i];
        x += p.dx, y += p.dy, all.push_back({x / 100., y / 100.});
        if (z) z->push_back(p.z / 10.), pace->push_back(p.pace / 160.);
    }
    if (c.closed) {
        all.push_back(all[0]);
        if (z) z->push_back((*z)[0]), pace->push_back((*pace)[0]);
    }
    return all;
}
// How far the road goes to both sides of that line, m
struct Room { Vec at, way; double left, right; };
inline std::vector<Room> roomsOf(const race_lines::Track& c) {
    const std::vector<Vec> line = courseLine(c, nullptr, nullptr);
    std::vector<Room> all;
    for (size_t i = 0; i < size_t(c.many); i++) {
        const race_lines::Point& p = race_lines::kPoints[size_t(c.from) + i];
        const Vec way = i + 1 < line.size() ? line[i + 1] - line[i] : line[i] - line[i - 1];
        all.push_back({line[i], way * (1 / std::fmax(gps::length(way), 0.01)), p.left / 10., p.right / 10.});
    }
    return all;
}
// At a place that is driven past in the direction `way`; null: it isn't on it
inline const Room* roomAt(const std::vector<Room>& all, Vec at, Vec way) {
    const Room* best = nullptr;
    double least = 12;
    for (const Room& r : all) {
        const Vec to = at - r.at;
        const double l = std::fabs(to.x) + std::fabs(to.y);
        if (l < least && gps::dot(way, r.way) > 0.5) least = l, best = &r;
    }
    return best;
}
// How far the points of one way are from another that goes the same way, on average; 1e9 where one of them isn't on it. Every so many metres is enough.
inline double apart(const std::vector<Vec>& a, const std::vector<Vec>& b) {
    double sum = 0, next = 0, s = 0;
    int n = 0, off = 0;
    for (size_t i = 0; i + 1 < a.size(); i++) {
        const Vec way = a[i + 1] - a[i];
        const double l = gps::length(way);
        if (s >= next && l > 0.01) {
            gps::Place at;
            const bool on = gps::place(b, a[i], way * (1 / l), &at) && !at.wrongWay && std::fabs(at.side) < 14;
            if (on) sum += std::fabs(at.side); else off++;
            n++, next = s + 40;
        }
        s += l;
    }
    return n < 5 || off > n / 20 ? 1e9 : sum / n;
}
// Puts it in the place of `route`. -1: none is known for it. `off`: m between the two on average
inline int practised(std::vector<Vec>* route, std::vector<double>* routeZ, std::vector<double>* routePace, double* off) {
    const std::vector<Vec> was = *route;
    const std::vector<double> wasZ = *routeZ;
    const double metres = gps::lengthOf(was);
    const bool round = gps::length(was.front() - was.back()) < 40;
    int best = -1, k = 0;
    double least = 7;
    for (const race_lines::Track& c : race_lines::kTracks) {
        const int now = k++;
        if (round ? gps::length(Vec{c.x / 100., c.y / 100.} - was[0]) > metres : gps::length(Vec{c.x / 100., c.y / 100.} - was[0]) > 120) continue;
        const std::vector<Vec> line = courseLine(c, nullptr, nullptr);
        if (round != (gps::length(line.front() - line.back()) < 40)) continue;  // one that ends beside its start isn't a round one yet: Freeway Run
        if (std::fabs(gps::lengthOf(line) - metres) > 0.08 * metres) continue;
        const double is = std::fmax(apart(line, was), apart(was, line));
        if (is < least) least = is, best = now;
    }
    if (best < 0) return -1;
    std::vector<double> z, pace;
    std::vector<Vec> line = courseLine(race_lines::kTracks[best], &z, &pace);
    if (!race_lines::kTracks[best].closed) {  // the grid may stand before it, and the finish behind it
        const Vec in = line[1] - line[0], out = line.back() - line[line.size() - 2];
        size_t a = 0, b = was.size();
        while (a < was.size() && gps::dot(was[a] - line.front(), in) < -5 * gps::length(in) && gps::length(was[a] - line.front()) < 150) a++;
        while (b > a && gps::dot(was[b - 1] - line.back(), out) > 5 * gps::length(out) && gps::length(was[b - 1] - line.back()) < 150) b--;
        line.insert(line.begin(), was.begin(), was.begin() + long(a)), z.insert(z.begin(), wasZ.begin(), wasZ.begin() + long(a)), pace.insert(pace.begin(), a, 0.9);
        line.insert(line.end(), was.begin() + long(b), was.end()), z.insert(z.end(), wasZ.begin() + long(b), wasZ.end()), pace.insert(pace.end(), was.size() - b, 0.9);
    }
    *route = line, *routeZ = z, *routePace = pace, *off = least;
    return best;
}
}  // namespace course
