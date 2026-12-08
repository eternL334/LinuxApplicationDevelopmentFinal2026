#ifndef ERGOPW_INTERNAL_H
#define ERGOPW_INTERNAL_H

#include "ergopw.h"
#include <stdint.h>

enum { LETTERS = 26, PAIRS = LETTERS * LETTERS, TICKS = 65536 };

struct ergopw_model {
    uint32_t start[PAIRS];
    uint32_t next[PAIRS][LETTERS];
};

#endif
