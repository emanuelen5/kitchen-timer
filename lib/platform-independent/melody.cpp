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

const Note read_note(const Melody &melody, uint16_t index)
{
    const uint8_t packed = pgm_read_byte_near(&melody.notes[index].packed);
    const uint8_t tone_position = packed >> 2;
    const Tone *tones = melody.has_chords ? &melody.tones[2 * tone_position] : &melody.tones[tone_position];
    Note note = {
        (Tone)pgm_read_word_near(tones),
        melody.has_chords ? (Tone)pgm_read_word_near(tones + 1) : NotePause,
        (uint8_t)((packed & 0b11) + 1),
    };
    return note;
}

static Melody read_melody(const Melody *table, uint8_t index)
{
    Melody melody = {
        (const StoredNote *)pgm_read_word_near(&table[index].notes),
        (const Tone *)pgm_read_word_near(&table[index].tones),
        pgm_read_word_near(&table[index].note_count),
        pgm_read_word_near(&table[index].beat_ms),
        (bool)pgm_read_byte_near(&table[index].has_chords),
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
