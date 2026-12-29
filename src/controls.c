#include "functions.h"

static void apply_action_movement(uint32 mode, uint32 object);
static void check_debug_shortcuts(void);
static uint32 try_switch_actor(void);
static uint32 try_open_inventory(void);
static void move_partner(uint32 mode, uint32 object);
static void control_player(uint32 mode, uint32 object);

static uint32 idle_timer[8] = {60, 60, 60, 60, 60, 60, 60, 60};

PLAYER_CONTROLS controls = {
    .enabled = 1,
};

static void control_scrolling_scene(uint32 mode, uint32 object)
{
    uint32 action;
    uint32 saved_z;
    uint32 shift;
    uint32 value;
    uint32 other;
    uint32 limit;
    uint32 selected;
    uint32 moved;
    uint32 hit;
    MODEL *actor, *coordinate;
    FUNCTION_MARKER(0x80027408, "SLUS_004.64");
    battle.aiming = 0;
    actor = &scene_models[object];
    action = current_action(object);
    saved_z = actor->coord.coord.t[2];
    moved = 0;
    shift = mode << 4 & 31;
    if (pad_blocked != 0)
    {
        if ((pad_blocked << shift & pad_buttons) != 0)
            return;
        pad_blocked = 0;
    }
    if (((uint32)2048 << shift & pad_buttons) != 0 && ((uint32)32 << shift & pad_buttons) != 0)
        request_title_reset(0);
    if (((uint32)4 << shift & pad_buttons) != 0)
    {
        play_sound(1);
        switch_camera_mode(1);
        pad_blocked |= 4;
    }
    if (game.debug_mode != 0)
        check_debug_shortcuts();
    if (((uint32)1 << shift & pad_buttons) != 0)
    {
        if (((uint32)16384 << shift & pad_buttons) != 0)
        {
            if (progress.camera_mode == 2)
            {
                value = look_pitch;
                if ((sint32)value >= -447)
                    look_pitch = value - 32;
            }
            if (progress.camera_mode == 1)
            {
                value = camera_height;
                value += camera_height_step;
                limit = progress.camera_max_y;
                camera_height = value;
                if ((sint32)limit < (sint32)value)
                    camera_height = limit;
                value = actor->coord.coord.t[1];
                value += camera_base_height;
                other = camera_height;
                scene_view.coordinates[EYE_Y] = value + other;
            }
        }
        if (((uint32)1 << shift & pad_buttons) != 0 && ((uint32)4096 << shift & pad_buttons) != 0)
        {
            if (progress.camera_mode == 2)
            {
                value = look_pitch;
                if ((sint32)value < 384)
                    look_pitch = value + 32;
            }
            if (progress.camera_mode == 1)
            {
                value = camera_height;
                value -= camera_height_step;
                limit = progress.camera_min_y;
                camera_height = value;
                if ((sint32)value < (sint32)limit)
                    camera_height = limit;
                value = actor->coord.coord.t[1];
                value += camera_base_height;
                other = camera_height;
                scene_view.coordinates[EYE_Y] = value + other;
            }
        }
    }
    if (((uint32)32768 << shift & pad_buttons) != 0)
    {
        coordinate = actor;
        coordinate->coord.coord.t[0] = ((uint32)coordinate->coord.coord.t[0]) - 400;
        actor->rotation.vy = (sint16)((uint32)((uint16)actor->rotation.vy) - 20);
        actor->rotation.vz = (sint16)((uint32)((uint16)actor->rotation.vz) - 20);
        coordinate = actor;
        moved = 1;
        coordinate->coord.flg = 0;
    }
    if (((uint32)8192 << shift & pad_buttons) != 0)
    {
        coordinate = actor;
        coordinate->coord.coord.t[0] = ((uint32)coordinate->coord.coord.t[0]) + 400;
        actor->rotation.vy = (sint16)((uint32)((uint16)actor->rotation.vy) + 20);
        actor->rotation.vz = (sint16)((uint32)((uint16)actor->rotation.vz) + 20);
        coordinate = actor;
        moved = 1;
        coordinate->coord.flg = 0;
    }
    if (moved == 0)
    {
        if (actor->rotation.vy >= 2057)
        {
            actor->rotation.vy = (sint16)((uint32)(sint32)actor->rotation.vy - 20);
            coordinate = actor;
            coordinate->coord.flg = 0;
        }
        else
        {
            if (actor->rotation.vy < 2040)
            {
                actor->rotation.vy = (sint16)((uint32)(sint32)actor->rotation.vy + 20);
                coordinate = actor;
                coordinate->coord.flg = 0;
            }
        }
        value = (uint16)actor->rotation.vz;
        actor->rotation.vz = (sint16)(value - (((sint16)value) >> 3));
    }
    value = (uint16)actor->rotation.vx;
    if (value != 0)
        actor->rotation.vx = (sint16)(value - (((sint16)value) >> 3));
    if (((uint32)16384 << shift & pad_buttons) != 0)
    {
        coordinate = actor;
        coordinate->coord.coord.t[2] = ((uint32)coordinate->coord.coord.t[2]) - 400;
    }
    if (((uint32)4096 << shift & pad_buttons) != 0)
    {
        coordinate = actor;
        coordinate->coord.coord.t[2] = ((uint32)coordinate->coord.coord.t[2]) + 400;
    }
    if (((uint32)128 << shift & pad_buttons) != 0 && scrolling.jumping == 0 && scrolling.recovery == 0)
    {
        scrolling.jumping = 1;
        scrolling.launch_speed = 400;
        scrolling.gravity = 30;
        scrolling.velocity = 400;
        scrolling.ground = 0xFFFFFE0C;
        scrolling.recovery = 0;
        play_sound(49);
        world.current_floor = 2;
    }
    coordinate = actor;
    if (position_blocked(coordinate->coord.coord.t[0], coordinate->coord.coord.t[2], object, object + actor_collision_base - 1) == 1)
    {
        coordinate = actor;
        coordinate->coord.coord.t[2] = saved_z;
        coordinate = actor;
        coordinate->coord.flg = 0;
    }
    value = scrolling.recovery;
    if (value != 0)
    {
        --value;
        scrolling.recovery = value;
        if (value == 0)
            play_sound(20);
    }
    if (scrolling.jumping != 0)
    {
        selected = script_save.info[INFO_ACTOR];
        coordinate = &scene_models[selected];
        other = scrolling.velocity;
        coordinate->coord.coord.t[1] -= other;
        other -= scrolling.gravity;
        selected = script_save.info[INFO_ACTOR];
        coordinate = &scene_models[selected];
        limit = scrolling.ground;
        value = coordinate->coord.coord.t[1];
        scrolling.velocity = other;
        if ((sint32)limit < (sint32)value && (sint32)other < 0)
        {
            coordinate = &scene_models[selected];
            scrolling.jumping = 0;
            world.current_floor = 0;
            coordinate->coord.coord.t[1] = limit;
            scrolling.recovery = 30;
        }
    }
    hit = find_forward_event(script_save.info[INFO_ACTOR], 0);
    if (hit == 10 && scrolling.jumping == 0)
    {
        actor->rotation.vx = (sint16)512;
        scrolling.jumping = 1;
        scrolling.launch_speed = 400;
        scrolling.gravity = 50;
        scrolling.velocity = 400;
        scrolling.ground = 0xFFFFFE0C;
        world.current_floor = 2;
        play_sound(57);
        run_room_script(scripts.current, 10);
    }
    if (hit == 11 || hit == 12)
    {
        selected = script_save.info[INFO_ACTOR];
        coordinate = &scene_models[selected];
        coordinate->coord.coord.t[0] = (hit == 11 ? (uint32)coordinate->coord.coord.t[0] - 1000 : (uint32)coordinate->coord.coord.t[0] + 1000);
        actor->rotation.vy = (sint16)2048;
        actor->rotation.vz = (sint16)0;
        play_sound(57);
        run_room_script(scripts.current, hit);
    }
    if (hit == 13)
    {
        scrolling.gravity <<= 2;
        actor->rotation.vx = (sint16)800;
        actor->rotation.vy = (sint16)2048;
        actor->rotation.vz = (sint16)0;
        play_sound(57);
        selected = scripts.current;
        world.current_floor = 2;
        run_room_script(selected, 13);
    }
    if (action != 31)
    {
        start_action(script_save.info[INFO_ACTOR], 31, 1, 0, 0, 0);
        repeat_action(script_save.info[INFO_ACTOR], 31);
        start_action(2, 31, 1, 0, 0, 0);
        repeat_action(2, 31);
    }
    update_model_matrix(actor);
}

static void control_partner(uint32 mode, uint32 object)
{
    uint32 action, blocked, shift, vertical = 0;
    uint32 value, limit;
    MODEL *actor;
    FUNCTION_MARKER(0x80027D88, "SLUS_004.64");
    actor = &scene_models[object];
    action = current_action(object);
    blocked = pad_blocked;
    controls.partner_x = 0;
    controls.partner_y = 0;
    controls.partner_z = 0;
    shift = mode << 4 & 31;
    if (blocked != 0)
    {
        if ((pad_buttons & blocked << shift) != 0)
            pad_buttons &= ~blocked;
        else
            pad_blocked = 0;
    }
    if ((pad_buttons & (uint32)0x800 << shift) != 0 && (pad_buttons & (uint32)0x20 << shift) != 0)
        request_title_reset(0);
    if ((pad_buttons & (uint32)4 << shift) != 0)
    {
        play_sound(1);
        switch_camera_mode(1);
        pad_blocked |= 4;
        return;
    }
    if ((pad_buttons & (uint32)8 << shift) != 0)
    {
        try_switch_actor();
        return;
    }
    if ((pad_buttons & (uint32)0x100 << shift) != 0)
    {
        try_open_inventory();
        pad_blocked |= 0x100;
        return;
    }
    if (game.debug_mode != 0)
        check_debug_shortcuts();
    if ((pad_buttons & (uint32)0x8000 << shift) != 0)
    {
        actor->rotation.vy = (sint16)((uint16)actor->rotation.vy - 60);
    }
    if ((pad_buttons & (uint32)0x2000 << shift) != 0)
    {
        actor->rotation.vy = (sint16)((uint16)actor->rotation.vy + 60);
    }
    if ((pad_buttons & (uint32)1 << shift) != 0)
    {
        if ((pad_buttons & (uint32)0x4000 << shift) != 0)
        {
            if (progress.camera_mode == 2)
            {
                value = look_pitch;
                if ((sint32)value >= -447)
                    look_pitch = value - 32;
            }
            if (progress.camera_mode == 1)
            {
                value = camera_height;
                value += camera_height_step;
                limit = progress.camera_max_y;
                camera_height = value;
                if ((sint32)limit < (sint32)value)
                    camera_height = limit;
                value = actor->coord.coord.t[1] + camera_base_height;
                value += camera_height;
                scene_view.coordinates[EYE_Y] = value;
            }
            vertical = 1;
        }
        if ((pad_buttons & (uint32)1 << shift) != 0 && (pad_buttons & (uint32)0x1000 << shift) != 0)
        {
            if (progress.camera_mode == 2)
            {
                value = look_pitch;
                if ((sint32)value < 384)
                    look_pitch = value + 32;
            }
            if (progress.camera_mode == 1)
            {
                value = camera_height;
                value -= camera_height_step;
                limit = progress.camera_min_y;
                camera_height = value;
                if ((sint32)value < (sint32)limit)
                    camera_height = limit;
                value = actor->coord.coord.t[1] + camera_base_height;
                value += camera_height;
                scene_view.coordinates[EYE_Y] = value;
            }
            vertical = 1;
        }
    }
    if (vertical == 0)
    {
        if ((pad_buttons & (uint32)0x1000 << shift) != 0)
            controls.partner_z = 150;
        if ((pad_buttons & (uint32)0x4000 << shift) != 0)
            controls.partner_z = -150;
        if ((pad_buttons & (uint32)0x20 << shift) != 0 && (pad_buttons & (uint32)0x1000 << shift) != 0)
            controls.partner_z = 220;
    }
    if ((pad_buttons & (uint32)0x10 << shift) != 0 && action == 26)
    {
        start_action(object, 40, 1, 0, 0, 0);
        set_next_action(object, 26, 1, 0, 0, 0);
        repeat_action(object, 26);
    }
    if ((pad_buttons & (uint32)0x80 << shift) != 0 && action == 26)
    {
        start_action(object, 41, 1, 0, 0, 0);
        set_next_action(object, 26, 1, 0, 0, 0);
        repeat_action(object, 26);
    }
    if ((pad_buttons & (uint32)0x40 << shift) != 0)
    {
        if (scene_events.push == 0)
        {
            value = find_forward_event(object, 0);
            scene_events.push = value;
        }
        if (scene_events.second_push == 0)
        {
            value = find_forward_event(object, 0xFF4C);
            scene_events.second_push = value;
        }
    }
}

void set_scrolling_scene(uint32 enabled)
{
    uint32 value, index;
    MODEL *object, *target;
    FUNCTION_MARKER(0x80026B24, "SLUS_004.64");
    if (enabled != 0)
    {
        script_save.info[INFO_PARTNER] = 2;
        value = floor_audio;
        script_save.info[INFO_ACTOR] = 1;
        progress.sound_bank = value;
        select_floor_audio(2);
        change_animation_bank(59);
        scrolling.previous_save = save_enabled;
        object = &scene_models[script_save.info[INFO_ACTOR]];
        object->coord.coord.t[0] = 0;
        object = &scene_models[script_save.info[INFO_ACTOR]];
        object->coord.coord.t[1] = -500;
        object = &scene_models[script_save.info[INFO_ACTOR]];
        save_enabled = 0;
        object->coord.coord.t[2] = -27800;
        show_actor(2);
        actor_mode[2] = 0;
        index = script_save.info[INFO_ACTOR];
        target = &scene_models[2];
        object = &scene_models[index];
        target->coord.super = &object->coord;
        scene_models[2].coord.coord.t[0] = 0;
        scene_models[2].coord.coord.t[1] = 0;
        scene_models[2].coord.coord.t[2] = 800;
        scene_models[2].rotation.vx = (sint16)0;
        scene_models[2].rotation.vy = (sint16)0;
        scene_models[2].rotation.vz = (sint16)0;
        update_model_matrix(&scene_models[2]);
        scene_models[19].coord.super = NULL;
        index = script_save.info[INFO_ACTOR];
        target = &scene_models[20];
        object = &scene_models[index];
        target->coord.super = &object->coord;
        scene_models[20].coord.coord.t[0] = 0;
        scene_models[20].coord.coord.t[1] = -250;
        scene_models[20].coord.coord.t[2] = 0;
        scene_models[20].rotation.vx = (sint16)0;
        scene_models[20].rotation.vy = (sint16)0;
        scene_models[20].rotation.vz = (sint16)0;
        update_model_matrix(&scene_models[20]);
        scrolling.limit = 50;
        scrolling.offset = 0;
        scrolling.direction = 1;
        scrolling.step = 5;
        scrolling.jumping = 0;
        start_scrolling_effects();
        update_model_matrix(&scene_models[script_save.info[INFO_ACTOR]]);
        start_action(script_save.info[INFO_ACTOR], 31, 1, 0, 0, 0);
        repeat_action(script_save.info[INFO_ACTOR], 31);
        start_action(2, 31, 1, 0, 0, 0);
        repeat_action(2, 31);
        scrolling.enabled = 1;
        controls.mode = 1;
    }
    else
    {
        stop_all_sounds();
        value = scrolling.previous_save;
        index = progress.sound_bank;
        controls.mode = 0;
        save_enabled = value;
        model_effects[0].active = 0xFFFFFFFF;
        select_floor_audio(index);
        change_animation_bank(52);
        clear_model_effects();
        scrolling.enabled = 0;
    }
}

void process_player_input(void)
{
    sint32 object;
    uint32 hit;
    FUNCTION_MARKER(0x80014AA8, "SLUS_004.64");
    if (inventory.mode)
        process_inventory_input();
    else
    {
        if (!controls.enabled)
        {
            skip_dialogue();
            return;
        }
        object = script_save.info[INFO_ACTOR];
        if (object == 1)
        {
            if ((sint32)controls.mode == 1)
                control_scrolling_scene(0, script_save.info[INFO_ACTOR]);
            else if ((sint32)controls.mode == 0 || (sint32)controls.mode == 2)
                control_player(0, script_save.info[INFO_ACTOR]);
        }
        else if (object == 2)
            control_player(0, script_save.info[INFO_ACTOR]);
        else if (object == 3)
            control_partner(0, script_save.info[INFO_ACTOR]);
        else if (object < 3)
            goto update_collision;
    }
    object = script_save.info[INFO_ACTOR];
update_collision:
    if (object > 0)
    {
        if (object == 3)
            move_partner(0, 3);
        else
            apply_action_movement(0, script_save.info[INFO_ACTOR]);
    }
    hit = find_forward_event(script_save.info[INFO_ACTOR], 0);
    scene_events.contact = hit;
}

uint32 step_player_motion(void)
{
    sint32 object;
    uint32 result;
    FUNCTION_MARKER(0x80014C0C, "SLUS_004.64");
    object = script_save.info[INFO_ACTOR];
    if (object > 0)
    {
        if (object == 3)
            move_partner(0, 3);
        else
            apply_action_movement(0, script_save.info[INFO_ACTOR]);
    }
    result = find_forward_event(script_save.info[INFO_ACTOR], 0);
    scene_events.contact = result;
    return result;
}

static void apply_action_movement(uint32 mode, uint32 object)
{
    uint32 action;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 collision;
    uint32 shift;
    uint32 count;
    FUNCTION_MARKER(0x800254B8, "SLUS_004.64");
    action = current_action(object);
    x = action_step_x(object);
    y = action_step_y(object);
    z = action_step_z(object);
    if (controls.use_step == 0 && (action == 37 || action - 2 < 2 || action == 1 || action - 8 < 2 || action - 6 < 2 || action == 21 || action == 34))
        z = 0;
    if (x == 0 && y == 0 && z == 0)
        return;
    if (battle_active != 0)
        sync_actor_collision(4, 1);
    collision = controls.steering;
    collision = move_actor(object, collision, x, y, z, action);
    if (collision == 0)
    {
        if (battle_active == 0)
        {
            shift = mode << 4 & 31;
            if (((uint32)32 << shift & pad_buttons) != 0 && ((uint32)4096 << shift & pad_buttons) != 0 && action - 16 >= 2 && action != 18 && action - 8 >= 2 && action != 32 && action != 34 && action != 1 && progress.special_action_enabled != 0)
            {
                start_action(object, 16, 1, 0, 0, 0xFFFFFFEC);
                set_next_action(object, 17, 1, 0, 0, 60);
                append_action(object, 18, 1, 0, 0, 60);
                rewind_actions(object, 1, 18);
            }
        }
    }
    else
    {
        count = controls.blocked_steps + 1;
        controls.blocked_steps = count;
        if ((sint32)count < 13)
            return;
        if (action == 17)
            queue_animation_pair(object, 19, 0);
        else if (action == 18)
            queue_animation_pair(object, 20, 0);
    }
    controls.blocked_steps = 0;
}

static void queue_turn(uint32 object, uint32 action)
{
    FUNCTION_MARKER(0x80025758, "SLUS_004.64");
    switch (action)
    {
        case 0:
            start_action(object, 1, 1, 0, 0, 0);
            set_next_action(object, 2, 1, 0, 0, 0);
            append_action(object, 4, 1, 0, 0, 0);
            rewind_actions(object, 2, 4);
            break;
        case 17:
            queue_animation_pair(object, 19, 0);
            break;
        case 18:
            queue_animation_pair(object, 20, 0);
            break;
        case 32:
            if (battle_active == 0)
            {
                start_action(object, 34, 1, 0, 0, 0);
                repeat_action(object, 34);
            }
            break;
        case 36:
            if (battle_active == 0)
            {
                start_action(object, 37, 1, 0, 0, 0);
                set_next_action(object, 3, 1, 0, 0, 0);
                append_action(object, 5, 1, 0, 0, 0);
                append_action(object, 35, 1, 0, 0, 0);
                rewind_actions(object, 3, 35);
            }
            break;
        case 37:
            if (battle_active != 0 && battle.aiming == 0)
                start_animation_pair(object, 39, 0);
            break;
        default:
            break;
    }
}

static void queue_walk(uint32 object, uint32 action)
{
    FUNCTION_MARKER(0x80025DC8, "SLUS_004.64");
    switch (action)
    {
        case 0:
            start_action(object, 1, 1, 0, 0, 90);
            set_next_action(object, 2, 1, 0, 0, 90);
            goto append_three;
        case 1:
            if (action_step_z(object) != 0)
                return;
            set_next_action(object, 2, 1, 0, 0, 90);
            goto append_three;
        case 4:
        case 5:
            set_next_action(object, 1, 1, 0, 0, 90);
            goto append_two_three;
        case 8:
            set_next_action(object, 10, 1, 0, 0, 90);
            goto append_two_three;
        case 9:
            set_next_action(object, 11, 1, 0, 0, 90);
            append_action(object, 3, 1, 0, 0, 90);
            goto append_two;
        case 17:
        case 18:
            set_next_action(object, action == 17 ? 19 : 20, 1, 0, 0, 0);
            append_action(object, 0, 1, 0, 0, 0);
            repeat_action(object, 0);
            return;
        case 21:
            set_next_action(object, 0, 1, 0, 0, 0);
            append_action(object, 1, 1, 0, 0, 90);
            goto append_two_three;
        case 32:
        case 34:
            if (battle_active == 0)
            {
                start_action(object, 34, 1, 0, 0, 40);
                repeat_action(object, 34);
            }
            return;
        case 36:
            if (battle_active != 0)
                return;
            start_action(object, 37, 1, 0, 0, 45);
            set_next_action(object, 3, 1, 0, 0, 90);
            goto append_two;
        case 37:
            if (battle_active != 0 && battle.aiming == 0)
                start_animation_pair(object, 39, 0);
            return;
        default:
            return;
    }
append_two_three:
    append_action(object, 2, 1, 0, 0, 90);
append_three:
    append_action(object, 3, 1, 0, 0, 90);
    rewind_actions(object, 1, 3);
    return;
append_two:
    append_action(object, 2, 1, 0, 0, 90);
    rewind_actions(object, 1, 2);
}

static void queue_run(uint32 object, uint32 action)
{
    FUNCTION_MARKER(0x80026110, "SLUS_004.64");
    switch (action)
    {
        case 0:
            start_action(object, 27, 1, 0, 0, 90);
            set_next_action(object, 8, 1, 0, 0, 230);
            goto append_nine;
        case 1:
        case 3:
            set_next_action(object, 7, 1, 0, 0, 160);
            append_action(object, 9, 1, 0, 0, 230);
            append_action(object, 8, 1, 0, 0, 230);
            rewind_actions(object, 1, 8);
            return;
        case 2:
            set_next_action(object, 6, 1, 0, 0, 160);
            goto append_eight_nine;
        case 21:
            set_next_action(object, 27, 1, 0, 0, 90);
            goto append_eight_nine;
        case 32:
        case 34:
            if (battle_active == 0)
            {
                start_action(object, 34, 1, 0, 0, 40);
                repeat_action(object, 34);
            }
            return;
        case 36:
            if (battle_active != 0)
                return;
            start_action(object, 38, 1, 0, 0, 0);
            set_next_action(object, 27, 1, 0, 0, 160);
            goto append_eight_nine;
        case 37:
            if (battle_active != 0 && battle.aiming == 0)
                start_animation_pair(object, 39, 0);
            return;
        default:
            return;
    }
append_eight_nine:
    append_action(object, 8, 1, 0, 0, 230);
append_nine:
    append_action(object, 9, 1, 0, 0, 230);
    rewind_actions(object, 1, 9);
}

static void queue_alternate_run(uint32 object, uint32 action, uint32 blocked)
{
    FUNCTION_MARKER(0x8002635C, "SLUS_004.64");
    switch (action)
    {
        case 0:
        case 36:
        case 43:
        case 44:
            if (action == 44 && blocked != 0)
                return;
            start_action(object, 44, 1, 0, 0, 90);
            repeat_action(object, 44);
            break;
        case 49:
        case 50:
            if (action == 50 && blocked != 0)
                return;
            start_action(object, 50, 1, 0, 0, 90);
            repeat_action(object, 50);
            break;
        case 32:
        case 34:
            if (battle_active == 0)
            {
                start_action(object, 34, 1, 0, 0, 40);
                repeat_action(object, 34);
            }
            break;
        default:
            break;
    }
}

static void stop_alternate_walk(uint32 object, uint32 action, uint32 enabled)
{
    FUNCTION_MARKER(0x8002645C, "SLUS_004.64");
    switch (action)
    {
        case 0:
        case 2:
        case 3:
        case 36:
            loop_animation(object, 44);
            break;
        case 44:
            if (enabled != 0)
                loop_animation(object, 44);
            break;
        case 50:
            if (enabled != 0)
                loop_animation(object, 50);
            break;
        case 34:
            if (battle_active == 0)
                loop_animation(object, 32);
            break;
        default:
            break;
    }
}

static void queue_alternate_walk(uint32 object, uint32 action, uint32 blocked)
{
    FUNCTION_MARKER(0x800264EC, "SLUS_004.64");
    switch (action)
    {
        case 0:
        case 36:
        case 43:
        case 44:
            if (action == 44 && blocked != 0)
                return;
            start_action(object, 44, 1, 0, 0, 90);
            repeat_action(object, 44);
            break;
        case 49:
        case 50:
            if (action == 50 && blocked != 0)
                return;
            start_action(object, 50, 1, 0, 0, 90);
            repeat_action(object, 50);
            break;
        case 32:
        case 34:
            if (battle_active == 0)
            {
                start_action(object, 34, 1, 0, 0, 40);
                repeat_action(object, 34);
            }
            break;
        default:
            break;
    }
}

static void check_debug_shortcuts(void)
{
    uint32 selection;
    uint32 value;
    FUNCTION_MARKER(0x800252EC, "SLUS_004.64");
    if ((pad_buttons & 2) != 0 && (pad_buttons & 32) != 0)
    {
        run_debug_menu(&selection, &value);
        return;
    }
    if ((pad_buttons & 2) != 0 && (pad_buttons & 128) != 0)
    {
        pad_blocked |= 128;
        cycle_debug_page();
    }
}

static uint32 try_switch_actor(void)
{
    uint32 result;
    FUNCTION_MARKER(0x80025374, "SLUS_004.64");
    result = controls.switch_locked;
    if (result != 0)
        return result;
    result = battle_active;
    if (result != 0)
        return result;
    result = action_events[script_save.info[INFO_ACTOR]].action;
    if (result != 0)
        return result;
    result = controls.enabled;
    if (result != 0)
    {
        switch_party_actor();
        result = pad_blocked | 8;
        pad_blocked = result;
    }
    return result;
}

static uint32 try_open_inventory(void)
{
    uint32 result;
    FUNCTION_MARKER(0x8002540C, "SLUS_004.64");
    result = action_events[script_save.info[INFO_ACTOR]].action;
    if (result != 0)
        return result;
    result = controls.enabled;
    if (result == 0)
        return result;
    if (find_available_item() > 0)
    {
        play_sound(3);
        reset_messages();
        dismiss_message();
        return open_inventory();
    }
    reset_messages();
    queue_message(1018, 0, 60);
    return start_messages();
}

static void move_partner(uint32 mode, uint32 object)
{
    uint32 action;
    FUNCTION_MARKER(0x8002839C, "SLUS_004.64");
    action = current_action(object);
    move_actor(object, 1, controls.partner_x, controls.partner_y, controls.partner_z, action);
    controls.partner_x = 0;
    controls.partner_y = 0;
    controls.partner_z = 0;
}

uint32 set_alternate_movement(uint32 enabled)
{
    uint32 previous;
    FUNCTION_MARKER(0x80026A6C, "SLUS_004.64");
    if (enabled != 0)
    {
        progress.sound_bank = floor_audio;
        controls.alternate_movement = 1;
        controls.switch_locked = 1;
        load_guest_animations(58);
        start_action(script_save.info[INFO_ACTOR], 43, 1, 0, 0, 0);
        repeat_action(script_save.info[INFO_ACTOR], 43);
        previous = save_enabled;
        save_enabled = 0;
        controls.switch_locked = 0;
        controls.previous_save = previous;
    }
    else
    {
        previous = controls.previous_save;
        controls.alternate_movement = 0;
        save_enabled = previous;
    }
    pad_buttons = 0;
    return previous;
}

static void control_player(uint32 mode, uint32 object)
{
    MODEL *transform;
    uint32 action, shift, value, limit;
    uint32 facing, blocked, next, queue_action, queue_value;
    FUNCTION_MARKER(0x800242D4, "SLUS_004.64");
    controls.steering = 0;
    controls.special = 0;
    controls.turning = 0;
    controls.looking = 0;
    controls.use_step = 0;
    controls.action_queued = 0;
    battle.aiming = 0;
    transform = &scene_models[object];
    action = current_action(object);
    facing = 0;
    shift = mode << 4 & 31;
    if (pad_blocked != 0)
    {
        if ((pad_blocked << shift & pad_buttons) != 0)
            pad_buttons = ~pad_blocked & pad_buttons;
        else
            pad_blocked = 0;
    }
    if (((uint32)0x800 << shift & pad_buttons) != 0 && ((uint32)0x20 << shift & pad_buttons) != 0)
        request_title_reset(0);
    if (((uint32)4 << shift & pad_buttons) != 0)
    {
        play_sound(1);
        switch_camera_mode(1);
        pad_blocked |= 4;
        return;
    }
    if (battle_active == 0 && ((uint32)8 << shift & pad_buttons) != 0)
    {
        try_switch_actor();
        return;
    }
    if (((uint32)0x100 << shift & pad_buttons) != 0)
    {
        try_open_inventory();
        pad_blocked |= 0x100;
        return;
    }
    if (game.debug_mode != 0)
        check_debug_shortcuts();
    if (battle.player_enabled == 0)
        goto final_guard;
    if (((uint32)8 << shift & pad_buttons) != 0 && battle_active != 0)
    {
        battle.aiming = 1;
        ready_weapon();
    }
    if (((uint32)0x40 << shift & pad_buttons) != 0)
    {
        if (battle_active != 0)
            attack_or_reload();
        else
        {
            if (scene_events.push == 0)
            {
                value = find_forward_event(object, 0);
                scene_events.push = value;
            }
            if (scene_events.second_push == 0)
            {
                value = find_forward_event(object, 0xFDE4);
                scene_events.second_push = value;
            }
        }
    }
    if (((uint32)2 << shift & pad_buttons) != 0 && battle_active != 0)
    {
        cycle_weapon();
        pad_blocked |= 2;
    }
    if (controls.alternate_movement != 0)
    {
        value = script_save.info[INFO_ACTOR];
        scene_models[value].rotation.vy &= 0xFFF;
        facing = ((uint32)scene_models[script_save.info[INFO_ACTOR]].rotation.vy) - 0x401 < 0x7FF;
        if (facing != 0)
        {
            if (action - 0x31 < 2)
                start_animation_pair(object, 0x2A, 0x2C);
            else if (action - 0x2B < 2)
                loop_animation(object, 0x2C);
        }
        else
        {
            if (action - 0x2B < 2)
                start_animation_pair(object, 0x30, 0x32);
            else if (action - 0x31 < 2)
                loop_animation(object, 0x32);
        }
        action = current_action(object);
    }
    action_step_z(object);
    if (((uint32)0x10 << shift & pad_buttons) != 0 && progress.special_action_enabled != 0 && battle_active == 0)
    {
        idle_timer[object] = 60;
        switch (action)
        {
            case 0:
            case 2:
            case 3:
            case 0x24:
                start_animation_pair(object, 0x1F, 0x20);
                goto accept_action;
            case 0x20:
            case 0x22:
                if (controls.alternate_movement == 0)
                    start_animation_pair(object, 0x21, 0);
                else if (facing != 0)
                    start_animation_pair(object, 0x2F, 0x2B);
                else
                    start_animation_pair(object, 0x35, 0x31);
                goto accept_action;
            case 0x2B:
            case 0x2C:
                next = 0x2E;
                goto action_combo;
            case 0x31:
            case 0x32:
                next = 0x34;
                goto action_combo;
            default:
                controls.special = 1;
                break;
        }
    }
    goto camera;
action_combo:
    start_action(object, next, 1, 0, 0, 0);
    set_next_action(object, 0x20, 1, 0, 0, 0);
    repeat_action(object, 0x20);
accept_action:;
    pad_blocked |= 0x10;
    return;
camera:;
    if (((uint32)1 << shift & pad_buttons) != 0)
    {
        if (((uint32)0x4000 << shift & pad_buttons) != 0)
        {
            if (progress.camera_mode == 2)
            {
                value = look_pitch;
                if ((sint32)value > -448)
                    look_pitch = value - 32;
            }
            if (progress.camera_mode == 1)
            {
                value = camera_height;
                value += camera_height_step;
                limit = progress.camera_max_y;
                camera_height = value;
                if ((sint32)limit < (sint32)value)
                    camera_height = limit;
                value = camera_base_height;
                value += transform->coord.coord.t[1];
                value += camera_height;
                scene_view.coordinates[EYE_Y] = value;
            }
            controls.looking = 1;
        }
        if (((uint32)1 << shift & pad_buttons) != 0 && ((uint32)0x1000 << shift & pad_buttons) != 0)
        {
            if (progress.camera_mode == 2)
            {
                value = look_pitch;
                if ((sint32)value < 384)
                    look_pitch = value + 32;
            }
            if (progress.camera_mode == 1)
            {
                value = camera_height;
                value -= camera_height_step;
                limit = progress.camera_min_y;
                camera_height = value;
                if ((sint32)value < (sint32)limit)
                    camera_height = limit;
                value = camera_base_height;
                value += transform->coord.coord.t[1];
                value += camera_height;
                scene_view.coordinates[EYE_Y] = value;
            }
            controls.looking = 1;
        }
    }
    if (((uint32)0x8000 << shift & pad_buttons) != 0)
    {
        queue_turn(object, action);
        transform->rotation.vy = (sint16)((uint32)((uint16)transform->rotation.vy) - 60);
        transform->coord.flg = 0;
        update_model_matrix(transform);
        controls.turning = 1;
    }
    if (((uint32)0x2000 << shift & pad_buttons) != 0)
    {
        queue_turn(object, action);
        transform->rotation.vy = (sint16)((uint32)((uint16)transform->rotation.vy) + 60);
        transform->coord.flg = 0;
        update_model_matrix(transform);
        controls.turning = 1;
    }
    blocked = action_step_z(object);
    if (controls.looking == 0 && battle.aiming == 0)
    {
        if (((uint32)0x20 << shift & pad_buttons) != 0)
        {
            if (((uint32)0x1000 << shift & pad_buttons) != 0)
            {
                if (controls.alternate_movement == 0)
                    queue_run(object, action);
                else
                    queue_alternate_run(object, action, blocked);
                controls.steering = 1;
                controls.use_step = 1;
            }
        }
        else if (((uint32)0x1000 << shift & pad_buttons) != 0)
        {
            if (controls.alternate_movement == 0)
            {
                if (battle_active == 0)
                    queue_walk(object, action);
                else
                    queue_run(object, action);
            }
            else
                queue_alternate_walk(object, action, blocked);
            controls.use_step = 1;
            controls.steering = 1;
        }
    }
    if (((uint32)0x80 << shift & pad_buttons) != 0)
    {
        if (((uint32)0x1000 << shift & pad_buttons) != 0)
            queue_forward_action(object, action);
        else
        {
            if (((uint32)0x80 << shift & pad_buttons) != 0 && ((uint32)0x1000 << shift & pad_buttons) == 0)
                queue_action_sequence_12(object, action, blocked, transform);
        }
    }
    if (controls.looking == 0 && ((uint32)0x4000 << shift & pad_buttons) != 0)
    {
        if (action == 0 || action - 4 < 2)
        {
            start_action(object, 0x15, 1, 0, 0, 0xFFFFFFA6);
            repeat_action(object, 0x15);
            controls.steering = 1;
        }
        if (action - 2 < 2)
        {
            start_action(object, 0x15, 1, 0, 0, 0xFFFFFFA6);
            repeat_action(object, 0x15);
            controls.steering = 1;
        }
        if (battle_active == 0)
        {
            if (action == 0x24)
            {
                start_action(object, 0x15, 1, 0, 0, 0xFFFFFFA6);
                repeat_action(object, 0x15);
                controls.steering = 1;
            }
            if (action == 0x20)
            {
                start_action(object, 0x22, 1, 0, 0, 0xFFFFFFD8);
                repeat_action(object, 0x22);
                controls.steering = 1;
            }
            if (action == 0x22)
            {
                start_action(object, 0x22, 1, 0, 0, 0xFFFFFFD8);
                repeat_action(object, 0x22);
                controls.steering = 1;
            }
        }
        else if (action == 0x25 && battle.aiming == 0)
            start_animation_pair(object, 0x27, 0);
        controls.use_step = 1;
    }
    if (controls.action_queued != 0 || controls.steering != 0 || controls.looking != 0 || controls.turning != 0 || battle.aiming != 0)
        goto final_guard;
    if (controls.alternate_movement != 0)
    {
        stop_alternate_walk(object, action, blocked);
        goto final_guard;
    }
    switch (action)
    {
        case 1:
            set_next_action(object, 2, 1, 0, 0, 90);
            queue_action = 4;
            queue_value = 0;
            goto queue_idle;
        case 2:
            queue_animation_pair(object, 4, 0);
            break;
        case 3:
            queue_animation_pair(object, 5, 0);
            break;
        case 6:
            set_next_action(object, 10, 1, 0, 0, 90);
            queue_action = 4;
            queue_value = 22;
            goto queue_idle;
        case 7:
            set_next_action(object, 11, 1, 0, 0, 90);
            queue_action = 5;
            queue_value = 22;
            goto queue_idle;
        case 8:
            set_next_action(object, 10, 1, 0, 0, 90);
            queue_action = 5;
            queue_value = 45;
            goto queue_idle;
        case 9:
            set_next_action(object, 11, 1, 0, 0, 90);
            queue_action = 4;
            queue_value = 45;
            goto queue_idle;
        case 17:
            queue_animation_pair(object, 19, 0);
            break;
        case 18:
            queue_animation_pair(object, 20, 0);
            break;
        case 21:
            loop_next_animation(object, 0);
            break;
        case 34:
            if (battle_active != 0)
                return;
            loop_animation(object, 32);
            break;
        case 37:
            if (battle_active == 0)
                goto idle_timer;
            start_animation_pair(object, 39, 0);
            break;
        default:
            break;
    }
    goto final_guard;
queue_idle:
    append_action(object, queue_action, 1, 0, 0, queue_value);
    append_action(object, 0, 1, 0, 0, 0);
    repeat_action(object, 0);
final_guard:
    if (battle_active != 0)
        return;
idle_timer:
    if (controls.looking == 0 && controls.steering == 0 && controls.special == 0 && controls.turning == 0 && progress.camera_mode != 2)
    {
        value = idle_timer[object] - 1;
        idle_timer[object] = value;
        if ((sint32)value > 0)
            return;
        if (action == 0x24)
        {
            start_animation_pair(object, 0x27, 0x24);
            idle_timer[object] = 180;
            return;
        }
        if (action != 0)
            return;
        queue_animation_pair(object, 0x23, 0x24);
    }
    idle_timer[object] = 60;
}

void disable_player_input(void)
{
    FUNCTION_MARKER(0x8001FBCC, "SLUS_004.64");
    controls.enabled = 0;
}

uint32 enable_player_input(void)
{
    FUNCTION_MARKER(0x8001FBD8, "SLUS_004.64");
    controls.enabled = 1;
    return 1;
}
