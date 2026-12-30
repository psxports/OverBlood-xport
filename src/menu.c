#include "functions.h"
#include "hd.h"
#include "psx_gpu.h"

static uint32 draw_conditional_panel(void);
static uint32 draw_split_panel(void);
static void draw_keypad_entry(void);
static void draw_keypad_exit(void);
static void draw_keypad_digits(uint32 enabled);
static void draw_switch_exit(void);
static void draw_switch_entry(void);
static void draw_switches(uint32 selected);
static void draw_toggle_exit(void);
static void draw_toggle_entry(void);
static void draw_toggles(uint32 cursor, uint32 options);
static void update_toggles(void);
static void update_switches(void);
static uint32 toggle_switch(uint32 index);
static uint32 apply_toggle_pattern(uint32 selected);
static uint32 toggle_if_different(uint32 index, uint32 value);
static void update_keypad(void);
static uint32 set_keypad_number(uint32 value);
static sint32 open_panel(uint32 resource, uint32 duration, uint32 dismissible);

typedef struct PANEL
{
    uint32 resource;
    uint32 phase;
    uint32 duration;
    uint32 dismissible;
    uint32 timer;
    uint32 action;
    uint32 column;
    uint32 row;
    uint32 travel;
    uint32 number;
    uint32 digits;
} PANEL;

typedef struct FADE_BOX
{
    uint32 attribute;
    sint16 x, y;
    uint16 w, h;
    uint8 r, g, b;
} FADE_BOX;

static PANEL panel;
static FADE_BOX fade_box;
static GsSPRITE background[2];
static GsSPRITE menu_spr[16];
static uint32 menu_buffer;
uint32 panel_restore;
uint32 scene_buffer;

static const uint32 keypad[4][4] = {
    {1,  2, 3,  10},
    {4,  5, 6,  10},
    {7,  8, 9,  10},
    {11, 0, 12, 10},
};

static const uint32 toggle_pattern[4][4] = {
    {1, 1, 0, 1},
    {1, 1, 1, 0},
    {0, 1, 1, 0},
    {1, 0, 0, 1},
};

static const uint16 toggle_pos[4][2] = {
    {95,  94 },
    {137, 84 },
    {181, 94 },
    {218, 118},
};

void reset_panel(void)
{
    panel.phase = 0;
}

static uint32 reset_spr_color(GsSPRITE *spr)
{
    FUNCTION_MARKER(0x8003AA84, "SLUS_004.64");
    spr->r = 128;
    spr->g = 128;
    spr->b = 128;
    return 128;
}

static uint32 integer_power(uint32 base, sint32 exponent)
{
    uint32 result = 1;
    FUNCTION_MARKER(0x8003D378, "SLUS_004.64");
    while (exponent > 0)
    {
        result *= base;
        --exponent;
    }
    return result;
}

static char *format_cg_path(sint32 number, char *destination)
{
    const char *pattern;
    char digits[3];
    uint32 index;
    uint32 divisor;
    uint32 remainder;
    sint32 quotient;
    char *cursor;
    uint32 value;
    FUNCTION_MARKER(0x8003CBB0, "SLUS_004.64");
    pattern = "VDATA\\CG???.ALL";
    strcpy(destination, pattern);
    remainder = number;
    for (index = 0; index < 3; ++index)
    {
        divisor = integer_power(10, (sint32)(2 - index));
        quotient = geometry_divide(remainder, divisor);
        digits[index] = (char)(uint8)((uint32)quotient + 48);
        remainder -= quotient * divisor;
    }
    cursor = destination;
    if ((uint8)*cursor != '?')
    {
        ++cursor;
        do
        {
            value = (uint8)*cursor;
            ++cursor;
        } while (value != '?');
        --cursor;
    }
    strncpy(cursor, digits, 3);
    return cursor;
}

static uint32 init_panel_background(void)
{
    uint16 page;
    FUNCTION_MARKER(0x8003CEEC, "SLUS_004.64");
    background[0].attribute = 0x0A000000;
    page = GetTPage(2, 0, 320, 0);
    background[0].tpage = page;
    background[0].u = 0;
    background[0].v = 0;
    background[0].w = 256;
    background[0].h = 240;
    background[0].x = -160;
    background[0].y = -120;
    reset_spr_color(&background[0]);
    background[1].attribute = 0x0A000000;
    page = GetTPage(2, 0, 576, 0);
    background[1].tpage = page;
    background[1].u = 0;
    background[1].v = 0;
    background[1].w = 64;
    background[1].h = 240;
    background[1].x = 96;
    background[1].y = -120;
    reset_spr_color(&background[1]);
    fade_box.attribute = 0x60000000;
    fade_box.x = -160;
    fade_box.y = -120;
    fade_box.w = 320;
    fade_box.h = 240;
    return 320;
}

static void clear_menu_ot(void)
{
    FUNCTION_MARKER(0x8003D3A0, "SLUS_004.64");
    GsClearOtNative(0, 0, &menu_ot[0]);
    GsClearOtNative(0, 0, &menu_ot[1]);
}

static void draw_menu_fade(uint32 level)
{
    uint32 value;
    uint32 buffer;
    FUNCTION_MARKER(0x8003D3E0, "SLUS_004.64");
    value = level << 3;
    if (value >= 256)
        value = 255;
    fade_box.r = (uint8)value;
    fade_box.g = (uint8)value;
    fade_box.b = (uint8)value;
    buffer = menu_buffer;
    hd_box(&fade_box, &menu_ot[buffer], 0);
}

static void swap_menu_buffers(void)
{
    uint32 buffer;
    FUNCTION_MARKER(0x8003D450, "SLUS_004.64");
    DrawSync(0);
    GsSwapDispBuff();
    GsSortClearNative(0, 0, 0, menu_ot[menu_buffer].tag);
    ResetGraph(1);
    buffer = menu_buffer;
    submit_table(&menu_ot[buffer]);
    gs_publish_display_buffer();
    hd_finish_scene();
    present_modal_frame(2);
    hd_begin_ui();
    buffer = GsGetActiveBuff();
    menu_buffer = buffer;
    set_packet_buffer(frame_packets[buffer]);
    buffer = menu_buffer;
    GsClearOtNative(0, 0, &menu_ot[buffer]);
}

uint32 close_panel(void)
{
    FUNCTION_MARKER(0x8003CB7C, "SLUS_004.64");
    if (panel.phase != 1)
        return 3;
    panel.phase = 3;
    panel.timer = 32;
    return 32;
}

uint32 panel_phase(void)
{
    FUNCTION_MARKER(0x8003CBA4, "SLUS_004.64");
    return panel.phase;
}

static uint32 fade_panel_out(void)
{
    uint32 timer, buffer, color;
    FUNCTION_MARKER(0x8003A5F0, "SLUS_004.64");
    buffer = scene_buffer;
    color = 256 - (panel.timer << 3);
    fade_box.r = (uint8)color;
    fade_box.g = (uint8)color;
    fade_box.b = (uint8)color;
    hd_box(&fade_box, &panel_ot[buffer], 0);
    timer = panel.timer - 1;
    panel.timer = timer;
    if (timer == 0)
        panel.phase = 0;
    return timer;
}

static void draw_panel_background(void)
{
    uint32 buffer;
    FUNCTION_MARKER(0x8003A4D8, "SLUS_004.64");
    buffer = scene_buffer;
    hd_fast_sprite(&background[0], &panel_ot[buffer], 1);
    buffer = scene_buffer;
    hd_fast_sprite(&background[1], &panel_ot[buffer], 1);
}

static uint32 fade_panel_in(void)
{
    uint32 timer, buffer, color;
    FUNCTION_MARKER(0x8003A54C, "SLUS_004.64");
    buffer = scene_buffer;
    color = (panel.timer << 3) - 1;
    fade_box.r = (uint8)color;
    fade_box.g = (uint8)color;
    fade_box.b = (uint8)color;
    hd_box(&fade_box, &panel_ot[buffer], 0);
    timer = panel.timer - 1;
    panel.timer = timer;
    if (timer == 0)
    {
        panel.phase = 1;
        panel.timer = panel.duration;
    }
    return 1;
}

void update_panel(void)
{
    uint32 input, timer;
    FUNCTION_MARKER(0x8003A688, "SLUS_004.64");
    GsClearOtNative(0, 0, &panel_ot[scene_buffer]);
    if (panel.phase == 1)
    {
        if (panel.resource == 22 || panel.resource == 23)
            update_keypad();
        else if (panel.resource == 32)
            update_switches();
        else if (panel.resource == 57)
            update_toggles();
        else if (panel.resource == 777)
            draw_conditional_panel();
        else if (panel.resource == 778)
            draw_split_panel();
        else
        {
            input = poll_menu_pad();
            if (panel.dismissible == 1 && input - 5 < 2)
            {
                panel.phase = 3;
                panel.timer = 32;
            }
            if (panel.duration != 0)
            {
                timer = panel.timer - 1;
                panel.timer = timer;
                if (timer == 0)
                {
                    panel.phase = 3;
                    panel.timer = 32;
                }
            }
        }
    }
    else if (panel.phase == 2)
    {
        fade_panel_in();
        if (panel.resource == 22 || panel.resource == 23)
            draw_keypad_entry();
        else if (panel.resource == 32)
            draw_switch_entry();
        else if (panel.resource == 57)
            draw_toggle_entry();
        else if (panel.resource == 777)
            draw_conditional_panel();
        else if (panel.resource == 778)
            draw_split_panel();
    }
    else if (panel.phase == 3)
    {
        fade_panel_out();
        if (panel.resource == 22 || panel.resource == 23)
            draw_keypad_exit();
        else if (panel.resource == 32)
            draw_switch_exit();
        else if (panel.resource == 57)
            draw_toggle_exit();
        else if (panel.resource == 777)
            draw_conditional_panel();
        else if (panel.resource == 778)
            draw_split_panel();
    }
    else
        return;
    draw_panel_background();
}

static uint32 resize_split_panel(void)
{
    uint32 extent, alpha;
    FUNCTION_MARKER(0x8003C954, "SLUS_004.64");
    extent = 240 - ((uint16)script_save.info[INFO_PANEL_RESULT]);
    menu_spr[0].h = extent;
    menu_spr[1].h = extent;
    alpha = (uint8)script_save.info[INFO_PANEL_RESULT];
    menu_spr[2].h = 480 - extent;
    menu_spr[3].h = 480 - extent;
    extent += 0xFF88;
    menu_spr[2].y = (sint16)extent;
    menu_spr[3].y = (sint16)extent;
    menu_spr[0].v = (uint8)alpha;
    menu_spr[1].v = (uint8)alpha;
    return 0xFF88;
}

static uint32 draw_conditional_panel(void)
{
    uint32 index;
    FUNCTION_MARKER(0x8003C760, "SLUS_004.64");
    if (script_save.info[INFO_PANEL_RESULT] != 1)
        return 1;
    for (index = 0; index < 2; ++index)
    {
        hd_fast_sprite(&menu_spr[index], &panel_ot[scene_buffer], 0);
    }
    return 0;
}

static uint32 draw_split_panel(void)
{
    uint32 index;
    FUNCTION_MARKER(0x8003C8D8, "SLUS_004.64");
    resize_split_panel();
    for (index = 0; index < 4; ++index)
    {
        hd_fast_sprite(&menu_spr[index], &panel_ot[scene_buffer], 0);
    }
    return 0;
}

static uint32 set_panel_cursor(const uint32 *config)
{
    GsSPRITE *spr;
    uint32 index, x, y, page_x, page_y, u, v;
    FUNCTION_MARKER(0x8003A980, "SLUS_004.64");
    index = config[2];
    x = config[0];
    y = config[1];
    page_x = config[3];
    page_y = config[4];
    u = config[5];
    v = config[6];
    spr = &menu_spr[index];
    spr->attribute = 0x0A000000;
    spr->tpage = GetTPage(2, 0, (sint32)page_x, (sint32)page_y);
    spr->w = 92;
    spr->h = 184;
    spr->x = (sint16)(x - 160);
    spr->y = (sint16)(y - 120);
    spr->u = (uint8)u;
    spr->v = (uint8)v;
    return 184;
}

static void draw_keypad_entry(void)
{
    uint32 config[7];
    FUNCTION_MARKER(0x8003B614, "SLUS_004.64");
    config[3] = script_save.info[INFO_KEYPAD_SELECTION] != 0 ? 0x380 : 0x300;
    config[0] = 90;
    config[1] = 125;
    config[2] = 8;
    config[4] = 0;
    config[5] = 0;
    config[6] = 0;
    set_panel_cursor(config);
    draw_keypad_digits(0);
}

static void draw_keypad_exit(void)
{
    FUNCTION_MARKER(0x8003B67C, "SLUS_004.64");
    draw_keypad_digits(1);
}

static void draw_keypad_digits(uint32 enabled)
{
    uint32 index;
    FUNCTION_MARKER(0x8003B69C, "SLUS_004.64");
    if (enabled != 0)
    {
        index = 8 - panel.digits;
        if ((sint32)index < 8)
        {
            do
            {
                hd_fast_sprite(&menu_spr[index], &panel_ot[scene_buffer], 0);
                ++index;
            } while (index < 8);
        }
    }
    hd_fast_sprite(&menu_spr[8], &panel_ot[scene_buffer], 0);
}

static void draw_switch_exit(void)
{
    uint32 config[7];
    FUNCTION_MARKER(0x8003BEE4, "SLUS_004.64");
    config[0] = (panel.column + 1) << 6;
    config[1] = 120;
    config[2] = 0;
    config[3] = 0x300;
    config[4] = 0;
    config[5] = 0;
    config[6] = 0;
    set_panel_cursor(config);
    draw_switches(1);
}

static void draw_switch_entry(void)
{
    FUNCTION_MARKER(0x8003BF3C, "SLUS_004.64");
    draw_switches(0);
}

static void draw_switches(uint32 selected)
{
    FUNCTION_MARKER(0x8003BB34, "SLUS_004.64");
    if (script_save.info[INFO_SWITCH_BASE] == 1)
    {
        hd_fast_sprite(&menu_spr[1], &panel_ot[scene_buffer], 0);
        hd_fast_sprite(&menu_spr[4], &panel_ot[scene_buffer], 0);
    }
    if (script_save.info[19] == 1)
    {
        hd_fast_sprite(&menu_spr[2], &panel_ot[scene_buffer], 0);
        hd_fast_sprite(&menu_spr[5], &panel_ot[scene_buffer], 0);
    }
    if (script_save.info[20] == 1)
    {
        hd_fast_sprite(&menu_spr[3], &panel_ot[scene_buffer], 0);
        hd_fast_sprite(&menu_spr[6], &panel_ot[scene_buffer], 0);
    }
    if (selected != 0)
        hd_fast_sprite(&menu_spr[0], &panel_ot[scene_buffer], 0);
}

static void draw_toggle_exit(void)
{
    FUNCTION_MARKER(0x8003C41C, "SLUS_004.64");
    if (panel.action != 0xFFFFFFFF)
        draw_toggles(0, 1);
}

static void draw_toggle_entry(void)
{
    uint32 selected;
    FUNCTION_MARKER(0x8003C450, "SLUS_004.64");
    selected = script_save.info[INFO_PANEL_SELECTION];
    draw_toggles(0, selected == 0xFFFFFFFF ? 1 : 0);
}

static void draw_toggles(uint32 cursor, uint32 options)
{
    uint32 index, buffer, table;
    FUNCTION_MARKER(0x8003C18C, "SLUS_004.64");
    if (script_save.info[23] == 1)
        hd_fast_sprite(&menu_spr[10], &panel_ot[scene_buffer], 0);
    if (cursor != 0)
    {
        table = panel.column;
        buffer = scene_buffer;
        menu_spr[0].x = (sint16)(toggle_pos[table][0] - 160);
        menu_spr[0].y = (sint16)(toggle_pos[table][1] - 120);
        hd_fast_sprite(&menu_spr[0], &panel_ot[buffer], 0);
    }
    if (options != 0)
    {
        static const sint16 indicator[9][2] = {
            {88,  95 },
            {102, 95 },
            {137, 78 },
            {137, 92 },
            {174, 95 },
            {187, 95 },
            {211, 119},
            {224, 119},
            {222, 98 },
        };
        table = script_save.info[22];
        if (table < 9)
        {
            buffer = scene_buffer;
            menu_spr[1].x = (sint16)(indicator[table][0] - 160);
            menu_spr[1].y = (sint16)(indicator[table][1] - 120);
            hd_fast_sprite(&menu_spr[1], &panel_ot[buffer], 0);
        }
        for (index = 0; index < 4; ++index)
        {
            if (script_save.info[INFO_SWITCH_BASE + index] != 0)
            {
                hd_fast_sprite(&menu_spr[2 + index], &panel_ot[scene_buffer], 0);
                hd_fast_sprite(&menu_spr[6 + index], &panel_ot[scene_buffer], 0);
            }
        }
    }
}

static void update_toggles(void)
{
    uint32 input, result;
    FUNCTION_MARKER(0x8003BF5C, "SLUS_004.64");
    input = poll_menu_pad();
    if (panel.action == 0)
    {
        draw_toggles(1, 1);
        if (input == 3)
        {
            if ((sint32)panel.column > 0)
                panel.column -= 1;
        }
        else if (input == 4)
        {
            if ((sint32)panel.column < 3)
                panel.column += 1;
        }
        else if (input == 5)
        {
            script_save.info[INFO_PANEL_RESULT] = 0xFFFFFFFF;
            panel.action = 1;
        }
        else if (input == 6)
        {
            play_sound(20);
            apply_toggle_pattern(panel.column);
        }
    }
    else if (panel.action == 1)
    {
        result = script_save.info[INFO_PANEL_SELECTION];
        if (result == 1)
        {
            panel.phase = 3;
            panel.timer = 32;
        }
        else if (result == 0xFFFFFFFF)
        {
            panel.action = 0;
            script_save.info[INFO_PANEL_RESULT] = 0;
            script_save.info[INFO_PANEL_SELECTION] = 0;
        }
        draw_toggles(1, 1);
    }
    else if (panel.action == 2)
    {
        result = script_save.info[INFO_PANEL_SELECTION] + 3;
        switch (result)
        {
            case 1:
                draw_toggles(0, 1);
                break;
            case 2:
                panel.action = 0;
                script_save.info[INFO_PANEL_RESULT] = 0;
                script_save.info[INFO_PANEL_SELECTION] = 0;
                break;
            case 4:
                panel.phase = 3;
                panel.timer = 32;
                panel.action = 0xFFFFFFFF;
                break;
            case 5:
                panel.phase = 3;
                panel.timer = 32;
                panel.action = 0;
                break;
            default:
                break;
        }
    }
}

static void update_switches(void)
{
    uint32 input, result, timer, config[7];
    FUNCTION_MARKER(0x8003B770, "SLUS_004.64");
    input = poll_menu_pad();
    switch ((panel.action))
    {
        case 0:
            config[0] = (panel.column + 1) << 6;
            config[1] = 120;
            config[2] = 0;
            config[3] = 0x300;
            config[4] = 0;
            config[5] = 0;
            config[6] = 0;
            set_panel_cursor(config);
            draw_switches(1);
            script_save.info[INFO_PANEL_RESULT] = 0;
            script_save.info[INFO_PANEL_SELECTION] = 0;
            if (input == 3)
            {
                if ((sint32)panel.column > 0)
                {
                    panel.travel = 63;
                    panel.action = 11;
                }
            }
            else if (input == 4)
            {
                if ((sint32)panel.column < 2)
                {
                    panel.travel = 63;
                    panel.action = 12;
                }
            }
            else if (input == 5)
            {
                script_save.info[INFO_PANEL_RESULT] = 0xFFFFFFFF;
                panel.action = 1;
            }
            else if (input == 6)
            {
                if (panel.column == 0)
                {
                    toggle_switch(18);
                    toggle_switch(19);
                }
                else if (panel.column == 1 || panel.column == 2)
                {
                    if (panel.column == 1)
                        toggle_switch(18);
                    toggle_switch(19);
                    toggle_switch(20);
                }
                else
                    break;
                script_save.info[INFO_PANEL_RESULT] = 1;
                panel.action = 1;
                play_sound(20);
            }
            break;
        case 1:
            config[0] = (panel.column + 1) << 6;
            config[1] = 120;
            config[2] = 0;
            config[3] = 0x300;
            config[4] = 0;
            config[5] = 0;
            config[6] = 0;
            set_panel_cursor(config);
            draw_switches(1);
            result = script_save.info[INFO_PANEL_SELECTION];
            if (result == 1)
            {
                panel.phase = 3;
                panel.timer = 32;
            }
            else if (result == 0xFFFFFFFF)
            {
                panel.action = 0;
                script_save.info[INFO_PANEL_RESULT] = 0;
                script_save.info[INFO_PANEL_SELECTION] = 0;
            }
            break;
        case 2:
            draw_switches(0);
            if (script_save.info[INFO_PANEL_SELECTION] != 0)
            {
                panel.action = 0;
                script_save.info[INFO_PANEL_RESULT] = 0;
                script_save.info[INFO_PANEL_SELECTION] = 0;
            }
            break;
        case 11:
            config[1] = 120;
            config[2] = 0;
            config[3] = 0x300;
            config[4] = 0;
            config[5] = 0;
            config[6] = 0;
            timer = panel.travel;
            timer -= 10;
            panel.travel = timer;
            config[0] = (panel.column << 6) + timer;
            set_panel_cursor(config);
            draw_switches(1);
            if ((sint32)panel.travel < 10)
            {
                panel.action = 0;
                panel.column -= 1;
            }
            break;
        case 12:
            config[1] = 120;
            config[2] = 0;
            config[3] = 0x300;
            config[4] = 0;
            config[5] = 0;
            config[6] = 0;
            timer = panel.travel;
            timer -= 10;
            panel.travel = timer;
            config[0] = (panel.column << 6) + 128 - timer;
            set_panel_cursor(config);
            draw_switches(1);
            if ((sint32)panel.travel < 10)
            {
                panel.action = 0;
                panel.column += 1;
            }
            break;
        default:
            break;
    }
}

static uint32 toggle_switch(uint32 index)
{
    uint32 value;
    FUNCTION_MARKER(0x8003BEB0, "SLUS_004.64");
    XASSERT(index < 64);
    value = script_save.info[index];
    script_save.info[index] = value == 0 ? 1 : 0;
    return 1;
}

static uint32 apply_toggle_pattern(uint32 selected)
{
    uint32 index;
    FUNCTION_MARKER(0x8003C388, "SLUS_004.64");
    for (index = 0; index < 4; ++index)
    {
        toggle_if_different(index, toggle_pattern[selected][index]);
    }
    script_save.info[19] = 1;
    return 1;
}

static uint32 toggle_if_different(uint32 index, uint32 value)
{
    uint32 previous;
    FUNCTION_MARKER(0x8003C3E8, "SLUS_004.64");
    XASSERT(index < 46);
    previous = script_save.info[INFO_SWITCH_BASE + index];
    script_save.info[INFO_SWITCH_BASE + index] = previous != value ? 1 : 0;
    return 1;
}

static void update_keypad(void)
{
    uint32 input, state, column, row, value, count, timer, page, product, config[7];
    FUNCTION_MARKER(0x8003AA98, "SLUS_004.64");
    input = poll_menu_pad();
    state = panel.action;
    if (state == 0 || state == 2)
    {
        column = panel.column;
        if (column != 3)
        {
            config[1] = (panel.row << 4) + 125;
            config[0] = column * 22 + 90;
            config[2] = 8;
            config[4] = 0;
            config[5] = 0;
            config[6] = 0;
        }
        else
        {
            config[0] = 156;
            config[1] = 162;
            config[2] = 8;
            config[4] = 0;
            config[5] = 0;
            config[6] = 0;
        }
        config[3] = script_save.info[INFO_KEYPAD_SELECTION] != 0 ? 0x380 : 0x300;
        set_panel_cursor(config);
        if (state == 0)
        {
            switch (input)
            {
                case 1:
                    if ((sint32)panel.row > 0 && panel.column != 3)
                    {
                        panel.travel = 16;
                        panel.action = 11;
                    }
                    break;
                case 2:
                    if ((sint32)panel.row < 3 && panel.column != 3)
                    {
                        panel.travel = 16;
                        panel.action = 12;
                    }
                    break;
                case 3:
                    column = panel.column;
                    if ((sint32)column > 0)
                    {
                        panel.travel = 22;
                        panel.action = column == 3 ? 16 : 13;
                    }
                    break;
                case 4:
                    column = panel.column;
                    panel.travel = 22;
                    if ((sint32)column < 2)
                        panel.action = 14;
                    else if (column == 2)
                        panel.action = 15;
                    break;
                case 5:
                    count = panel.digits;
                    if ((sint32)count > 0)
                    {
                        panel.digits = count - 1;
                        panel.number = (sint32)panel.number / 10;
                    }
                    break;
                case 6:
                    value = keypad[panel.row][panel.column];
                    if (value <= 9)
                    {
                        count = panel.digits;
                        if ((sint32)count < 8)
                        {
                            panel.digits = count + 1;
                            value = panel.number;
                            column = panel.column;
                            count = keypad[panel.row][column];
                            value *= 10;
                            panel.number = value;
                            value += count;
                            panel.number = value;
                            play_sound(column + 20);
                        }
                    }
                    else if (value == 10)
                    {
                        play_sound(20);
                        panel.action = 2;
                    }
                    else if (value == 11)
                    {
                        count = panel.digits;
                        if ((sint32)count > 0)
                        {
                            panel.digits = count - 1;
                            panel.number = (sint32)panel.number / 10;
                            play_sound(21);
                        }
                    }
                    else if (value == 12)
                    {
                        panel.number = 0;
                        panel.digits = 0;
                        play_sound(22);
                    }
                    break;
                default:
                    break;
            }
            script_save.info[INFO_PANEL_RESULT] = 0;
            script_save.info[INFO_PANEL_SELECTION] = 0;
            script_save.info[INFO_SWITCH_BASE] = 0;
        }
        else
        {
            value = panel.number;
            count = script_save.info[INFO_PANEL_SELECTION];
            script_save.info[INFO_PANEL_RESULT] = 1;
            script_save.info[INFO_SWITCH_BASE] = value;
            if (count == 1)
            {
                panel.phase = 3;
                panel.timer = 32;
                script_save.info[INFO_PANEL_RESULT] = 0;
                script_save.info[INFO_PANEL_SELECTION] = 0;
                script_save.info[INFO_SWITCH_BASE] = 0;
            }
            else if (count == 0xFFFFFFFF)
            {
                panel.action = 0;
                panel.number = 0;
                panel.digits = 0;
                panel.column = 0;
                panel.row = 0;
                script_save.info[INFO_PANEL_RESULT] = 0;
                script_save.info[INFO_PANEL_SELECTION] = 0;
                script_save.info[INFO_SWITCH_BASE] = 0;
            }
        }
    }
    else if (state == 11 || state == 12)
    {
        timer = panel.travel;
        column = panel.column;
        config[2] = 8;
        config[4] = 0;
        config[5] = 0;
        config[6] = 0;
        timer -= 5;
        panel.travel = timer;
        row = panel.row;
        config[0] = column * 22 + 90;
        config[3] = script_save.info[INFO_KEYPAD_SELECTION] != 0 ? 0x380 : 0x300;
        config[1] = state == 11 ? (row << 4) + timer + 109 : (row << 4) - timer + 141;
        set_panel_cursor(config);
        if ((sint32)panel.travel < 5)
        {
            panel.action = 0;
            panel.row = state == 11 ? panel.row - 1 : panel.row + 1;
        }
    }
    else if (state == 13 || state == 14)
    {
        timer = panel.travel;
        column = panel.column;
        config[2] = 8;
        config[4] = 0;
        config[5] = 0;
        config[6] = 0;
        timer -= 6;
        panel.travel = timer;
        row = panel.row;
        config[0] = state == 13 ? column * 22 + timer + 68 : column * 22 - timer + 112;
        config[3] = script_save.info[INFO_KEYPAD_SELECTION] != 0 ? 0x380 : 0x300;
        config[1] = (row << 4) + 125;
        set_panel_cursor(config);
        if ((sint32)panel.travel < 6)
        {
            panel.action = 0;
            panel.column = state == 13 ? panel.column - 1 : panel.column + 1;
        }
    }
    else if (state == 15)
    {
        timer = panel.travel - 6;
        row = panel.row << 4;
        config[4] = 0;
        config[5] = 0;
        config[6] = 0;
        panel.travel = timer;
        config[2] = 8;
        config[0] = 156 - timer;
        config[3] = script_save.info[INFO_KEYPAD_SELECTION] != 0 ? 0x380 : 0x300;
        config[1] = row + (sint32)((37 - row) * (22 - timer)) / 22 + 125;
        set_panel_cursor(config);
        if ((sint32)panel.travel < 6)
        {
            panel.action = 0;
            panel.column = 3;
        }
    }
    else if (state == 16)
    {
        timer = panel.travel;
        count = timer - 6;
        product = (37 - (panel.row << 4)) * (22 - count);
        page = script_save.info[INFO_KEYPAD_SELECTION];
        config[4] = 0;
        config[5] = 0;
        config[6] = 0;
        panel.travel = count;
        config[0] = timer + 128;
        config[2] = 8;
        config[1] = 162 - ((uint32)((sint32)product / 22));
        config[3] = page != 0 ? 0x380 : 0x300;
        set_panel_cursor(config);
        if ((sint32)panel.travel < 6)
        {
            panel.action = 0;
            panel.column = 2;
        }
    }
    set_keypad_number(panel.number);
    draw_keypad_digits(1);
}

static uint32 set_keypad_digit(uint32 index, uint32 value)
{
    GsSPRITE *spr;
    uint32 offset;
    FUNCTION_MARKER(0x8003B508, "SLUS_004.64");
    offset = index * 36;
    spr = &menu_spr[index];
    spr->attribute = 0x0A000000;
    spr->tpage = GetTPage(2, 0, 640, 0);
    spr->w = 8;
    spr->h = 16;
    spr->x = (sint16)((index << 3) - 32);
    spr->y = -26;
    spr->u = (uint8)(value != 0 ? (value - 1) << 3 : 72);
    spr->v = 0;
    return offset;
}

static uint32 set_keypad_number(uint32 value)
{
    sint32 exponent, quotient;
    uint32 power, product;
    FUNCTION_MARKER(0x8003B460, "SLUS_004.64");
    for (exponent = 7; exponent >= 0; --exponent)
    {
        power = integer_power(10, exponent);
        quotient = (sint32)value / (sint32)power;
        set_keypad_digit(7 - exponent, quotient);
        product = quotient * power;
        value -= product;
    }
    return product;
}

static uint32 init_conditional_panel(void)
{
    FUNCTION_MARKER(0x8003C7E8, "SLUS_004.64");
    menu_spr[0].attribute = 0x0A000000;
    menu_spr[0].tpage = GetTPage(2, 0, 640, 0);
    menu_spr[0].w = 256;
    menu_spr[0].h = 240;
    menu_spr[0].u = 0;
    menu_spr[0].v = 0;
    menu_spr[0].x = -160;
    menu_spr[0].y = -120;
    menu_spr[1].attribute = 0x0A000000;
    menu_spr[1].tpage = GetTPage(2, 0, 896, 0);
    menu_spr[1].w = 64;
    menu_spr[1].h = 240;
    menu_spr[1].u = 0;
    menu_spr[1].v = 0;
    menu_spr[1].x = 96;
    menu_spr[1].y = -120;
    return 96;
}

static uint32 init_split_panel(void)
{
    uint32 page;
    FUNCTION_MARKER(0x8003C9C4, "SLUS_004.64");
    menu_spr[0].attribute = 0x0A000000;
    menu_spr[0].tpage = GetTPage(2, 0, 320, 0);
    menu_spr[0].w = 256;
    menu_spr[0].h = 240;
    menu_spr[0].u = 0;
    menu_spr[0].v = 0;
    menu_spr[0].x = -160;
    menu_spr[0].y = -120;
    menu_spr[1].attribute = 0x0A000000;
    menu_spr[1].tpage = GetTPage(2, 0, 576, 0);
    menu_spr[1].w = 64;
    menu_spr[1].h = 240;
    menu_spr[1].u = 0;
    menu_spr[1].v = 0;
    menu_spr[1].x = 96;
    menu_spr[1].y = -120;
    menu_spr[2].attribute = 0x0A000000;
    menu_spr[2].tpage = GetTPage(2, 0, 640, 0);
    menu_spr[2].w = 256;
    menu_spr[2].h = 240;
    menu_spr[2].u = 0;
    menu_spr[2].v = 0;
    menu_spr[2].x = -160;
    menu_spr[2].y = -120;
    menu_spr[3].attribute = 0x0A000000;
    page = GetTPage(2, 0, 896, 0);
    menu_spr[3].tpage = page;
    menu_spr[3].w = 64;
    menu_spr[3].h = 240;
    menu_spr[3].u = 0;
    menu_spr[3].v = 0;
    menu_spr[3].x = 96;
    menu_spr[3].y = -120;
    return page;
}

static uint32 init_switches(void)
{
    GsSPRITE *spr;
    uint32 index, offset, x, v;
    FUNCTION_MARKER(0x8003BCD0, "SLUS_004.64");
    for (index = 0; index < 3; ++index)
    {
        spr = &menu_spr[index + 1];
        spr->attribute = 0x0A000000;
        spr->tpage = GetTPage(2, 0, 640, 0);
        spr->w = 53;
        spr->h = 22;
        spr->x = (sint16)(index * 63 - 90);
        spr->y = -44;
        spr->u = 0;
        spr->v = (uint8)(index * 23);
    }
    offset = 4;
    x = -84;
    v = 69;
    for (index = 0; index < 3; ++index)
    {
        spr = &menu_spr[offset];
        spr->attribute = 0x0A000000;
        spr->tpage = GetTPage(2, 0, 640, 0);
        spr->w = 42;
        spr->h = 31;
        spr->x = (sint16)x;
        spr->y = -17;
        spr->u = 0;
        spr->v = (uint8)v;
        v += 32;
        ++offset;
        x += 63;
    }
    return 0;
}

static uint32 init_toggles(void)
{
    GsSPRITE *spr;
    uint32 offset, table, y;
    FUNCTION_MARKER(0x8003C498, "SLUS_004.64");
    menu_spr[0].attribute = 0x0A000000;
    menu_spr[0].tpage = GetTPage(2, 0, 640, 0);
    menu_spr[0].w = 26;
    menu_spr[0].h = 20;
    menu_spr[0].u = 37;
    menu_spr[0].v = 188;
    menu_spr[1].attribute = 0x0A000000;
    menu_spr[1].tpage = GetTPage(2, 0, 640, 0);
    menu_spr[1].w = 7;
    menu_spr[1].h = 7;
    menu_spr[1].u = 0;
    menu_spr[1].v = 188;
    table = 0;
    for (offset = 2; offset < 6; ++offset)
    {
        spr = &menu_spr[offset];
        spr->attribute = 0x0A000000;
        spr->tpage = GetTPage(2, 0, 640, 0);
        spr->x = (sint16)(toggle_pos[table][0] - 160);
        spr->y = (sint16)((uint32)toggle_pos[table][1] - 120);
        spr->w = 7;
        spr->h = 7;
        spr->u = 7;
        spr->v = 188;
        ++table;
    }
    y = -87;
    for (offset = 6; offset < 10; ++offset)
    {
        spr = &menu_spr[offset];
        spr->attribute = 0x0A000000;
        spr->tpage = GetTPage(2, 0, 640, 0);
        spr->x = 82;
        spr->y = (sint16)y;
        spr->w = 23;
        spr->h = 2;
        spr->u = 14;
        spr->v = 188;
        y += 20;
    }
    menu_spr[10].attribute = 0x0A000000;
    menu_spr[10].tpage = GetTPage(2, 0, 640, 0);
    menu_spr[10].x = -118;
    menu_spr[10].y = -95;
    menu_spr[10].w = 235;
    menu_spr[10].h = 188;
    menu_spr[10].u = 0;
    menu_spr[10].v = 0;
    return 188;
}

static uint32 init_title_sprites(void)
{
    uint32 index, offset, row, column;
    FUNCTION_MARKER(0x8003D9F4, "SLUS_004.64");
    for (index = 0; index < 4; ++index)
    {
        offset = index;
        menu_spr[offset].attribute = 0x0A000000;
        menu_spr[offset].tpage = GetTPage(2, 0, 640, 0);
        row = index / 2;
        menu_spr[offset].w = (uint16)(156 - 132 * row);
        menu_spr[offset].h = 24;
        menu_spr[offset].x = (sint16)(-8 - 24 * row);
        column = index - 2 * row;
        menu_spr[offset].y = (sint16)(20 * column - 12);
        menu_spr[offset].u = 72;
        menu_spr[offset].v = (uint8)(120 * column);
        reset_spr_color(&menu_spr[offset]);
    }
    fade_box.attribute = 0x60000000;
    fade_box.x = -160;
    fade_box.y = -120;
    fade_box.w = 320;
    fade_box.h = 240;
    return 240;
}

static void draw_title_selection(uint32 device, uint32 *counter, uint32 *phase, sint32 can_continue)
{
    uint32 value, offset;
    sint32 quotient, remainder;
    FUNCTION_MARKER(0x8003D7F8, "SLUS_004.64");
    hd_fast_sprite(&background[0], &menu_ot[menu_buffer], 1);
    hd_fast_sprite(&background[1], &menu_ot[menu_buffer], 1);
    value = *counter + 1;
    *counter = value;
    if (value == 2)
    {
        value = *phase + 1;
        *phase = value;
        if ((sint32)value >= 15)
            *phase = 0;
        *counter = 0;
    }
    remainder = (sint32)*phase % 3;
    offset = device + 2;
    menu_spr[offset].u = (uint8)(48 - 24 * (uint32)remainder);
    quotient = (sint32)*phase / 3;
    menu_spr[offset].v = (uint8)(8 * (15 * device + 3 * (uint32)quotient));
    if (!can_continue)
    {
        GsSPRITE disabled = menu_spr[1];
        disabled.r = 34;
        disabled.g = 38;
        disabled.b = 48;
        hd_fast_sprite(&disabled, &menu_ot[menu_buffer], 0);
    }
    hd_fast_sprite(&menu_spr[device], &menu_ot[menu_buffer], 0);
    hd_fast_sprite(&menu_spr[2 + device], &menu_ot[menu_buffer], 0);
}

sint32 run_title_menu(void)
{
    static uint8 start_held = 1, cross_held = 1;
    uint32 counter, phase, timer, device, level, buttons, confirmed;
    sint32 result;
    FUNCTION_MARKER(0x8003D5BC, "SLUS_004.64");
    sint32 can_continue = has_valid_save();
    init_menu_ot();
    timer = 0;
    device = 0;
    open_panel(779, 0, 0);
    panel.phase = 0;
    init_title_sprites();
    reset_spr_color(&background[0]);
    reset_spr_color(&background[1]);
    phase = 0;
    counter = 0;
    clear_menu_ot();
    hd_begin_ui();
    level = 32;
    do
    {
        --level;
        swap_menu_buffers();
        draw_menu_fade(level);
        draw_title_selection(device, &counter, &phase, can_continue);
    } while (level != 0);
    for (;;)
    {
        confirmed = 0;
        swap_menu_buffers();
        poll_title_codes();
        draw_title_selection(device, &counter, &phase, can_continue);
        buttons = PadRead(0);
        if ((buttons & 0x1000) != 0)
        {
            if ((sint32)timer >= 301)
                timer = 300;
            if (device == 1)
            {
                play_sound(4);
                device = 0;
            }
        }
        if ((buttons & 0x4000) != 0)
        {
            if ((sint32)timer >= 301)
                timer = 300;
            if (can_continue && device == 0)
            {
                play_sound(4);
                device = 1;
            }
        }
        if ((buttons & 0x40) != 0)
        {
            if ((sint32)timer >= 301)
                timer = 300;
            if (cross_held == 0)
            {
                confirmed = 1;
                play_sound(1);
            }
        }
        else
            cross_held = 0;
        if ((buttons & 0x800) != 0)
        {
            if ((sint32)timer >= 301)
                timer = 300;
            if (start_held == 0)
            {
                confirmed = 1;
                play_sound(1);
            }
        }
        else
            start_held = 0;
        ++timer;
        if ((sint32)timer >= 601)
        {
            result = -1;
            break;
        }
        if (confirmed != 0)
        {
            result = device;
            break;
        }
    }
    for (level = 1; level < 34; ++level)
    {
        swap_menu_buffers();
        draw_menu_fade(level);
        draw_title_selection(device, &counter, &phase, can_continue);
    }
    return result;
}

static uint32 panel_entry_is_tim(const uint8 *name)
{
    const uint8 *dot;
    uint8 extension[4];
    FUNCTION_MARKER(0x8003CD10, "SLUS_004.64");
    dot = memchr(name, '.', 29);
    if (!dot)
        return 0;
    uppercase_resource_name(extension, dot + 1, 3);
    return memcmp(extension, "TIM", 3) == 0;
}

static void read_panel_directory(uint32 count, uint32 *types, uint32 *offsets, uint32 *sizes, const uint8 *directory)
{
    uint32 index, available;
    FUNCTION_MARKER(0x8003A430, "SLUS_004.64");
    memcpy(&available, directory, 4);
    if (count > 16 || count > available)
        abort();
    for (index = 0; index < count; ++index)
    {
        const uint8 *entry = directory + 4 + index * 40;
        types[index] = panel_entry_is_tim(entry);
        memcpy(&offsets[index], entry + 32, 4);
        memcpy(&sizes[index], entry + 36, 4);
    }
}

static sint32 upload_panel_region(const uint8 *tim, uint32 size, uint32 position, uint32 dimensions)
{
    PSX_RECT rectangle;
    GpuTimImage image;
    sint32 result;
    FUNCTION_MARKER(0x8003CE84, "SLUS_004.64");
    rectangle.x = (sint16)position;
    rectangle.y = (sint16)(position >> 16);
    rectangle.w = (sint16)dimensions;
    rectangle.h = (sint16)(dimensions >> 16);
    present_modal_frame(2);
    DrawSync(0);
    ResetGraph(1);
    if (size < 8 || !gpu_decode_tim_body(tim + 4, size - 4, &image))
        abort();
    if (rectangle.w < 0 || rectangle.h < 0 || 2u * rectangle.w * rectangle.h > (uint32)(tim + size - image.pixel_data))
        abort();
    LoadImagePSX(&rectangle, (uint32 *)image.pixel_data);
    do
    {
        result = DrawSync(1);
    } while (result != 0);
    return result;
}

static uint32 load_image_header(const char *path, uint8 *destination)
{
    FUNCTION_MARKER(0x8003CCAC, "SLUS_004.64");
    DrawSync(0);
    SetDispMask(1);
    disable_loading_sprite();
    return load_named_resource_slice(path, destination, 0, 0x4000);
}

static uint32 load_image_region(const char *path, uint8 *destination, uint32 offset, uint32 length, uint32 enabled, uint32 rect_xy, uint32 rect_wh)
{
    FUNCTION_MARKER(0x8003CDD4, "SLUS_004.64");
    if (enabled != 1)
        return 1;
    if (offset > 0x7FFFFFFF || length > 0x7FFFFFFF - offset || length > sizeof(resource_staging))
        abort();
    DrawSync(0);
    SetDispMask(1);
    disable_loading_sprite();
    load_named_resource_slice(path, destination, offset, length);
    return upload_panel_region(destination, length, rect_xy, rect_wh);
}

static void load_panel_background(const char *path, uint8 *destination, uint32 offset, uint32 length, uint32 enabled)
{
    FUNCTION_MARKER(0x8003A3D0, "SLUS_004.64");
    load_image_region(path, destination, offset, length, enabled, 320, 0x00F00140);
}

static sint32 open_panel(uint32 resource, uint32 duration, uint32 dismissible)
{
    uint8 *buffer = (uint8 *)resource_staging;
    char filename[32];
    uint32 types[16], offsets[16], sizes[16];
    uint32 index;
    FUNCTION_MARKER(0x80039DC4, "SLUS_004.64");
    SetGraphDebug(0);
    for (index = 0; index < 16; ++index)
    {
        reset_spr_color(&menu_spr[index]);
    }
    format_cg_path((sint32)resource, filename);
    load_image_header(filename, buffer);
    if (resource == 57)
    {
        read_panel_directory(2, types, offsets, sizes, buffer);
        load_panel_background(filename, buffer, offsets[0], sizes[0], types[0]);
        load_image_region(filename, buffer, offsets[1], sizes[1], types[1], 640, 0x00D000EB);
        panel.action = 2;
        panel.number = 0;
        panel.digits = 0;
        script_save.info[INFO_PANEL_RESULT] = 0;
        script_save.info[INFO_PANEL_SELECTION] = 0;
        script_save.info[23] = 0;
        panel.column = 0;
        panel.row = 0;
        init_toggles();
        goto finish;
    }
    if ((sint32)resource < 58)
    {
        if ((sint32)resource < 22)
            goto load_default;
        if ((sint32)resource < 24)
        {
            read_panel_directory(4, types, offsets, sizes, buffer);
            load_panel_background(filename, buffer, offsets[0], sizes[0], types[0]);
            load_image_region(filename, buffer, offsets[1], sizes[1], types[1], 640, 0x00100050);
            load_image_region(filename, buffer, offsets[2], sizes[2], types[2], 768, 0x00B8005C);
            load_image_region(filename, buffer, offsets[3], sizes[3], types[3], 896, 0x00B8005C);
            panel.action = 0;
            panel.number = 0;
            panel.digits = 0;
            panel.column = 0;
            panel.row = 0;
            goto finish;
        }
        if (resource != 32)
            goto load_default;
        read_panel_directory(3, types, offsets, sizes, buffer);
        load_panel_background(filename, buffer, offsets[0], sizes[0], types[0]);
        load_image_region(filename, buffer, offsets[1], sizes[1], types[1], 640, 0x00CF005D);
        load_image_region(filename, buffer, offsets[2], sizes[2], types[2], 768, 0x00B8005C);
        panel.action = 2;
        panel.number = 0;
        panel.digits = 0;
        script_save.info[INFO_PANEL_SELECTION] = 0;
        panel.column = 0;
        panel.row = 0;
        init_switches();
        goto finish;
    }
    if ((sint32)resource < 777)
        goto load_default;
    if ((sint32)resource < 779)
    {
        read_panel_directory(2, types, offsets, sizes, buffer);
        load_panel_background(filename, buffer, offsets[0], sizes[0], types[0]);
        load_image_region(filename, buffer, offsets[1], sizes[1], types[1], 640, 0x00F00140);
        if (resource == 777)
            init_conditional_panel();
        else
            init_split_panel();
        goto finish;
    }
    if (resource != 779)
        goto load_default;
    read_panel_directory(2, types, offsets, sizes, buffer);
    load_panel_background(filename, buffer, offsets[0], sizes[0], types[0]);
    load_image_region(filename, buffer, offsets[1], sizes[1], types[1], 640, 0x00F000E4);
    goto finish;
load_default:
    read_panel_directory(1, types, offsets, sizes, buffer);
    load_panel_background(filename, buffer, offsets[0], sizes[0], types[0]);
finish:
    init_panel_background();
    panel.resource = resource;
    panel.phase = 2;
    panel.duration = duration;
    panel.dismissible = dismissible;
    panel.timer = 32;
    return 32;
}

sint32 start_panel(uint32 resource, uint32 duration, uint32 dismissible)
{
    PSX_RECT rectangle;
    sint32 result;
    FUNCTION_MARKER(0x80018100, "SLUS_004.64");
    stop_xa_track();
    rectangle.x = 0;
    rectangle.y = 0;
    rectangle.w = 320;
    rectangle.h = 480;
    ClearImage(&rectangle, 0, 0, 0);
    reset_graph_after_sync();
    disable_loading_sprite();
    result = open_panel(resource, duration, dismissible);
    panel_restore = 0;
    return result;
}

void restore_panel_scene(void)
{
    FUNCTION_MARKER(0x80018190, "SLUS_004.64");
    reset_graph_after_sync();
    (void)script_save.info[INFO_ROOM];
    reload_room_textures();
    clear_guest_bank_selection();
    game.suppress_music_frame = 0;
}
