#include "functions.h"

PARTY_STATE party;

void store_actor_pose(SAVED_ACTOR *slot, const MODEL *actor)
{
    uint32 axis;
    for (axis = 0; axis < 3; ++axis)
    {
        slot->position[axis] = actor->coord.coord.t[axis];
    }
    slot->rotation[0] = actor->rotation.vx;
    slot->rotation[1] = actor->rotation.vy;
    slot->rotation[2] = actor->rotation.vz;
}

void restore_actor_pose(MODEL *actor, const SAVED_ACTOR *slot)
{
    uint32 axis;
    for (axis = 0; axis < 3; ++axis)
    {
        actor->coord.coord.t[axis] = slot->position[axis];
    }
    actor->rotation.vx = (sint16)slot->rotation[0];
    actor->rotation.vy = (sint16)slot->rotation[1];
    actor->rotation.vz = (sint16)slot->rotation[2];
}

uint32 set_party_split(uint32 enabled)
{
    uint32 index, actor, floor, slot, action, result;
    FUNCTION_MARKER(0x80016748, "SLUS_004.64");
    if (enabled && (script_save.info[INFO_ACTOR] - 1 >= 4 || script_save.info[INFO_PARTNER] - 1 >= 4))
        return 0;
    party.split = enabled;
    if (enabled != 0)
    {
        actor = script_save.info[INFO_ACTOR];
        floor = world.current_floor;
        for (index = 0; index < 2; ++index)
        {
            if (index != 0)
                actor = script_save.info[INFO_PARTNER];
            slot = actor - 1;
            party.actors[slot].floor = floor;
            party.actors[slot].room = script_save.info[INFO_ROOM];
            action = actor_first_part[actor];
            party.actors[slot].visible = action;
            store_actor_pose(&party.actors[slot], &scene_models[actor]);
        }
        party.separated_actor = script_save.info[INFO_PARTNER];
        action = current_action(party.separated_actor);
        party.separated_action = action;
        if (action == 32 || action == 34)
            party.separated_action = 32;
        else
            party.separated_action = 0;
        result = party.separated_actor << 2;
        actor_mode[party.separated_actor] = 0;
        script_save.info[INFO_PARTNER] = 0;
    }
    else
    {
        script_save.info[INFO_PARTNER] = party.separated_actor;
        result = party.separated_actor << 2;
        actor_mode[party.separated_actor] = 1;
        party.separated_actor = 0;
    }
    return result;
}

void restore_separated_actor(void)
{
    uint32 object;
    uint32 slot;
    FUNCTION_MARKER(0x800173D0, "SLUS_004.64");
    if (!party.split)
        return;
    object = party.separated_actor;
    if (!object)
        return;
    XASSERT(object <= 4);
    slot = object - 1;
    if (party.actors[slot].room != script_save.info[INFO_ROOM])
    {
        hide_actor((sint32)object);
        return;
    }
    show_actor((sint32)object);
    restore_actor_pose(&scene_models[object], &party.actors[slot]);
    update_model_matrix(&scene_models[object]);
}

void switch_party_actor(void)
{
    uint32 selected, object, old_object, next_object, slot;
    uint32 level, position, enabled, action, value, root, message;
    FUNCTION_MARKER(0x80016BF8, "SLUS_004.64");
    if (party.split == 0)
    {
        selected = script_save.info[INFO_PARTNER];
        XASSERT(selected <= 4);
        if (actor_first_part[selected] == 0)
            goto unavailable;
        if (party.available[selected] == 0)
            goto unavailable;
        play_sound(1);
        if (script_save.info[INFO_ACTOR] != 3)
        {
            set_next_action(script_save.info[INFO_ACTOR], 0, 1, 0, 0, 0);
            repeat_action(script_save.info[INFO_ACTOR], 0);
        }
        else
        {
            set_next_action(script_save.info[INFO_ACTOR], 26, 1, 0, 0, 0);
            repeat_action(script_save.info[INFO_ACTOR], 26);
        }
        next_object = script_save.info[INFO_PARTNER];
        old_object = script_save.info[INFO_ACTOR];
        script_save.info[INFO_ACTOR] = next_object;
        script_save.info[INFO_PARTNER] = old_object;
        show_actor(old_object);
        if (progress.camera_mode == 2)
            hide_actor(script_save.info[INFO_ACTOR]);
        action = script_save.info[INFO_PARTNER] - 1 < 2 ? 1 : 3;
        selected = script_save.info[INFO_PARTNER];
        actor_mode[selected] = action;
        select_room_camera();
        update_camera();
        run_room_script(scripts.current, 8);
        refresh_camera();
        return;
    }
    selected = party.separated_actor;
    XASSERT(selected <= 4);
    if (party.available[selected] == 0)
        goto unavailable;
    selected = party.separated_actor;
    object = script_save.info[INFO_ACTOR];
    XASSERT(selected >= 1 && selected <= 4);
    slot = selected - 1;
    level = party.actors[slot].room;
    position = party.actors[slot].floor;
    XASSERT(object >= 1 && object <= 4);
    slot = object - 1;
    value = world.current_floor;
    party.actors[slot].floor = value;
    value = script_save.info[INFO_ROOM];
    party.actors[slot].room = value;
    value = actor_first_part[object];
    party.actors[slot].visible = value;
    store_actor_pose(&party.actors[slot], &scene_models[object]);
    enabled = controls.enabled;
    object = script_save.info[INFO_ACTOR];
    controls.enabled = 0;
    action = current_action(object);
    action = action == 32 || action == 34 ? 32 : 36;
    loop_action(script_save.info[INFO_ACTOR], action, 1, 0, 0, 0);
    scene_events.push = 0;
    scene_events.second_push = 0;
    play_sound(0);
    play_sound(1);
    if (level != script_save.info[INFO_ROOM])
    {
        stop_xa_track();
        if (party.split != 0)
            scripts.work[0] = 0;
        game.suppress_music_frame = 1;
        clear_scene_events();
        root = scripts.current;
        if (scripts.loaded[root] != 0)
            run_room_script(root, 3);
        script_save.info[INFO_PARTNER] = 0;
        old_object = script_save.info[INFO_ACTOR];
        next_object = party.separated_actor;
        root = scripts.current;
        script_save.info[INFO_ACTOR] = next_object;
        party.separated_actor = old_object;
        enter_room(root, level, 1);
        game.suppress_music_frame = 0;
    }
    else
    {
        old_object = script_save.info[INFO_ACTOR];
        next_object = party.separated_actor;
        script_save.info[INFO_PARTNER] = 0;
        script_save.info[INFO_ACTOR] = next_object;
        party.separated_actor = old_object;
    }
    script_save.info[INFO_ACTOR] = next_object;
    script_save.info[INFO_PARTNER] = 0;
    start_action(script_save.info[INFO_ACTOR], party.separated_action, 1, 0, 0, 0);
    repeat_action(script_save.info[INFO_ACTOR], party.separated_action);
    party.separated_action = action;
    selected = script_save.info[INFO_ACTOR];
    actor_mode[selected] = 0;
    selected = party.separated_actor;
    actor_mode[selected] = 0;
    object = script_save.info[INFO_ACTOR];
    XASSERT(object >= 1 && object <= 4);
    slot = object - 1;
    restore_actor_pose(&scene_models[object], &party.actors[slot]);
    set_actor_floor(object, position);
    set_actor_display_height(object, position);
    object = script_save.info[INFO_ACTOR];
    world.current_floor = position;
    show_actor(object);
    object = party.separated_actor;
    XASSERT(object >= 1 && object <= 4);
    if (party.actors[object - 1].room != script_save.info[INFO_ROOM])
        hide_actor(object);
    else
        show_actor(party.separated_actor);
    select_room_camera();
    run_room_script(scripts.current, 6);
    scene_events.push = 0;
    scene_events.second_push = 0;
    controls.enabled = enabled;
    refresh_camera();
    return;
unavailable:
    reset_messages();
    message = script_save.info[INFO_ACTOR] + 1021;
    if (script_save.info[INFO_PARTNER] != 0)
    {
        if (actor_first_part[script_save.info[INFO_PARTNER]] != 0)
            goto show_message;
    }
    message = script_save.info[INFO_ACTOR] + 1025;
show_message:
    queue_message(message, 0, 60);
    start_messages();
}

uint32 actor_first_part[8] = {0, 1};
uint32 actor_mode[8] = {0, 1, 2, 3, 1};

void show_actor(sint32 index)
{
    FUNCTION_MARKER(0x8001E8B4, "SLUS_004.64");
    if (index > 0)
        actor_first_part[index] = 1;
}

void hide_actor(sint32 index)
{
    FUNCTION_MARKER(0x8001E8D8, "SLUS_004.64");
    if (index > 0)
    {
        sync_actor_collision(index, 0);
        actor_first_part[index] = 0;
    }
}

void assign_party_roles(uint32 actor, uint32 partner)
{
    uint32 index;
    uint32 first_value;
    uint32 second_value;
    FUNCTION_MARKER(0x80016B3C, "SLUS_004.64");
    first_value = actor_first_part[script_save.info[INFO_ACTOR]];
    second_value = 0xFFFFFFFF;
    if ((sint32)script_save.info[INFO_PARTNER] > 0)
    {
        second_value = actor_first_part[script_save.info[INFO_PARTNER]];
    }
    script_save.info[INFO_ACTOR] = actor;
    script_save.info[INFO_PARTNER] = partner;
    index = script_save.info[INFO_ACTOR];
    actor_first_part[index] = first_value;
    if (second_value != 0xFFFFFFFF)
    {
        index = script_save.info[INFO_PARTNER];
        actor_first_part[index] = second_value;
    }
}

void set_actor_mode(uint32 object, uint32 value)
{
    uint32 result;
    FUNCTION_MARKER(0x8002A84C, "SLUS_004.64");
    actor_mode[object] = value;
    result = 3;
    if (object == 3 && !value)
    {
        result = current_action(3) - 40 < 2;
        if (result)
        {
            start_action(3, 26, 1, 0, 0, 0);
            repeat_action(3, 26);
        }
    }
}

void update_actor_modes(void)
{
    uint32 object;
    uint32 mode;
    FUNCTION_MARKER(0x80029034, "SLUS_004.64");
    for (object = 1; object < 5; ++object)
    {
        if (!actor_first_part[object])
            continue;
        mode = actor_mode[object];
        if (!mode || object == script_save.info[INFO_ACTOR])
            continue;
        if (mode == 1 || mode == 2)
            follow_player(object);
        else if (mode == 3)
            position_companion(object);
        else if (mode == 4 && battle_active)
            steer_enemy(object);
    }
}

ACTION_EVENT action_events[8];

uint32 local_point_to_world(uint32 object, uint32 x, uint32 y, uint32 z, uint32 *output_x, uint32 *output_y, uint32 *output_z)
{
    const MODEL *actor = &scene_models[object];
    VECTOR rotated;
    FUNCTION_MARKER(0x800238BC, "SLUS_004.64");
    rotate_offset((uint16)x | (uint32)(uint16)y << 16, (uint16)(0 - z), (uint16)actor->rotation.vx | (uint32)(uint16)actor->rotation.vy << 16, (uint16)actor->rotation.vz, &rotated);
    *output_x = rotated.vx + (uint32)actor->coord.coord.t[0];
    *output_y = rotated.vy + (uint32)actor->coord.coord.t[1];
    *output_z = rotated.vz + (uint32)actor->coord.coord.t[2];
    return *output_z;
}

void queue_action_sequence_12(uint32 object, uint32 action, uint32 unused, const MODEL *transform)
{
    FUNCTION_MARKER(0x80025940, "SLUS_004.64");
    if (action > 2 && action != 4 && action != 36 && action - 43 >= 2 && action - 49 >= 2)
        return;
    start_action(object, 12, 1, 0, 0, 0);
    set_next_action(object, 13, 1, 0, 0, 0);
    append_action(object, 14, 1, 0, 0, 0);
    append_action(object, 15, 1, 0, 0, 0);
    append_action(object, 0, 1, 0, 0, 0);
    repeat_action(object, 0);
    controls.special = 1;
    controls.action_queued = 1;
    action_events[object].x = transform->coord.coord.t[0];
    action_events[object].y = transform->coord.coord.t[1];
    action_events[object].z = transform->coord.coord.t[2];
}

uint32 queue_forward_action(uint32 object, uint32 action)
{
    uint32 step0;
    uint32 step1;
    uint32 distance;
    FUNCTION_MARKER(0x80025AC4, "SLUS_004.64");
    if (action - 8 < 2 || action - 6 < 2 || action - 43 < 2 || action - 49 < 2)
    {
        step0 = object == 1 ? 230 : 170;
        step1 = step0;
        start_action(object, 23, 1, 0, 0, step0);
        set_next_action(object, 24, 1, 0, 0, step1);
        append_action(object, 25, 1, 0, 0, 0);
        append_action(object, 0, 1, 0, 0, 0);
        repeat_action(object, 0);
        controls.action_queued = 1;
        controls.steering = 1;
        controls.use_step = 1;
        action_events[object].x = 0;
        action_events[object].y = 0;
        distance = step0 + step1;
    }
    else if (action - 2 < 2 || action == 1 || action == 4 || action == 36 || action == 5 || action - 43 < 2 || action - 49 < 2)
    {
        step0 = object == 1 ? 200 : 140;
        step1 = object == 1 ? 180 : 120;
        start_action(object, 22, 1, 0, 0, 0);
        set_next_action(object, 23, 1, 0, 0, step0);
        append_action(object, 24, 1, 0, 0, step1);
        append_action(object, 25, 1, 0, 0, 0);
        append_action(object, 0, 1, 0, 0, 0);
        repeat_action(object, 0);
        controls.steering = 1;
        controls.action_queued = 1;
        controls.use_step = 1;
        action_events[object].x = 0;
        action_events[object].y = 0;
        distance = step0 + step1;
    }
    else
        return 0;
    action_events[object].z = distance;
    /* original passes the low halves of the three array bases and writes slot zero */
    return local_point_to_world(object, 752, 784, 816, &action_events[0].x, &action_events[0].y, &action_events[0].z);
}

void update_action_events(void)
{
    uint32 object;
    uint32 action;
    FUNCTION_MARKER(0x80012ED0, "SLUS_004.64");
    for (object = 1; object < 4; ++object)
    {
        action = current_action(object);
        if (action - 23 < 2 || action == 25 || action == 14)
            action_events[object].action = action;
        else
            action_events[object].action = 0;
    }
}

uint32 get_action_event(uint32 index, uint32 *action, uint32 *x, uint32 *y, uint32 *z)
{
    uint32 event_z;
    FUNCTION_MARKER(0x80012F6C, "SLUS_004.64");
    XASSERT(index < 8);
    *action = action_events[index].action;
    *x = action_events[index].x;
    *y = action_events[index].y;
    event_z = action_events[index].z;
    *z = event_z;
    return event_z;
}
