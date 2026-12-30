// payload/own/learned.h: a course that nobody practised is learned while it is driven, kept, and gives a racing line within the road.
#include <cstdarg>
#include <cstdio>
#include <map>
#include <string>

#include "../payload/own/ghost.h"
#include "../payload/own/learn.h"

using gps::Vec;
static std::map<int, std::string> g_files;
static int fails = 0, g_logs = 0;
static std::vector<Vec> g_route;
static Vec g_me, g_nose;
static bool g_read = true;
double own_now(void) { return 0; }
void own_log(const char*, const char* f, ...) { va_list a; va_start(a, f); printf("  "); vprintf(f, a); printf("\n"); va_end(a), g_logs++; }
int own_course(int i, void* b, int size, int write) {
    if (write) return g_files[i].assign(static_cast<char*>(b), size_t(size)), size;
    if (!g_files.count(i) || int(g_files[i].size()) > size) return -1;
    return memcpy(b, g_files[i].data(), g_files[i].size()), int(g_files[i].size());
}
int own_route(int, float (*p)[4], int, uint32_t* sum) {
    if (!g_read) return -1;
    for (size_t i = 0; i < g_route.size(); i++) p[i][0] = float(g_route[i].x), p[i][1] = float(g_route[i].y), p[i][2] = 5, p[i][3] = 0;
    return *sum = uint32_t(g_route.size() + g_route[0].x), int(g_route.size());
}
int own_me(own_car* c) { *c = own_car(), c->at[0] = float(g_me.x), c->at[1] = float(g_me.y), c->way[0] = float(g_nose.x), c->way[1] = float(g_nose.y); return 1; }
static std::vector<own_car> g_rivals;
int own_rivals(own_car* c, int most) { int n = 0; for (const own_car& r : g_rivals) if (n < most) c[n++] = r; return n; }
#define CHECK(c, ...) do { const bool ok_ = (c); printf(ok_ ? "ok   " : "FAIL "), printf(__VA_ARGS__), printf("\n"), fails += !ok_; } while (0)

static std::vector<Vec> way(const std::vector<std::pair<double, double>>& parts, Vec p = {9000, 9000}) {
    std::vector<Vec> all{p};
    double h = 0.3;
    for (const auto& [m, turn] : parts) {
        const int n = int(std::ceil(m / 8));
        for (int i = 0; i < n; i++) h += turn / n / 2, p = p + Vec{std::cos(h), std::sin(h)} * (m / n), h += turn / n / 2, all.push_back(p);
    }
    return all;
}
// s for a lap with so much grip, brakes and pull
static double lap(const std::vector<Vec>& r) {

    std::vector<Vec> p;
    double next = 0, s = 0;
    for (size_t i = 0; i + 1 < r.size(); i++) { const Vec w = r[i + 1] - r[i]; const double l = gps::length(w); for (; l > 0.01 && next <= s + l; next += 4) p.push_back(r[i] + w * ((next - s) / l)); s += l; }
    std::vector<double> v;
    for (size_t i = 0; i < p.size(); i++) {
        double k = 0;
        if (i >= 3 && i + 3 < p.size()) { const Vec a = p[i] - p[i - 3], b = p[i + 3] - p[i]; k = std::fabs(std::atan2(gps::dot(gps::leftOf(a), b), gps::dot(a, b))) / 12; }
        v.push_back(std::min(std::sqrt(9 / std::max(k, 1e-4)), 70.));
    }
    for (size_t i = 1; i < v.size(); i++) v[i] = std::min(v[i], std::sqrt(v[i - 1] * v[i - 1] + 2 * 4 * 4));
    for (size_t i = v.size(); i-- > 1;) v[i - 1] = std::min(v[i - 1], std::sqrt(v[i] * v[i] + 2 * 8 * 4));
    double t = 0;
    for (const double x : v) t += 4 / x;
    return t;
}
static double beside(const std::vector<Vec>& r, Vec at) { double best = 1e9, d = 0; for (size_t i = 0; i + 1 < r.size(); i++) { const Vec w = r[i + 1] - r[i]; const double l = gps::length(w), k = std::clamp(gps::dot(at - r[i], w) / (l * l), 0., 1.), o = gps::length(r[i] + w * k - at); if (o < best) best = o, d = gps::dot(gps::leftOf(w), at - r[i]) / l; } return d; }

int main() {
    const std::vector<std::pair<double, double>> OVAL{{500, 0}, {120, 3.14159 / 2}, {200, 0}, {60, 3.14159 / 2}, {500, 0}, {120, 3.14159 / 2}, {260 - 76.4 + 16.4, 0}, {60, 3.14159 / 2}};
    std::vector<Vec> round = way(OVAL);
    { const Vec off = round.front() - round.back(); for (size_t i = 0; i < round.size(); i++) round[i] = round[i] + off * (double(i) / double(round.size() - 1)); }
    const std::vector<double> z(round.size(), 5);
    const double half = 6;
    const auto drive = [&](learned::Course& c, const std::vector<Vec>& r, double d, double from, double to, bool sees) {
        double s = 0, next = from;
        for (size_t i = 0; i + 1 < r.size(); i++) {
            const Vec w = r[i + 1] - r[i];
            const double l = gps::length(w);
            for (; next <= s + l && next < to; next += 4.7) { const double e[2] = {half - d, -half - d}; c.drove(r[i] + w * ((next - s) / l) + gps::leftOf(w * (1 / l)) * d, 40, sees ? e : nullptr); }
            s += l;
        }
    };
    const double all = gps::lengthOf(round);
    std::vector<Vec> line;
    std::vector<double> lz, pace;
    {
        learned::Course c;
        c.open(round, z);
        CHECK(c.slot == 0 && !c.ready() && std::fabs(c.metres() - all) < 30, "a new course: number 0, %.0f of %.0f m", c.metres(), all);
        c.save();
        CHECK(g_files.empty(), "nothing driven, nothing kept");
        drive(c, round, 1, 0, all / 2, true), c.save();
        CHECK(!c.ready() && !c.line(&line, &lz, &pace) && g_files.size() == 1, "half of it: kept, but no line yet (%.0f%%)", 100 * c.known());
    }
    {
        learned::Course c;
        std::vector<Vec> later(round.begin() + 7, round.end());  // the game's list begins elsewhere on it
        later.insert(later.end(), round.begin() + 1, round.begin() + 8);
        c.open(later, z);
        CHECK(c.slot == 0 && c.known() > 0.4, "the next time it is known again, wherever its list begins");
        drive(c, round, 1, all / 2 - 20, all, true);
        CHECK(c.ready(), "the other half: %.0f%% known", 100 * c.known());
        std::vector<Vec> less(round.begin() + 30, round.end());
        c.open(less, std::vector<double>(less.size(), 5));
        CHECK(c.slot == 0 && c.ready(), "a list that gets shorter as it is driven: the same course");
        CHECK(c.line(&line, &lz, &pace) && line.size() == pace.size() && lz.size() == line.size(), "it has a line");
        double worst = 0, most = 0;
        for (const Vec p : line) worst = std::max(worst, std::fabs(beside(round, p))), most = std::max(most, std::fabs(p.x) + std::fabs(p.y));
        CHECK(worst < half - 1.4 && worst > 1.5, "it uses the road and stays on it: %.1f m from the middle at most, of %.1f", worst, half);
        CHECK(lap(line) < 0.97 * lap(round), "and is faster: %.1f s, along the game's own %.1f s", lap(line), lap(round));
        CHECK(std::isfinite(most), "all of it real");
        c.save();
    }
    {
        learned::Course c;
        std::vector<Vec> back(round.rbegin(), round.rend());
        c.open(back, z);
        CHECK(c.slot == 1 && !c.known(), "the same course the other way round is another one");
        drive(c, back, -2, 0, all, false), drive(c, back, -2, 0, 100, false);
        CHECK(c.ready() && c.line(&line, &lz, &pace), "learned from where the player drove, without the edges");
        double off = 0;
        for (const Vec p : line) off = std::max(off, std::fabs(beside(back, p) + 2));
        CHECK(off < 1.6, "then it stays where they drove (%.1f m from there at most)", off);
        c.drove({0, 0}, 40), c.drove(back[5], 0);
        c.save();
    }
    {   // one from here to there
        learned::Course c;
        const std::vector<Vec> to = way({{300, 0}, {80, 1.2}, {200, 0}, {60, -1.4}, {500, 0}, {90, 1}, {200, 0}}, {-4000, 100});
        const std::vector<double> tz(to.size(), 5);
        c.open(to, tz), drive(c, to, 0, 20, gps::lengthOf(to) - 20, true);
        CHECK(c.slot == 2 && c.ready() && c.line(&line, &lz, &pace), "from here to there: number %d", c.slot);
        double worst = 0;
        for (const Vec p : line) worst = std::max(worst, std::fabs(beside(to, p)));
        CHECK(worst < half - 1.4 && lap(line) < lap(to), "its line: %.1f s, the game's %.1f s, %.1f m from the middle at most", lap(line), lap(to), worst);
        CHECK(gps::length(line.front() - to.front()) < 3 && gps::length(line.back() - to.back()) < 6, "from its start to its end");
        c.save();
        g_files[3] = "rubbish", g_files[4] = g_files[0].substr(0, 900);
        learned::Course d;
        d.open(to, tz);
        CHECK(d.slot == 2 && d.ready(), "broken files do no harm");
    }
    {   // through learn.cpp, as helps.h's thread does it
        g_files.clear(), g_route = round, lc_begin();
        double t = 0, s = 0;
        for (size_t i = 0; i + 1 < round.size(); i++) {
            const Vec w = round[i + 1] - round[i];
            const double l = gps::length(w);
            for (double x = std::fmod(4 - std::fmod(s, 4), 4); x < l; x += 4) g_me = round[i] + w * (x / l), g_nose = w * (1 / l), g_read = i % 9, lc_look(t += 0.1, 1);
            s += l;
        }
        g_read = true, lc_end();
        learned::Course c;
        c.open(round, z);
        CHECK(c.ready() && g_files.size() == 1, "the player drives it once: known");
    }
    {   // the others: one race behind them, and the course is known although our car stood still
        g_files.clear(), g_route = round, g_me = round[0], g_nose = round[1] - round[0], lc_begin();
        double t = 0;
        const auto at = [&](double s, double d) {
            s = std::fmod(s, all);
            for (size_t i = 0; i + 1 < round.size(); i++) { const Vec w = round[i + 1] - round[i]; const double l = gps::length(w); if (s <= l) return round[i] + w * (s / l) + gps::leftOf(w * (1 / l)) * d; s -= l; }
            return round.back();
        };
        const auto rival = [&](uint64_t obj, Vec p) { own_car c = own_car(); c.obj = obj, c.at[0] = float(p.x), c.at[1] = float(p.y); return c; };
        for (double s = 0; s < all + 60; s += 3) g_rivals = {rival(1, at(s + 30, 2)), rival(2, at(1.2 * s, -3))}, lc_look(t += 0.1, 1);  // 30 and 36 m/s
        double off = 9, v = ghost::g_ghost.speed(at(300, -2), &off);
        CHECK(std::fabs(v - 36) < 2 && std::fabs(off - 1) < 0.6, "the quicker of the two: %.0f m/s, %.1f m beside their way", v, off);
        CHECK(ghost::g_ghost.known() > 0.95, "their way is known on %.0f%% of it", 100 * ghost::g_ghost.known());
        std::vector<Vec> straight = round;
        CHECK(!ghost::g_ghost.round(&straight) && ghost::g_ghost.stuck(at(300, 0)) && !ghost::g_ghost.stuck(at(300, 0)) && ghost::g_ghost.round(&straight) == 1, "got stuck at one place");
        double most = 0, far = 0;
        for (size_t i = 0; i < round.size(); i++) { const double by = gps::length(straight[i] - round[i]); if (gps::length(round[i] - at(300, 0)) < 12) most = std::max(most, std::fabs(by - 3)); if (gps::length(round[i] - at(300, 0)) > 45) far = std::max(far, by); }
        CHECK(most < 0.6 && far < 0.01, "there the line goes their way (%.2f m from it), and nowhere else", most);
        g_rivals.clear(), lc_end();
        CHECK(ghost::g_ghost.slot < 0 && g_files.count(32) && g_files.count(0), "both kept, each with a number of its own");
        learned::Course c;
        c.open(round, z);
        CHECK(c.ready() && c.line(&line, &lz, &pace), "and a course that nobody of ours drove is known: %.0f%%", 100 * c.known());
        double bend = 0;
        for (size_t i = 2; i + 2 < line.size(); i++) { const Vec a = line[i] - line[i - 2], b = line[i + 2] - line[i]; bend = std::max(bend, std::fabs(std::atan2(gps::dot(gps::leftOf(a), b), gps::dot(a, b))) / 8); }
        CHECK(bend < 1 / 28., "without a kink: %.0f m at its tightest", 1 / bend);
        ghost::g_ghost.open(round, z);
        CHECK(ghost::g_ghost.speed(at(300, -2), &off) > 34, "their speed is known the next time");
        for (int i = 0; i < 30; i++) ghost::g_ghost.saw(9, at(300 + 20 * i, 0), t += 0.1);  // 200 m/s: put there
        CHECK(ghost::g_ghost.speed(at(600, 0), &off) < 40, "one that is put somewhere is not taken for quick");
    }
    printf("FAILS: %d\n", fails);
    return fails != 0;
}
