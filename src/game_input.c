#include "functions.h"

typedef struct BUTTON_SEQUENCE
{
    uint32 prev;
    uint32 pos;
} BUTTON_SEQUENCE;

uint32 pad_buttons;
uint32 pad_blocked;

static BUTTON_SEQUENCE debug_code = {0xFFFFFFFF, 0};
static BUTTON_SEQUENCE model_code = {0xFFFFFFFF, 0};

static const uint32 debug_buttons[] = {PADLup, PADLdown, PADLup, PADLdown, PADLleft, PADLright, PADLleft, PADLright, PADL1, PADL2, PADR1, PADR2, PADLup, PADLdown, PADLleft, PADLright, 0xFFFFFFFF};

static const uint32 model_buttons[] = {PADL1, PADL2, PADR1, PADR2, PADL1, PADL2, PADR1, PADR2, PADL1, PADL2, PADR1, PADR2, 0xFFFFFFFF, PADL1, PADL2, PADR1, PADR2, 0xFFFFFFFE};

typedef struct MENU_PAD
{
    uint8 up;
    uint8 down;
    uint8 left;
    uint8 right;
    uint8 circle;
    uint8 cross;
    uint32 repeat;
} MENU_PAD;

static MENU_PAD menu_pad = {1, 1, 1, 1, 1, 1, 0};

static uint32 repeat_direction(uint8 *state, uint32 pressed)
{
    if (!pressed)
    {
        *state = 0;
        return 0;
    }
    if (*state == 0)
    {
        *state = 1;
        menu_pad.repeat = 5;
        return 1;
    }
    if (*state == 1)
    {
        --menu_pad.repeat;
        if (!menu_pad.repeat)
            *state = 2;
    }
    else if (*state == 2)
    {
        if (!menu_pad.repeat)
        {
            menu_pad.repeat = 4;
            return 1;
        }
        --menu_pad.repeat;
    }
    return 0;
}

uint32 poll_menu_pad(void)
{
    uint32 buttons;
    FUNCTION_MARKER(0x8003D034, "SLUS_004.64");
    buttons = PadRead(0);
    if (buttons & PADRright)
    {
        if (!menu_pad.circle)
        {
            menu_pad.circle = 1;
            return 5;
        }
    }
    else
        menu_pad.circle = 0;
    if (buttons & PADRdown)
    {
        if (!menu_pad.cross)
        {
            menu_pad.cross = 1;
            return 6;
        }
    }
    else
        menu_pad.cross = 0;
    if (repeat_direction(&menu_pad.up, buttons & PADLup))
        return 1;
    if (repeat_direction(&menu_pad.down, buttons & PADLdown))
        return 2;
    if (repeat_direction(&menu_pad.left, buttons & PADLleft))
        return 3;
    if (repeat_direction(&menu_pad.right, buttons & PADLright))
        return 4;
    return 0;
}

void request_title_reset(uint32 enabled)
{
    FUNCTION_MARKER(0x800265EC, "SLUS_004.64");
    if ((enabled & 255) != 0)
    {
        clear_framebuffers();
        game.exit_code = 100;
    }
}

uint32 poll_pad(void)
{
    uint32 buttons;
    FUNCTION_MARKER(0x80012658, "SLUS_004.64");
    xport_poll();
    buttons = PadRead(0);
    if (buttons == 0x900)
        request_title_reset(1);
    return buttons;
}

uint32 wait_cross_press(void)
{
    FUNCTION_MARKER(0x80028A94, "SLUS_004.64");
    while (PadRead(0) & 0x40)
    {
    }
    while (!(PadRead(0) & 0x40))
    {
    }
    return 0x40;
}

void show_debug_banner(void)
{
    PSX_RECT rectangle;
    sint32 index;
    FUNCTION_MARKER(0x80028AF4, "SLUS_004.64");
    if (GsGetActiveBuff())
        GsSwapDispBuff();
    FntLoad(960, 256);
    SetDumpFnt(FntOpen(-144, -104, 320, 200, 0, 512));
    rectangle.x = 38;
    rectangle.y = 298;
    rectangle.w = 244;
    rectangle.h = 124;
    ClearImage(&rectangle, 144, 144, 144);
    DrawSync(0);
    for (index = 0; index < 120; ++index)
    {
        rectangle.x = 40;
        rectangle.y = (sint16)(index + 60);
        rectangle.w = 240;
        rectangle.h = 1;
        ClearImage(&rectangle, 0, 0, (uint8)index);
        DrawSync(0);
        rectangle.x = 40;
        rectangle.y = (sint16)(index + 300);
        rectangle.w = 240;
        rectangle.h = 1;
        ClearImage(&rectangle, 0, 0, (uint8)index);
        DrawSync(0);
    }
    print_to_both_buffers("OVERBLOOD RELEASE \n\n  VERSION 1.00-N\n\n\nWELCOME TO DEBUG MODE\n", -80, -20, 280, 200);
}

static uint32 poll_model_code(void)
{
    uint32 input;
    uint32 position;
    uint32 result;
    FUNCTION_MARKER(0x800241B0, "SLUS_004.64");
    input = poll_pad();
    result = model_code.prev;
    if (result != input && input)
    {
        position = model_code.pos;
        result = 0xFFFFFFFF;
        if (model_buttons[position] == input)
        {
            ++position;
            model_code.pos = position;
            if (model_buttons[position] == 0xFFFFFFFF)
            {
                play_sound(39);
                position = model_code.pos;
                model_code.prev = input;
                progress.model_y_offset = 0;
                model_code.pos = position + 1;
                result = 1;
                progress.model_code = result;
            }
            else
            {
                result = 0xFFFFFFFE;
                if (model_buttons[model_code.pos] == result)
                {
                    play_sound(2);
                    model_code.pos = 0;
                    model_code.prev = 0xFFFFFFFF;
                    progress.model_code = 2;
                    result = 500;
                    progress.model_y_offset = result;
                }
            }
            model_code.prev = input;
        }
        else
        {
            model_code.pos = 0;
            model_code.prev = result;
        }
    }
    return result;
}

uint32 poll_title_codes(void)
{
    uint32 input;
    uint32 position;
    uint32 next;
    uint32 result;
    FUNCTION_MARKER(0x800240C0, "SLUS_004.64");
    input = poll_pad();
    if (debug_code.prev != input && input)
    {
        position = debug_code.pos;
        if (debug_buttons[position] == input)
        {
            ++position;
            debug_code.pos = position;
            next = debug_buttons[position];
            if (next == 0xFFFFFFFF)
            {
                play_sound(39);
                show_debug_banner();
                present_modal_frame(120);
                clear_framebuffers();
                debug_code.pos = 0;
                debug_code.prev = next;
                game.debug_mode = 1;
            }
            debug_code.prev = input;
        }
        else
        {
            debug_code.pos = 0;
            debug_code.prev = 0xFFFFFFFF;
        }
    }
    result = game.model_codes_enabled;
    if (result)
        result = poll_model_code();
    return result;
}

void handle_pause(void)
{
    uint32 input;
    uint32 blocked;
    uint32 countdown;
    uint32 state;
    FUNCTION_MARKER(0x80014D00, "SLUS_004.64");
    input = poll_pad();
    blocked = game.exit_prompt;
    pad_buttons = input;
    if (blocked || input & 0x800 && input & 0x20)
        return;
    if (game.exit_code == 100)
        return;
    countdown = frame_clock.pause_delay - 1;
    frame_clock.pause_delay = countdown;
    if ((sint32)countdown > 0)
        return;
    input = pad_buttons;
    frame_clock.pause_delay = 0;
    if (input & 0x20)
        return;
    if (input & 0x800)
    {
        frame_clock.paused = 1;
        draw_scene();
    }
    if (!frame_clock.paused)
        return;
    begin_pause();
    present_modal_frame(1);
    input = poll_pad();
    pad_buttons = input;
    if (!(input & 0x800))
        goto wait_press;
    do
    {
        present_modal_frame(1);
        input = poll_pad();
        state = game.exit_code;
        pad_buttons = input;
    } while (state != 100 && input & 0x800);
    if (pad_buttons & 0x800)
        goto wait_release;
wait_press:
    for (;;)
    {
        present_modal_frame(1);
        input = poll_pad();
        state = game.exit_code;
        pad_buttons = input;
        if (state == 100)
            break;
        if (game.debug_mode && input & 2)
        {
            do
            {
                present_modal_frame(1);
                input = poll_pad();
                pad_buttons = input;
            } while (input & 2);
            frame_clock.single_step = 1;
            advance_pause_clock();
            return;
        }
        if (pad_buttons & 0x800)
            break;
    }
    if (!(pad_buttons & 0x800))
        goto resume;
wait_release:
    do
    {
        present_modal_frame(1);
        input = poll_pad();
        state = game.exit_code;
        pad_buttons = input;
    } while (state != 100 && input & 0x800);
resume:
    frame_clock.paused = 0;
    frame_clock.single_step = 0;
    end_pause();
}
