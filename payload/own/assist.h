/* assist.h - Race Assist: you steer, it does the gas and the brakes (assist.cpp). helps.h's thread asks the game once a frame, hands in what it said,
 * and tells the car's throttle and brakes what comes out. There is nothing here that could steer, pull the handbrake or back up. */
#ifndef ASSIST_H
#define ASSIST_H
#include "../own.h"
#ifdef __cplusplus
extern "C" {
#endif
struct as_set { /* config.txt: race_assist_... */
    uint32_t mode;          /* 1 comfort, 2 sport, 3 racing, 4 aggressive racing */
    uint32_t most;          /* km/h, 0 = no limit */
    uint32_t gas, brake;    /* what it does by itself */
    uint32_t grip, margin;  /* % */
    uint32_t avoid, line, learn, rain, hands; /* hands: R2 is the player's too, not only L2 */
    uint32_t stronger;      /* brakes or engine are helped by something else: what they do is not kept for the own driver */
};
struct as_in {
    double now, dt;
    float at[2], v[2], nose[2], climb;
    float wheel, gas, brake; /* what the car's controls read */
    float rain;
    int race, ground, hit, handbrake, l2, r2, pad; /* race: a course is on the map; pad: the triggers can be read */
};
struct as_out {
    int tell_gas, tell_brake; /* 0: hands off that one */
    float gas, brake;
    /* for the web page */
    float speed, wants, corner, corner_at, grip, brakes; /* km/h, m, m/s2; corner -1: none near */
    int route, line, steering, drives;
    const char *why, *state;
};
void as_begin(const struct own_trip *t, double now);          /* somebody sits in this car */
void as_look(double now, const float at[2], const float nose[2], int slot, const struct as_set *s); /* some times a second: the way (which of the game's routes; -1: none) and the others */
void as_step(const struct as_in *in, const struct as_set *s, struct as_out *out); /* every frame */
int  as_nitro(const struct as_in *in, const struct as_set *s, int lit); /* every frame, while the game's driver has the car: 1 = nitrous now */
void as_end(void);                                            /* what was learned is kept */
#ifdef __cplusplus
}
#endif
#endif
