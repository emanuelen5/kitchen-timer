#ifndef LIB_RINGER_H
#define LIB_RINGER_H

#include "stdint.h"
#include "melody.h"

class Buzzer
{
public:
    Buzzer(void);
    void service(void);
    void start_melody(MelodyType melody, uint8_t repeats = REPEAT_FOREVER);
    void start_melody(const Melody &melody, uint8_t repeats);
    void set_volume(uint8_t volume); // 10 is max, as defined in ToneAC
    void stop(void);
    bool is_finished(void);
    uint8_t get_volume(void);

    static constexpr uint8_t max_volume = 10;
    static constexpr uint8_t default_volume = max_volume;

private:
    static constexpr uint8_t REPEAT_FOREVER = 255;
    const Note *notes;
    uint16_t beat_ms;     // Length of one Note::beats in this melody
    uint8_t note_index;   // The next note to schedule
    uint16_t next_due_at; // millis() value when that note should start
    bool reached_end;     // The silence after the last note is scheduled
    uint8_t volume;
    uint8_t repeats;

    void schedule_next_note(void);
};

#endif // LIB_RINGER_H
