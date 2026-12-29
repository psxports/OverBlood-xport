#include "functions.h"

WORLD_STATE world = {1, {{0xFFFFFFFF}}, {0}, 0, {0}, 0, 0, 0, 0, 0, 0, 0, 0, {{0xFFFFFFFF}}};

void set_default_lighting(void)
{
    static const GsF_LIGHT defaults[3] = {
        {-180, 100, -255, 100, 100, 100, 0},
        {255,  -50, 230,  100, 100, 100, 0},
        {-50,  50,  50,   144, 144, 144, 0},
    };
    uint32 fog[3] = {53536, 0x01400000, 0};
    FUNCTION_MARKER(0x8001AB94, "SLUS_004.64");
    GsSetFlatLight(0, &defaults[0]);
    GsSetFlatLight(1, &defaults[1]);
    GsSetFlatLight(2, &defaults[2]);
    GsSetAmbient(900, 900, 900);
    GsSetLightMode(0);
    GsSetFogParam(fog);
}

uint32 set_light_color(uint32 index, uint32 x, uint32 y, uint32 z)
{
    FUNCTION_MARKER(0x8001ACA4, "SLUS_004.64");
    XASSERT(index < 3);
    world.lights[index][4] = x;
    world.lights[index][5] = y;
    world.lights[index][6] = z;
    return index * 28;
}

uint32 set_light_direction(uint32 index, uint32 x, uint32 y, uint32 z)
{
    FUNCTION_MARKER(0x8001ACE8, "SLUS_004.64");
    XASSERT(index < 3);
    world.lights[index][1] = x;
    world.lights[index][2] = y;
    world.lights[index][3] = z;
    return index * 28;
}

void set_room_ambient(uint32 r, uint32 g, uint32 b)
{
    FUNCTION_MARKER(0x8001AD2C, "SLUS_004.64");
    world.ambient[0] = r;
    world.ambient[1] = g;
    world.ambient[2] = b;
}

uint32 set_room_fog(uint32 mode, uint32 depth, uint32 r, uint32 g, uint32 b)
{
    FUNCTION_MARKER(0x8001AD4C, "SLUS_004.64");
    world.fog_mode = mode;
    world.fog_depth = depth;
    world.ambient[0] = r;
    world.ambient[1] = g;
    world.ambient[2] = b;
    return b;
}

static void apply_lighting(uint32 shift, uint8 disabled)
{
    struct
    {
        sint16 depth;
        uint16 padding;
        sint32 scale;
        uint8 red, green, blue, pad;
    } fog = {0};

    uint32 index;
    for (index = 0; index < 3; ++index)
    {
        const uint32 *source = world.lights[index];
        GsF_LIGHT light = {0};
        if (source[0])
        {
            light.vx = source[1];
            light.vy = source[2];
            light.vz = source[3];
            light.r = (uint8)source[4];
            light.g = (uint8)source[5];
            light.b = (uint8)source[6];
        }
        else
        {
            light.vz = disabled;
            light.r = light.g = light.b = disabled;
        }
        GsSetFlatLight((sint32)index, &light);
    }
    GsSetAmbient((sint32)(world.ambient[0] << shift), (sint32)(world.ambient[1] << shift), (sint32)(world.ambient[2] << shift));
    if (world.fog_mode)
    {
        fog.depth = (sint16)(uint16)(0 - world.fog_depth);
        fog.scale = 0x01400000;
        fog.red = (uint8)world.fog_color[0];
        fog.green = (uint8)world.fog_color[1];
        fog.blue = (uint8)world.fog_color[2];
        GsSetFogParam(&fog);
    }
    GsSetLightMode((sint32)world.fog_mode);
}

void apply_bright_lighting(void)
{
    FUNCTION_MARKER(0x8001AD80, "SLUS_004.64");
    apply_lighting(2, 0);
}

void apply_room_lighting(void)
{
    FUNCTION_MARKER(0x8001AFCC, "SLUS_004.64");
    apply_lighting(0, 1);
}

sint32 load_room_world(const uint8 *room_header, uint32 length)
{
    const uint8 *cursor;
    uint32 value, old_count, count, index, field;
    MODEL *model;
    uint32 words[16];
    uint32 *const header_counts[] = {&world.collision_count, &world.camera_count, &world.animation_count, &world.placement_count};
    uint32 *const lighting_fields[] = {&world.ambient[0], &world.ambient[1], &world.ambient[2], &world.fog_mode, &world.fog_color[0], &world.fog_color[1], &world.fog_color[2], &world.fog_depth};
    FUNCTION_MARKER(0x8001FBE8, "SLUS_004.64");
    if (length < 92)
        abort();
    cursor = room_header + 40;
    memcpy(&value, cursor, sizeof(value));
    old_count = world.object_count;
    cursor += 4;
    world.object_count = value;
    for (field = 0; field < 4; ++field)
    {
        memcpy(&value, cursor, sizeof(value));
        cursor += 4;
        *header_counts[field] = value;
    }
    for (index = 0; index < 4; ++index)
    {
        memcpy(&value, cursor, sizeof(value));
        cursor += 4;
        world.floor_attributes[index] = value;
        memcpy(&value, cursor, sizeof(value));
        cursor += 4;
        world.floor_height[index] = value;
    }
    if (world.object_count > 64 ||

        world.collision_count >= 100 ||

        world.camera_count >= 64 ||

        world.animation_count >= 64 ||

        world.placement_count >= 32 ||

        length < 92 + world.object_count * 64 + world.collision_count * 44 + world.camera_count * 56 + 84 + world.animation_count * 60 + world.placement_count * 28 + (world.load_lighting ? 32 : 0))
        abort();
    for (index = 8; (sint32)index < (sint32)old_count; ++index)
    {
        scene_models[index].coord.flg = 1;
    }
    count = world.object_count;
    XASSERT(count <= 64);
    index = 0;
    while ((sint32)index < (sint32)count)
    {
        for (field = 0; field < 16; ++field)
        {
            memcpy(&words[field], cursor, sizeof(words[field]));
            cursor += 4;
        }
        model = &scene_models[index];
        if (words[2] >= 64)
            abort();
        model->coord.super = words[2] ? &scene_models[words[2]].coord : NULL;
        model->flags = words[0] ? model->flags & 0x7FFFFFFF : model->flags | 0x80000000;
        world.objects[index].visible = words[0];
        world.objects[index].parent = words[2];
        world.objects[index].floor_mask = words[1];
        world.objects[index].rotation_flags = words[4];
        world.objects[index].draw_mode = words[5];
        world.objects[index].push_flags = words[6];
        world.objects[index].push_result = words[3];
        for (field = 0; field < 3; ++field)
        {
            model->coord.coord.t[field] = words[7 + field];
        }
        model->scale.vx = words[10];
        model->scale.vy = words[11];
        model->scale.vz = words[12];
        model->rotation.vx = (sint16)words[13];
        model->rotation.vy = (sint16)words[14];
        model->rotation.vz = (sint16)words[15];
        model->coord.flg = 0;
        update_model_matrix(model);
        count = world.object_count;
        ++index;
    }
    count = world.collision_count;
    XASSERT(count < 100);
    for (index = 0; (sint32)index < (sint32)count; ++index)
    {
        for (field = 0; field < 11; ++field)
        {
            memcpy(&words[field], cursor, sizeof(words[field]));
            cursor += 4;
        }
        collisions[index].active = words[0];
        collisions[index].kind = words[1];
        collisions[index].x0 = words[2];
        collisions[index].z0 = words[3];
        collisions[index].x1 = words[4];
        collisions[index].z1 = words[5];
        collisions[index].event = words[6];
        collisions[index].reserved = words[7];
        collisions[index].owner = words[8];
        collisions[index].enabled = words[9];
        collisions[index].floor_mask = words[10];
    }
    collisions[index].active = 0xFFFFFFFF;
    count = world.camera_count;
    XASSERT(count < 64);
    for (index = 0; (sint32)index < (sint32)count; ++index)
    {
        for (field = 0; field < 14; ++field)
        {
            memcpy(&words[field], cursor, sizeof(words[field]));
            cursor += 4;
        }
        room_cameras[index].active = words[0];
        room_cameras[index].follow_actor = words[1];
        room_cameras[index].priority = words[2];
        XASSERT(words[3] < 8);
        room_cameras[index].floor = words[3];
        room_cameras[index].x = words[4];
        room_cameras[index].y = words[5];
        room_cameras[index].z = words[6];
        room_cameras[index].target_x = words[7];
        room_cameras[index].target_y = words[8];
        room_cameras[index].target_z = words[9];
        room_cameras[index].min_x = words[10];
        room_cameras[index].min_z = words[11];
        room_cameras[index].max_x = words[12];
        room_cameras[index].max_z = words[13];
    }
    room_cameras[index].active = 0xFFFFFFFF;
    if (world.load_lighting != 0)
    {
        for (index = 0; index < 3; ++index)
        {
            for (field = 0; field < 7; ++field)
            {
                memcpy(&value, cursor, sizeof(value));
                cursor += 4;
                world.lights[index][field] = value;
            }
        }
    }
    else
        cursor += 84;
    count = world.animation_count;
    XASSERT(count < 64);
    if ((sint32)count > 0)
    {
        for (index = 0; (sint32)index < (sint32)count; ++index)
        {
            for (field = 0; field < 15; ++field)
            {
                memcpy(&words[field], cursor, sizeof(words[field]));
                cursor += 4;
            }
            room_animations[index].state = words[0];
            room_animations[index].object = words[1];
            room_animations[index].transform = words[2];
            room_animations[index].axis = words[3];
            room_animations[index].factor = words[4];
            room_animations[index].speed = words[5];
            room_animations[index].lower = words[6];
            room_animations[index].upper = words[7];
            room_animations[index].loop = words[8];
            room_animations[index].reverse = words[9];
            room_animations[index].reset_value = words[10];
            room_animations[index].end_direction = words[11];
            room_animations[index].next_group = words[12];
            room_animations[index].group = words[13];
            room_animations[index].next_delay = words[14];
            room_animations[index].delay = 0;
        }
        count = world.animation_count;
    }
    room_animations[count].state = 0xFFFFFFFF;
    count = world.placement_count;
    XASSERT(count < 32);
    for (index = 0; (sint32)index < (sint32)count; ++index)
    {
        for (field = 0; field < 7; ++field)
        {
            memcpy(&value, cursor, sizeof(value));
            cursor += 4;
            world.placements[index][field] = value;
        }
    }
    count = world.placement_count;
    world.placements[count][0] = 0xFFFFFFFF;
    if (world.load_lighting != 0)
    {
        for (field = 0; field < 8; ++field)
        {
            memcpy(&value, cursor, sizeof(value));
            cursor += 4;
            *lighting_fields[field] = value;
        }
    }
    apply_room_lighting();
    return normalize_camera_bounds();
}

uint32 set_party_floor(uint32 floor)
{
    uint32 selected;
    uint32 value;
    uint32 result;
    FUNCTION_MARKER(0x80020834, "SLUS_004.64");
    XASSERT(floor < 8);
    selected = script_save.info[INFO_ACTOR];
    world.current_floor = floor;
    if (selected)
    {
        if (!progress.half_scale)
        {
            value = world.floor_height[floor] - 1700;
        }
        else
        {
            value = world.floor_height[world.current_floor] - 850;
        }
        scene_models[selected].coord.coord.t[1] = value;
        scene_models[selected].coord.flg = 0;
        update_model_matrix(&scene_models[selected]);
    }
    selected = script_save.info[INFO_PARTNER];
    if (selected && !party.split)
    {
        if (!progress.half_scale)
        {
            value = world.floor_height[world.current_floor] - 1700;
        }
        else
        {
            value = world.floor_height[world.current_floor] - 850;
        }
        scene_models[selected].coord.coord.t[1] = value;
        scene_models[selected].coord.flg = 0;
        update_model_matrix(&scene_models[selected]);
        selected = script_save.info[INFO_PARTNER] - 1;
        if (selected < 4)
            party.actors[selected].floor = floor;
    }
    selected = script_save.info[INFO_ACTOR] - 1;
    result = 44 * selected;
    if (selected < 4)
        party.actors[selected].floor = floor;
    return result;
}

uint32 set_actor_display_height(uint32 actor, uint32 floor)
{
    uint32 value;
    FUNCTION_MARKER(0x80020B7C, "SLUS_004.64");
    XASSERT(actor < 8 && floor < 8);
    value = world.floor_height[floor];
    value -= progress.half_scale ? 850 : 1700;
    world.actor_height[actor] = value;
    return value;
}

uint32 set_actor_floor(uint32 object, uint32 position)
{
    uint32 value;
    uint32 base;
    uint32 offset;
    FUNCTION_MARKER(0x80020A48, "SLUS_004.64");
    XASSERT(position < 8);
    if (object == script_save.info[INFO_ACTOR])
        world.current_floor = position;
    value = world.floor_height[position];
    value -= progress.half_scale ? 850 : 1700;
    scene_models[object].coord.coord.t[1] = value;
    base = actor_collision_base;
    scene_models[object].coord.flg = 0;
    collisions[object + base - 1].floor_mask = (uint32)1 << (position & 31);
    update_model_matrix(&scene_models[object]);
    offset = 44 * (object - 1);
    XASSERT(object >= 1 && object <= 4);
    party.actors[object - 1].floor = position;
    return offset;
}
