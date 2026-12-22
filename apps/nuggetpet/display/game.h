/* Plays an original Game Boy game that the owner has loaded over USB with load_game.py. */
#ifndef GAME_H
#define GAME_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define GAME_FLASH 0xD60000u             /* recordings end here */
bool game_ready(void);                   /* a whole game is stored */
/* Takes over until red is tapped or the board is about to switch off (then true).
 * `memory` is borrowed, 8-byte aligned; `background` is called about 60 times a second;
 * it may set *phone to the buttons held on a phone, and then tilting does nothing. */
bool game_play(void *memory, size_t size, bool gold, int volume,
               bool (*background)(int *phone));        /* volume 0..10; background: true ends the game */
bool game_receive(void *memory, size_t size);        /* from the USB port; memory of at least 4 KB */
#endif
