#include "buzzer.h"
#include "melody.h"

// Provided by the platform (scheduled_tone.h on the ATmega328). Declared here
// to avoid linker issues on desktop builds.
//
// The platform holds one scheduled tone and starts it by itself when it is
// due, so the main loop only has to schedule the next note some time during
// the current one.
bool tone_is_scheduled(void);
void schedule_tone(uint16_t due_at, uint16_t frequency, uint8_t volume);
void cancel_scheduled_tone(void);
uint16_t millis(void);

Buzzer::Buzzer() : melody(nullptr),
                   note_index(0),
                   next_due_at(0),
                   reached_end(false),
                   volume(max_volume),
                   repeats(0)
{
}

void Buzzer::start_melody(MelodyType melody, uint8_t repeats)
{
    this->start_melody(get_melody(melody), repeats);
}

void Buzzer::start_melody(const Note *melody, uint8_t repeats)
{
    this->melody = melody;
    this->repeats = repeats;
    this->note_index = 0;
    this->reached_end = false;
    // As soon as possible. Working out the tone's settings can take past the
    // next tick, in which case the first note starts a millisecond or two
    // late and is that much shorter; the notes after it are on schedule.
    this->next_due_at = millis() + 1;
    // Replaces any tone that is still scheduled from before
    this->schedule_next_note();
}

void Buzzer::service(void)
{
    const bool is_playing = this->melody != nullptr && !this->reached_end;
    if (!is_playing || tone_is_scheduled())
        return;

    this->schedule_next_note();
}

void Buzzer::schedule_next_note(void)
{
    Note note = read_note(this->melody, this->note_index);

    const bool should_repeat = is_end_of_melody(&note) && this->repeats > 0;
    if (should_repeat)
    {
        if (this->repeats != REPEAT_FOREVER)
            this->repeats--;
        // Continues from the end of the last round, so the rhythm keeps going
        this->note_index = 0;
        note = read_note(this->melody, this->note_index);
    }

    if (is_end_of_melody(&note))
    {
        // Silence when the last note ends
        this->reached_end = true;
        schedule_tone(this->next_due_at, NotePause, this->volume);
        return;
    }

    schedule_tone(this->next_due_at, note.pitch, this->volume);
    this->next_due_at += beat_ms * note.beats;
    this->note_index++;
}

void Buzzer::stop(void)
{
    this->melody = nullptr;
    cancel_scheduled_tone();
}

void Buzzer::set_volume(uint8_t volume)
{
    if (volume > max_volume)
    {
        volume = max_volume;
    }
    this->volume = volume;
}

bool Buzzer::is_finished(void)
{
    if (this->melody == nullptr)
        return true;

    // Finished once the silence after the last note has started
    return this->reached_end && !tone_is_scheduled();
}

uint8_t Buzzer::get_volume(void)
{
    return this->volume;
}
