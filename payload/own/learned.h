// Courses that nobody practised for it (course.h has those that somebody did): where cars were driven on them, and how far the road goes to both sides there, as
// the own driver sees it. Kept from one race to the next; once nearly all of a course is known, its own racing line comes from that.
//
// Everything is told beside the game's own line of the course, a place every 4 m: m to the left of it.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "../own.h"
#include "course.h"

namespace learned {
using gps::Vec;

constexpr double kStep = 4, kBeside = 16;
constexpr int kCourses = 32, kMost = 6000, kNot = -32768;

struct Head { uint32_t magic, stamp, many, closed; };
struct Spot { int32_t x, y; int16_t z, drove, left, right; };  // cm; z dm. drove, left, right: kNot = not known
constexpr uint32_t kMagic = 0x31435656;

class Course {
public:
    int slot = -1, first = 0;  // first: the number of its first file
    bool changed = false;
    double metres() const { return double(spots.size()) * kStep; }
    double known() const {  // the share of it that was driven
        size_t n = 0;
        for (const Spot& s : spots) n += s.drove != kNot;
        return spots.empty() ? 0 : double(n) / double(spots.size());
    }
    double seen() const {
        size_t n = 0;
        for (const Spot& s : spots) n += s.left != kNot;
        return spots.empty() ? 0 : double(n) / double(spots.size());
    }
    bool ready() const { return known() > 0.92; }

    // The game's line of the course, once round. The one that is open already may get shorter as it is driven: that is still the same.
    void open(const std::vector<Vec>& route, const std::vector<double>& z) {
        if (route.size() < 3 || z.size() != route.size()) return;
        const double is = gps::lengthOf(route);
        if (!spots.empty() && is < 1.02 * metres() + 20 && course::apart(route, base) < 4) return;
        save(), forget();
        if (is < 500) return;
        const bool round = gps::length(route.front() - route.back()) < 40;
        std::vector<uint8_t> raw(sizeof(Head) + kMost * sizeof(Spot));
        int empty = -1, oldest = 0;
        uint32_t least = ~0u;
        for (int i = 0; i < kCourses; i++) {
            Head h;
            const int n = own_course(first + i, raw.data(), int(raw.size()), 0);
            if (!good(raw, n, &h)) { if (empty < 0) empty = i; continue; }
            stamp = std::max(stamp, h.stamp);
            if (h.stamp < least) least = h.stamp, oldest = i;
            if (slot >= 0 || bool(h.closed) != round || std::fabs(h.many * kStep - is) > 0.05 * is) continue;
            spots.resize(h.many), memcpy(spots.data(), raw.data() + sizeof h, h.many * sizeof(Spot)), closed = round, bases();
            if (std::fmax(course::apart(base, route), course::apart(route, base)) < 3) slot = i;
            else spots.clear(), base.clear(), side.clear();
        }
        if (slot >= 0) return;
        slot = empty >= 0 ? empty : oldest, closed = round;
        lay(route, z);
    }
    void forget() { slot = -1, changed = false, theirLast_ = -1, spots.clear(), base.clear(), side.clear(), last = -1; }
    void save() {
        if (slot < 0 || !changed || known() < 0.1) return;
        std::vector<uint8_t> raw(sizeof(Head) + spots.size() * sizeof(Spot));
        const Head h{kMagic, ++stamp, uint32_t(spots.size()), closed};
        memcpy(raw.data(), &h, sizeof h), memcpy(raw.data() + sizeof h, spots.data(), spots.size() * sizeof(Spot));
        changed = own_course(first + slot, raw.data(), int(raw.size()), 1) < 0;
    }

    // A car is driven here, some times a second. `edges`: m from it to the left and to the right edge of the road (the right one below 0), where that is seen.
    void drove(Vec at, double v, const double* edges = nullptr) {
        double s = 0, d = 0;
        if (slot < 0 || v < 5 || !beside(at, &s, &d)) return void(last = -1);
        const double gone = last < 0 ? 0 : closed ? std::remainder(s - last, double(spots.size())) : s - last;
        if (gone < 0 && gone > -3) return;  // it goes the course's way
        if (last >= 0 && gone > 0 && gone < 18)
            for (int i = int(std::floor(last)) + 1; i <= int(std::floor(last + gone)); i++) put(i, lastD + (d - lastD) * (i - last) / gone);
        last = s, lastD = d;
        if (!edges || edges[0] < 0.5 || edges[1] > -0.5) return;
        Spot& p = spots[wrap(int(std::lround(s)))];
        // Something that only stands there today makes the road narrower at once; wider it gets by and by.
        const double l = std::min(d + edges[0], 15.5), r = std::max(d + edges[1], -15.5);
        const double wasL = p.left / 100., wasR = p.right / 100.;
        p.left = cm(p.left == kNot || l < wasL ? l : wasL + 0.3 * (l - wasL)), p.right = cm(p.right == kNot || r > wasR ? r : wasR + 0.3 * (r - wasR));
        changed = true;
    }
    void lost() { last = -1; }  // it is somewhere else all at once

    // Its racing line: the way through what is known of the road that bends least.
    bool line(std::vector<Vec>* route, std::vector<double>* z, std::vector<double>* pace) const {
        const int n = int(spots.size());
        if (!ready() || n < 40) return false;
        // Where one car's way ends and another's begins it doesn't jump from the one to the other.
        std::vector<Spot> spots = this->spots;
        for (int i = closed ? 0 : 7; i < (closed ? n : n - 8); i++) {
            const Spot &p = this->spots[wrap(i)], &q = this->spots[wrap(i + 1)];
            if (p.drove == kNot || q.drove == kNot || std::abs(q.drove - p.drove) < 100) continue;
            const Spot &a = this->spots[wrap(i - 6)], &b = this->spots[wrap(i + 7)];
            if (a.drove == kNot || b.drove == kNot) continue;
            for (int k = 1; k < 13; k++) spots[wrap(i - 6 + k)].drove = int16_t(a.drove + (b.drove - a.drove) * k / 13);
        }
        std::vector<double> lo(spots.size()), hi(lo), at(lo);
        for (int i = 0; i < n; i++) {
            const Spot& s = spots[size_t(i)];
            double a = 0, b = 0, by = 0;
            if (s.drove != kNot) {
                by = s.drove / 100., a = by - 0.3, b = by + 0.3;
                // No further from where a car really went than 4.5 m.
                double left = 0, right = 0;
                if (edgesAt(i, &left, &right) && left - right > 4.2) a = std::max(right + kFree, by - 4.5), b = std::min(left - kFree, by + 4.5);
                if (a > b) a = b = (a + b) / 2;
            } else if (int j = near(i, -1), k = near(i, 1); j >= 0 && k >= 0) {  // between two places where it was driven
                const double from = j, to = k < j ? k + n : k, x = i < j ? i + n : i;
                by = (spots[size_t(j)].drove + (spots[size_t(k)].drove - spots[size_t(j)].drove) * (to > from ? (x - from) / (to - from) : 0)) / 100., a = b = by;
            }
            lo[size_t(i)] = a, hi[size_t(i)] = b, at[size_t(i)] = std::clamp(by, a, b);
        }
        // A single wide place is no room.
        const std::vector<double> l = lo, h = hi;
        for (int i = 0; i < n; i++) {
            for (int k = -2; k <= 2; k++) {
                if (!closed && (i + k < 0 || i + k >= n)) continue;
                const size_t j = wrap(i + k);
                lo[size_t(i)] = std::max(lo[size_t(i)], l[j]), hi[size_t(i)] = std::min(hi[size_t(i)], h[j]);
            }
            if (lo[size_t(i)] > hi[size_t(i)]) lo[size_t(i)] = hi[size_t(i)] = std::clamp((lo[size_t(i)] + hi[size_t(i)]) / 2, l[size_t(i)], h[size_t(i)]);
        }
        for (const int stride : {16, 8, 4, 2, 1}) even(&at, lo, hi, stride);
        route->clear(), z->clear();
        for (int i = 0; i < n; i++) route->push_back(base[size_t(i)] + side[size_t(i)] * at[size_t(i)]), z->push_back(spots[size_t(i)].z / 10.);
        // pilot::Line rounds off what it gets, which moves a bend inwards (by 27 m2 / its radius): so much further out it goes in.
        const std::vector<Vec> was = *route;
        for (int i = closed ? 0 : 1; i < (closed ? n : n - 1); i++) {
            const Vec by = (was[wrap(i - 1)] - was[size_t(i)] * 2 + was[wrap(i + 1)]) * (27 / (kStep * kStep));
            const double far = gps::length(by);
            (*route)[size_t(i)] = was[size_t(i)] - by * (far > 1.5 ? 1.5 / far : 1);
        }
        if (closed) route->push_back(route->front()), z->push_back(z->front());
        pace->assign(route->size(), 0.91);  // with 0.95 it was carried into the wall of a wide bend
        return true;
    }

    // Where nobody has driven for us yet: the way of one of the others.
    void theirs(Vec at, double v) {
        double s = 0, d = 0;
        const double was = last;
        last = theirLast_;
        const bool on = slot >= 0 && v > 5 && beside(at, &s, &d);
        last = was;
        if (!on) return void(theirLast_ = -1);
        const double gone = theirLast_ < 0 ? 0 : closed ? std::remainder(s - theirLast_, double(spots.size())) : s - theirLast_;
        if (gone < 0 && gone > -3) return;
        if (gone > 0 && gone < 18)
            for (int i = int(std::floor(theirLast_)) + 1; i <= int(std::floor(theirLast_ + gone)); i++)
                if (closed || i < int(spots.size())) if (spots[wrap(i)].drove == kNot) put(i, theirD_ + (d - theirD_) * (i - theirLast_) / gone);
        theirLast_ = s, theirD_ = d;
    }
    void theirsLost() { theirLast_ = -1; }

protected:
    double theirLast_ = -1, theirD_ = 0;
    static constexpr double kFree = 3.4;  // the car, and what it cuts a bend by: with 2.4 it touched the walls inside of them
    std::vector<Spot> spots;
    std::vector<Vec> base, side;  // each place, and to its left
    bool closed = false;
    uint32_t stamp = 0;
    double last = -1, lastD = 0;

    static int16_t cm(double m) { return int16_t(std::lround(std::clamp(m, -320., 320.) * 100)); }
    size_t wrap(int i) const { const int n = int(spots.size()); return size_t(closed ? ((i % n) + n) % n : std::clamp(i, 0, n - 1)); }
    static bool good(const std::vector<uint8_t>& raw, int n, Head* h) {
        if (n < int(sizeof *h)) return false;
        memcpy(h, raw.data(), sizeof *h);
        return h->magic == kMagic && h->many >= 100 && h->many <= uint32_t(kMost) && h->closed < 2 && n == int(sizeof *h + h->many * sizeof(Spot));
    }
    int near(int i, int way) const {  // the next place that was driven, no more than 100 m off
        for (int k = 1; k <= 25; k++) {
            if (!closed && (i + k * way < 0 || i + k * way >= int(spots.size()))) return -1;
            if (spots[wrap(i + k * way)].drove != kNot) return int(wrap(i + k * way));
        }
        return -1;
    }
    // The road's edges there. It looks some times a second, so at speed not at every place: between two looks no more than 24 m apart the narrower one counts.
    bool edgesAt(int i, double* left, double* right) const {
        double l = 1e9, r = -1e9;
        for (const int way : {-1, 1}) {
            int k = 0;
            for (; k <= 6; k++) {
                if (!closed && (i + k * way < 0 || i + k * way >= int(spots.size()))) return false;
                const Spot& s = spots[wrap(i + k * way)];
                if (s.left != kNot && s.right != kNot) { l = std::min(l, s.left / 100.), r = std::max(r, s.right / 100.); break; }
            }
            if (k > 6) return false;
        }
        return *left = l, *right = r, true;
    }
    void put(int i, double d) {
        if (!closed && i >= int(spots.size())) return;
        spots[wrap(i)].drove = cm(d), changed = true;
    }
    void bases() {
        base.clear(), side.clear();
        for (const Spot& s : spots) base.push_back({s.x / 100., s.y / 100.});
        for (int i = 0; i < int(spots.size()); i++) {
            const Vec way = base[wrap(i + 1)] - base[wrap(i - 1)];
            side.push_back(gps::leftOf(way * (1 / std::max(gps::length(way), 1e-6))));
        }
    }
    void lay(const std::vector<Vec>& route, const std::vector<double>& z) {
        std::vector<Vec> all;
        std::vector<double> up;
        double next = 0, s = 0;
        for (size_t i = 0; i + 1 < route.size() && all.size() < size_t(kMost); i++) {
            const Vec way = route[i + 1] - route[i];
            const double l = gps::length(way);
            for (; l > 0.01 && next <= s + l && all.size() < size_t(kMost); next += kStep) all.push_back(route[i] + way * ((next - s) / l)), up.push_back(z[i] + (z[i + 1] - z[i]) * (next - s) / l);
            s += l;
        }
        const int n = int(all.size());
        if (closed && n > 2 && gps::length(all.back() - all.front()) < 2) all.pop_back(), up.pop_back();
        for (int round = 0; round < 10; round++) {  // the game's line has corners where the road only bends
            const std::vector<Vec> was = all;
            const size_t m = all.size();
            for (size_t i = 0; i < m; i++)
                if (closed || (i && i + 1 < m)) all[i] = (was[(i + m - 1) % m] + was[i] * 2 + was[(i + 1) % m]) * 0.25;
        }
        spots.clear();
        for (size_t i = 0; i < all.size(); i++)
            spots.push_back({int32_t(std::lround(all[i].x * 100)), int32_t(std::lround(all[i].y * 100)), int16_t(std::clamp(up[i] * 10, -32000., 32000.)), kNot, kNot, kNot});
        bases();
    }
    // Where on it a place is: near the last one, or else anywhere.
    bool beside(Vec at, double* s, double* d) const {
        const int n = int(spots.size());
        for (int all = last < 0; all < 2; all++) {
            double best = kBeside;
            const int from = all ? 0 : int(last) - 5, to = all ? n : int(last) + 25;
            for (int i = from; i < to; i++) {
                if (!closed && (i < 0 || i + 1 >= n)) continue;
                const Vec a = base[wrap(i)], way = base[wrap(i + 1)] - a;
                const double l = std::max(gps::length(way), 1e-6), k = std::clamp(gps::dot(at - a, way) / (l * l), 0., 1.), off = gps::length(a + way * k - at);
                if (off < best) best = off, *s = std::fmod(i + k + n, n), *d = gps::dot(gps::leftOf(way), at - a) / l;
            }
            if (best < kBeside) return true;
        }
        return false;
    }
    // Every so many places one is moved to where the line through it bends least; those between follow.
    void even(std::vector<double>* at, const std::vector<double>& lo, const std::vector<double>& hi, int stride) const {
        const int n = int(spots.size()), m = n / stride;
        if (m < 8) return;
        std::vector<int> is;
        for (int j = 0; j < m; j++) is.push_back(int(int64_t(j) * (closed ? n : n - 1) / (closed ? m : m - 1)));
        std::vector<Vec> p;
        for (const int i : is) p.push_back(base[size_t(i)] + side[size_t(i)] * (*at)[size_t(i)]);
        for (int round = 0; round < 250; round++)
            for (int j = closed ? 0 : 2; j < (closed ? m : m - 2); j++) {
                const auto by = [&](int k) { return p[size_t((j + k + m) % m)]; };
                const Vec best = ((by(-1) + by(1)) * 4 - by(-2) - by(2)) * (1 / 6.);
                const size_t i = size_t(is[size_t(j)]);
                const double to = std::clamp(gps::dot(best - base[i], side[i]), lo[i], hi[i]);
                (*at)[i] = to, p[size_t(j)] = base[i] + side[i] * to;
            }
        for (int j = 0; j < (closed ? m : m - 1); j++) {
            const int a = is[size_t(j)], b = j + 1 < m ? is[size_t(j + 1)] : n;
            for (int i = a + 1; i < b; i++) {
                const double x = double(i - a) / (b - a);
                (*at)[size_t(i)] = std::clamp((*at)[size_t(a)] * (1 - x) + (*at)[size_t(b % n)] * x, lo[size_t(i)], hi[size_t(i)]);
            }
        }
    }
};
}  // namespace learned
