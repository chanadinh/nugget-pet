/* Learns this gift's own battery: one reading a minute from full to empty, kept in flash,
 * then a table of the voltage at every 5 % of that run. There is no gauge chip on the board. */
#ifndef LEARN_H
#define LEARN_H
#include <stdbool.h>
#include <stdint.h>
enum { LOAD_MUSIC = 1, LOAD_BRIGHT = 2, LOAD_GAME = 4 };
typedef enum { LEARN_CHARGE, LEARN_UNPLUG, LEARN_RUNNING } learn_step_t;      /* what it waits for, or a run going on */
void learn_init(void);
/* After every good reading. quiet: no sound plays, so writing may stop everything for a moment. */
void learn_look(int mv, unsigned loads, bool plugged, bool full, bool quiet, uint32_t now);
void learn_empty(void);                  /* just before the gift switches itself off */
void learn_save(void);                   /* the gift is being switched off by hand */
learn_step_t learn_step(void);
uint32_t learn_so_far(void);             /* minutes of the run going on */
uint32_t learn_minutes(void);            /* how long the learned run was; 0: nothing learned yet */
void learn_tell(void);                   /* everything it knows, over USB */
#endif
