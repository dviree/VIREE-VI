// The road that the car is on, where the GPS line goes another way: on an exit ramp, or past a turn that it missed. It is found a step at a time, from the car
// ahead, by looking where there is pavement. A driver who has missed his exit drives on as well, until the GPS has a new way for him.
#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "gps_line.h"

namespace side_road {

using gps::Vec;

// What it asks the game.
struct Eyes {
    std::function<bool(Vec, double, double*)> ground;       // the height of the ground at a place, near a height; false for a drop, for water and where it isn't loaded
    std::function<bool(Vec, double)> paved;                 // whether that is road
    std::function<bool(Vec, double, Vec, double)> blocked;  // whether something solid stands between two places
};

constexpr double kStep = 6, kSees = 170, kHalf = 9;  // m from one point to the next, m ahead, and m to each side

class Road {
public:
    std::vector<Vec> p;
    bool ends = false;   // it doesn't go on behind the last point

    void forget() { p.clear(), z_.clear(), ends = false; }

    // From a car that goes `way`. `toward`: where it is to get to in the end, for where a road ends at another one.
    void begin(Vec car, Vec way, double z, Vec toward) {
        forget(), toward_ = toward, dir_ = way * (1 / std::max(gps::length(way), 1e-6));
        p.push_back(car - dir_ * kStep), p.push_back(car), z_ = {z, z};
    }

    // m of it ahead of the car.
    double ahead(Vec car) const {
        double all = 0;
        for (size_t i = nearest(car); i + 1 < p.size(); i++) all += gps::length(p[i + 1] - p[i]);
        return all;
    }

    // Goes on with it for so many steps at most, and forgets what is far behind the car.
    void look(const Eyes& eyes, Vec car, int steps) {
        if (p.size() < 2) return;
        const size_t here = nearest(car);
        if (here > 12) p.erase(p.begin(), p.begin() + long(here - 12)), z_.erase(z_.begin(), z_.begin() + long(here - 12));
        while (steps-- > 0 && !ends && ahead(car) < kSees) ends = !step(eyes);
    }

private:
    std::vector<double> z_;
    Vec dir_, toward_;

    size_t nearest(Vec car) const {
        size_t best = 0;
        for (size_t i = 0; i < p.size(); i++) if (gps::length(p[i] - car) < gps::length(p[best] - car)) best = i;
        return best;
    }

    static Vec turned(Vec v, double by) { return {v.x * std::cos(by) - v.y * std::sin(by), v.x * std::sin(by) + v.y * std::cos(by)}; }

    // Straight on if there is road, else with as little of a turn as it takes, and rather to the side where it is to get to.
    bool step(const Eyes& eyes, bool forks = true) {
        const double side = gps::dot(gps::leftOf(dir_), toward_ - p.back()) >= 0 ? 1 : -1;
        for (const double by : {0., 0.2, 0.45, 0.8, 1.2, 1.55})
            for (const double to : {side, -side}) {
                if (by == 0 && to != side) continue;
                const Vec way = turned(dir_, by * to);
                std::vector<double> begins = pavement(eyes, way);
                if (begins.size() > 1 && forks && by == 0) {
                    // The road divides right here. Which of the two goes on, and nearly straight on?
                    double best = -1e9;
                    for (const double d : std::vector<double>(begins)) {
                        Road other = *this;
                        int many = other.go(eyes, way, by, d) ? 1 : 0;
                        while (many && many < 8 && other.step(eyes, false)) many++;
                        const double off = std::fabs(gps::dot(gps::leftOf(dir_), other.p.back() - p.back())), score = 10 * many - off;
                        if (score > best) best = score, begins = {d};
                    }
                }
                for (const double d : begins) if (go(eyes, way, by, d)) return true;
            }
        return false;
    }

    bool go(const Eyes& eyes, Vec way, double by, double begin) {
        Vec next;
        double z = 0;
        if (!across(eyes, way, by, begin, &next, &z)) return false;
        const Vec gone = next - p.back();
        dir_ = by > 0.5 ? gone * (1 / gps::length(gone)) : (dir_ + gone * (1 / gps::length(gone))) * 0.5;
        dir_ = dir_ * (1 / gps::length(dir_));
        p.push_back(next), z_.push_back(z);
        return true;
    }

    // Where there is pavement one step that way: right there, or else what is nearest on each side.
    std::vector<double> pavement(const Eyes& eyes, Vec way) const {
        const Vec mid = p.back() + way * kStep, left = gps::leftOf(way);
        double z = 0;
        if (!eyes.ground(mid, z_.back(), &z)) return {};
        if (eyes.paved(mid, z)) return {0};
        std::vector<double> all;
        for (const double side : {1., -1.})
            for (double d = 0.75; d < 3.9; d += 0.75) if (eyes.paved(mid + left * (side * d), z)) { all.push_back(side * d); break; }
        if (all.size() > 1 && std::fabs(all[1]) < std::fabs(all[0])) std::swap(all[0], all[1]);
        return all;
    }

    // One step that way: the middle of a narrow road, or a wide one as far to the side as the car is, but not on its edge.
    bool across(const Eyes& eyes, Vec way, double turn, double begin, Vec* out, double* z) const {
        const Vec from = p.back(), mid = from + way * kStep, left = gps::leftOf(way);
        if (!eyes.ground(mid, z_.back(), z)) return false;
        const auto road = [&](double d) { return eyes.paved(mid + left * d, *z); };
        double most = begin, least = begin;
        while (most < kHalf && road(most + 1)) most += 1;
        while (least > -kHalf && road(least - 1)) least -= 1;
        const double wide = most - least + 1;
        if (wide < 2.5) return false;
        double d = wide <= 7.5 ? (most + least) / 2 : std::clamp(0., least + 1.5, most - 1.5);  // 0 is where it goes straight on
        const double shift = turn > 0.5 ? 6 : 1.8;  // m aside in one step
        d = std::clamp(d, -shift, shift);
        const Vec to = mid + left * d;
        double there = *z;
        if (!eyes.ground(to, *z, &there) || eyes.blocked(from, z_.back(), to, there)) {
            // Around it, on either side.
            bool free = false;
            for (const double aside : {2.5, -2.5, 4.5, -4.5}) {
                const double e = d + aside;
                if (e < least - 0.5 || e > most + 0.5 || !eyes.ground(mid + left * e, *z, &there) || eyes.blocked(from, z_.back(), mid + left * e, there)) continue;
                d = e, free = true;
                break;
            }
            if (!free) return false;
        }
        *out = mid + left * d, *z = there;
        return true;
    }
};

}  // namespace side_road
