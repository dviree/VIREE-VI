// The own driver of AutoDriveUnlocked 2.0 (EraSoftware, MIT: LICENSE.txt) on VIREE VI's way into the game. The class OwnDriver and what it
// looks at are theirs; new is everything above it: there the driver asks the game one thing at a time from inside a script, here it runs in
// the ELF, and the game answers a list of questions once a frame (asm/eyes.s). So a piece of looking around is gone through several times:
// what isn't known yet is guessed and asked for, until all of it is known (Job).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#include "../own.h"
#include "pilot.h"
#include "course.h"
#include "ghost.h"
#include "racecraft.h"
#include "wheels.h"
#include "side_road.h"
#include "stick.h"

volatile int g_own_stop, g_own_state, g_own_turn;
volatile float g_own_chase, g_own_grip = 1, g_own_dirt = 1, g_own_stops = 1;
volatile uint32_t g_own_push, g_own_stick;
volatile uint32_t g_own_line;

namespace {

using gps::Vec;
constexpr double kPi = 3.14159265358979323846;
constexpr double kFastestEvery = 0.1, kBumper = 0.6, kBoostFrom = 11, kSmall = 0.7, kLow = 1.4;

// The game's script functions: from the game's own program (RVA, newer game update).
enum : uint32_t {
    kCoords = 0x06a7eb20, kVelocity = 0x06a81e80, kRotation = 0x06a8d820, kForward = 0x06a88f70, kWheels = 0x06cbba30, kReadInput = 0x07bd9a90,
    kGround = 0x06af1040, kProbe = 0x06beadf0, kProbeResult = 0x06be9460, kOnRoad = 0x06bf3dd0, kBox = 0x06a8d740, kModelBox = 0x06ae9710,
    kSetFloat = 0x07bda160, kSetInt = 0x07bda250, kOverride = 0x06cd4e20, kBrake = 0x06cb0dc0, kHasNitrous = 0x06cb55c0, kNitrousOn = 0x06cc14d0,
    kTop = 0x06cd0b60, kClear = 0x06c38560, kClearCar = 0x06c4fd40, kInSeat = 0x06cb8560, kVehicleOf = 0x06a10cc0, kFindControls = 0x001b34f0, kTell = 0x00780790
};
constexpr uint32_t kSteering = 0x74D5E091, kThrottle = 0xEA0151DC, kBrakes = 0x0E83633C, kHandbrakes = 0x281E61A5, kBoost = 0x0ED3880E;

double g_clock = 0;      // s of the game: stands still while it is paused
double g_paused = 0;

void log(const char* format, ...) {
    char text[600];
    va_list args;
    va_start(args, format), vsnprintf(text, sizeof text, format, args), va_end(args);
    own_log("INFO", "%s", text);
}

struct Pos { double x = 0, y = 0, z = 0; };
struct Vector3 { double x = 0, y = 0, z = 0; };
struct Entity {
    uint64_t e[2] = {0, 0};
    bool operator==(const Entity& o) const { return e[0] == o.e[0] && e[1] == o.e[1]; }
    bool operator!=(const Entity& o) const { return !(*this == o); }
    bool valid() const { return e[0] != 0; }
};
using Vehicle = Entity;

struct Way { Vec at; };
struct Trip {
    Vehicle vehicle, ped;
    Pos wp;
    double roadLeft = 0;
    bool gpsLost = false, race = false, over = false;  // over: not for people on foot
    int craft = 0;                                     // 1: AutoDrive V: what racecraft.h knows, in a race; 2: AutoDrive Race: that, nearer to what the car can do, and on a practised line nothing slows it that was only seen from afar; 4: Aggressive: 2, and it pushes
};

uint64_t bits(double value) { const float f = float(value); uint32_t u; memcpy(&u, &f, 4); return u; }
float asFloat(uint64_t w) { float f; const uint32_t u = uint32_t(w); memcpy(&f, &u, 4); return f; }
void place(own_op* o, int at, double x, double y, double z) {
    const float f[4] = {float(x), float(y), float(z), 0};
    memcpy(&o->a[at], f, 16);
}
double flatDist(const Pos& a, const Pos& b) { return std::hypot(a.x - b.x, a.y - b.y); }
bool sane(double x) { return std::isfinite(x) && std::fabs(x) < 1e6; }

// ---- What it asks the game ----

struct Ask {
    enum Kind { Ground, Road, Ray, Box, Seat, Uses, Empty } kind = Ground;
    float f[6] = {};
    Entity e;
    bool operator==(const Ask& o) const { return kind == o.kind && !memcmp(f, o.f, sizeof f) && e == o.e; }
};
struct Told {
    bool good = false;
    double z = 0;                 // ground
    int ray = 0;                  // 0 unknown, 1 free, 2 hit
    float at[3] = {}, up = 0;
    Entity what;
    int is = 0;                   // own_kind of that
    double size[3] = {};
};
// Something that takes many answers. It is gone through from the start each time, with what is known by then.
struct Job {
    std::vector<std::pair<Ask, Told>> known;
    std::vector<Ask> wants;
    double clock = -1;            // when it began: the others stay where they were then, or the questions would never end
    bool guessed = false;         // the height of some ground isn't known yet: places that depend on it aren't asked for
    void begin() { wants.clear(), guessed = false; if (clock < 0) clock = g_clock; }
    const Told* find(const Ask& a) {
        for (const auto& k : known) if (k.first == a) return &k.second;
        if (std::none_of(wants.begin(), wants.end(), [&](const Ask& w) { return w == a; })) wants.push_back(a);
        return nullptr;
    }
};
Job* g_job = nullptr;

// ---- The car, as the last frame had it ----

struct Frame {
    Pos at;
    Vector3 velocity;
    double turns = 0;
    Vec nose;
    double climbs = 0;
    bool wheels = true, onRoad = true, nitrous = false;
    double steer = 0, gas = 0, brake = 0;
    bool reads = false;           // the car said what its controls read
    double dt = 0;
} g_frame;
bool g_hasNitrous = false, g_clearTasks = false;
// How a script names a control: its number in the lower half (the game's own code turns the halves round for what works inside, 0x07bda160). A name that
// the car doesn't know reads 0 and is told nothing, without a word: that was so up to v2.0.72, with the number in the upper half.
uint64_t keyOf(uint32_t control) { return control; }

struct Trip g_now;
bool coords(const Vehicle&, Pos* at) { return *at = g_frame.at, true; }
Vec facing(const Vehicle&) { return g_frame.nose; }

bool g_ridesNarrow = false;  // one is on a motorcycle oneself
std::vector<gps::Other> g_others, g_bikes;  // motorcycles are driven over, as people on foot are, by whoever isn't on one himself (the user, 2026-12-30)
std::vector<Vec> g_route;
std::vector<double> g_routeZ;
double g_lookedAround = -9;

int g_course = -1;               // which practised racing line g_route is; -1: none
std::vector<course::Room> g_rooms;  // on a practised course: how far its road goes to both sides
std::vector<double> g_pace;      // and how fast each point of it is taken, see pilot::Line
// The pace of each point of a line that was made from g_route.
void paceOf(pilot::Line* line) {
    if (g_pace.size() != g_route.size() || line->p.empty()) return;
    gps::Place at;
    if (!gps::place(g_route, line->p[0], line->ways[0], &at)) return;
    double s = 0;
    size_t i = 0;
    for (size_t k = 0; k < line->p.size(); k++) {
        const double wants = at.along + double(k) * pilot::Line::kStep;
        while (i + 2 < g_route.size() && s + gps::length(g_route[i + 1] - g_route[i]) < wants) s += gps::length(g_route[i + 1] - g_route[i]), i++;
        line->pace.push_back(g_pace[i]);
    }
}
double roadHeight(double x, double y) {
    double best = 30, z = NAN;
    if (g_routeZ.size() != g_route.size()) return z;
    for (size_t i = 0; i + 1 < g_route.size(); i++) {
        const Vec a = g_route[i], b = g_route[i + 1];
        const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
        if (l2 < 1e-4 || std::fabs(a.x - x) + std::fabs(a.y - y) > 400) continue;
        const double k = std::fmax(0, std::fmin(1, ((x - a.x) * dx + (y - a.y) * dy) / l2)), d = std::hypot(a.x + dx * k - x, a.y + dy * k - y);
        if (d < best) best = d, z = g_routeZ[i] + (g_routeZ[i + 1] - g_routeZ[i]) * k;
    }
    return z;
}

// ---- Looking, as a script would. Only inside a Job ----

float cut(double x, double step) { return float(std::round(x / step) * step); }

bool loadedGround(double x, double y, double fromZ, double* z) {
    Ask a;
    a.kind = Ask::Ground, a.f[0] = cut(x, 0.01), a.f[1] = cut(y, 0.01), a.f[2] = float(std::ceil(fromZ * 2 - 0.01) / 2);
    if (const Told* t = g_job->find(a)) {
        if (!t->good) return false;
        return *z = t->z, true;
    }
    return g_job->guessed = true, *z = fromZ - 2, true;
}
bool underWater(double, double, double z) { return z < -0.3; }  // the sea's level is 0
bool onRoad(double x, double y, double z) {
    Ask a;
    a.kind = Ask::Road, a.f[0] = cut(x, 0.01), a.f[1] = cut(y, 0.01), a.f[2] = cut(z, 0.5);
    const Told* t = g_job->find(a);
    return !t || t->good;
}

enum class Ray { Unknown, Free, Hit };
struct Struck {
    Pos at;
    Entity what;
    int is = 0;
    bool upright = false;
};
Ray look(const Entity& without, const Pos& from, const Pos& to, Struck* struck) {
    if (g_job->guessed) return Ray::Free;
    Ask a;
    a.kind = Ask::Ray, a.e = without;
    const double f[6] = {from.x, from.y, from.z, to.x, to.y, to.z};
    for (int i = 0; i < 6; i++) a.f[i] = cut(f[i], 0.01);
    const Told* t = g_job->find(a);
    if (!t || t->ray == 1) return Ray::Free;
    if (!t->ray) return Ray::Unknown;
    struck->at = {t->at[0], t->at[1], t->at[2]}, struck->upright = std::fabs(t->up) < 0.7, struck->what = t->what, struck->is = t->is;
    return Ray::Hit;
}
bool givesWay(const Entity& object) {
    Ask a;
    a.kind = Ask::Box, a.e = object;
    const Told* t = g_job->find(a);
    return t && t->good && t->size[0] > 0 && t->size[1] > 0 && t->size[2] > 0 && t->size[0] < kSmall && t->size[1] < kSmall && t->size[2] < kLow;
}
bool sitsInCar(const Entity& ped) {
    Ask a;
    a.kind = Ask::Uses, a.e = ped;
    const Told* t = g_job->find(a);
    return t && t->good;
}
bool insideOne(const std::vector<gps::Other>& of, const Pos& p) {
    for (const gps::Other& o : of) {
        const Vec to = Vec{p.x, p.y} - (o.at + o.velocity * std::clamp((g_job ? g_job->clock : g_clock) - g_lookedAround, 0., 1.));
        if (std::fabs(to.x) + std::fabs(to.y) > 25) continue;
        const Vec nose = gps::length(o.nose) > 0 ? o.nose : Vec{1, 0};
        const double wide = (gps::length(o.nose) > 0 ? o.width : o.length) / 2 + 0.35;
        if (std::fabs(gps::dot(to, nose)) < o.length / 2 + 0.6 && std::fabs(gps::dot(to, gps::leftOf(nose))) < wide) return true;
    }
    return false;
}
bool insideOther(const Pos& p) { return insideOne(g_others, p) || insideOne(g_bikes, p); }
const char* g_solidWas = "";
bool solidBetween(const Vehicle& mine, Pos from, const Pos& to, Pos* at = nullptr, bool people = false) {
    Entity without = mine;
    for (int i = 0; i < 6; i++) {
        Struck struck;
        if (look(without, from, to, &struck) != Ray::Hit || !struck.upright) return false;
        const bool named = struck.is != 0, person = struck.is == 3, inside = insideOther(struck.at);
        const bool passes = inside || (named && (struck.is == 2 || (person && (!people || sitsInCar(struck.what))) || (!person && givesWay(struck.what))));
        if (!passes) {
            if (at) *at = struck.at;
            g_solidWas = person ? "a person" : named ? "an object" : struck.what.valid() ? "something that the game doesn't name" : "a part of the map";
            return true;
        }
        if (named) without = struck.what;
        from = struck.at;
        const double left = std::hypot(to.x - from.x, to.y - from.y);
        for (double gone = 0.4; insideOther(from); gone += 0.4) {
            if (gone >= left) return false;
            const double k = gone / left;
            from = {struck.at.x + (to.x - struck.at.x) * k, struck.at.y + (to.y - struck.at.y) * k, struck.at.z + (to.z - struck.at.z) * k};
        }
    }
    return false;
}

bool frame(Job* fore = nullptr);       // one frame of the game: asks, looks, and moves the wheel
double frameFor(const own_op& one, own_op* back);
// Goes through `body` until all that it asked for is known. False when the game doesn't answer, or it takes too long.
template <typename F>
bool resolve(F body) {
    Job job;
    for (int i = 0; i < 14; i++) {
        job.begin(), g_job = &job;
        body();
        g_job = nullptr;
        if (job.wants.empty()) return true;
        while (!job.wants.empty()) if (g_own_stop || !frame(&job)) return false;
    }
    return false;
}

// What was learned stays in a file of the ELF's.
const char* const g_ini = "";
void GetPrivateProfileStringA(const char*, const char* key, const char* none, char* text, size_t size, const char*) {
    if (!own_get(key, text, size)) snprintf(text, size, "%s", none);
}
void WritePrivateProfileStringA(const char*, const char* key, const char* text, const char*) { own_set(key, text ? text : ""); }
int iniNumber(const char* key, int none, int least, int most) {
    char text[40];
    if (!own_get(key, text, sizeof text)) return none;
    const int n = atoi(text);
    return n < least || n > most ? none : n;
}
void say(const char* text) { own_log("OK", "own driver: %s", text); }

struct Size { double length = 4.8, width = 2, height = 1.5; bool measured = false; };
bool sizeFrom(const own_op& o, Size* size) {
    const double x = o.out[1][0] - o.out[0][0], y = o.out[1][1] - o.out[0][1], z = o.out[1][2] - o.out[0][2];
    if (!sane(x) || !sane(y) || !sane(z) || x < 0.3 || y < 0.8 || z < 0.4 || x > 8 || y > 30 || z > 10) return false;
    return *size = {std::fmax(x, y), std::fmin(x, y), z, true}, true;
}
Size sizeOfCar(const Vehicle& v);
double topSpeedOf(const Vehicle& v);
uint64_t modelOf(const Vehicle& v);

// ---- The wheel and the pedals ----

// Which way of telling them this game takes isn't known beforehand. So they are tried one after the other, as in AutoDriveUnlocked.
struct Controls {
    enum Way { kNone, kStraight, kNative, kTaken, kOther, kNativeBrakes, kWays };
    int way = kNone;
    double flip = 1;
    static const char* name(int way) {
        static const char* const names[] = {"none", "straight to the car's controls", "the script function for a control", "that one, with the car's inputs taken over", "that one in its second mode",
                                            "that one, and the one for the brakes"};
        return names[way];
    }
    bool tell(const Vehicle& v, const pilot::Pedals& p, bool handbrake) {
        const double value[4] = {flip * p.steer, p.gas, p.brake, handbrake ? 1. : 0.};
        if (held != way || !(car == v)) hold(v);
        const int first = way == kStraight || way == kTaken ? 1 : 0, each = way == kStraight ? 2 : 1, at = way == kStraight ? 4 : 3;
        for (int i = 0; i < 4; i++) {
            if (value[i] == was[i]) continue;
            was[i] = value[i];
            if (way == kNativeBrakes && i == 2) own_values(first + i, bits(value[i]), 2);
            else own_values(first + i * each, bits(value[i]), at);
        }
        if (boosts != boosted) boosted = boosts, own_values(8, boosts ? 2 : 0, 3);
        return true;
    }
    // What was added to the car (Max Performance, page Car): pressed onto the road with `down` and held back with `back`, m/s2. The game's function pushes for a frame.
    uint32_t pushed = 0;
    double pressed = 0, stopped = 0;
    void press(double down, double back) {
        const uint32_t fn = down > 0.05 || back > 0.05 ? g_own_push : 0;
        if (!held || (fn == pushed && (!fn || (std::fabs(down - pressed) < 0.05 && std::fabs(back - stopped) < 0.05)))) return;
        if (fn) {
            const float p[4] = {0, float(-back), float(-down), 0};  // to its right, forwards, up
            uint64_t a[2];
            memcpy(a, p, 16), own_values(9, a[0], 3), own_values(9, a[1], 4);
        }
        if (fn != pushed) own_push(9, fn);
        pushed = fn, pressed = down, stopped = back;
    }
    bool boosts = false;
    void letGo(const Vehicle&) { if (held) own_release(), held = kNone, boosts = false; }
    const char* why() const { return ""; }
    void explain(const Vehicle&) const {}

private:
    int held = kNone;
    bool boosted = false;
    Vehicle car;
    double was[4];
    void hold(const Vehicle& v) {
        own_op on[OWN_HOLD] = {}, off[2] = {};
        const uint32_t controls[4] = {kSteering, kThrottle, kBrakes, kHandbrakes};
        int n = 0;
        held = way, car = v, boosted = false;
        if (way == kStraight) {
            for (const uint32_t c : controls) {
                on[n].fn = kFindControls, on[n].flags = 1 | 4, on[n].a[0] = id, n++;  // a car that is gone has none: the next one is left out
                on[n].fn = kTell, on[n].flags = 1, on[n].a[1] = uint64_t(c) << 32, on[n].a[2] = 100, on[n].a[3] = 1, n++;  // as SET_VEHICLE_CONTROL_INPUT_FLOAT calls it, but for 100 ms
            }
        } else {
            if (way == kTaken) on[n].fn = kOverride, on[n].a[0] = v.e[0], on[n].a[1] = v.e[1], on[n].a[2] = 1, n++;
            for (int i = 0; i < 4; i++, n++) {
                on[n].a[0] = v.e[0], on[n].a[1] = v.e[1];
                if (way == kNativeBrakes && i == 2) { on[n].fn = kBrake; continue; }
                on[n].fn = kSetFloat, on[n].a[2] = keyOf(controls[i]), on[n].a[4] = way == kOther;
            }
        }
        n = 10, on[9].a[0] = v.e[0], on[9].a[1] = v.e[1], on[9].a[6] = on[9].a[7] = on[9].a[8] = 1;  // press(): its function comes with the first push
        pushed = pressed = stopped = 0;
        on[8].fn = kSetInt, on[8].a[0] = v.e[0], on[8].a[1] = v.e[1], on[8].a[2] = keyOf(kBoost);
        off[0].fn = kOverride, off[1].fn = kBrake;
        for (own_op& o : off) o.a[0] = v.e[0], o.a[1] = v.e[1];
        own_hold(on, n, off, way == kTaken ? 1 : way == kNativeBrakes ? 2 : 0);
        for (double& w : was) w = 0;
    }
public:
    uint64_t id = 0;
} g_controls;

enum class Front { Nobody, Somebody, Parked };
Front inFront(double reach);

struct OwnDriver {
    bool on = false;           // it drives right now
    const char* quits = nullptr;  // why there is no Speed 4
    const char* lost = nullptr;  // why it doesn't get any further
    bool owes = false;         // the game's driver needs his task back
    pilot::Plan plan;
    pilot::Hands hands;
    pilot::Pedals told;        // what the controls were told last
    pilot::Rescue rescue;

    bool started = false;      // the race has
    bool joins = false;        // it is on its way from the grid into the course, along `ramp`
    std::vector<Vec> ramp;
    double joinBad = 0, startedAt = 0;
    bool isCarNow() const { return isCar || !vehicle.valid(); }
    double sees() const { return known; }
    int state() const { return on ? rescue.on ? 3 : astray ? 4 : 2 : probing ? 1 : 0; }
    // It has the car to itself at Speed 4, from now on or already.
    bool takes() const { return mine() && (g_controls.way || probing) && !failed; }
    // It still has to find out how, and the game's driver takes the car to a good place for that.
    bool tests() const { return mine() && !g_controls.way && !probing && !failed; }
    static constexpr const char* kCantMove = "it cannot move the wheel here";

    // Ten times a second at looks around, and plans.
    void think(const Trip& t, const Pos& at, double speed) {
        if (t.vehicle != vehicle) getIn(t.vehicle);
        // On the console a look around takes longer than the tenth of a second that it is meant to: what is waited for goes by the clock.
        every = std::clamp(g_clock - thoughtAt, kFastestEvery, 1.), thoughtAt = g_clock, planner.every = trial.every = every;
        if (!mine()) return;
        if (failed) return void(quits = kCantMove);
        readPose(t.vehicle, at);
        if (fits() != fitted) {
            save(), watched = metres = 0, recall(&hands.car);
            if (notes++ < 300) log("own driver: the car's grip is another one now: x%.1f on the road, x%.1f beside it, brakes +%.0f m/s2", double(g_own_grip), double(g_own_dirt), hands.car.stops);
        } else fit(&hands.car);
        const Vec me{at.x, at.y}, nose = facing(t.vehicle);
        pilot::Line now;
        // It goes on straight behind its end, so that there is something to steer by up to there.
        std::vector<Vec> way = g_route;
        if (way.size() >= 2) {
            Vec last = way.back() - way[way.size() - 2];
            for (size_t i = way.size() - 2; i-- > 0 && gps::length(last) < 2;) last = way.back() - way[i];
            if (gps::length(last) > 0.1) way.push_back(way.back() + last * (60 / gps::length(last)));
        }
        now.set(way, me, nose, 420);
        if (now.length() < 24) now.set(way, me, {}, 420);  // it faces another way, and is some way off it
        paceOf(&now);
        const bool gps = now.length() >= 24 && !t.gpsLost;
        if (gps) byGps = now, lineSeen = gpsSeen = g_clock;
        if (astray) {
            if (far.on && !far.fresh && far.done) side = far.now, far.on = false;
            if (!far.on && !side.ends && side.ahead(me) < side_road::kSees) lookFar(side, me, 5, false);
            line = alongSide(me, nose), astray = line.length() >= 24;
        }
        if (!astray) turnsBack = false;
        if (!astray && !gps && on && g_clock >= nextStray) {
            // It is so far from the line by now that there is none.
            pilot::Line other;
            if (freshRoad(t, at, me, nose, &other)) nextStray = g_clock + 0.5;
            if (other.length() >= 36) line = other, goStray(0, 0, "no GPS line here");
        }
        if (astray && g_clock - gpsSeen > 60) astray = false, nextStray = g_clock + 60;  // there won't be one any more: it stops, and gives up
        if (astray) lineSeen = g_clock;
        else if (gps) {
            // The game's line jumps from lane to lane now and then. What is known beside it stays where it is.
            double s0 = 0, d0 = 0, s1 = 0, d1 = 0;
            if (line.length() >= 24 && oncoming < 1e8) line.find(me, &s0, &d0), now.find(me, &s1, &d1), oncoming += std::fabs(d1 - d0) < 8 ? d1 - d0 : 0;
            line = now;
            if (t.race) joinCourse(now, me, nose);
        }
        else if (on && g_clock - lineSeen > 8) return void(lost = "the GPS line is gone");
        else if (!on && g_controls.way && g_clock - std::fmax(lineSeen, asked) > 3) return void(quits = "there is no GPS line");
        if (g_frame.nitrous) nitrousAt = g_clock;
        if (g_clock - lineSeen > 0.05) return;  // it stops until there is one again
        pilot::Me mine = lookFrom(at, nose);
        if (!g_controls.way || probing) return notGood = probing ? nullptr : badForTest(mine), findOut(t);
        if (!on) begin(t, mine.d);

        planner.race = t.race && started, planner.eager = t.craft > 1 && planner.race, planner.rough = t.craft == 4;
        crafty = t.craft && planner.race, planner.feels = crafty && grips.sure;
        if (crafty && !astray && !joins) craft(mine);
        else line.gain.clear(), line.crest.clear(), bends.leave(), duel = {}, planner.push = 1, planner.lean = 0, planner.chase = 0;
        const auto think = [&] { return planOn(planner, mine, t); };
        plan = think();
        if (lookAlong(at)) plan = think();  // something new stands there
        if (joins) {
            // Something stands in the way in: then as anywhere else. Only behind the others it has to wait for them.
            joinBad = plan.ok && (endsAt(plan) > 3 || !strcmp(plan.why, "car")) ? 0 : joinBad + (started ? every : 0);
            if (joinBad > 1) joins = false, log("own driver: the way from the grid isn't free (%s)", *plan.why ? plan.why : "none");
        } else if (otherRoad(t, at, nose, gps)) {
            mine = lookFrom(at, nose), plan = think();
            if (lookAlong(at)) plan = think();
        }
        hands.take(plan, line, g_clock);
        hurry.look(plan, mine.v, every);
        if (crafty && !astray && !joins) judge(at);

        // Whether it has to be got out of somewhere first.
        const double d = mine.d;
        const double toGap = t.race && (rescue.on || pose.v < 6) && std::fabs(plan.to) < 12 ? plan.to : 0;  // in a race it gets out towards the way past, not towards the line
        const Vec goes = line.goes(0), aim = line.at(std::fmin(std::fmax(9, std::fabs(d - toGap) * 0.8), line.length() - 4), toGap) - me;
        trouble.now = g_clock, trouble.v = along(), trouble.d = d, trouble.ok = plan.ok;
        trouble.aside = std::atan2(gps::dot(gps::leftOf(goes), nose), gps::dot(goes, nose)), trouble.aim = std::atan2(gps::dot(gps::leftOf(nose), aim), gps::dot(nose, aim));
        trouble.waits = (!strcmp(plan.why, "car") || !strcmp(plan.why, "oncoming")) && !(pose.v < 1.5 && inFront(3.4) == Front::Parked);  // even where that stands only half in its way
        bool car = false;
        trouble.race = t.race;
        trouble.patience = t.race ? 0.8 : pose.v < 1.5 && freeSide(d) != 0 ? 3 : g_clock - hitAt < 20 ? 1.5 : 9;  // who it just ran into doesn't drive on. With a free lane beside it nobody waits for long, and in a race not at all
        trouble.ahead = trouble.behind = 10;  // when it is faster nobody asks
        if (pose.v < 5) {
            double behind = 10, ahead = 10;
            bool one = false;
            const bool known = felt.good && felt.at.x == at.x && felt.at.y == at.y;
            if (known) behind = felt.behind, ahead = felt.ahead, one = felt.car;
            if (known || resolve([&] { one = false, behind = freeAlong(at, nose * -1), ahead = freeAlong(at, nose, -0.1, &one); })) {
                const double gone = gps::dot(pose.at - me, nose);  // since it asked
                trouble.behind = std::fmin(behind + gone, 10), trouble.ahead = std::fmax(ahead - gone, 0), car = one;
            }
        }
        const double front = toOthers(nose), back = toOthers(nose * -1);
        if (front < trouble.ahead) trouble.ahead = front, car = true;
        trouble.behind = std::fmin(trouble.behind, back);
        // Whether there is room to steer past what it stands in front of. Behind a car it waits, as that will go on.
        const double aside2 = std::fabs(plan.to - d), circle = 1 / std::fmax(pilot::Hands::turnsBy(3) * hands.car.turning(3), 0.05);
        const bool close = (pose.v < 2.5 && trouble.ahead < 1.6 && plan.v[pilot::Plan::kTicks] > 2) || (pose.v < 3.5 && trouble.ahead < 9.5 && aside2 > 0.6 && trouble.ahead < 0.8 * std::sqrt(std::fmax(4 * circle * std::fmin(aside2, circle) - aside2 * aside2, 0)));
        trouble.tight = close && (!car || t.race), holdsBack = close && car && trouble.ahead < 2;
        trouble.gets = plan.s[pilot::Plan::kTicks];
        // Its tail swings out to the side that the line isn't on.
        trouble.straight = false;
        if (const double tail = trouble.aim > 0 ? -1 : 1, edge = d + tail * hands.car.width / 2; pose.v < 5)
            for (size_t i = 0; i < 2 && i < slices.size(); i++) trouble.straight |= (slices[i].solid & pilot::cells(std::fmin(edge, edge + tail * 0.7), std::fmax(edge, edge + tail * 0.7))) != 0;
        // Between two parked cars, or a car and a wall.
        bool past = true;  // the way along the road is free from here
        for (const pilot::Other& o : others) past &= std::fabs(o.vs) > 2 || o.s < -1 || o.s > 12 || std::fabs(o.d - d) > (o.width + hands.car.width) / 2 + 0.2;
        if (pose.v > 4 || (past && trouble.ahead > 5)) trouble.between = 0;
        else if (!trouble.between && pose.v < 1.5 && trouble.ahead < 5.5 && trouble.behind < 5.5) trouble.between = freeSide(d);
        trouble.comes = comesFromBehind(nose), trouble.passes = passesBy();
        if (t.race && !started) {
            const bool still = waits();
            if (pose.v < 4 && (still || waited == 0)) return void((rescue.forget(g_clock), anchor = at, anchored = slowSince = g_clock));
            started = true;
            if (waited > 0) log("own driver: %s after %.1f s", g_clock - waited < kGrid ? "the car in front drives off" : "the car in front stands there", g_clock - waited);
        }
        // In a race whoever stands in the way for long is pushed aside, when there is no other way past, or none that it finds: for 6 s, and then not again for 15 s, as he may
        // not budge. (The console, v2.0.122: 17 s behind one car, to and fro.)
        if (!t.race || flatDist(at, slowAt) > 20) slowAt = at, slowSince = g_clock, planner.shove = false;
        if (!planner.shove && t.race && g_clock - slowSince > (wayPast(d) ? 28 : 5) && g_clock > nextShove && trouble.waits && std::fabs(pose.v) < 1.5 && trouble.gets < 8) {
            planner.shove = true, nextShove = g_clock + 21, shoveAt = at;
            if (notes++ < 300) log("own driver: somebody stands in its way at %.0f, %.0f: it pushes past", at.x, at.y);
        } else if (planner.shove && flatDist(at, shoveAt) > 2) nextShove = g_clock + 21, shoveAt = at;  // he gives way
        else if (planner.shove && g_clock > nextShove - 15) planner.shove = false;
        if (planner.shove) rescue.forget(g_clock), trouble.tight = holdsBack = false;
        const bool was = rescue.on;
        if (!planner.shove && rescue.wanted(trouble) && !was && notes++ < 300)
            log("own driver has to get out of something at %.0f, %.0f, %.0f: %.1f m beside the line, %.0f degrees off its way, %.0f m free ahead and %.0f behind, kept by %s", at.x, at.y, at.z, d,
                trouble.aside * 180 / kPi, trouble.ahead, trouble.behind, *plan.why ? plan.why : "nothing"), explainWay(), explainOthers(at), remember(at);
        if (was && !rescue.on && notes++ < 300) log("own driver is back on its way");
        metres += speed * every;
        if (flatDist(at, anchor) > 15) anchor = at, anchored = g_clock;
        if (g_clock - anchored > 40) lost = "it got nowhere";
        if (g_clock > nextSave) save();
    }

    // In a race: what it knows of the bends ahead, of crests, and of who fights it for the next one.
    void craft(const pilot::Me& me) {
        char key[60];
        snprintf(key, sizeof key, g_course >= 0 ? "bends_%016llx_%d" : "bends_%016llx", static_cast<unsigned long long>(model), g_course);
        // A bend that it doesn't know yet, where the others went through faster than it would: their speed, up to 15 % more than thought. After that its own laps count.
        bends.others = [this](const racecraft::Bend& b) {
            double off = 9;
            const double v = theirSpeed(b.at, &off), pace = size_t(b.apex) < line.pace.size() ? line.pace[size_t(b.apex)] : 1;
            return v > 0 && std::fabs(off) < 3.5 ? std::clamp(0.98 * v / std::max(pilot::bendAt(planner.grip, std::fabs(b.turn), hands.car.press) * pace, 1.), 1., 1.15) : 1;
        };
        bends.open(key), bends.into(&line), racecraft::crestsOf(g_route, g_routeZ, &line);
        duel.look(g_clock, line, others, me, planner.grip * hands.car.more(pose.v));
        if (duel.lean != 0) {  // only where there is road for it
            const size_t i = size_t(pose.v / pilot::kSlice);
            const double edge = duel.lean + std::copysign(me.width / 2 + 0.3, duel.lean);
            if (i < slices.size() && slices[i].known && (~slices[i].paved & pilot::cells(std::fmin(edge, 0), std::fmax(edge, 0)))) duel.quit(g_clock), duel.news = nullptr;
        }
        // Behind, it drives nearer to what the car can do; a little at a time, and not right after it hit something.
        const double chase = g_clock - hitAt < (planner.rough ? 1 : 5) ? 0 : std::clamp(double(g_own_chase), planner.rough ? 1. : planner.eager ? 0.5 : 0., 1.);
        planner.chase += std::clamp(chase - planner.chase, -0.05, 0.02);
        planner.push = duel.push, planner.lean = duel.lean;
        if (duel.news && notes++ < 300) log("own driver: %s", duel.news);
    }
    static double theirSpeed(Vec at, double* off) { ghost::Held h; return ghost::g_ghost.speed(at, off); }
    // Got stuck, or hit something that is none of the others: the next time it goes the way of the others there.
    void remember(const Pos& at) {
        if (!crafty || astray || metres < 80) return;
        for (const gps::Other& o : g_others) if (gps::length(o.at - Vec{at.x, at.y}) < 7 && gps::length(o.velocity) > 1.5) return;
        ghost::Held h;
        if (ghost::g_ghost.stuck({at.x, at.y}) && notes++ < 300) log("own driver: keeps in mind that something stands at %.0f, %.0f: the way of the others there, the next time", at.x, at.y);
    }
    // How far it is from the edge of the road on that side, m: below 0 when it is over it.
    double toEdge(double d, double side) const {
        if (slices.empty() || !slices[0].known || side == 0) return 9;
        for (double far = 0; far < 9; far += pilot::kCell) {
            const int c = pilot::kMiddle + int(std::lround((d + side * far) / pilot::kCell));
            if (c < 0 || c >= pilot::kCells || !(slices[0].paved >> c & 1) || (slices[0].solid >> c & 1)) return far - hands.car.width / 2;
        }
        return 9;
    }
    // How far the road goes to its left and to its right (below 0) from the car's middle.
    bool edges(double* to) const {
        if (slices.empty() || !slices[0].known || line.length() < 24 || astray) return false;
        double s = 0, d = 0;
        line.find(pose.at, &s, &d);
        const pilot::Cells free = slices[0].paved & ~slices[0].solid & ~slices[0].maybe;
        const int c = pilot::kMiddle + int(std::lround(d / pilot::kCell));
        if (std::fabs(s) > 5 || c < 1 || c >= pilot::kCells - 1 || !(free >> c & 1)) return false;
        int a = c, b = c;
        while (a > 0 && (free >> (a - 1) & 1)) a--;
        while (b + 1 < pilot::kCells && (free >> (b + 1) & 1)) b++;
        return to[0] = (b - c) * pilot::kCell, to[1] = (a - c) * pilot::kCell, true;
    }
    // And whether the bend that it was in can be taken faster the next time.
    void judge(const Pos& at) {
        double s = 0, d = 0;
        line.find({at.x, at.y}, &s, &d);
        racecraft::Bends::Look l;
        l.v = pose.v, l.turns = pose.turns, l.d = bends.outside() * (d * bends.outside() - std::fmax(plan.to * bends.outside(), 0)), l.slides = std::remainder(pose.nose - pose.course, 2 * kPi), l.grip = planner.grip * hands.car.more(pose.v), l.dt = every, l.room = toEdge(d, bends.outside());
        bool near = false;
        for (const pilot::Other& o : others) near |= std::fabs(o.s) < 9 && std::fabs(o.d - d) < 5;
        l.wall = g_clock - hitAt < every + 0.05 && !near;
        l.spoilt = g_clock - hitAt < 4 || rescue.on || own_feet() || g_clock - nitrousAt < 1 || !strcmp(plan.why, "car") || std::fabs(plan.to) > 3 || !plan.ok;
        if (bends.look(line, l) && notes++ < 300) log("own driver: %s", bends.said);
    }
    // Whether it is about to be carried off the road: over the edge in 0.7 s, and well beside where it was to be by then.
    bool carried() const {
        if (!planner.race || astray || joins || rescue.on || pose.v < 14 || std::fabs(told.steer) < 0.05 || line.length() < 24 || line.p.size() < 9) return false;
        constexpr double kFor = 0.7;
        const double way = pose.course + pose.turns * kFor / 2;
        const Vec then = pose.at + Vec{std::cos(way), std::sin(way)} * (pose.v * kFor);
        double s = 0, d = 0;
        line.find(then, &s, &d);
        size_t k = 0;
        while (k + 1 < plan.s.size() && plan.s[k] < s) k++;
        const double off = d - plan.d[k], side = off > 0 ? 1 : -1;
        const size_t i = size_t(std::fmax(s, 0) / pilot::kSlice);
        if (std::fabs(off) < 1.2 || i >= slices.size() || !slices[i].known) return false;
        const int c = pilot::kMiddle + int(std::lround((d + side * hands.car.width / 2) / pilot::kCell));
        return c < 0 || c >= pilot::kCells || !(slices[i].paved >> c & 1) || (slices[i].solid >> c & 1);
    }
    racecraft::Bends bends;
    racecraft::Duel duel;
    bool crafty = false;  // AutoDrive V in a race
    racecraft::Guard guard;
    wheels::Wheels wheel;  // AutoDrive V
    struct { bool sure = false; double told = 0; } grips;
    // How its wheels turn, on every frame. Whether that is known.
    bool turning(const Trip& t, const Pos& at, double dt, bool odd) {
        const double slides = std::fabs(std::remainder(pose.nose - pose.course, 2 * kPi));
        wheel.look(reinterpret_cast<const uint64_t*>(&t.vehicle), {along(), pose.turns, told.gas, told.brake, !odd && !besideIt(at) && slides < 0.06}, g_clock, dt);
        if (g_clock - grips.told > 30) {
            if (wheel.cuts + wheel.eases && grips.told > 0)
                log("wheels: less gas in %d frames (one spun %.0f%% too fast), less brakes in %d (one was %.0f%% too slow)", wheel.cuts, wheel.worstSpin * 100, wheel.eases, wheel.worstLock * 100);
            grips.told = g_clock, wheel.cuts = wheel.eases = 0, wheel.worstSpin = wheel.worstLock = 0;
        }
        return wheel.sure();
    }

    // The grid may be beside the course (Beach Blast: 26 m, and 57 degrees off its way). It isn't lost there: from the car a curve leads into the course, and it
    // drives along that until it is on it.
    static double endsAt(const pilot::Plan& p) { return p.s[pilot::Plan::kTicks]; }
    void joinCourse(const pilot::Line& now, Vec me, Vec nose) {
        double s = 0, d = 0;
        now.find(me, &s, &d);
        const Vec goes = now.goes(s);
        const double aside = std::fabs(std::atan2(gps::dot(gps::leftOf(goes), nose), gps::dot(goes, nose)));
        if (!started) {
            ramp.clear(), joinBad = 0, startedAt = g_clock;
            if ((joins = std::fabs(d) > 5 && std::fabs(d) < 60 && aside < 2.2)) {
                double straightest = 1e9;
                for (double ahead = std::fmax(1.2 * std::fabs(d), 18); ahead < std::fmin(3.5 * std::fabs(d) + 30, now.length() - 60); ahead += 6) {
                    const Vec to = now.at(s + ahead, 0), way = now.goes(s + ahead);
                    const double pull = 1.1 * gps::length(to - me);
                    std::vector<Vec> c{me - nose * 30};
                    for (int i = 0; i <= 24; i++) {
                        const double x = i / 24., x2 = x * x, x3 = x2 * x;
                        c.push_back(me * (2 * x3 - 3 * x2 + 1) + nose * (pull * (x3 - 2 * x2 + x)) + to * (3 * x2 - 2 * x3) + way * (pull * (x3 - x2)));
                    }
                    double worst = 0;
                    for (size_t i = 2; i + 1 < c.size(); i++) {
                        const Vec in = c[i] - c[i - 1], out = c[i + 1] - c[i];
                        worst = std::fmax(worst, std::fabs(std::atan2(gps::dot(gps::leftOf(in), out), gps::dot(in, out))) / std::fmax(gps::length(out), 0.1));
                    }
                    // The shortest that can be driven at a pace; a little straighter isn't worth more metres.
                    if (worst < 0.8 * straightest) {
                        straightest = worst, ramp = c;
                        for (double k = s + ahead + 6; k < now.length(); k += 6) ramp.push_back(now.at(k, 0));
                    }
                    if (straightest < 0.03) break;
                }
                joins = !ramp.empty();
            }
        } else if (joins && ((std::fabs(d) < 2.5 && aside < 0.3) || g_clock - startedAt > 15)) {
            joins = false;
            if (notes++ < 300) log("own driver: from the grid onto the course in %.1f s", g_clock - startedAt);
        }
        if (!joins) return;
        pilot::Line in;
        in.set(ramp, me, nose, 420);
        if (in.length() < 60) joins = false;
        else line = in;
    }

    // Everything that a plan on `line` needs: what stands along it, and who drives there.
    pilot::Me lookFrom(const Pos& at, Vec) {
        scan(at);
        double s = 0, d = 0;
        line.find({at.x, at.y}, &s, &d);
        const Vec goes = line.goes(0), moves{std::cos(pose.course), std::sin(pose.course)};
        const double v = std::fmax(along(), 0);
        pilot::Me mine{d, gps::dot(gps::leftOf(goes), moves) * v, v, hands.car.length, hands.car.width};
        seeOthers(mine);
        return mine;
    }
    pilot::Plan planOn(pilot::Planner& by, const pilot::Me& mine, const Trip& t) {
        // Along a road that it didn't mean to take it isn't in such a hurry, as the new way may turn off soon.
        const bool slow = tries || (astray && g_clock - strayedAt > 2);
        if (turnsBack && !tries) return by.plan(hands.car, line, slices, others, mine, known, oncoming, 0, std::fmax(mine.v - 2.5, 1), hurry.is);
        return by.plan(hands.car, line, slices, others, mine, known, oncoming, slow ? 0 : t.race ? 1e9 : t.roadLeft - 14, slow ? std::fmax(kStrayV, mine.v - 1) : 4, hurry.is);
    }

    // ---- When it is on another road than the GPS line ----

    bool astray = false;  // it follows the road that it is on, and not the GPS line

    // Whether it changes from the one to the other now. It leaves the GPS line where that can't be reached any more: behind the barrier of an exit ramp, or past
    // a turn that it missed. Backing up on a road costs more than going on until the game has a new way from there, as a driver would.
    bool otherRoad(const Trip& t, const Pos& at, Vec nose, bool gps) {
        const Vec me{at.x, at.y};
        const auto endOf = [](const pilot::Plan& p) { return p.s[pilot::Plan::kTicks]; };
        // A plan along the other line, as if it had changed already.
        const auto test = [&](const pilot::Line& to, pilot::Plan* is, pilot::Me* mine) {
            line = to, tries = true, oncoming = 1e9;
            *mine = lookFrom(at, nose), *is = planOn(trial, *mine, t), tries = false, trial.forget();
        };
        double s = 0, d = 0;
        if (gps) byGps.find(me, &s, &d);
        const Vec goes = gps ? byGps.goes(0) : nose;
        const double aside = std::fabs(std::atan2(gps::dot(gps::leftOf(goes), nose), gps::dot(goes, nose)));
        const pilot::Line was = line;
        const double wasOncoming = oncoming, wasSeen = oncomingSeen;
        pilot::Plan is;
        pilot::Me mine;
        if (!astray) {
            const bool blocked = !plan.ok || (plan.v[pilot::Plan::kTicks] < 7 && (!strcmp(plan.why, "solid") || !strcmp(plan.why, "narrow") || !*plan.why));
            // Or it is much too fast for a turn that the line takes, as that was only just put there.
            const auto tooFast = [&](const pilot::Line& way) {
                for (double ahead = 6; ahead < std::fmin(130, way.length()); ahead += 6)
                    if (pose.v * pose.v > 1.6 * hands.car.holds / std::fmax(std::fabs(way.bend(ahead)), 1e-4) + 1.7 * hands.car.brakes * ahead) return true;
                return false;
            };
            const bool late = gps && pose.v > 12 && tooFast(byGps);
            const bool off = late || std::fabs(d) > 14 || (aside > 1.1 && (aside < 2 || pose.v > 8)), waits = pose.v < 3 && !strcmp(plan.why, "car"), wants = gps && ((blocked && std::fabs(d) > 4) || off || waits);
            wantsFor = wants ? wantsFor + every : 0;
            if (!wants) far.on = false;
            if (wantsFor < (waits ? 1.2 : 0.25) || g_clock < nextStray) return false;
            pilot::Line other;
            if (!freshRoad(t, at, me, nose, &other)) return false;
            nextStray = g_clock + 0.4;
            if (other.length() < 36 || (late && tooFast(other))) return false;
            test(other, &is, &mine);
            // From a stand it may take a moment until there is a way out; at speed the other road has to be better right away.
            if ((is.ok && endOf(is) > endOf(plan) + (waits ? 25 : 10)) || (off && pose.v > 3 && is.ok) || (rescue.on && is.ok && endOf(is) > endOf(plan) + 10)) {
                return goStray(d, aside, plan.ok ? "the other way is better" : "no way back to it"), true;
            }
            line = was, oncoming = wasOncoming, oncomingSeen = wasSeen;
            return lookFrom(at, nose), false;
        }
        // It took the road for going another way than it does: from the car once more.
        badFor = !plan.ok || (plan.v[pilot::Plan::kTicks] < 3 && strcmp(plan.why, "car") && strcmp(plan.why, "oncoming") && !side.ends) ? badFor + every : 0;
        if (badFor == 0 && far.fresh) far.on = false;
        const side_road::Road old = side;
        if (pilot::Line other; badFor > 0.25 && freshRoad(t, at, me, nose, &other)) {
            badFor = -0.4;
            if (other.length() >= 36) {
                test(other, &is, &mine);
                if (is.ok && endOf(is) > endOf(plan) + 5) return planner.forget(), true;
                line = was, oncoming = wasOncoming, oncomingSeen = wasSeen, lookFrom(at, nose);
            }
            side = old;
        }
        const double left = side.ahead(me);
        const char* over = nullptr;
        if (side.ends && left < 14 + pose.v) over = "this road ends";
        if (g_clock - strayedAt > 90) over = "there was no new way for too long";
        // The new way leads back the way it came: then it has to turn round. It slows down in its lane for that, and the rest is what Rescue does.
        if (gps && g_clock - strayedAt > 1) backwards = aside > 2 && std::fabs(d) < 15 ? backwards + every : aside < 1.2 ? 0 : backwards;
        turnsBack = backwards > 2.5;
        if (turnsBack && gps && pose.v < 3.5) over = "the way goes back";
        if (over) {
            astray = turnsBack = false, nextStray = g_clock + 25, planner.forget();
            if (gps) line = byGps, oncoming = 1e9;
            if (notes++ < 300) log("own driver: %s after %.0f s and %.0f m, so it gets back to the GPS line, which is %.0f m beside it", over, g_clock - strayedAt, metres - strayFrom, d);
            return gps;
        }
        if (!gps || turnsBack || std::fabs(d) > 6 || aside > 0.6 || g_clock < nextTest) return goodFor = std::fabs(d) > 6 || !gps ? 0 : goodFor, false;
        nextTest = g_clock + 0.15;
        test(byGps, &is, &mine);
        goodFor = is.ok && endOf(is) > 0.8 * endOf(plan) - 3 ? goodFor + std::fmax(0.2, every) : 0;
        if (goodFor >= 0.6) {
            astray = false, wantsFor = 0, nextStray = g_clock + 1, planner.forget();
            if (notes++ < 300) log("own driver: back on the GPS line after %.0f s and %.0f m", g_clock - strayedAt, metres - strayFrom);
            return true;
        }
        line = was, oncoming = wasOncoming, oncomingSeen = wasSeen;
        return lookFrom(at, nose), false;
    }

    void goStray(double d, double aside, const char* why) {
        astray = true, strayedAt = g_clock, strayFrom = metres, goodFor = backwards = 0, turnsBack = false, oncoming = 1e9, planner.forget(), rescue.forget(g_clock);
        if (notes++ < 300) log("own driver: off the GPS line's road, %.1f m beside it and %.0f degrees off its way (%s), so it goes on along this one until there is a new way", d, aside * 180 / kPi, why);
    }

    // The line along the road that it is on takes some fifty frames to find, as each step leads to the next. The console has 25 a second, so nobody waits for that:
    // it goes on between the frames (goOn), a few steps at a time, and is there when it is there.
    struct RoadLook {
        Job job;
        side_road::Road now;
        Vec me;
        int steps = 0, rounds = 0;
        bool on = false, fresh = false, done = false;  // `fresh`: from the car once more, and not further along the one that it is on
    } far;
    void lookFar(const side_road::Road& from, Vec me, int steps, bool fresh) { far = RoadLook(), far.now = from, far.me = me, far.steps = steps, far.on = true, far.fresh = fresh; }
    void goOnFar() {
        if (!far.on || far.done || !far.job.wants.empty()) return;
        const side_road::Eyes eyes{
            [](Vec p, double about, double* z) { return loadedGround(p.x, p.y, about + 2, z) && *z > about - 1.8 && !underWater(p.x, p.y, *z); },
            [this](Vec p, double z) { return onRoad(p.x, p.y, z); },
            [this](Vec a, double za, Vec b, double zb) { return solidBetween(vehicle, {a.x, a.y, za + kBumper + 0.1}, {b.x, b.y, zb + kBumper + 0.1}); }};
        side_road::Road now = far.now;
        const int some = std::min(far.steps, 2);
        far.job.begin(), g_job = &far.job;
        now.look(eyes, far.me, some);
        g_job = nullptr;
        if (!far.job.wants.empty()) {
            if (++far.rounds >= 24) far.done = true, far.job = Job();  // so far, then
            return;
        }
        far.now = now, far.steps -= some, far.rounds = 0, far.job = Job();
        far.done = far.steps <= 0 || now.ends;
    }
    // From the car: true once that is known. Then `other` is the line along it, or none.
    bool freshRoad(const Trip& t, const Pos& at, Vec me, Vec nose, pilot::Line* other) {
        if (!far.on || !far.fresh) {
            side_road::Road from;
            from.begin(me, pose.v > 3 ? Vec{std::cos(pose.course), std::sin(pose.course)} : nose, std::fabs(groundZ - at.z) < 2 ? groundZ : at.z - 0.5, {t.wp.x, t.wp.y});
            lookFar(from, me, 14, true);
        }
        if (!far.done) return false;
        far.on = false, side = far.now, *other = alongSide(me, nose);
        double s = 0, d = 0;
        if (other->length() >= 24 && (other->find(me, &s, &d), std::fabs(d) > 4)) *other = {};  // it went elsewhere meanwhile
        return true;
    }
    pilot::Line alongSide(Vec me, Vec nose) const {
        pilot::Line line;
        line.set(side.p, me, pose.v > 3 ? Vec{std::cos(pose.course), std::sin(pose.course)} : nose, side_road::kSees);
        return line;
    }

    // On which side of the car there is room for it: 1 for the left, -1 for the right, and 0 for none.
    // Whether there is room for it beside those who stand in front of it, on the course's road
    bool wayPast(double d) const {
        const double half = hands.car.width / 2;
        for (double to = d - 9; to <= d + 9; to += 0.5) {
            const pilot::Cells mine = pilot::cells(to - half, to + half);
            bool free = true;
            for (size_t i = 0; i < 4 && i < slices.size(); i++) free &= !(slices[i].solid & mine);
            for (const pilot::Other& o : others) free &= std::fabs(o.vs) > 2 || o.s < -5 || o.s > 20 || std::fabs(o.d - to) > o.width / 2 + half + 0.2;
            if (free) return true;
        }
        return false;
    }
    double freeSide(double d) const {
        for (const double side : {d <= 0.5 ? 1. : -1., d <= 0.5 ? -1. : 1.}) {
            const double to = d + side * 3.2, half = hands.car.width / 2;
            bool free = true;
            for (size_t i = 0; i < 3 && i < slices.size(); i++) free &= !(slices[i].solid & pilot::cells(to - half, to + half));
            for (const pilot::Other& o : others) free &= std::fabs(o.vs) > 2 || o.s < -5 || o.s > 14 || std::fabs(o.d - to) > o.width / 2 + half + 0.1;
            if (free) return side;
        }
        return 0;
    }

    // m to the next other vehicle in front of the car or behind it.
    double toOthers(Vec way) const {
        double least = 99;
        for (const gps::Other& o : g_others) {
            const Vec to = o.at - pose.at, nose = gps::length(o.nose) > 0 ? o.nose : way;
            const double along = gps::dot(to, way), turned = std::fabs(gps::dot(nose, way)), across = std::sqrt(std::fmax(1 - turned * turned, 0));
            const double length = o.length * turned + o.width * across, width = o.width * turned + o.length * across;
            if (along > 0 && std::fabs(gps::dot(to, gps::leftOf(way))) < (width + hands.car.width) / 2 + 0.2) least = std::fmin(least, std::fmax(along - (length + hands.car.length) / 2, 0));
        }
        return least;
    }

    // s until somebody who comes from behind would be where the car backs up to; 0 when he is there.
    double comesFromBehind(Vec nose) const {
        double least = 99;
        for (const gps::Other& o : g_others) {
            const double v = gps::length(o.velocity);
            if (v < 1.5 || gps::dot(o.velocity, nose) < 0.5 * v) continue;
            // Where its own way passes the place that the car would back up to.
            const Vec to = pose.at - nose * (hands.car.length / 2 + 3) - o.at, goes = o.velocity * (1 / v);
            const double left = gps::dot(to, goes), beside = std::fabs(gps::dot(to, gps::leftOf(goes)));
            if (left < 0 || beside > (o.width + hands.car.width) / 2 + 0.7) continue;
            least = std::fmin(least, std::fmax(left - o.length / 2 - 3, 0) / v);
        }
        return least;
    }

    // s until somebody drives past within a car's turning circle.
    double passesBy() const {
        double least = 99;
        for (const gps::Other& o : g_others) {
            const Vec to = o.at - pose.at;
            const double v2 = gps::dot(o.velocity, o.velocity);
            if (v2 < 9) continue;
            const double when = -gps::dot(to, o.velocity) / v2;  // it is nearest then
            if (when > -0.3 && gps::length(to + o.velocity * when) < 9) least = std::fmin(least, std::fmax(when, 0));
        }
        return least;
    }

    st_car stick = {};
    double stickSaid = 0;
    // On every frame at the wheel and the pedals. `stop`: the trip is over, and it only has to come to a stop.
    void drive(const Trip& t, double dt, bool boosted, bool stop) {
        if (!on && !probing) return;
        Pos at;
        if (!coords(t.vehicle, &at)) return letGo("the car is gone");
        readPose(t.vehicle, at);
        if (probing) return probe(at, dt);
        compare(dt);
        noteHit(at, dt);
        const bool odd = boosted || g_clock - hitAt < 1 || !onWheels();
        trouble.now = g_clock, trouble.v = along();
        bool holds = false;
        const bool blind = stop || !hands.has(g_clock);
        if (blind) told = {0, 0, stop ? 0.6 : 0.4}, holds = pose.v < 0.7;
        else if (t.race && !started) told = waits() ? pilot::Pedals{0, 0, 0.5} : pilot::Pedals{0, 1, 0};
        else if (rescue.on) told = rescue.look(trouble, dt);
        else if (along() < -0.5) told = {0, 0, 0.6};
        else if (trouble.tight || holdsBack) told = {0, 0, 0.4};
        else told = hands.look(pose, planner.grip * hands.car.more(pose.v) * std::fmax(line.gained(0) * line.gained(0), 1), dt, odd || besideIt(at)), holds = pose.v < 0.7 && hands.wantsSpeed < 0.7;
        guard.look(crafty && !blind && carried(), dt);
        if (!blind && !rescue.on && started) guard.onto(&told);
        grips.sure = t.craft && turning(t, at, dt, odd);
        if (grips.sure && !holds) told.gas *= wheel.gas, told.brake *= wheel.brake;
        if (holds) told = {0, 0, 0.3};
        // Semi Auto Drive: with a trigger the player's foot is on that pedal and this goes on steering; with the stick the car is theirs at once.
        const int feet = own_feet();
        if (feet == 3) return told = {}, g_controls.letGo(vehicle);
        if (feet) told.gas = feet == 1 ? 1 : 0, told.brake = feet == 2 ? 0.8 : 0, holds = false;
        if (!g_controls.tell(vehicle, told, holds)) return blame("the controls can't be told anything", false);
        const bool rolls = !blind && !rescue.on && g_frame.wheels && forward > 1.5 && g_clock - hitAt > 0.3;
        const double x = std::fmin(pose.v / 20, 1), times = g_frame.onRoad ? g_own_grip : g_own_dirt;
        const double sticks = st_press(&stick, g_own_stick, g_frame.wheels, forward > 0.8 * pose.v ? float(pose.v) : 0, g_frame.velocity.z, g_clock);
        const double presses = !blind && !rescue.on && g_clock - hitAt > 0.5 ? sticks : 0;
        if (g_clock - stickSaid > 60) {
            if (stick.frames && stickSaid > 0 && notes++ < 300) log("own driver: stick to ground: pressed in %d frames in the last minute, %.1f m/s2 at most; off its wheels %d times", stick.frames, double(stick.most), stick.hops);
            stickSaid = g_clock, stick.frames = stick.hops = 0, stick.most = 0;
        }
        g_controls.press((rolls ? std::clamp(times - 1, 0., 2.) * 9.81 * x * x : 0) + presses, rolls && pose.v > 3 ? hands.car.stops * pilot::brakesGive(told.brake) : 0);
        watchAnswers(dt, odd || blind);
        if (!stop) stopFrom = -1;
        else if (stopFrom < 0) stopFrom = g_clock, stopSpeed = pose.v;
    }
    bool stopsBadly(double speed) const { return stopFrom >= 0 && g_clock - stopFrom > 1.2 && speed > 3 && speed > stopSpeed - 2.5; }

    // On the grid: what it tells the car is not held back by the countdown, so with somebody close in front it waits until they go. (The user's log of v2.0.119: into the
    // car in front before the start, 8 s lost.)
    bool waits() {
        if (pose.v > 4) return false;
        const Vec nose{std::cos(pose.nose), std::sin(pose.nose)};
        bool stands = false;
        for (const gps::Other& o : g_others) {
            const Vec to = o.at - pose.at;
            const double along = gps::dot(to, nose);
            stands |= along > 0 && along - (o.length + hands.car.length) / 2 < 7 && std::fabs(gps::dot(to, gps::leftOf(nose))) < (o.width + hands.car.width) / 2 + 0.2 && gps::length(o.velocity) < 0.8;
        }
        if (stands && waited == 0) waited = g_clock, log("own driver: waits on the grid for the car in front");
        return stands && g_clock - waited < kGrid;
    }
    static constexpr double kGrid = 9;
    double waited = 0;  // since when

    // When Speed 4 ends, or the trip.
    void letGo(const char* why) {
        g_controls.letGo(vehicle);
        if (!on && !probing) return;
        if (on && notes++ < 300) {
            log("own driver off after %.0f s and %.0f m, at %.0f km/h: %s", g_clock - since, metres, pose.v * 3.6, why);
            if (frames > 30) log("  the wheel read what it was told on %.0f%% of %d frames, the gas on %.0f%%, the brakes on %.0f%%", 100. * same[0] / frames, frames, 100. * same[1] / frames, 100. * same[2] / frames);
        }
        if (on) save();
        if (probing) g_controls.way = 0;
        on = probing = astray = turnsBack = holdsBack = false, wantsFor = badFor = goodFor = backwards = nextStray = 0, trouble.tight = false, trouble.between = 0, told = {}, owes = true, planner.forget(), rescue.forget(g_clock);
    }

    // A clear road ahead and the car straight on it: good for nitrous. Once lit it is held down as long as there is speed to gain and nothing to brake or to turn
    // hard for: a short press gains next to nothing.
    bool boosts() {
        const bool eager = planner.eager, may = on && !rescue.on && plan.ok && told.brake < 0.02 && g_clock - hitAt > 1;
        // Only the next seconds count: further on it always slows down in its plan, as it hasn't seen the road there yet.
        const auto gains = [&](double seconds) { double most = 0; for (int k = 0; k * pilot::Plan::kTick <= seconds; k++) most = std::fmax(most, plan.v[size_t(k)]); return most - pose.v; };
        const auto brakes = [&](double seconds) { double most = 0; for (int k = 0; (k + 1) * pilot::Plan::kTick <= seconds; k++) most = std::fmax(most, (plan.v[size_t(k)] - plan.v[size_t(k) + 1]) / pilot::Plan::kTick); return most; };
        if (boosting) {
            // The car goes faster than the plan knew it could, so there is nothing to gain in it for a moment: that alone put it out every 0.4 s (the console, v2.0.121)
            const bool must = !may || std::fabs(told.steer) > 0.35 || brakes(1.2) > 3, good = told.gas > 0.3 && std::fabs(told.steer) < 0.25 && gains(2) > 0.5 && brakes(1.2) < 1.5;
            if (good) boostGood = g_clock;
            boosting = !must && g_clock - boostGood < 0.5;
            if (!boosting) boostRest = g_clock + 0.6;
        } else if (g_clock < boostRest) return false;
        else boosting = may && told.gas > 0.9 && std::fabs(told.steer) < (eager ? 0.18 : 0.1) && gains(3) > (eager ? 3 : 5) && brakes(eager ? 1.8 : 2.4) < 1 && pose.v > kBoostFrom, boostGood = g_clock;
        return boosting;
    }
    bool boosting = false;
    double boostGood = 0, boostRest = 0;

    // For the log, when something went wrong.
    void explain() const {
        double s = 0, d = 0;
        if (line.p.size() > 2) line.find(pose.at, &s, &d);
        log("  own driver: %.1f m beside the line, on its way to %.1f m, kept down by %s, plan %s, %.1f m off it, wants %.0f km/h; steering %.2f, gas %.2f, brakes %.2f; the road |%s|%s", d, plan.to,
            *plan.why ? plan.why : "nothing", plan.ok ? "good" : "bad", hands.off, hands.wantsSpeed * 3.6, told.steer, told.gas, told.brake, across(0).c_str(), across(int(pose.v / pilot::kSlice)).c_str());
    }

    std::string across(int slice) const { return drawn(size_t(slice) < slices.size() ? slices[size_t(slice)] : pilot::Slice()); }
    double comesFrom() const { return oncoming; }  // m to the left of the line, from where on others come towards the car
    double hurries() const { return hurry.is; }

    void newTrip() {
        lost = quits = nullptr, blames = alarms = 0, asked = g_clock, stopFrom = -1;
        if (!g_controls.way) failed = false, trying = tried = 0, std::fill(std::begin(failures), std::end(failures), 0);  // another try: the last time may have been unlucky
    }
    void newSpeed() { quits = nullptr, asked = g_clock; }

private:
    static constexpr double kSees = 220, kAcross = 15.5;  // m ahead, and to each side

    Vehicle vehicle;
    uint64_t model = 0;
    bool isCar = false, failed = false;
    pilot::Planner planner;
    pilot::Planner trial;       // for a look at the other road
    pilot::Line line, byGps;    // what it drives along, and the GPS line
    side_road::Road side;
    static constexpr double kStrayV = 27;  // m/s along another road at most
    bool tries = false, holdsBack = false, turnsBack = false;
    double wantsFor = 0, badFor = 0, goodFor = 0, backwards = 0, strayedAt = -99, strayFrom = 0, nextStray = 0, nextTest = 0;
    pilot::Pose pose;
    pilot::Hurry hurry;
    double every = 0.1, thoughtAt = 0;  // s since the last look around, and when that was
    pilot::Rescue::Look trouble;
    pilot::Feel feel;  // for others' driving
    std::vector<pilot::Slice> slices;
    std::vector<pilot::Other> others;
    double known = 0, oncoming = 1e9, oncomingSeen = -99, lineSeen = -99, gpsSeen = -99;
    std::deque<std::pair<double, double>> speeds;  // when, and m/s: the last tenth of a second
    double since = 0, metres = 0, nextSave = 0, watched = 0, hitAt = -9, stoodAt = -9, lastV = 0, anchored = 0, slowSince = 0, nextShove = 0, stopFrom = -1, stopSpeed = 0, nitrousAt = -99, wheelsAt = -99, nextWhy = 0;
    bool wheelsKnown = false;
    Pos anchor, slowAt, shoveAt;
    int notes = 0;

    // What was seen across the road at one place of it. A single look can be wrong: something that the game doesn't name may just have driven there. So it looks
    // again, and what counts is what two of the last three looks saw.
    struct Scan {
        Vec at, goes;
        double z = 0, when = 0, first = 0;  // when it looked last, and for the first time
        double from = 0;                    // m from the car the last time
        int looks = 0, number = 0;
        pilot::Slice is;
        pilot::Cells saw[3] = {};           // the last looks, the newest first
        const char* what = "";              // for the log: what stood there
        bool sure() const { return looks > 1 && saw[0] == saw[1]; }
    };
    struct Found { Vec at; double first, when; const char* what; bool sure; };
    std::vector<Scan> scans;
    std::vector<Found> found;  // what stands on the car's way in between

    bool mine() const { return isCar; }
    double along() const { return forward; }  // m/s the way its nose points: below 0 backwards
    double forward = 0;

    void begin(const Trip& t, double d) {
        on = true, owes = false, proven = g_controls.way, nextShove = 0, since = anchored = slowSince = g_clock, metres = 0, frames = 0, noBrakes = strays = 0, hitAt = stoodAt = -9, lastV = pose.v, coords(t.vehicle, &anchor);
        same[0] = same[1] = same[2] = 0, hands.start(), rescue.forget(g_clock), hurry.is = 0, lost = nullptr;
        g_clearTasks = true;
        if (notes++ < 300) log("own driver on at %.0f km/h, %.1f m beside the GPS line: %s", pose.v * 3.6, d, g_controls.name(g_controls.way));
    }

    // ---- The car ----

    // Somebody has driven this model before. With more grip than it was built with it is kept as another car: what is learned there is not true for this one.
    int fitted = 0;  // the grip that was added, in halves
    void keyFor(char (&key)[40]) const { snprintf(key, sizeof key, fitted ? "car_%016llx_%d" : "car_%016llx", static_cast<unsigned long long>(model), fitted); }
    void fit(pilot::Car* car) {
        car->press = g_own_push ? pilot::Car::kPress * std::clamp(g_own_grip - 1., 0., 2.) : 0;
        car->stops = g_own_push ? 2 * std::clamp(g_own_stops - 1., 0., 2.) : 0;
    }
    int fits() const { return g_own_push ? int(std::lround(2 * std::clamp(g_own_grip - 1., 0., 2.))) : 0; }
    bool recall(pilot::Car* car) {
        char key[40], text[160] = "";
        double n[7] = {};
        fitted = fits(), fit(car);
        for (const int once : {fitted, 0}) {
            const int is = fitted;
            fitted = once, keyFor(key), fitted = is;
            GetPrivateProfileStringA("", key, "", text, sizeof text, g_ini);
            if (sscanf(text, "%lf %lf %lf %lf %lf %lf %lf", n, n + 1, n + 2, n + 3, n + 4, n + 5, n + 6) != 7 || !std::all_of(n, n + 7, [](double x) { return std::isfinite(x) && x > 0.1 && x < 30; })) continue;
            for (int i = 0; i < pilot::Car::kAt; i++) car->knows(i, std::clamp(n[i], 0.3, 3.));
            car->holds = std::clamp(n[4], 5., car->most), car->brakes = std::clamp(n[5], 4., 18.), car->pulls = std::clamp(n[6], 0.15, 3.2);
            return true;
        }
        return false;
    }

    void getIn(const Vehicle& v) {
        letGo("another car");
        if (watched > 0 || metres > 0) save();
        wheel.newCar(), grips.sure = false;
        vehicle = v, model = modelOf(v), scans.clear(), found.clear(), jobs.clear(), feel.forget(), watched = metres = 0;
        const Size size = sizeOfCar(v);
        isCar = !size.measured || size.width > 1.35;  // two wheels lean
        pilot::Car car;
        car.length = size.measured ? size.length : 5.4, car.width = size.measured ? size.width : 2.1;
        const double falls = size.measured ? 9.8 * size.width / (0.8 * size.height) : 14;  // m/s2 across that tips it over
        car.most = std::clamp(1.15 * falls, 7., 26.), car.holds = std::fmin(car.holds, 0.9 * car.most);
        const double top = topSpeedOf(v);
        if (sane(top) && top > 10) car.guess(top);
        const bool knows = recall(&car);
        g_ridesNarrow = car.width < 1.2 && car.length < 3, hands.car = car, sharper = 1;
        if (notes++ < 300)
            log("car %016llx, %.1f m long, %.1f m wide, %.1f m high%s; %s", static_cast<unsigned long long>(model), car.length, car.width, size.height, size.measured ? "" : " (a guess: the game doesn't say)",
                !isCar ? "the own driver leaves two wheels to the game's" : knows ? "how it handles is known from before" : "how it handles isn't known yet");
    }

    void save() {
        nextSave = g_clock + 30, bends.close();
        if (metres + watched < 300) return;
        const pilot::Car& c = hands.car;
        char key[40], text[160], was[160] = "";
        keyFor(key);
        snprintf(text, sizeof text, "%.2f %.2f %.2f %.2f %.1f %.1f %.2f", c.turns[0], c.turns[1], c.turns[2], c.turns[3], c.holds, c.brakes, c.pulls);
        GetPrivateProfileStringA("", key, "", was, sizeof was, g_ini);
        if (!strcmp(was, text)) return;
        WritePrivateProfileStringA("", key, text, g_ini);
        if (notes++ < 300)
            log("this car so far, from %s driving: it turns %.2f/%.2f/%.2f/%.2f, holds %.0f m/s2, brakes with %.0f, pulls %.2f", "its own", c.turns[0], c.turns[1], c.turns[2],
                c.turns[3], c.holds, c.brakes, c.pulls);
    }

    void readPose(const Vehicle& v, const Pos& at) {
        const Vector3 m = g_frame.velocity, r{0, 0, g_frame.turns};
        const Vec nose = facing(v);
        pose.at = {at.x, at.y}, pose.v = std::hypot(m.x, m.y), pose.nose = std::atan2(nose.y, nose.x);
        forward = gps::dot({m.x, m.y}, nose);
        pose.course = pose.v > 2 ? std::atan2(m.y, m.x) : pose.nose, pose.turns = sane(r.z) ? r.z : 0;
    }

    // Whether all of its wheels are on the ground. It isn't known for sure that the game says so for every car: if it never does, that isn't believed.
    bool onWheels() {
        const bool says = g_frame.wheels;
        if (says) wheelsAt = g_clock, wheelsKnown = true;
        return says || !wheelsKnown || g_clock - wheelsAt > 3;
    }

    // Whether it is off the road, where a car holds less than it does anywhere else: nothing is learned from that.
    bool besideIt(const Pos& at) {
        (void)at;
        return !g_frame.onRoad;
    }

    // On every frame. No brakes slow a car down like that.
    void noteHit(const Pos& at, double dt) {
        // Over a tenth of a second and more: in a single frame the speed can jump by 5 km/h while the car only brakes. And more than its brakes can do in that time.
        lastV = pose.v, speeds.push_back({g_clock, pose.v});
        while (speeds.size() > 2 && g_clock - speeds[1].first >= 0.1) speeds.pop_front();
        const double over = g_clock - speeds.front().first, gone = speeds.front().second - pose.v;
        if (dt <= 0 || over > 0.4 || gone < (told.brake > 0.05 ? 1.8 : 1.2) + (1.25 * pilot::brakesGive(told.brake) * (hands.car.brakes + hands.car.stops) + 3) * over) return;
        const bool again = g_clock - hitAt < 1;
        hitAt = g_clock, speeds.clear();
        if (pose.v < 5) stoodAt = g_clock;
        if (again || notes++ >= 300) return;
        log("hit something at %.0f, %.0f, %.0f: from %.0f to %.0f km/h", at.x, at.y, at.z, (pose.v + gone) * 3.6, pose.v * 3.6);
        explain(), explainOthers(at), remember(at);
    }

    // ---- Whether the car does what it is told ----

    int frames = 0, same[3] = {}, blames = 0;
    double noBrakes = 0, strays = 0;

    // Before the controls are told anything new: whether they read what they were told on the last frame.
    void compare(double dt) {
        const double steer = g_controls.flip * told.steer;
        // The game turns the front wheels a little less than it is told when the car is fast, and against a slide. In the recorded drives that was up to half of what
        // it was told and once the angle of the slide, which looked like a wheel that doesn't answer in long bends at 150 km/h.
        const double odds = 0.04 + 0.5 * std::fabs(steer) + 1.3 * std::fmin(std::fabs(std::remainder(pose.nose - pose.course, 2 * kPi)), 0.1);
        const bool steers = std::fabs(g_frame.steer - steer) < (pose.v > 8 ? odds : 0.04), gas = std::fabs(g_frame.gas - told.gas) < 0.06, brakes = std::fabs(g_frame.brake - told.brake) < 0.06;
        const double some = std::fmin(1, dt / 0.7);
        frames++, same[0] += steers, same[1] += gas, same[2] += brakes, obeys[0] += (steers - obeys[0]) * some, obeys[1] += ((gas && brakes) - obeys[1]) * some;
    }

    void watchAnswers(double dt, bool odd) {
        if (rescue.on || odd) return void(noBrakes = strays = 0);
        // The surest sign: the wheel or the pedals read something else than they are told, and they did read it before.
        for (const int i : {0, 1}) {
            read[i] |= frames > 60 && obeys[i] > 0.95;
            if (read[i] && obeys[i] < 0.15) return blame(i ? "the pedals don't read what they are told any more" : "the wheel doesn't read what it is told any more", false);
        }
        noBrakes = told.brake > 0.5 && pose.v > 8 && hands.feel.gained() > -1.5 ? noBrakes + dt : 0;
        strays = hands.feel.strays > 0.6 && pose.v > 8 ? strays + dt : 0;
        if (noBrakes > 0.7) return blame("the brakes don't answer", obeys[1] > 0.8);
        if (strays > 1.5) return blame("the car doesn't go where it is steered", obeys[0] > 0.8);
    }
    // For how much of the last moments the controls read what they were told.
    double obeys[2] = {1, 1};  // the wheel, and the pedals
    bool read[2] = {};         // they did at some time

    // The way that the controls are told doesn't work after all, or so it seems. As long as they read what they are told, it isn't that: then it keeps the car,
    // as a test needs a straight road, and until there is one the game's driver would have it.
    void blame(const char* why, bool reads) {
        explain();
        const int way = g_controls.way;
        noBrakes = strays = 0;
        if (proven == way && reads && ++alarms <= 5) {
            hands.feel.strays = 0;
            return log("own driver: %s, but the controls read what they are told, so it goes on", why);
        }
        const bool once = proven == way && blames == 0;
        log("own driver: %s. The way was: %s. It is %s", why, g_controls.name(way), once ? "tried once more" : "tested again");
        letGo(why);
        blames++, obeys[0] = obeys[1] = 1, read[0] = read[1] = false;
        if (once) return;
        g_controls.way = 0, trying = way, again = 0;
        if (blames >= 3) tried |= 1 << way, nextWay();
    }

    // ---- Finding out how to tell them ----

    bool probing = false;
    const char* notGood = nullptr;  // why this is no place for a test
    int proven = 0, alarms = 0;  // the way that has been seen to work, and how often that was in doubt on this trip
    int trying = 0, tried = 0, spoiled = 0, again = 0, failures[Controls::kWays] = {};
    double probeFrom = 0, goodSince = -1, gives = 0, asked = 0, longest = 0;
    bool shown[2] = {};
    std::string trace;
    Vec probeAt, probeGoes;
    struct Sum {
        double steer = 0, gas = 0, brake = 0, turns = 0, v0 = -1, v1 = 0, t0 = 0, t1 = 0;
        int n = 0, m = 0;
        double gains() const { return t1 - t0 > 0.05 ? (v1 - v0) / (t1 - t0) : 0; }
    } sums[2];
    double before = 0;
    static constexpr double kRest = 0.12, kPulse = 0.7, kPull = 1.6, kTooHard = 3.4, kLate = 0.35;  // s; s to each side; m/s2 across, so it moves over by less than a metre; s until it answers
    static constexpr double kGas = 0.7, kBrake = 0.3;

    // The next way that wasn't tried yet, or none.
    void nextWay() {
        for (trying = 1; trying < Controls::kWays && (tried >> trying & 1);) trying++;
        if (trying < Controls::kWays) return;
        failed = true, quits = kCantMove;
        g_controls.explain(vehicle);
        log("own driver: no way of telling the wheel and the pedals works in this game");
    }

    void findOut(const Trip& t) {
        if (probing || failed) return;
        if (!trying) nextWay(), say("testing the steering on the next straight");
        if (failed) return;
        if (notGood && g_clock > nextWhy) nextWhy = g_clock + 5, log("own driver: no test here yet, as %s", notGood);
        goodSince = notGood ? -1 : goodSince < 0 ? g_clock : goodSince;
        if (goodSince < 0 || g_clock - goodSince < 0.4) return;
        startProbe(t);
    }

    const char* badForTest(const pilot::Me& me) const {
        if (me.v < 9) return "the car is too slow";
        if (me.v > 26) return "the car is too fast";
        if (g_clock - hitAt < 3) return "it has just hit something";
        if (g_clock - nitrousAt < 3) return "there was nitrous a moment ago";
        if (known < 2 * me.v) return "the road ahead isn't known yet";
        if (std::fabs(me.d) > 9 || std::fabs(me.vd) > 0.6 || std::fabs(pose.turns) > 0.05 || std::fabs(std::remainder(pose.nose - pose.course, 2 * kPi)) > 0.04) return "the car isn't going straight on";
        for (double s = 0; s < 3 * me.v; s += pilot::Line::kStep)
            if (std::fabs(line.bend(s)) > 0.003) return "the road bends";
        for (const pilot::Other& o : others)
            if (std::fabs(o.d - me.d) < 3.2 && o.s > -12 + 2 * std::fmin(me.v - o.vs, 0.) && o.s < 14 + 3 * std::fmax(me.v - o.vs, 0.)) return "somebody is near";
        return tight(me.d, 1, 2.5 * me.v) ? "there isn't enough room beside the car" : nullptr;
    }

    void startProbe(const Trip&) {
        probing = true, owes = false, rights = 0, probeFrom = g_clock, sums[0] = sums[1] = Sum(), before = pose.v, probeAt = pose.at, probeGoes = {std::cos(pose.course), std::sin(pose.course)};
        g_controls.way = trying, g_controls.flip = 1, longest = 0, shown[0] = shown[1] = false, trace.clear(), lastV = pose.v;
        g_clearTasks = true;
        gives = std::clamp(kPull / (pose.v * pose.v * pilot::Hands::turnsBy(pose.v) * hands.car.turning(pose.v) * sharper), 0.015, 0.25);
    }

    // On every frame of it: nothing for a moment, then the wheel to the left with gas, then to the right with the brakes. The controls are read back, and the
    // car is watched. Nobody else drives at that time, so nothing but this can turn it like that.
    void probe(const Pos& at, double dt) {
        const double s = g_clock - probeFrom, off = gps::dot(gps::leftOf(probeGoes), pose.at - probeAt);
        const int side = s < kRest + kPulse ? 0 : 1;
        const double into = s - kRest - side * kPulse;
        longest = std::fmax(longest, dt), noteHit(at, dt);
        const double steer = g_frame.steer, gas = g_frame.gas, brake = g_frame.brake;
        char one[80];
        snprintf(one, sizeof one, " %.2f:%.2f/%.2f/%.2f>%.3f/%.1f", s, steer, gas, brake, pose.turns, pose.v);
        trace += one;
        // It turns sharper than was thought: that shows long before the car is far aside or points somewhere else. Then it is steered less the next time.
        if (const double pull = std::fabs(pose.turns) * pose.v; !rights && s >= kRest && into > 0.06 && !side && pull > kTooHard) {
            sharper = std::fmin(sharper * std::clamp(pull * kLate / std::fmin(into, kLate) / kPull, 1.4, 6.), 10.);
            log("own driver: this car turns sharper than expected (%.1f m/s2 after %.2f s, %.2f m aside), so the next test steers %.1f times less", pull, into, off, sharper);
            rights = g_clock, rightsBy = pose.turns > 0 ? 1 : -1;
        }
        if (rights > 0) {
            // But first back to where it pointed before, as it goes on turning for a moment.
            const double wrong = std::remainder(std::atan2(probeGoes.y, probeGoes.x) - pose.nose, 2 * kPi), turns = 4 * wrong - 0.6 * pose.turns;
            if ((std::fabs(wrong) < 0.012 && std::fabs(pose.turns) < 0.06) || g_clock - rights > 1.2) return rights = 0, judged(false, nullptr);
            told = {rightsBy * std::clamp(turns / std::fmax(pose.v, 5) / (pilot::Hands::turnsBy(pose.v) * hands.car.turning(pose.v) * std::fmin(sharper, 3)), -gives, gives), 0, 0};
            g_controls.tell(vehicle, told, false);
            return;
        }
        const char* spoils = std::fabs(off) > 2 ? "the car went too far aside" : !onWheels() ? "a wheel left the ground" : g_clock - hitAt < 1 ? "it hit something" : longest > 0.12 ? "a frame took too long" : nullptr;
        if (s < kRest) return;
        if (into < kPulse && !spoils) {
            Sum& sum = sums[side];
            if (into > 0.15) sum.steer += steer, sum.gas += gas, sum.brake += brake, sum.n++;
            if (into > kLate) sum.turns += pose.turns, sum.m++;
            if (into > 0.25) { if (sum.v0 < 0) sum.v0 = pose.v, sum.t0 = g_clock; sum.v1 = pose.v, sum.t1 = g_clock; }
            told = side ? pilot::Pedals{-gives, 0, kBrake} : pilot::Pedals{gives, kGas, 0};
            if (!g_controls.tell(vehicle, told, false)) return log("  %s can't be done: %s", g_controls.name(trying), g_controls.why()), judged(false, "it can't be done here");
            if (into > 0.3 && !shown[side]) shown[side] = true, g_controls.explain(vehicle);
            return;
        }
        told = {};
        const auto mean = [](double all, int n) { return n ? all / n : 0; };
        const Sum &l = sums[0], &r = sums[1];
        if (!spoils && (l.m < 4 || r.m < 4)) spoils = "there were too few frames";
        const double steered = (mean(l.steer, l.n) - mean(r.steer, r.n)) / (2 * gives), gased = mean(l.gas, l.n), braked = mean(r.brake, r.n);
        const double middle = (before + pose.v) / 2, should = 2 * gives * pilot::Hands::turnsBy(middle) * hands.car.turning(middle) * std::fmax(middle, 3);
        const double turns = (mean(l.turns, l.m) - mean(r.turns, r.m)) / should;
        log("way %d, %s, at %.0f km/h: told to steer %.2f to each side, the wheel read %.2f and %.2f, and the car turned %.2f of what it should. Gas %.2f read %.2f and gave %.1f m/s2", trying, g_controls.name(trying),
            before * 3.6, gives, mean(l.steer, l.n), mean(r.steer, r.n), turns, kGas, gased, l.gains());
        log("  brakes %.2f read %.2f and gave %.1f; %.1f m aside, %d and %d frames, the longest %.0f ms%s%s", kBrake, braked, r.gains(), off, l.n, r.n, longest * 1000, spoils ? ". Cut short: " : "", spoils ? spoils : "");
        for (size_t i = 0; i < trace.size(); i += 350) log("  s:wheel/gas/brakes>turns/speed %s", trace.substr(i, 350).c_str());
        // A car that turns sharper than expected gets too far aside. That is no reason to doubt what was seen until then, and the next time it is steered less.
        const bool read = std::fabs(steered) > 0.6 && std::fabs(steered) < 1.4 && gased > 0.45 && braked > 0.15;
        const bool clear = std::fabs(off) > 2 && std::fabs(off) < 3 && onWheels() && g_clock - hitAt >= 1 && longest <= 0.12 && l.m >= 4 && r.m >= 4 && read && turns > 0.5 && steered > 0;
        if (l.m && r.m) sharper = std::clamp(std::fabs(turns), 1., 3.) * std::fmax(sharper / 3, 1.);
        if (clear) spoils = nullptr;
        if (spoils && ++spoiled < 6) return judged(false, nullptr);
        // Both have to agree: what the controls say, and what the car does. Where they don't, or it turns the other way, it has to do it twice.
        const bool reads = read;
        const bool does = !spoils && std::fabs(turns) > 0.25 && std::fabs(turns) < 4 && r.gains() < -2 && l.gains() > r.gains() + 2.5;
        if (!does) return judged(false, reads ? "the controls say yes, but the car doesn't do it" : "the car doesn't do it");
        const double flip = turns > 0 ? 1 : -1;
        if (!(reads && steered * turns > 0) && (again == 0 || flip != seenFlip)) return again = 1, seenFlip = flip, log("  that has to happen twice"), judged(false, nullptr);
        g_controls.flip = flip;
        judged(true, nullptr);
    }
    double rights = 0, rightsBy = 1;  // since when it steers back after a test that was cut short, and which way the wheel works
    double seenFlip = 1, sharper = 1;  // how much sharper than expected it turned in the last test

    void judged(bool good, const char* why) {
        probing = false, goodSince = -1, told = {};
        if (good) {
            log("own driver: that works%s", g_controls.flip < 0 ? ", the other way round" : "");
            char number[8];
            snprintf(number, sizeof number, "%d", g_controls.way);
            WritePrivateProfileStringA("", "hands", number, g_ini);
            WritePrivateProfileStringA("", "hands_flipped", g_controls.flip < 0 ? "1" : "0", g_ini);
            failures[trying] = again = 0, proven = g_controls.way;
            return say("it has the car");
        }
        g_controls.letGo(vehicle);
        g_controls.way = 0, owes = true;
        if (!why) return;  // the place wasn't good after all: once more
        // Twice, as something else may have been wrong the first time.
        log("  so not like that: %s%s", why, ++failures[trying] < 2 ? ". Once more, to be sure" : "");
        spoiled = again = 0;
        if (failures[trying] < 2) return;
        tried |= 1 << trying;
        if (iniNumber("hands", 0, 0, 99) == trying) WritePrivateProfileStringA("", "hands", nullptr, g_ini);
        nextWay();
    }

    // What it knows of a piece of the road: a character for each m from the left to the right.
    static std::string drawn(const pilot::Slice& slice) {
        std::string all;
        for (int i = 0; i * 4 < pilot::kCells - 1; i++) {
            const pilot::Cells m = pilot::Cells(15) << (pilot::kCells - 5 - i * 4);
            all += !slice.known ? '?' : slice.solid & m ? '#' : slice.maybe & m ? '+' : slice.paved & m ? '=' : '.';
        }
        return all;
    }

    // How many rays side by side it takes to find a post that is 0.4 m thick in front of the car.
    static constexpr int kMostRays = 9;
    int raysAcross() const { return std::clamp(int(std::ceil(hands.car.width / 0.4)) + 1, 5, kMostRays); }

    // m free from the car's front or back, up to 10: to anything that stands there, or a drop. `room`: m more than the car is wide, to each side.
    // All from `at`: the car itself drives on while the answers come, and asking from there would never end.
    double freeAlong(const Pos& at, Vec way, double room = -0.1, bool* car = nullptr) {
        const Vec left = gps::leftOf(way), from = Vec{at.x, at.y} + way * (hands.car.length / 2 - 0.4);
        double z = 0, least = 10;
        if (!loadedGround(at.x, at.y, at.z + 1, &z)) return least;
        const int rays = raysAcross();
        for (int i = 0; i < rays; i++) {
            const double side = 2. * i / (rays - 1) - 1;
            const Vec a = from + left * (side * (hands.car.width / 2 + room)), b = a + way * 10.4;
            double far2 = 0;
            Struck struck;
            if (!loadedGround(b.x, b.y, z + 3, &far2) || far2 < z - 4) far2 = z;
            Ray ray = look(vehicle, {a.x, a.y, z + kBumper + 0.1}, {b.x, b.y, far2 + kBumper + 0.1}, &struck);
            for (int k = 0; g_now.over && k < 4 && ray == Ray::Hit && (struck.is == 3 || insideOne(g_bikes, struck.at)); k++) {  // past the people and the motorcycles, to what stands behind them
                const Pos on = struck.at;
                const Entity who = struck.what;
                struck = Struck();
                ray = look(who, on, {b.x, b.y, far2 + kBumper + 0.1}, &struck);
            }
            if (ray != Ray::Hit || !struck.upright) continue;
            const double gone = std::fmax(std::hypot(struck.at.x - a.x, struck.at.y - a.y) - 0.4, 0);
            if (gone < least && car) *car = insideOther(struck.at) || (struck.is == 2);
            least = std::fmin(least, gone);
        }
        for (const double ahead : {2., 4., 6., 8.}) {
            const Vec p = from + way * (ahead + 0.4);
            double there = 0;
            if (!loadedGround(p.x, p.y, z + 2, &there) || there < z - 1.6 || underWater(p.x, p.y, there)) { least = std::fmin(least, ahead - 1); break; }
        }
        return least;
    }

    // ---- Its eyes ----

    // Whether something solid stands between two places across the road, `room` m beside the car's own sides, for so many m.
    bool tight(double d, double room, double metres) const {
        const double half = hands.car.width / 2 + room;
        for (size_t i = 0; i < slices.size() && i * pilot::kSlice <= metres; i++)
            if (!slices[i].known || (slices[i].solid & pilot::cells(d - half, d + half))) return true;
        return false;
    }

    void seeOthers(const pilot::Me& me) {
        others.clear();
        for (const gps::Other& o : g_others) {
            pilot::Other is;
            line.find(o.at, &is.s, &is.d);
            if (is.s < -58 || is.s >= line.length() - 1 || std::fabs(is.d) > 16) continue;
            const Vec goes = line.goes(std::fmax(is.s, 0)), nose = gps::length(o.nose) > 0 ? o.nose : goes;
            is.vs = gps::dot(o.velocity, goes), is.vd = gps::dot(o.velocity, gps::leftOf(goes));
            const double along = std::fabs(gps::dot(nose, goes)), beside = std::fabs(gps::dot(nose, gps::leftOf(goes)));
            is.length = o.length * along + o.width * beside, is.width = o.width * along + o.length * beside;
            others.push_back(is);
            // Where others come towards the car, there is their side of the road.
            if (is.vs < -4 && is.d > me.d - 1 && std::fabs(is.vd) < 2) {
                const double from = is.d - 1.7;
                if (from < oncoming || g_clock - oncomingSeen > 10) oncoming = from, oncomingSeen = g_clock;
                else if (from < oncoming + 1.5) oncomingSeen = g_clock;
            }
        }
        if (g_clock - oncomingSeen > 12) oncoming = 1e9;
    }

    static constexpr double kInTheWay = 7.5, kAgain = 0.35, kNear = 100;  // m to each side of the line; s until it looks again; m where the game has everything loaded

    // The road ahead, slice by slice. What was seen of it stays known; so a few new ones are enough each time, and a few more looks at those where something stands.
    void scan(const Pos& at) {
        const int kMostAgain = 6;
        scans.erase(std::remove_if(scans.begin(), scans.end(), [&](const Scan& s) { return gps::length(s.at - pose.at) > 260 || g_clock - s.when > 40; }), scans.end());
        found.erase(std::remove_if(found.begin(), found.end(), [&](const Found& f) { return g_clock - f.when > 6; }), found.end());
        const int many = int(std::fmin(kSees, line.length() - 6) / pilot::kSlice);
        slices.assign(size_t(std::max(many, 0)), pilot::Slice()), heights.assign(slices.size(), NAN);
        double z = groundZ;
        known = 0;
        if (g_clock >= nextGroundZ) {
            bool good = false;
            if (!resolve([&] { good = loadedGround(at.x, at.y, at.z + 1, &z); }) || !good) return;
            groundZ = z, nextGroundZ = g_clock + 0.5;
        }
        const double roadHere = roadHeight(at.x, at.y);
        double was = roadHere;
        bool goesOn = true;
        // Which of them is for which slice.
        std::vector<size_t> which;
        std::vector<int> by;  // cells that it is off the line
        int fresh = 0;
        (void)fresh;
        for (int i = 0; i < many; i++) {
            const Vec mid = line.at(i * pilot::kSlice, 0), goes = line.goes(i * pilot::kSlice);
            size_t best = scans.size(), other = best;  // `other`: from where the line was before it jumped twice. Better than nothing until all of it is looked at anew
            double nearest = 3.1, nearestOther = 3.1;
            for (size_t j = 0; j < scans.size(); j++) {
                const Scan& s = scans[j];
                const double along = std::fabs(gps::dot(s.at - mid, goes));
                if (along >= 3.1 || gps::dot(s.goes, goes) <= 0.985 || std::fabs(s.z - z) >= 3) continue;
                const double aside = std::fabs(gps::dot(s.at - mid, gps::leftOf(goes)));
                if (along < nearest && aside < 6) nearest = along, best = j;
                if (along < nearestOther && aside < 10) nearestOther = along, other = j;
            }
            if (best == scans.size()) {
                const double there = roadHeight(mid.x, mid.y);
                if (std::isfinite(there) && std::isfinite(was) && !goesOn) z += there - was;  // over those that aren't known yet
                was = there;
                if (int(jobs.size()) < kJobs) startLook(mid, goes, z, i * pilot::kSlice, 0), fresh++;
                if (other == scans.size()) { goesOn = false; continue; }
                best = other;
            }
            was = roadHeight(mid.x, mid.y);
            if (!goesOn) { z = scans[best].z; continue; }  // there is a gap before it
            which.push_back(best), by.push_back(int(std::lround(gps::dot(scans[best].at - mid, gps::leftOf(goes)) / pilot::kCell)));
            z = heights[size_t(i)] = scans[best].z, known = (i + 1) * pilot::kSlice;
        }
        // Those to look at again: first the ones that the car is about to meet, and where the last two looks don't agree.
        std::vector<std::pair<double, size_t>> again;
        for (size_t i = 0; i < which.size(); i++) {
            const Scan& s = scans[which[i]];
            const double ago = g_clock - s.when, ahead = double(i) * pilot::kSlice;
            const pilot::Cells all = shifted(s.is.solid | s.saw[0], by[i]), inWay = pilot::cells(-kInTheWay, kInTheWay);
            const bool something = (all & inWay) != 0, late = ahead < kNear && s.from >= kNear;  // from afar the game may not have had everything there yet
            if (!late && (!something || ago < (s.sure() ? ahead < kNear ? 1 : 2.5 : kAgain))) continue;
            if (ago < kAgain) continue;
            again.push_back({ahead + (all & pilot::cells(wayAt(ahead) - 1.6, wayAt(ahead) + 1.6) ? 0 : 60) + (s.sure() ? 100 : 0), i});
        }
        std::sort(again.begin(), again.end());
        for (size_t n = 0; n < again.size() && n < size_t(kMostAgain) && int(jobs.size()) < kJobs + 4; n++) {
            const size_t i = again[n].second;
            startLook(scans[which[i]].at, scans[which[i]].goes, scans[which[i]].z, double(i) * pilot::kSlice, scans[which[i]].number);
        }
        std::vector<double> edges[2];  // where something solid begins on each side
        for (size_t i = 0; i < which.size(); i++) {
            const Scan& s = scans[which[i]];
            slices[i] = s.is, slices[i].solid = shifted(s.is.solid, by[i]), slices[i].maybe = shifted(s.is.maybe, by[i]), slices[i].paved = shifted(s.is.paved, by[i]);
            if (g_now.craft > 1 && g_course >= 0) slices[i].maybe = 0;  // that line was driven: what is really there shows from nearby
            const pilot::Cells all = slices[i].solid | slices[i].maybe;
            edges[0].push_back(99), edges[1].push_back(99);
            for (int c = pilot::kMiddle + 5; c < pilot::kCells; c++) if (all >> c & 1) { edges[0].back() = (c - pilot::kMiddle) * pilot::kCell; break; }
            for (int c = pilot::kMiddle - 5; c >= 0; c--) if (all >> c & 1) { edges[1].back() = (pilot::kMiddle - c) * pilot::kCell; break; }
        }
        // A barrier that goes on for long divides two roads, or a road from what is beside it: a gap in it is no way through. That is one where it stands on both
        // sides of the gap for a while, about as far from the line.
        constexpr size_t kGap = 4, kLong = 3;  // slices
        for (const int side : {0, 1}) {
            const std::vector<double>& e = edges[side];
            for (size_t i = 0; i < e.size(); i++) {
                const auto stands = [&](long from, long step, double* where) {
                    int n = 0;
                    double sum = 0;
                    for (long k = 0, j = from; k < long(kGap + kLong) && n < int(kLong) && j >= 0 && j < long(e.size()); k++, j += step) {
                        if (e[size_t(j)] > 90) { if (n) return false; continue; }
                        if (n && std::fabs(e[size_t(j)] - sum / n) > 1.2) return false;
                        sum += e[size_t(j)], n++;
                    }
                    *where = n ? sum / n : 0;
                    return n == int(kLong);
                };
                double before = 0, after = 0;
                if (!stands(long(i) - 1, -1, &before) || !stands(long(i) + 1, 1, &after) || std::fabs(before - after) > 1.2) continue;
                const double from = std::fmax(before, after) + 0.6;
                (i * pilot::kSlice < kNear ? slices[i].solid : slices[i].maybe) |= side ? pilot::cells(-kAcross - 1, -from) : pilot::cells(from, kAcross + 1);
            }
        }
        // Beside the road, and on an island (one that goes on for two looks), something may stand that is only seen from 1 s away. The console, v2.0.121: past slower cars
        // 1.3 m over the road's edge, into a post, twice at the same place. In a race that counts behind somebody (alone
        // the car needs all of the width, and lost seconds a lap without it), and not where a practised line goes itself.
        {
            std::vector<pilot::Cells> gaps(slices.size());
            for (size_t i = 0; i < slices.size(); i++) gaps[i] = !slices[i].known ? 0 : g_now.race ? ~slices[i].paved & pilot::cells(-kAcross, kAcross) : pilot::between(slices[i].paved);
            for (size_t i = 0; i < slices.size(); i++) slices[i].verge = gaps[i] & ((i ? gaps[i - 1] : 0) | (i + 1 < gaps.size() ? gaps[i + 1] : 0));
            // Where the course is known its edges are too, and the ground beside them often looks like road (the console, v2.0.122: at -1196, -28 on
            // Little Cuba Run three times 1 to 2 m over the edge, and against what stands there).
            for (size_t i = 0; i < slices.size() && !g_rooms.empty() && g_course >= 0 && g_course < 100; i++) {
                const double s = std::fmin(double(i) * pilot::kSlice, line.length() - 1);
                const course::Room* r = course::roomAt(g_rooms, line.at(s, 0), line.goes(s));
                slices[i].outside = r ? pilot::cells(-kAcross - 1, -std::fmax(r->right, 1.4) - 0.01) | pilot::cells(std::fmax(r->left, 1.4) + 0.01, kAcross + 1) : 0;
            }
            if (!line.pace.empty()) for (pilot::Slice& s : slices) s.verge &= ~pilot::cells(-hands.car.width / 2, hands.car.width / 2);
        }
        for (const Found& f : found) mark(f);
        // Where a practised line goes, there is room for a car: what seems to stand on it is a ramp, or something that gives way (the console, v2.0.114: it
        // crept along at 14 km/h on Airport Run). Unless something has just stopped it, a bump does not count
        // (v2.0.115: 114 to 107 km/h, and 10 s later it stood still before what lay about); and what it has hit stands there, see touch().
        if (!line.pace.empty() && g_clock - stoodAt > 8) {
            const double half = hands.car.width / 2 + 0.9;
            for (pilot::Slice& s : slices) s.solid &= ~pilot::cells(-half, half), s.maybe &= ~pilot::cells(-half, half);
        }
        touch(at);
    }

    // ---- A look across the road takes a few frames, as each answer leads to the next question ----

    struct Looking {
        Job job;
        Vec mid, goes;
        double z = 0, from = 0, tried = -99;
        int number = 0, rounds = 0;     // of the scan that it looks at again, 0 for a new one
        bool over = false;              // no ground there: not again for a moment
    };
    static constexpr int kJobs = 40;
    std::deque<Looking> jobs;
    int numbers = 0;
    double groundZ = 0, nextGroundZ = 0;
    std::vector<double> heights;  // of the road at each slice, NAN where it isn't known

    void startLook(Vec mid, Vec goes, double z, double from, int number) {
        for (Looking& l : jobs)
            if (l.number == number && gps::length(l.mid - mid) < (number ? 0.1 : 2.5) && gps::dot(l.goes, goes) > 0.985) {
                if (!l.over) l.from = from;
                return;
            }
        jobs.push_back({}), jobs.back().mid = mid, jobs.back().goes = goes, jobs.back().z = z, jobs.back().from = from, jobs.back().number = number, jobs.back().tried = g_clock;
    }

public:
    // As far as it gets with what is known: called on every frame, before the next questions go out.
    void goOn() {
        const bool all = g_lookedAround != lookedWas;  // the others have moved
        lookedWas = g_lookedAround, (void)all;
        goOnFar();
        for (Looking& l : jobs) {
            if (l.over || !l.job.wants.empty()) continue;
            Scan now;
            l.job.begin(), g_job = &l.job;
            const bool good = lookAcross(l.mid, l.goes, l.z, &now);
            g_job = nullptr;
            if (!l.job.wants.empty() && ++l.rounds < 16) continue;
            if (!l.job.wants.empty() || !good) { l.over = true, l.tried = g_clock, l.job = Job(); if (l.number) for (Scan& s : scans) if (s.number == l.number) s.when = g_clock; continue; }
            finished(l, now);
            l.over = true, l.tried = -99;
        }
        jobs.erase(std::remove_if(jobs.begin(), jobs.end(), [&](const Looking& l) { return (l.over && g_clock - l.tried > 0.3) || gps::length(l.mid - pose.at) > 280; }), jobs.end());
    }
    std::deque<Looking>& looking() { return jobs; }
    void stopLooking() { jobs.clear(), far = RoadLook(); }
    Job* lookingFar() { return far.on && !far.done ? &far.job : nullptr; }

private:
    double lookedWas = -9;
    void finished(const Looking& l, Scan& now) {
        const double from = l.from;
        if (!l.number) {
            now.first = g_clock, now.from = from, now.looks = 1, now.saw[0] = now.is.solid, now.number = ++numbers;
            if (now.from >= kNear) std::swap(now.is.maybe, now.is.solid);
            scans.push_back(now);
            return;
        }
        for (Scan& s : scans) {
            if (s.number != l.number) continue;
        // What was seen from afar says nothing any more once it has been looked at from nearby.
        const pilot::Cells was = s.is.solid | s.is.maybe;
        if (s.from >= kNear && from < kNear) s.looks = 0, s.saw[0] = s.saw[1] = s.saw[2] = now.is.solid;
        s.saw[2] = s.looks > 1 ? s.saw[1] : s.saw[0], s.saw[1] = s.saw[0], s.saw[0] = now.is.solid;
        const pilot::Cells twice = (s.saw[0] & s.saw[1]) | (s.saw[0] & s.saw[2]) | (s.saw[1] & s.saw[2]);
        s.from = from, s.looks++, s.when = g_clock, s.is.paved = now.is.paved, s.is.maybe = 0;
        s.is.solid = s.looks == 2 ? s.saw[0] & s.saw[1] : twice;
        if (s.from < kNear) s.is.solid |= s.saw[0];  // here nothing waits for a second look before it counts
        else s.is.maybe = s.is.solid | s.saw[0], s.is.solid = 0;
        const pilot::Cells gone = was & ~s.is.solid & pilot::cells(-kInTheWay, kInTheWay);
        if (gone && s.from < kNear && g_clock - toldGone > 3 && notes++ < 300) toldGone = g_clock, log("nothing stands there after all: %s, %.0f m ahead, %.1f m beside the line, first seen %.0f s ago", s.what, s.from, middleOf(gone), g_clock - s.first);
        if (*now.what) s.what = now.what;
            return;
        }
    }

    static double middleOf(pilot::Cells c) {
        double sum = 0;
        int n = 0;
        for (int i = 0; i < pilot::kCells; i++) if (c >> i & 1) sum += (i - pilot::kMiddle) * pilot::kCell, n++;
        return n ? sum / n : 0;
    }

    // What the indicators should say, 1 left, -1 right: a turn within the next 3 s, or another lane. Ours; after better-driving (sephirods, MIT).
public:
    int signals(double v) {
        int to = 0;
        if (on && plan.ok && line.length() > 30) {
            const double from = plan.s[0], end = std::min(from + std::clamp(v * 3, 15., 60.), line.length() - 24);
            for (double s = from; s < end && !to; s += 6) {
                double turned = 0;
                for (int k = 0; k < 8; k++) turned += line.bend(s + k * 3) * 3;  // as sharp as a street corner, not a bend of the road
                if (std::fabs(turned) > 0.55) to = turned > 0 ? 1 : -1;
            }
            const double moves = plan.d[pilot::Plan::kTicks] - plan.d[0];
            if (!to && v > 4 && std::fabs(moves) > 1.8) to = moves > 0 ? 1 : -1;
        }
        if (to) signalled = to, signalledAt = g_clock;
        else if (g_clock - signalledAt > 1) signalled = 0;
        return signalled;
    }
private:
    int signalled = 0;
    double signalledAt = -9;

    // m to the left of the line where the car means to be, so far on.
    double wayAt(double s) const {
        for (int k = 0; k < pilot::Plan::kTicks; k++) if (plan.s[k + 1] >= s) return plan.d[k];
        return plan.d[pilot::Plan::kTicks];
    }

    // Standing or nearly so, it feels its way: where rays as wide as the car meet nothing in front of it, nothing is in its way, whatever it took the road for. Unless
    // it then doesn't get on there.
    void touch(const Pos& at) {
        if (planner.shove) return void(pushes = -1);  // it is to give way
        const Vec nose{std::cos(pose.nose), std::sin(pose.nose)};
        if (on && !rescue.on && told.gas > 0.4 && pose.v < 0.6) pushes = pushes < 0 ? g_clock : pushes;
        else pushes = -1;
        if (pushes >= 0 && g_clock - pushes > 1.2) dontPush = pose.at, dontPushAt = g_clock;
        if (pose.v > 5 || (g_clock - dontPushAt < 20 && gps::length(pose.at - dontPush) < 6)) return;
        // With some room to turn, or else just as wide as it needs.
        // It is asked for once from each place, together with the room that is needed to get out of somewhere.
        if (!(felt.good && felt.at.x == at.x && felt.at.y == at.y)) felt.good = resolve([&] {
                double &free = felt.free, &half = felt.half;
                felt.at = at, felt.nose = nose, felt.car = false, felt.behind = freeAlong(at, nose * -1), felt.ahead = freeAlong(at, nose, -0.1, &felt.car);
                free = std::fmin(freeAlong(at, nose), freeAlong(at, nose, 0.9)), half = hands.car.width / 2 + 1;
                if (free < 4) free = freeAlong(at, nose, 0.2), half = hands.car.width / 2 + 0.3;
            });
        if (!felt.good) return;
        const double free = felt.free, half = felt.half;
        if (free < 3) return;
        const double from = hands.car.length / 2 - 0.4;
        pilot::Cells opened = 0;
        size_t next = 0;
        for (double x = 0; x <= from + free - 0.5; x += 0.5) {
            double s = 0, d = 0;
            line.find(Vec{at.x, at.y} + felt.nose * x, &s, &d);
            for (; next < slices.size() && double(next) * pilot::kSlice <= s; next++) {
                const pilot::Cells here = pilot::cells(d - half, d + half);
                if (next) opened |= slices[next].solid & here;
                slices[next].solid &= ~here;
            }
        }
        if (opened && g_clock - toldOpen > 5 && notes++ < 300) {
            toldOpen = g_clock;
            log("the way is free after all: nothing is in front of the car for %.0f m", free);
            explainWay();
        }
    }
    double pushes = -1, dontPushAt = -99, toldOpen = -99, toldGone = -99;
    Vec dontPush;
    struct { bool good = false, car = false; Pos at; Vec nose; double free = 0, half = 0, behind = 10, ahead = 10; } felt;

    // For the log: who is near.
    void explainOthers(const Pos& at) const {
        const Vec nose{std::cos(pose.nose), std::sin(pose.nose)};
        int lines = 0;
        for (const gps::Other& o : g_others) {
            const Vec to = o.at - Vec{at.x, at.y};
            const double ahead = gps::dot(to, nose), beside = gps::dot(to, gps::leftOf(nose));
            if (ahead < -4 || ahead > 16 || std::fabs(beside) > 6 || lines++ > 3) continue;
            log("  a vehicle %.1f m ahead and %.1f m to the left, %.1f m long, %.0f km/h, %.0f degrees across", ahead, beside, o.length, gps::length(o.velocity) * 3.6, std::fabs(std::atan2(gps::dot(gps::leftOf(nose), o.nose), gps::dot(nose, o.nose))) * 180 / kPi);
        }
    }

    // For the log: what it takes the next metres of the road for, and since when.
    void explainWay() const {
        double s0 = 0, d0 = 0;
        int lines = 0;
        if (line.p.size() > 2) line.find(pose.at, &s0, &d0);
        for (const Scan& s : scans) {
            const double ahead = gps::dot(s.at - pose.at, Vec{std::cos(pose.nose), std::sin(pose.nose)}), away = gps::length(s.at - pose.at);
            if (ahead < 0 || away > 30 || !(s.is.solid & pilot::cells(d0 - 2.5, d0 + 2.5)) || lines++ > 4) continue;
            log("  %.0f m away: %s, %d looks, the first %.1f s ago and the last %.1f s ago from %.0f m; the road |%s|", away, *s.what ? s.what : "no ground there", s.looks, g_clock - s.first, g_clock - s.when, s.from, drawn(s.is).c_str());
        }
        for (const Found& f : found)
            if (gps::length(f.at - pose.at) < 30) log("  %.0f m away: %s on its way, seen %.1f s ago", gps::length(f.at - pose.at), f.what, g_clock - f.when);
    }

    static pilot::Cells shifted(pilot::Cells c, int by) { return (by > 0 ? c << by : c >> -by) & ((pilot::Cells(1) << pilot::kCells) - 1); }

    void mark(const Found& f) {
        if (g_clock - f.when > (f.sure ? 3 : 0.8)) return;
        double s = 0, d = 0;
        line.find(f.at, &s, &d);
        const int i = int(s / pilot::kSlice + 0.5);
        if (s > 0 && i < int(slices.size())) slices[size_t(i)].solid |= pilot::cells(d - 0.35, d + 0.35);
    }

    // Looks across the road at one place: from its middle outwards until something solid, a drop or water, and beyond that where it is thin, as the booths
    // of a toll plaza are. False where the game hasn't loaded the ground yet.
    bool lookAcross(Vec mid, Vec goes, double expected, Scan* out) {
        const Vec left = gps::leftOf(goes);
        const double there = roadHeight(mid.x, mid.y), own = roadHeight(pose.at.x, pose.at.y);
        const auto ground = [&](double d, double about, double* z) {
            const Vec p = mid + left * d;
            return loadedGround(p.x, p.y, about + 2, z) && *z > about - 2;
        };
        double z = 0;
        if (!ground(0, expected, &z)) {
            // A steep stretch: by the GPS line's own height.
            if (!std::isfinite(there) || !std::isfinite(own) || std::fabs(there - expected) > 8 || !ground(0, there, &z)) return false;
        }
        const auto place = [&](double d, double z) { const Vec p = mid + left * d; return Pos{p.x, p.y, z + kBumper}; };
        const auto road = [&](double d, double z) { const Vec p = mid + left * d; return onRoad(p.x, p.y, z); };
        const auto beside = [&](const Pos& p) { return gps::dot(left, Vec{p.x, p.y} - mid); };
        out->at = mid, out->goes = goes, out->z = z, out->when = g_clock;
        pilot::Slice& is = out->is;
        is.known = true;
        const bool roads = road(0, z);
        is.paved = roads ? pilot::cells(-1.85, 1.85) : ~pilot::Cells(0);  // where the game doesn't take the middle for a road, it can't tell the rest
        // Something in the middle of it, which can't be seen from inside: from a little before.
        const Vec before = mid - goes * (pilot::kSlice / 2), after = mid + goes * (pilot::kSlice / 2);
        Pos hit;
        if (solidBetween(vehicle, {before.x, before.y, z + kBumper + 0.1}, {after.x, after.y, z + kBumper + 0.1}, &hit)) is.solid |= pilot::cells(-0.6, 0.6), out->what = g_solidWas;
        for (const double side : {1., -1.}) {
            const auto both = [&](double a, double b) { return side > 0 ? pilot::cells(a, b) : pilot::cells(-b, -a); };
            double last = 0, lastZ = z;
            for (const double d : {3.7, 7.4, 11.1, 14.8}) {
                double nowZ = 0;
                const auto dry = [&](double there, double* itsZ) { return ground(side * there, lastZ, itsZ) && !underWater(mid.x + left.x * side * there, mid.y + left.y * side * there, *itsZ); };
                if (!dry(d, &nowZ)) {
                    // It ends somewhere on the way there. Taken for the first of it, the last lane before a drop would always seem too narrow to go past anybody in.
                    double ends = last, beyond = d, someZ = 0;
                    while (beyond - ends > 0.5) ((dry((ends + beyond) / 2, &someZ) ? ends : beyond) = (ends + beyond) / 2);
                    Pos stands;
                    if (ends > last + 0.4 && dry(ends, &someZ) && solidBetween(vehicle, place(side * last, lastZ), place(side * ends, someZ), &stands)) ends = std::fmin(ends, side * beside(stands)), out->what = g_solidWas;
                    if (roads && ends > last + 1.85 && road(side * (last + 1.85 + ends) / 2, lastZ)) is.paved |= both(last + 1.85, ends);
                    is.solid |= both(std::fmax(ends, last > 0 ? last + 0.3 : 1.1), kAcross + 1);
                    break;
                }
                const Pos from = place(side * last, lastZ), to = place(side * d, nowZ);
                if (solidBetween(vehicle, from, to, &hit)) {
                    const double begins = side * beside(hit);
                    out->what = g_solidWas;
                    // What stands right on the line has another side as well, however wide it is.
                    const bool thin = solidBetween(vehicle, to, from, &hit) && (side * beside(hit) - begins < 1.6 || (last == 0 && begins < 0.3));
                    is.solid |= both(begins - 0.05, thin ? side * beside(hit) + 0.05 : kAcross + 1);
                    if (!thin) break;
                }
                if (roads && road(side * d, nowZ)) is.paved |= both(d - 1.85, d + (d > 14 ? 1 : 1.85));
                last = d, lastZ = nowZ;
            }
        }
        return true;
    }

    // And along the way that it is about to drive, as wide as the car: what stands between two slices. True when there is something new.
    bool lookAlong(const Pos& at) {
        const double reach = std::clamp(plan.v[0] * plan.v[0] / (1.4 * planner.brake) + 15, 30., std::fmin(known, kNear));
        std::vector<std::pair<Vec, const char*>> meets;
        if (!resolve([&] { meets.clear(), rays(at, reach, &meets); })) return false;
        bool news = false;
        for (const auto& [there, what] : meets) {
            bool same = false;
            for (Found& f : found) {
                if (gps::length(f.at - there) >= 0.6) continue;
                news |= g_clock - f.when > (f.sure ? 3 : 0.8), same = true, f.sure |= g_clock - f.first > 0.3, f.when = g_clock;
                if (news) mark(f);
            }
            if (!same && found.size() < 60) found.push_back({there, g_clock, g_clock, what, false}), mark(found.back()), news = true;
        }
        return news;
    }
    void rays(const Pos& at, double reach, std::vector<std::pair<Vec, const char*>>* meets) {
        double z = 0;
        if (!loadedGround(at.x, at.y, at.z + 1, &z)) return;
        const int rays = raysAcross();
        Vec last[kMostRays];
        double lastZ = z, next = hands.car.length / 2 + 1;
        // How high the road is there is known from the looks across it: so all of its ground can be asked for at once.
        const auto about = [&](double s) { const size_t i = size_t(std::fmax(s, 0) / pilot::kSlice + 0.5); return i < heights.size() && std::fabs(heights[i] - lastZ) < 1.5 ? heights[i] : lastZ; };
        bool had = false;
        for (int k = 0; k <= pilot::Plan::kTicks && next < reach; k++) {
            if (plan.s[k] < next && k < pilot::Plan::kTicks) continue;
            const double s = std::fmax(plan.s[k], next);
            const Vec goes = line.goes(s), p = line.at(s, plan.d[k]), left = gps::leftOf(goes);
            if (!loadedGround(p.x, p.y, about(s) + 2, &z) || z < lastZ - 2.5) break;
            for (int side = 0; side < rays; side++) {  // so close to each other that no post is missed, as far as that matters yet
                const Vec now = p + left * ((2. * side / (rays - 1) - 1) * (hands.car.width / 2 - 0.05));
                Pos hit;
                if (had && (side % 3 == 0 || side == rays - 1 || s < 70) && solidBetween(vehicle, {last[side].x, last[side].y, lastZ + kBumper}, {now.x, now.y, z + kBumper}, &hit, !g_now.over)) {
                    meets->push_back({{hit.x, hit.y}, g_solidWas});
                }
                last[side] = now;
            }
            had = true, lastZ = z, next = s + 6;
        }
    }
} g_own;

// ---- The others ----

struct Known {              // how big a model is
    uint64_t model;
    Size size;
    int state;              // 0 not asked yet, 1 known, 2 the game doesn't say
};
std::vector<Known> g_sizes;
struct Seen {
    uint64_t obj;
    uint32_t id;
    std::deque<std::pair<double, Vec>> was;
    double when = 0;
};
std::vector<Seen> g_seen;
std::vector<own_car> g_cars(1024);
int g_carCount = 0;
bool g_noseFits = true, g_noseTold = false;

Known& sizeOf(const own_car& c) {
    for (Known& k : g_sizes) if (k.model == c.model) return k;
    if (g_sizes.size() > 512) g_sizes.clear();
    g_sizes.push_back({c.model, {}, 0});
    return g_sizes.back();
}

// All that is on this level, some 600 m ahead and 150 m behind. Their speed is what they moved by over the last third of a second.
void lookAround() {
    const int n = own_cars(g_cars.data(), int(g_cars.size()));
    const double now = g_clock;
    g_carCount = std::max(n, 0);
    if (n < 1) return;
    const Pos at = g_frame.at;
    const Vec nose = g_frame.nose;
    if (!g_noseTold && gps::length(nose) > 0.5) {
        const Vec way{g_cars[0].way[0], g_cars[0].way[1]};
        g_noseTold = true, g_noseFits = gps::length(way - nose) < 0.15;
        log("own driver: %d vehicles in the game's list; which way they point %s", n, g_noseFits ? "is known" : "is not where it was: taken from how they move");
    }
    const double ownRoad = roadHeight(at.x, at.y);
    g_others.clear(), g_bikes.clear();
    const auto narrow = [](const Known& k) { return k.state == 1 && k.size.width < 1.2 && k.size.length < 3; };
    const bool rides = g_ridesNarrow || narrow(sizeOf(g_cars[0]));
    for (int i = 1; i < n; i++) {
        const own_car& c = g_cars[size_t(i)];
        const Vec is{c.at[0], c.at[1]}, to = is - Vec{at.x, at.y};
        const double away = gps::length(to), ahead = gps::dot(to, nose);
        if (away > 600 || (away > 150 && ahead < 0)) continue;
        Seen* seen = nullptr;
        for (Seen& s : g_seen) if (s.obj == c.obj && s.id == c.id) { seen = &s; break; }
        if (!seen) g_seen.push_back({c.obj, c.id, {}, 0}), seen = &g_seen.back();
        if (!seen->was.empty() && (now - seen->was.back().first > 1 || gps::length(is - seen->was.back().second) > 40)) seen->was.clear();
        seen->when = now, seen->was.push_back({now, is});
        while (seen->was.size() > 2 && now - seen->was[1].first >= 0.3) seen->was.pop_front();
        const double road = roadHeight(is.x, is.y);
        if (std::isfinite(road) && std::isfinite(ownRoad) ? std::fabs(c.at[2] - road - (at.z - ownRoad)) >= 4.5 + 0.01 * away : std::fabs(c.at[2] - at.z - g_frame.climbs * ahead) >= 6 + 0.05 * away) continue;
        const double over = now - seen->was.front().first;
        const Vec velocity = over > 0.05 ? (is - seen->was.front().second) * (1 / over) : Vec();
        Vec way = g_noseFits ? Vec{c.way[0], c.way[1]} : gps::length(velocity) > 1 ? velocity : Vec();
        way = gps::length(way) > 0.2 ? way * (1 / gps::length(way)) : Vec();
        const Known& known = sizeOf(c);
        const Size size = known.size;
        (g_now.over && !rides && narrow(known) ? g_bikes : g_others).push_back({is, velocity, way, size.length, size.width});
    }
    g_seen.erase(std::remove_if(g_seen.begin(), g_seen.end(), [&](const Seen& s) { return now - s.when > 2; }), g_seen.end());
    g_lookedAround = now;
}

Front inFront(double reach) {
    std::vector<Ask> all;  // whether nobody drives them, asked in one go
    for (int i = 1; i < g_carCount; i++) {
        const own_car& c = g_cars[size_t(i)];
        if (std::fabs(c.at[2] - g_frame.at.z) > 3) continue;
        const Vec to{c.at[0] - g_frame.at.x, c.at[1] - g_frame.at.y};
        const double ahead = gps::dot(to, g_frame.nose);
        if (ahead < 1 || ahead > 14 || std::fabs(gps::dot(to, gps::leftOf(g_frame.nose))) > reach) continue;
        bool moves = false;
        for (const Seen& s : g_seen) if (s.obj == c.obj && s.was.size() > 1) moves = gps::length(s.was.back().second - s.was.front().second) > 3 * (s.was.back().first - s.was.front().first);
        if (moves) continue;
        Ask a;
        a.kind = Ask::Empty;
        if (own_entity(c.obj, a.e.e)) return Front::Somebody;
        all.push_back(a);
    }
    bool empty = true;
    if (!resolve([&] { for (const Ask& a : all) if (const Told* t = g_job->find(a)) empty &= t->good; })) return Front::Somebody;
    return all.empty() ? Front::Nobody : empty ? Front::Parked : Front::Somebody;
}

// ---- One frame ----

int g_missed = 0, g_most = 48, g_frames = 0;
double g_heavy = 0, g_loadSum = 0, g_lastFrame = 0;
own_op g_ops[OWN_OPS];

// The questions that go out this time, and where their answers belong.
struct Sent { Job* job; Ask ask; int op; };
std::vector<Sent> g_sent;

int put(const Ask& a, int n) {
    own_op* o = &g_ops[n];
    memset(o, 0, sizeof *o);
    switch (a.kind) {
    case Ask::Ground:
        o->fn = kGround, place(o, 0, a.f[0], a.f[1], a.f[2]), o->a[2] = own_out(n, 0), o->a[3] = own_out(n, 1);
        return 1;
    case Ask::Road:
        o->fn = kOnRoad, place(o, 0, a.f[0], a.f[1], a.f[2]), o->a[2] = g_now.vehicle.e[0], o->a[3] = g_now.vehicle.e[1];
        return 1;
    case Ask::Ray:
        o->fn = kProbe, o->flags = 4, place(o, 0, a.f[0], a.f[1], a.f[2]), place(o, 2, a.f[3], a.f[4], a.f[5]);
        o->a[4] = 0xffffffff, o->a[5] = a.e.e[0], o->a[6] = a.e.e[1], o->a[7] = 7;
        memset(++o, 0, sizeof *o), n++;
        o->fn = kProbeResult;
        for (int i = 0; i < 4; i++) o->a[1 + i] = own_out(n, i);  // whether, where, which way that faces, and what it is
        o->a[5] = 1;
        return 2;
    case Ask::Box:
        o->fn = kBox, o->a[0] = a.e.e[0], o->a[1] = a.e.e[1], o->a[2] = own_out(n, 0), o->a[3] = own_out(n, 1);
        return 1;
    case Ask::Empty: o->fn = kInSeat, o->a[0] = a.e.e[0], o->a[1] = a.e.e[1], o->a[2] = 0xffffffff; return 1;
    case Ask::Seat: case Ask::Uses:
        o->fn = kVehicleOf, o->a[0] = a.e.e[0], o->a[1] = a.e.e[1];
        return 1;
    }
    return 0;
}

Told take(const Ask& a, const own_op* o) {
    Told t;
    switch (a.kind) {
    case Ask::Ground: t.good = (o->ret[0] & 0xff) && std::isfinite(o->out[0][0]), t.z = o->out[0][0]; break;
    case Ask::Road: t.good = (o->ret[0] & 0xff) != 0; break;
    case Ask::Ray:
        o++;
        if (uint32_t(o->ret[0]) != 2) break;
        if (uint32_t hit; memcpy(&hit, o->out[0], 4), !(hit & 0xff)) { t.ray = 1; break; }
        t.ray = 2, memcpy(t.at, o->out[1], 12), t.up = o->out[2][2], memcpy(t.what.e, o->out[3], 16);
        if (!std::isfinite(t.at[0]) || !std::isfinite(t.at[1]) || !std::isfinite(t.at[2])) { t.ray = 0; break; }
        t.is = t.what.valid() ? own_kind(t.what.e) : 0;
        break;
    case Ask::Box:
        t.good = true;
        for (int i = 0; i < 3; i++) t.size[i] = o->out[1][i] - o->out[0][i];
        break;
    case Ask::Empty: t.good = !o->ret[0]; break;
    case Ask::Seat: case Ask::Uses: t.good = o->ret[0] != 0; break;
    }
    return t;
}

// Asks for how big a vehicle is, for a few models that aren't known yet.
struct SizeAsked { uint64_t model; int op; };
std::vector<SizeAsked> g_sizeAsked;
int putSizes(int n, int most) {
    g_sizeAsked.clear();
    for (int i = 1; i < g_carCount && most > 1; i++) {
        const own_car& c = g_cars[size_t(i)];
        if (sizeOf(c).state || std::any_of(g_sizeAsked.begin(), g_sizeAsked.end(), [&](const SizeAsked& s) { return s.model == c.model; })) continue;
        own_op* o = &g_ops[n];
        memset(o, 0, sizeof *o);
        uint64_t key = 0;
        if (!own_entity(c.obj, o->a)) o->fn = kBox, o->a[2] = own_out(n, 0), o->a[3] = own_out(n, 1);
        else if (!own_model(c.model, &key)) o->fn = kModelBox, o->a[0] = key, o->a[1] = own_out(n, 0), o->a[2] = own_out(n, 1);
        else continue;
        g_sizeAsked.push_back({c.model, n}), n++, most--;
        if (g_sizeAsked.size() >= 3) break;
    }
    return n;
}

own_op g_extra;               // one more question, for frameFor
bool g_hasExtra = false;

bool frame(Job* fore) {
    g_own_line = g_own_line + 1;
    int n = 0;
    const auto one = [&](uint32_t fn) { own_op* o = &g_ops[n++]; memset(o, 0, sizeof *o), o->fn = fn, o->a[0] = g_now.vehicle.e[0], o->a[1] = g_now.vehicle.e[1]; return o; };
    // Where it is, and what it does. 0 to 9 have their places.
    one(kCoords), one(kVelocity), one(kRotation), one(kForward), one(kWheels);
    for (const uint32_t c : {kSteering, kThrottle, kBrakes}) { own_op* o = one(kReadInput); o->a[2] = keyOf(c), o->a[3] = own_out(n - 1, 0); }
    one(kNitrousOn);
    own_op* road = one(kOnRoad);
    place(road, 0, g_frame.at.x, g_frame.at.y, g_frame.at.z), road->a[2] = g_now.vehicle.e[0], road->a[3] = g_now.vehicle.e[1];
    if (!g_frames) road->fn = 0;
    int extra = -1, clear = -1;
    if (g_clearTasks) { own_op* o = one(kClear); clear = n - 1, o->a[0] = g_now.ped.e[0], o->a[1] = g_now.ped.e[1], one(kClearCar); }
    if (g_hasExtra) extra = n, g_ops[n++] = g_extra;
    n = putSizes(n, 3);
    g_sent.clear();
    const int most = std::min(n + g_most, OWN_OPS);
    const auto send = [&](Job& job) {
        for (const Ask& a : job.wants) {
            if (n + 2 > most) return;
            g_sent.push_back({&job, a, n}), n += put(a, n);
        }
    };
    if (fore) send(*fore);
    if (Job* far = g_own.lookingFar()) send(*far);
    for (auto& l : g_own.looking()) if (!l.over) send(l.job);

    if (own_ask(g_ops, n)) {
        g_missed++, g_hasExtra = false;
        const double now = own_now();
        g_paused += now - g_lastFrame, g_lastFrame = now;
        return false;
    }
    const double now = own_now();
    if (g_lastFrame > 0 && now - g_lastFrame > 0.5) g_paused += now - g_lastFrame - 0.05;
    g_lastFrame = now, g_missed = 0;
    const double clock = now - g_paused, dt = std::clamp(clock - g_clock, 0.001, 0.2);
    g_clock = clock;
    // How much of the game's time this may take: as much as it can ask for in about 1.5 ms.
    const double load = own_load();
    g_loadSum += load, g_heavy = std::max(g_heavy, load);
    if (load > 2 && g_most > 16) g_most -= 4;
    else if (load < 1.2 && g_most < OWN_OPS - 16) g_most += 1;

    const auto vector = [&](int i) { float f[4]; memcpy(f, g_ops[i].ret, 16); return Vector3{f[0], f[1], f[2]}; };
    Frame& f = g_frame;
    const Vector3 at = vector(0), m = vector(1), r = vector(2), way = vector(3);
    if (!sane(at.x) || !sane(at.y) || !sane(at.z) || !sane(m.x) || !sane(m.y) || !sane(way.x) || !sane(way.y)) return false;
    f.at = {at.x, at.y, at.z}, f.velocity = m, f.turns = sane(r.z) ? r.z : 0, f.nose = {way.x, way.y}, f.climbs = sane(way.z) ? way.z : 0;
    f.wheels = (g_ops[4].ret[0] & 0xff) != 0;
    f.reads = (g_ops[5].ret[0] & 0xff) && (g_ops[6].ret[0] & 0xff);
    f.steer = f.reads ? g_ops[5].out[0][0] : 0, f.gas = f.reads ? g_ops[6].out[0][0] : 0, f.brake = (g_ops[7].ret[0] & 0xff) ? g_ops[7].out[0][0] : 0;
    f.nitrous = (g_ops[8].ret[0] & 0xff);
    if (g_frames) f.onRoad = (g_ops[9].ret[0] & 0xff) != 0;
    f.dt = dt;
    if (extra >= 0) g_extra = g_ops[extra], g_hasExtra = false;
    if (clear >= 0) g_clearTasks = false;
    for (const SizeAsked& s : g_sizeAsked)
        for (Known& k : g_sizes) if (k.model == s.model) k.state = (g_ops[s.op].fn == kBox || (g_ops[s.op].ret[0] & 0xff)) && sizeFrom(g_ops[s.op], &k.size) ? 1 : 2;
    for (const Sent& s : g_sent) {
        s.job->known.push_back({s.ask, take(s.ask, &g_ops[s.op])});
        s.job->wants.erase(std::remove_if(s.job->wants.begin(), s.job->wants.end(), [&](const Ask& w) { return w == s.ask; }), s.job->wants.end());
    }
    g_frames++;
    g_own.goOn();
    g_own.drive(g_now, dt, f.nitrous, false);
    return true;
}

double frameFor(const own_op& ask, own_op* back) {
    for (int i = 0; i < 5; i++) {
        g_extra = ask, g_hasExtra = true;
        if (frame()) return *back = g_extra, 0;
        if (g_own_stop) break;
    }
    g_hasExtra = false;
    return -1;
}
uint64_t outOfExtra(int k) {  // where the extra question is among the others
    return own_out(10 + (g_clearTasks ? 2 : 0), k);
}
Size sizeOfCar(const Vehicle& v) {
    own_op o = {}, r = {};
    Size size;
    o.fn = kBox, o.a[0] = v.e[0], o.a[1] = v.e[1], o.a[2] = outOfExtra(0), o.a[3] = outOfExtra(1);
    if (!frameFor(o, &r)) sizeFrom(r, &size);
    return size;
}
double topSpeedOf(const Vehicle& v) {
    own_op o = {}, r = {};
    o.fn = kTop, o.a[0] = v.e[0], o.a[1] = v.e[1];
    return frameFor(o, &r) < 0 ? 0 : asFloat(r.ret[0]);
}
uint64_t modelOf(const Vehicle&) {
    uint64_t key = 0;
    return g_carCount > 0 && !own_model(g_cars[0].model, &key) && key ? key : 1;
}

// ---- The trip ----

learned::Course g_learned;  // a course that nobody practised: what is known of it
bool g_knew = false;
size_t g_courseMany = 0;  // the points of it once round
void takeCourse() {
    double off = 0;
    { ghost::Held h; ghost::g_ghost.open(g_route, g_routeZ); }
    struct Theirs {  // whichever way it leaves here
        ~Theirs() {
            if (!g_now.craft) return;
            ghost::Held h;
            const int n = ghost::g_ghost.round(&g_route);
            if (ghost::g_ghost.known() > 0.02) log("own driver: the others' way and speed are known on %.0f%% of this course; it goes their way at %d places where it got stuck", 100 * ghost::g_ghost.known(), n);
        }
    } theirs;
    const int best = course::practised(&g_route, &g_routeZ, &g_pace, &off);
    if (best < 0) {
        g_learned.open(g_route, g_routeZ);
        g_knew = g_learned.ready();
        if (g_learned.line(&g_route, &g_routeZ, &g_pace)) {  // whoever learned it: the player, or Race AI in this car
            g_courseMany = g_route.size(), g_course = 100 + g_learned.slot;
            return void(log("own driver: a racing line of its own for this course (number %d, %.0f m, %.0f%% of its edges seen)", g_learned.slot, g_learned.metres(), 100 * g_learned.seen()));
        }
        return void(log("own driver: no practised racing line for this course: along the game's own; %.0f%% of it is learned", 100 * g_learned.known()));
    }
    g_learned.save(), g_learned.forget();
    g_courseMany = g_route.size(), g_course = best, g_rooms = course::roomsOf(race_lines::kTracks[best]);
    log("own driver: the course is %s: its practised racing line, %.1f m from the game's on average (Formula GTA)", race_lines::kTracks[best].name, off);
}

uint32_t g_routeSum = 0;
double g_nextRoute = 0, g_routeAt = -99;
void readRoute(const own_trip& t) {
    static std::vector<std::array<float, 4>> points(2560);
    if (g_clock < g_nextRoute) return;
    g_nextRoute = g_clock + 0.3;
    const uint32_t was = g_routeSum;
    const int n = own_route(t.slot, reinterpret_cast<float(*)[4]>(points.data()), int(points.size()), &g_routeSum);
    if (n < 0) return;
    if (n < 2) return void((g_route.clear(), g_routeZ.clear(), g_routeSum = 0));
    g_routeAt = g_clock;
    if (g_routeSum == was && !g_route.empty()) return;
    const auto at = [&](int i) { return Vec{points[size_t(i)][0], points[size_t(i)][1]}; };
    g_course = -1, g_pace.clear();
    // It may be stored from its end. The waypoint is at the end; on a course it is the way that the car points.
    bool back = false;
    if (!t.race) back = gps::length(at(0) - Vec{t.to[0], t.to[1]}) < gps::length(at(n - 1) - Vec{t.to[0], t.to[1]});
    else {
        double least = 1e9, side = 0;
        const Vec me{g_frame.at.x, g_frame.at.y};
        for (int i = 0; i + 1 < n; i++) {
            const Vec way = at(i + 1) - at(i);
            const double k = std::clamp(gps::dot(me - at(i), way) / std::max(gps::dot(way, way), 1e-6), 0., 1.), away = gps::length(at(i) + way * k - me);
            if (away < least - 0.01) least = away, side = gps::dot(way, g_frame.nose);
        }
        back = side < 0;
    }
    g_route.clear(), g_routeZ.clear();
    for (int i = 0; i < n; i++) {
        const int k = back ? n - 1 - i : i;
        if (!g_route.empty() && gps::length(at(k) - g_route.back()) < 0.05) continue;
        g_route.push_back(at(k)), g_routeZ.push_back(points[size_t(k)][2]);
    }
    if (g_route.size() < 2) return void((g_route.clear(), g_routeZ.clear()));
    if (t.race) takeCourse();
    // A course that comes back to where it begins goes on there.
    if (t.race && gps::length(g_route.front() - g_route.back()) < 40 && gps::lengthOf(g_route) > 400) {
        double more = 0;
        for (size_t i = 1; more < 600 && i < g_route.size(); i++) more += gps::length(g_route[i] - g_route[i - 1]), g_route.push_back(g_route[i]), g_routeZ.push_back(g_routeZ[i]);
        if (!g_pace.empty()) for (size_t i = g_pace.size(); i < g_route.size(); i++) g_pace.push_back(g_pace[i + 1 - g_courseMany]);
    }
    static int told = 0;
    if (told++ < 40) log("own driver: a way of %.0f m, %d points, %s", gps::lengthOf(g_route), n, back ? "read backwards" : "forwards");
}

char g_why[160];

}  // namespace

const char* own_why(void) { return g_why; }

void own_drive(const own_trip* t) {
    g_why[0] = 0, g_own_state = OWN_IDLE;
    g_now = Trip(), g_now.vehicle.e[0] = t->car[0], g_now.vehicle.e[1] = t->car[1], g_now.ped.e[0] = t->me[0], g_now.ped.e[1] = t->me[1];
    g_now.wp = {t->to[0], t->to[1], t->to[2]}, g_now.race = t->race != 0, g_now.over = t->over != 0, g_now.craft = t->craft;
    g_controls = Controls(), g_controls.id = t->id;
    g_course = -1, g_pace.clear();
    g_route.clear(), g_routeZ.clear(), g_routeSum = 0, g_nextRoute = 0, g_others.clear(), g_bikes.clear(), g_seen.clear(), g_carCount = 0;
    g_frames = g_missed = 0, g_lastFrame = 0, g_heavy = g_loadSum = 0, g_hasExtra = g_clearTasks = false, g_hasNitrous = false;
    const double began = g_clock = own_now() - g_paused;
    g_own.~OwnDriver();
    new (&g_own) OwnDriver();
    const auto over = [&](int state, const char* why) { snprintf(g_why, sizeof g_why, "%s", why); g_own_state = state; };
    const auto end = [&](const char* why) {
        g_learned.save(), g_learned.forget();
        g_own.letGo(why), g_controls.letGo(g_now.vehicle);
        if (g_frames) log("own driver: %d frames in %.0f s, %.2f ms of the game's time for each, %.1f at most", g_frames, g_clock - began, g_loadSum / g_frames, g_heavy);
    };
    for (int i = 0; !frame(); i++) if (g_own_stop || i > 40) return over(OWN_GAVE_UP, "the game does not answer");
    log("own driver: the car says what its controls read: %s", g_frame.reads ? "yes" : "no");
    {
        own_op o = {}, r = {};
        o.fn = kHasNitrous, o.a[0] = t->car[0], o.a[1] = t->car[1];
        g_hasNitrous = !frameFor(o, &r) && (r.ret[0] & 0xff);
        log(g_hasNitrous ? "own driver: the car has nitrous" : "own driver: the car has no nitrous, the game says: asked for all the same");
    }
    g_controls.way = iniNumber("hands", 0, 0, Controls::kWays - 1), g_controls.flip = iniNumber("hands_flipped", 0, 0, 1) ? -1 : 1;
    g_own.newTrip();
    double next = 0, nextState = 0, thought = 0, most = 0, top = 0, metres = 0, nextNitrous = g_clock + 5, litAt = 0, litFrom = 0;
    int litNotes = 0;
    bool lit = false, says = false;
    double reading = 0;
    int thinks = 0, noRoute = 0, waits = 0;
    bool said = false;
    Pos last = g_frame.at;
    while (!g_own_stop) {
        if (g_clock >= next) {
            next = g_clock + kFastestEvery;
            const double from = own_now();
            const Pos at = g_frame.at;
            const double speed = std::hypot(g_frame.velocity.x, g_frame.velocity.y);
            metres += std::hypot(at.x - last.x, at.y - last.y), last = at, top = std::fmax(top, speed);
            readRoute(*t);
            const int framesWere = g_frames;
            const double others = own_now();
            if (g_own.state() != 1) lookAround();  // a test takes a second and a half, and needs every frame: nobody was near when it began
            reading += own_now() - others;
            g_now.wp = {t->to[0], t->to[1], t->to[2]};  // it may have been moved
            g_now.gpsLost = g_route.empty();
            noRoute = g_route.empty() ? noRoute + 1 : 0;
            const Vec me{at.x, at.y};
            g_now.roadLeft = g_route.empty() ? 1e9 : gps::remaining(g_route, me, g_frame.nose);
            if (!t->race && !g_route.empty() && g_now.roadLeft < 24 && speed < 7) { over(OWN_AT_END, "the road ends here"); break; }
            if (noRoute > 80 && !g_own.on) { over(OWN_GAVE_UP, "there is no GPS line"); break; }
            g_own.think(g_now, at, speed);
            if (t->race && g_learned.slot >= 0) {
                double edges[2];
                g_learned.drove(me, g_own.state() == 2 ? speed : 0, g_own.edges(edges) ? edges : nullptr);
                if (!g_knew && g_learned.ready()) g_knew = true, g_learned.save(), log("own driver: the whole course is known now: a racing line of its own the next time");
            }
            if (!g_own.isCarNow()) { over(OWN_GAVE_UP, "it only drives cars"); break; }
            if (g_own.quits) { over(OWN_GAVE_UP, g_own.quits); break; }
            if (g_own.lost) { over(OWN_GAVE_UP, g_own.lost); break; }
            const double took = own_now() - from;
            thinks++, waits += g_frames - framesWere, thought += took, most = std::fmax(most, took);
            const int state = g_own.on ? OWN_DRIVES : g_own.state() == 1 ? OWN_TESTS : g_own.tests() ? OWN_NEEDS : OWN_IDLE;
            if (state != g_own_state) g_own_state = state;
            g_own_turn = t->race ? 0 : g_own.signals(speed);
            if (g_clock >= nextState && thinks > 1) {
                nextState = g_clock + (said ? 10 : 3), said = true;
                log("own driver: %.0f km/h (top %.0f), %.0f m so far, %.0f left; %d vehicles near, %.0f m of road known; thinks for %.0f ms, %.0f at most, waits for %.1f frames of it and reads the others in %.0f ms; %.2f ms a frame of the game, %d questions", speed * 3.6, top * 3.6,
                    metres, g_now.roadLeft, int(g_others.size()), g_own.sees(), 1000 * thought / thinks, most * 1000, double(waits) / thinks, 1000 * reading / thinks, own_load(), g_most);
                if (g_own.on) g_own.explain();
                most = thought = reading = 0, thinks = waits = 0;
            }
        } else if (!frame()) own_wait(5);
        if (!g_hasNitrous && g_clock > nextNitrous) {  // it may get some once the race is on
            nextNitrous = g_clock + 5;
            own_op o = {}, r = {};
            o.fn = kHasNitrous, o.a[0] = t->car[0], o.a[1] = t->car[1];
            if (!frameFor(o, &r) && (r.ret[0] & 0xff)) g_hasNitrous = true, log("own driver: the car has nitrous now");
        }
        if (!g_hasNitrous && g_frame.nitrous) g_hasNitrous = true, log("own driver: the car has nitrous: it burns");
        const bool lights = g_own.boosts();
        g_controls.boosts = lights;  // a car that has none, as the game says (an electric one): asked for all the same, it costs nothing
        const double goes = std::hypot(g_frame.velocity.x, g_frame.velocity.y);
        if (lights && !lit && litNotes++ < 40) {
            litAt = g_clock, litFrom = goes, says = !g_hasNitrous && litNotes <= 4;
            if (g_hasNitrous) log("own driver: lights the nitrous at %.0f km/h", goes * 3.6);
        }
        if (says && (g_hasNitrous || !lights || g_clock - litAt > 1)) {
            if (!g_hasNitrous && g_clock - litAt > 0.4) log("own driver: nitrous asked for at %.0f km/h, nothing burns: %+.1f m/s2", litFrom * 3.6, (goes - litFrom) / (g_clock - litAt));
            says = false;
        }
        lit = lights;
        if (g_missed > 1500) { over(OWN_GAVE_UP, "the game does not answer"); break; }
    }
    g_own_turn = 0;
    if (g_own_stop) g_own_state = OWN_IDLE;
    end(g_own_stop ? "it is not wanted any more" : g_why);
}
