// What a racing driver knows beyond the next five seconds: what each bend took the last time, a crest that lifts the car, somebody to be outbraked and
// somebody who tries that himself. For the own driver in a race, and the bends for Race Assist as well.
// Metres, seconds; to the left is positive, as in pilot.h.
#pragma once
#include <cstdio>
#include <functional>
#include <string>

#include "pilot.h"

namespace racecraft {
using gps::Vec;
using pilot::Line;

struct Bend { int from = 0, apex = 0, to = 0; double turn = 0; Vec at; };  // steps of the line; turn: 1/m at its tightest, to the left

inline std::vector<Bend> bendsOf(const Line& line) {
    constexpr double kBend = 1 / 180.;
    std::vector<Bend> all;
    const int n = int(line.bends.size());
    for (int i = 0; i < n; i++) {
        const double b = line.bends[size_t(i)];
        if (std::fabs(b) < kBend) continue;
        if (!all.empty() && i - all.back().to <= 3 && all.back().turn * b > 0) {
            Bend& is = all.back();
            is.to = i;
            if (std::fabs(b) > std::fabs(is.turn)) is.turn = b, is.apex = i, is.at = line.p[size_t(i)];
        } else all.push_back({i, i, i, b, line.p[size_t(i)]});
    }
    return all;
}

// How much faster or slower than thought each bend of a course can be taken with this car. A bend is known by where its tightest place is, so it does not
// matter where the course begins. One that was gone through as planned is taken a little faster the next time; one where the car was carried wide, slower.
class Bends {
public:
    double least = 0.8, most = 1.2, up = 0.06;
    std::function<double(const Bend&)> others;  // for a bend that it doesn't know yet: how much faster than thought the others take it, 1 = not
    struct One { Vec at; double turn = 0, k = 1, bad = 9; };  // bad: so fast it was too much
    std::vector<One> known;
    std::string key;
    bool changed = false;
    char said[140] = "";  // about the last bend, for the log

    void open(const std::string& name) {
        if (name == key) return;
        close(), known.clear(), in_ = false, key = name;
        char text[640] = "";
        if (key.empty() || !own_get(key.c_str(), text, sizeof text)) return;
        int x = 0, y = 0, k = 0, used = 0;
        for (const char* p = text; known.size() < kMost && sscanf(p, "%d,%d,%d%n", &x, &y, &k, &used) == 3; p += used)
            if (k && std::abs(k) >= 50 && std::abs(k) <= 150) known.push_back({{double(x), double(y)}, k < 0 ? -1. : 1., std::clamp(std::abs(k) / 100., least, most), 9});
    }
    void close() {
        if (!changed || key.empty()) return;
        std::string text;
        for (const One& o : known) {
            if (std::fabs(o.k - 1) < 0.005) continue;
            char one[48];
            snprintf(one, sizeof one, "%s%d,%d,%d", text.empty() ? "" : " ", int(std::lround(o.at.x)), int(std::lround(o.at.y)), int(std::lround(o.k * 100)) * (o.turn < 0 ? -1 : 1));
            if (text.size() + strlen(one) > 560) break;
            text += one;
        }
        own_set(key.c_str(), text.c_str()), changed = false;
    }

    // Into the line: how fast each step of it is taken against what was thought.
    void into(Line* line) {
        line->gain.assign(line->p.size(), 1.);
        for (const Bend& b : bendsOf(*line)) {
            const One* o = in_ && b.from <= 1 && b.turn * now_.turn > 0 ? &now_ : find(b.at, b.turn);
            const double k = o ? o->k : others ? std::clamp(others(b), 1., most) : 1;
            if (!o && k <= 1) continue;
            for (int i = std::max(b.from - 2, 0); i <= std::min(b.to + 2, int(line->gain.size()) - 1); i++) line->gain[size_t(i)] = k;
        }
    }

    struct Look {
        double v = 0, turns = 0, d = 0, slides = 0, grip = 9, dt = 0.1;  // d: m to the left of where it was to be; grip: m/s2 that bends are planned with;
                                                              // turns: how fast its way turns, rad/s, 0 = not known
        double room = 9;                                      // m between the car and the edge of the road on the outside; asked for with outside()
        bool wall = false;                                    // it hit something just now, and that was nobody else
        bool spoilt = false;                                  // hit, kept up by somebody, somebody else at the pedals: says nothing about the bend
    };
    double outside() const { return in_ ? now_.turn > 0 ? -1 : 1 : 0; }  // the side it would be carried to: 1 for the left

    // A bend that was cut is wider than its line says: there only what the car really held counts.
    // Some times a second, with the line as it is now. True when it has judged a bend: see `said`.
    bool look(const Line& line, const Look& l) {
        if (line.bends.size() < 8) return in_ = false;
        if (!in_) {
            for (const Bend& b : bendsOf(line)) {
                if (b.from > 1) break;
                if (b.from == 0 && b.apex == 0) continue;  // half through it already
                const One* o = find(b.at, b.turn);
                in_ = true, now_ = o ? *o : One{b.at, b.turn, others ? std::clamp(others(b), 1., most) : 1, 9}, most_ = 0, left_ = (b.to + 1) * Line::kStep + 12, used_ = held_ = wide_ = cut_ = slid_ = 0, room_ = 9, spoilt_ = wall_ = false, v_ = 1e9;
                break;
            }
            if (!in_) return false;
        }
        const double pace = line.pace.empty() ? 1 : line.pace[0], may = l.grip * now_.k * now_.k * pace * pace;
        used_ = std::max(used_, l.v * l.v * std::fabs(line.bend(0)) / std::max(may, 0.1));
        held_ += (l.v * std::fabs(l.turns) / std::max(may, 0.1) - held_) * std::min(l.dt / 0.2, 1.), most_ = std::max(most_, held_);
        wide_ = std::max(wide_, l.d * outside()), cut_ = std::max(cut_, -l.d * outside()), room_ = std::min(room_, l.room), slid_ = std::max(slid_, std::fabs(l.slides)), spoilt_ |= l.spoilt, wall_ |= l.wall, v_ = std::min(v_, l.v);
        left_ -= l.v * l.dt;
        if (left_ > 0) return false;
        in_ = false;
        if (spoilt_ && !wall_) return false;
        const double was = now_.k;
        if (wall_) now_.bad = std::min(now_.bad, was), now_.k = std::max(was - 0.08, least);
        else if (wide_ > 1 && (room_ < 0 || wide_ > 3 || slid_ > 0.25)) now_.bad = std::min(now_.bad, was), now_.k = std::max(was - std::clamp(0.02 * wide_, 0.03, 0.08), least);
        else if ((cut_ < 2 ? used_ > 0.8 : most_ > 0.85) && wide_ < 0.9 && slid_ < 0.12) now_.k = std::min({was + (now_.bad < 9 ? up / 3 : up), most, now_.bad - 0.02});
        if (std::fabs(now_.k - was) < 0.004) return false;
        if (One* o = find(now_.at, now_.turn)) *o = now_;
        else if (known.size() < kMost) known.push_back(now_);
        else return false;
        snprintf(said, sizeof said, "the bend at %.0f, %.0f: %.0f km/h, %.1f m wide of its line%s, now %.0f%%", now_.at.x, now_.at.y, v_ * 3.6, wide_, wall_ ? ", into the wall" : "", now_.k * 100);
        return changed = true;
    }
    void leave() { in_ = false; }

private:
    static constexpr size_t kMost = 40;
    bool in_ = false, spoilt_ = false, wall_ = false;
    One now_;
    double left_ = 0, used_ = 0, held_ = 0, most_ = 0, wide_ = 0, cut_ = 0, slid_ = 0, room_ = 9, v_ = 0;
    One* find(Vec at, double turn) {
        One* best = nullptr;
        double least = 18;
        for (One& o : known) if (const double l = gps::length(o.at - at); l < least && o.turn * turn > 0) least = l, best = &o;
        return best;
    }
};

// Over a crest the wheels carry less, and hold less for it: how much the road falls away under each step of the line, 1/m. On a straight it does not matter.
inline void crestsOf(const std::vector<Vec>& route, const std::vector<double>& z, Line* line) {
    line->crest.clear();
    if (z.size() != route.size() || route.size() < 3 || line->p.empty()) return;
    gps::Place at;
    if (!gps::place(route, line->p[0], line->ways[0], &at)) return;
    constexpr int kOver = 8;  // steps to each side: 24 m
    const int n = int(line->p.size());
    std::vector<double> h(size_t(n + 2 * kOver));
    double s = 0;
    size_t i = 0;
    for (int k = -kOver; k < n + kOver; k++) {
        const double wants = std::max(at.along + k * Line::kStep, 0.);
        double l = gps::length(route[i + 1] - route[i]);
        while (i + 2 < route.size() && s + l < wants) s += l, i++, l = gps::length(route[i + 1] - route[i]);
        h[size_t(k + kOver)] = z[i] + (z[i + 1] - z[i]) * std::clamp((wants - s) / std::max(l, 0.01), 0., 1.);
    }
    line->crest.assign(size_t(n), 0);
    for (int k = 0; k < n; k++) {
        const double over = kOver * Line::kStep, falls = (2 * h[size_t(k + kOver)] - h[size_t(k)] - h[size_t(k + 2 * kOver)]) / (over * over);
        double turns = 0;  // here and where it would come down
        for (int j = k; j < std::min(k + 12, n); j++) turns = std::max(turns, std::fabs(line->bends[size_t(j)]));
        line->crest[size_t(k)] = std::clamp(falls - 0.0006, 0., 1 / 60.) * std::min(turns / 0.008, 1.);
    }
}

// The fight for a bend. Somebody just ahead who can be reached before it is outbraked: a little harder on the brakes than the plan would have it, and off
// the racing line for that. Somebody who comes up from behind finds the inside taken.
struct Duel {
    double push = 1;       // times the brakes that are planned with
    double lean = 0;       // m to the left of the line that it would rather drive, up to where the bend begins
    bool attacks = false;
    const char* news = nullptr;

    void look(double now, const Line& line, const std::vector<pilot::Other>& others, const pilot::Me& me, double grip) {
        news = nullptr;
        const bool was = attacks || lean != 0;
        const Bend* next = nullptr;
        const std::vector<Bend> all = bendsOf(line);
        for (const Bend& b : all) {
            const double v = std::sqrt(grip / std::fabs(b.turn));
            if (b.from == 0 || v > me.v - 1) continue;
            next = &b;
            break;
        }
        const double way = next ? next->from * Line::kStep : 1e9, in = way / std::max(me.v, 1.);
        if (was && (now - since_ > 8 || !next || gps::length(next->at - at_) > 25 || (lean != 0 && in < 0.5))) return quit(now);
        const pilot::Other *front = nullptr, *back = nullptr;
        for (const pilot::Other& o : others) {
            if (o.vs < 5 || std::fabs(o.d) > 12) continue;
            const double gap = std::fabs(o.s) - (o.length + me.length) / 2;
            if (o.s > 0 && gap < (was ? 1.2 : 0.75) * me.v && (was || me.v > o.vs) && (!front || o.s < front->s)) front = &o;
            const double closes = o.vs - me.v;
            if (o.s < 0 && (gap < 20 ? closes > -3 : closes > 0 && gap / closes < (was ? 7 : 5)) && (!back || o.s > back->s)) back = &o;
        }
        if (was) {
            if (attacks ? !front && in > 1 : !back) quit(now);
            return;
        }
        if (!next || in < 1.5 || in > 6 || now < rest_) return;
        const double inside = next->turn > 0 ? 1 : -1;
        if (front) attacks = true, push = 1.08, news = "goes for the one ahead at the next bend";
        else if (back && (back->d - me.d) * inside < (back->width + me.width) / 2) lean = 1.8 * inside, news = "keeps the inside from the one behind";
        else return;
        since_ = now, at_ = next->at;
    }
    void quit(double now) { push = 1, lean = 0, attacks = false, rest_ = now + 3; }

private:
    double since_ = -99, rest_ = 0;
    Vec at_;
};

// The car is about to be carried off the road: where it is in most of a second as it goes and turns now, against where it was to be then. First the gas goes,
// then the brakes come, over half a second, and it is given back the same way.
struct Guard {
    double lift = 0;
    void look(bool wide, double dt) { lift = std::clamp(lift + (wide ? 4 : -4) * dt, 0., 1.35); }
    void onto(pilot::Pedals* p) const {
        if (lift <= 0) return;
        p->gas *= std::max(1 - lift, 0.), p->brake = std::max(p->brake, lift - 1);
    }
};
}  // namespace racecraft
