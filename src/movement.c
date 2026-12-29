#include "functions.h"

static uint32 wrap_angle(uint32 *angle);
static void stop_follower(uint32 object);
static void run_follower(uint32 object);
static void walk_follower(uint32 object);

static uint32 companion_timer = 120;

uint32 push_sound, push_owner;

uint32 find_forward_event(uint32 object, uint16 distance)
{
    uint32 hit;
    sint32 out_x;
    sint32 out_z;
    VECTOR offset;
    MODEL *base;
    FUNCTION_MARKER(0x8001D480, "SLUS_004.64");
    hit = 0;
    base = &scene_models[object];
    /* SVECTOR padding has no arithmetic meaning in the shared rotation services */
    rotate_offset(0, distance, ((uint16)base->rotation.vx) | (uint32)((uint16)base->rotation.vy) << 16, ((uint16)base->rotation.vz), &offset);
    find_collision_event(offset.vx + ((uint32)base->coord.coord.t[0]), offset.vz + ((uint32)base->coord.coord.t[2]), 650, &hit, &out_x, &out_z, -1);
    return hit;
}

uint32 move_relative(uint32 object, uint32 x, uint32 y, uint32 z)
{
    uint32 value;
    VECTOR offset;
    MODEL *actor;
    FUNCTION_MARKER(0x8001A34C, "SLUS_004.64");
    actor = &scene_models[object];
    /* Packed high halfwords are unused SVECTOR padding */
    rotate_offset(x & 0xFFFF | (y & 0xFFFF) << 16, z & 0xFFFF, ((uint16)actor->rotation.vx) | (uint32)((uint16)actor->rotation.vy) << 16, ((uint16)actor->rotation.vz), &offset);
    actor->coord.coord.t[0] = (uint32)actor->coord.coord.t[0] + (uint32)offset.vx;
    actor->coord.coord.t[1] = (uint32)actor->coord.coord.t[1] + (uint32)offset.vy;
    value = actor->coord.coord.t[2] + (uint32)offset.vz;
    actor->coord.coord.t[2] = value;
    return value;
}

uint32 step_out_of_collision(uint32 object, uint32 x, uint32 z)
{
    uint32 step;
    uint32 next_x;
    uint32 next_z;
    MODEL *actor;
    FUNCTION_MARKER(0x800299C8, "SLUS_004.64");
    actor = &scene_models[object];
    if (position_blocked(x, z, object, object + actor_collision_base - 1) != 1 || find_free_position(script_save.info[INFO_ACTOR], object, &next_x, &next_z, 1800, 0) != 0)
        return 0;
    step = 90 >> (progress.half_scale & 31);
    actor->coord.coord.t[0] += step;
    actor->coord.coord.t[2] += step;
    sync_actor_collisions(0);
    return 1;
}

void follow_player(uint32 object)
{
    uint32 original_x, original_z, mode = 0, collision;
    uint32 x, y, z, value, distance, speed, angle, direction;
    uint32 origin[2], reference[2], point[2];
    MODEL *actor, *player;
    FUNCTION_MARKER(0x8002965C, "SLUS_004.64");
    player = &scene_models[script_save.info[INFO_ACTOR]];
    actor = &scene_models[object];
    sync_actor_collisions(1);
    sync_actor_collision(4, 0);
    if (progress.camera_mode == 2)
        set_actor_collision(script_save.info[INFO_ACTOR], 1);
    original_x = actor->coord.coord.t[0];
    original_z = actor->coord.coord.t[2];
    collision = step_out_of_collision(object, original_x, original_z);
    if (collision != 0)
        mode = 1;
    sync_actor_collisions(0);
    x = player->coord.coord.t[0];
    y = player->coord.coord.t[1];
    z = player->coord.coord.t[2];
    if (collision == 0)
    {
        reference[0] = actor->coord.coord.t[0];
        reference[1] = actor->coord.coord.t[2];
        distance = distance_xz(x, z, reference[0], reference[1]);
        value = distance << (progress.half_scale & 31);
        if ((sint32)value >= 4001)
        {
            speed = action_step_z(object);
            mode = 2;
        }
        else if ((sint32)value >= 2001)
        {
            speed = action_step_z(object);
            mode = 1;
        }
        else
        {
            speed = 0;
            mode = 0;
        }
        if (mode != 0)
        {
            move_relative(object, 0, 0, 0 - ((uint32)((sint32)speed >> (progress.half_scale & 31))));
        }
    }
    origin[0] = actor->coord.coord.t[0];
    origin[1] = actor->coord.coord.t[2];
    reference[0] = actor->coord.coord.t[0];
    reference[1] = actor->coord.coord.t[2];
    point[0] = player->coord.coord.t[0];
    point[1] = player->coord.coord.t[2];
    angle = 2048 - angle_between_directions(origin, reference, point);
    if (angle_within(actor->rotation.vy, angle, 128) == 0)
    {
        direction = turn_direction(actor->rotation.vy, angle);
        mode = 0;
        actor->rotation.vy = (sint16)((uint32)((uint16)actor->rotation.vy) + (direction << 7));
    }
    sync_actor_collisions(1);
    sync_actor_collision(4, 0);
    sync_actor_collision(script_save.info[INFO_ACTOR], 0);
    if (position_blocked(actor->coord.coord.t[0], actor->coord.coord.t[2], object, object + actor_collision_base - 1) == 1)
    {
        actor->coord.coord.t[0] = original_x;
        mode = 0;
        actor->coord.coord.t[2] = original_z;
        update_model_matrix(actor);
    }
    sync_actor_collisions(0);
    if (mode == 0)
        stop_follower(object);
    else if (mode == 1)
        walk_follower(object);
    else if (mode == 2)
        run_follower(object);
}

void position_companion(uint32 object)
{
    uint32 timer, action, choice;
    uint32 original_x, original_z, escape_x, escape_z, value, speed;
    uint32 target_x, angle, direction;
    uint32 origin[2], reference[2], point[2];
    sint32 dx, dz;
    VECTOR offset;
    MODEL *actor, *player, *coordinate;
    FUNCTION_MARKER(0x8002912C, "SLUS_004.64");
    timer = companion_timer - 1;
    companion_timer = timer;
    if ((sint32)timer < 0)
    {
        action = current_action(object);
        choice = randPSX() & 1;
        play_sound(choice == 0 ? 57 : 59);
        if (action == 26)
        {
            start_action(object, choice == 0 ? 41 : 40, 1, 0, 0, 0);
            set_next_action(object, 26, 1, 0, 0, 0);
            repeat_action(object, 26);
        }
        companion_timer = randPSX() & 0x1FF;
    }
    player = &scene_models[script_save.info[INFO_ACTOR]];
    actor = &scene_models[object];
    sync_actor_collisions(1);
    if (progress.camera_mode == 2)
        set_actor_collision(script_save.info[INFO_ACTOR], 1);
    coordinate = actor;
    original_x = coordinate->coord.coord.t[0];
    original_z = coordinate->coord.coord.t[2];
    if (position_blocked(original_x, original_z, object, object + actor_collision_base - 1) == 1)
    {
        if (find_free_position(script_save.info[INFO_ACTOR], object, &escape_x, &escape_z, 1800, 0) == 0)
        {
            speed = 220 >> (progress.half_scale & 31);
            coordinate = actor;
            dx = (sint32)(escape_x - coordinate->coord.coord.t[0]) >> 4;
            dz = (sint32)(escape_z - coordinate->coord.coord.t[2]) >> 4;
            if ((sint32)speed < dx)
                dx = speed;
            if ((sint32)speed < dz)
                dz = speed;
            coordinate->coord.coord.t[0] = (uint32)coordinate->coord.coord.t[0] + (uint32)dx;
            coordinate = actor;
            coordinate->coord.coord.t[2] = ((uint32)coordinate->coord.coord.t[2]) + (uint32)dz;
        }
    }
    sync_actor_collisions(0);
    origin[0] = player->coord.coord.t[0];
    origin[1] = player->coord.coord.t[2];
    reference[0] = actor->coord.coord.t[0];
    reference[1] = actor->coord.coord.t[2];
    value = distance_xz(origin[0], origin[1], reference[0], reference[1]);
    speed = (sint32)value < 1501 ? 0 : 220 >> (progress.half_scale & 31);
    if (speed != 0)
    {
        rotate_offset(0, 1000, ((uint16)player->rotation.vx) | (uint32)((uint16)player->rotation.vy) << 16, ((uint16)player->rotation.vz), &offset);
        target_x = offset.vx + (uint32)player->coord.coord.t[0];
        offset.vy = (uint32)offset.vy + (uint32)player->coord.coord.t[1];
        coordinate = actor;
        dx = (sint32)(target_x - coordinate->coord.coord.t[0]) >> 4;
        dz = (sint32)((uint32)offset.vz + (uint32)player->coord.coord.t[2] - ((uint32)coordinate->coord.coord.t[2])) >> 4;
        if ((sint32)speed < dx)
            dx = speed;
        if ((sint32)speed < dz)
            dz = speed;
        coordinate->coord.coord.t[0] = (uint32)coordinate->coord.coord.t[0] + (uint32)dx;
        coordinate = actor;
        coordinate->coord.coord.t[2] = ((uint32)coordinate->coord.coord.t[2]) + (uint32)dz;
    }
    origin[0] = actor->coord.coord.t[0];
    origin[1] = actor->coord.coord.t[2];
    reference[0] = actor->coord.coord.t[0];
    reference[1] = (uint32)actor->coord.coord.t[2] + 10000;
    point[0] = player->coord.coord.t[0];
    point[1] = player->coord.coord.t[2];
    angle = 2048 - angle_between_directions(origin, reference, point);
    if (angle_within(actor->rotation.vy, angle, 64) == 0)
    {
        direction = turn_direction(actor->rotation.vy, angle);
        actor->rotation.vy = (sint16)((uint32)((uint16)actor->rotation.vy) + (direction << 6));
    }
    sync_actor_collisions(1);
    sync_actor_collision(script_save.info[INFO_ACTOR], 0);
    coordinate = actor;
    if (position_blocked(coordinate->coord.coord.t[0], coordinate->coord.coord.t[2], object, object + actor_collision_base - 1) == 1)
    {
        actor->coord.coord.t[0] = original_x;
        actor->coord.coord.t[2] = original_z;
        update_model_matrix(actor);
    }
    sync_actor_collisions(0);
}

static uint32 steer_at_obstacle(uint32 object, uint32 distance, uint32 steering, uint32 *output_owner)
{
    uint32 event, owner, hit_index;
    uint32 left_x, left_z, right_x, right_z, turn;
    VECTOR offset;
    MODEL *actor;
    FUNCTION_MARKER(0x8001D0B0, "SLUS_004.64");
    actor = &scene_models[object];
    *output_owner = 0;
    rotate_offset(0, distance & 0xFFFF, ((uint16)actor->rotation.vx) | (uint32)((uint16)actor->rotation.vy) << 16, ((uint16)actor->rotation.vz), &offset);
    if (probe_collision((sint32)((uint32)offset.vx + ((uint32)actor->coord.coord.t[0])), (sint32)((uint32)offset.vz + ((uint32)actor->coord.coord.t[2])), 650, &event, &owner, &hit_index, 0xFFFFFFFF, script_save.info[INFO_ACTOR]) == 0)
    {
        *output_owner = owner;
        return 0;
    }
    if (steering == 0)
        return 1;
    rotate_offset(0, distance & 0xFFFF, ((uint16)actor->rotation.vx) | (uint32)((uint16)actor->rotation.vy - 800 & 0xFFFF) << 16, ((uint16)actor->rotation.vz), &offset);
    left_x = offset.vx;
    left_z = offset.vz;
    rotate_offset(0, distance & 0xFFFF, ((uint16)actor->rotation.vx) | (uint32)((uint16)actor->rotation.vy + 800 & 0xFFFF) << 16, ((uint16)actor->rotation.vz), &offset);
    right_x = offset.vx;
    right_z = offset.vz;
    if (probe_collision((sint32)(left_x + actor->coord.coord.t[0]), (sint32)(left_z + actor->coord.coord.t[2]), 650, &event, &owner, &hit_index, 0xFFFFFFFF, script_save.info[INFO_ACTOR]) == 0)
    {
        turn = (uint16)actor->rotation.vy - 60;
    }
    else
    {
        if (probe_collision((sint32)(right_x + actor->coord.coord.t[0]), (sint32)(right_z + actor->coord.coord.t[2]), 650, &event, &owner, &hit_index, 0xFFFFFFFF, script_save.info[INFO_ACTOR]) != 0)
            return 1;
        turn = (uint16)actor->rotation.vy + 60;
    }
    actor->rotation.vy = (sint16)turn;
    actor->coord.flg = 0;
    update_model_matrix(actor);
    *output_owner = owner;
    return 1;
}

static uint32 forward_collision_owner(uint32 object, uint32 distance, uint32 ignored_index, uint32 *hit_index)
{
    uint32 radius, event, owner;
    VECTOR offset;
    MODEL *actor;
    FUNCTION_MARKER(0x8001D88C, "SLUS_004.64");
    actor = &scene_models[object];
    radius = progress.half_scale == 0 ? 650 : 325;
    rotate_offset(0, distance & 0xFFFF, ((uint16)actor->rotation.vx) | (uint32)((uint16)actor->rotation.vy) << 16, ((uint16)actor->rotation.vz), &offset);
    probe_collision((sint32)((uint32)offset.vx + ((uint32)actor->coord.coord.t[0])), (sint32)((uint32)offset.vz + ((uint32)actor->coord.coord.t[2])), (sint32)radius, &event, &owner, hit_index, ignored_index, script_save.info[INFO_ACTOR]);
    return owner;
}

static uint32 forward_collision(uint32 object, uint32 distance, uint32 ignored_index)
{
    uint32 radius, event, owner, hit_index;
    VECTOR offset;
    MODEL *actor;
    FUNCTION_MARKER(0x8001D9E4, "SLUS_004.64");
    actor = &scene_models[object];
    radius = progress.half_scale == 0 ? 650 : 325;
    rotate_offset(0, distance & 0xFFFF, ((uint16)actor->rotation.vx) | (uint32)((uint16)actor->rotation.vy) << 16, ((uint16)actor->rotation.vz), &offset);
    return probe_collision((sint32)((uint32)offset.vx + ((uint32)actor->coord.coord.t[0])), (sint32)((uint32)offset.vz + ((uint32)actor->coord.coord.t[2])), (sint32)radius, &event, &owner, &hit_index, ignored_index, script_save.info[INFO_ACTOR]);
}

uint32 move_actor(uint32 object, uint32 collision, uint32 x, uint32 y, uint32 z, uint32 action)
{
    uint32 distance, result = 1, output_owner, owner, hit_index, blocked;
    uint32 axis, delta, value, moved;
    uint32 original[3], original_other[3], step[3];
    VECTOR offset;
    MODEL *actor, *coordinate;
    FUNCTION_MARKER(0x80019E24, "SLUS_004.64");
    push_sound = 0;
    distance = 0 - z;
    actor = &scene_models[object];
    if (action - 16 < 2 || action - 18 < 2 || action == 20)
        collision = 0;
    else
        push_sound = 0;
    if (progress.half_scale != 0)
    {
        x = (sint32)x >> 1;
        y = (sint32)y >> 1;
        distance = (sint32)distance >> 1;
    }
    if (x != 0 || distance != 0)
    {
        if (steer_at_obstacle(object, distance, collision, &output_owner) == 0)
        {
            move_relative(object, 0, 0, distance);
            result = 1;
        }
        else
        {
            if (action - 17 < 2)
            {
                /* The preceding call preserves the caller's movement result in the reused index slot */
                hit_index = result;
                owner = forward_collision_owner(object, distance, 0xFFFFFFFF, &hit_index);
                blocked = forward_collision(object, distance, hit_index);
                if (blocked == 0 && owner != 0 && world.objects[owner].push_flags != 0)
                {
                    coordinate = actor;
                    original[0] = coordinate->coord.coord.t[0];
                    original[1] = coordinate->coord.coord.t[1];
                    original[2] = coordinate->coord.coord.t[2];
                    coordinate = &scene_models[owner];
                    original_other[0] = coordinate->coord.coord.t[0];
                    original_other[1] = coordinate->coord.coord.t[1];
                    original_other[2] = coordinate->coord.coord.t[2];
                    rotate_offset(0, distance & 0xFFFF, ((uint16)actor->rotation.vx) | (uint32)((uint16)actor->rotation.vy) << 16, ((uint16)actor->rotation.vz), &offset);
                    step[0] = offset.vx;
                    step[1] = offset.vy;
                    step[2] = offset.vz;
                    moved = 0;
                    for (axis = 0; axis < 3; ++axis)
                    {
                        if ((world.objects[owner].push_flags >> axis & 1) != 0)
                        {
                            coordinate = &scene_models[owner];
                            delta = step[axis];
                            value = coordinate->coord.coord.t[axis];
                            coordinate->coord.coord.t[axis] = value + delta;
                            coordinate = actor;
                            value = coordinate->coord.coord.t[axis];
                            moved = 1;
                            coordinate->coord.coord.t[axis] = value + delta;
                        }
                    }
                    if (test_moved_collision(hit_index, 0, 0, &output_owner, 0xFFFFFFFF, object) == 1)
                    {
                        for (axis = 0; axis < 3; ++axis)
                        {
                            coordinate = &scene_models[owner];
                            if (axis == 2)
                                moved = 0;
                            coordinate->coord.coord.t[axis] = original_other[axis];
                        }
                    }
                    if (forward_collision(object, 0, 0xFFFFFFFF) == 1)
                    {
                        for (axis = 0; axis < 3; ++axis)
                        {
                            actor->coord.coord.t[axis] = original[axis];
                        }
                    }
                    value = 0;
                    if (moved != 0)
                        value = world.objects[owner].push_result;
                    push_sound = value;
                    if (moved != 0)
                        update_model_matrix(&scene_models[owner]);
                }
                push_owner = owner;
            }
            result = 0;
        }
    }
    actor->coord.flg = 0;
    update_model_matrix(actor);
    return result;
}

uint32 find_free_position(uint32 actor, uint32 object, uint32 *output_x, uint32 *output_z, uint32 distance, uint32 order)
{
    static const uint8 direction_order[8][8] = {
        {6, 4, 5, 3, 2, 1, 7, 0},
        {4, 5, 3, 6, 2, 7, 1, 0},
        {0, 7, 1, 6, 2, 5, 3, 4},
        {6, 7, 5, 0, 4, 1, 3, 2},
        {2, 1, 3, 0, 4, 7, 5, 6},
        {0, 4, 2, 6, 1, 3, 5, 7},
        {7, 1, 5, 3, 0, 6, 4, 2},
        {4, 5, 3, 6, 2, 7, 1, 0},
    };
    static const sint8 x_direction[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const sint8 z_direction[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    uint32 rotation_x, rotation_y, rotation_z, trial, direction;
    uint32 x, z;
    VECTOR offset;
    MODEL *entry;
    FUNCTION_MARKER(0x8002A60C, "SLUS_004.64");
    entry = &scene_models[actor];
    rotation_x = (uint16)entry->rotation.vx;
    rotation_y = (uint16)entry->rotation.vy;
    rotation_z = (uint16)entry->rotation.vz;
    for (trial = 0; trial < 8; ++trial)
    {
        direction = direction_order[order][trial];
        rotate_offset((uint16)(distance * x_direction[direction]), (uint16)(distance * z_direction[direction]), rotation_x | rotation_y << 16, rotation_z, &offset);
        x = entry->coord.coord.t[0];
        z = entry->coord.coord.t[2];
        x += offset.vx;
        z += offset.vz;
        if (position_blocked(x, z, object, object + actor_collision_base - 1) == 0)
        {
            *output_x = x;
            *output_z = z;
            return 0;
        }
    }
    *output_x = 0;
    *output_z = 0;
    return 1;
}

uint32 angle_between_directions(const uint32 *origin, const uint32 *reference, const uint32 *point)
{
    uint32 x;
    uint32 z;
    uint32 point_x;
    uint32 point_z;
    uint32 ref_angle;
    FUNCTION_MARKER(0x80036644, "SLUS_004.64");
    x = origin[0];
    z = origin[1];
    point_x = point[0];
    point_z = point[1];
    ref_angle = ratan2((sint32)(reference[0] - x), (sint32)(reference[1] - z));
    return ref_angle - ratan2((sint32)(point_x - x), (sint32)(point_z - z));
}

uint32 distance_xz(uint32 x0, uint32 z0, uint32 x1, uint32 z1)
{
    uint32 dx;
    uint32 dz;
    uint32 square;
    FUNCTION_MARKER(0x800367F4, "SLUS_004.64");
    dx = x1 - x0;
    dz = z1 - z0;
    square = dx * dx + dz * dz;
    if ((sint32)square <= 0)
        return 0;
    return SquareRoot0((sint32)square);
}

uint32 angle_within(uint32 angle0, uint32 angle1, uint32 tolerance)
{
    uint32 difference;
    uint32 result;
    FUNCTION_MARKER(0x8002A4A4, "SLUS_004.64");
    wrap_angle(&angle0);
    wrap_angle(&angle1);
    difference = angle1 - angle0;
    wrap_angle(&difference);
    result = (sint32)tolerance >= (sint32)difference;
    if ((sint32)difference >= (sint32)(4096 - tolerance))
        return 1;
    return result;
}

sint32 turn_direction(uint32 angle0, uint32 angle1)
{
    uint32 difference;
    FUNCTION_MARKER(0x8002A570, "SLUS_004.64");
    wrap_angle(&angle0);
    wrap_angle(&angle1);
    difference = angle1 - angle0;
    wrap_angle(&difference);
    return (sint32)difference < 2049 ? 1 : -1;
}

static uint32 wrap_angle(uint32 *angle)
{
    uint32 value;
    uint32 result;
    FUNCTION_MARKER(0x8002A520, "SLUS_004.64");
    value = *angle;
    result = value - 4096;
    if ((sint32)value >= 4097)
    {
        do
        {
            *angle = result;
            value = result;
            result = value - 4096;
        } while ((sint32)value >= 4097);
        value = *angle;
    }
    if ((sint32)value < 0)
    {
        do
        {
            result = value + 4096;
            *angle = result;
            value = result;
        } while ((sint32)result < 0);
    }
    return result;
}

uint32 position_blocked(uint32 x, uint32 z, uint32 object, uint32 last_object)
{
    uint32 event;
    uint32 owner;
    uint32 hit_index;
    FUNCTION_MARKER(0x8002A5D0, "SLUS_004.64");
    return probe_collision((sint32)x, (sint32)z, 650, &event, &owner, &hit_index, last_object, object) != 0;
}

static void stop_follower(uint32 object)
{
    uint32 action;
    uint32 active_action;
    FUNCTION_MARKER(0x8002A19C, "SLUS_004.64");
    action = current_action(object);
    active_action = current_action(script_save.info[INFO_ACTOR]);
    switch (action)
    {
        case 0:
            if (active_action != 32 && active_action != 34)
                return;
            set_next_action(object, 31, 1, 0, 0, 0);
            append_action(object, 32, 1, 0, 0, 0);
            repeat_action(object, 32);
            return;
        case 32:
        case 34:
            if (active_action == 32 || active_action == 34)
            {
                set_next_action(object, 32, 1, 0, 0, 0);
                repeat_action(object, 32);
                return;
            }
            set_next_action(object, 33, 1, 0, 0, 0);
            break;
        case 17:
            set_next_action(object, 19, 1, 0, 0, 0);
            break;
        case 18:
            set_next_action(object, 20, 1, 0, 0, 0);
            break;
        case 21:
            set_next_action(object, 0, 1, 0, 0, 0);
            repeat_action(object, 0);
            return;
        case 1:
            set_next_action(object, 2, 1, 0, 0, 90);
            append_action(object, 4, 1, 0, 0, 0);
            break;
        case 2:
            set_next_action(object, 4, 1, 0, 0, 0);
            break;
        case 3:
            set_next_action(object, 5, 1, 0, 0, 0);
            break;
        case 6:
            set_next_action(object, 10, 1, 0, 0, 90);
            append_action(object, 5, 1, 0, 0, 22);
            break;
        case 7:
            set_next_action(object, 11, 1, 0, 0, 90);
            append_action(object, 4, 1, 0, 0, 22);
            break;
        case 8:
            set_next_action(object, 10, 1, 0, 0, 90);
            append_action(object, 4, 1, 0, 0, 45);
            break;
        case 9:
            set_next_action(object, 11, 1, 0, 0, 90);
            append_action(object, 4, 1, 0, 0, 45);
            break;
        default:
            return;
    }
    append_action(object, 0, 1, 0, 0, 0);
    repeat_action(object, 0);
}

static void run_follower(uint32 object)
{
    uint32 action = current_action(object);
    FUNCTION_MARKER(0x80029AB8, "SLUS_004.64");
    current_action(script_save.info[INFO_ACTOR]);
    switch (action)
    {
        case 0:
            start_action(object, 27, 1, 0, 0, 45);
            set_next_action(object, 8, 1, 0, 0, 230);
            append_action(object, 9, 1, 0, 0, 230);
            rewind_actions(object, 1, 9);
            break;
        case 1:
            set_next_action(object, 2, 1, 0, 0, 90);
            append_action(object, 6, 1, 0, 0, 90);
            append_action(object, 8, 1, 0, 0, 230);
            append_action(object, 9, 1, 0, 0, 230);
            rewind_actions(object, 1, 9);
            break;
        case 2:
            set_next_action(object, 6, 1, 0, 0, 90);
            append_action(object, 8, 1, 0, 0, 230);
            append_action(object, 9, 1, 0, 0, 230);
            rewind_actions(object, 1, 9);
            break;
        case 3:
            set_next_action(object, 7, 1, 0, 0, 90);
            append_action(object, 9, 1, 0, 0, 230);
            append_action(object, 8, 1, 0, 0, 230);
            rewind_actions(object, 1, 8);
            break;
        case 36:
            start_action(object, 37, 1, 0, 0, 45);
            set_next_action(object, 2, 1, 0, 0, 90);
            append_action(object, 3, 1, 0, 0, 90);
            repeat_action(object, 3);
            break;
        default:
            break;
    }
}

static void walk_follower(uint32 object)
{
    uint32 action = current_action(object);
    uint32 player_action = current_action(script_save.info[INFO_ACTOR]);
    uint32 walk_action;
    FUNCTION_MARKER(0x80029D00, "SLUS_004.64");
    switch (action)
    {
        case 0:
            if (player_action == 32 || player_action == 34)
            {
                set_next_action(object, 31, 1, 0, 0, 90);
                goto append_attack;
            }
            start_action(object, 1, 1, 0, 0, 90);
            set_next_action(object, 2, 1, 0, 0, 90);
            goto append_third;
        case 1:
            if (player_action == 32 || player_action == 34)
            {
                set_next_action(object, 4, 1, 0, 0, 45);
                goto append_attack_pair;
            }
            if (action_step_z(object) != 0)
                return;
            set_next_action(object, 2, 1, 0, 0, 90);
            goto append_third;
        case 2:
        case 3:
            if (player_action != 32 && player_action != 34)
                return;
            set_next_action(object, action == 2 ? 4 : 5, 1, 0, 0, 90);
            goto append_attack_pair;
        case 4:
        case 5:
            if (player_action == 32 || player_action == 34)
                return;
            set_next_action(object, 1, 1, 0, 0, 90);
            goto append_second_third;
        case 8:
            set_next_action(object, 10, 1, 0, 0, 90);
            append_action(object, 2, 1, 0, 0, 90);
            append_action(object, 3, 1, 0, 0, 90);
            rewind_actions(object, 1, 2);
            return;
        case 9:
            set_next_action(object, 11, 1, 0, 0, 90);
            append_action(object, 3, 1, 0, 0, 90);
            append_action(object, 2, 1, 0, 0, 90);
            rewind_actions(object, 1, 3);
            return;
        case 17:
        case 18:
            walk_action = action == 17 ? 19 : 20;
            goto queue_idle;
        case 21:
            set_next_action(object, 0, 1, 0, 0, 0);
            append_action(object, 1, 1, 0, 0, 90);
            goto append_second_third;
        case 32:
        case 34:
            if (player_action == 32 || player_action == 34)
            {
                start_action(object, 34, 1, 0, 0, 40);
                repeat_action(object, 34);
                return;
            }
            walk_action = 33;
            goto queue_idle;
        case 36:
            start_action(object, 37, 1, 0, 0, 45);
            set_next_action(object, 3, 1, 0, 0, 90);
            append_action(object, 2, 1, 0, 0, 90);
            rewind_actions(object, 1, 2);
            return;
        default:
            return;
    }
queue_idle:
    set_next_action(object, walk_action, 1, 0, 0, 0);
    append_action(object, 0, 1, 0, 0, 0);
    repeat_action(object, 0);
    return;
append_attack_pair:
    append_action(object, 31, 1, 0, 0, 90);
append_attack:
    append_action(object, 34, 1, 0, 0, 90);
    rewind_actions(object, 1, 34);
    return;
append_second_third:
    append_action(object, 2, 1, 0, 0, 90);
append_third:
    append_action(object, 3, 1, 0, 0, 90);
    rewind_actions(object, 1, 3);
}
