#include <unity.h>
#include "melody.h"

static_assert(melody_count >= 3, "The tests below need three melodies");
constexpr MelodyType first_melody = (MelodyType)0;
constexpr MelodyType middle_melody = (MelodyType)(melody_count / 2);
constexpr MelodyType last_melody = (MelodyType)(melody_count - 1);

void setUp(void)
{
}

void tearDown(void)
{
}

void test_picks_the_only_melody_whatever_the_random_number(void)
{
    const MelodySet melodies = melody_set_of(middle_melody);
    TEST_ASSERT_EQUAL(middle_melody, pick_melody(melodies, 0));
    TEST_ASSERT_EQUAL(middle_melody, pick_melody(melodies, 1));
    TEST_ASSERT_EQUAL(middle_melody, pick_melody(melodies, 0xffff));
}

void test_goes_through_the_melodies_in_order_and_starts_over(void)
{
    const MelodySet melodies = melody_set_of(first_melody) | melody_set_of(middle_melody) | melody_set_of(last_melody);
    TEST_ASSERT_EQUAL(first_melody, pick_melody(melodies, 0));
    TEST_ASSERT_EQUAL(middle_melody, pick_melody(melodies, 1));
    TEST_ASSERT_EQUAL(last_melody, pick_melody(melodies, 2));
    TEST_ASSERT_EQUAL(first_melody, pick_melody(melodies, 3));
    TEST_ASSERT_EQUAL(first_melody, pick_melody(melodies, 0xffff)); // 0xffff = 3 * 0x5555
}

void test_picks_any_of_all_melodies(void)
{
    for (uint8_t i = 0; i < melody_count; i++)
        TEST_ASSERT_EQUAL(i, pick_melody(all_melodies, i));
}

void test_picks_the_first_melody_from_an_empty_set(void)
{
    TEST_ASSERT_EQUAL(first_melody, pick_melody(0, 5));
}

void test_reads_stored_notes(void)
{
    Tone tones[64];
    for (uint8_t i = 0; i < 64; i++)
        tones[i] = (Tone)(1000 + i);
    const StoredNote notes[] = {{0, 1}, {1, 4}, {63, 1}, {63, 4}};
    const Melody melody = {notes, tones, 4, BPM(150)};

    TEST_ASSERT_EQUAL(1000, read_note(melody, 0).pitch);
    TEST_ASSERT_EQUAL(1, read_note(melody, 0).beats);
    TEST_ASSERT_EQUAL(1001, read_note(melody, 1).pitch);
    TEST_ASSERT_EQUAL(4, read_note(melody, 1).beats);
    TEST_ASSERT_EQUAL(1063, read_note(melody, 2).pitch);
    TEST_ASSERT_EQUAL(1, read_note(melody, 2).beats);
    TEST_ASSERT_EQUAL(1063, read_note(melody, 3).pitch);
    TEST_ASSERT_EQUAL(4, read_note(melody, 3).beats);
}

int main()
{
    UNITY_BEGIN();

    RUN_TEST(test_picks_the_only_melody_whatever_the_random_number);
    RUN_TEST(test_goes_through_the_melodies_in_order_and_starts_over);
    RUN_TEST(test_picks_any_of_all_melodies);
    RUN_TEST(test_picks_the_first_melody_from_an_empty_set);
    RUN_TEST(test_reads_stored_notes);

    UNITY_END();
}
