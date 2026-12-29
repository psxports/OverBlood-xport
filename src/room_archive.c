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

enum
{
    ROOM_WINDOW = 0x3DB88
};

static uint8 room_stream[0x3FB88];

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
    char path[264], *digits;
    uint8 parts[4];
    sint32 identifier = resource;
    sint32 count;
    const CdlFILE *location;
    ROOM_ENTRY entry;
    uint8 *data_base;
    const uint8 *member;
    uint32 index, result, capacity, next_offset, window_offset;
    uint32 file_offset, buffered, discarded, chunk;
    uint32 data, value;
    PSX_RECT rectangle;
    FUNCTION_MARKER(0x80022AB0, "SLUS_004.64");
    XASSERT(resource < ROOM_FILE_COUNT);
    strcpy(path, room_patterns[identifier / 20]);
    digits = strchr(path, '?');
    parts[0] = (uint8)(identifier / 1000);
    parts[1] = (uint8)(identifier % 1000 / 100);
    parts[2] = (uint8)(identifier % 100 / 10);
    parts[3] = (uint8)(identifier % 100 % 10);
    for (index = 0; index < 4; ++index)
    {
        digits[index] = (char)(parts[index] + 48);
    }
    if (RES_INDEXED == 0)
    {
        set_res_callback(0);
        if (script_save.info[INFO_ROOM] != 0 && room_fade != 0)
            fade_scene_out(2);
    }
    else if (room_fade == 0)
    {
        set_res_callback(0);
        DrawSync(0);
        reset_graph_after_sync();
    }
    else
    {
        set_res_callback(poll_transition);
        if (script_save.info[INFO_ROOM] != 0)
        {
            draw_scene();
            draw_scene();
            DrawSync(0);
            reset_graph_after_sync();
        }
        start_transition(128, 0, 2);
    }
    reset_graph_after_sync();
    location = &room_files[resource];
    result = load_resource_slice_native(path, room_stream, 0, ROOM_WINDOW, RES_INDEXED, location);
    set_res_callback(0);
    VSync(0);
    setRECT(&rectangle, 0, 0, 320, 480);
    ClearImage(&rectangle, 0, 0, 0);
    DrawSync(0);
    if (skip_world == 0)
        reset_room_animations();
    if (result == 0)
        return 0;
    memcpy(&count, room_stream, sizeof(count));
    if (count < 1 || (uint32)count > (ROOM_WINDOW - 4) / sizeof(entry) - 1)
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
    if (entry.offset < 4 + (count + 1) * sizeof(entry) || entry.offset >= ROOM_WINDOW)
        abort();
    file_offset = ROOM_WINDOW;
    discarded = 0;
    buffered = 0;
    capacity = ROOM_WINDOW - entry.offset;
    data_base = room_stream + entry.offset;
    for (index = 0; index < (uint32)count; ++index)
    {
        memcpy(&entry, room_stream + 4 + index * sizeof(entry), sizeof(entry));
        memcpy(&next_offset, room_stream + 4 + (index + 1) * sizeof(entry) + 32, sizeof(next_offset));
        chunk = next_offset - entry.offset;
        if (chunk > capacity || entry.size > chunk)
            abort();
        if (buffered + chunk < capacity)
            buffered += chunk;
        else
        {
            memmove(data_base, data_base + buffered, capacity - buffered);
            window_offset = ROOM_WINDOW - buffered;
            discarded += buffered;
            if ((window_offset & 3) != 0)
            {
                resource_load_error("Not 4 byte");
                wait_cross_press();
            }
            DrawSync(0);
            load_resource_slice_native(path, room_stream + window_offset, file_offset, buffered, RES_INDEXED, location);
            file_offset += buffered;
            buffered = chunk;
        }
        data = entry.offset - discarded;
        if (data > ROOM_WINDOW || entry.size > ROOM_WINDOW - data)
            abort();
        member = room_stream + data;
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
    set_res_callback(0);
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
