#include "functions.h"
#include "hd.h"

static void set_scene_clip(sint32 distance);
static uint32 apply_camera_shake(void);

GsNativeRefView scene_view, item_view;
uint32 look_pitch, look_yaw, camera_height;
uint16 projection_distance = 240;
const uint16 projection_presets[3] = {240, 240, 240};
const uint32 camera_height_step = 100, camera_base_height = (uint32)-1500;
uint32 camera_shake_enabled = 1, camera_shake_y;
static uint32 shake_direction = 1, shake_step = 128, shake_range = 128;
static uint32 previous_camera_mode = 0xFFFFFFFF;
static const uint32 last_camera_mode = 2;

ROOM_CAMERA room_cameras[64] = {
    {0xFFFFFFFF},
};

static struct
{
    uint32 selected;
    uint32 follow_actor;
    uint32 mode;
    uint32 step[6];
    uint32 duration;
} motion = {
    0,
    0,
    0,
    {100, 100, 100, 100, 100, 100},
    100
};

static void camera_approach(uint32 *component, uint32 *speed, uint32 target, sint32 stop_on_equal)
{
    sint32 velocity;
    uint32 value;
    sint32 stop;
    velocity = *speed;
    if (!velocity)
        return;
    value = *component + velocity;
    *component = value;
    if (velocity > 0)
        stop = stop_on_equal ? (sint32)value >= (sint32)target : (sint32)value > (sint32)target;
    else
        stop = stop_on_equal ? (sint32)value <= (sint32)target : (sint32)value < (sint32)target;
    if (stop)
    {
        *component = target;
        *speed = 0;
    }
}

static uint32 apply_camera(uint32 index, uint32 value)
{
    const MODEL *actor;
    uint32 height;
    uint32 result;
    FUNCTION_MARKER(0x8001DB38, "SLUS_004.64");
    actor = &scene_models[script_save.info[INFO_ACTOR]];
    scene_view.coordinates[EYE_X] = room_cameras[index].x;
    height = room_cameras[index].y;
    height += world.floor_height[room_cameras[index].floor];
    scene_view.coordinates[EYE_Y] = height;
    scene_view.coordinates[EYE_Z] = room_cameras[index].z;
    if (value)
    {
        scene_view.coordinates[TARGET_X] = actor->coord.coord.t[0];
        scene_view.coordinates[TARGET_Y] = actor->coord.coord.t[1];
        result = actor->coord.coord.t[2];
    }
    else
    {
        scene_view.coordinates[TARGET_X] = room_cameras[index].target_x;
        height = room_cameras[index].target_y;
        height += world.floor_height[room_cameras[index].floor];
        scene_view.coordinates[TARGET_Y] = height;
        result = room_cameras[index].target_z;
    }
    scene_view.coordinates[TARGET_Z] = result;
    return result;
}

uint32 select_room_camera(void)
{
    const MODEL *owner;
    uint32 index;
    uint32 mode;
    sint32 chosen = -1;
    sint32 priority = -1;
    sint32 candidate;
    FUNCTION_MARKER(0x8001DC98, "SLUS_004.64");
    owner = &scene_models[script_save.info[INFO_ACTOR]];
    if (room_cameras[0].active == 0xFFFFFFFF)
        return 0xFFFFFFFF;
    mode = world.current_floor;
    index = 0;
    do
    {
        if (room_cameras[index].active && mode == room_cameras[index].floor)
        {
            candidate = room_cameras[index].min_x;
            if (owner->coord.coord.t[0] >= candidate && (sint32)room_cameras[index].max_x >= owner->coord.coord.t[0])
            {
                candidate = room_cameras[index].min_z;
                if (owner->coord.coord.t[2] >= candidate && (sint32)room_cameras[index].max_z >= owner->coord.coord.t[2])
                {
                    candidate = room_cameras[index].priority;
                    if (priority < candidate)
                    {
                        priority = candidate;
                        chosen = index;
                    }
                }
            }
        }
        ++index;
    } while (room_cameras[index].active != 0xFFFFFFFF);
    if (chosen == -1)
        return 0xFFFFFFFF;
    static sint32 last_camera = -1;
    if (chosen != last_camera)
        hd_reset();
    last_camera = chosen;
    return apply_camera(chosen, room_cameras[chosen].follow_actor);
}

sint32 normalize_camera_bounds(void)
{
    sint32 result;
    sint32 count;
    uint32 index;
    sint32 lower_bound;
    sint32 upper_bound;
    FUNCTION_MARKER(0x80020730, "SLUS_004.64");
    result = world.camera_count;
    if (result <= 0)
        return result;
    count = world.camera_count;
    index = 0;
    do
    {
        result = room_cameras[index].active;
        if (result == -1)
            return result;
        lower_bound = room_cameras[index].min_x;
        upper_bound = room_cameras[index].max_x;
        if (upper_bound < lower_bound)
        {
            room_cameras[index].min_x = upper_bound;
            room_cameras[index].max_x = lower_bound;
        }
        lower_bound = room_cameras[index].min_z;
        upper_bound = room_cameras[index].max_z;
        if (upper_bound < lower_bound)
        {
            room_cameras[index].min_z = upper_bound;
            room_cameras[index].max_z = lower_bound;
        }
        ++index;
        result = (sint32)index < count;
    } while (result);
    return result;
}

uint32 start_camera_move(uint32 camera, uint32 mode, uint32 parameter, uint32 duration)
{
    uint32 floor, index, divisor, first_step, step, value;
    uint32 target[6];
    FUNCTION_MARKER(0x8001DE3C, "SLUS_004.64");
    if (camera >= 64 && !(mode == 0 && camera == 0xFFFFFFFF))
        return 0;
    progress.camera_mode = 3;
    motion.mode = mode;
    if (motion.selected != camera)
        hd_reset();
    motion.selected = camera;
    motion.duration = duration;
    motion.follow_actor = parameter;
    if (mode == 0)
        return 3;
    if ((sint32)mode < 0)
        return 1;
    if (mode >= 3)
        return 0;
    if (duration == 0)
        motion.duration = 1;
    index = room_cameras[motion.selected].floor;
    target[0] = room_cameras[motion.selected].x;
    target[1] = room_cameras[motion.selected].y;
    floor = world.floor_height[index];
    target[2] = room_cameras[motion.selected].z;
    target[3] = room_cameras[motion.selected].target_x;
    target[4] = room_cameras[motion.selected].target_y;
    target[5] = room_cameras[motion.selected].target_z;
    target[1] += floor;
    target[4] += floor;
    value = scene_view.coordinates[EYE_X];
    divisor = motion.duration;
    first_step = geometry_divide(target[0] - value, divisor);
    for (index = 1; index < 6; ++index)
    {
        value = scene_view.coordinates[index];
        step = geometry_divide(target[index] - value, divisor);
        if (index < 5)
            motion.step[index] = step;
    }
    motion.step[0] = first_step;
    motion.step[5] = step;
    if (first_step == 0)
        scene_view.coordinates[EYE_X] = target[0];
    for (index = 1; index < 6; ++index)
    {
        value = motion.step[index];
        if (value == 0)
            scene_view.coordinates[index] = target[index];
    }
    return value;
}

uint32 camera_moving(void)
{
    uint32 mode, height, x, y, z, target_x, target_y, target_z;
    FUNCTION_MARKER(0x8001E124, "SLUS_004.64");
    mode = motion.mode;
    if (mode == 0)
        return 0;
    if (mode == 2)
    {
        if (motion.step[0] != 0 || motion.step[1] != 0)
            return 1;
        return motion.step[2] != 0;
    }
    if (mode != 1)
        return (sint32)mode < 2 ? 1 : 2;
    x = room_cameras[motion.selected].x;
    y = room_cameras[motion.selected].y;
    z = room_cameras[motion.selected].z;
    target_x = room_cameras[motion.selected].target_x;
    height = world.floor_height[room_cameras[motion.selected].floor];
    target_y = room_cameras[motion.selected].target_y;
    target_z = room_cameras[motion.selected].target_z;
    y += height;
    target_y += height;
    x -= scene_view.coordinates[EYE_X];
    y -= scene_view.coordinates[EYE_Y];
    z -= scene_view.coordinates[EYE_Z];
    target_x -= scene_view.coordinates[TARGET_X];
    target_y -= scene_view.coordinates[TARGET_Y];
    target_z -= scene_view.coordinates[TARGET_Z];
    if (motion.follow_actor != 0)
    {
        target_x = 0;
        target_y = 0;
        target_z = 0;
    }
    return (sint32)x >> 4 != 0 || (sint32)y >> 4 != 0 || (sint32)z >> 4 != 0 || (sint32)target_x >> 4 != 0 || (sint32)target_y >> 4 != 0 || (sint32)target_z >> 4 != 0;
}

static void update_camera_move(void)
{
    const MODEL *actor;
    sint32 mode;
    uint32 level;
    uint32 height;
    uint32 camera_x;
    uint32 camera_y;
    uint32 camera_z;
    uint32 target_x;
    uint32 target_y;
    uint32 target_z;
    uint32 value;
    uint32 next;
    FUNCTION_MARKER(0x8001E2F0, "SLUS_004.64");
    actor = &scene_models[script_save.info[INFO_ACTOR]];
    mode = motion.mode;
    scene_view.super = NULL;
    if (mode == 0)
    {
        value = motion.selected;
        if (value != 0xFFFFFFFF)
            apply_camera(value, motion.follow_actor);
        return;
    }
    if (mode != 1 && mode != 2)
        return;
    level = room_cameras[motion.selected].floor;
    camera_x = room_cameras[motion.selected].x;
    if (mode == 1)
    {
        camera_y = room_cameras[motion.selected].y;
        height = world.floor_height[level];
        camera_z = room_cameras[motion.selected].z;
        target_x = room_cameras[motion.selected].target_x;
        target_y = room_cameras[motion.selected].target_y;
        target_z = room_cameras[motion.selected].target_z;
        camera_y += height;
        target_y += height;
        value = scene_view.coordinates[EYE_X];
        next = value + ((sint32)(camera_x - value) >> 4);
        value = scene_view.coordinates[EYE_Y];
        scene_view.coordinates[EYE_X] = next;
        next = value + ((sint32)(camera_y - value) >> 4);
        value = scene_view.coordinates[EYE_Z];
        scene_view.coordinates[EYE_Y] = next;
        scene_view.coordinates[EYE_Z] = value + ((sint32)(camera_z - value) >> 4);
        if (motion.follow_actor)
        {
            scene_view.coordinates[TARGET_X] = actor->coord.coord.t[0];
            scene_view.coordinates[TARGET_Y] = actor->coord.coord.t[1];
            scene_view.coordinates[TARGET_Z] = actor->coord.coord.t[2];
        }
        else
        {
            value = scene_view.coordinates[TARGET_X];
            next = value + ((sint32)(target_x - value) >> 4);
            value = scene_view.coordinates[TARGET_Y];
            scene_view.coordinates[TARGET_X] = next;
            next = value + ((sint32)(target_y - value) >> 4);
            value = scene_view.coordinates[TARGET_Z];
            scene_view.coordinates[TARGET_Y] = next;
            scene_view.coordinates[TARGET_Z] = value + ((sint32)(target_z - value) >> 4);
        }
        return;
    }
    height = world.floor_height[level];
    camera_y = room_cameras[motion.selected].y;
    camera_z = room_cameras[motion.selected].z;
    target_y = room_cameras[motion.selected].target_y;
    target_x = room_cameras[motion.selected].target_x;
    target_z = room_cameras[motion.selected].target_z;
    target_y += height;
    camera_y += height;
    camera_approach(&scene_view.coordinates[EYE_X], &motion.step[0], camera_x, 1);
    camera_approach(&scene_view.coordinates[EYE_Y], &motion.step[1], camera_y, 1);
    camera_approach(&scene_view.coordinates[EYE_Z], &motion.step[2], camera_z, 1);
    if (motion.follow_actor)
    {
        scene_view.coordinates[TARGET_X] = actor->coord.coord.t[0];
        scene_view.coordinates[TARGET_Y] = actor->coord.coord.t[1];
        scene_view.coordinates[TARGET_Z] = actor->coord.coord.t[2];
    }
    else
    {
        camera_approach(&scene_view.coordinates[TARGET_X], &motion.step[3], target_x, 1);
        /* original target Y clamps negative motion only after passing */
        value = (sint32)motion.step[4];
        if (value)
        {
            next = scene_view.coordinates[TARGET_Y] + value;
            scene_view.coordinates[TARGET_Y] = next;
            if ((sint32)value > 0 && (sint32)next >= (sint32)target_y || (sint32)value < 0 && (sint32)next < (sint32)target_y)
            {
                scene_view.coordinates[TARGET_Y] = target_y;
                motion.step[4] = 0;
            }
        }
        camera_approach(&scene_view.coordinates[TARGET_Z], &motion.step[5], target_z, 0);
    }
}

static void camera_offset(const MODEL *actor, uint16 y, sint16 z, VECTOR *output)
{
    /* SVECTOR padding has no arithmetic meaning in RotMatrix or RotTrans */
    rotate_offset((uint32)y << 16, (uint16)z, ((uint16)actor->rotation.vx) | (uint32)((uint16)actor->rotation.vy) << 16, ((uint16)actor->rotation.vz), output);
    output->vx = (uint32)output->vx + (uint32)actor->coord.coord.t[0];
    output->vy = (uint32)output->vy + (uint32)actor->coord.coord.t[1];
    output->vz = (uint32)output->vz + (uint32)actor->coord.coord.t[2];
}

sint32 refresh_camera(void)
{
    FUNCTION_MARKER(0x80014FFC, "SLUS_004.64");
    if (progress.camera_mode == 2)
        previous_camera_mode = 0;
    else if (progress.camera_mode == 0)
        previous_camera_mode = 1;
    else if (progress.camera_mode == 1)
        previous_camera_mode = 2;
    return update_camera();
}

sint32 update_camera(void)
{
    const MODEL *actor;
    uint32 mode;
    uint32 selected;
    uint32 value;
    uint32 z;
    uint32 camera_y;
    uint32 delta;
    uint32 shift;
    uint32 action;
    uint32 target_offset;
    uint32 result;
    uint16 offset_y;
    uint32 crouch_offset;
    VECTOR offset;
    FUNCTION_MARKER(0x80015100, "SLUS_004.64");
    actor = &scene_models[script_save.info[INFO_ACTOR]];
    if (!progress.camera_locked)
    {
        mode = progress.camera_mode;
        if (mode == 0 || mode == 3)
        {
            selected = script_save.info[INFO_ACTOR];
            actor_first_part[selected] = 1;
            value = progress.camera_mode;
            scene_view.super = NULL;
            previous_camera_mode = value;
            if (mode == 0)
                select_room_camera();
            else
                update_camera_move();
            look_pitch = 0;
            look_yaw = 0;
        }
        else if (mode == 1)
        {
            selected = script_save.info[INFO_ACTOR];
            actor_first_part[selected] = 1;
            previous_camera_mode = progress.camera_mode;
            crouch_offset = progress.half_scale ? 850 : 0;
            offset_y = (uint16)camera_height;
            offset_y = (uint16)((uint16)camera_base_height + offset_y);
            camera_offset(actor, offset_y, 3000, &offset);
            action = segment_blocked(scene_view.coordinates[EYE_X], scene_view.coordinates[EYE_Z], offset.vx, offset.vz);
            if (action != 1)
            {
                action = segment_blocked(actor->coord.coord.t[0], actor->coord.coord.t[2], offset.vx, offset.vz);
            }
            if (action == 1)
            {
                camera_offset(actor, offset_y, -3000, &offset);
                if (segment_blocked(actor->coord.coord.t[0], actor->coord.coord.t[2], offset.vx, offset.vz) == 1)
                    camera_offset(actor, (uint16)((uint16)camera_height - 1500), 3000, &offset);
            }
            scene_view.super = NULL;
            shift = progress.half_scale ? 5 : 4;
            value = scene_view.coordinates[EYE_X];
            delta = (sint32)(offset.vx - value) >> shift;
            scene_view.coordinates[EYE_X] = value + delta;
            value = scene_view.coordinates[EYE_Y];
            delta = (sint32)(offset.vy - value) >> shift;
            scene_view.coordinates[EYE_Y] = value + delta;
            value = scene_view.coordinates[EYE_Z];
            delta = (sint32)(offset.vz - value) >> shift;
            scene_view.coordinates[EYE_Z] = value + delta;
            action = current_action(script_save.info[INFO_ACTOR]);
            target_offset = 0;
            if ((action == 32 || action == 34) && !battle_active)
                target_offset = 1200;
            if (progress.half_scale)
                target_offset >>= 1;
            scene_view.coordinates[TARGET_X] = actor->coord.coord.t[0];
            camera_y = (uint32)actor->coord.coord.t[1] - 1000 + crouch_offset + target_offset;
            scene_view.coordinates[TARGET_Y] = camera_y;
            scene_view.coordinates[TARGET_Z] = actor->coord.coord.t[2];
            if (script_save.info[INFO_ACTOR] == 3)
                scene_view.coordinates[TARGET_Y] = camera_y + 2000;
            look_pitch = 0;
            look_yaw = 0;
        }
        else if (mode == 2)
        {
            selected = script_save.info[INFO_ACTOR];
            if (selected != 3 && battle_active)
                actor_first_part[script_save.info[INFO_ACTOR]] = 3;
            else
            {
                if (selected != 3)
                    selected = script_save.info[INFO_ACTOR];
                set_actor_collision_mask(selected, 1);
                actor_first_part[script_save.info[INFO_ACTOR]] = 0;
            }
            z = battle_active ? 300 : 500;
            shift = progress.half_scale;
            previous_camera_mode = progress.camera_mode;
            crouch_offset = shift ? (uint32)-150 : (uint32)-550;
            scene_view.coordinates[EYE_X] = 0;
            delta = progress.model_y_offset;
            shift = progress.half_scale;
            scene_view.coordinates[EYE_Z] = z;
            scene_view.coordinates[TARGET_X] = 0;
            camera_y = crouch_offset - ((sint32)(delta << 1) >> (shift & 31));
            scene_view.coordinates[EYE_Y] = camera_y;
            scene_view.coordinates[TARGET_Y] = camera_y;
            scene_view.coordinates[TARGET_Z] = z - 5000;
            if (shift)
            {
                scene_view.coordinates[EYE_Z] = z >> 1;
                scene_view.coordinates[TARGET_Z] = (sint32)(z - 5000) >> 1;
            }
            selected = script_save.info[INFO_ACTOR];
            if (selected == 3)
            {
                scene_view.super = &actor_models[3].parts[4].coord;
                scene_view.coordinates[EYE_Y] -= 800;
                scene_view.coordinates[TARGET_Y] -= 800;
            }
            else
            {
                selected = script_save.info[INFO_ACTOR];
                scene_view.super = &actor_models[selected].parts[0].coord;
            }
            scene_view.roll = 0;
            rotate_offset(0, (uint16)-10000, ((uint16)look_pitch) | (uint32)((uint16)look_yaw) << 16, 0, &offset);
            scene_view.coordinates[TARGET_X] = offset.vx;
            scene_view.coordinates[TARGET_Y] = offset.vy;
            scene_view.coordinates[TARGET_Z] = offset.vz;
        }
    }
    apply_camera_shake();
    result = 360 * script_save.info[8];
    scene_view.roll = result;
    return (sint32)result;
}

void init_views(void)
{
    FUNCTION_MARKER(0x8001AAFC, "SLUS_004.64");
    projection_distance = projection_presets[0];
    set_projection_distance(projection_distance);
    scene_view.coordinates[EYE_X] = 0;
    scene_view.coordinates[EYE_Y] = -5000;
    scene_view.coordinates[EYE_Z] = -10000;
    scene_view.coordinates[TARGET_X] = 0;
    scene_view.coordinates[TARGET_Y] = 0;
    scene_view.coordinates[TARGET_Z] = 0;
    scene_view.roll = 0;
    scene_view.super = NULL;
    GsSetRefView2Native(&scene_view);
    memset(&item_view, 0, sizeof(item_view));
    GsSetRefView2Native(&item_view);
    set_scene_clip(-2000);
}

void set_projection_distance(uint32 value)
{
    FUNCTION_MARKER(0x80047DEC, "SLUS_004.64");
    SetGeomScreen((sint32)value);
}

static void set_scene_clip(sint32 distance)
{
    FUNCTION_MARKER(0x8004E4BC, "SLUS_004.64");
    gs_set_clip_distance(distance);
}

void apply_projection(void)
{
    uint32 value;
    FUNCTION_MARKER(0x80015064, "SLUS_004.64");
    switch ((progress.camera_mode))
    {
        case 0:
        case 3:
            value = projection_presets[0];
            break;
        case 1:
            value = projection_presets[1];
            break;
        case 2:
            value = projection_presets[2];
            break;
        default:
            return;
    }
    projection_distance = (uint16)value;
    set_projection_distance(projection_distance);
}

static uint32 advance_camera_mode(uint32 advance)
{
    uint32 previous;
    uint32 limit;
    uint32 mode;
    FUNCTION_MARKER(0x80014F38, "SLUS_004.64");
    previous = progress.camera_mode;
    if (advance != 0)
    {
        limit = last_camera_mode;
        do
        {
            mode = progress.camera_mode + 1;
            progress.camera_mode = mode;
            if ((sint32)limit < (sint32)mode)
                progress.camera_mode = 0;
            mode = progress.camera_mode;
        } while (progress.camera_enabled[mode] == 0);
    }
    if (previous == progress.camera_mode)
    {
        reset_messages();
        queue_message(1025, 0, 60);
        start_messages();
        return 0;
    }
    update_camera();
    return 1;
}

void switch_camera_mode(uint32 advance)
{
    FUNCTION_MARKER(0x80014EF8, "SLUS_004.64");
    if (advance_camera_mode(advance) == 1)
    {
        script_save.info[7] = progress.camera_mode;
    }
}

void advance_camera_shake(void)
{
    sint32 direction;
    uint32 position;
    FUNCTION_MARKER(0x80015984, "SLUS_004.64");
    if (!camera_shake_enabled)
        return;
    direction = shake_direction;
    position = camera_shake_y;
    position += shake_step * direction;
    camera_shake_y = position;
    if (direction > 0)
    {
        if ((sint32)position > (sint32)shake_range >> 1)
            shake_direction = 0xFFFFFFFF;
    }
    else
    {
        if ((sint32)camera_shake_y < (sint32)(0 - (uint32)((sint32)shake_range >> 1)))
            shake_direction = 1;
    }
}

void set_camera_shake(uint32 enabled, uint32 amplitude, uint32 step)
{
    FUNCTION_MARKER(0x8001596C, "SLUS_004.64");
    camera_shake_enabled = enabled;
    shake_range = amplitude;
    shake_step = step;
    camera_shake_y = 0;
}

static uint32 apply_camera_shake(void)
{
    uint32 result;
    uint32 delta;
    FUNCTION_MARKER(0x80015A0C, "SLUS_004.64");
    result = camera_shake_enabled;
    if (result)
    {
        result = scene_view.coordinates[EYE_Y];
        delta = camera_shake_y;
        scene_view.coordinates[EYE_Y] = result + delta;
        result = scene_view.coordinates[TARGET_Y] + delta;
        scene_view.coordinates[TARGET_Y] = result;
    }
    return result;
}

uint32 camera_angles(uint32 *pitch, uint32 *yaw, uint32 *roll)
{
    uint32 origin[2];
    uint32 reference[2];
    uint32 point[2];
    uint32 horizontal;
    uint32 result;
    FUNCTION_MARKER(0x80020D74, "SLUS_004.64");
    origin[0] = scene_view.coordinates[EYE_X];
    reference[0] = origin[0];
    origin[1] = scene_view.coordinates[EYE_Z];
    reference[1] = origin[1] + 10000;
    point[0] = scene_view.coordinates[TARGET_X];
    point[1] = scene_view.coordinates[TARGET_Z];
    *yaw = 0 - angle_between_directions(origin, reference, point);
    horizontal = distance_xz(origin[0], origin[1], point[0], point[1]);
    origin[0] = 0;
    origin[1] = 0;
    reference[0] = 0;
    reference[1] = 10000;
    point[0] = scene_view.coordinates[TARGET_Y] - scene_view.coordinates[EYE_Y];
    point[1] = horizontal;
    *pitch = angle_between_directions(origin, reference, point);
    result = scene_view.roll;
    *roll = result;
    return result;
}

void attach_camera(uint32 object, uint32 part)
{
    GsCOORDINATE2 *coordinate;
    FUNCTION_MARKER(0x80034C88, "SLUS_004.64");
    if (object == 0)
    {
        scene_view.super = NULL;
        return;
    }
    XASSERT(object < 64 && (object >= 8 || part == 0xFFFFFFFF || part < 35));
    if ((sint32)object >= 8 || part == 0xFFFFFFFF)
        coordinate = &scene_models[object].coord;
    else
        coordinate = &actor_models[object].parts[part].coord;
    scene_view.super = coordinate;
}

void set_camera_eye(uint32 x, uint32 y, uint32 z)
{
    FUNCTION_MARKER(0x80034D04, "SLUS_004.64");
    scene_view.coordinates[EYE_X] = x;
    scene_view.coordinates[EYE_Y] = y;
    scene_view.coordinates[EYE_Z] = z;
}

uint32 get_camera_eye(uint32 *x, uint32 *y, uint32 *z)
{
    uint32 value;
    FUNCTION_MARKER(0x80034D1C, "SLUS_004.64");
    value = scene_view.coordinates[EYE_X];
    *x = value;
    value = scene_view.coordinates[EYE_Y];
    *y = value;
    value = scene_view.coordinates[EYE_Z];
    *z = value;
    return value;
}

void set_camera_target(uint32 x, uint32 y, uint32 z)
{
    FUNCTION_MARKER(0x80034D48, "SLUS_004.64");
    scene_view.coordinates[TARGET_X] = x;
    scene_view.coordinates[TARGET_Y] = y;
    scene_view.coordinates[TARGET_Z] = z;
}

uint32 get_camera_target(uint32 *x, uint32 *y, uint32 *z)
{
    uint32 value;
    FUNCTION_MARKER(0x80034D60, "SLUS_004.64");
    value = scene_view.coordinates[TARGET_X];
    *x = value;
    value = scene_view.coordinates[TARGET_Y];
    *y = value;
    value = scene_view.coordinates[TARGET_Z];
    *z = value;
    return value;
}

void set_camera_mode(uint32 value)
{
    FUNCTION_MARKER(0x80034C78, "SLUS_004.64");
    progress.camera_mode = value;
}

void rotate_offset(uint32 input_xy, uint32 input_z, uint32 rotation_xy, uint32 rotation_z, VECTOR *output)
{
    SVECTOR input;
    SVECTOR rotation;
    MATRIX matrix = {0};
    sint32 flags;
    FUNCTION_MARKER(0x800366A8, "SLUS_004.64");
    input.vx = (sint16)input_xy;
    input.vy = (sint16)(input_xy >> 16);
    input.vz = (sint16)input_z;
    input.pad = (sint16)(input_z >> 16);
    rotation.vx = (sint16)rotation_xy;
    rotation.vy = (sint16)(rotation_xy >> 16);
    rotation.vz = (sint16)rotation_z;
    rotation.pad = (sint16)(rotation_z >> 16);
    RotMatrix(&rotation, &matrix);
    SetRotMatrix(&matrix);
    SetTransMatrix(&matrix);
    RotTrans(&input, output, &flags);
}

void set_camera_height_limits(uint32 min_y, uint32 max_y)
{
    FUNCTION_MARKER(0x80023B9C, "SLUS_004.64");
    progress.camera_max_y = max_y;
    progress.camera_min_y = min_y;
    camera_height = (sint32)(min_y + max_y) >> 1;
}

void lock_camera(uint32 value)
{
    FUNCTION_MARKER(0x80034C68, "SLUS_004.64");
    progress.camera_locked = value;
}

void enable_camera_mode(uint32 index, uint32 value)
{
    FUNCTION_MARKER(0x80014EDC, "SLUS_004.64");
    XASSERT(index < 4);
    progress.camera_enabled[index] = value;
}
