// How fast each wheel really turns, against how fast the car goes: one that spins gets less gas, one that locks less brakes, in the same frame. AutoDrive V only.
//
// The game's wheel is known in part: its tyre's radius is at +1290 (the function that makes the wheels, 0x040ab540 of the newer update). Where it keeps how fast it
// turns is not, so that is looked for while the car drives: the number that, times the radius, is the car's speed on every wheel whenever it just rolls.
// A copy of the speed itself does that too; the wheel's own is the one that goes off when there is much gas or much brakes.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../own.h"

namespace wheels {
constexpr int kMost = 8, kSize = 0x13e0, kFrom = 0x20, kRadius = 0x1290, kN = (kSize - kFrom) / 4;

struct Now {
    double v = 0, turns = 0, gas = 0, brake = 0;  // m/s ahead, rad/s, as told
    bool rolls = false;                           // on its wheels, on the road, hit nothing, not sideways
};

// Just rolling. In a race there is next to no time without gas: above 90 km/h a tyre doesn't slip by it to speak of.
inline bool calm(const Now& is) { return is.brake < 0.02 && (is.gas < 0.6 || is.v > 25) && std::fabs(is.turns) < 0.05; }

class Wheels {
public:
    double gas = 1, brake = 1;      // what is left of them
    double spins = 0, locks = 0;    // how much faster or slower than the road the worst wheel turns
    int cuts = 0, eases = 0;        // frames, for the log
    double worstSpin = 0, worstLock = 0;
    bool sure() const { return at_ && checked_ > 40; }
    int place() const { return at_; }

    void newCar() { many_ = 0, asked_ = -9, gas = brake = 1, spins = locks = 0; }

    void look(const uint64_t car[2], const Now& is, double now, double dt) {
        if (!read_) load();
        if (now - asked_ > 1 || now < asked_) find(car, now);
        spins = locks = 0;
        if (many_ && at_) turn(is);
        else if (many_ && tries_ < 3) search(is, now);
        const double g = 1 - std::clamp((spins - 0.10) / 0.25, 0., 0.8), b = 1 - std::clamp((locks - 0.14) / 0.35, 0., 0.6);
        gas = g < gas ? std::max(g, gas - 12 * dt) : std::min(g, gas + 3 * dt);
        brake = b < brake ? std::max(b, brake - 12 * dt) : std::min(b, brake + 3 * dt);
        cuts += gas < 0.97 && is.gas > 0.1, eases += brake < 0.97 && is.brake > 0.1;
        worstSpin = std::max(worstSpin, spins), worstLock = std::max(worstLock, locks);
    }

private:
    uint64_t p_[kMost] = {};
    double r_[kMost] = {};
    int many_ = 0, at_ = 0, checked_ = 0, wrong_ = 0, tries_ = 0;
    double scale_ = 1, asked_ = -9, looked_ = -9;
    bool read_ = false;
    // the search
    struct Seen { double sum = 0, squares = 0, off = 0, all = 0, allSquares = 0; int fits = 0, bad = 0; };  // all: whatever its scale, to say in the log what comes nearest
    std::vector<Seen> seen_;
    std::vector<uint8_t> raw_;
    int calm_ = 0, hard_ = 0;
    double least_ = 1e9, most_ = 0;

    void load() {
        char t[40];
        unsigned at = 0;
        double k = 0;
        read_ = true;
        if (own_get("wheel_turns", t, sizeof t) && sscanf(t, "%x %lf", &at, &k) == 2 && at >= unsigned(kFrom) && at < unsigned(kSize) && !(at & 3) && k > 0.8 && k < 1.2) at_ = int(at), scale_ = k;
    }
    void find(const uint64_t car[2], double now) {
        uint64_t p[kMost];
        const int n = own_wheels(car, p, kMost);
        int k = 0;
        asked_ = now;
        for (int i = 0; i < n && i < kMost; i++) {
            float r = 0;
            if (own_peek(p[i] + kRadius, &r, 4) || !(r > 0.12f && r < 1.3f)) continue;
            p_[k] = p[i], r_[k++] = r;
        }
        many_ = k >= 3 ? k : 0;  // two wheels lean
    }
    // It turns a little slower inside a bend and faster outside; which wheel is where isn't known, so a bend allows for both.
    static double bend(const Now& is) { return std::fabs(is.turns) * 1.0 / std::max(is.v, 4.); }

    void turn(const Now& is) {
        double most = -1, least = 9;
        for (int i = 0; i < many_; i++) {
            float w = 0;
            if (own_peek(p_[i] + uint64_t(at_), &w, 4) || !std::isfinite(w) || std::fabs(w) > 2000) return void(wrong());
            const double s = (std::fabs(double(w)) * r_[i] / scale_ - std::fabs(is.v)) / std::max(std::fabs(is.v), 4.);
            most = std::max(most, s), least = std::min(least, s);
        }
        if (is.rolls && is.v > 8 && calm(is)) {  // here it must be right
            if (most > 0.2 || least < -0.2) return void(wrong());
            checked_ = std::min(checked_ + 1, 100), wrong_ = std::max(wrong_ - 1, 0);
        }
        if (!sure() || is.v < 1.5) return;  // at a stand there is nothing to hold it against; backwards neither
        spins = std::max(most - bend(is), 0.), locks = std::max(-least - bend(is), 0.);
    }
    void wrong() {
        if (++wrong_ < 60) return;
        own_log("INFO", "wheels: +%x doesn't say how fast they turn any more: looked for again", at_);
        at_ = checked_ = wrong_ = 0, tries_++, seen_.clear(), own_set("wheel_turns", "0");
    }

    // What goes with the speed most evenly, whatever its scale: for the next look at it.
    void nearest(double many) const {
        char all[240] = "";
        size_t n = 0;
        double last = -1;
        for (int i = 0; i < 6; i++) {
            double least = 1e9;
            int at = -1;
            for (int k = 0; k < kN; k++) {
                const Seen& s = seen_[size_t(k)];
                const double mean = s.all / many, uneven = std::sqrt(std::max(s.allSquares / many - mean * mean, 0.)) / std::max(mean, 1e-9);
                if (s.bad < 1000 && mean > 1e-3 && uneven > last && uneven < least) least = uneven, at = k;
            }
            if (at < 0 || n + 40 > sizeof all) break;
            n += size_t(snprintf(all + n, sizeof all - n, " +%x (x%.3f, uneven %.3f)", kFrom + 4 * at, seen_[size_t(at)].all / many, least)), last = least;
        }
        own_log("INFO", "wheels: %d of them, tyres of %.2f m; nearest:%s", many_, r_[0], all);
    }

    void search(const Now& is, double now) {
        const bool calm = wheels::calm(is), hard = !calm && (is.gas > 0.85 || is.brake > 0.35);
        if (!is.rolls || is.v < 8 || std::fabs(is.turns) > 0.1 || !(calm || hard) || now - looked_ < 0.12 || (hard && hard_ >= 400)) return;
        looked_ = now;
        if (seen_.empty()) seen_.assign(size_t(kN), Seen()), calm_ = hard_ = 0, least_ = 1e9, most_ = 0;
        raw_.resize(size_t(kSize) * size_t(many_));
        for (int i = 0; i < many_; i++)
            for (int o = 0; o < kSize; o += 2048)
                if (own_peek(p_[i] + uint64_t(o), &raw_[size_t(i * kSize + o)], std::min(2048, kSize - o))) return;
        for (int k = 0; k < kN; k++) {
            Seen& s = seen_[size_t(k)];
            for (int i = 0; i < many_; i++) {
                float w;
                memcpy(&w, &raw_[size_t(i * kSize + kFrom + 4 * k)], 4);
                const double is1 = std::fabs(double(w)) * r_[i] / is.v;
                if (!std::isfinite(is1) || is1 > 1e4) { s.bad += 1000; continue; }
                if (calm) s.all += is1, s.allSquares += is1 * is1;
                if (calm && (is1 < 0.7 || is1 > 1.3)) s.bad++;  // now and then one is in the air, or read a moment too late
                else if (calm) s.sum += is1, s.squares += is1 * is1, s.fits++;
                else s.off = std::max(s.off, std::fabs(is1 - 1));
            }
        }
        if (calm) calm_++, least_ = std::min(least_, is.v), most_ = std::max(most_, is.v);
        else hard_++;
        if (calm_ < 25 || hard_ < 10 || most_ < 1.4 * least_) return;
        int best = -1, few = 0;
        char all[200] = "";
        size_t n = 0;
        const double many = double(calm_) * many_;
        for (int k = 0; k < kN; k++) {
            Seen& s = seen_[size_t(k)];
            const double fits = std::max(s.fits, 1), mean = s.sum / fits;
            if (s.bad > 0.05 * many || mean < 0.85 || mean > 1.15 || std::sqrt(std::max(s.squares / fits - mean * mean, 0.)) > 0.05) continue;
            if (few++ < 8 && n + 24 < sizeof all) n += size_t(snprintf(all + n, sizeof all - n, " +%x (%.3f, off by %.2f)", kFrom + 4 * k, mean, s.off));
            if (best < 0 || s.off > 1.1 * seen_[size_t(best)].off) best = k;
        }
        if (best < 0 || seen_[size_t(best)].off < 0.02) {  // none, or only copies of the speed
            if (best < 0 || hard_ >= 400 || calm_ >= 2000) own_log("INFO", "wheels: how fast they turn is not found (%d places fit)%s", few, all), nearest(many), tries_++, seen_.clear();
            return;
        }
        at_ = kFrom + 4 * best, scale_ = seen_[size_t(best)].sum / seen_[size_t(best)].fits, checked_ = wrong_ = 0, seen_.clear();
        char t[40];
        snprintf(t, sizeof t, "%x %.3f", unsigned(at_), scale_), own_set("wheel_turns", t);
        own_log("OK", "wheels: %d of them, tyres of %.2f m; how fast they turn is at +%x, of %d places that fit:%s", many_, r_[0], at_, few, all);
    }
};
}  // namespace wheels
