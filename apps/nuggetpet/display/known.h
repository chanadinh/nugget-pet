/* Keeps the lessons when the board is switched off: numbers about the sound, not the sound itself. */
#ifndef KNOWN_H
#define KNOWN_H
#include "who.h"
int  known_load(void);                   /* how many lessons there are; WHO_LESSONS: all */
const who_say_t *known_say(int n);       /* read straight from flash */
bool known_store(int n, const who_say_t *s);     /* lesson n, in order; only call while no sound is playing */
void known_forget(void);
#endif
