/* Remembers the pet when the board is switched off. */
#ifndef SAVE_H
#define SAVE_H
#include "alarm.h"
#include "pet.h"
bool save_load(pet_t *out, alarm_t *alarm);              /* false when nothing valid is stored */
bool save_store(const pet_t *p, const alarm_t *alarm);         /* only call while no sound is playing */
#endif
