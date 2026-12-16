#ifndef SHANDALAR_BIG_STACK_H
#define SHANDALAR_BIG_STACK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Runs fn on a stack of its own, on this thread. On iOS the game must run on
 * the main thread, whose 1 MB is too little for code written for Windows,
 * where Magic.exe asked for 2 MB with 32-bit frames. */
int shandalar_run_on_big_stack(int (*fn)(int, char **), int argc, char **argv, size_t size);

/* That stack's ends, while fn runs; 0 otherwise. */
int shandalar_big_stack_bounds(uintptr_t *low, uintptr_t *high);

#ifdef __cplusplus
}
#endif

#endif
