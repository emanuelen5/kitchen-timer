// Included at the top of every melody file, so that it has what it needs,
// also when opened on its own, e.g. in an editor. Files named __*__.h here
// are not melodies.
#pragma once
#include "../melody.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#elif !defined(PROGMEM)
#define PROGMEM
#endif

// A note played for half its length, then a pause for the other half
#define STACCATO(N, D) {N, D/2}, {NotePause, D/2}
