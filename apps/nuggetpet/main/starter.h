/* Starts a Bottlenose whose BOOT button is stuck. Such a module always wakes in
 * its loading mode (ESP32-C6 ROM, 115200 baud, no flow control). There it can be
 * given its own start-up program in RAM, which then runs the normal one from
 * flash. Nothing on the module is written. */
#ifndef NUGGETPET_STARTER_H
#define NUGGETPET_STARTER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    void (*put)(uint8_t b);
    int (*get)(void);                       /* -1 when nothing has come */
    uint32_t (*ms)(void);
} starter_io_t;
typedef enum { STARTER_NOBODY, STARTER_FAILED, STARTER_DONE } starter_result_t;

extern const uint8_t starter_image[];
extern const size_t starter_image_size;

/* NOBODY after about half a second when the module is not in loading mode. */
starter_result_t starter_run(const starter_io_t *io, const uint8_t *image, size_t size);
#endif
