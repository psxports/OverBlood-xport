#include "functions.h"

uint32 room_fade = 1;

uint32 room_transition = 1;

typedef struct ROOM_ENTRY
{
    uint8 name[32];
    uint32 offset;
    uint32 size;
} ROOM_ENTRY;

_Static_assert(sizeof(ROOM_ENTRY) == 40, "ROM directory entry");

static uint8 room_stream[512 * 1024];

static uint32 classify_room_entry(const uint8 *filename)
{
    static const char extensions[][4] = {"TMD", "TIM", "WLD", "MES", "MAC", "TOD"};
    const uint8 *cursor;
    uint8 extension[128];
    uint32 index;
    FUNCTION_MARKER(0x800221A4, "SLUS_004.64");
    cursor = memchr(filename, '.', 29);
    if (!cursor)
        return 0;
    uppercase_resource_name(extension, cursor + 1, 3);
    for (index = 0; index < 6; ++index)
    {
        if (strncmp((const char *)extension, extensions[index], 3) == 0)
            return index + 1;
    }
    return 0;
}

static uint32 load_room_archive(uint32 resource, uint32 skip_models, uint32 skip_images, uint32 skip_script, uint32 skip_world, uint32 skip_mac, uint32 skip_tod, uint32 preserve_allocations)
{
    char path[64];
    sint32 count;
    ROOM_ENTRY entry;
    const uint8 *member;
    uint32 index, result, next_offset, size, value;
    PSX_RECT rectangle;
    FUNCTION_MARKER(0x80022AB0, "SLUS_004.64");
    XASSERT(resource < ROOM_FILE_COUNT);
    snprintf(path, sizeof(path), "ROM/ROM%03u/R%04u.ROM", resource / 20 * 20, resource);
    disable_loading_sprite();
    if (room_fade == 0)
    {
        DrawSync(0);
        reset_graph_after_sync();
    }
    else
    {
        if (script_save.info[INFO_ROOM] != 0)
        {
            draw_scene();
            draw_scene();
            DrawSync(0);
            reset_graph_after_sync();
        }
        start_transition(128, 0, 2);
    }
    size = load_resource_file(path, room_stream, sizeof(room_stream));
    if (room_fade)
    {
        while (poll_transition())
        {
        }
    }
    psx_native_poll_events();
    setRECT(&rectangle, 0, 0, 320, 480);
    ClearImage(&rectangle, 0, 0, 0);
    DrawSync(0);
    if (skip_world == 0)
        reset_room_animations();
    if (size < 4 + 2 * sizeof(entry))
        abort();
    memcpy(&count, room_stream, sizeof(count));
    if (count < 1 || (uint32)count > (size - 4) / sizeof(entry) - 1)
        abort();
    memcpy(&entry, room_stream + 4, sizeof(entry));
    if (preserve_allocations == 0)
    {
        begin_room_animations();
        if (skip_mac == 0)
        {
            debug_macros[0] = 0xFFFFFFFF;
            scripts.loaded[scripts.loading] = 0;
        }
    }
    if (entry.offset < 4 + (count + 1) * sizeof(entry) || entry.offset >= size)
        abort();
    for (index = 0; index < (uint32)count; ++index)
    {
        memcpy(&entry, room_stream + 4 + index * sizeof(entry), sizeof(entry));
        memcpy(&next_offset, room_stream + 4 + (index + 1) * sizeof(entry) + 32, sizeof(next_offset));
        if (entry.offset > size || entry.size > size - entry.offset || next_offset < entry.offset + entry.size)
            abort();
        member = room_stream + entry.offset;
        result = classify_room_entry(entry.name);
        switch (result)
        {
            case 1:
                if (skip_models == 0)
                {
                    world.next_model = 8;
                    load_room_models(member, entry.size);
                    value = world.next_model;
                    skip_models = 1;
                    world.model_count = value;
                }
                break;
            case 2:
                if (skip_images == 0)
                    upload_tim(0, member, entry.size);
                break;
            case 3:
                if (skip_world == 0)
                {
                    if (entry.size < 4)
                        abort();
                    memcpy(&value, member, sizeof(value));
                    if (value == 8)
                        load_room_world(member, entry.size);
                    else
                    {
                        if (value == 7)
                            show_error_screen("THIS ROOM IS OLD WLD VERSION \n\n PLEASE SAVED WORLD GENERATOR \n\n");
                        wait_cross_press();
                    }
                    skip_world = 1;
                }
                break;
            case 4:
                if (skip_script == 0)
                {
                    load_room_messages(member, entry.size);
                    skip_script = 1;
                }
                break;
            case 5:
                if (skip_mac == 0)
                {
                    load_room_program(scripts.loading, member, entry.size);
                    skip_mac = 1;
                }
                break;
            case 6:
                if (skip_tod == 0)
                {
                    append_room_animation(member, entry.size);
                }
                break;
        }
    }
    if (preserve_allocations == 0)
    {
        finish_room_animations();
    }
    disable_loading_sprite();
    init_frame_clock();
    return 1;
}

uint32 reload_room_textures(void)
{
    FUNCTION_MARKER(0x80022A68, "SLUS_004.64");
    room_fade = 0;
    return load_room_archive(script_save.info[INFO_ROOM], 1, 0, 1, 1, 1, 1, 1);
}

void enter_room(uint32 object, uint32 action, uint32 mode)
{
    uint32 previous;
    uint32 current;
    uint32 position;
    uint32 index;
    uint32 size;
    MODEL *coordinate;
    FUNCTION_MARKER(0x800223B8, "SLUS_004.64");
    scripts.loading = 1 - object;
    stop_xa_track();
    room_fade = mode;
    if (load_room_archive(action, 0, 0, 0, 0, 0, 0, 0) != 1)
    {
        room_fade = 0;
        return;
    }
    room_subdivision = 1;
    script_save.info[8] = 0;
    script_save.info[9] = 0;
    script_save.info[10] = 0;
    script_save.info[32] = 0;
    frame_clock.single_step = 0;
    pad_blocked = 0;
    append_actor_collisions();
    reset_actor_actions();
    set_party_scale(0);
    previous = script_save.info[INFO_ROOM];
    script_save.info[INFO_ROOM] = action;
    script_save.info[INFO_PREVIOUS_ROOM] = previous;
    apply_room_lighting();
    index_room_macros(scripts.loading);
    restore_room_animations(script_save.info[INFO_ROOM]);
    current = scripts.loading;
    object = script_save.info[INFO_ACTOR];
    position = world.current_floor;
    scripts.current = current;
    set_actor_floor(object, position);
    object = script_save.info[INFO_ACTOR];
    set_actor_display_height(object, world.current_floor);
    if (!party.split)
    {
        object = script_save.info[INFO_PARTNER];
        if (object)
        {
            set_actor_floor(object, world.current_floor);
            object = script_save.info[INFO_PARTNER];
            set_actor_display_height(object, world.current_floor);
        }
    }
    set_camera_height_limits((uint32)-2000, 2000);
    hide_actor(4);
    run_room_script(scripts.loading, 1);
    for (index = 1; index < 5; ++index)
    {
        size = progress.half_scale ? 2048 : 4096;
        coordinate = &scene_models[index];
        coordinate->scale.vx = size;
        coordinate = &scene_models[index];
        coordinate->scale.vy = size;
        coordinate = &scene_models[index];
        coordinate->scale.vz = size;
        set_actor_display_height(index, world.current_floor);
    }
    select_room_camera();
    restore_separated_actor();
    run_room_script(scripts.loading, 5);
    room_fade = 0;
}

void load_script_room(uint32 selector, uint32 room, uint32 parameter)
{
    uint32 previous, index, scale;
    FUNCTION_MARKER(0x80022644, "SLUS_004.64");
    if (room == 0)
        return;
    clear_scene_events();
    scripts.loading = 1 - selector;
    stop_xa_track();
    room_fade = parameter;
    if (load_room_archive(room, 0, 0, 0, 0, 0, 0, 0) != 1)
    {
        room_fade = 0;
        return;
    }
    script_save.info[8] = 0;
    script_save.info[9] = 0;
    script_save.info[10] = 0;
    script_save.info[32] = 0;
    frame_clock.single_step = 0;
    append_actor_collisions();
    set_party_scale(0);
    previous = script_save.info[INFO_ROOM];
    script_save.info[INFO_ROOM] = room;
    script_save.info[INFO_PREVIOUS_ROOM] = previous;
    apply_room_lighting();
    index_room_macros(scripts.loading);
    set_actor_floor(script_save.info[INFO_ACTOR], world.current_floor);
    set_actor_display_height(script_save.info[INFO_ACTOR], world.current_floor);
    restore_room_animations(script_save.info[INFO_ROOM]);
    scripts.current = scripts.loading;
    set_camera_height_limits((uint32)-2000, 2000);
    for (index = 1; index < 5; ++index)
    {
        scale = progress.half_scale != 0 ? 2048 : 4096;
        scene_models[index].scale.vx = scale;
        scene_models[index].scale.vy = scale;
        scene_models[index].scale.vz = scale;
        set_actor_display_height(index, world.current_floor);
    }
    select_room_camera();
    reset_actor_actions();
    refresh_actor_matrices();
    update_actor_animations();
    room_fade = 0;
}

void change_room(uint32 object, uint32 action, uint32 mode)
{
    FUNCTION_MARKER(0x80022320, "SLUS_004.64");
    if (!action)
        return;
    clear_scene_events();
    if (scripts.loaded[object] && (sint32)script_save.info[INFO_PREVIOUS_ROOM] > 0)
        run_room_script(object, 3);
    enter_room(object, action, mode);
}

uint32 reload_current_room(void)
{
    FUNCTION_MARKER(0x80022880, "SLUS_004.64");
    room_fade = 0;
    return load_room_archive(script_save.info[INFO_ROOM], 0, 0, 0, 0, 0, 0, 0);
}

void set_room_transition(uint32 value)
{
    FUNCTION_MARKER(0x800228C4, "SLUS_004.64");
    room_transition = value;
}
