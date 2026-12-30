#include "functions.h"

static uint32 damage_player(uint32 damage, uint32 action);
static void start_enemy_side_attack(uint32 object, uint32 direction);
static void start_enemy_side_step(uint32 object, uint32 direction);
static uint32 start_enemy_strike(uint32 object);
static uint32 start_enemy_combo(uint32 object);
static void advance_enemy(uint32 object);
static void return_enemy_to_idle(uint32 object);
static uint32 react_to_player_hit(uint32 mode);
static uint32 damage_enemy(uint32 damage);

static uint32 interrupted_track;
static const uint32 last_weapon = 1;
const uint32 player_max_health = 100;
uint32 battle_active;
BATTLE_STATE battle = {
    .enemy_health = 100,
    .max_health = 100,
    .player_enabled = 1,
    .launch_speed = 1200,
    .acceleration = (uint32)-100,
    .leap_duration = 26,
    .cooldown = 30,
    .cooldown_period = 30,
    .invulnerable = 1,
};

static const uint32 battle_sounds[3][16] = {
    {64, 65, 66, 67, 57, 58, 59, 62, 63, 31, 56, 0, 0, 0, 0, 0},
    {74, 75, 76, 77, 78, 79, 80, 81, 82, 56, 62, 0, 0, 0, 0, 0},
    {44, 45, 46, 47, 40, 41, 60, 42, 43, 51, 52, 0, 0, 0, 0, 0},
};

static uint32 react_to_enemy_hit(uint32 action, uint32 mode)
{
    uint32 base;
    uint32 actor;
    uint32 sound;
    MODEL *source, *coordinate, *rotation;
    FUNCTION_MARKER(0x8002C2A8, "SLUS_004.64");
    if (action == 40)
        return 40;
    if (action - 34 < 2)
        return 1;
    base = battle_action_base;
    if ((sint32)action >= (sint32)base && (sint32)action <= (sint32)(base + 3))
        return 0;
    actor = script_save.info[INFO_ACTOR];
    if (mode == 0)
        start_action(actor, 34, 1, 0, 0, (uint32)-45);
    else if (mode == 1)
    {
        source = &scene_models[4];
        coordinate = &scene_models[actor];
        rotation = coordinate;
        rotation->rotation.vy = (sint16)((uint32)((uint16)source->rotation.vy) + 2048);
        start_action(actor, base, 1, 0, 0, (uint32)-720);
        set_next_action(actor, battle_action_base + 1, 1, 0, 0, 0);
        append_action(actor, battle_action_base + 2, 1, 0, 0, 0);
        append_action(actor, battle_action_base + 3, 1, 0, 0, 0);
    }
    else
        return 1;
    append_action(actor, 0, 1, 0, 0, 0);
    repeat_action(actor, 0);
    sound = battle_sounds[battle.sound_set][6];
    battle.player_enabled = 0;
    return play_sound(sound);
}

static uint32 probe_melee_range(uint32 object, uint32 distance, uint32 *owner, uint32 *hit_index)
{
    uint32 radius;
    uint32 event;
    uint32 found_owner;
    uint32 found_index;
    VECTOR offset;
    MODEL *actor;
    FUNCTION_MARKER(0x8002C74C, "SLUS_004.64");
    *owner = 0;
    radius = progress.half_scale == 0 ? 650 : 325;
    actor = &scene_models[object];
    /* Packed high halfwords are unused SVECTOR padding */
    rotate_offset(0, distance & 0xFFFF, ((uint16)actor->rotation.vx) | (uint32)((uint16)actor->rotation.vy) << 16, ((uint16)actor->rotation.vz), &offset);
    if (probe_actor_collision((sint32)(((uint32)actor->coord.coord.t[0]) + (uint32)offset.vx), (sint32)(((uint32)actor->coord.coord.t[2]) + (uint32)offset.vz), (sint32)radius, &event, &found_owner, &found_index, object + actor_collision_base - 1, script_save.info[INFO_ACTOR]) != 1)
        return 0;
    *owner = found_owner;
    *hit_index = found_index;
    return 1;
}

static void update_player_attack(void)
{
    uint32 action, frame, kind = 0, owner, hit_index, value, object;
    uint32 offset_x, offset_z, x, z;
    VECTOR offset;
    MODEL *coordinate;
    FUNCTION_MARKER(0x8002B42C, "SLUS_004.64");
    get_actor_animation(script_save.info[INFO_ACTOR], &action, &frame);
    if (action == 40)
        health_bar.value = 0xFFFFFFFF;
    if (action == battle_action_base + 1 && health_bar.value == 0)
    {
        start_action(script_save.info[INFO_ACTOR], action, 1, 0, 0, 0);
        repeat_action(script_save.info[INFO_ACTOR], battle_action_base + 1);
        health_bar.value = 0xFFFFFFFF;
    }
    if (action == 40 || action == 35)
        return;
    sync_actor_collisions(1);
    if (action == 34 && frame == 14)
        damage_player(10, 34);
    if (action == battle_action_base && frame == 20)
        damage_player(15, action);
    if (action == 35 && frame == 10)
        play_sound(battle_sounds[battle.sound_set][8]);
    if (action == 0)
        battle.player_enabled = 1;
    if (battle.leaping == 0 && battle.defeat_phase == 0)
    {
        if (action == 31 && frame == 8 || action == 32 && frame == 6 || action == 33 && frame == 8)
        {
            if (probe_melee_range(script_save.info[INFO_ACTOR], action == 33 ? (uint32)-1500 : (uint32)-1000, &owner, &hit_index) == 1)
            {
                value = battle.combo + 1;
                battle.combo = value;
                if ((sint32)value >= 3)
                    battle.combo = 0;
                if (hit_index == actor_collision_base + 3)
                    kind = action - 30;
            }
        }
        if (action == 38 && frame == 4)
        {
            start_actor_burst();
            update_actor_burst();
            object = script_save.info[INFO_ACTOR];
            coordinate = &scene_models[object];
            rotate_offset(0, 0xD8F0, (uint32)((uint16)coordinate->rotation.vy) << 16, 0, &offset);
            value = battle.defeat_phase;
            offset_x = offset.vx;
            offset_z = offset.vz;
            if (value == 0)
            {
                sync_actor_collisions(1);
                coordinate = &scene_models[script_save.info[INFO_ACTOR]];
                x = coordinate->coord.coord.t[0];
                z = coordinate->coord.coord.t[2];
                collect_segment_hits((sint32)x, (sint32)z, (sint32)(x + offset_x), (sint32)(z + offset_z));
                value = actor_collision_index(4);
                if (segment_hit_contains(value) == 1)
                    kind = 4;
            }
        }
    }
    if (action == 31)
    {
        if (frame == 8)
            play_sound(battle_sounds[battle.sound_set][7]);
        if (action == 31 && frame == 8)
            play_sound(battle_sounds[battle.sound_set][1]);
    }
    if (action == 32 && frame == 10)
        play_sound(battle_sounds[battle.sound_set][1]);
    if (action == 33 && frame == 6)
        play_sound(battle_sounds[battle.sound_set][3]);
    if (action == 38 && frame == 4)
        play_sound(battle_sounds[battle.sound_set][9]);
    if (action == battle_action_base)
    {
        if (frame == 1)
            play_sound(battle_sounds[battle.sound_set][0]);
        if (action == battle_action_base && frame == 20)
            play_sound(battle_sounds[battle.sound_set][2]);
    }
    react_to_player_hit(kind);
    sync_actor_collisions(0);
}

static void update_enemy_attack(void)
{
    uint32 player_action, player_frame, action, frame, owner, hit_index;
    uint32 x0, z0, step, divisor, dx, dz, velocity;
    uint32 value, floor_index, floor_y, base, timing, recovery;
    MODEL *coordinate;
    FUNCTION_MARKER(0x8002BAC0, "SLUS_004.64");
    get_actor_animation(script_save.info[INFO_ACTOR], &player_action, &player_frame);
    get_actor_animation(4, &action, &frame);
    sync_actor_collisions(1);
    battle.airborne = 0;
    if (action == battle_action_base + 13)
    {
        x0 = battle.start_x;
        step = battle.leap_frame;
        dx = (battle.end_x - x0) * step;
        divisor = battle.leap_duration;
        dx = geometry_divide(dx, divisor);
        z0 = battle.start_z;
        dz = geometry_divide((battle.end_z - z0) * step, divisor);
        coordinate = &scene_models[4];
        velocity = battle.velocity;
        coordinate->coord.coord.t[1] -= velocity;
        coordinate = &scene_models[4];
        coordinate->coord.coord.t[0] = dx + x0;
        floor_index = world.current_floor;
        coordinate = &scene_models[4];
        coordinate->coord.coord.t[2] = dz + z0;
        coordinate = &scene_models[4];
        floor_y = world.floor_height[floor_index];
        value = coordinate->coord.coord.t[1];
        battle.leap_frame = step + 1;
        battle.airborne = 1;
        battle.velocity = velocity + battle.acceleration;
        floor_y -= 1700;
        if ((sint32)floor_y < (sint32)value)
        {
            coordinate->coord.coord.t[1] = floor_y;
            value = randPSX() & 1;
            base = battle_action_base;
            start_animation_triple(4, base + 14, base + (value == 0 ? 16 : 9), base + 4);
            coordinate = &scene_models[4];
            coordinate->coord.coord.t[0] = battle.end_x;
            coordinate = &scene_models[4];
            coordinate->coord.coord.t[2] = battle.end_z;
            coordinate = &scene_models[4];
            coordinate->coord.flg = 0;
            update_model_matrix(&scene_models[4]);
            battle.velocity = 0;
            battle.leaping = 0;
            battle.leap_frame = 0;
        }
    }
    coordinate = &scene_models[4];
    value = coordinate->coord.coord.t[1];
    value = world.floor_height[world.current_floor] - (value + 1700);
    shadow_height[4] = value;
    if ((sint32)value >= 8193)
        shadow_height[4] = 8192;
    timing = (sint32)battle.mode < 3 ? 10 : 0;
    if (action == battle_action_base + 9 && frame == timing + 12)
    {
        if (probe_melee_range(4, (uint32)-1000, &owner, &hit_index) == 1)
        {
            value = actor_collision_base;
            value += script_save.info[INFO_ACTOR];
            if (hit_index == value - 1)
                react_to_enemy_hit(player_action, (sint32)battle.mode < 3 ? 0 : 1);
        }
    }
    if (action == battle_action_base + 16 && frame == timing + 18)
    {
        if (probe_melee_range(4, (uint32)-1000, &owner, &hit_index) == 1)
        {
            value = actor_collision_base;
            value += script_save.info[INFO_ACTOR];
            if (hit_index == value - 1)
                react_to_enemy_hit(player_action, 1);
        }
    }
    if (battle.enemy_health == 0 && battle.defeat_phase == 0 && battle.invulnerable == 0)
    {
        health_bar.visible = 0;
        battle.defeat_phase = 1;
        start_action(4, battle_action_base + 8, 1, 0, 0, (uint32)-180);
        queue_animation_pair(4, battle_action_base + 15, 28);
    }
    if (action == 28)
    {
        value = battle.mode;
        actor_ground_model[4] = 0;
        battle.defeat_phase = 2;
        if ((sint32)value < 3)
            play_sound(battle_sounds[battle.sound_set][5]);
        else
            play_sound(62);
    }
    recovery = 0;
    if (action == battle_action_base + 8)
    {
        if (frame == 1)
        {
            damage_enemy(15);
            if ((sint32)battle.mode < 3)
                play_sound(battle_sounds[battle.sound_set][5]);
            else
                play_sound(63);
        }
        if (action == battle_action_base + 8)
            recovery = 1;
    }
    if (recovery == 0)
    {
        if (action == battle_action_base + 11 || action == battle_action_base + 10)
            recovery = 1;
    }
    if (recovery != 0 && battle.defeat_phase == 0 && frame == 5 && (sint32)battle.mode >= 3 && (randPSX() & 3) == 0)
    {
        start_action(4, battle_action_base + 4, 1, 0, 0, 0);
        loop_next_animation(4, battle_action_base + 4);
    }
    if (action == battle_action_base + 11 && frame == 1)
    {
        damage_enemy(10);
        if ((sint32)battle.mode < 3)
            play_sound(battle_sounds[battle.sound_set][5]);
        else
            play_sound(63);
    }
    if (action == battle_action_base + 10 && frame == 1)
    {
        damage_enemy(10);
        if ((sint32)battle.mode < 3)
            play_sound(battle_sounds[battle.sound_set][5]);
        else
            play_sound(64);
    }
    if (action == battle_action_base + 14 && frame == 1)
        play_footstep(progress.footstep_set[4], 0);
    if (action == battle_action_base + 12 && frame == 18)
        play_sound(battle_sounds[battle.sound_set][3]);
    if (action == battle_action_base + 15 && frame == 30)
        play_sound(battle_sounds[battle.sound_set][2]);
    sync_actor_collisions(0);
}

static uint32 start_enemy_leap(uint32 object)
{
    uint32 action, difference, sound, base, x, z, output_x, output_z, order;
    MODEL *target;
    FUNCTION_MARKER(0x8002CD34, "SLUS_004.64");
    action = current_action(object);
    current_action(script_save.info[INFO_ACTOR]);
    difference = action - battle_action_base;
    if (difference != 4 && difference != 6)
        return 6;
    if ((sint32)battle.mode < 3)
    {
        sound = battle_sounds[battle.sound_set][4];
        battle.launch_speed = 1200;
        battle.acceleration = -100;
        battle.leap_duration = 26;
        play_sound(sound);
    }
    else
    {
        battle.launch_speed = 500;
        battle.acceleration = -30;
        battle.leap_duration = 30;
        play_sound(62);
    }
    battle.leaping = 1;
    target = &scene_models[4];
    base = battle_action_base;
    x = target->coord.coord.t[0];
    battle.leap_frame = 0;
    battle.velocity = battle.launch_speed;
    z = target->coord.coord.t[2];
    battle.start_x = x;
    battle.start_z = z;
    start_animation_pair(object, base + 12, base + 13);
    sync_actor_collisions(1);
    order = randPSX() & 7;
    if (find_free_position(script_save.info[INFO_ACTOR], object, &output_x, &output_z, 1800, order) == 0)
    {
        battle.end_x = output_x;
        battle.end_z = output_z;
    }
    return sync_actor_collisions(0);
}

void steer_enemy(uint32 object)
{
    uint32 old_x, old_z;
    uint32 origin[2], reference[2], point[2], timer, choice, distance;
    uint32 speed_x, speed_z, angle, turn;
    MODEL *actor_entry, *entry;
    FUNCTION_MARKER(0x8002C8E0, "SLUS_004.64");
    if (battle.defeat_phase != 0)
        return;
    actor_entry = &scene_models[script_save.info[INFO_ACTOR]];
    entry = &scene_models[object];
    origin[0] = actor_entry->coord.coord.t[0];
    old_x = entry->coord.coord.t[0];
    old_z = entry->coord.coord.t[2];
    (void)(uint32)actor_entry->coord.coord.t[1];
    origin[1] = actor_entry->coord.coord.t[2];
    sync_actor_collisions(1);
    if (step_out_of_collision(object, old_x, old_z) != 0)
    {
        advance_enemy(object);
        timer = battle.decision_timer + 1;
        battle.decision_timer = timer;
        if ((sint32)timer >= 61)
        {
            start_enemy_leap(object);
            battle.decision_timer = 0;
        }
    }
    else
    {
        timer = battle.cooldown;
        battle.decision_timer = 0;
        --timer;
        battle.cooldown = timer;
        if ((sint32)timer < 0)
        {
            battle.cooldown = battle.cooldown_period;
            choice = randPSX() & 7;
            switch (choice)
            {
                case 0:
                    if ((sint32)battle.mode < 2)
                        start_enemy_strike(object);
                    else
                        start_enemy_combo(object);
                    break;
                case 1:
                    if ((sint32)battle.mode >= 2)
                        start_enemy_strike(object);
                    break;
                case 2:
                    if ((sint32)battle.mode >= 3)
                        start_enemy_strike(object);
                    break;
                case 3:
                case 4:
                    if ((sint32)battle.mode < 3)
                        start_enemy_side_attack(object, 1);
                    else
                        start_enemy_side_step(object, 1);
                    break;
                case 5:
                    start_enemy_side_attack(object, 0xFFFFFFFF);
                    break;
                case 6:
                    start_enemy_leap(object);
                    break;
                case 7:
                    start_enemy_side_attack(object, 1);
                    break;
            }
        }
        reference[0] = entry->coord.coord.t[0];
        reference[1] = entry->coord.coord.t[2];
        distance = distance_xz(origin[0], origin[1], reference[0], reference[1]);
        distance <<= progress.half_scale & 31;
        if ((sint32)distance >= 6001)
            start_enemy_leap(object);
        else if ((sint32)distance >= 3001)
            advance_enemy(object);
        else
            return_enemy_to_idle(object);
        speed_z = action_step_z(object);
        speed_z = (sint32)speed_z >> (progress.half_scale & 31);
        speed_x = action_step_x(object);
        speed_x = (sint32)speed_x >> (progress.half_scale & 31);
        move_relative(object, speed_x, 0, 0 - speed_z);
    }
    origin[0] = entry->coord.coord.t[0];
    origin[1] = entry->coord.coord.t[2];
    reference[0] = entry->coord.coord.t[0];
    reference[1] = entry->coord.coord.t[2];
    point[0] = actor_entry->coord.coord.t[0];
    point[1] = actor_entry->coord.coord.t[2];
    angle = 2048 - angle_between_directions(origin, reference, point);
    if (angle_within(entry->rotation.vy, angle, 128) == 0)
    {
        turn = turn_direction(entry->rotation.vy, angle);
        turn = (uint16)entry->rotation.vy + (turn << 7);
        entry->rotation.vy = (sint16)turn;
    }
    if (position_blocked(entry->coord.coord.t[0], entry->coord.coord.t[2], object, object + actor_collision_base - 1) == 1)
    {
        entry->coord.coord.t[0] = old_x;
        entry->coord.coord.t[2] = old_z;
        entry->coord.flg = 0;
        update_model_matrix(entry);
    }
    sync_actor_collisions(0);
}

void finish_battle(void)
{
    uint32 value;
    uint32 available;
    uint32 parameter;
    FUNCTION_MARKER(0x8002AC54, "SLUS_004.64");
    pad_blocked |= 8;
    stop_xa_track();
    stop_actor_burst();
    set_next_action(script_save.info[INFO_ACTOR], 0, 1, 0, 0, 0);
    repeat_action(script_save.info[INFO_ACTOR], 0);
    battle_active = 0;
    change_animation_bank(52);
    reload_guest_animations();
    shadow_height[4] = 0;
    battle.aiming = 0;
    equip_item_model(0);
    value = script_save.info[INFO_PARTNER];
    if (value != 0)
        actor_mode[value] = 1;
    sync_actor_collision(4, 0);
    available = battle.previous_save_enabled;
    parameter = interrupted_track;
    model_effects[0].active = 0xFFFFFFFF;
    save_enabled = available;
    /* The preceding helper leaves its zero mode in a1 */
    if ((sint32)parameter > 0)
        play_xa_music((sint32)parameter, 0);
    set_health_bar(0, 100, 100);
    value = scripts.current;
    battle.player_enabled = 1;
    run_room_script(value, 7);
}

uint32 cycle_weapon(void)
{
    uint32 selected;
    uint32 limit;
    FUNCTION_MARKER(0x8002B004, "SLUS_004.64");
    for (;;)
    {
        selected = battle.weapon;
        limit = last_weapon;
        ++selected;
        battle.weapon = selected;
        if ((sint32)limit < (sint32)selected)
            battle.weapon = 0;
        selected = battle.weapon;
        if (selected == 0)
            break;
        if (selected == 1 && item_count(12) != 0)
            break;
    }
    return equip_weapon(battle.weapon);
}

void ready_weapon(void)
{
    uint32 actor;
    uint32 action;
    FUNCTION_MARKER(0x8002B32C, "SLUS_004.64");
    actor = script_save.info[INFO_ACTOR];
    action = current_action(actor);
    if ((sint32)action >= (sint32)battle_action_base && (sint32)(battle_action_base + 3) >= (sint32)action)
        return;
    if (action - 31 < 10)
        return;
    if (battle.weapon == 0)
    {
        reset_messages();
        queue_message(1006, 0, 60);
        start_messages();
    }
    else if (battle.weapon != 1)
        return;
    start_animation_pair(actor, 36, 37);
}

void update_battle(void)
{
    FUNCTION_MARKER(0x8002B3E0, "SLUS_004.64");
    update_actor_burst();
    update_player_attack();
    update_enemy_attack();
    if (battle.defeat_phase == 2)
        finish_battle();
}

void attack_or_reload(void)
{
    uint32 actor;
    uint32 action;
    uint32 mode;
    FUNCTION_MARKER(0x8002B0E8, "SLUS_004.64");
    actor = script_save.info[INFO_ACTOR];
    action = current_action(actor);
    if ((sint32)action >= (sint32)battle_action_base && (sint32)(battle_action_base + 3) >= (sint32)action)
        return;
    if (action - 31 >= 10)
    {
        mode = battle.combo;
        if (mode == 0)
            start_action(actor, 31, 1, 0, 0, 0);
        else if (mode == 1)
            start_action(actor, 32, 1, 0, 0, 0);
        else if (mode == 2)
            start_action(actor, 33, 1, 0, 0, 0);
        set_next_action(actor, 0, 1, 0, 0, 0);
        repeat_action(actor, 0);
    }
    mode = battle.weapon;
    if (mode == 0)
        return;
    if (mode != 1)
        return;
    if (action != 37)
        return;
    if (inventory.charges != 0)
    {
        inventory.charges -= 1;
        start_action(actor, 38, 1, 0, 0, 0);
        set_next_action(actor, 37, 1, 0, 0, 0);
        repeat_action(actor, 37);
    }
    if (item_count(19) != 0)
    {
        consume_item(19);
        reset_messages();
        queue_message(1008, 0, 60);
        start_messages();
        inventory.charges = 10;
        return;
    }
    reset_messages();
    queue_message(1009, 0, 60);
    start_messages();
    start_action(actor, 39, 1, 0, 0, 0);
    set_next_action(actor, 0, 1, 0, 0, 0);
    repeat_action(actor, 0);
}

static uint32 damage_player(uint32 damage, uint32 action)
{
    uint32 value;
    uint32 actor;
    FUNCTION_MARKER(0x8002C618, "SLUS_004.64");
    if ((sint32)(health_bar.value - damage) > 0)
        adjust_health(0 - damage);
    else
        health_bar.value = 0;
    value = health_bar.value;
    if (value == 0)
    {
        if (action != battle_action_base)
        {
            start_action(script_save.info[INFO_ACTOR], 35, 1, 0, 0, 0);
            set_next_action(script_save.info[INFO_ACTOR], 40, 1, 0, 0, 0);
            repeat_action(script_save.info[INFO_ACTOR], 40);
        }
        actor = script_save.info[INFO_ACTOR];
        battle.player_enabled = 0;
        value = actor * 4;
        XASSERT(actor < 8);
        actor_ground_model[actor] = 0;
    }
    return value;
}

uint32 adjust_health(uint32 delta)
{
    uint32 value;
    FUNCTION_MARKER(0x800287AC, "SLUS_004.64");
    value = health_bar.value;
    health_bar.value = delta + value;
    return value;
}

static void start_enemy_side_attack(uint32 object, uint32 direction)
{
    uint32 result;
    uint32 base;
    FUNCTION_MARKER(0x8002CEAC, "SLUS_004.64");
    result = current_action(object);
    base = battle_action_base;
    result -= 4;
    if (base != result)
        return;
    start_action(object, base + 6, 1, direction * 180, 0, 20);
    set_next_action(object, battle_action_base + 16, 1, 0, 0, 0);
    append_action(object, battle_action_base + 4, 1, 0, 0, 0);
}

static void start_enemy_side_step(uint32 object, uint32 direction)
{
    uint32 result;
    uint32 base;
    FUNCTION_MARKER(0x8002CF64, "SLUS_004.64");
    result = current_action(object);
    base = battle_action_base;
    result -= 4;
    if (base != result)
        return;
    start_action(object, base + 6, 1, direction * 180, 0, 20);
    set_next_action(object, battle_action_base + 17, 1, 0, 0, 0);
}

static uint32 start_enemy_strike(uint32 object)
{
    uint32 action;
    uint32 base;
    uint32 relative;
    FUNCTION_MARKER(0x8002CFF8, "SLUS_004.64");
    action = current_action(object);
    current_action(script_save.info[INFO_ACTOR]);
    base = battle_action_base;
    relative = action - base;
    if (relative != 4 && relative != 6)
        return 6;
    start_action(object, base + 9, 1, 0, 0, 0);
    set_next_action(object, battle_action_base + 4, 1, 0, 0, 0);
    repeat_action(object, battle_action_base + 4);
    if ((sint32)battle.mode >= 3)
        return play_sound(62);
    return play_sound(battle_sounds[battle.sound_set][4]);
}

static uint32 start_enemy_combo(uint32 object)
{
    uint32 action;
    uint32 base;
    uint32 relative;
    FUNCTION_MARKER(0x8002D0F8, "SLUS_004.64");
    action = current_action(object);
    current_action(script_save.info[INFO_ACTOR]);
    base = battle_action_base;
    relative = action - base;
    if (relative != 4 && relative != 6)
        return 6;
    if ((sint32)battle.mode >= 3)
    {
        start_action(object, base + 16, 1, 0, 0, 0);
        set_next_action(object, battle_action_base + 17, 1, 0, 0, 0);
        append_action(object, battle_action_base + 4, 1, 0, 0, 0);
        repeat_action(object, battle_action_base + 4);
        return play_sound(62);
    }
    start_action(object, base + 16, 1, 0, 0, 0);
    set_next_action(object, battle_action_base + 4, 1, 0, 0, 0);
    repeat_action(object, battle_action_base + 4);
    return play_sound(battle_sounds[battle.sound_set][4]);
}

static void advance_enemy(uint32 object)
{
    uint32 action;
    uint32 duration;
    uint32 base;
    uint32 relative;
    FUNCTION_MARKER(0x8002D268, "SLUS_004.64");
    action = current_action(object);
    current_action(script_save.info[INFO_ACTOR]);
    duration = (sint32)battle.mode < 3 ? 180 : 90;
    base = battle_action_base;
    relative = action - base;
    if (relative == 4)
    {
        start_action(object, base + 5, 1, 0, 0, duration);
        set_next_action(object, battle_action_base + 6, 1, 0, 0, duration);
    }
    else if (relative == 9)
    {
        set_next_action(object, base + 5, 1, 0, 0, duration);
        append_action(object, battle_action_base + 6, 1, 0, 0, duration);
    }
    else
        return;
    repeat_action(object, battle_action_base + 6);
}

static void return_enemy_to_idle(uint32 object)
{
    uint32 action;
    uint32 base;
    uint32 relative;
    FUNCTION_MARKER(0x8002D388, "SLUS_004.64");
    action = current_action(object);
    current_action(script_save.info[INFO_ACTOR]);
    base = battle_action_base;
    relative = action - base;
    if (relative == 7)
    {
        queue_animation_pair(object, base + 4, base + 4);
        return;
    }
    if ((sint32)relative >= 8)
    {
        if (relative != 9)
            return;
    }
    else if ((sint32)relative < 5)
        return;
    base = battle_action_base;
    queue_animation_pair(object, base + 7, base + 4);
}

static uint32 react_to_player_hit(uint32 mode)
{
    uint32 value;
    uint32 base;
    FUNCTION_MARKER(0x8002C45C, "SLUS_004.64");
    value = battle.airborne;
    if (value != 0)
        return value;
    value = battle.enemy_health;
    if ((sint32)value <= 0)
        return value;
    value = battle.defeat_phase;
    if (value != 0)
        return value;
    value = current_action(4);
    base = battle_action_base;
    if (value == base + 16)
        return value;
    if (mode == 1 || mode == 2)
    {
        start_animation_pair(4, base + (mode == 1 ? 11 : 10), base + 4);
        return play_sound(battle_sounds[battle.sound_set][0]);
    }
    if ((sint32)mode < 3)
        return 1;
    if (mode == 3)
        start_action(4, base + 8, 1, 0, 0, (uint32)-90);
    else if (mode == 4)
    {
        set_actor_floor(4, world.current_floor);
        start_action(4, battle_action_base + 8, 1, 0, 0, (uint32)-90);
    }
    else
        return 3;
    append_action(4, battle_action_base + 4, 1, 0, 0, 0);
    repeat_action(4, battle_action_base + 4);
    return play_sound(battle_sounds[battle.sound_set][2]);
}

void start_battle(uint32 mode)
{
    uint32 previous;
    uint32 object;
    uint32 value;
    uint32 selected;
    uint32 track;
    uint32 resource;
    uint32 position;
    uint32 base;
    uint32 duration;
    uint32 health;
    uint32 capacity;
    uint32 queued_action;
    FUNCTION_MARKER(0x8002A8C8, "SLUS_004.64");
    if (battle_active != 0)
        return;
    previous = xa_track();
    battle.mode = mode;
    interrupted_track = previous;
    stop_xa_track();
    psx_native_poll_events();
    DrawSync(0);
    ResetGraph(1);
    object = script_save.info[INFO_ACTOR];
    if (object != 1)
    {
        script_save.info[INFO_ACTOR] = 1;
        script_save.info[INFO_PARTNER] = object;
    }
    object = script_save.info[INFO_PARTNER];
    if (object != 0)
    {
        value = actor_mode[object];
        actor_mode[object] = 0;
        battle.previous_partner_mode = value;
    }
    set_next_action(script_save.info[INFO_ACTOR], 0, 1, 0, 0, 0);
    repeat_action(script_save.info[INFO_ACTOR], 0);
    selected = floor_audio;
    progress.sound_bank = selected;
    if (selected <= 2)
        battle.sound_set = 2;
    else if (selected == 3)
        battle.sound_set = 1;
    else if (selected == 4)
        battle.sound_set = 0;
    battle.invulnerable = 0;
    mode = battle.mode;
    track = 4;
    resource = 0;
    switch (mode)
    {
        case 1:
            load_actor_model(4, 9);
            battle.max_health = 200;
            resource = 54;
            battle.cooldown_period = 30;
            break;
        case 2:
            load_actor_model(4, 10);
            battle.max_health = 300;
            resource = 54;
            battle.cooldown_period = 20;
            break;
        case 3:
            load_actor_model(4, 15);
            battle.max_health = 400;
            track = 15;
            resource = 55;
            battle.cooldown_period = 10;
            break;
        case 4:
            load_actor_model(4, 15);
            battle.max_health = 10000;
            track = 11;
            battle.invulnerable = 1;
            resource = 55;
            battle.cooldown_period = 10;
            break;
        default:
            break;
    }
    change_animation_bank(53);
    load_guest_animations(resource);
    start_action(4, 4, 1, 0, 0, 0);
    repeat_action(4, 4);
    position = world.current_floor;
    base = room_animation_end;
    duration = battle.cooldown_period;
    battle.decision_timer = 0;
    battle_active = 1;
    battle.weapon = 0;
    battle_action_base = base;
    battle.cooldown = duration;
    set_actor_floor(4, position);
    show_actor(4);
    actor_ground_model[4] = 1;
    shadow_height[4] = 0;
    set_health_bar(1, 100, 100);
    health = player_max_health;
    capacity = battle.max_health;
    battle.defeat_phase = 0;
    battle.leaping = 0;
    health_bar.value = health;
    battle.enemy_health = capacity;
    equip_item_model(0);
    value = save_enabled;
    save_enabled = 0;
    battle.player_enabled = 1;
    battle.combo = 0;
    battle.previous_save_enabled = value;
    loop_enemy_idle(&queued_action);
    play_xa_music((sint32)track, queued_action);
}

static uint32 damage_enemy(uint32 damage)
{
    FUNCTION_MARKER(0x8002C6F4, "SLUS_004.64");
    if (battle.invulnerable == 0)
        battle.enemy_health -= damage;
    if ((sint32)battle.enemy_health < 0)
        battle.enemy_health = 0;
    battle.cooldown = 0;
    return battle.enemy_health;
}

uint32 get_health(void)
{
    FUNCTION_MARKER(0x800287CC, "SLUS_004.64");
    return health_bar.value;
}

uint32 in_battle(void)
{
    FUNCTION_MARKER(0x8002AD80, "SLUS_004.64");
    return battle_active;
}

uint32 equip_weapon(uint32 mode)
{
    FUNCTION_MARKER(0x8002B078, "SLUS_004.64");
    if (mode == 0)
    {
        equip_item_model(0);
        reset_messages();
        queue_message(1000, 0, 60);
        start_messages();
    }
    else if (mode == 1)
    {
        equip_item_model(12);
        reset_messages();
        queue_message(1001, 0, 60);
        start_messages();
    }
    return 1;
}
