#pragma once
#define PROGMEM
#define PGM_P const char *
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define strlen_P strlen
#define memcpy_P memcpy
#define strcpy_P strcpy
