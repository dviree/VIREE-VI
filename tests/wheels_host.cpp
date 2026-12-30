// payload/own/wheels.h: finds the place where a wheel says how fast it turns, and takes gas and brakes off a wheel that spins or locks.
#include <cstdarg>
#include <map>
#include <string>

#include "../payload/own/wheels.h"

static std::map<std::string, std::string> g_file;
static uint8_t g_mem[4][wheels::kSize];
static int g_there = 4, fails = 0, g_logs = 0;
int own_get(const char* key, char* text, size_t size) { const auto i = g_file.find(key); if (i == g_file.end()) return 0; snprintf(text, size, "%s", i->second.c_str()); return 1; }
void own_set(const char* key, const char* text) { g_file[key] = text; }
void own_log(const char*, const char* f, ...) { va_list a; va_start(a, f); printf("  "); vprintf(f, a); printf("\n"); va_end(a), g_logs++; }
int own_wheels(const uint64_t*, uint64_t* at, int most) { for (int i = 0; i < g_there && i < most; i++) at[i] = uint64_t(g_mem[i]); return g_there; }
int own_peek(uint64_t at, void* to, int n) { return memcpy(to, reinterpret_cast<void*>(at), size_t(n)), 0; }
#define CHECK(c, ...) do { printf((c) ? "ok   " : "FAIL "), printf(__VA_ARGS__), printf("\n"), fails += !(c); } while (0)

struct Car {
    double v = 0, slip[4] = {}, turns = 0, t = 0;
    int place = 0xa40;
    void put(int i, int at, double x) { const float f = float(x); memcpy(g_mem[i] + at, &f, 4); }
    void write() {
        for (int i = 0; i < 4; i++) {
            const double r = i < 2 ? 0.33 : 0.35;
            for (int o = 0x100; o < 0x1280; o += 4) put(i, o, std::sin(t * (1 + o % 37) + o) * (o % 91));  // everything else moves too
            put(i, 0x1290, r), put(i, 0x600, v / r), put(i, 0x604, v), put(i, 0x608, 1), put(i, 0x60c, NAN), put(i, 0x610, v / r * 1.0001);
            put(i, 0xa3c, v / 0.34 * 1.4);
            if (place) put(i, place, -v * (1 + slip[i]) / r), put(i, place + 0x30, -v * (1 + slip[i] * 0.3) / r);  // smoothed
        }
    }
};
int main() {
    const uint64_t me[2] = {1, 2};
    wheels::Wheels w;
    Car c;
    const auto frames = [&](int n, double gas, double brake, double slip, double more) {
        for (int i = 0; i < n; i++) {
            c.t += 0.025, c.v = std::max(c.v + more * 0.025, 0.), c.slip[0] = c.slip[1] = brake > 0 ? slip : slip * 0.1, c.slip[2] = c.slip[3] = slip, c.write();
            w.look(me, {c.v, c.turns, gas, brake, true}, c.t, 0.025);
        }
    };
    c.v = 5, frames(200, 0.4, 0, 0.01, 0);
    CHECK(!w.place() && w.gas == 1, "too slow to tell: nothing");
    c.v = 10, frames(300, 0.4, 0, 0.01, 2);
    CHECK(!w.place(), "only rolling: a copy of the speed fits as well, so it waits");
    frames(100, 1, 0, 0.08, 1), frames(100, 0, 0.6, -0.12, -3);
    CHECK(w.place() == 0xa40, "found: +%x", w.place());
    CHECK(g_file["wheel_turns"].substr(0, 4) == "a40 ", "kept for the next time: %s", g_file["wheel_turns"].c_str());
    CHECK(!w.sure(), "but not used before it has shown that it is right");
    frames(100, 0.3, 0, 0.01, 1);
    CHECK(w.sure() && w.gas == 1 && w.brake == 1, "then it is, and rolling takes nothing off");
    frames(20, 1, 0, 0.05, 1);
    CHECK(w.gas == 1, "5%% faster is how a tyre pulls: nothing");
    frames(10, 1, 0, 0.4, 1);
    CHECK(w.gas < 0.3 && w.gas > 0.1, "one spins: gas down to %.2f in a quarter of a second", w.gas);
    frames(20, 1, 0, 0.03, 1);
    CHECK(w.gas == 1, "it grips again: all of it back");
    frames(10, 0, 1, -0.6, -8);
    CHECK(w.brake < 0.5 && w.brake >= 0.4 - 1e-9 && w.gas == 1, "one locks: brakes down to %.2f", w.brake);
    frames(30, 0, 1, -0.08, -3);
    CHECK(w.brake == 1, "and back");
    c.turns = 1.2, c.v = 12, frames(20, 0.7, 0, 0.12, 0);
    CHECK(w.gas == 1, "in a tight bend the outer wheel turns faster: that is no spin"); c.turns = 0;
    c.v = 0.5, frames(20, 1, 0, 3, 0);
    CHECK(w.gas == 1, "at a stand: nothing");
    {
        wheels::Wheels next;
        std::swap(w, next), c.v = 15, frames(60, 0.3, 0, 0.01, 0);
        CHECK(w.sure() && w.place() == 0xa40, "the next time it is known from the file");
        g_logs = 0, c.place = 0x900, frames(400, 0.4, 0, 0.01, 1), frames(100, 1, 0, 0.1, 1), frames(100, 0, 0.6, -0.12, -3);
        CHECK(w.place() == 0x900 || w.place() == 0, "the game keeps it elsewhere (an update): not believed any more: +%x", w.place());
        c.v = 10, frames(300, 0.4, 0, 0.01, 2), frames(100, 1, 0, 0.08, 1), frames(100, 0, 0.6, -0.12, -3), frames(100, 0.3, 0, 0.01, 1);
        CHECK(w.place() == 0x900 && w.sure(), "and found again");
    }
    {
        wheels::Wheels two;
        std::swap(w, two), g_there = 2, frames(100, 1, 0, 0.5, 0);
        CHECK(w.gas == 1 && !w.spins, "a motorbike: nothing"); g_there = 0, w.newCar(), frames(100, 1, 0, 0.5, 0);
        CHECK(w.gas == 1, "no wheels to be read: nothing"); g_there = 4;
        g_file.clear(), w = wheels::Wheels(), c.place = 0, g_logs = 0;
        for (int i = 0; i < 12; i++) c.v = 10, frames(300, 0.4, 0, i & 1 ? 0.3 : -0.25, 2), frames(100, 1, 0, 0.3, 1);
        CHECK(!w.sure() && w.gas == 1 && g_logs <= 3, "only copies of the speed there: given up, %d lines", g_logs);
    }
    printf("FAILS: %d\n", fails);
    return fails != 0;
}
