#include "melody.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_word_near(x) (*(x))
#define pgm_read_byte_near(x) (*(x))
#endif

PROGMEM const Note beep_melody[] = {
    {NoteC8, 8},
    {NotePause, 8},
    end_of_melody,
};

PROGMEM const Note ten_beeps_melody[] = {
    {NoteC8, 8},
    {NotePause, 8},
    {NoteC8, 8},
    {NotePause, 8},
    {NoteC8, 8},
    {NotePause, 8},
    {NoteC8, 8},
    {NotePause, 8},
    {NoteC8, 8},
    {NotePause, 8},
    {NoteC8, 8},
    {NotePause, 8},
    {NoteC8, 8},
    {NotePause, 8},
    {NoteC8, 8},
    {NotePause, 8},
    {NoteC8, 8},
    {NotePause, 8},
    {NoteC8, 8},
    {NotePause, 8},
    end_of_melody,
};

PROGMEM const Note volume_setting_melody[] = {
    {NoteA6, 1},
    end_of_melody,
};

PROGMEM const Note saw_melody[] = {
    {NoteC7, 1},
    {NoteD7, 1},
    {NoteE7, 1},
    {NoteF7, 1},
    {NoteG7, 1},
    {NoteA7, 1},
    {NoteB7, 1},
    {NoteC8, 1},
    {NoteB7, 1},
    {NoteA7, 1},
    {NoteG7, 1},
    {NoteF7, 1},
    {NoteE7, 1},
    {NoteD7, 1},
    end_of_melody,
};

PROGMEM const Note fur_elise_melody[] = {
    {NoteE6, 4},
    {NoteDS6, 4},
    {NoteE6, 4},
    {NoteDS6, 4},
    {NoteE6, 4},
    {NoteB5, 4},
    {NoteD6, 4},
    {NoteC6, 4},
    {NoteA5, 8},
    {NotePause, 4},
    {NoteC6, 4},
    {NoteE6, 4},
    {NoteA6, 4},
    {NoteB6, 8},
    {NotePause, 4},
    {NoteE6, 4},
    {NoteGS6, 4},
    {NoteB6, 4},
    {NoteC7, 8},
    {NotePause, 4},
    {NoteDS6, 4},
    {NoteE6, 4},
    {NoteDS6, 4},
    {NoteE6, 4},
    {NoteDS6, 4},
    {NoteE6, 4},
    {NoteB5, 4},
    {NoteD6, 4},
    {NoteC6, 4},
    {NoteA5, 8},
    {NotePause, 4},
    {NoteC6, 4},
    {NoteE6, 4},
    {NoteA6, 4},
    {NoteB6, 8},
    {NotePause, 4},
    {NoteE6, 4},
    {NoteC7, 4},
    {NoteB6, 4},
    {NoteA6, 12},
    {NoteDS6, 4},
    end_of_melody,
};

#define STACCATO(N, D) {N, D/2}, {NotePause, D/2}

PROGMEM const Note super_mario_melody[] = {
    // Bar 1-2
    STACCATO(NoteE6, 2),
    STACCATO(NoteE6, 2),
    {NotePause, 2},
    STACCATO(NoteE6, 2),
    {NotePause, 2},
    {NoteC6, 2},
    {NoteE6, 4},
    {NoteG6, 4}, {NotePause, 4},
    {NoteG5, 4}, {NotePause, 4},
    // Bar 3
    {NoteC6, 4}, {NotePause, 2},
    {NoteG5, 4}, {NotePause, 2},
    {NoteE5, 4},
    // Bar 4
    {NotePause, 2},
    {NoteA5, 4}, {NoteB5, 4}, {NoteAS5, 2}, {NoteA5, 4},
    // Bar 5
    {NoteG5, 2}, {NoteE6, 2}, {NotePause, 2}, {NoteG6, 2},
    {NoteA6, 2}, {NotePause, 2}, {NoteF6, 2}, {NoteG6, 2},
    // Bar 6
    {NotePause, 2}, {NoteE6, 2}, {NotePause, 2}, {NoteC6, 2},
    {NoteD6, 2}, {NoteB5, 2}, {NotePause, 4},
    // Bar 7, repeat of bar 3
    {NoteC6, 4}, {NotePause, 2},
    {NoteG5, 4}, {NotePause, 2},
    {NoteE5, 4},
    // // Bar 8
    {NotePause, 2},
    {NoteA5, 4}, {NoteB5, 4}, {NoteAS5, 2}, {NoteA5, 4},
    // // Bar 9
    {NoteG5, 2}, {NoteE6, 2}, {NotePause, 2}, {NoteG6, 2},
    {NoteA6, 2}, {NotePause, 2}, {NoteF6, 2}, {NoteG6, 2},
    // Bar 10
    {NotePause, 2}, {NoteE6, 2}, {NotePause, 2}, {NoteC6, 2},
    {NoteD6, 2}, {NoteB5, 2}, {NotePause, 4},
    // Measure 11-12: Part B - descending run
    {/*left*/NoteC4, 4}, {NoteG6, 2}, {NoteFS6, 2}, {NoteF6, 2}, {NoteDS6, 2}, {/*left*/NoteC5, 2}, {NoteE6, 2},
    // Bar 12
    {/*left*/NoteF4, 2}, {NoteGS5, 2}, {NoteA5, 2}, {NoteC6, 2}, {/*left*/NoteC5, 2}, {NoteA5, 2}, {/*left*/NoteF4, 2}, {NoteD6, 2},
    // Bar 13-14
    {/*left*/NoteC4, 4}, {NoteG6, 2}, {NoteFS6, 2}, {NoteF6, 2}, {NoteDS6, 2}, {/*left*/NoteG4, 2},
    {NoteE6, 4},
    {NoteC7, 2}, {NotePause, 2}, STACCATO(NoteC7, 2), {NoteC7, 4}, {NoteG4, 4},
    // Measure 15-16: Part B repeat
    {/*left*/NoteC4, 4}, {NoteG6, 2}, {NoteFS6, 2}, {NoteF6, 2}, {NoteDS6, 2}, {/*left*/NoteC5, 2}, {NoteE6, 2},
    {/*left*/NoteF4, 2}, {NoteGS5, 2}, {NoteA5, 2}, {NoteC6, 2}, {/*left*/NoteF4, 2}, {NoteA5, 2}, {/*left*/NoteC5, 2}, {NoteD6, 2},
    // Measure 17-18
    {NoteC4, 4}, {NoteDS5, 2}, {NoteGS4, 2}, {NotePause, 2}, {NoteD5, 2}, {NoteAS4, 2},
    {NotePause, 2}, {NoteC5, 6}, STACCATO(NoteG4, 2), {NoteG4, 4}, {NoteC4, 4},
    end_of_melody,
};

PROGMEM const Note last_christmas_melody[] = {
    {NoteE6, 10},
    {NotePause, 2},
    {NoteE6, 6},
    {NotePause, 2},
    {NoteD6, 6},
    {NotePause, 2},
    {NoteA5, 2},
    {NotePause, 2},
    {NoteE6, 2},
    {NotePause, 2},
    {NoteE6, 2},
    {NotePause, 2},
    {NoteFS6, 2},
    {NotePause, 2},
    {NoteD6, 8},
    {NotePause, 4},
    {NoteA5, 2},
    {NotePause, 2},
    {NoteA5, 2},
    {NotePause, 2},
    {NoteE6, 2},
    {NotePause, 2},
    {NoteE6, 2},
    {NotePause, 2},
    {NoteFS6, 4},
    {NotePause, 4},
    {NoteD6, 8},
    {NotePause, 4},
    {NoteA5, 4},
    {NoteCS6, 4},
    {NoteD6, 4},
    {NoteCS6, 4},
    {NoteB5, 14},
    {NotePause, 6},
    {NoteFS6, 10},
    {NotePause, 2},
    {NoteE6, 12},
    {NotePause, 4},
    {NoteB5, 4},
    {NoteFS6, 4},
    {NoteG6, 4},
    {NoteFS6, 4},
    {NoteE6, 10},
    {NotePause, 8},
    {NoteCS6, 4},
    {NoteD6, 4},
    {NoteCS6, 3},
    {NotePause, 1},
    {NoteCS6, 4},
    {NotePause, 4},
    {NoteD6, 4},
    {NotePause, 4},
    {NoteCS6, 4},
    {NotePause, 4},
    {NoteA5, 20},
    {NotePause, 10},
    end_of_melody,
};

PROGMEM const Note started_cue[] = {
    {NoteC7, 1},
    {NoteC8, 2},
    end_of_melody,
};

PROGMEM const Note stopped_cue[] = {
    {NoteC8, 2},
    {NotePause, 2},
    {NoteC7, 2},
    end_of_melody,
};

PROGMEM const Note canceled_cue[] = {
    {NoteC8, 1},
    {NotePause, 1},
    {NoteC8, 1},
    end_of_melody,
};

// Must match the order of the MelodyType enum. Each melody with its tempo in
// quarter notes (4 Note::beats) per minute.
PROGMEM const Melody melodies[] = {
    // Melodies first
    {beep_melody, BPM(188)},
    {ten_beeps_melody, BPM(188)},
    {volume_setting_melody, BPM(188)},
    {saw_melody, BPM(188)},
    {fur_elise_melody, BPM(230)},
    {super_mario_melody, BPM(188)},
    {last_christmas_melody, BPM(298)},
};

// Must match the order of OtherSound enum
PROGMEM const Melody sounds[] = {
    // Sound cues start here
    {started_cue, BPM(188)},
    {stopped_cue, BPM(188)},
    {canceled_cue, BPM(188)},
};

const Note read_note(const Note *melody, uint8_t index)
{
    Note note = {
        (Tone)pgm_read_word_near(&melody[index].pitch),
        pgm_read_byte_near(&melody[index].beats),
    };
    return note;
}

static Melody read_melody(const Melody *table, uint8_t index)
{
    Melody melody = {
        (const Note *)pgm_read_word_near(&table[index].notes),
        pgm_read_word_near(&table[index].beat_ms),
    };
    return melody;
}

Melody get_melody(MelodyType melody)
{
    if (melody >= melody_count)
    {
        return read_melody(melodies, 0); // default to beep melody if invalid melody type
    }
    return read_melody(melodies, melody);
}

Melody get_other_sound(OtherSound sound)
{
    if (sound >= sound_count)
    {
        return read_melody(sounds, 0);
    }
    return read_melody(sounds, sound);
}

bool is_end_of_melody(const Note *note)
{
    return note->pitch == NotePause && note->beats == 0;
}
