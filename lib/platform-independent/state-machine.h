#ifndef LIB_STATE_MACHINE_H
#define LIB_STATE_MACHINE_H

#include <stdint.h>
#include "ring-queue.h"
#include "timer.h"
#include "events.h"

typedef enum
{
    SET_TIME,
    RUNNING,
    PAUSED,
    RINGING,
} state_t;

struct TimerTransition
{
    uint8_t timer_index;
    state_t from;
    state_t to;
};

using TimerTransitionQueue = RingQueue<TimerTransition>;

typedef enum
{
    SHOW_TARGET_TIME,
    SHOW_OVERDUE_TIME,
    SHOW_TOTAL_TIME,
    RINGING_DISPLAY_COUNT,
} ringing_display_t;


struct state_machine_t
{
    state_t state;
    state_machine::timer_t timer;
    uint16_t seconds_in_state;
    ringing_display_t ringing_display;
    // Started without a target time, so it counts up instead of down
    bool is_stopwatch;
    bool showing_ringing_display_label;
    uint16_t millis_of_ringing_display_change;
    uint16_t millis_of_last_rotation;
    uint16_t rotation_momentum;
    bool last_rotation_was_cw;

    void init(TimerTransitionQueue *transitions = nullptr, uint8_t timer_index = 0);
    void reset();
    void set_state(state_t new_state);
    void set_ringing_display(ringing_display_t new_ringing_display);
    void open_what_is_shown();
    void adjust_target_time(event_t rotation_event);
    void handle_event(event_t event);
    void service();
    uint16_t get_target_time();
    uint16_t get_time_left();
    uint16_t get_elapsed_time();
    uint16_t get_ringing_display_time();
    state_t get_state();
    bool is_idle();

private:
    TimerTransitionQueue *transitions = nullptr;
    uint8_t timer_index = 0;
};

bool is_interactive_event(event_t event);
const char* state_to_string(state_t *state);

#endif // LIB_STATE_MACHINE_H
