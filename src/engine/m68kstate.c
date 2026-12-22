/* The part of Musashi's CPU state that is plain data (no pointers): what a snapshot holds. */
#include <stddef.h>
#include "m68kcpu.h"
unsigned sd1_cpu_plain_size(void) { return offsetof(m68ki_cpu_core, cyc_instruction); }
