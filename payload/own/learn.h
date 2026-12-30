/* learn.h - learns the course of a race while somebody else than the own driver drives (learn.cpp) */
#ifndef LEARN_H
#define LEARN_H
#include "../own.h"
#ifdef __cplusplus
extern "C" {
#endif
void lc_begin(void);
void lc_look(double now, int slot); /* ten times a second, in a race */
void lc_end(void);
#ifdef __cplusplus
}
#endif
#endif
