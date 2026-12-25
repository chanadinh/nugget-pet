/* Remembers the pet when the board is switched off. */
#ifndef SAVE_H
#define SAVE_H
#include "alarm.h"
#include "pet.h"
#include "steps.h"
/* `seen`: when it was last on, in seconds since 2000 by its clock; 0 when that is not known. */
bool save_load(pet_t *out, alarm_t *alarm, uint32_t *seen, life_t *life, grow_t *grow, level_t *level, steps_t *steps);    /* false when nothing valid is stored */
bool save_store(const pet_t *p, const alarm_t *alarm, uint32_t seen, const life_t *life, const grow_t *grow, const level_t *level, const steps_t *steps);         /* only call while no sound is playing */
#endif
