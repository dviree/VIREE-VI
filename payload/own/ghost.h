// What the others in a race show of its course (every course, a practised one too): along which way and how fast the quickest of them went, a place every 4 m. They are the
// game's own drivers, and know the road and their car exactly. Kept from one race to the next in the same kind of file as learned.h's, with numbers of its own; and the
// places where our own driver got stuck or hit something.
// learn.cpp writes it on the thread of the driving helps, the own driver reads it on its own.
#pragma once
#include <pthread.h>

#include "learned.h"

namespace ghost {
using gps::Vec;
using learned::kNot;
using learned::Spot;

// In a Spot: drove = m to the left of the game's line, left = m/s, right = where our own driver got stuck.
class Ghost : public learned::Course {
public:
    static constexpr int kOf = 8;
    Ghost() { first = learned::kCourses; }
    struct Car { uint64_t obj = 0; Vec at; double when = -9, s = -1, d = 0, v = 0; } cars[kOf];

    // One of the others, some times a second.
    void saw(uint64_t obj, Vec at, double now) {
        if (slot < 0) return;
        Car* c = nullptr;
        for (Car& is : cars) if (is.obj == obj) c = &is;
        if (!c) { c = &cars[0]; for (Car& is : cars) if (is.when < c->when) c = &is; *c = Car(), c->obj = obj; }
        const double dt = now - c->when, far = gps::length(at - c->at);
        double s = 0, d = 0;
        last = c->s;
        const bool on = beside(at, &s, &d);
        if (!on || dt < 0.02 || dt > 0.8 || far / dt > 110 || c->s < 0) return void((c->at = at, c->when = now, c->s = on ? s : -1, c->d = d, c->v = 0));
        const double v = far / dt, gone = closed ? std::remainder(s - c->s, double(spots.size())) : s - c->s;
        if (gone > 0 && gone < 23 && v > 5 && c->v > 5)
            for (int i = int(std::floor(c->s)) + 1; i <= int(std::floor(c->s + gone)); i++) {
                if (!closed && i >= int(spots.size())) break;
                const double k = (i - c->s) / gone, went = std::min(v, c->v);  // the slower of two looks: a car that is put somewhere is no quick one
                Spot& p = spots[wrap(i)];
                if (p.drove != kNot && p.left != kNot && p.left / 100. >= went) continue;
                p.drove = cm(c->d + (d - c->d) * k), p.left = cm(went), changed = true;
            }
        c->at = at, c->when = now, c->s = s, c->d = d, c->v = v;
    }
    // Our own driver got stuck here.
    bool stuck(Vec at) {
        double s = 0, d = 0;
        last = -1;
        if (slot < 0 || !beside(at, &s, &d)) return false;
        Spot& p = spots[wrap(int(std::lround(s)))];
        if (p.right == 1) return false;
        return p.right = 1, changed = true;
    }
    // How fast the quickest of them came through there; 0 = not known. `off`: m from their way to that place.
    double speed(Vec at, double* off) {
        double s = 0, d = 0, least = 1e9;
        last = -1;
        if (slot < 0 || !beside(at, &s, &d)) return 0;
        for (int k = -2; k <= 2; k++) {
            const Spot& p = spots[wrap(int(std::lround(s)) + k)];
            if (p.drove == kNot || p.left == kNot) return 0;
            least = std::min(least, p.left / 100.);
            if (!k) *off = d - p.drove / 100.;
        }
        return least;
    }
    // Where our own driver got stuck and they did not, the line goes their way for 40 m to both sides. How many places that were.
    int round(std::vector<Vec>* route) {
        constexpr int kLong = 10, kClear = 4;
        std::vector<int> bad;
        for (int i = 0; i < int(spots.size()); i++) if (spots[size_t(i)].right == 1 && spots[size_t(i)].drove != kNot) bad.push_back(i);
        if (bad.empty()) return 0;
        last = -1;
        for (Vec& p : *route) {
            double s = 0, d = 0, most = 0;
            if (!beside(p, &s, &d)) { last = -1; continue; }
            last = s;
            for (const int b : bad) {
                const double away = std::fabs(closed ? std::remainder(s - b, double(spots.size())) : s - b);
                if (away < kLong) most = std::max(most, away < kClear ? 1. : (kLong - away) / (kLong - kClear));
            }
            if (most <= 0) continue;
            double to = 0, n = 0;  // evened out, as the quickest one is not the same everywhere
            for (int k = -4; k <= 4; k++) if (const Spot& q = spots[wrap(int(std::lround(s)) + k)]; q.drove != kNot) to += q.drove / 100. * (5 - std::abs(k)), n += 5 - std::abs(k);
            if (n <= 0 || std::fabs(to / n - d) > 7) continue;
            most = most * most * (3 - 2 * most);
            p = p + side[wrap(int(std::lround(s)))] * ((to / n - d) * most);
        }
        return int(bad.size());
    }
    void forget() { Course::forget(); for (Car& c : cars) c = Car(); }
};

inline Ghost g_ghost;
inline pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
struct Held {
    Held() { pthread_mutex_lock(&g_lock); }
    ~Held() { pthread_mutex_unlock(&g_lock); }
};
}  // namespace ghost
