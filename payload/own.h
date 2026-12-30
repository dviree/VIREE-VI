/* own.h - Auto Drive's own driver (type "own"): between the ELF's C and the driver in own/driver.cpp.
 * The driver is AutoDriveUnlocked 2.0's (EraSoftware, MIT: own/LICENSE.txt), on this ELF's way into the game. */
#ifndef OWN_H
#define OWN_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* one call into the game, as asm/eyes.s has it */
struct own_op {
    uint32_t fn, flags;     /* RVA, 0 = none; 1 = plain function (left out when its first argument is 0), 4 = its answer is the first argument of the next one */
    uint64_t args, back, many; /* own_ask fills these in */
    uint64_t a[12];
    float out[4][4];        /* the arguments may point here: own_out */
    uint64_t ret[2];
    uint8_t rest[0x30];
};
#define OWN_OPS 120
#define OWN_HOLD 10

struct own_trip {
    uint64_t me[2], car[2];
    uint32_t id;            /* the car's number in the game */
    int slot, race;         /* which of the game's routes; race: along its course, as often as it goes round */
    float to[3];
    int over;               /* type racing: people on foot are nothing to steer or brake for (the user's choice, unlike AutoDriveUnlocked's own driver) */
    int craft;              /* 1: AutoDrive V: in a race, what racecraft.h knows; 2: AutoDrive Race: that, and nearer to what the car can do; 4: Aggressive */
};
struct own_car { uint64_t obj, model; uint32_t id; float at[3], way[2]; };

/* what the driver needs: eyes.h (in the tests: a made-up game) */
int  own_ask(struct own_op *o, int n);                        /* all of them in one go. 0 = done, -1 = the game does not answer */
void own_hold(const struct own_op *o, int n, const struct own_op *off, int m); /* with every own_ask from now on; off: once, when it ends */
void own_values(int i, uint64_t v, int at);                   /* another argument for one that is held */
void own_push(int i, uint32_t fn);                            /* the function of one that is held, 0 = left out */
void own_release(void);                                       /* no longer */
uint64_t own_out(int i, int k);                               /* where op i's out[k] is in the game */
int  own_feet(void);                                          /* Semi Auto Drive: 1 = the player gives gas, 2 = brakes, 3 = steers, 0 = none of it */
double own_load(void);                                        /* ms that the last list took of the game's time */
int  own_route(int slot, float (*p)[4], int most, uint32_t *sum); /* the points; the same sum = nothing new, p untouched; -1 = not now */
int  own_cars(struct own_car *c, int most);                   /* every vehicle, the player's own first; 0 = not to be read */
int  own_kind(const uint64_t e[2]);                           /* 2 = vehicle, 3 = person, 1 = something else, 0 = nothing */
int  own_entity(uint64_t obj, uint64_t e[2]);
int  own_model(uint64_t model, uint64_t *key);
int  own_wheels(const uint64_t car[2], uint64_t *at, int most); /* where its wheels are (those that are still on), how many */
int  own_peek(uint64_t at, void *to, int n);                  /* the game's memory; 0 = read */
double own_now(void);                                         /* s */
void own_wait(int ms);
void own_log(const char *lvl, const char *fmt, ...);
int  own_get(const char *key, char *text, size_t size);       /* what was learned, from the file */
void own_set(const char *key, const char *text);
int  own_course(int i, void *b, int size, int write);         /* a learned course's file: bytes read or written, -1 = none */
int  own_rivals(struct own_car *c, int most);                 /* the others in a race, as many as are near */
int  own_me(struct own_car *c);                               /* only the player's own car: 1 = read */

/* what it gives */
/* idle: the game's driver has it; needs: that one has to take it to a good place for the test, 60 km/h; tests, drives: nobody else touches the car */
enum { OWN_IDLE, OWN_NEEDS, OWN_TESTS, OWN_DRIVES, OWN_GAVE_UP, OWN_AT_END };
extern volatile int g_own_stop, g_own_state, g_own_turn;     /* turn: what the indicators should say: 1 left, -1 right */
extern volatile float g_own_chase;                           /* AutoDrive V in a race: 0 = leads or not known, .5 = somebody ahead, 1 = last. race.h tells it */
extern volatile float g_own_grip, g_own_dirt, g_own_stops;   /* what was added to the car: how many times its grip on a road and beside it, and its brakes. 1 = as built */
extern volatile uint32_t g_own_stick;                        /* Stick to ground (own/stick.h): 0 off, 1 light, 2 strong */
extern volatile uint32_t g_own_push;                         /* the game's function that pushes a vehicle, 0 = none */
extern volatile uint32_t g_own_line;                          /* counts up while it lives */
const char *own_why(void);
void own_drive(const struct own_trip *t);                     /* until g_own_stop, or it gives up */
#ifdef __cplusplus
}
#endif
#endif
