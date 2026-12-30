#include "functions.h"
#include "hd.h"

#include "psx_gpu.h"

FRAME_CLOCK frame_clock;

static uint64 cursor;
static uint32 steps_since_present;
static uint32 interval;

void init_frame_clock(void)
{
    FUNCTION_MARKER(0x80012D20, "SLUS_004.64");
    hd_reset();
    cursor = xport_frame();
    frame_clock.tick = (uint32)cursor;
    steps_since_present = 0;
    interval = 2;
}

static void present_completed_frame(void)
{
    psx_native_poll_events();
    uint64 field;
    float fraction = xport_frame_fract(&field);
    float phase = field < cursor || field - cursor >= 2 || frame_clock.paused ? 1.0f : ((float)(field - cursor) + fraction) * 0.5f;
    if (psx_vblank_failed())
        abort();
    if (!hd_present(phase))
    {
        if (!gpu_present())
            abort();
        xport_present_complete();
    }
    steps_since_present = 0;
}

void present_modal_frame(uint32 fields)
{
    uint64 now = xport_frame();
    if (interval != fields || now < cursor || now - cursor > fields * 4)
        cursor = now;
    interval = fields;
    do
    {
        present_completed_frame();
        now = xport_frame();
    } while (now >= cursor && now - cursor < fields);
    cursor = now < cursor ? now : cursor + fields;
}

void schedule_scene_frame(void)
{
    uint64 now;
    FUNCTION_MARKER(0x80012D48, "SLUS_004.64");
    if (interval != 2 || frame_clock.single_step)
        init_frame_clock();
    ++steps_since_present;
    for (;;)
    {
        psx_native_poll_events();
        now = xport_frame();
        if (now < cursor || now - cursor > 8)
        {
            // discard long stalls without replaying suspended time
            hd_reset();
            cursor = now;
            present_completed_frame();
            frame_clock.tick = (uint32)cursor;
            srandPSX(frame_clock.tick);
            return;
        }
        if (now - cursor >= 2 && steps_since_present < 4)
            break;
        present_completed_frame();
    }
    cursor += 2;
    frame_clock.tick = (uint32)cursor;
    srandPSX(frame_clock.tick);
}

void begin_pause(void)
{
    uint32 tick;
    FUNCTION_MARKER(0x800132B8, "SLUS_004.64");
    tick = (uint32)xport_frame();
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
    init_frame_clock();
    tick = (uint32)xport_frame();
    frame_clock.tick = tick;
    frame_clock.timer_start = tick - frame_clock.pause_tick + frame_clock.timer_start;
}

void advance_pause_clock(void)
{
    uint32 tick;
    FUNCTION_MARKER(0x80013348, "SLUS_004.64");
    tick = (uint32)xport_frame();
    frame_clock.tick = tick;
    frame_clock.timer_start = tick - frame_clock.pause_tick + frame_clock.timer_start;
    frame_clock.pause_tick = tick;
    init_frame_clock();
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
    tick = (uint32)xport_frame();
    frame_clock.tick = tick;
    elapsed = tick - frame_clock.start_tick;
    elapsed += frame_clock.saved_ticks;
    progress.elapsed_ticks = elapsed;
    return elapsed;
}
