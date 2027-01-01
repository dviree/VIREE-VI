/* nitro.h - nitrous while the game's own driver (Partner Drive (Speed-up)) has the car (nitro.cpp). helps.h's thread asks the game once a frame and hands in
 * what it said. */
#ifndef NITRO_H
#define NITRO_H
#include "../own.h"
#ifdef __cplusplus
extern "C" {
#endif
struct as_in {
    double now, dt;
    float at[2], v[2], nose[2];
    float wheel, gas, brake; /* what the car's controls read */
    float rain;
    int ground, hit, handbrake;
};
void as_begin(const struct own_trip *t, double now);          /* somebody sits in this car */
void as_look(double now, const float at[2], const float nose[2], int slot); /* some times a second: the way (which of the game's routes; -1: none) and the others */
float as_slows(void); /* after as_nitro: m/s2 to push the car back with, for a bend that he would miss or somebody he would run into */
int  as_nitro(const struct as_in *in, int lit); /* every frame: 1 = nitrous now */
#ifdef __cplusplus
}
#endif
#endif
