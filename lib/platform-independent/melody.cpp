#include "melody.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_word_near(x) (*(x))
#define pgm_read_byte_near(x) (*(x))
#endif

// Every melody and sound, and the tables melodies[] and sounds[]
#include "melodies/__all__.h"

static_assert(sizeof(melodies) / sizeof(melodies[0]) == melody_count, "A melody for each MelodyType");
static_assert(sizeof(sounds) / sizeof(sounds[0]) == sound_count, "A sound for each OtherSound");

const Note read_note(const Note *melody, uint16_t index)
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

MelodyType pick_melody(MelodySet melodies, uint16_t random)
{
    uint8_t count = 0;
    for (uint8_t i = 0; i < melody_count; i++)
    {
        if (melodies & melody_set_of((MelodyType)i))
            count++;
    }
    if (count == 0)
        return (MelodyType)0;

    uint8_t skip = random % count;
    for (uint8_t i = 0; i < melody_count; i++)
    {
        if (!(melodies & melody_set_of((MelodyType)i)))
            continue;
        if (skip == 0)
            return (MelodyType)i;
        skip--;
    }
    return (MelodyType)0; // Not reached
}
