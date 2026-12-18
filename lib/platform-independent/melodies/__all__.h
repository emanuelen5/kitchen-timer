// Made by scripts/melody_source.py from the melody files, *.json. Do not
// edit: change those and run the script instead (the melody editor does it
// when saving).
#pragma once
#include "../melody.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#elif !defined(PROGMEM)
#define PROGMEM
#endif

// The notes have a space of their own in the flash, from MELODIES_START up
// to MELODIES_END (see platformio.ini), so that changing a melody doesn't
// move the code. Without one, they are with the other PROGMEM data.
#ifdef MELODIES_START
#define MELODY_DATA __attribute__((section(".melodies")))
#else
#define MELODY_DATA PROGMEM
#endif

MELODY_DATA const Tone beep_tones[] = {
    NoteC8,
    NotePause,
};
MELODY_DATA const StoredNote beep_notes[] = {
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
};

MELODY_DATA const Tone ten_beeps_tones[] = {
    NoteC8,
    NotePause,
};
MELODY_DATA const StoredNote ten_beeps_notes[] = {
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
    {0, 4}, // NoteC8
    {0, 4}, // NoteC8
    {1, 4}, // NotePause
    {1, 4}, // NotePause
};

MELODY_DATA const Tone volume_setting_tones[] = {
    NoteA6,
};
MELODY_DATA const StoredNote volume_setting_notes[] = {
    {0, 1}, // NoteA6
};

MELODY_DATA const Tone saw_tones[] = {
    NoteC7,
    NoteD7,
    NoteE7,
    NoteF7,
    NoteG7,
    NoteA7,
    NoteB7,
    NoteC8,
};
MELODY_DATA const StoredNote saw_notes[] = {
    {0, 1}, // NoteC7
    {1, 1}, // NoteD7
    {2, 1}, // NoteE7
    {3, 1}, // NoteF7
    {4, 1}, // NoteG7
    {5, 1}, // NoteA7
    {6, 1}, // NoteB7
    {7, 1}, // NoteC8
    {6, 1}, // NoteB7
    {5, 1}, // NoteA7
    {4, 1}, // NoteG7
    {3, 1}, // NoteF7
    {2, 1}, // NoteE7
    {1, 1}, // NoteD7
};

MELODY_DATA const Tone fur_elise_tones[] = {
    NoteE6,
    NoteDS6,
    NoteB5,
    NoteD6,
    NoteC6,
    NoteA5,
    NotePause,
    NoteA6,
    NoteB6,
    NoteGS6,
    NoteC7,
};
MELODY_DATA const StoredNote fur_elise_notes[] = {
    {0, 4}, // NoteE6
    {1, 4}, // NoteDS6
    {0, 4}, // NoteE6
    {1, 4}, // NoteDS6
    {0, 4}, // NoteE6
    {2, 4}, // NoteB5
    {3, 4}, // NoteD6
    {4, 4}, // NoteC6
    {5, 4}, // NoteA5
    {5, 4}, // NoteA5
    {6, 4}, // NotePause
    {4, 4}, // NoteC6
    {0, 4}, // NoteE6
    {7, 4}, // NoteA6
    {8, 4}, // NoteB6
    {8, 4}, // NoteB6
    {6, 4}, // NotePause
    {0, 4}, // NoteE6
    {9, 4}, // NoteGS6
    {8, 4}, // NoteB6
    {10, 4}, // NoteC7
    {10, 4}, // NoteC7
    {6, 4}, // NotePause
    {1, 4}, // NoteDS6
    {0, 4}, // NoteE6
    {1, 4}, // NoteDS6
    {0, 4}, // NoteE6
    {1, 4}, // NoteDS6
    {0, 4}, // NoteE6
    {2, 4}, // NoteB5
    {3, 4}, // NoteD6
    {4, 4}, // NoteC6
    {5, 4}, // NoteA5
    {5, 4}, // NoteA5
    {6, 4}, // NotePause
    {4, 4}, // NoteC6
    {0, 4}, // NoteE6
    {7, 4}, // NoteA6
    {8, 4}, // NoteB6
    {8, 4}, // NoteB6
    {6, 4}, // NotePause
    {0, 4}, // NoteE6
    {10, 4}, // NoteC7
    {8, 4}, // NoteB6
    {7, 4}, // NoteA6
    {7, 4}, // NoteA6
    {7, 4}, // NoteA6
    {1, 4}, // NoteDS6
};

MELODY_DATA const Tone super_mario_tones[] = {
    NoteE6,
    NotePause,
    NoteC6,
    NoteG6,
    NoteG5,
    NoteE5,
    NoteA5,
    NoteB5,
    NoteAS5,
    NoteA6,
    NoteF6,
    NoteD6,
    NoteC4,
    NoteFS6,
    NoteDS6,
    NoteC5,
    NoteF4,
    NoteGS5,
    NoteG4,
    NoteC7,
    NoteDS5,
    NoteGS4,
    NoteD5,
    NoteAS4,
};
MELODY_DATA const StoredNote super_mario_notes[] = {
    {0, 1}, // NoteE6
    {1, 1}, // NotePause
    {0, 1}, // NoteE6
    {1, 3}, // NotePause
    {0, 1}, // NoteE6
    {1, 3}, // NotePause
    {2, 2}, // NoteC6
    {0, 4}, // NoteE6
    {3, 4}, // NoteG6
    {1, 4}, // NotePause
    {4, 4}, // NoteG5
    {1, 4}, // NotePause
    {2, 4}, // NoteC6
    {1, 2}, // NotePause
    {4, 4}, // NoteG5
    {1, 2}, // NotePause
    {5, 4}, // NoteE5
    {1, 2}, // NotePause
    {6, 4}, // NoteA5
    {7, 4}, // NoteB5
    {8, 2}, // NoteAS5
    {6, 4}, // NoteA5
    {4, 2}, // NoteG5
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {3, 2}, // NoteG6
    {9, 2}, // NoteA6
    {1, 2}, // NotePause
    {10, 2}, // NoteF6
    {3, 2}, // NoteG6
    {1, 2}, // NotePause
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {2, 2}, // NoteC6
    {11, 2}, // NoteD6
    {7, 2}, // NoteB5
    {1, 4}, // NotePause
    {2, 4}, // NoteC6
    {1, 2}, // NotePause
    {4, 4}, // NoteG5
    {1, 2}, // NotePause
    {5, 4}, // NoteE5
    {1, 2}, // NotePause
    {6, 4}, // NoteA5
    {7, 4}, // NoteB5
    {8, 2}, // NoteAS5
    {6, 4}, // NoteA5
    {4, 2}, // NoteG5
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {3, 2}, // NoteG6
    {9, 2}, // NoteA6
    {1, 2}, // NotePause
    {10, 2}, // NoteF6
    {3, 2}, // NoteG6
    {1, 2}, // NotePause
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {2, 2}, // NoteC6
    {11, 2}, // NoteD6
    {7, 2}, // NoteB5
    {1, 4}, // NotePause
    {12, 4}, // NoteC4
    {3, 2}, // NoteG6
    {13, 2}, // NoteFS6
    {10, 2}, // NoteF6
    {14, 2}, // NoteDS6
    {15, 2}, // NoteC5
    {0, 2}, // NoteE6
    {16, 2}, // NoteF4
    {17, 2}, // NoteGS5
    {6, 2}, // NoteA5
    {2, 2}, // NoteC6
    {15, 2}, // NoteC5
    {6, 2}, // NoteA5
    {16, 2}, // NoteF4
    {11, 2}, // NoteD6
    {12, 4}, // NoteC4
    {3, 2}, // NoteG6
    {13, 2}, // NoteFS6
    {10, 2}, // NoteF6
    {14, 2}, // NoteDS6
    {18, 2}, // NoteG4
    {0, 4}, // NoteE6
    {19, 2}, // NoteC7
    {1, 2}, // NotePause
    {19, 1}, // NoteC7
    {1, 1}, // NotePause
    {19, 4}, // NoteC7
    {18, 4}, // NoteG4
    {12, 4}, // NoteC4
    {3, 2}, // NoteG6
    {13, 2}, // NoteFS6
    {10, 2}, // NoteF6
    {14, 2}, // NoteDS6
    {15, 2}, // NoteC5
    {0, 2}, // NoteE6
    {16, 2}, // NoteF4
    {17, 2}, // NoteGS5
    {6, 2}, // NoteA5
    {2, 2}, // NoteC6
    {16, 2}, // NoteF4
    {6, 2}, // NoteA5
    {15, 2}, // NoteC5
    {11, 2}, // NoteD6
    {12, 4}, // NoteC4
    {20, 2}, // NoteDS5
    {21, 2}, // NoteGS4
    {1, 2}, // NotePause
    {22, 2}, // NoteD5
    {23, 2}, // NoteAS4
    {1, 2}, // NotePause
    {15, 4}, // NoteC5
    {15, 2}, // NoteC5
    {18, 1}, // NoteG4
    {1, 1}, // NotePause
    {18, 4}, // NoteG4
    {12, 4}, // NoteC4
};

MELODY_DATA const Tone last_christmas_tones[] = {
    NoteE6,
    NotePause,
    NoteD6,
    NoteA5,
    NoteFS6,
    NoteFS5,
    NoteCS6,
    NoteB5,
    NoteG6,
};
MELODY_DATA const StoredNote last_christmas_notes[] = {
    {0, 4}, // NoteE6
    {0, 4}, // NoteE6
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {0, 4}, // NoteE6
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {2, 4}, // NoteD6
    {2, 2}, // NoteD6
    {1, 2}, // NotePause
    {3, 2}, // NoteA5
    {1, 2}, // NotePause
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {4, 2}, // NoteFS6
    {1, 2}, // NotePause
    {2, 4}, // NoteD6
    {2, 4}, // NoteD6
    {1, 4}, // NotePause
    {5, 2}, // NoteFS5
    {1, 2}, // NotePause
    {3, 2}, // NoteA5
    {1, 2}, // NotePause
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {4, 4}, // NoteFS6
    {1, 4}, // NotePause
    {2, 4}, // NoteD6
    {2, 4}, // NoteD6
    {1, 4}, // NotePause
    {3, 4}, // NoteA5
    {6, 4}, // NoteCS6
    {2, 4}, // NoteD6
    {6, 4}, // NoteCS6
    {7, 4}, // NoteB5
    {7, 4}, // NoteB5
    {7, 4}, // NoteB5
    {7, 2}, // NoteB5
    {1, 4}, // NotePause
    {1, 2}, // NotePause
    {4, 4}, // NoteFS6
    {4, 4}, // NoteFS6
    {4, 2}, // NoteFS6
    {1, 2}, // NotePause
    {0, 4}, // NoteE6
    {0, 4}, // NoteE6
    {0, 4}, // NoteE6
    {0, 2}, // NoteE6
    {1, 2}, // NotePause
    {7, 4}, // NoteB5
    {4, 4}, // NoteFS6
    {8, 4}, // NoteG6
    {4, 4}, // NoteFS6
    {0, 4}, // NoteE6
    {0, 4}, // NoteE6
    {0, 4}, // NoteE6
    {1, 4}, // NotePause
    {7, 4}, // NoteB5
    {6, 4}, // NoteCS6
    {2, 4}, // NoteD6
    {6, 3}, // NoteCS6
    {1, 1}, // NotePause
    {6, 4}, // NoteCS6
    {1, 4}, // NotePause
    {2, 4}, // NoteD6
    {1, 4}, // NotePause
    {6, 4}, // NoteCS6
    {1, 4}, // NotePause
    {3, 4}, // NoteA5
    {3, 4}, // NoteA5
    {3, 4}, // NoteA5
    {3, 4}, // NoteA5
    {3, 4}, // NoteA5
    {1, 4}, // NotePause
    {1, 4}, // NotePause
};

MELODY_DATA const Tone timer_started_tones[] = {
    NoteC7,
    NoteC8,
};
MELODY_DATA const StoredNote timer_started_notes[] = {
    {0, 1}, // NoteC7
    {1, 2}, // NoteC8
};

MELODY_DATA const Tone timer_stopped_tones[] = {
    NoteC8,
    NotePause,
    NoteC7,
};
MELODY_DATA const StoredNote timer_stopped_notes[] = {
    {0, 2}, // NoteC8
    {1, 2}, // NotePause
    {2, 2}, // NoteC7
};

MELODY_DATA const Tone timer_canceled_tones[] = {
    NoteC8,
    NotePause,
};
MELODY_DATA const StoredNote timer_canceled_notes[] = {
    {0, 1}, // NoteC8
    {1, 1}, // NotePause
    {0, 1}, // NoteC8
};

// In the order of MelodyType
PROGMEM const Melody melodies[] = {
    {beep_notes, beep_tones, 4, BPM(188), false},
    {ten_beeps_notes, ten_beeps_tones, 40, BPM(188), false},
    {volume_setting_notes, volume_setting_tones, 1, BPM(188), false},
    {saw_notes, saw_tones, 14, BPM(188), false},
    {fur_elise_notes, fur_elise_tones, 48, BPM(230), false},
    {super_mario_notes, super_mario_tones, 118, BPM(188), false},
    {last_christmas_notes, last_christmas_tones, 79, BPM(220), false},
};

// In the order of OtherSound
PROGMEM const Melody sounds[] = {
    {timer_started_notes, timer_started_tones, 2, BPM(188), false},
    {timer_stopped_notes, timer_stopped_tones, 3, BPM(188), false},
    {timer_canceled_notes, timer_canceled_tones, 3, BPM(188), false},
};

#ifdef MELODIES_START
static_assert(MELODIES_START
                  + sizeof(beep_tones) + sizeof(beep_notes)
                  + sizeof(ten_beeps_tones) + sizeof(ten_beeps_notes)
                  + sizeof(volume_setting_tones) + sizeof(volume_setting_notes)
                  + sizeof(saw_tones) + sizeof(saw_notes)
                  + sizeof(fur_elise_tones) + sizeof(fur_elise_notes)
                  + sizeof(super_mario_tones) + sizeof(super_mario_notes)
                  + sizeof(last_christmas_tones) + sizeof(last_christmas_notes)
                  + sizeof(timer_started_tones) + sizeof(timer_started_notes)
                  + sizeof(timer_stopped_tones) + sizeof(timer_stopped_notes)
                  + sizeof(timer_canceled_tones) + sizeof(timer_canceled_notes)
              <= MELODIES_END,
              "The melodies don't fit in their space: give them more in platformio.ini");
#endif
