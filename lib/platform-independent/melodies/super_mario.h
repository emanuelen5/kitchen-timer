#pragma once
#include "__init__.h"

constexpr uint16_t super_mario_beat_ms = BPM(188);

PROGMEM const Note super_mario_notes[] = {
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
