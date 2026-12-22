#ifndef REC_H
#define REC_H
#include <stdbool.h>
#include <stdint.h>

/* Voice recordings in flash: REC_SLOTS slots of up to REC_MAX_SECONDS each,
 * 8000 Hz, 16-bit, mono. */
#define REC_SLOTS       10               /* the space after them holds a game, see game.h */
#define REC_MAX_SECONDS 60u
#define REC_RATE        8000u
#define REC_BLOCK       256u             /* samples per call to rec_write */

void rec_init(void);                     /* finds the recordings */
int  rec_count(void);
/* The nth recording, oldest first: its samples (read straight from flash). */
const int16_t *rec_get(int n, uint32_t *samples);
void rec_delete(int n);                  /* at once; its space is cleaned later */

/* Erasing stops the microphone for a moment, so space is cleaned beforehand.
 * Call often while nothing records or plays. True while there is work left. */
bool rec_clean(void);

typedef enum { REC_READY, REC_WAIT, REC_FULL } rec_room_t;
rec_room_t rec_room(void);
bool rec_begin(void);                    /* only when rec_room() is REC_READY */
bool rec_active(void);
uint32_t rec_length(void);               /* samples so far */
bool rec_write(int16_t *block);          /* levels it, stores it; false when full */
void rec_tidy(int16_t *block, bool first);     /* only the levelling, for sound kept elsewhere */
int  rec_loudness(void);                 /* of the last block as it came in, not levelled */
int  rec_level(void);                    /* loudness of the last block, 0..100 */
bool rec_end(void);                      /* keeps it as the newest; false if too short */
#endif
