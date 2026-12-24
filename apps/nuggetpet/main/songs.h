/* Songs kept on the gift itself, for playing without Wi-Fi. load_songs.py puts them there
 * over USB; tuner.c plays them, as it does the radio. */
#ifndef NUGGETPET_SONGS_H
#define NUGGETPET_SONGS_H
#include <stdbool.h>
#include <stdint.h>
#define SONGS_MOST  31u
#define SONGS_TITLE 120u                 /* with the zero at the end */
void songs_init(void);                   /* also after new ones were stored */
unsigned songs_count(void);
const char *songs_title(void);           /* of the one that is heard, or would be */
unsigned songs_at(void);                 /* its number, from 0 */
bool songs_go(int n);                    /* another one, playing or not; false: there is no such song */
bool songs_play(void);                   /* starts the tuner; false: nothing to play */
void songs_stop(void);
bool songs_on(void);
void songs_feed(void);                   /* often, while on */
void songs_store(uint32_t total);        /* takes that many bytes from USB; everything else waits */
void songs_say(void);
#endif
