#include "functions.h"

static uint32 start_animation_group(uint32 owner, uint32 value);

static void read_transform(const MODEL *model, uint32 values[9])
{
    values[0] = model->coord.coord.t[0];
    values[1] = model->coord.coord.t[1];
    values[2] = model->coord.coord.t[2];
    values[3] = model->scale.vx;
    values[4] = model->scale.vy;
    values[5] = model->scale.vz;
    values[6] = model->rotation.vx;
    values[7] = model->rotation.vy;
    values[8] = model->rotation.vz;
}

static void write_transform(MODEL *model, const uint32 values[9])
{
    model->coord.coord.t[0] = values[0];
    model->coord.coord.t[1] = values[1];
    model->coord.coord.t[2] = values[2];
    model->scale.vx = values[3];
    model->scale.vy = values[4];
    model->scale.vz = values[5];
    model->rotation.vx = (sint16)values[6];
    model->rotation.vy = (sint16)values[7];
    model->rotation.vz = (sint16)values[8];
}

ROOM_ANIMATION room_animations[64] = {
    {0xFFFFFFFF},
};

uint32 update_room_animations(void)
{
    uint32 values[9], index, component, state, speed;
    uint32 lower, value, owner, count;
    FUNCTION_MARKER(0x80021514, "SLUS_004.64");
    index = 0;
    if (inventory.mode != 0)
        animate_inventory_model();
    if ((sint32)world.animation_count <= 0)
        return 0;
    do
    {
        state = room_animations[index].state;
        if (state == 0xFFFFFFFF)
            return 0;
        if (state == 0)
            goto next_record;
        read_transform(&scene_models[room_animations[index].object], values);
        component = 3 * room_animations[index].transform;
        component += room_animations[index].axis;
        XASSERT(component < 9);
        if (room_animations[index].state == 2)
        {
            if (room_animations[index].end_direction == 0xFFFFFFFF)
                values[component] = room_animations[index].lower;
            else
                values[component] = room_animations[index].upper;
            room_animations[index].state = 0;
            room_animations[index].delay = 0;
            goto write_values;
        }
        value = room_animations[index].delay - 1;
        room_animations[index].delay = value;
        if ((sint32)room_animations[index].delay > 0)
            goto next_record;
        value = room_animations[index].factor * room_animations[index].speed;
        room_animations[index].delay = 0;
        values[component] += value;
        speed = room_animations[index].speed;
        if ((sint32)speed >= 0)
        {
            if ((sint32)values[component] <= (sint32)room_animations[index].upper)
                goto write_values;
            if (room_animations[index].loop != 0)
            {
                if (room_animations[index].reverse != 0)
                {
                    room_animations[index].speed = 0 - speed;
                    values[component] = room_animations[index].upper;
                }
                else
                {
                    value = values[component];
                    value -= room_animations[index].upper;
                    value += room_animations[index].lower;
                    values[component] = value;
                }
            }
            else
            {
                values[component] = room_animations[index].upper;
                room_animations[index].state = 0;
            }
        }
        else
        {
            lower = room_animations[index].lower;
            if ((sint32)values[component] >= (sint32)lower)
                goto write_values;
            if (room_animations[index].loop != 0)
            {
                if (room_animations[index].reverse != 0)
                {
                    speed = room_animations[index].speed;
                    room_animations[index].speed = 0 - speed;
                    values[component] = room_animations[index].lower;
                }
                else
                {
                    value = lower - values[component];
                    values[component] = room_animations[index].upper - value;
                }
            }
            else
            {
                values[component] = room_animations[index].lower;
                room_animations[index].state = 0;
            }
        }
        owner = room_animations[index].next_group;
        if (owner != 0xFFFFFFFF)
            start_animation_group(owner, room_animations[index].next_delay);
    write_values:
        write_transform(&scene_models[room_animations[index].object], values);
        update_model_matrix(&scene_models[room_animations[index].object]);
        scene_models[room_animations[index].object].coord.flg = 0;
    next_record:
        count = world.animation_count;
        ++index;
    } while ((sint32)index < (sint32)count);
    return 0;
}

static uint32 start_animation_group(uint32 owner, uint32 value)
{
    uint32 index;
    uint32 next;
    uint32 result;
    FUNCTION_MARKER(0x80021E14, "SLUS_004.64");
    if (room_animations[0].state == 0xFFFFFFFF)
        return 0xFFFFFFFF;
    index = 0;
    do
    {
        if (room_animations[index].group == owner)
        {
            if (room_animations[index].state == 0)
            {
                room_animations[index].state = 1;
                room_animations[index].delay = value;
            }
        }
        ++index;
        next = room_animations[index].state;
        result = (sint32)index < 64;
    } while (next != 0xFFFFFFFF && result != 0);
    return result;
}

uint32 reset_room_animations(void)
{
    uint32 index;
    uint32 object;
    MODEL *model;
    FUNCTION_MARKER(0x80021EBC, "SLUS_004.64");
    index = 0;
    if ((sint32)world.animation_count > 0)
    {
        do
        {
            object = room_animations[index].object;
            model = &scene_models[object];
            memset(model->coord.coord.t, 0, sizeof(model->coord.coord.t));
            model->scale.vx = model->scale.vy = model->scale.vz = 4096;
            model->rotation.vx = model->rotation.vy = model->rotation.vz = 0;
            if (model->coord.flg != 0)
            {
                update_model_matrix(&scene_models[object]);
                object = room_animations[index].object;
                scene_models[object].coord.flg = 0;
            }
            room_animations[index].state = 0;
            room_animations[index].delay = 0;
            ++index;
        } while ((sint32)index < (sint32)world.animation_count);
    }
    room_animations[0].state = 0xFFFFFFFF;
    return 0xFFFFFFFF;
}

void set_animation_state(uint32 index, uint32 value)
{
    FUNCTION_MARKER(0x80034E04, "SLUS_004.64");
    XASSERT(index < 64);
    room_animations[index].state = value;
    room_animations[index].delay = 0;
}

uint32 animation_state(uint32 index)
{
    FUNCTION_MARKER(0x80034E30, "SLUS_004.64");
    XASSERT(index < 64);
    return room_animations[index].state;
}

void finish_room_animation(uint32 index)
{
    FUNCTION_MARKER(0x80034E4C, "SLUS_004.64");
    if ((sint32)index < (sint32)world.animation_count)
    {
        XASSERT(index < 64);
        if (room_animations[index].state != 0xFFFFFFFF)
            room_animations[index].state = 2;
    }
}

void reset_animation_component(uint32 index)
{
    uint32 values[9], component, value;
    FUNCTION_MARKER(0x80034E98, "SLUS_004.64");
    XASSERT(index < 64);
    read_transform(&scene_models[room_animations[index].object], values);
    /* Room records select position, scale or angle and one of three axes */
    component = 3 * room_animations[index].transform;
    component += room_animations[index].axis;
    XASSERT(component < 9);
    values[component] = room_animations[index].reset_value;
    value = room_animations[index].speed;
    room_animations[index].speed = value;
    write_transform(&scene_models[room_animations[index].object], values);
    scene_models[room_animations[index].object].coord.flg = 0;
}

uint32 restore_room_animations(uint32 object)
{
    sint32 count;
    uint32 index;
    FUNCTION_MARKER(0x80035414, "SLUS_004.64");
    count = world.animation_count;
    if (count > 0)
    {
        index = 0;
        do
        {
            if (room_animations[index].state == 0xFFFFFFFF)
                break;
            if (room_animation_flag(object, index))
                finish_room_animation(index);
            count = world.animation_count;
            ++index;
        } while ((sint32)index < count);
    }
    return update_room_animations();
}
