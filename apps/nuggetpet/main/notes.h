/* Unread notes, kept in flash until she has closed them. */
#ifndef NUGGETPET_NOTES_H
#define NUGGETPET_NOTES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "note_link.h"

typedef struct { uint16_t id, length; char text[NOTE_TEXT]; } note_t;

void notes_init(void);
unsigned notes_unread(void);
bool notes_full(void);
bool notes_add(const char *text, size_t length);
const note_t *notes_first(void);            /* NULL when there is none */
bool notes_seen(uint16_t id);               /* true if that was the first one */
#endif
