#ifndef LIB_MELODY_H
#define LIB_MELODY_H

#include <stdint.h>

// Each melody and sound cue is a JSON file of its own in melodies/, named
// after its value in the enums, and melodies/__order__.json gives their order.
// The enums, and the notes and tables that melody.cpp reads, are made from
// those files by scripts/melody_source.py: run it after changing them by hand
// (the melody editor does it when saving).
#include "melodies/__enums__.h"

enum Tone
{
    NotePause = 0,
    NoteA3 = 220,
    NoteAS3 = 233,
    NoteB3 = 247,
    NoteC4 = 262,
    NoteCS4 = 277,
    NoteD4 = 294,
    NoteDS4 = 311,
    NoteE4 = 330,
    NoteF4 = 349,
    NoteFS4 = 370,
    NoteG4 = 392,
    NoteGS4 = 415,
    NoteA4 = 440,
    NoteAS4 = 466,
    NoteB4 = 494,
    NoteC5 = 523,
    NoteCS5 = 554,
    NoteD5 = 587,
    NoteDS5 = 622,
    NoteE5 = 659,
    NoteF5 = 698,
    NoteFS5 = 740,
    NoteG5 = 784,
    NoteGS5 = 831,
    NoteA5 = 880,
    NoteAS5 = 932,
    NoteB5 = 988,
    NoteC6 = 1047,
    NoteCS6 = 1109,
    NoteD6 = 1175,
    NoteDS6 = 1245,
    NoteE6 = 1319,
    NoteF6 = 1397,
    NoteFS6 = 1480,
    NoteG6 = 1568,
    NoteGS6 = 1661,
    NoteA6 = 1760,
    NoteAS6 = 1865,
    NoteB6 = 1976,
    NoteC7 = 2093,
    NoteCS7 = 2217,
    NoteD7 = 2349,
    NoteDS7 = 2489,
    NoteE7 = 2637,
    NoteF7 = 2794,
    NoteFS7 = 2960,
    NoteG7 = 3136,
    NoteGS7 = 3322,
    NoteA7 = 3520,
    NoteAS7 = 3729,
    NoteB7 = 3951,
    NoteC8 = 4186,
    NoteCS8 = 4435,
    NoteD8 = 4699,
    NoteDS8 = 4978,
    NoteE8 = 5274,
    NoteF8 = 5588,
    NoteFS8 = 5920,
    NoteG8 = 6272,
    NoteGS8 = 6645,
    NoteA8 = 7040,
    NoteAS8 = 7459,
    NoteB8 = 7902,
    NoteC9 = 8372,
};

// A note, or a chord of two notes that play together. The buzzer plays one tone
// at a time, so it plays a chord as an arpeggio, switching between the two.
struct Note
{
    enum Tone pitch;       // The only tone, or the highest of a chord
    enum Tone chord_pitch; // The other tone of a chord. NotePause for no chord
    uint8_t beats;         // Length in sixteenth notes
};

// A note as the flash has it, in a byte. Longer notes are stored as several in
// a row, which sound like one.
struct StoredNote
{
    uint8_t packed; // A position in Melody::tones (see has_chords) in the upper 6 bits, beats - 1 in the lower 2

    // With 1 to 4 beats
    constexpr StoredNote(uint8_t tone_position, uint8_t beats) : packed(tone_position << 2 | (beats - 1)) {}
};
static_assert(sizeof(StoredNote) == 1, "Long melodies need small notes to fit in the flash");

// The length in ms of one Note::beats (a sixteenth note) at a tempo of `bpm`
// quarter notes per minute, rounded to whole milliseconds. For Melody::beat_ms,
// so that the compiler works it out instead of the buzzer.
#define BPM(bpm) ((60000U / 4 + (bpm) / 2) / (bpm))

struct Melody
{
    const StoredNote *notes;
    const Tone *tones;   // The ones that the notes use, at most 64 positions
    uint16_t note_count; // Of StoredNotes
    uint16_t beat_ms;    // Length of one Note::beats, from BPM()
    bool has_chords;     // Then tones has two at each position: Note::pitch and Note::chord_pitch
};

// A set of melodies: bit n is MelodyType n
typedef uint16_t MelodySet;
static_assert(melody_count <= 16, "A MelodySet has a bit for each MelodyType");
constexpr MelodySet all_melodies = (MelodySet)((1UL << melody_count) - 1);

constexpr MelodySet melody_set_of(MelodyType melody)
{
    return (MelodySet)(1U << melody);
}

const Note read_note(const Melody &melody, uint16_t index);
Melody get_melody(MelodyType melody);
Melody get_other_sound(OtherSound cue);

// One of the melodies in `melodies` (the first melody if there are none),
// chosen by `random`. Over `random` from 0 up, it goes through them in the
// order of MelodyType and starts over, so each is as likely as the others.
MelodyType pick_melody(MelodySet melodies, uint16_t random);

#endif // LIB_MELODY_H
