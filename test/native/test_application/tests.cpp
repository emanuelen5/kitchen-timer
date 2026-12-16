#include <unity.h>
#include <string.h>

#include "application.h"
#include "settings.h"
#include "melody.h"

// Test doubles
uint16_t current_millis = 0;
uint16_t millis(void)
{
    return current_millis;
}

bool display_is_on = true;
void max72xx_display_on(void) { display_is_on = true; }
void max72xx_display_off(void) { display_is_on = false; }
void max72xx_set_intensity(uint8_t) {}
void enter_deep_sleep(void) {}
unsigned long last_tone_frequency = 0;
uint16_t tone_count = 0;
// Nothing plays the scheduled tone here, so it stays scheduled and the buzzer
// doesn't move on to the next note
bool a_tone_is_scheduled = false;
bool tone_is_scheduled(void) { return a_tone_is_scheduled; }
void schedule_tone(uint16_t, uint16_t frequency, uint8_t)
{
    a_tone_is_scheduled = true;
    if (frequency != NotePause)
    {
        last_tone_frequency = frequency;
        tone_count++;
    }
}
void cancel_scheduled_tone(void) { a_tone_is_scheduled = false; }
uint8_t eeprom[EEPROM_RINGING_MELODIES_HIGH_ADDR + 1];
void save_byte_setting(uint8_t setting, eeprom_address address) { eeprom[address] = setting; }
void load_byte_setting(uint8_t *setting, eeprom_address address) { *setting = eeprom[address]; }
void minimize_battery_voltage_jitter(void) {}
const uint16_t charged_battery_centivolts = 400;
const uint16_t low_battery_centivolts = 340;
uint16_t battery_voltage = charged_battery_centivolts;
uint16_t battery_centivolts(void) { return battery_voltage; }

application_t app;

void setUp(void)
{
    current_millis = 0;
    display_is_on = true;
    battery_voltage = charged_battery_centivolts;
    memset(eeprom, 0, sizeof(eeprom));
    app.init();
    last_tone_frequency = 0;
    tone_count = 0;
    a_tone_is_scheduled = false;
}

void tearDown(void)
{
}

static state_machine_t *active_sm(void)
{
    return &app.state_machines[app.current_active_sm];
}

static void fall_asleep(void)
{
    for (uint16_t i = 0; i < 1000 && !app.power_save.is_asleep(); i++)
        app.handle_event(SECOND_TICK);
    TEST_ASSERT_TRUE(app.power_save.is_asleep());
    TEST_ASSERT_FALSE(display_is_on);
}

void test_when_asleep_single_press_only_wakes_it_up(void)
{
    active_sm()->timer.original_time = 10;
    fall_asleep();
    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_TRUE(display_is_on);
    TEST_ASSERT_FALSE(app.power_save.is_asleep());
    TEST_ASSERT_EQUAL(SET_TIME, active_sm()->get_state());
}

void test_after_waking_up_single_press_starts_the_timer(void)
{
    active_sm()->timer.original_time = 10;
    fall_asleep();
    app.handle_event(SINGLE_PRESS);
    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->get_state());
}

void test_when_asleep_rotation_only_wakes_it_up(void)
{
    fall_asleep();
    app.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(0, active_sm()->get_target_time());
    app.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(5, active_sm()->get_target_time());
}

void test_when_asleep_double_press_only_wakes_it_up(void)
{
    fall_asleep();
    app.handle_event(DOUBLE_PRESS);
    TEST_ASSERT_EQUAL(ACTIVE_TIMER_VIEW, app.current_view);
}

void test_when_awake_single_press_starts_a_stopwatch(void)
{
    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->get_state());
    TEST_ASSERT_TRUE(active_sm()->is_stopwatch);
}

void test_when_asleep_single_press_doesnt_start_a_stopwatch(void)
{
    fall_asleep();
    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_TRUE(active_sm()->is_idle());

    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->get_state());
    TEST_ASSERT_TRUE(active_sm()->is_stopwatch);
}

void test_double_press_on_a_stopwatch_opens_a_new_timer(void)
{
    app.handle_event(SINGLE_PRESS);
    app.handle_event(DOUBLE_PRESS);
    TEST_ASSERT_EQUAL(ACTIVE_TIMER_VIEW, app.current_view);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_TRUE(app.state_machines[0].is_stopwatch);
}

void test_charged_battery_shows_no_warning_at_boot(void)
{
    TEST_ASSERT_FALSE(app.showing_low_battery_warning);
}

void test_low_battery_shows_a_warning_at_boot(void)
{
    battery_voltage = low_battery_centivolts;
    app.init();
    TEST_ASSERT_TRUE(app.showing_low_battery_warning);
}

void test_low_battery_shows_a_warning_when_waking_up(void)
{
    fall_asleep();
    battery_voltage = low_battery_centivolts;
    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_TRUE(app.showing_low_battery_warning);
}

void test_charged_battery_shows_no_warning_when_waking_up(void)
{
    fall_asleep();
    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_FALSE(app.showing_low_battery_warning);
}

void test_low_battery_warning_disappears_after_a_while(void)
{
    battery_voltage = low_battery_centivolts;
    app.init();

    current_millis += LOW_BATTERY_WARNING_DURATION - 1;
    app.service();
    TEST_ASSERT_TRUE(app.showing_low_battery_warning);

    current_millis += 1;
    app.service();
    TEST_ASSERT_FALSE(app.showing_low_battery_warning);
}

void test_interaction_dismisses_the_low_battery_warning_and_is_handled(void)
{
    fall_asleep();
    battery_voltage = low_battery_centivolts;
    app.handle_event(SINGLE_PRESS);
    app.handle_event(CW_ROTATION);
    TEST_ASSERT_FALSE(app.showing_low_battery_warning);
    TEST_ASSERT_EQUAL(5, active_sm()->get_target_time());
}

void test_starting_a_timer_plays_a_cue(void)
{
    active_sm()->timer.original_time = 10;
    app.handle_event(SINGLE_PRESS);
    app.service();
    TEST_ASSERT_EQUAL(1, tone_count);
}

void test_starting_a_stopwatch_plays_a_cue(void)
{
    app.handle_event(SINGLE_PRESS);
    app.service();
    TEST_ASSERT_EQUAL(1, tone_count);
}

void test_resuming_a_paused_timer_plays_a_cue(void)
{
    active_sm()->timer.original_time = 10;
    app.handle_event(SINGLE_PRESS);
    app.service();
    app.handle_event(SINGLE_PRESS);
    app.service();
    TEST_ASSERT_EQUAL(PAUSED, active_sm()->get_state());

    tone_count = 0;
    app.handle_event(SINGLE_PRESS);
    app.service();
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->get_state());
    TEST_ASSERT_EQUAL(1, tone_count);
}

void test_starting_a_timer_while_another_rings_doesnt_silence_it(void)
{
    app.state_machines[0].timer.original_time = 1;
    app.state_machines[1].timer.original_time = 10;
    app.handle_event(SINGLE_PRESS);
    app.service();
    app.handle_event(SECOND_TICK);
    app.service();
    TEST_ASSERT_EQUAL(RINGING, app.state_machines[0].get_state());
    TEST_ASSERT_FALSE(app.buzzer.is_finished());

    // Holding and turning doesn't leave a ringing timer, so select the other
    // one directly
    app.current_active_sm = 1;
    tone_count = 0;
    app.handle_event(SINGLE_PRESS);
    app.service();
    TEST_ASSERT_EQUAL(RUNNING, app.state_machines[1].get_state());
    TEST_ASSERT_EQUAL(0, tone_count);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());
}

void test_holding_and_turning_selects_another_timer(void)
{
    app.state_machines[0].timer.original_time = 10;
    app.state_machines[1].timer.original_time = 10;
    app.handle_event(CW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    app.handle_event(CCW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
}

void test_holding_and_turning_a_ringing_timer_changes_what_it_shows(void)
{
    app.state_machines[0].timer.original_time = 1;
    app.state_machines[1].timer.original_time = 10;
    app.handle_event(SINGLE_PRESS);
    app.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(RINGING, active_sm()->get_state());
    const ringing_display_t shown = active_sm()->ringing_display;

    app.handle_event(CW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_NOT_EQUAL(shown, active_sm()->ringing_display);

    app.handle_event(CCW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_EQUAL(shown, active_sm()->ringing_display);
}

void test_timer_transitions_record_start_and_pause_in_order(void)
{
    TimerTransition transition;
    TEST_ASSERT_FALSE(app.timer_transitions.pop(transition));

    active_sm()->handle_event(SINGLE_PRESS);
    active_sm()->handle_event(SINGLE_PRESS);
    active_sm()->set_state(PAUSED);

    TEST_ASSERT_TRUE(app.timer_transitions.pop(transition));
    TEST_ASSERT_EQUAL(0, transition.timer_index);
    TEST_ASSERT_EQUAL(SET_TIME, transition.from);
    TEST_ASSERT_EQUAL(RUNNING, transition.to);
    TEST_ASSERT_TRUE(app.timer_transitions.pop(transition));
    TEST_ASSERT_EQUAL(0, transition.timer_index);
    TEST_ASSERT_EQUAL(RUNNING, transition.from);
    TEST_ASSERT_EQUAL(PAUSED, transition.to);
    TEST_ASSERT_FALSE(app.timer_transitions.pop(transition));
}

void test_timer_transitions_hold_all_expirations_from_one_tick(void)
{
    for (auto &timer : app.state_machines)
    {
        timer.timer.original_time = 1;
        timer.handle_event(SINGLE_PRESS);
    }

    TimerTransition transition;
    for (uint8_t index = 0; index < MAX_TIMERS; index++)
        TEST_ASSERT_TRUE(app.timer_transitions.pop(transition));

    for (auto &timer : app.state_machines)
        timer.handle_event(SECOND_TICK);

    TEST_ASSERT_FALSE(app.timer_transitions.has_overflowed());
    for (uint8_t index = 0; index < MAX_TIMERS; index++)
    {
        TEST_ASSERT_TRUE(app.timer_transitions.pop(transition));
        TEST_ASSERT_EQUAL(index, transition.timer_index);
        TEST_ASSERT_EQUAL(RUNNING, transition.from);
        TEST_ASSERT_EQUAL(RINGING, transition.to);
    }
    TEST_ASSERT_FALSE(app.timer_transitions.pop(transition));
}

void test_start_then_pause_before_service_still_plays_cue(void)
{
    app.handle_event(SINGLE_PRESS);
    app.handle_event(SINGLE_PRESS);
    app.service();
    TEST_ASSERT_EQUAL(PAUSED, active_sm()->get_state());
    TEST_ASSERT_EQUAL(1, tone_count);
}

void test_simultaneous_expirations_keep_alarm_on_until_last_timer_stops(void)
{
    for (uint8_t index = 0; index < 2; index++)
    {
        app.state_machines[index].timer.original_time = 1;
        app.state_machines[index].handle_event(SINGLE_PRESS);
    }
    app.process_timer_transitions();
    app.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());

    app.handle_event(LONG_PRESS);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());

    app.handle_event(LONG_PRESS);
    TEST_ASSERT_TRUE(app.buzzer.is_finished());
}

void test_ringing_timer_expires_as_another_timer_starts_ringing(void)
{
    app.state_machines[0].set_state(RINGING);
    app.process_timer_transitions();
    app.state_machines[0].seconds_in_state = RINGING_TIMEOUT - 1;
    app.state_machines[1].timer.original_time = 1;
    app.state_machines[1].handle_event(SINGLE_PRESS);
    app.process_timer_transitions();

    app.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(SET_TIME, app.state_machines[0].get_state());
    TEST_ASSERT_EQUAL(RINGING, app.state_machines[1].get_state());
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());
}

void test_repeated_inputs_drain_transition_queue(void)
{
    for (uint8_t index = 0; index < MAX_TIMERS * 2; index++)
        app.handle_event(SINGLE_PRESS);
    TimerTransition transition;
    TEST_ASSERT_FALSE(app.timer_transitions.pop(transition));
    TEST_ASSERT_FALSE(app.timer_transitions.has_overflowed());
}

static void ring_the_active_timer(void)
{
    active_sm()->timer.original_time = 1;
    app.handle_event(SINGLE_PRESS);
    app.handle_event(SECOND_TICK);
    app.service();
    TEST_ASSERT_EQUAL(RINGING, active_sm()->get_state());
    tone_count = 0;
}

static uint16_t start_cue_tone(void)
{
    return read_note(get_other_sound(timer_started).notes, 0).pitch;
}

void test_double_press_runs_a_ringing_timer_again_with_the_start_cue(void)
{
    ring_the_active_timer();
    app.handle_event(DOUBLE_PRESS);
    app.service();
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_EQUAL(ACTIVE_TIMER_VIEW, app.current_view);
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->get_state());
    TEST_ASSERT_EQUAL(1, tone_count);
    TEST_ASSERT_EQUAL(start_cue_tone(), last_tone_frequency);
}

void test_after_a_press_on_a_timer_that_just_rang_it_can_fall_asleep(void)
{
    ring_the_active_timer();
    app.handle_event(SINGLE_PRESS);
    fall_asleep();
}

static void show_while_ringing(ringing_display_t display)
{
    for (uint8_t i = 0; i < RINGING_DISPLAY_COUNT && active_sm()->ringing_display != display; i++)
        app.handle_event(CW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(display, active_sm()->ringing_display);
}

void test_press_on_the_set_time_of_a_ringing_timer_silences_it(void)
{
    ring_the_active_timer();
    show_while_ringing(SHOW_TARGET_TIME);
    app.handle_event(SINGLE_PRESS);
    app.service();
    TEST_ASSERT_EQUAL(SET_TIME, active_sm()->get_state());
    TEST_ASSERT_EQUAL(0, tone_count);
    TEST_ASSERT_TRUE(app.buzzer.is_finished());
}

void test_press_on_the_total_time_of_a_ringing_timer_starts_a_stopwatch_with_the_start_cue(void)
{
    ring_the_active_timer();
    show_while_ringing(SHOW_TOTAL_TIME);
    app.handle_event(SINGLE_PRESS);
    app.service();
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->get_state());
    TEST_ASSERT_TRUE(active_sm()->is_stopwatch);
    TEST_ASSERT_EQUAL(1, tone_count);
    TEST_ASSERT_EQUAL(start_cue_tone(), last_tone_frequency);
}

void test_running_a_ringing_timer_again_while_another_rings_keeps_the_alarm_on(void)
{
    for (uint8_t index = 0; index < 2; index++)
    {
        app.state_machines[index].timer.original_time = 1;
        app.state_machines[index].handle_event(SINGLE_PRESS);
    }
    app.process_timer_transitions();
    app.handle_event(SECOND_TICK);
    tone_count = 0;

    app.handle_event(DOUBLE_PRESS);
    app.service();
    TEST_ASSERT_EQUAL(RUNNING, app.state_machines[0].get_state());
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_EQUAL(0, tone_count);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());
}

static void tick_seconds(uint8_t seconds)
{
    for (uint8_t second = 0; second < seconds; second++)
        app.handle_event(SECOND_TICK);
}

static void open_timer_while_stopwatch_runs(void)
{
    app.handle_event(SINGLE_PRESS);
    app.handle_event(DOUBLE_PRESS);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
}

void test_sleep_resets_selected_timer_and_view(void)
{
    app.state_machines[0].timer.original_time = 10;
    app.handle_event(DOUBLE_PRESS);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    app.handle_event(DOUBLE_PRESS);
    TEST_ASSERT_EQUAL(SETTINGS_MENU_VIEW, app.current_view);
    fall_asleep();
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_EQUAL(ACTIVE_TIMER_VIEW, app.current_view);
    TEST_ASSERT_EQUAL(10, active_sm()->timer.original_time);
    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_EQUAL(SET_TIME, active_sm()->state);
}

void test_idle_selection_returns_to_running_timer_after_ten_seconds(void)
{
    open_timer_while_stopwatch_runs();
    tick_seconds(9);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    tick_seconds(1);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_TRUE(app.state_machines[1].is_idle());
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->state);
    TEST_ASSERT_EQUAL(10, active_sm()->timer.elapsed_time);
}

void test_interaction_restarts_inactive_selection_timeout(void)
{
    open_timer_while_stopwatch_runs();
    tick_seconds(9);
    app.handle_event(CW_ROTATION);
    tick_seconds(9);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_EQUAL(5, active_sm()->timer.original_time);
    tick_seconds(1);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_TRUE(app.state_machines[1].is_idle());
}

void test_paused_selection_resets_and_returns_to_running_timer(void)
{
    open_timer_while_stopwatch_runs();
    app.handle_event(SINGLE_PRESS);
    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(PAUSED, active_sm()->state);
    tick_seconds(10);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_TRUE(app.state_machines[1].is_idle());
    TEST_ASSERT_FALSE(app.state_machines[1].is_stopwatch);
}

void test_inactive_selection_is_kept_without_a_running_timer(void)
{
    app.state_machines[0].timer.original_time = 10;
    app.handle_event(DOUBLE_PRESS);
    app.handle_event(CW_ROTATION);
    tick_seconds(10);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_EQUAL(5, active_sm()->timer.original_time);
}

void test_zero_selection_returns_to_nonzero_timer_after_ten_seconds(void)
{
    app.state_machines[0].timer.original_time = 10;
    app.handle_event(DOUBLE_PRESS);
    tick_seconds(9);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    tick_seconds(1);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_EQUAL(10, active_sm()->timer.original_time);
    TEST_ASSERT_EQUAL(SET_TIME, active_sm()->state);
}

void test_zero_selection_returns_to_paused_nonzero_timer(void)
{
    app.state_machines[0].timer.original_time = 10;
    app.handle_event(SINGLE_PRESS);
    app.handle_event(SINGLE_PRESS);
    app.handle_event(DOUBLE_PRESS);
    tick_seconds(10);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_EQUAL(PAUSED, active_sm()->state);
    TEST_ASSERT_EQUAL(10, active_sm()->timer.original_time);
}

void test_zero_selection_prefers_running_timer_over_nonzero_timer(void)
{
    app.state_machines[0].timer.original_time = 10;
    app.state_machines[1].handle_event(SINGLE_PRESS);
    app.current_active_sm = 2;
    tick_seconds(10);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->state);
    TEST_ASSERT_EQUAL(10, app.state_machines[0].timer.original_time);
}

void test_zero_selection_is_kept_without_a_nonzero_timer(void)
{
    app.current_active_sm = 1;
    tick_seconds(10);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_TRUE(active_sm()->is_idle());
}

void test_running_selection_is_not_reset(void)
{
    open_timer_while_stopwatch_runs();
    app.handle_event(SINGLE_PRESS);
    tick_seconds(10);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->state);
}

void test_inactive_selection_does_not_interrupt_settings(void)
{
    open_timer_while_stopwatch_runs();
    app.handle_event(DOUBLE_PRESS);
    tick_seconds(10);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_EQUAL(SETTINGS_MENU_VIEW, app.current_view);
}

static_assert(melody_count >= 2, "The tests below need two melodies");
constexpr MelodyType first_melody = (MelodyType)0;
constexpr MelodyType second_melody = (MelodyType)1;
constexpr MelodyType last_melody = (MelodyType)(melody_count - 1);

static void unwritten_eeprom(void)
{
    memset(eeprom, 0xff, sizeof(eeprom));
}

static void start_with_saved_ringing_melodies(MelodySet melodies)
{
    eeprom[EEPROM_RINGING_MELODIES_LOW_ADDR] = (uint8_t)melodies;
    eeprom[EEPROM_RINGING_MELODIES_HIGH_ADDR] = (uint8_t)(melodies >> 8);
    app.init();
}

void test_the_saved_ringing_melodies_are_loaded(void)
{
    const MelodySet saved = melody_set_of(second_melody) | melody_set_of(last_melody);
    start_with_saved_ringing_melodies(saved);
    TEST_ASSERT_EQUAL_HEX16(saved, app.ringing_melodies);
    TEST_ASSERT_EQUAL(second_melody, app.melody_in_picker);
}

void test_after_updating_from_a_single_saved_melody_ten_beeps_ring(void)
{
    unwritten_eeprom();
    eeprom[EEPROM_RINGING_MELODIES_LOW_ADDR] = last_melody;
    app.init();
    TEST_ASSERT_EQUAL_HEX16(melody_set_of(ten_beeps), app.ringing_melodies);
}

void test_with_nothing_saved_ten_beeps_ring(void)
{
    unwritten_eeprom();
    app.init();
    TEST_ASSERT_EQUAL_HEX16(melody_set_of(ten_beeps), app.ringing_melodies);
}

// With only the first melody chosen
static void open_melody_picker(void)
{
    start_with_saved_ringing_melodies(melody_set_of(first_melody));
    app.current_view = SETTINGS_MENU_VIEW;
    app.settings_menu.current_menu_position = MELODY;
    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(MELODY_SELECT_VIEW, app.current_view);
}

void test_turning_in_the_melody_picker_plays_the_melody_without_choosing_it(void)
{
    open_melody_picker();
    TEST_ASSERT_EQUAL(first_melody, app.melody_in_picker);
    app.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(second_melody, app.melody_in_picker);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());
    TEST_ASSERT_EQUAL_HEX16(melody_set_of(first_melody), app.ringing_melodies);
}

void test_press_in_the_melody_picker_adds_and_removes_the_shown_melody(void)
{
    open_melody_picker();
    app.handle_event(CW_ROTATION);
    app.buzzer.stop();

    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL_HEX16(melody_set_of(first_melody) | melody_set_of(second_melody), app.ringing_melodies);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());

    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL_HEX16(melody_set_of(first_melody), app.ringing_melodies);
    TEST_ASSERT_TRUE(app.buzzer.is_finished());
    TEST_ASSERT_EQUAL(MELODY_SELECT_VIEW, app.current_view);
}

void test_the_last_ringing_melody_cannot_be_removed(void)
{
    open_melody_picker();
    app.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL_HEX16(melody_set_of(first_melody), app.ringing_melodies);
}

void test_long_press_saves_the_ringing_melodies_and_leaves_the_picker(void)
{
    open_melody_picker();
    app.handle_event(CCW_ROTATION);
    TEST_ASSERT_EQUAL(last_melody, app.melody_in_picker);
    app.handle_event(SINGLE_PRESS);
    app.handle_event(LONG_PRESS);
    TEST_ASSERT_EQUAL(SETTINGS_MENU_VIEW, app.current_view);
    TEST_ASSERT_EQUAL(MELODY, app.settings_menu.current_menu_position);
    TEST_ASSERT_TRUE(app.buzzer.is_finished());

    app.init();
    TEST_ASSERT_EQUAL_HEX16(melody_set_of(first_melody) | melody_set_of(last_melody), app.ringing_melodies);
}

static uint16_t first_tone(MelodyType melody)
{
    return read_note(get_melody(melody).notes, 0).pitch;
}

static uint16_t tone_when_ringing_at(uint16_t ms)
{
    current_millis = ms;
    app.state_machines[0].set_state(RINGING);
    app.process_timer_transitions();
    const uint16_t tone = last_tone_frequency;
    app.state_machines[0].set_state(SET_TIME);
    app.process_timer_transitions();
    return tone;
}

void test_a_ringing_timer_plays_one_of_the_ringing_melodies_at_random(void)
{
    // Two that start with different tones, to tell them apart
    MelodyType a = first_melody;
    MelodyType b = first_melody;
    for (uint8_t i = 1; i < melody_count && b == first_melody; i++)
    {
        const uint16_t tone = first_tone((MelodyType)i);
        if (tone != NotePause && tone != first_tone(a))
            b = (MelodyType)i;
    }
    TEST_ASSERT_NOT_EQUAL_MESSAGE(NotePause, first_tone(a), "The first melody starts with a pause");
    TEST_ASSERT_NOT_EQUAL_MESSAGE(a, b, "No two melodies start with different tones");

    app.ringing_melodies = melody_set_of(a) | melody_set_of(b);
    // millis() is the random number
    TEST_ASSERT_EQUAL(first_tone(a), tone_when_ringing_at(1000));
    TEST_ASSERT_EQUAL(first_tone(b), tone_when_ringing_at(1001));
    TEST_ASSERT_EQUAL(first_tone(a), tone_when_ringing_at(1002));
}

int main()
{
    UNITY_BEGIN();

    RUN_TEST(test_when_asleep_single_press_only_wakes_it_up);
    RUN_TEST(test_after_waking_up_single_press_starts_the_timer);
    RUN_TEST(test_when_asleep_rotation_only_wakes_it_up);
    RUN_TEST(test_when_asleep_double_press_only_wakes_it_up);
    RUN_TEST(test_when_awake_single_press_starts_a_stopwatch);
    RUN_TEST(test_when_asleep_single_press_doesnt_start_a_stopwatch);
    RUN_TEST(test_double_press_on_a_stopwatch_opens_a_new_timer);
    RUN_TEST(test_charged_battery_shows_no_warning_at_boot);
    RUN_TEST(test_low_battery_shows_a_warning_at_boot);
    RUN_TEST(test_low_battery_shows_a_warning_when_waking_up);
    RUN_TEST(test_charged_battery_shows_no_warning_when_waking_up);
    RUN_TEST(test_low_battery_warning_disappears_after_a_while);
    RUN_TEST(test_interaction_dismisses_the_low_battery_warning_and_is_handled);
    RUN_TEST(test_starting_a_timer_plays_a_cue);
    RUN_TEST(test_starting_a_stopwatch_plays_a_cue);
    RUN_TEST(test_resuming_a_paused_timer_plays_a_cue);
    RUN_TEST(test_starting_a_timer_while_another_rings_doesnt_silence_it);
    RUN_TEST(test_holding_and_turning_selects_another_timer);
    RUN_TEST(test_holding_and_turning_a_ringing_timer_changes_what_it_shows);

    RUN_TEST(test_timer_transitions_record_start_and_pause_in_order);
    RUN_TEST(test_timer_transitions_hold_all_expirations_from_one_tick);
    RUN_TEST(test_start_then_pause_before_service_still_plays_cue);
    RUN_TEST(test_simultaneous_expirations_keep_alarm_on_until_last_timer_stops);
    RUN_TEST(test_ringing_timer_expires_as_another_timer_starts_ringing);
    RUN_TEST(test_repeated_inputs_drain_transition_queue);
    RUN_TEST(test_double_press_runs_a_ringing_timer_again_with_the_start_cue);
    RUN_TEST(test_after_a_press_on_a_timer_that_just_rang_it_can_fall_asleep);
    RUN_TEST(test_press_on_the_set_time_of_a_ringing_timer_silences_it);
    RUN_TEST(test_press_on_the_total_time_of_a_ringing_timer_starts_a_stopwatch_with_the_start_cue);
    RUN_TEST(test_running_a_ringing_timer_again_while_another_rings_keeps_the_alarm_on);

    RUN_TEST(test_sleep_resets_selected_timer_and_view);
    RUN_TEST(test_idle_selection_returns_to_running_timer_after_ten_seconds);
    RUN_TEST(test_interaction_restarts_inactive_selection_timeout);
    RUN_TEST(test_paused_selection_resets_and_returns_to_running_timer);
    RUN_TEST(test_inactive_selection_is_kept_without_a_running_timer);
    RUN_TEST(test_zero_selection_returns_to_nonzero_timer_after_ten_seconds);
    RUN_TEST(test_zero_selection_returns_to_paused_nonzero_timer);
    RUN_TEST(test_zero_selection_prefers_running_timer_over_nonzero_timer);
    RUN_TEST(test_zero_selection_is_kept_without_a_nonzero_timer);
    RUN_TEST(test_running_selection_is_not_reset);
    RUN_TEST(test_inactive_selection_does_not_interrupt_settings);

    RUN_TEST(test_the_saved_ringing_melodies_are_loaded);
    RUN_TEST(test_after_updating_from_a_single_saved_melody_ten_beeps_ring);
    RUN_TEST(test_with_nothing_saved_ten_beeps_ring);
    RUN_TEST(test_turning_in_the_melody_picker_plays_the_melody_without_choosing_it);
    RUN_TEST(test_press_in_the_melody_picker_adds_and_removes_the_shown_melody);
    RUN_TEST(test_the_last_ringing_melody_cannot_be_removed);
    RUN_TEST(test_long_press_saves_the_ringing_melodies_and_leaves_the_picker);
    RUN_TEST(test_a_ringing_timer_plays_one_of_the_ringing_melodies_at_random);

    UNITY_END();
}
