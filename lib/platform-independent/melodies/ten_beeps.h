#pragma once
#include "__init__.h"

constexpr uint16_t ten_beeps_beat_ms = BPM(188);

PROGMEM const Note ten_beeps_notes[] = {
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
