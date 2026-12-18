#include <unity.h>
#include <vector>
#include "buzzer.h"
#include "melody.h"

// Test doubles for the platform: a one-tone mailbox, played by tick() the
// same way as the 1 ms timer interrupt does on the ATmega328
struct PlayedTone
{
    uint16_t at;
    uint16_t frequency;
    uint8_t volume;
    uint16_t chord_frequency; // NotePause for no chord

    PlayedTone(uint16_t at = 0, uint16_t frequency = 0, uint8_t volume = 0, uint16_t chord_frequency = NotePause)
        : at(at), frequency(frequency), volume(volume), chord_frequency(chord_frequency) {}
};

static uint16_t now_ms;
static bool scheduled;
static PlayedTone scheduled_tone;
static std::vector<PlayedTone> played;
static uint16_t cancel_count;

uint16_t millis(void) { return now_ms; }
bool tone_is_scheduled(void) { return scheduled; }
void schedule_tone(uint16_t due_at, uint16_t frequency, uint16_t chord_frequency, uint8_t volume)
{
    scheduled_tone = {due_at, frequency, volume, chord_frequency};
    scheduled = true;
}
void cancel_scheduled_tone(void)
{
    scheduled = false;
    cancel_count++;
}

static void tick(void)
{
    now_ms++;
    const bool tone_is_due = (int16_t)(now_ms - scheduled_tone.at) >= 0;
    if (tone_is_due && scheduled)
    {
        played.push_back({now_ms, scheduled_tone.frequency, scheduled_tone.volume, scheduled_tone.chord_frequency});
        scheduled = false;
    }
}

// A main loop that only gets to service the buzzer every `loop_period_ms`
static void run_for(Buzzer &buzzer, uint16_t ms, uint16_t loop_period_ms = 1)
{
    for (uint16_t i = 1; i <= ms; i++)
    {
        tick();
        if (i % loop_period_ms == 0)
            buzzer.service();
    }
}

static void assert_played(const std::vector<PlayedTone> &expected)
{
    TEST_ASSERT_EQUAL_MESSAGE(expected.size(), played.size(), "Number of played tones");
    for (size_t i = 0; i < expected.size(); i++)
    {
        TEST_ASSERT_EQUAL_UINT16_MESSAGE(expected[i].at, played[i].at, "Start time");
        TEST_ASSERT_EQUAL_UINT16_MESSAGE(expected[i].frequency, played[i].frequency, "Frequency");
        TEST_ASSERT_EQUAL_UINT16_MESSAGE(expected[i].chord_frequency, played[i].chord_frequency, "Chord frequency");
    }
}

// 150 quarter notes per minute make a sixteenth note (one Note::beats) 100 ms
const uint16_t beat = 100;

// Positions in these tones
enum { pause, a5, c6, e6 };
const Tone tones[] = {NotePause, NoteA5, NoteC6, NoteE6};

const StoredNote three_notes_notes[] = {
    {c6, 1},
    {pause, 2},
    {e6, 3},
};
const Melody three_notes = {three_notes_notes, tones, 3, BPM(150), false};
const uint16_t three_notes_ms = 6 * beat;

const StoredNote one_note_notes[] = {
    {a5, 1},
};
const Melody one_note = {one_note_notes, tones, 1, BPM(150), false};

// Two tones at each position: a chord, or a tone and the pause
enum { no_chord, e6_c6, a5_alone };
const Tone chord_tones[] = {NotePause, NotePause, NoteE6, NoteC6, NoteA5, NotePause};
const StoredNote chords_notes[] = {
    {e6_c6, 2},
    {a5_alone, 1},
    {no_chord, 1},
};
const Melody chords = {chords_notes, chord_tones, 3, BPM(150), true};

const uint16_t start = 1000;
// Started on the tick after start_melody(), then back to back
const std::vector<PlayedTone> three_notes_played = {
    {start + 1, NoteC6, 0},
    {start + 1 + beat, NotePause, 0},
    {start + 1 + 3 * beat, NoteE6, 0},
    {start + 1 + three_notes_ms, NotePause, 0},
};

void setUp(void)
{
    now_ms = start;
    scheduled = false;
    scheduled_tone = {};
    played.clear();
    cancel_count = 0;
}

void tearDown(void) {}

void test_notes_start_on_schedule(void)
{
    Buzzer buzzer;
    buzzer.start_melody(three_notes, 0);
    run_for(buzzer, three_notes_ms + 100);

    assert_played(three_notes_played);
}

void test_notes_keep_their_timing_when_the_main_loop_is_slow(void)
{
    Buzzer buzzer;
    buzzer.start_melody(three_notes, 0);
    // As long as each note is scheduled before the previous one ends
    run_for(buzzer, three_notes_ms + 100, beat - 10);

    assert_played(three_notes_played);
}

void test_a_very_late_main_loop_only_delays_that_note(void)
{
    Buzzer buzzer;
    buzzer.start_melody(three_notes, 0);
    const uint16_t stall_ms = beat + 20;
    run_for(buzzer, stall_ms, stall_ms); // Services once, at the very end
    run_for(buzzer, three_notes_ms);

    assert_played({
        {start + 1, NoteC6, 0},
        {start + stall_ms + 1, NotePause, 0}, // On the tick after it was scheduled
        {start + 1 + 3 * beat, NoteE6, 0},        // Back on schedule
        {start + 1 + three_notes_ms, NotePause, 0},
    });
}

void test_finishes_when_the_last_note_ends(void)
{
    Buzzer buzzer;
    buzzer.start_melody(three_notes, 0);
    run_for(buzzer, three_notes_ms);
    TEST_ASSERT_FALSE(buzzer.is_finished());

    run_for(buzzer, 1);
    TEST_ASSERT_TRUE(buzzer.is_finished());
}

void test_repeats_continue_without_a_gap(void)
{
    Buzzer buzzer;
    buzzer.start_melody(three_notes, 1);
    run_for(buzzer, 2 * three_notes_ms);
    TEST_ASSERT_FALSE(buzzer.is_finished());
    run_for(buzzer, 100);
    TEST_ASSERT_TRUE(buzzer.is_finished());

    const uint16_t second = start + three_notes_ms;
    assert_played({
        {start + 1, NoteC6, 0},
        {start + 1 + beat, NotePause, 0},
        {start + 1 + 3 * beat, NoteE6, 0},
        {second + 1, NoteC6, 0},
        {second + 1 + beat, NotePause, 0},
        {second + 1 + 3 * beat, NoteE6, 0},
        {second + 1 + three_notes_ms, NotePause, 0},
    });
}

void test_repeating_forever_keeps_the_rhythm(void)
{
    // A beep of 8 beats, then a pause of 8 beats, at the tempo in melody.cpp.
    // Each is stored as two of 4 beats.
    const uint16_t half_period = 8 * get_melody(beep).beat_ms;
    Buzzer buzzer;
    buzzer.start_melody(beep); // Repeats forever by default
    run_for(buzzer, 40 * half_period, 30);

    TEST_ASSERT_FALSE(buzzer.is_finished());
    TEST_ASSERT_EQUAL(80, played.size());
    for (uint16_t i = 0; i < played.size(); i++)
    {
        TEST_ASSERT_EQUAL_UINT16(start + 1 + i * half_period / 2, played[i].at);
        TEST_ASSERT_EQUAL_UINT16(i / 2 % 2 == 0 ? NoteC8 : NotePause, played[i].frequency);
    }
}

void test_plays_a_melody_with_thousands_of_notes_and_repeats_it(void)
{
    const uint16_t count = 3000;
    const Tone tones[] = {NoteC6, NoteD6, NoteE6, NoteF6, NoteG6}; // So that it doesn't repeat every 256 notes
    std::vector<StoredNote> notes;
    for (uint16_t i = 0; i < count; i++)
        notes.push_back({(uint8_t)(i % 5), 1});
    const Melody melody = {notes.data(), tones, count, 20, false};

    Buzzer buzzer;
    buzzer.start_melody(melody, 1);
    run_for(buzzer, count * 20);
    run_for(buzzer, count * 20 + 1);

    TEST_ASSERT_EQUAL(2 * count + 1, played.size());
    for (uint16_t i = 0; i < 2 * count; i++)
    {
        TEST_ASSERT_EQUAL_UINT16((uint16_t)(start + 1 + 20UL * i), played[i].at);
        TEST_ASSERT_EQUAL_UINT16(tones[i % count % 5], played[i].frequency);
    }
    TEST_ASSERT_TRUE(buzzer.is_finished());
}

void test_the_tempo_sets_the_note_lengths(void)
{
    // 60 quarter notes per minute make a sixteenth note 250 ms
    const Melody slow = {three_notes_notes, tones, 3, BPM(60), false};
    Buzzer buzzer;
    buzzer.start_melody(slow, 0);
    run_for(buzzer, 6 * 250 + 100);

    assert_played({
        {start + 1, NoteC6, 0},
        {start + 1 + 250, NotePause, 0},
        {start + 1 + 3 * 250, NoteE6, 0},
        {start + 1 + 6 * 250, NotePause, 0},
    });
}

void test_bpm_gives_the_sixteenth_note_in_whole_milliseconds(void)
{
    TEST_ASSERT_EQUAL_UINT16(250, BPM(60));
    TEST_ASSERT_EQUAL_UINT16(125, BPM(120));
    TEST_ASSERT_EQUAL_UINT16(80, BPM(188)); // 79.79 ms, rounded
    TEST_ASSERT_EQUAL_UINT16(79, BPM(190)); // 78.95 ms, rounded
    TEST_ASSERT_EQUAL_UINT16(59, BPM(255)); // 58.82 ms, rounded
    TEST_ASSERT_EQUAL_UINT16(15000, BPM(1));
}

void test_stop_cancels_the_scheduled_tone(void)
{
    Buzzer buzzer;
    buzzer.start_melody(three_notes, 0);
    run_for(buzzer, 10);
    TEST_ASSERT_TRUE(tone_is_scheduled());

    buzzer.stop();
    TEST_ASSERT_EQUAL(1, cancel_count);
    TEST_ASSERT_TRUE(buzzer.is_finished());

    run_for(buzzer, three_notes_ms);
    TEST_ASSERT_EQUAL(1, played.size());
}

void test_starting_a_melody_replaces_the_scheduled_tone(void)
{
    Buzzer buzzer;
    buzzer.start_melody(three_notes, 0);
    run_for(buzzer, 10);
    buzzer.start_melody(one_note, 0);
    run_for(buzzer, 2 * beat);

    assert_played({
        {start + 1, NoteC6, 0},
        {start + 10 + 1, NoteA5, 0},
        {start + 10 + 1 + beat, NotePause, 0},
    });
}

void test_keeps_the_timing_when_millis_wraps_around(void)
{
    now_ms = 65500;
    Buzzer buzzer;
    buzzer.start_melody(three_notes, 0);
    run_for(buzzer, three_notes_ms + 100, 25);

    assert_played({
        {(uint16_t)(65500 + 1), NoteC6, 0},
        {(uint16_t)(65500 + 1 + beat), NotePause, 0},
        {(uint16_t)(65500 + 1 + 3 * beat), NoteE6, 0},
        {(uint16_t)(65500 + 1 + three_notes_ms), NotePause, 0},
    });
}

void test_volume_is_passed_on(void)
{
    Buzzer buzzer;
    buzzer.set_volume(3);
    buzzer.start_melody(one_note, 0);
    run_for(buzzer, 1);

    TEST_ASSERT_EQUAL(1, played.size());
    TEST_ASSERT_EQUAL_UINT8(3, played[0].volume);
}

void test_a_chord_passes_on_its_other_tone(void)
{
    Buzzer buzzer;
    buzzer.start_melody(chords, 0);
    run_for(buzzer, 5 * beat);

    assert_played({
        {start + 1, NoteE6, 0, NoteC6},
        {start + 1 + 2 * beat, NoteA5, 0, NotePause},
        {start + 1 + 3 * beat, NotePause, 0, NotePause},
        {start + 1 + 4 * beat, NotePause, 0, NotePause},
    });
}

int main()
{
    UNITY_BEGIN();

    RUN_TEST(test_notes_start_on_schedule);
    RUN_TEST(test_notes_keep_their_timing_when_the_main_loop_is_slow);
    RUN_TEST(test_a_very_late_main_loop_only_delays_that_note);
    RUN_TEST(test_finishes_when_the_last_note_ends);
    RUN_TEST(test_repeats_continue_without_a_gap);
    RUN_TEST(test_repeating_forever_keeps_the_rhythm);
    RUN_TEST(test_plays_a_melody_with_thousands_of_notes_and_repeats_it);
    RUN_TEST(test_the_tempo_sets_the_note_lengths);
    RUN_TEST(test_bpm_gives_the_sixteenth_note_in_whole_milliseconds);
    RUN_TEST(test_stop_cancels_the_scheduled_tone);
    RUN_TEST(test_starting_a_melody_replaces_the_scheduled_tone);
    RUN_TEST(test_keeps_the_timing_when_millis_wraps_around);
    RUN_TEST(test_volume_is_passed_on);
    RUN_TEST(test_a_chord_passes_on_its_other_tone);

    UNITY_END();

    return 0;
}
