#include "functions.h"

SCROLL_STATE scrolling = {
    .direction = 1,
    .step = 5,
    .launch_speed = 600,
    .gravity = (uint32)-100,
    .ground = (uint32)-500,
};

MODEL_EFFECT model_effects[32];
PAIRED_EFFECTS paired_effects;

static struct
{
    uint32 active;
    uint32 delay;
    uint32 scale;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 expansion;
} burst;

uint32 set_paired_effects(uint32 enabled, uint32 y_offset)
{
    uint32 active;
    uint32 value;
    uint32 index;
    FUNCTION_MARKER(0x80026620, "SLUS_004.64");
    if (enabled == 0)
    {
        model_effects[0].active = 0xFFFFFFFF;
        paired_effects.enabled = 0;
        return 0xFFFFFFFF;
    }
    active = paired_effects.enabled;
    if (active != 0)
        return active;
    value = scene_models[((uint32)((sint32)script_save.info[INFO_ACTOR] / 2) + 1)].coord.coord.t[1];
    paired_effects.scale = 0;
    paired_effects.displacement = 0;
    paired_effects.height = y_offset + value;
    paired_effects.scale_step = 1;
    paired_effects.height_step = 1;
    for (index = 0; index < 8; ++index)
    {
        model_effects[index].active = 1;
        model_effects[index].model = 5;
        model_effects[index].parent = 0;
        model_effects[index].flags = 0;
        value = scene_models[(index / 2 + 1)].coord.coord.t[0];
        model_effects[index].x = value;
        value = paired_effects.height;
        model_effects[index].y = value + ((index & 1) << 6);
        value = scene_models[(index / 2 + 1)].coord.coord.t[2];
        model_effects[index].scale_x = 3072;
        model_effects[index].scale_z = 3072;
        model_effects[index].scale_y = 4096;
        model_effects[index].pitch = 0;
        model_effects[index].yaw = 0;
        model_effects[index].roll = 0;
        model_effects[index].z = value;
    }
    model_effects[index].active = 0xFFFFFFFF;
    paired_effects.enabled = 1;
    return 1;
}

uint32 update_paired_effects(void)
{
    uint32 increment;
    uint32 value;
    uint32 direction;
    uint32 index;
    FUNCTION_MARKER(0x80026840, "SLUS_004.64");
    value = paired_effects.enabled;
    if (value == 0)
        return value;
    value = paired_effects.scale;
    value += paired_effects.scale_step << 7;
    paired_effects.scale = value;
    if ((sint32)value > 5120)
        paired_effects.scale = 0;
    direction = paired_effects.height_step;
    value = paired_effects.displacement;
    value += direction * 4;
    paired_effects.displacement = value;
    if (direction == 1)
    {
        if ((sint32)value >= 65)
            paired_effects.height_step = 0xFFFFFFFF;
    }
    else if ((sint32)paired_effects.displacement < -64)
        paired_effects.height_step = 1;
    for (index = 0; index < 8; ++index)
    {
        value = actor_first_part[index / 2 + 1];
        model_effects[index].active = value;
        if (value == 0)
            continue;
        value = scene_models[(index / 2 + 1)].coord.coord.t[0];
        model_effects[index].x = value;
        value = paired_effects.height;
        increment = paired_effects.displacement;
        model_effects[index].y = value + increment + ((index & 1) << 6);
        value = scene_models[(index / 2 + 1)].coord.coord.t[2];
        model_effects[index].z = value;
        value = (index & 1) ? 5120 - paired_effects.scale + 3072 : paired_effects.scale + 3072;
        model_effects[index].scale_x = value;
        value = (index & 1) ? 5120 - paired_effects.scale + 3072 : paired_effects.scale + 3072;
        model_effects[index].scale_z = value;
    }
    return 16;
}

uint32 clear_model_effects(void)
{
    FUNCTION_MARKER(0x800273F4, "SLUS_004.64");
    model_effects[0].active = 0xFFFFFFFF;
    return 0xFFFFFFFF;
}

uint32 start_actor_burst(void)
{
    FUNCTION_MARKER(0x8002AD90, "SLUS_004.64");
    model_effects[0].active = 1;
    model_effects[0].model = 2;
    model_effects[0].flags = 3;
    model_effects[0].parent = 0;
    burst.x = 0;
    burst.y = -1000;
    burst.z = 1000;
    burst.expansion = 7000;
    model_effects[0].scale_x = 7000;
    model_effects[0].scale_y = 7000;
    model_effects[0].scale_z = 7000;
    burst.scale = 4096;
    burst.delay = 3;
    model_effects[1].active = 1;
    model_effects[1].model = 4;
    model_effects[1].flags = 3;
    model_effects[1].parent = 0;
    model_effects[1].scale_x = 4096;
    model_effects[1].scale_y = 4096;
    model_effects[1].scale_z = 4096;
    model_effects[1].pitch = 0;
    model_effects[1].yaw = 0;
    model_effects[1].roll = 0;
    model_effects[2].active = 0xFFFFFFFF;
    burst.active = 1;
    return 0xFFFFFFFF;
}

uint32 update_actor_burst(void)
{
    uint32 actor;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 scale;
    uint32 delay;
    FUNCTION_MARKER(0x8002AE78, "SLUS_004.64");
    if (burst.active != 0)
    {
        actor = script_save.info[INFO_ACTOR];
        y = burst.y;
        z = burst.z;
        x = burst.x;
        scale = burst.expansion;
        model_effects[0].x = x;
        y -= 30;
        model_effects[0].y = y;
        z -= 10;
        model_effects[0].z = z;
        x = model_effects[0].x;
        y = model_effects[0].y;
        z = model_effects[0].z;
        scale += 200;
        burst.expansion = scale;
        model_effects[0].scale_x = scale;
        model_effects[0].scale_y = scale;
        model_effects[0].scale_z = scale;
        burst.y = y;
        burst.z = z;
        local_point_to_world(actor, x, y, z, &model_effects[0].x, &model_effects[0].y, &model_effects[0].z);
        model_effects[1].x = 0;
        model_effects[1].y = -1100;
        model_effects[1].z = 1400;
        actor = script_save.info[INFO_ACTOR];
        x = model_effects[1].x;
        y = model_effects[1].y;
        z = model_effects[1].z;
        scale = burst.scale;
        model_effects[1].scale_x = scale;
        model_effects[1].scale_y = scale;
        model_effects[1].scale_z = scale;
        local_point_to_world(actor, x, y, z, &model_effects[1].x, &model_effects[1].y, &model_effects[1].z);
        if ((sint32)model_effects[0].scale_x >= 10001)
        {
            burst.active = 0;
            model_effects[0].active = 0;
        }
    }
    delay = burst.delay;
    scale = burst.scale;
    --delay;
    burst.delay = delay;
    scale += 4096;
    burst.scale = scale;
    if ((sint32)delay <= 0)
        model_effects[1].active = 0;
    return scale;
}

void stop_actor_burst(void)
{
    FUNCTION_MARKER(0x8002AFE8, "SLUS_004.64");
    burst.active = 0;
    model_effects[0].active = 0;
    model_effects[1].active = 0;
}

uint32 start_scrolling_effects(void)
{
    uint32 index;
    uint32 value;
    FUNCTION_MARKER(0x80026E64, "SLUS_004.64");
    for (index = 0; index < 16; ++index)
    {
        model_effects[index].active = 1;
        model_effects[index].model = 6;
        model_effects[index].flags = 3;
        model_effects[index].parent = 0;
        value = scene_models[script_save.info[INFO_ACTOR]].coord.coord.t[0];
        model_effects[index].x = value;
        value = scene_models[script_save.info[INFO_ACTOR]].coord.coord.t[1];
        model_effects[index].y = value + 4200;
        value = scene_models[script_save.info[INFO_ACTOR]].coord.coord.t[2];
        model_effects[index].scale_y = 8192;
        model_effects[index].scale_z = 8192;
        model_effects[index].pitch = 0;
        model_effects[index].yaw = 0;
        model_effects[index].roll = 0;
        model_effects[index].z = value - index * 1000 + 2000;
        model_effects[index].scale_x = 16384;
    }
    model_effects[index].active = 0xFFFFFFFF;
    return index * 52;
}

uint32 update_scrolling_effects(void)
{
    uint32 actor;
    uint32 delta;
    uint32 value;
    uint32 limit;
    uint32 index;
    FUNCTION_MARKER(0x80027034, "SLUS_004.64");
    if (scrolling.enabled == 0)
        return 0xFFFFFFFF;
    if (scrolling.direction == 0xFFFFFFFF)
    {
        delta = scrolling.offset;
        delta -= scrolling.step;
        actor = script_save.info[INFO_ACTOR];
        value = scene_models[actor].coord.coord.t[1];
        scene_models[actor].coord.coord.t[1] = value + delta;
        scrolling.offset = delta;
        if ((sint32)delta < (sint32)(0 - scrolling.limit))
            scrolling.direction = 1;
    }
    else
    {
        actor = script_save.info[INFO_ACTOR];
        delta = scrolling.offset;
        value = scene_models[actor].coord.coord.t[1];
        delta += 10;
        scene_models[actor].coord.coord.t[1] = value + delta;
        limit = scrolling.limit;
        limit *= scrolling.direction;
        scrolling.offset = delta;
        if ((sint32)limit < (sint32)delta)
            scrolling.direction = 0xFFFFFFFF;
    }
    value = scene_models[script_save.info[INFO_ACTOR]].coord.coord.t[0];
    scene_models[19].coord.coord.t[0] = value;
    value = scene_models[script_save.info[INFO_ACTOR]].coord.coord.t[2];
    scene_models[19].coord.coord.t[2] = value;
    for (index = 0; index < 16; ++index)
    {
        value = model_effects[index].y;
        model_effects[index].y = value - 90;
        value = model_effects[index].z;
        model_effects[index].z = value - 600;
        value = model_effects[index].scale_x;
        model_effects[index].scale_x = value + 800;
        value = model_effects[index].scale_y;
        model_effects[index].scale_y = value + 800;
        value = model_effects[index].scale_z;
        model_effects[index].scale_z = value + 256;
        value = model_effects[index].scale_x;
        model_effects[index].pitch = 0;
        model_effects[index].yaw = 0;
        model_effects[index].roll = 0;
        if ((sint32)value > 32768)
            model_effects[index].scale_x = 32768;
        if ((sint32)model_effects[index].scale_y > 32768)
            model_effects[index].scale_y = 32768;
        actor = script_save.info[INFO_ACTOR];
        if ((sint32)model_effects[index].z < (sint32)(((uint32)scene_models[actor].coord.coord.t[2]) - 16000))
        {
            value = scene_models[actor].coord.coord.t[0];
            model_effects[index].x = value;
            model_effects[index].y = 3700;
            value = model_effects[index].z;
            model_effects[index].scale_y = 8192;
            model_effects[index].scale_z = 8192;
            model_effects[index].z = value + 18000;
            model_effects[index].scale_x = 16384;
        }
    }
    return 32;
}
