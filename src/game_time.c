#include "functions.h"

FRAME_CLOCK frame_clock = {1};

void init_frame_clock(void)
{
    uint32 tick;
    FUNCTION_MARKER(0x80012D20, "SLUS_004.64");
    tick = VSync(-1);
    frame_clock.tick = tick;
    frame_clock.prev_tick = tick;
}

sint32 wait_frame_steps(void)
{
    uint32 tick;
    sint32 fields;
    FUNCTION_MARKER(0x80012D48, "SLUS_004.64");
    do
    {
        tick = VSync(-1);
        frame_clock.tick = tick;
    } while ((sint32)(tick - frame_clock.prev_tick) < 2);
    fields = (sint32)(frame_clock.tick - frame_clock.prev_tick) >> 1;
    if (fields >= 5)
        fields = 4;
    frame_clock.prev_tick = frame_clock.tick;
    srandPSX(frame_clock.prev_tick);
    return fields;
}

void begin_pause(void)
{
    uint32 tick;
    FUNCTION_MARKER(0x800132B8, "SLUS_004.64");
    tick = VSync(-1);
    frame_clock.tick = tick;
    frame_clock.pause_tick = tick;
    if ((sint32)xa_track() >= 101)
    {
        pause_xa_stream();
        frame_clock.pause_delay = 15;
    }
}

void end_pause(void)
{
    uint32 tick;
    FUNCTION_MARKER(0x80013304, "SLUS_004.64");
    resume_xa_stream();
    tick = VSync(-1);
    frame_clock.tick = tick;
    frame_clock.timer_start = tick - frame_clock.pause_tick + frame_clock.timer_start;
}

void advance_pause_clock(void)
{
    uint32 tick;
    FUNCTION_MARKER(0x80013348, "SLUS_004.64");
    tick = VSync(-1);
    frame_clock.tick = tick;
    frame_clock.timer_start = tick - frame_clock.pause_tick + frame_clock.timer_start;
    tick = VSync(-1);
    frame_clock.tick = tick;
    frame_clock.pause_tick = tick;
}

void set_countdown(uint32 mode, uint32 seconds)
{
    FUNCTION_MARKER(0x8001322C, "SLUS_004.64");
    frame_clock.timer_mode = mode;
    if (mode)
    {
        frame_clock.timer_start = frame_clock.tick;
        frame_clock.timer_duration = 60 * seconds;
    }
}

uint32 countdown_seconds(void)
{
    uint32 elapsed, remaining;
    FUNCTION_MARKER(0x8001325C, "SLUS_004.64");
    elapsed = frame_clock.tick;
    elapsed -= frame_clock.timer_start;
    remaining = frame_clock.timer_duration - elapsed;
    if ((sint32)remaining < 0)
        remaining = 0;
    return (uint32)((sint32)remaining / 60);
}

uint32 save_elapsed_ticks(void)
{
    uint32 tick;
    uint32 elapsed;
    FUNCTION_MARKER(0x800181CC, "SLUS_004.64");
    tick = VSync(-1);
    frame_clock.tick = tick;
    elapsed = tick - frame_clock.start_tick;
    elapsed += frame_clock.saved_ticks;
    progress.elapsed_ticks = elapsed;
    return elapsed;
}
