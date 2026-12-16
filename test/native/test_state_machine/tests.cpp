#include <unity.h>
#include <stdio.h>
#include <stdarg.h>

#include "state-machine.h"
#include "config.h"

state_machine_t sm;

uint16_t current_millis;

uint16_t millis(void)
{
    return current_millis;
}

void setUp(void)
{
    sm.init();
    current_millis = 0;
}

void tearDown(void)
{
}

void test_initialize_as_idle(void)
{
    TEST_ASSERT_TRUE(sm.is_idle());
}

void test_when_in_set_time_increment_timer_on_cw_rotation(void)
{
    sm.set_state(SET_TIME);
    sm.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(5, sm.get_target_time());
}

void test_when_in_set_time_decrement_timer_on_ccw_rotation(void)
{
    sm.set_state(SET_TIME);
    sm.timer.original_time = 1;
    sm.handle_event(CCW_ROTATION);
    TEST_ASSERT_EQUAL(0, sm.get_target_time());
}

void test_long_press_resets_time_being_set(void)
{
    sm.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(5, sm.get_target_time());
    sm.handle_event(LONG_PRESS);
    TEST_ASSERT_EQUAL(SET_TIME, sm.get_state());
    TEST_ASSERT_EQUAL(0, sm.get_target_time());
    TEST_ASSERT_TRUE(sm.is_idle());
}

void test_the_fast_rotation_flag_doesnt_change_the_step(void)
{
    sm.set_state(SET_TIME);
    sm.handle_event(CW_ROTATION_FAST);
    TEST_ASSERT_EQUAL(5, sm.get_target_time());
    sm.handle_event(CCW_ROTATION_FAST);
    TEST_ASSERT_EQUAL(0, sm.get_target_time());
}

void test_the_step_size_depends_on_the_time(void)
{
    const uint16_t cases[][2] = {
        {0, 5},
        {60, 70},
        {10 * 60, 11 * 60},
        {3600, 3900},
        {3 * 3600, 3 * 3600 + 900},
    };
    for (auto &c : cases)
    {
        sm.init();
        sm.timer.original_time = c[0];
        sm.handle_event(CW_ROTATION);
        TEST_ASSERT_EQUAL(c[1], sm.get_target_time());
        sm.handle_event(CCW_ROTATION);
        TEST_ASSERT_EQUAL(c[0], sm.get_target_time());
    }
}

void test_rotation_snaps_to_the_grid(void)
{
    sm.set_state(SET_TIME);
    sm.timer.original_time = 62;
    sm.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(70, sm.get_target_time());
    sm.timer.original_time = 62;
    sm.handle_event(CCW_ROTATION);
    TEST_ASSERT_EQUAL(60, sm.get_target_time());
}

void test_when_in_set_time_timer_doesnt_overflow(void)
{
    sm.set_state(SET_TIME);
    sm.timer.original_time = state_machine::max_time;
    sm.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(state_machine::max_time, sm.get_target_time());
}

void test_when_in_set_time_timer_doesnt_underflow(void)
{
    sm.set_state(SET_TIME);
    sm.handle_event(CCW_ROTATION);
    TEST_ASSERT_EQUAL(0, sm.get_target_time());
}

void rotate(event_t event, uint8_t steps, uint16_t ms_between_steps = 10)
{
    for (uint8_t i = 0; i < steps; i++)
    {
        current_millis += ms_between_steps;
        sm.handle_event(event);
    }
}

void set_full_momentum(bool cw)
{
    sm.last_rotation_was_cw = cw;
    sm.millis_of_last_rotation = current_millis;
    sm.rotation_momentum = (ROTATION_MAX_MULTIPLIER - 1) * ROTATION_MOMENTUM_PER_LEVEL;
}

void test_slow_rotation_never_accelerates(void)
{
    sm.set_state(SET_TIME);
    rotate(CW_ROTATION, 30, ROTATION_MOMENTUM_PER_DETENT + 10);
    TEST_ASSERT_EQUAL(60 + 18 * 10, sm.get_target_time());
}

void test_brisk_rotation_accelerates_gradually(void)
{
    sm.set_state(SET_TIME);
    rotate(CW_ROTATION, 9);
    TEST_ASSERT_EQUAL(9 * 5, sm.get_target_time());
    rotate(CW_ROTATION, 1);
    TEST_ASSERT_EQUAL(45 + 2 * 5, sm.get_target_time());
}

void test_acceleration_is_capped(void)
{
    sm.set_state(SET_TIME);
    sm.timer.original_time = 60;
    set_full_momentum(true);
    rotate(CW_ROTATION, 2);
    TEST_ASSERT_EQUAL(60 + 2 * ROTATION_MAX_MULTIPLIER * 10, sm.get_target_time());
}

void test_a_short_pause_keeps_some_momentum(void)
{
    sm.set_state(SET_TIME);
    set_full_momentum(true);
    rotate(CW_ROTATION, 1, 700);
    TEST_ASSERT_EQUAL(2 * 5, sm.get_target_time());
}

void test_a_long_pause_loses_the_momentum(void)
{
    sm.set_state(SET_TIME);
    set_full_momentum(true);
    rotate(CW_ROTATION, 1, 1600);
    TEST_ASSERT_EQUAL(5, sm.get_target_time());
}

void test_changing_direction_resets_the_acceleration(void)
{
    sm.set_state(SET_TIME);
    sm.timer.original_time = 100;
    set_full_momentum(true);
    rotate(CCW_ROTATION, 1);
    TEST_ASSERT_EQUAL(90, sm.get_target_time());
}

void test_accelerated_rotation_stops_at_10_minute_marks(void)
{
    sm.set_state(SET_TIME);
    sm.timer.original_time = 590;
    set_full_momentum(true);
    rotate(CW_ROTATION, 1);
    TEST_ASSERT_EQUAL(600, sm.get_target_time());
    rotate(CW_ROTATION, 1);
    TEST_ASSERT_EQUAL(660, sm.get_target_time());
}

void test_accelerated_rotation_stops_at_the_hour_going_up(void)
{
    sm.set_state(SET_TIME);
    sm.timer.original_time = 3540;
    set_full_momentum(true);
    rotate(CW_ROTATION, 1);
    TEST_ASSERT_EQUAL(3600, sm.get_target_time());
    rotate(CW_ROTATION, 1);
    TEST_ASSERT_EQUAL(3900, sm.get_target_time());
}

void test_accelerated_rotation_stops_at_the_hour_going_down(void)
{
    sm.set_state(SET_TIME);
    sm.timer.original_time = 4200;
    set_full_momentum(false);
    rotate(CCW_ROTATION, 1);
    TEST_ASSERT_EQUAL(3600, sm.get_target_time());
    rotate(CCW_ROTATION, 1);
    TEST_ASSERT_EQUAL(3540, sm.get_target_time());
}

void test_when_running_rotation_snaps_the_time_left(void)
{
    sm.timer.original_time = 10;
    sm.handle_event(SINGLE_PRESS);
    for (uint8_t i = 0; i < 3; i++)
        sm.handle_event(SECOND_TICK);
    sm.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(10, sm.get_time_left());
    sm.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(15, sm.get_time_left());
}

void test_when_running_it_counts_down_until_time_has_passed(void)
{
    sm.timer.original_time = 10;
    sm.set_state(RUNNING);

    int actual_seconds = 0;
    while (true)
    {
        sm.handle_event(SECOND_TICK);
        actual_seconds++;
        if (sm.get_state() != RUNNING)
            break;
    }
    TEST_ASSERT_EQUAL(actual_seconds, 10);
    TEST_ASSERT_EQUAL(RINGING, sm.get_state());
}

void test_when_running_rotation_changes_the_time_left(void)
{
    sm.timer.original_time = 10;
    sm.handle_event(SINGLE_PRESS);
    sm.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(9, sm.get_time_left());

    sm.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(10, sm.get_time_left());
    sm.handle_event(CCW_ROTATION_FAST);
    TEST_ASSERT_EQUAL(5, sm.get_time_left());
}

void run_until_ringing(state_machine_t *sm, uint16_t seconds)
{
    sm->timer.original_time = seconds;
    sm->handle_event(SINGLE_PRESS);
    for (uint16_t i = 0; i < seconds; i++)
        sm->handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(RINGING, sm->get_state());
}

void test_when_ringing_the_elapsed_time_keeps_counting_up(void)
{
    run_until_ringing(&sm, 3);
    TEST_ASSERT_EQUAL(3, sm.get_elapsed_time());

    sm.handle_event(SECOND_TICK);
    sm.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(5, sm.get_elapsed_time());
}

void test_elapsed_time_starts_over_the_next_time_it_runs(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(SECOND_TICK);
    sm.handle_event(LONG_PRESS);

    run_until_ringing(&sm, 3);
    TEST_ASSERT_EQUAL(3, sm.get_elapsed_time());
}

void test_elapsed_time_doesnt_overflow(void)
{
    run_until_ringing(&sm, state_machine::max_time - 1);
    sm.handle_event(SECOND_TICK);
    sm.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(state_machine::max_time, sm.get_elapsed_time());
}

void test_when_ringing_it_shows_the_set_time_first(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(SHOW_TARGET_TIME, sm.ringing_display);
    TEST_ASSERT_EQUAL(3, sm.get_ringing_display_time());
}

void test_a_press_right_when_it_rings_sets_the_same_time_again(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(SET_TIME, sm.get_state());
    TEST_ASSERT_EQUAL(3, sm.get_target_time());
}

void test_when_ringing_long_press_clears_it(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(LONG_PRESS);
    TEST_ASSERT_TRUE(sm.is_idle());
    TEST_ASSERT_EQUAL(0, sm.get_elapsed_time());
}

void show_while_ringing(ringing_display_t display)
{
    for (uint8_t i = 0; i < RINGING_DISPLAY_COUNT && sm.ringing_display != display; i++)
        sm.handle_event(CW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(display, sm.ringing_display);
}

void test_when_ringing_press_on_the_set_time_sets_the_same_time_again(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(SECOND_TICK);
    show_while_ringing(SHOW_TARGET_TIME);
    sm.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(SET_TIME, sm.get_state());
    TEST_ASSERT_EQUAL(3, sm.get_target_time());
    TEST_ASSERT_EQUAL(0, sm.get_elapsed_time());

    sm.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, sm.get_state());
    TEST_ASSERT_FALSE(sm.is_stopwatch);
    TEST_ASSERT_EQUAL(3, sm.get_time_left());
}

void test_the_set_time_opened_from_a_ringing_timer_can_be_changed(void)
{
    run_until_ringing(&sm, 3);
    show_while_ringing(SHOW_TARGET_TIME);
    sm.handle_event(SINGLE_PRESS);
    sm.handle_event(CW_ROTATION);
    TEST_ASSERT_EQUAL(5, sm.get_target_time());
}

void test_when_ringing_press_on_the_total_time_starts_a_stopwatch_from_it(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(SECOND_TICK);
    show_while_ringing(SHOW_TOTAL_TIME);
    sm.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, sm.get_state());
    TEST_ASSERT_TRUE(sm.is_stopwatch);
    TEST_ASSERT_EQUAL(0, sm.get_target_time());
    TEST_ASSERT_EQUAL(4, sm.get_elapsed_time());

    for (uint16_t i = 0; i < RINGING_TIMEOUT; i++)
        sm.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(RUNNING, sm.get_state());
    TEST_ASSERT_EQUAL(4 + RINGING_TIMEOUT, sm.get_elapsed_time());
}

void test_when_ringing_press_on_the_overdue_time_starts_a_stopwatch_from_it(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(SECOND_TICK);
    sm.handle_event(SECOND_TICK);
    show_while_ringing(SHOW_OVERDUE_TIME);
    sm.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, sm.get_state());
    TEST_ASSERT_TRUE(sm.is_stopwatch);
    TEST_ASSERT_EQUAL(0, sm.get_target_time());
    TEST_ASSERT_EQUAL(2, sm.get_elapsed_time());
}

void test_when_ringing_double_press_runs_it_again_with_the_same_time(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(SECOND_TICK);
    sm.handle_event(DOUBLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, sm.get_state());
    TEST_ASSERT_FALSE(sm.is_stopwatch);
    TEST_ASSERT_EQUAL(0, sm.get_elapsed_time());
    TEST_ASSERT_EQUAL(3, sm.get_time_left());

    for (uint8_t i = 0; i < 3; i++)
        sm.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(RINGING, sm.get_state());
}

void test_it_runs_again_with_the_time_it_was_changed_to_while_running(void)
{
    sm.timer.original_time = 10;
    sm.handle_event(SINGLE_PRESS);
    sm.handle_event(CW_ROTATION);
    for (uint8_t i = 0; i < 15; i++)
        sm.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(RINGING, sm.get_state());

    sm.handle_event(DOUBLE_PRESS);
    TEST_ASSERT_EQUAL(15, sm.get_time_left());
}

void test_when_ringing_cw_pressed_rotation_cycles_through_overdue_total_and_target_time(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(SECOND_TICK);

    sm.handle_event(CW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(1, sm.get_ringing_display_time());
    sm.handle_event(CW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(4, sm.get_ringing_display_time());
    sm.handle_event(CW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(3, sm.get_ringing_display_time());
}

void test_when_ringing_ccw_pressed_rotation_cycles_through_total_overdue_and_target_time(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(SECOND_TICK);

    sm.handle_event(CCW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(4, sm.get_ringing_display_time());
    sm.handle_event(CCW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(1, sm.get_ringing_display_time());
    sm.handle_event(CCW_PRESSED_ROTATION);
    TEST_ASSERT_EQUAL(3, sm.get_ringing_display_time());
}

void test_when_ringing_rotation_changes_nothing(void)
{
    run_until_ringing(&sm, 3);
    const ringing_display_t shown = sm.ringing_display;
    sm.handle_event(CW_ROTATION);
    sm.handle_event(CCW_ROTATION_FAST);
    TEST_ASSERT_EQUAL(RINGING, sm.get_state());
    TEST_ASSERT_EQUAL(3, sm.get_target_time());
    TEST_ASSERT_EQUAL(3, sm.get_elapsed_time());
    TEST_ASSERT_EQUAL(shown, sm.ringing_display);
    TEST_ASSERT_FALSE(sm.showing_ringing_display_label);
}

void test_it_shows_the_set_time_again_the_next_time_it_rings(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(CW_PRESSED_ROTATION);
    sm.handle_event(LONG_PRESS);

    run_until_ringing(&sm, 3);
    TEST_ASSERT_EQUAL(SHOW_TARGET_TIME, sm.ringing_display);
}

void test_when_ringing_starts_it_doesnt_show_the_label(void)
{
    run_until_ringing(&sm, 3);
    sm.service();
    TEST_ASSERT_FALSE(sm.showing_ringing_display_label);
}

void test_when_ringing_pressed_rotation_shows_the_label_for_a_while(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(CW_PRESSED_ROTATION);
    TEST_ASSERT_TRUE(sm.showing_ringing_display_label);

    current_millis += RINGING_DISPLAY_LABEL_DURATION - 1;
    sm.service();
    TEST_ASSERT_TRUE(sm.showing_ringing_display_label);

    current_millis++;
    sm.service();
    TEST_ASSERT_FALSE(sm.showing_ringing_display_label);
}

void test_when_ringing_another_pressed_rotation_keeps_showing_the_label(void)
{
    run_until_ringing(&sm, 3);
    sm.handle_event(CW_PRESSED_ROTATION);
    current_millis += RINGING_DISPLAY_LABEL_DURATION / 2;
    sm.handle_event(CCW_PRESSED_ROTATION);

    current_millis += RINGING_DISPLAY_LABEL_DURATION - 1;
    sm.service();
    TEST_ASSERT_TRUE(sm.showing_ringing_display_label);

    current_millis++;
    sm.service();
    TEST_ASSERT_FALSE(sm.showing_ringing_display_label);
}

void test_when_time_is_zero_single_press_starts_a_stopwatch(void)
{
    sm.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, sm.get_state());
    TEST_ASSERT_TRUE(sm.is_stopwatch);
    TEST_ASSERT_FALSE(sm.is_idle());
}

void test_stopwatch_counts_up_without_ringing(void)
{
    sm.handle_event(SINGLE_PRESS);
    for (uint8_t i = 0; i < 100; i++)
        sm.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(RUNNING, sm.get_state());
    TEST_ASSERT_EQUAL(100, sm.get_elapsed_time());
}

void test_stopwatch_can_be_paused_and_resumed(void)
{
    sm.handle_event(SINGLE_PRESS);
    sm.handle_event(SECOND_TICK);
    sm.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(PAUSED, sm.get_state());
    sm.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(1, sm.get_elapsed_time());

    sm.handle_event(SINGLE_PRESS);
    TEST_ASSERT_EQUAL(RUNNING, sm.get_state());
    sm.handle_event(SECOND_TICK);
    TEST_ASSERT_EQUAL(2, sm.get_elapsed_time());
}

void test_stopwatch_ignores_rotation(void)
{
    sm.handle_event(SINGLE_PRESS);
    sm.handle_event(CW_ROTATION);
    sm.handle_event(SINGLE_PRESS);
    sm.handle_event(CW_ROTATION_FAST);
    TEST_ASSERT_EQUAL(0, sm.get_target_time());
    TEST_ASSERT_TRUE(sm.is_stopwatch);
}

void test_long_press_resets_the_stopwatch(void)
{
    sm.handle_event(SINGLE_PRESS);
    sm.handle_event(SECOND_TICK);
    sm.handle_event(LONG_PRESS);
    TEST_ASSERT_TRUE(sm.is_idle());
    TEST_ASSERT_FALSE(sm.is_stopwatch);
    TEST_ASSERT_EQUAL(0, sm.get_elapsed_time());
}

void test_after_resetting_a_stopwatch_a_timer_rings_again(void)
{
    sm.handle_event(SINGLE_PRESS);
    sm.handle_event(LONG_PRESS);
    run_until_ringing(&sm, 3);
}

uint16_t run_until_state_times_out(state_machine_t *sm, state_t initial_state)
{
    uint16_t seconds = 0;
    while (true)
    {
        sm->handle_event(SECOND_TICK);
        seconds++;

        if (sm->get_state() != initial_state)
            return seconds;
        bool panic = seconds == 0;
        if (panic)
            TEST_FAIL_MESSAGE("The state was never left");
    }
}

void test_ringing_exits_after_5_minutes(void)
{
    sm.set_state(RINGING);

    uint16_t seconds = run_until_state_times_out(&sm, RINGING);

    TEST_ASSERT_EQUAL(5 * 60, seconds);
}

void test_ringing_timeout_counts_from_when_ringing_started(void)
{
    sm.timer.original_time = 10;
    sm.set_state(RUNNING);
    run_until_state_times_out(&sm, RUNNING);

    uint16_t seconds = run_until_state_times_out(&sm, RINGING);

    TEST_ASSERT_EQUAL(5 * 60, seconds);
}

void test_gh_issue_94_decrementing_below_zero_makes_it_wrap(void)
{
    sm.set_state(SET_TIME);
    sm.timer.original_time = 0;
    sm.handle_event(CCW_ROTATION);
    TEST_ASSERT_EQUAL(0, sm.get_target_time());
    sm.handle_event(CCW_ROTATION_FAST);
    TEST_ASSERT_EQUAL(0, sm.get_target_time());
}

void test_resets_target_time_when_timer_ends(void)
{
    sm.timer.original_time = 3;
    sm.set_state(RINGING);

    run_until_state_times_out(&sm, RINGING);
    TEST_ASSERT_EQUAL(0, sm.get_target_time());
}

int main()
{
    UNITY_BEGIN();

    RUN_TEST(test_initialize_as_idle);
    RUN_TEST(test_when_in_set_time_increment_timer_on_cw_rotation);
    RUN_TEST(test_when_in_set_time_decrement_timer_on_ccw_rotation);
    RUN_TEST(test_long_press_resets_time_being_set);
    RUN_TEST(test_the_fast_rotation_flag_doesnt_change_the_step);
    RUN_TEST(test_the_step_size_depends_on_the_time);
    RUN_TEST(test_rotation_snaps_to_the_grid);
    RUN_TEST(test_when_in_set_time_timer_doesnt_overflow);
    RUN_TEST(test_when_in_set_time_timer_doesnt_underflow);
    RUN_TEST(test_slow_rotation_never_accelerates);
    RUN_TEST(test_brisk_rotation_accelerates_gradually);
    RUN_TEST(test_acceleration_is_capped);
    RUN_TEST(test_a_short_pause_keeps_some_momentum);
    RUN_TEST(test_a_long_pause_loses_the_momentum);
    RUN_TEST(test_changing_direction_resets_the_acceleration);
    RUN_TEST(test_accelerated_rotation_stops_at_10_minute_marks);
    RUN_TEST(test_accelerated_rotation_stops_at_the_hour_going_up);
    RUN_TEST(test_accelerated_rotation_stops_at_the_hour_going_down);
    RUN_TEST(test_when_running_rotation_snaps_the_time_left);
    RUN_TEST(test_when_running_it_counts_down_until_time_has_passed);
    RUN_TEST(test_ringing_exits_after_5_minutes);
    RUN_TEST(test_ringing_timeout_counts_from_when_ringing_started);
    RUN_TEST(test_when_running_rotation_changes_the_time_left);
    RUN_TEST(test_when_ringing_the_elapsed_time_keeps_counting_up);
    RUN_TEST(test_elapsed_time_starts_over_the_next_time_it_runs);
    RUN_TEST(test_elapsed_time_doesnt_overflow);
    RUN_TEST(test_when_ringing_it_shows_the_set_time_first);
    RUN_TEST(test_a_press_right_when_it_rings_sets_the_same_time_again);
    RUN_TEST(test_when_ringing_long_press_clears_it);
    RUN_TEST(test_when_ringing_press_on_the_set_time_sets_the_same_time_again);
    RUN_TEST(test_the_set_time_opened_from_a_ringing_timer_can_be_changed);
    RUN_TEST(test_when_ringing_press_on_the_total_time_starts_a_stopwatch_from_it);
    RUN_TEST(test_when_ringing_press_on_the_overdue_time_starts_a_stopwatch_from_it);
    RUN_TEST(test_when_ringing_double_press_runs_it_again_with_the_same_time);
    RUN_TEST(test_it_runs_again_with_the_time_it_was_changed_to_while_running);
    RUN_TEST(test_when_ringing_cw_pressed_rotation_cycles_through_overdue_total_and_target_time);
    RUN_TEST(test_when_ringing_ccw_pressed_rotation_cycles_through_total_overdue_and_target_time);
    RUN_TEST(test_when_ringing_rotation_changes_nothing);
    RUN_TEST(test_it_shows_the_set_time_again_the_next_time_it_rings);
    RUN_TEST(test_when_ringing_starts_it_doesnt_show_the_label);
    RUN_TEST(test_when_ringing_pressed_rotation_shows_the_label_for_a_while);
    RUN_TEST(test_when_ringing_another_pressed_rotation_keeps_showing_the_label);
    RUN_TEST(test_when_time_is_zero_single_press_starts_a_stopwatch);
    RUN_TEST(test_stopwatch_counts_up_without_ringing);
    RUN_TEST(test_stopwatch_can_be_paused_and_resumed);
    RUN_TEST(test_stopwatch_ignores_rotation);
    RUN_TEST(test_long_press_resets_the_stopwatch);
    RUN_TEST(test_after_resetting_a_stopwatch_a_timer_rings_again);
    RUN_TEST(test_gh_issue_94_decrementing_below_zero_makes_it_wrap);
    RUN_TEST(test_resets_target_time_when_timer_ends);

    UNITY_END();
}
