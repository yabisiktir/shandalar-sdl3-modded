#ifndef SHANDALAR_IOS_HOST_H
#define SHANDALAR_IOS_HOST_H

#ifdef __cplusplus
extern "C" {
#endif

/* Gets the game data in place if necessary, then runs game(argc, argv) with
 * the data's folder as argv[1], on a stack large enough for it. */
int shandalar_ios_main(int argc, char **argv, int (*game)(int, char **));

#ifdef __cplusplus
}
#endif

#endif
