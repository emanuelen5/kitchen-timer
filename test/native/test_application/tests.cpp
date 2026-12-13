#include <unity.h>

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
void toneAC(unsigned long frequency, uint8_t)
{
    last_tone_frequency = frequency;
    tone_count++;
}
void noToneAC() {}
void save_byte_setting(uint8_t, eeprom_address) {}
void load_byte_setting(uint8_t *setting, eeprom_address) { *setting = 0; }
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
    init_application(&app);
    last_tone_frequency = 0;
    tone_count = 0;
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
        application_handle_event(&app, SECOND_TICK);
    TEST_ASSERT_TRUE(app.power_save.is_asleep());
    TEST_ASSERT_FALSE(display_is_on);
}

void test_when_asleep_single_press_only_wakes_it_up(void)
{
    active_sm()->timer.original_time = 10;
    fall_asleep();
    application_handle_event(&app, SINGLE_PRESS);
    TEST_ASSERT_TRUE(display_is_on);
    TEST_ASSERT_FALSE(app.power_save.is_asleep());
    TEST_ASSERT_EQUAL(SET_TIME, active_sm()->get_state());
}

void test_after_waking_up_single_press_starts_the_timer(void)
{
    active_sm()->timer.original_time = 10;
    fall_asleep();
    application_handle_event(&app, SINGLE_PRESS);
    application_handle_event(&app, SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->get_state());
}

void test_when_asleep_rotation_only_wakes_it_up(void)
{
    fall_asleep();
    application_handle_event(&app, CW_ROTATION);
    TEST_ASSERT_EQUAL(0, active_sm()->get_target_time());
    application_handle_event(&app, CW_ROTATION);
    TEST_ASSERT_EQUAL(1, active_sm()->get_target_time());
}

void test_when_asleep_double_press_only_wakes_it_up(void)
{
    fall_asleep();
    application_handle_event(&app, DOUBLE_PRESS);
    TEST_ASSERT_EQUAL(ACTIVE_TIMER_VIEW, app.current_view);
}

void test_when_awake_single_press_starts_a_stopwatch(void)
{
    application_handle_event(&app, SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->get_state());
    TEST_ASSERT_TRUE(active_sm()->is_stopwatch);
}

void test_when_asleep_single_press_doesnt_start_a_stopwatch(void)
{
    fall_asleep();
    application_handle_event(&app, SINGLE_PRESS);
    TEST_ASSERT_TRUE(active_sm()->is_idle());

    application_handle_event(&app, SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->get_state());
    TEST_ASSERT_TRUE(active_sm()->is_stopwatch);
}

void test_double_press_on_a_stopwatch_opens_a_new_timer(void)
{
    application_handle_event(&app, SINGLE_PRESS);
    application_handle_event(&app, DOUBLE_PRESS);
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
    init_application(&app);
    TEST_ASSERT_TRUE(app.showing_low_battery_warning);
}

void test_low_battery_shows_a_warning_when_waking_up(void)
{
    fall_asleep();
    battery_voltage = low_battery_centivolts;
    application_handle_event(&app, SINGLE_PRESS);
    TEST_ASSERT_TRUE(app.showing_low_battery_warning);
}

void test_charged_battery_shows_no_warning_when_waking_up(void)
{
    fall_asleep();
    application_handle_event(&app, SINGLE_PRESS);
    TEST_ASSERT_FALSE(app.showing_low_battery_warning);
}

void test_low_battery_warning_disappears_after_a_while(void)
{
    battery_voltage = low_battery_centivolts;
    init_application(&app);

    current_millis += LOW_BATTERY_WARNING_DURATION - 1;
    service_application(&app);
    TEST_ASSERT_TRUE(app.showing_low_battery_warning);

    current_millis += 1;
    service_application(&app);
    TEST_ASSERT_FALSE(app.showing_low_battery_warning);
}

void test_interaction_dismisses_the_low_battery_warning_and_is_handled(void)
{
    fall_asleep();
    battery_voltage = low_battery_centivolts;
    application_handle_event(&app, SINGLE_PRESS);
    application_handle_event(&app, CW_ROTATION);
    TEST_ASSERT_FALSE(app.showing_low_battery_warning);
    TEST_ASSERT_EQUAL(1, active_sm()->get_target_time());
}

void test_starting_a_timer_plays_a_cue(void)
{
    active_sm()->timer.original_time = 10;
    application_handle_event(&app, SINGLE_PRESS);
    service_application(&app);
    TEST_ASSERT_EQUAL(1, tone_count);
}

void test_starting_a_stopwatch_plays_a_cue(void)
{
    application_handle_event(&app, SINGLE_PRESS);
    service_application(&app);
    TEST_ASSERT_EQUAL(1, tone_count);
}

void test_resuming_a_paused_timer_plays_a_cue(void)
{
    active_sm()->timer.original_time = 10;
    application_handle_event(&app, SINGLE_PRESS);
    service_application(&app);
    application_handle_event(&app, SINGLE_PRESS);
    service_application(&app);
    TEST_ASSERT_EQUAL(PAUSED, active_sm()->get_state());

    tone_count = 0;
    application_handle_event(&app, SINGLE_PRESS);
    service_application(&app);
    TEST_ASSERT_EQUAL(RUNNING, active_sm()->get_state());
    TEST_ASSERT_EQUAL(1, tone_count);
}

void test_starting_a_timer_while_another_rings_doesnt_silence_it(void)
{
    app.state_machines[0].timer.original_time = 1;
    app.state_machines[1].timer.original_time = 10;
    application_handle_event(&app, SINGLE_PRESS);
    service_application(&app);
    application_handle_event(&app, SECOND_TICK);
    service_application(&app);
    TEST_ASSERT_EQUAL(RINGING, app.state_machines[0].get_state());
    TEST_ASSERT_FALSE(app.buzzer.is_finished());

    application_handle_event(&app, CW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    tone_count = 0;
    application_handle_event(&app, SINGLE_PRESS);
    service_application(&app);
    TEST_ASSERT_EQUAL(RUNNING, app.state_machines[1].get_state());
    TEST_ASSERT_EQUAL(0, tone_count);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());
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
    application_handle_event(&app, SINGLE_PRESS);
    application_handle_event(&app, SINGLE_PRESS);
    service_application(&app);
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
    application_process_timer_transitions(&app);
    application_handle_event(&app, SECOND_TICK);
    TEST_ASSERT_EQUAL(0, app.current_active_sm);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());

    application_handle_event(&app, SINGLE_PRESS);
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());

    application_handle_event(&app, SINGLE_PRESS);
    TEST_ASSERT_TRUE(app.buzzer.is_finished());
}

void test_ringing_timer_expires_as_another_timer_starts_ringing(void)
{
    app.state_machines[0].set_state(RINGING);
    application_process_timer_transitions(&app);
    app.state_machines[0].seconds_in_state = RINGING_TIMEOUT - 1;
    app.state_machines[1].timer.original_time = 1;
    app.state_machines[1].handle_event(SINGLE_PRESS);
    application_process_timer_transitions(&app);

    application_handle_event(&app, SECOND_TICK);
    TEST_ASSERT_EQUAL(SET_TIME, app.state_machines[0].get_state());
    TEST_ASSERT_EQUAL(RINGING, app.state_machines[1].get_state());
    TEST_ASSERT_EQUAL(1, app.current_active_sm);
    TEST_ASSERT_FALSE(app.buzzer.is_finished());
}

void test_repeated_inputs_drain_transition_queue(void)
{
    for (uint8_t index = 0; index < MAX_TIMERS * 2; index++)
        application_handle_event(&app, SINGLE_PRESS);
    TimerTransition transition;
    TEST_ASSERT_FALSE(app.timer_transitions.pop(transition));
    TEST_ASSERT_FALSE(app.timer_transitions.has_overflowed());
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

    RUN_TEST(test_timer_transitions_record_start_and_pause_in_order);
    RUN_TEST(test_timer_transitions_hold_all_expirations_from_one_tick);
    RUN_TEST(test_start_then_pause_before_service_still_plays_cue);
    RUN_TEST(test_simultaneous_expirations_keep_alarm_on_until_last_timer_stops);
    RUN_TEST(test_ringing_timer_expires_as_another_timer_starts_ringing);
    RUN_TEST(test_repeated_inputs_drain_transition_queue);

    UNITY_END();
}
