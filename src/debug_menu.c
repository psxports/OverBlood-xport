#include "functions.h"

static const uint32 debug_packet_count;

static const uint32 debug_page_count = 9;

static uint32 debug_page;

typedef struct DEBUG_ENTRY
{
    uint32 count;
    const char *title;
    const char *label;
    const uint32 *values;
    void (*preview)(sint32);
} DEBUG_ENTRY;

typedef struct DEBUG_PAGE
{
    uint32 selected;
    uint32 scroll;
    uint32 count;
} DEBUG_PAGE;

static uint32 menu_row, menu_scroll, repeat_timer;
static uint8 directions[4] = {1, 1, 1, 1};
static uint8 edges[10] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
uint32 debug_macros[129];

const uint32 room_ids[] = {
    1,   2,          3,   4,   5,   6,   7,   8,   9,   11,  12,  13,  14,  15,  16,  17,

    18,  19,         20,  21,  22,  23,  24,  26,  27,  28,  29,  30,  31,  32,  34,  35,

    36,  37,         38,  39,  40,  41,  43,  44,  45,  46,  47,  49,  50,  60,  101, 102,

    103, 104,        105, 106, 107, 108, 109, 110, 111, 112, 113, 121, 123, 124, 125, 126,

    127, 131,        132, 133, 134, 135, 136, 137, 138, 140, 141, 142, 145, 146, 147, 148,

    149, 0xFFFFFFFF,
};

static const uint32 ground_ids[] = {
    0,
    1,
    2,
    3,
    0xFFFFFFFF,
};

static const uint32 file_ids[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 0xFFFFFFFF,
};

static const uint32 actor_ids[] = {
    1,
    2,
    3,
    4,
    0xFFFFFFFF,
};

static const uint32 visual_ids[] = {
    2,
    3,
    4,
    6,
    22,
    24,
    32,
    37,
    57,
    118,
    119,
    0xFFFFFFFF,
};

static const uint32 floor_ids[] = {
    4,
    3,
    2,
    1,
    0,
    0xFFFFFFFF,
};

static const uint32 item_ids[] = {
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 0xFFFFFFFF,
};

static const uint32 battle_ids[] = {
    1,
    2,
    3,
    4,
    0xFFFFFFFF,
};

static const DEBUG_ENTRY entries[] = {
    {0,   "ROOM CHANGE",   "ROOM",    room_ids,     NULL         },
    {0,   "RUN MACRO",     "MACRO",   debug_macros, NULL         },
    {0,   "GROUND CHANGE", "GROUND",  ground_ids,   NULL         },
    {0,   "SAVE",          "FILE",    file_ids,     NULL         },
    {0,   "LOAD",          "FILE",    file_ids,     NULL         },
    {26,  "MOVIE",         "MOVIE",   NULL,         NULL         },
    {340, "BGM TEST",      "BGM",     NULL,         preview_music},
    {340, "VOICE TEST",    "VOICE",   NULL,         preview_voice},
    {340, "EFFECT TEST",   "EFFECT",  NULL,         preview_sound},
    {0,   "ACTOR ONOFF",   "ACTOR",   actor_ids,    NULL         },
    {340, "CAMERA CHECK1", "CAMERA",  NULL,         NULL         },
    {340, "CAMERA CHECK2", "CAMERA",  NULL,         NULL         },
    {0,   "VISUAL",        "VISUAL",  visual_ids,   NULL         },
    {0,   "FLOOR CHANGE",  "FLOOR",   floor_ids,    NULL         },
    {340, "ACTION",        "ACTION",  NULL,         NULL         },
    {0,   "ITEM GET",      "ITEM",    item_ids,     NULL         },
    {0,   "BATTLE_",       "BATTLE_", battle_ids,   NULL         },
};

enum
{
    DEBUG_ENTRIES = sizeof(entries) / sizeof(entries[0])
};

static DEBUG_PAGE pages[DEBUG_ENTRIES];

static uint32 latch_debug_buttons(void)
{
    uint32 index;
    FUNCTION_MARKER(0x800385B4, "SLUS_004.64");
    for (index = 0; index < 10; ++index)
    {
        edges[index] = 1;
    }
    return 1;
}

static uint32 read_debug_input(void)
{
    static const uint32 edge_masks[8] = {0x20, 0x40, 0x10, 0x80, 4, 8, 1, 2};
    static const uint8 edge_order[8] = {0, 1, 3, 2, 4, 5, 6, 7};
    static const uint32 edge_results[8] = {5, 6, 8, 7, 9, 10, 11, 12};
    static const uint32 direction_masks[4] = {0x1000, 0x4000, 0x8000, 0x2000};
    uint32 input, index, state, timer;
    FUNCTION_MARKER(0x8003816C, "SLUS_004.64");
    input = PadRead(0);
    for (index = 0; index < 4; ++index)
    {
        if ((input & edge_masks[index]) != 0)
        {
            if (edges[edge_order[index]] == 0)
            {
                edges[edge_order[index]] = 1;
                return edge_results[index];
            }
        }
        else
            edges[edge_order[index]] = 0;
    }
    for (index = 0; index < 4; ++index)
    {
        if ((input & direction_masks[index]) != 0)
        {
            state = directions[index];
            if (state == 0)
            {
                directions[index] = 1;
                repeat_timer = 30;
                return index + 1;
            }
            if (state == 1)
            {
                timer = repeat_timer - 1;
                repeat_timer = timer;
                if (timer == 0)
                    directions[index] = 2;
            }
            else if (state == 2)
            {
                timer = repeat_timer;
                if (timer == 0)
                {
                    repeat_timer = 5;
                    return index + 1;
                }
                repeat_timer = timer - 1;
            }
        }
        else
            directions[index] = 0;
    }
    for (index = 4; index < 8; ++index)
    {
        if ((input & edge_masks[index]) != 0)
        {
            if (edges[edge_order[index]] == 0)
            {
                edges[edge_order[index]] = 1;
                return edge_results[index];
            }
        }
        else
            edges[edge_order[index]] = 0;
    }
    return 0;
}

static uint32 choose_debug_value(uint32 menu_index)
{
    const DEBUG_ENTRY *entry = &entries[menu_index];
    DEBUG_PAGE *page = &pages[menu_index];
    uint32 count, visible, selected, scroll, row, number;
    uint32 input, last, before;
    FUNCTION_MARKER(0x80037DF8, "SLUS_004.64");
    latch_debug_buttons();
    count = entry->count;
    if (count == 0)
    {
        while (entry->values[count] != 0xFFFFFFFF)
        {
            ++count;
        }
    }
    visible = (sint32)count < 7 ? count : 7;
    selected = 0;
    if (page->count == count)
    {
        selected = page->selected;
        scroll = page->scroll;
    }
    else
        scroll = 0;
    for (;;)
    {
        FntPrint("<< %s >>\n\n", entry->title);
        for (row = scroll; (sint32)row < (sint32)(scroll + visible); ++row)
        {
            number = entry->values ? entry->values[row] : row;
            FntPrint(row == scroll + selected ? ">> %s %d\n" : "   %s %d\n", entry->label, (sint32)number);
        }
        input = read_debug_input();
        if (input == 6)
        {
            page->selected = selected;
            page->scroll = scroll;
            page->count = count;
            if (!entry->preview)
                return scroll + selected;
            entry->preview((sint32)(scroll + selected));
        }
        if (input == 5)
        {
            page->selected = selected;
            page->scroll = scroll;
            page->count = count;
            return 0xFFFFFFFF;
        }
        if (input == 1)
        {
            --selected;
            if ((sint32)selected < 0)
            {
                selected = 0;
                if (scroll != 0)
                    --scroll;
            }
        }
        if (input == 2)
        {
            ++selected;
            last = visible - 1;
            if ((sint32)last < (sint32)selected)
            {
                selected = last;
                if (scroll != count - visible)
                    ++scroll;
            }
        }
        if (input == 3)
        {
            before = (sint32)scroll < (sint32)visible;
            scroll -= visible;
            if (before != 0)
                scroll = 0;
        }
        if (input == 4)
        {
            before = (sint32)(count - (visible << 1) + 1) < (sint32)scroll;
            scroll += visible;
            if (before != 0)
                scroll = count - visible;
        }
        if (input == 9)
        {
            scroll = 0;
            selected = 0;
        }
        if (input == 10)
        {
            scroll = count - visible;
            selected = visible - 1;
        }
        FntFlush(-1);
        DrawSync(0);
        present_modal_frame(1);
        GsSwapDispBuff();
    }
}

static uint32 *choose_debug_command(uint32 *result, uint32 mode)
{
    PSX_RECT rectangle;
    uint32 count, visible, last, scroll_limit, row;
    uint32 selected, scroll, input, choice, value;
    const DEBUG_ENTRY *entry;
    FUNCTION_MARKER(0x80037A30, "SLUS_004.64");
    latch_debug_buttons();
    rectangle.x = 0;
    rectangle.y = 0;
    rectangle.w = 320;
    rectangle.h = 480;
    ClearImage(&rectangle, 0, 0, 0);
    count = DEBUG_ENTRIES;
    FntLoad(960, 256);
    SetDumpFnt(FntOpen(-80, -40, 160, 80, 1, 512));
    visible = (sint32)count < 7 ? count : 7;
    last = visible - 1;
    scroll_limit = count - visible;
    for (;;)
    {
        FntPrint("<< Debug Menu >>\n\n");
        for (row = 0; (sint32)row < (sint32)visible; ++row)
        {
            selected = menu_row;
            scroll = menu_scroll;
            FntPrint(selected == row ? ">> %s\n" : "   %s\n", entries[scroll + row].title);
        }
        input = read_debug_input();
        if (input == 6)
        {
            choice = choose_debug_value(menu_row + menu_scroll);
            if (choice != 0xFFFFFFFF)
            {
                selected = menu_row;
                scroll = menu_scroll;
                entry = &entries[selected + scroll];
                value = entry->values ? entry->values[choice] : choice;
                result[0] = selected + scroll;
                result[1] = choice;
                result[2] = value;
                return result;
            }
        }
        if (input == 1)
        {
            selected = menu_row - 1;
            menu_row = selected;
            if ((sint32)selected < 0)
            {
                scroll = menu_scroll;
                if (scroll != 0)
                    menu_scroll = scroll - 1;
                menu_row = 0;
            }
        }
        if (input == 2)
        {
            selected = menu_row + 1;
            menu_row = selected;
            if ((sint32)last < (sint32)selected)
            {
                scroll = menu_scroll;
                if (scroll != scroll_limit)
                    menu_scroll = scroll + 1;
                menu_row = last;
            }
        }
        if (input == 3)
        {
            menu_scroll = (sint32)menu_scroll < (sint32)visible ? 0 : menu_scroll - visible;
        }
        if (input == 4)
        {
            menu_scroll = (sint32)(menu_row - (visible << 1) + 1) < (sint32)menu_scroll ? scroll_limit : visible + menu_scroll;
        }
        if (input == 9)
        {
            menu_scroll = 0;
            menu_row = 0;
        }
        if (input == 10)
        {
            menu_scroll = scroll_limit;
            menu_row = last;
        }
        if (input == 5 && mode != 0)
        {
            /* Cancellation has no defined payload */
            result[0] = 0xFFFFFFFF;
            return result;
        }
        FntFlush(-1);
        DrawSync(0);
        present_modal_frame(1);
        GsSwapDispBuff();
    }
}

void run_debug_menu(uint32 *selection, uint32 *value)
{
    uint32 response[3], index, mode;
    FUNCTION_MARKER(0x80017D0C, "SLUS_004.64");
    define_display_buffers(0, 0, 0, 0);
    GsSwapDispBuff();
    choose_debug_command(response, 1);
    FntLoad(960, 256);
    SetDumpFnt(FntOpen(-144, -104, 320, 200, 0, 512));
    define_display_buffers(0, 0, 0, 240);
    switch (response[0])
    {
        case 0:
            if (response[2] != 0)
            {
                mode = scripts.current;
                game.suppress_music_frame = 1;
                scripts.work[0] = 0xFFFFFFFF;
                change_room(mode, response[2], 1);
                mark_room_visited(response[2]);
            }
            break;
        case 1:
            scene_events.push = response[2];
            break;
        case 2:
            set_party_floor(response[2]);
            for (index = 1; index < 5; ++index)
            {
                set_actor_display_height(index, response[2]);
            }
            break;
        case 3:
            write_debug_save((sint32)response[2]);
            break;
        case 4:
            load_debug_save((sint32)response[2]);
            break;
        case 5:
            stop_xa_track();
            play_scene_movie((sint32)response[2]);
            break;
        case 9:
            index = response[2];
            if (actor_first_part[index] == 0)
            {
                show_actor((sint32)index);
                if (response[2] == 3)
                    actor_mode[3] = 3;
                else
                    actor_mode[response[2]] = 1;
                index = response[2];
                if (index != script_save.info[INFO_ACTOR])
                    script_save.info[INFO_PARTNER] = index;
            }
            else
                hide_actor((sint32)index);
            break;
        case 10:
            start_camera_move(response[2], 1, 1, 30);
            break;
        case 11:
            start_camera_move(response[2], 1, 0, 30);
            break;
        case 12:
            while (poll_pad() != 0)
            {
            }
            start_panel(response[2], 180, 1);
            for (;;)
            {
                if (panel_phase() == 0 && panel_restore == 2)
                    break;
                update_scene_frame();
            }
            break;
        case 13:
            select_floor_audio(response[2]);
            break;
        case 14:
            start_action(script_save.info[INFO_ACTOR], response[2], 1, 0, 0, 0);
            disable_player_input();
            while (action_queues[script_save.info[INFO_ACTOR]].active != 0)
            {
                update_scene_frame();
            }
            enable_player_input();
            start_action(script_save.info[INFO_ACTOR], 0, 1, 0, 0, 0);
            repeat_action(script_save.info[INFO_ACTOR], 0);
            break;
        case 15:
            add_item(response[2]);
            show_acquired_item(response[2]);
            break;
        case 16:
            start_battle(response[2]);
            break;
        default:
            break;
    }
    *selection = response[0];
    if (response[0] != 0xFFFFFFFF)
        *value = response[2];
}

uint32 cycle_debug_page(void)
{
    uint32 cursor;
    uint32 limit;
    uint32 result;
    FUNCTION_MARKER(0x8001F854, "SLUS_004.64");
    cursor = debug_page;
    limit = debug_page_count;
    ++cursor;
    debug_page = cursor;
    result = (sint32)cursor < (sint32)limit;
    if (result == 0)
        debug_page = 0;
    return result;
}

void draw_debug_page(void)
{
    uint32 page, index, actor;
    const uint32 *base;
    const char *format;
    FUNCTION_MARKER(0x8001992C, "SLUS_004.64");
    if (battle_active != 0)
        return;
    page = debug_page - 1;
    if (page > 6)
        return;
    switch (page)
    {
        case 0:
            FntPrint("-----EVENT-------\n");
            FntPrint("run event = %d\n", (sint32)scene_events.contact);
            FntPrint("push event = %d\n", (sint32)scene_events.push);
            FntPrint("push event2 = %d\n", (sint32)scene_events.second_push);
            FntPrint("use event = %d\n", (sint32)scene_events.item);
            FntPrint("use event2 = %d\n", (sint32)scene_events.second_item);
            FntPrint("last event = %d\n", (sint32)scene_events.last);
            FntPrint("macro ptr = %d\n", (sint32)scripts.instruction_offset);
            FntPrint("macro cmd = %d\n", (sint32)scripts.command);
            break;
        case 1:
            FntPrint("-----MEMORY-------\n");
            print_model_ranges();
            print_message_range();
            {
                char range[48];
                snprintf(range, sizeof(range), "%p-%p", (void *)room_programs, (void *)(room_programs + 2));
                FntPrint("MAC-ADDR = %s\n", range);
            }
            print_animation_ranges();
            {
                char range[48];
                snprintf(range, sizeof(range), "%p-%p", (void *)resource_staging, (void *)(resource_staging + sizeof(resource_staging) / sizeof(resource_staging[0])));
                FntPrint("READ-BUF = %s\n", range);
            }
            FntPrint("MOVIE-ADDR = shared player\n");
            print_model_storage();
            FntPrint("AREA2 = TOD-ADDR\n");
            FntPrint("AREA3 = GEST-TOD / READ-BUF\n");
            break;
        case 2:
        case 3:
        case 4:
            if (page == 2)
            {
                FntPrint("-----WORK-------\n");
                base = scripts.work;
                format = "WORK:[%2d]=%5d [%2d] =%5d\n";
            }
            else if (page == 3)
            {
                FntPrint("-----SAVE WORK-------\n");
                base = script_save.work;
                format = "SWORK:[%2d]=%5d [%2d] =%5d\n";
            }
            else
            {
                FntPrint("-----INFOMATION-------\n");
                base = script_save.info;
                format = "INFO:[%2d]=%5d [%2d] =%5d\n";
            }
            for (index = 0; index < 16; ++index)
            {
                FntPrint(format, (sint32)index, (sint32)base[index], (sint32)(index + 16), (sint32)base[index + 16]);
            }
            break;
        case 5:
            FntPrint("-----DEBUG 1-------\n");
            FntPrint("PUSH OWNER:=%d\n", (sint32)push_owner);
            FntPrint("RoomObjectNum:=%d\n", (sint32)room_model_count);
            FntPrint("NOWROOM:=%d\n", (sint32)script_save.info[INFO_ROOM]);
            FntPrint("OLDROOM:=%d\n", (sint32)script_save.info[INFO_PREVIOUS_ROOM]);
            FntPrint("GROUND:=%d\n", (sint32)world.current_floor);
            actor = party.separated_actor;
            if (actor >= 1 && actor <= 4)
                FntPrint("BUNRI_SUB_G:=%d\n", (sint32)party.actors[actor - 1].floor);
            FntPrint("AnimeNum:=%d\n", (sint32)world.animation_count);
            FntPrint("FrameMode:=%d\n", (sint32)frame_clock.single_step);
            FntPrint("OldDatTime:=%d\n", (sint32)frame_clock.saved_ticks);
            FntPrint("StartTime:=%d\n", (sint32)frame_clock.start_tick);
            FntPrint("NowTime:=%d\n", (sint32)frame_clock.tick);
            FntPrint("Now_Packet:=%d\n", (sint32)debug_packet_count);
            FntPrint("FrameMode:=%d\n", (sint32)frame_clock.single_step);
            break;
        case 6:
            FntPrint("----- VOICE COUNTER ------\n");
            FntPrint("VOICE CNT:=(%d)\n", (sint32)xa_elapsed_sectors());
            break;
    }
    FntFlush(-1);
}
