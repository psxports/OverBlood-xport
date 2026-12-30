#include "functions.h"
#include "hd.h"

typedef struct ITEM_MODEL
{
    uint32 model;
    uint32 equipped_model;
    uint32 rotation[3];
} ITEM_MODEL;

static uint32 handle_pickup_input(void);
static uint32 handle_prompt_input(void);

uint32 prompt_selection;

static uint32 pulse, pulse_step = 1;
static uint32 prompt_text0, prompt_text1;
static uint32 previous_buttons = 0xFFFFFFFF, held_frames, repeat_frames;

INVENTORY inventory = {1, 1};

static const ITEM_MODEL item_models[50] = {
    {0,  0, {0, 100, 0}},
    {0,  0, {0, 50, 0} },
    {1,  0, {50, 0, 0} },
    {2,  0, {0, 50, 0} },
    {3,  0, {50, 0, 0} },
    {4,  1, {50, 0, 50}},
    {5,  2, {0, 50, 0} },
    {6,  3, {0, 50, 50}},
    {7,  0, {0, 50, 0} },
    {8,  0, {20, 50, 0}},
    {9,  4, {0, 50, 0} },
    {10, 0, {0, 50, 0} },
    {11, 5, {0, 50, 0} },
    {12, 0, {10, 20, 0}},
    {13, 0, {0, 50, 0} },
    {14, 0, {0, 50, 0} },
    {15, 6, {20, 50, 0}},
    {16, 0, {50, 0, 0} },
    {17, 7, {0, 50, 0} },
    {18, 0, {0, 50, 0} },
    {19, 0, {0, 50, 0} },
    {20, 0, {50, 50, 0}},
    {21, 0, {0, 50, 0} },
    {22, 0, {0, 50, 0} },
    {23, 0, {50, 50, 0}},
    {24, 0, {0, 50, 0} },
    {25, 0, {0, 50, 0} },
    {26, 0, {0, 50, 0} },
    {27, 0, {0, 50, 0} },
    {28, 0, {50, 50, 0}},
    {29, 0, {0, 50, 0} },
    {30, 0, {0, 50, 0} },
    {31, 0, {50, 50, 0}},
    {0,  0, {0, 50, 0} },
    {0,  0, {0, 50, 0} },
    {0,  0, {0, 50, 0} },
    {0,  0, {0, 50, 0} },
    {0,  0, {0, 50, 0} },
    {0,  0, {0, 50, 0} },
    {0,  0, {0, 50, 0} },
    {0,  0, {0, 50, 0} },
    {0,  0, {0, 0, 0}  },
    {0,  0, {0, 0, 0}  },
    {0,  0, {0, 0, 0}  },
    {0,  0, {0, 0, 0}  },
    {0,  0, {0, 0, 0}  },
    {0,  0, {0, 0, 0}  },
    {0,  0, {0, 0, 0}  },
    {0,  0, {0, 0, 0}  },
    {0,  0, {0, 0, 0}  },
};

uint32 add_item(uint32 index)
{
    uint32 value;
    FUNCTION_MARKER(0x8002DD84, "SLUS_004.64");
    XASSERT(index < 50);
    value = inventory.count[index] + 1;
    inventory.count[index] = value;
    return value;
}

void clear_item(uint32 index)
{
    FUNCTION_MARKER(0x8002DDA8, "SLUS_004.64");
    XASSERT(index < 50);
    inventory.count[index] = 0;
}

uint32 consume_item(uint32 index)
{
    uint32 value;
    FUNCTION_MARKER(0x8002DDC4, "SLUS_004.64");
    XASSERT(index < 50);
    value = inventory.count[index];
    if ((sint32)value > 0)
        inventory.count[index] = value - 1;
    return value - 1;
}

uint32 item_count(uint32 index)
{
    FUNCTION_MARKER(0x8002DDF0, "SLUS_004.64");
    XASSERT(index < 50);
    return inventory.count[index];
}

sint32 find_available_item(void)
{
    uint32 previous;
    uint32 index;
    uint32 value;
    FUNCTION_MARKER(0x8002E4B4, "SLUS_004.64");
    previous = inventory.initial_delay;
    scene_models[5].coord.flg = 0;
    for (index = 0; index < 50; ++index)
    {
        value = inventory.count[index];
        if (value != 0)
        {
            inventory.delay = previous;
            inventory.text_step = 0;
            return (sint32)value;
        }
    }
    return 0;
}

static uint32 select_next_item(void)
{
    uint32 next;
    uint32 cursor;
    uint32 previous;
    uint32 value;
    FUNCTION_MARKER(0x8002E510, "SLUS_004.64");
    XASSERT(inventory.selected < 50);
    scene_models[5].coord.flg = 0;
    next = inventory.selected + 1;
    if ((sint32)next < 50)
    {
        previous = inventory.initial_delay;
        for (cursor = next; (sint32)cursor < 50; ++cursor)
        {
            value = inventory.count[cursor];
            if (value != 0)
                goto found;
        }
    }
    if ((sint32)next > 0)
    {
        previous = inventory.initial_delay;
        for (cursor = 0; (sint32)cursor < (sint32)next; ++cursor)
        {
            value = inventory.count[cursor];
            if (value != 0)
                goto found;
        }
    }
    inventory.selected = 0;
    return 0;
found:
    inventory.selected = cursor;
    inventory.delay = previous;
    inventory.text_step = 0;
    return value;
}

static uint32 select_previous_item(void)
{
    uint32 next;
    uint32 cursor;
    uint32 previous;
    uint32 value;
    FUNCTION_MARKER(0x8002E5CC, "SLUS_004.64");
    XASSERT(inventory.selected < 50);
    next = inventory.selected - 1;
    if ((sint32)next >= 0)
    {
        previous = inventory.initial_delay;
        for (cursor = next; (sint32)cursor >= 0; --cursor)
        {
            value = inventory.count[cursor];
            if (value != 0)
                goto found;
        }
    }
    if ((sint32)next <= 49)
    {
        previous = inventory.initial_delay;
        for (cursor = 49; cursor < 50 && (sint32)cursor >= (sint32)next; --cursor)
        {
            value = inventory.count[cursor];
            if (value != 0)
                goto found;
        }
    }
    inventory.selected = 0;
    return 1;
found:
    inventory.selected = cursor;
    inventory.delay = previous;
    inventory.text_step = 0;
    return value;
}

uint32 open_inventory(void)
{
    uint32 result;
    uint32 selected;
    FUNCTION_MARKER(0x8002DE0C, "SLUS_004.64");
    XASSERT(inventory.selected < 50);
    result = inventory.mode;
    if (result != 0)
        return result;
    scene_models[5].coord.coord.t[0] = 0;
    scene_models[5].coord.coord.t[1] = 0;
    scene_models[5].coord.coord.t[2] = 20000;
    scene_models[5].coord.flg = 0;
    update_model_matrix(&scene_models[5]);
    selected = inventory.selected;
    selected = item_models[selected].model;
    update_model_matrix(&actor_models[5].parts[selected]);
    draw_item_options();
    inventory.text_step = 0;
    inventory.ready = 0;
    inventory.mode = 1;
    inventory.delay = inventory.initial_delay;
    if (inventory.count[inventory.selected] == 0)
        return select_next_item();
    return 1;
}

uint32 show_acquired_item(uint32 selected)
{
    uint32 result;
    FUNCTION_MARKER(0x8002E2AC, "SLUS_004.64");
    XASSERT(selected < 50);
    result = inventory.mode;
    if (result != 0)
        return result;
    inventory.response = 0;
    inventory.selected = selected;
    effect_models[8].coord.flg = 0;
    hide_model(&effect_models[8]);
    effect_models[8].coord.coord.t[0] = -5600;
    effect_models[8].coord.coord.t[1] = 4200;
    effect_models[8].coord.coord.t[2] = 14000;
    update_model_matrix(&effect_models[8]);
    scene_models[5].coord.coord.t[0] = 0;
    scene_models[5].coord.coord.t[1] = 0;
    scene_models[5].coord.coord.t[2] = 20000;
    scene_models[5].coord.flg = 0;
    update_model_matrix(&scene_models[5]);
    inventory.choice = 0;
    inventory.mode = 2;
    inventory.text_step = 0;
    inventory.ready = 0;
    inventory.delay = inventory.initial_delay;
    return 2;
}

uint32 open_item_prompt(uint32 text0, uint32 text1, uint32 exit_prompt)
{
    uint32 state;
    uint32 previous;
    FUNCTION_MARKER(0x8002E3A0, "SLUS_004.64");
    state = inventory.mode;
    if (state != 0)
        return state;
    play_sound(3);
    game.exit_prompt = exit_prompt;
    inventory.response = 0;
    inventory.selected = 15;
    effect_models[8].coord.flg = 0;
    hide_model(&effect_models[8]);
    effect_models[8].coord.coord.t[0] = -5600;
    effect_models[8].coord.coord.t[1] = 4200;
    effect_models[8].coord.coord.t[2] = 14000;
    update_model_matrix(&effect_models[8]);
    scene_models[5].coord.coord.t[2] = 20000;
    scene_models[5].coord.flg = 0;
    update_model_matrix(&scene_models[5]);
    previous = inventory.initial_delay;
    inventory.choice = 0;
    inventory.mode = 3;
    inventory.text_step = 0;
    inventory.ready = 0;
    prompt_text0 = text0;
    prompt_text1 = text1;
    inventory.delay = previous;
    return 3;
}

void animate_inventory_model(void)
{
    sint16 *rotation[3] = {&scene_models[5].rotation.vx, &scene_models[5].rotation.vy, &scene_models[5].rotation.vz};
    uint32 axis;
    uint32 increment;
    uint32 value;
    FUNCTION_MARKER(0x8002E67C, "SLUS_004.64");
    if ((sint32)inventory.delay > 0)
    {
        inventory.delay -= 1;
        hide_actor(5);
        return;
    }
    show_actor(5);
    scene_models[5].coord.coord.t[0] = 0;
    scene_models[5].coord.coord.t[1] = 0;
    scene_models[5].coord.coord.t[2] = (uint32)scene_models[5].coord.coord.t[2] - 1000;
    if (scene_models[5].coord.coord.t[2] < 4000)
        scene_models[5].coord.coord.t[2] = 4000;
    for (axis = 0; axis < 3; ++axis)
    {
        if (item_models[inventory.selected].rotation[axis] == 0)
        {
            *rotation[axis] = 0;
        }
    }
    for (axis = 0; axis < 3; ++axis)
    {
        increment = (uint16)item_models[inventory.selected].rotation[axis];
        value = (uint16)*rotation[axis];
        *rotation[axis] = (sint16)(value + increment);
    }
    scene_models[5].coord.flg = 0;
    update_model_matrix(&scene_models[5]);
}

static uint32 handle_inventory_input(void)
{
    uint32 input;
    uint32 count;
    uint32 direction;
    uint32 mask;
    uint32 selected;
    uint32 value;
    uint32 message;
    FUNCTION_MARKER(0x800302EC, "SLUS_004.64");
    input = pad_buttons;
    if (previous_buttons == input)
    {
        count = held_frames;
        if ((sint32)(uint32)10 >= (sint32)count)
        {
            ++count;
            held_frames = count;
            return count;
        }
        count = repeat_frames;
        if ((sint32)(uint32)4 >= (sint32)count)
        {
            ++count;
            repeat_frames = count;
            return count;
        }
        repeat_frames = 0;
    }
    else
    {
        held_frames = 0;
        repeat_frames = 0;
        previous_buttons = input;
    }
    input = pad_buttons;
    direction = 0;
    if (input & 32768)
    {
        play_sound(4);
        select_next_item();
        direction = 32768;
    }
    else if (input & 8192)
    {
        play_sound(4);
        select_previous_item();
        direction = 8192;
    }
    else if (input & 4096)
    {
        play_sound(4);
        select_previous_item();
        direction = 4096;
    }
    else if (input & 16384)
    {
        play_sound(4);
        select_next_item();
        direction = 16384;
    }
    if (direction != 0)
    {
        pad_blocked |= direction;
    }
    if (pad_buttons & 32)
    {
        play_sound(2);
        mask = pad_blocked;
        inventory.mode = 0;
        inventory.text_step = 0;
        pad_blocked = mask | 32;
    }
    if (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0)
    {
        inventory.mode = 0;
        inventory.text_step = 0;
    }
    if ((pad_buttons & 64) == 0)
        return 0;
    if ((sint32)inventory.text_step < 11)
        return 1;
    play_sound(1);
    selected = inventory.selected;
    inventory.mode = 0;
    inventory.text_step = 0;
    inventory.used_item = selected;
    if (selected != 12)
    {
        if (selected != 14 && selected != 23)
        {
            if (scene_events.item == 0)
            {
                value = find_forward_event(script_save.info[INFO_ACTOR], 0);
                scene_events.item = value;
            }
            if (scene_events.second_item == 0)
            {
                value = find_forward_event(script_save.info[INFO_ACTOR], (uint16)0xFFFFFDE4);
                scene_events.second_item = value;
            }
        }
        selected = inventory.used_item;
    }
    if (selected == 12)
    {
        if (battle_active == 0)
        {
            message = script_save.info[INFO_ACTOR] == 2 ? 1020 : 1019;
            reset_messages();
            queue_message(message, 0, 1296000);
            start_messages();
            pad_blocked |= 64;
            disable_player_input();
            wait_for_script_messages();
            enable_player_input();
            pad_blocked |= 64;
        }
        else
        {
            battle.weapon = 1;
            equip_weapon(1);
            reset_messages();
            queue_message(1001, 0, 60);
            start_messages();
        }
        selected = inventory.used_item;
    }
    if (selected == 23)
    {
        reset_messages();
        if (battle_active == 0)
        {
            queue_message((script_save.info[INFO_ACTOR] == 2 ? 1021 : 1016), 0, 1296000);
            start_messages();
            pad_blocked |= 64;
            disable_player_input();
            wait_for_script_messages();
            enable_player_input();
            pad_blocked |= 64;
        }
        else
        {
            value = health_bar.value;
            if (value == player_max_health)
            {
                queue_message(1016, 0, 60);
                start_messages();
            }
            else if ((sint32)value > 0 && value != 0xFFFFFFFF)
            {
                set_health_bar(1, 100, 100);
                health_bar.value = player_max_health;
                consume_item(23);
                play_sound(11);
                queue_message(1017, 0, 60);
                start_messages();
            }
        }
    }
    if (inventory.used_item == 14)
        save_game();
    mask = pad_blocked | 64;
    pad_blocked = mask;
    return mask;
}

static uint32 equipped_item_model(uint32 action)
{
    FUNCTION_MARKER(0x80030B78, "SLUS_004.64");
    XASSERT(action < 50);
    return item_models[action].equipped_model;
}

uint32 equip_item_model(uint32 action)
{
    uint32 result;
    FUNCTION_MARKER(0x80032D40, "SLUS_004.64");
    result = equipped_item_model(action);
    progress.equipped_model = result;
    return result;
}

uint32 draw_pulsing_box(GsNativeOT *ordering_table, uint32 x, uint32 y, uint32 width, uint32 height, uint32 priority)
{
    uint32 box[4];
    uint32 color;
    uint32 direction;
    uint32 value;
    FUNCTION_MARKER(0x8002E95C, "SLUS_004.64");
    color = (uint8)pulse;
    box[0] = 0x40000000;
    box[1] = x & 0xFFFF | (y & 0xFFFF) << 16;
    box[2] = width & 0xFFFF | (height & 0xFFFF) << 16;
    box[3] = color | color << 16;
    hd_box(box, ordering_table, priority);
    direction = pulse_step;
    value = pulse + (direction << 3);
    pulse = value;
    if ((sint32)direction > 0)
    {
        if ((sint32)value < 129)
            return 1;
        pulse_step = 0xFFFFFFFF;
        pulse = 128;
        return 128;
    }
    if ((sint32)value < 0)
    {
        pulse_step = 1;
        pulse = 0;
        return 1;
    }
    return value;
}

static uint32 pulse_choice_line(void)
{
    uint32 direction;
    uint32 value;
    uint32 selected;
    FUNCTION_MARKER(0x8002EA08, "SLUS_004.64");
    direction = pulse_step;
    value = pulse;
    value += direction << 3;
    pulse = value;
    if ((sint32)direction > 0)
    {
        if ((sint32)value >= 129)
        {
            pulse_step = 0xFFFFFFFF;
            pulse = 128;
        }
    }
    else if ((sint32)value < 0)
    {
        pulse_step = 1;
        pulse = 0;
    }
    selected = inventory.choice;
    value = (uint8)pulse + 64;
    item_lines[selected + 2].r = (uint8)value;
    selected = inventory.choice;
    value = pulse + 64;
    item_lines[selected + 2].g = (uint8)((sint32)value >> 1);
    selected = inventory.choice;
    item_lines[selected + 2].b = 32;
    return 32;
}

static void draw_item_mesh(MODEL *model)
{
    MATRIX light, screen;
    model->flags &= 0xFFFFF1FF;
    GsGetLwsNative(&model->coord, &light, &screen);
    GsSetLightMatrix(&light);
    GsGetLsNative(&model->coord, &screen);
    SetRotMatrix(&screen);
    SetTransMatrix(&screen);
    hd_capture(HD_ITEM + (model == &effect_models[8]), 0, model);
    sort_model(model, &inventory_ot[scene_buffer], 5);
}

static void draw_selected_mesh(uint32 selected)
{
    MODEL *model;
    XASSERT(selected < 50 && item_models[selected].model < 35);
    model = &actor_models[5].parts[item_models[selected].model];
    if (model->id != 0xFFFFFFFF && model->mesh.primitives)
        draw_item_mesh(model);
}

void draw_pickup(void)
{
    uint32 index, value;
    FUNCTION_MARKER(0x8002EAE4, "SLUS_004.64");
    spin_item_prompt();
    GsSetRefView2Native(&item_view);
    set_default_lighting();
    update_pickup_text(inventory.selected);
    if ((sint32)inventory.delay <= 0)
    {
        draw_selected_mesh(inventory.selected);
        draw_item_mesh(&effect_models[8]);
    }
    if (!inventory.choice)
    {
        item_lines[2].r = 192;
        item_lines[2].g = 64;
        item_lines[2].b = 0;
        item_lines[3].r = 128;
        item_lines[3].g = 128;
        item_lines[3].b = 128;
        effect_models[8].coord.coord.t[0] = -5600;
        value = 4200;
    }
    else
    {
        item_lines[2].r = 128;
        item_lines[2].g = 128;
        item_lines[2].b = 128;
        item_lines[3].r = 192;
        item_lines[3].g = 64;
        item_lines[3].b = 0;
        effect_models[8].coord.coord.t[0] = -5600;
        value = 5400;
    }
    effect_models[8].coord.coord.t[1] = value;
    effect_models[8].coord.coord.t[2] = 14000;
    pulse_choice_line();
    apply_room_lighting();
    GsSetRefView2Native(&scene_view);
    for (index = 0; index < 4; ++index)
    {
        if (line_visible[index] == 0)
            continue;
        value = (uint16)item_lines[index].x + 20;
        item_lines[index].x = (sint16)value;
        if ((sint32)line_target[index] < (sint16)value)
        {
            value = (uint16)line_target[index];
            item_lines[index].x = (sint16)value;
            if (index >= 3)
            {
                show_model(&effect_models[8]);
                inventory.ready = 1;
            }
        }
        hd_sprite(&item_lines[index], &inventory_ot[scene_buffer], 0);
    }
}

void draw_inventory(void)
{
    uint32 index, value;
    FUNCTION_MARKER(0x8002EE8C, "SLUS_004.64");
    draw_item_description(inventory.selected);
    if ((sint32)inventory.delay <= 0)
    {
        GsSetRefView2Native(&item_view);
        set_default_lighting();
        draw_selected_mesh(inventory.selected);
        apply_room_lighting();
        GsSetRefView2Native(&scene_view);
    }
    for (index = 0; index < 4; ++index)
    {
        if (line_visible[index] == 0)
            continue;
        value = (uint16)item_lines[index].x + 20;
        item_lines[index].x = (sint16)value;
        if ((sint16)value >= -129)
            item_lines[index].x = -130;
        hd_sprite(&item_lines[index], &inventory_ot[scene_buffer], 0);
    }
    for (index = 0; index < 4; ++index)
    {
        sint16 limit = (index & 1) ? 92 : 70;
        GsSPRITE *sprite = &item_options[index];
        sprite->y = (sint16)(sprite->y - 5);
        if (sprite->y < limit)
            sprite->y = limit;
    }
    for (index = 0; index < 4; ++index)
    {
        hd_sprite(&item_options[index], &inventory_ot[scene_buffer], 0);
    }
}

void draw_item_prompt(void)
{
    uint32 index, value;
    FUNCTION_MARKER(0x8002F1C4, "SLUS_004.64");
    spin_item_prompt();
    GsSetRefView2Native(&item_view);
    set_default_lighting();
    update_choice_text(prompt_text0, prompt_text1);
    if ((sint32)inventory.delay <= 0)
    {
        draw_item_mesh(&effect_models[8]);
    }
    if (inventory.choice == 0)
    {
        item_lines[0].r = 192;
        item_lines[0].g = 64;
        item_lines[0].b = 0;
        item_lines[1].r = 128;
        item_lines[1].g = 128;
        item_lines[1].b = 128;
        effect_models[8].coord.coord.t[0] = -5600;
        value = 4200;
    }
    else
    {
        item_lines[0].r = 128;
        item_lines[0].g = 128;
        item_lines[0].b = 128;
        item_lines[1].r = 192;
        item_lines[1].g = 64;
        item_lines[1].b = 0;
        effect_models[8].coord.coord.t[0] = -5600;
        value = 5400;
    }
    effect_models[8].coord.coord.t[1] = value;
    effect_models[8].coord.coord.t[2] = 14000;
    pulse_choice_line();
    apply_room_lighting();
    GsSetRefView2Native(&scene_view);
    for (index = 0; index < 2; ++index)
    {
        if (line_visible[index] == 0)
            continue;
        value = (uint16)item_lines[index].x + 20;
        item_lines[index].x = (sint16)value;
        if ((sint32)line_target[index] < (sint16)value)
        {
            value = (uint16)line_target[index];
            item_lines[index].x = (sint16)value;
            if (index > 0)
            {
                show_model(&effect_models[8]);
                inventory.ready = 1;
            }
        }
        hd_sprite(&item_lines[index], &inventory_ot[scene_buffer], 0);
    }
}

uint32 process_inventory_input(void)
{
    FUNCTION_MARKER(0x8003026C, "SLUS_004.64");
    if (inventory.mode == 2)
        return handle_pickup_input();
    if ((sint32)inventory.mode < 3)
    {
        if (inventory.mode == 1)
            return handle_inventory_input();
        return 1;
    }
    if (inventory.mode == 3)
        return handle_prompt_input();
    return 3;
}

static uint32 handle_pickup_input(void)
{
    uint32 mask;
    FUNCTION_MARKER(0x80030804, "SLUS_004.64");
    if ((pad_buttons & 4096) != 0 && inventory.choice != 0)
    {
        play_sound(4);
        mask = pad_blocked;
        inventory.choice = 0;
        pad_blocked = mask | 4096;
    }
    else
    {
        if ((pad_buttons & 16384) != 0 && inventory.choice == 0)
        {
            play_sound(4);
            mask = pad_blocked;
            inventory.choice = 1;
            pad_blocked = mask | 16384;
        }
    }
    if (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0)
    {
        inventory.mode = 0;
        inventory.text_step = 0;
    }
    if ((pad_buttons & 32) != 0)
    {
        if (inventory.ready == 1)
        {
            inventory.choice = inventory.ready;
            inventory.mode = 0;
            inventory.text_step = 0;
            inventory.ready = 0;
            inventory.response = 0;
            play_sound(2);
            mask = pad_blocked;
            pad_buttons = 0;
            pad_blocked = mask | 32;
        }
    }
    if ((pad_buttons & 64) == 0)
        return 0;
    if (inventory.ready != 1)
        return 1;
    if (inventory.choice == 0)
    {
        inventory.response = inventory.selected;
    }
    else
        inventory.response = 0;
    mask = pad_blocked;
    inventory.ready = 0;
    inventory.mode = 0;
    inventory.text_step = 0;
    pad_buttons = 0;
    mask |= 64;
    pad_blocked = mask;
    return mask;
}

static uint32 handle_prompt_input(void)
{
    uint32 mask;
    uint32 selected;
    uint32 exit_requested;
    uint32 result;
    FUNCTION_MARKER(0x800309E8, "SLUS_004.64");
    if ((pad_buttons & 4096) != 0 && inventory.choice != 0)
    {
        play_sound(4);
        mask = pad_blocked;
        inventory.choice = 0;
        pad_blocked = mask | 4096;
    }
    else
    {
        if ((pad_buttons & 16384) != 0 && inventory.choice == 0)
        {
            play_sound(4);
            mask = pad_blocked;
            inventory.choice = 1;
            pad_blocked = mask | 16384;
        }
    }
    if (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0)
    {
        inventory.mode = 0;
        inventory.text_step = 0;
        game.exit_prompt = 0;
    }
    if ((pad_buttons & 64) == 0)
        return 0;
    if (inventory.ready != 1)
        return 1;
    play_sound(1);
    selected = inventory.choice;
    mask = pad_blocked;
    exit_requested = game.exit_prompt;
    inventory.ready = 0;
    inventory.mode = 0;
    inventory.text_step = 0;
    pad_buttons = 0;
    prompt_selection = selected;
    result = mask | 64;
    pad_blocked = result;
    if (exit_requested != 0 && selected == 0)
    {
        fade_scene_out(2);
        clear_framebuffers();
        result = 100;
        game.exit_code = result;
    }
    game.exit_prompt = 0;
    return result;
}

uint32 show_pickup(uint32 selected)
{
    FUNCTION_MARKER(0x80032D20, "SLUS_004.64");
    return show_acquired_item(selected);
}
