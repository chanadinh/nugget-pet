/* Reads a small JPEG block by block, without room for the whole picture. Plain C with no hardware.
 * Only what gen_photos.py makes: baseline, three colours, 4:2:0, tables shared by all pictures. */
#ifndef JPEG_H
#define JPEG_H
#include <stdbool.h>
#include <stdint.h>
typedef struct { uint8_t count[16], value[162]; } jpeg_code_t;
extern const uint8_t jpeg_quant[2][64], jpeg_zigzag[64];
extern const jpeg_code_t jpeg_code[4];
/* Films are kept rougher and have their own codes: these tables until the next call; NULL for those of the photos. */
void jpeg_rough(const uint8_t quant[2][64], const jpeg_code_t code[4]);
/* Calls `block` for each 16 x 16 dots at column x, row y; the last ones reach past the picture's edge. */
typedef void (*jpeg_block_t)(void *with, int x, int y, const uint8_t rgb[16 * 16 * 3]);
bool jpeg_read(const uint8_t *data, uint32_t size, int w, int h, jpeg_block_t block, void *with);
#endif
