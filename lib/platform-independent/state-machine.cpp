#include "state-machine.h"
#include "timer.h"
#include "util.h"
#include "config.h"

uint16_t millis(void);

void state_machine_t::set_state(state_t new_state)
{
    const state_t old_state = this->state;
    this->seconds_in_state = 0;
    this->state = new_state;
    if (this->transitions && old_state != new_state)
        this->transitions->push({this->timer_index, old_state, new_state});
}

void state_machine_t::set_ringing_display(ringing_display_t new_ringing_display)
{
    this->ringing_display = new_ringing_display;
    this->showing_ringing_display_label = true;
    this->millis_of_ringing_display_change = millis();
}

// For a ringing timer: opens what is most like the time it shows. That is the
// time it was set to, to be started again or changed first, or a stopwatch
// that carries on from the overdue or total time.
void state_machine_t::open_what_is_shown()
{
    if (this->ringing_display == SHOW_TARGET_TIME)
    {
        this->timer.elapsed_time = 0;
        this->set_state(SET_TIME);
        return;
    }

    const uint16_t shown_time = this->get_ringing_display_time();
    this->timer.reset();
    this->timer.elapsed_time = shown_time;
    this->is_stopwatch = true;
    this->set_state(RUNNING);
}

void state_machine_t::reset()
{
    this->timer.reset();
    this->is_stopwatch = false;
    this->set_state(SET_TIME);
}

bool state_machine_t::is_idle()
{
    return this->state == SET_TIME && this->timer.original_time == 0;
}

void state_machine_t::init(TimerTransitionQueue *transitions, uint8_t timer_index)
{
    this->transitions = transitions;
    this->timer_index = timer_index;
    this->state = SET_TIME;
    this->seconds_in_state = 0;
    this->rotation_momentum = 0;
    this->timer.reset();
    this->is_stopwatch = false;
}

void state_machine_t::service()
{
    switch (state)
    {
    case RINGING:
    {
        uint16_t time_since_ringing_display_change = millis() - this->millis_of_ringing_display_change;
        if (time_since_ringing_display_change >= RINGING_DISPLAY_LABEL_DURATION)
        {
            this->showing_ringing_display_label = false;
        }
    }
    break;

    default:
        break;
    }
}

typedef enum
{
    ccw,
    cw,
    none,
} rotation_dir_t;

static rotation_dir_t event_to_rot_dir(event_t event)
{
    if (event == CW_ROTATION || event == CW_ROTATION_FAST)
    {
        return cw;
    }
    else if (event == CCW_ROTATION || event == CCW_ROTATION_FAST)
    {
        return ccw;
    }
    else
    {
        return none;
    }
}

// Grid step for values in [t, t + step)
static uint16_t grid_step(uint16_t t)
{
    if (t < 60)
        return 5;
    if (t < 10 * 60)
        return 10;
    if (t < 3600)
        return 60;
    if (t < 3 * 3600)
        return 5 * 60;
    return 15 * 60;
}

// Accelerated rotation stops at these so that round times are easy to hit
static bool is_landmark(uint16_t t)
{
    return t % (t <= 3600 ? 10 * 60 : 3600) == 0;
}

static uint16_t next_grid_value(uint16_t t, rotation_dir_t dir)
{
    if (dir == cw)
    {
        uint32_t next = (uint32_t)t - t % grid_step(t) + grid_step(t);
        return next > state_machine::max_time ? state_machine::max_time : next;
    }
    if (t == 0)
        return 0;
    t--;
    return t - t % grid_step(t);
}

void state_machine_t::adjust_target_time(event_t rotation_event)
{
    const rotation_dir_t dir = event_to_rot_dir(rotation_event);
    const bool is_cw = dir == cw;
    const uint16_t now = millis();
    const uint16_t since_last = now - this->millis_of_last_rotation;

    if (is_cw != this->last_rotation_was_cw || since_last >= this->rotation_momentum)
    {
        this->rotation_momentum = 0;
    }
    else
    {
        this->rotation_momentum -= since_last;
    }
    const uint16_t max_momentum = (ROTATION_MAX_MULTIPLIER - 1) * ROTATION_MOMENTUM_PER_LEVEL;
    this->rotation_momentum += ROTATION_MOMENTUM_PER_DETENT;
    if (this->rotation_momentum > max_momentum)
    {
        this->rotation_momentum = max_momentum;
    }
    this->last_rotation_was_cw = is_cw;
    this->millis_of_last_rotation = now;

    const uint8_t multiplier = 1 + this->rotation_momentum / ROTATION_MOMENTUM_PER_LEVEL;
    const uint16_t old_value = this->timer.get_time_left();
    uint16_t value = old_value;
    for (uint8_t i = 0; i < multiplier; i++)
    {
        value = next_grid_value(value, dir);
        if (multiplier > 1 && is_landmark(value))
        {
            this->rotation_momentum = 0;
            break;
        }
    }
    this->timer.add_to_target_time((int32_t)value - old_value);
}

void state_machine_t::handle_event(event_t event)
{
    if (event == SECOND_TICK && this->seconds_in_state < UINT16_MAX)
    {
        this->seconds_in_state++;
    }

    switch (state)
    {
    case SET_TIME:
        switch (event)
        {
        case SINGLE_PRESS:
            this->is_stopwatch = this->timer.original_time == 0;
            this->set_state(RUNNING);
            break;

        case CW_ROTATION:
        case CCW_ROTATION:
        case CW_ROTATION_FAST:
        case CCW_ROTATION_FAST:
            this->adjust_target_time(event);
            break;

        case LONG_PRESS:
            this->reset();
            break;

        default:
            // Do nothing
            break;
        }
        break;

    case RUNNING:
        switch (event)
        {
        case SINGLE_PRESS:
            this->set_state(PAUSED);
            break;

        case CW_ROTATION:
        case CCW_ROTATION:
        case CW_ROTATION_FAST:
        case CCW_ROTATION_FAST:
            if (!this->is_stopwatch)
            {
                this->adjust_target_time(event);
            }
            break;

        case LONG_PRESS:
            this->reset();
            break;

        case SECOND_TICK:
            this->timer.increment_elapsed_time();
            if (!this->is_stopwatch && this->timer.is_finished())
            {
                // So that a press to silence it doesn't leave a stopwatch
                // running, which would keep the device from sleeping
                this->ringing_display = SHOW_TARGET_TIME;
                this->showing_ringing_display_label = false;
                this->set_state(RINGING);
            }
            break;

        default:
            break;
        }
        break;

    case PAUSED:
        switch (event)
        {
        case SINGLE_PRESS:
            this->set_state(RUNNING);
            break;

        case CW_ROTATION:
        case CCW_ROTATION:
        case CW_ROTATION_FAST:
        case CCW_ROTATION_FAST:
            if (!this->is_stopwatch)
            {
                this->adjust_target_time(event);
            }
            break;

        case LONG_PRESS:
            this->reset();
            break;

        default:
            break;
        }
        break;

    case RINGING:
        switch (event)
        {
        case SINGLE_PRESS:
            this->open_what_is_shown();
            break;

        case LONG_PRESS:
            this->reset();
            break;

        // Runs it again from the start, with the same time
        case DOUBLE_PRESS:
            this->timer.elapsed_time = 0;
            this->set_state(RUNNING);
            break;

        case CW_PRESSED_ROTATION:
            this->set_ringing_display((ringing_display_t)((this->ringing_display + 1) % RINGING_DISPLAY_COUNT));
            break;

        case CCW_PRESSED_ROTATION:
            this->set_ringing_display((ringing_display_t)((this->ringing_display + RINGING_DISPLAY_COUNT - 1) % RINGING_DISPLAY_COUNT));
            break;

        case SECOND_TICK:
            if (this->seconds_in_state >= RINGING_TIMEOUT)
            {
                this->reset();
            } else {
                this->timer.increment_elapsed_time();
            }
            break;

        default:
            break;
        }
        break;
    }
}

uint16_t state_machine_t::get_target_time()
{
    return this->timer.original_time;
}

uint16_t state_machine_t::get_time_left()
{
    return this->timer.get_time_left();
}

uint16_t state_machine_t::get_elapsed_time()
{
    return this->timer.get_elapsed_time();
}

uint16_t state_machine_t::get_ringing_display_time()
{
    switch (this->ringing_display)
    {
    case SHOW_TARGET_TIME:
        return this->timer.get_target_time();
    case SHOW_OVERDUE_TIME:
        return this->timer.get_overdue_time();
    case SHOW_TOTAL_TIME:
    default:
        return this->timer.get_elapsed_time();
    }
}

state_t state_machine_t::get_state()
{
    return this->state;
}

bool is_interactive_event(event_t event)
{
    switch (event)
    {
    case SINGLE_PRESS:
    case CW_ROTATION:
    case CCW_ROTATION:
    case CW_ROTATION_FAST:
    case CCW_ROTATION_FAST:
    case DOUBLE_PRESS:
    case LONG_PRESS:
    case CW_PRESSED_ROTATION:
    case CCW_PRESSED_ROTATION:
        return true;
    default:
        return false;
    }
}

const char* state_to_string(state_t *state)
{
    switch (*state)
    {
        case SET_TIME:  return "SET_TIME";
        case RUNNING:   return "RUNNING";
        case PAUSED:    return "PAUSED";
        case RINGING:   return "RINGING";
        default:        return "UNKNOWN_STATE";
    }
}
