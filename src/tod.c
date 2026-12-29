#include "functions.h"

static void set_next_animation(uint32 object, uint32 action);
static void start_animation(uint32 object, uint32 action);

ACTION_QUEUE action_queues[8];
uint32 battle_action_base;

enum
{
    TOD_SLOTS = 31 + 11 + 5 + 42
};

typedef struct TOD_CURSOR
{
    const uint8 *next;
    const uint8 *end;
} TOD_CURSOR;

typedef struct TOD_CLIP
{
    TOD_CURSOR frames;
    uint32 start;
    uint32 duration;
} TOD_CLIP;

static TOD_CLIP clips[TOD_SLOTS];
static TOD_CURSOR playback[8];
static uint32 sequence_ids[8] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};
static uint32 actions[8], frames[8];
static uint8 base_bank[0x493E0], guest_bank[0x54808], room_clips[5][26064];
static uint32 secondary_offset, base_end, guest_end, common_count, next_slot, room_count;
static uint32 guest_animation_bank;
uint32 base_animation_count, room_animation_end;

void print_animation_ranges(void)
{
    char range[48];
    snprintf(range, sizeof(range), "%p-%p", (void *)base_bank, (void *)(base_bank + base_end));
    FntPrint("TOD-ADDR = %s\n", range);
    snprintf(range, sizeof(range), "%p-%p", (void *)guest_bank, (void *)(guest_bank + guest_end));
    FntPrint("GEST-TOD = %s\n", range);
}

static void register_clip(const uint8 *data, uint32 size)
{
    TOD_CLIP *clip;
    if (size < 16 || next_slot >= TOD_SLOTS)
        abort();
    clip = &clips[next_slot++];
    memcpy(&clip->duration, data + 4, 4);
    memcpy(&clip->start, data + 12, 4);
    clip->frames.next = data + 8;
    clip->frames.end = data + size;
}

void begin_room_animations(void)
{
    next_slot = base_animation_count;
    room_count = 0;
}

void append_room_animation(const uint8 *data, uint32 size)
{
    if (room_count >= 5 || size > sizeof(room_clips[0]))
        abort();
    memcpy(room_clips[room_count], data, size);
    register_clip(room_clips[room_count++], size);
}

void finish_room_animations(void)
{
    room_animation_end = next_slot;
}

static uint32 load_tod_bank(uint32 resource, uint8 *archive, uint32 capacity)
{
    static const char patterns[][32] = {"TOD\\TOD000\\TOD_B???.ALL", "TOD\\TOD020\\TOD_B???.ALL", "TOD\\TOD040\\TOD_B???.ALL", "TOD\\TOD060\\TOD_B???.ALL"};
    char path[264], *digits;
    sint32 bytes;
    uint32 index, count, offset, size;
    FUNCTION_MARKER(0x8001F174, "SLUS_004.64");
    reset_graph_after_sync();
    if (resource >= 80)
        abort();
    strcpy(path, patterns[resource / 20]);
    digits = strchr(path, '?');
    digits[0] = '0';
    digits[1] = (char)('0' + resource / 10);
    digits[2] = (char)('0' + resource % 10);
    bytes = load_resource_file(path, archive, capacity, RES_NAMED);
    if (bytes == 0)
    {
        resource_load_error("Tod File Load Error");
        wait_cross_press();
    }
    if (bytes < 4 || (uint32)bytes > capacity - 4)
        abort();
    memcpy(&count, archive, 4);
    if (count > ((uint32)bytes - 4) / 40)
        abort();
    for (index = 0; index < count; ++index)
    {
        memcpy(&offset, archive + 36 + index * 40, 4);
        memcpy(&size, archive + 40 + index * 40, 4);
        if (offset > (uint32)bytes || size > bytes - offset)
            abort();
        register_clip(archive + offset, size);
    }
    return bytes + 4 - bytes % 4;
}

void load_base_animations(void)
{
    FUNCTION_MARKER(0x8001EF00, "SLUS_004.64");
    stop_xa_track();
    next_slot = 0;
    secondary_offset = load_tod_bank(51, base_bank, sizeof(base_bank)) + 4;
    common_count = next_slot;
    base_end = secondary_offset + load_tod_bank(52, base_bank + secondary_offset, sizeof(base_bank) - secondary_offset);
    base_animation_count = next_slot;
}

void change_animation_bank(uint32 resource)
{
    FUNCTION_MARKER(0x8001EF90, "SLUS_004.64");
    if (secondary_offset)
    {
        stop_xa_track();
        next_slot = common_count;
        base_end = secondary_offset + load_tod_bank(resource, base_bank + secondary_offset, sizeof(base_bank) - secondary_offset);
        base_animation_count = next_slot;
    }
}

static void read_guest_bank(uint32 resource)
{
    set_res_callback(0);
    guest_end = 4 + load_tod_bank(resource, guest_bank + 4, sizeof(guest_bank) - 4);
    set_res_callback(0);
}

void select_guest_animations(sint32 resource)
{
    FUNCTION_MARKER(0x8001F028, "SLUS_004.64");
    stop_xa_track();
    next_slot = room_animation_end;
    guest_animation_bank = resource;
    read_guest_bank(resource);
}

void load_guest_animations(uint32 resource)
{
    FUNCTION_MARKER(0x8001F0B8, "SLUS_004.64");
    stop_xa_track();
    next_slot = room_animation_end;
    read_guest_bank(resource);
}

void reload_guest_animations(void)
{
    sint32 resource;
    FUNCTION_MARKER(0x8001F13C, "SLUS_004.64");
    resource = guest_animation_bank;
    if (resource > 0)
    {
        guest_animation_bank = 0;
        select_guest_animations(resource);
    }
}

static void apply_tod_command(TOD_CURSOR *cursor, MODEL_BANK *object_list, uint32 resource)
{
    static const uint8 identity_offsets[9] = {0, 8, 16, 4, 2, 10, 6, 14, 12};
    static const uint8 matrix_offsets[9] = {0, 6, 12, 2, 8, 14, 4, 10, 16};
    uint32 header;
    uint32 object;
    uint32 command;
    uint32 flags;
    const uint8 *data;
    uint32 size;
    sint16 factors[3];
    uint16 component;
    uint32 index;
    uint32 offset;
    uint32 value;
    uint32 doubled;
    uint32 y;
    MATRIX *target;
    VECTOR scale;
    VECTOR translation;
    FUNCTION_MARKER(0x800359F4, "SLUS_004.64");
    if (cursor->end - cursor->next < 4)
        abort();
    memcpy(&header, cursor->next, 4);
    size = (header >> 24) * 4;
    if (!size || size > (uint32)(cursor->end - cursor->next))
        abort();
    object = header & 0xFFFF;
    command = header >> 16 & 15;
    flags = header >> 20 & 15;
    if (command != 1 && command != 4)
    {
        cursor->next += size;
        return;
    }
    if (object == 0 || object > 35)
        abort();
    target = &object_list->parts[object - 1].coord.coord;
    data = cursor->next + 4;
    switch (command)
    {
        case 1:
            for (index = 0; index < 9; ++index)
            {
                offset = identity_offsets[index];
                value = index < 3 ? 4096 : 0;
                target->m[offset / 6][offset % 6 / 2] = (sint16)value;
            }
            if (flags & 4)
            {
                uint32 skip = flags & 2 ? 12 : 0;
                if (size < 12 + skip)
                    abort();
                memcpy(factors, data + skip, sizeof(factors));
                scale.vx = factors[0];
                scale.vy = factors[1];
                scale.vz = factors[2];
                if ((flags & 1) == 0)
                {
                    ScaleMatrix(target, &scale);
                }
            }
            break;
        case 4:
            if (size < 36)
                abort();
            doubled = resource != 3 && resource != 16 && object == 1 && progress.model_code == 2;
            for (index = 0; index < 9; ++index)
            {
                memcpy(&component, data + index * 2, 2);
                value = component;
                if (doubled != 0)
                    value <<= 1;
                offset = matrix_offsets[index];
                target->m[offset / 6][offset % 6 / 2] = (sint16)value;
            }
            data += 20;
            memcpy(&translation.vx, data, 4);
            memcpy(&y, data + 4, 4);
            if (doubled != 0)
                y += progress.model_y_offset;
            translation.vy = y;
            memcpy(&translation.vz, data + 8, 4);
            TransMatrix(target, &translation);
            break;
        default:
            break;
    }
    cursor->next += size;
}

static void apply_tod_frame(uint32 frame, TOD_CURSOR *cursor, MODEL_BANK *object_list, uint32 resource)
{
    uint32 threshold, index;
    uint16 count;
    FUNCTION_MARKER(0x80035954, "SLUS_004.64");
    if (!cursor->next || cursor->end - cursor->next < 8)
        abort();
    memcpy(&threshold, cursor->next + 4, 4);
    memcpy(&count, cursor->next + 2, 2);
    if (frame >= threshold)
    {
        cursor->next += 8;
        for (index = 0; index < count; ++index)
        {
            apply_tod_command(cursor, object_list, resource);
        }
    }
}

static TOD_CLIP *select_clip(uint32 object, uint32 sequence, uint32 *frame)
{
    TOD_CLIP *clip;
    if (object >= 8 || sequence >= TOD_SLOTS)
        abort();
    clip = &clips[sequence];
    if (sequence_ids[object] != sequence)
    {
        sequence_ids[object] = sequence;
        *frame = clip->start;
        playback[object] = clip->frames;
    }
    return clip;
}

static uint32 loop_clip(uint32 object, TOD_CLIP *clip, uint32 *frame)
{
    if ((sint32)*frame < (sint32)(clip->duration + clip->start))
        return 1;
    *frame = clip->start;
    playback[object] = clip->frames;
    return 0;
}

static uint32 advance_actor_animation(uint32 object, uint32 sequence, uint32 *frame)
{
    TOD_CLIP *clip;
    FUNCTION_MARKER(0x8001B2F8, "SLUS_004.64");
    clip = select_clip(object, sequence, frame);
    apply_tod_frame(*frame, &playback[object], &actor_models[object], actor_models[object].resource);
    ++*frame;
    scene_models[object].coord.flg = 0;
    update_model_matrix(&scene_models[object]);
    return loop_clip(object, clip, frame);
}

uint32 step_animation_frames(uint32 object, uint32 sequence, uint32 *frame, uint32 steps)
{
    TOD_CLIP *clip;
    uint32 index;
    FUNCTION_MARKER(0x8001B4B4, "SLUS_004.64");
    clip = select_clip(object, sequence, frame);
    for (index = 0; (sint32)index < (sint32)steps; ++index)
    {
        apply_tod_frame(*frame, &playback[object], &actor_models[object], actor_models[object].resource);
        ++*frame;
    }
    return loop_clip(object, clip, frame);
}

void update_actor_animations(void)
{
    uint32 object;
    FUNCTION_MARKER(0x800315EC, "SLUS_004.64");
    for (object = 1; object < 5; ++object)
    {
        ACTION_QUEUE *queue = &action_queues[object];
        uint32 action;
        if (!queue->active)
            continue;
        action = queue->entries[queue->cursor].id;
        if (action != 0xFFFFFFFF)
        {
            actions[object] = action;
            if (advance_actor_animation(object, action, &frames[object]))
                continue;
            action = queue->entries[queue->cursor].id;
        }
        if (action == 0xFFFFFFFF)
        {
            queue->cursor = 0;
            queue->active = 0;
            frames[object] = 0;
            sequence_ids[object] = action;
            continue;
        }
        if (action == queue->repeat)
        {
            XASSERT(queue->rewind < 32);
            queue->cursor = queue->cursor - queue->rewind & 31;
        }
        else
            queue->cursor = queue->cursor + 1 & 31;
    }
}

uint32 get_actor_animation(uint32 object, uint32 *action, uint32 *frame)
{
    uint32 value;
    FUNCTION_MARKER(0x80032568, "SLUS_004.64");
    if (object >= 8)
        abort();
    value = actions[object];
    *action = value;
    value = frames[object];
    *frame = value;
    return value;
}

void clear_guest_bank_selection(void)
{
    FUNCTION_MARKER(0x8001F0AC, "SLUS_004.64");
    guest_animation_bank = 0;
}

void reset_action_queues(void)
{
    FUNCTION_MARKER(0x80031884, "SLUS_004.64");
    uint32 index;
    for (index = 0; index < 5; ++index)
    {
        ACTION_QUEUE *queue = &action_queues[index];
        queue->entries[0] = (ACTOR_ACTION){0xFFFFFFFF, 1, 0, 0, 0};
        queue->entries[1].id = 0xFFFFFFFF;
        queue->active = 0;
        queue->repeat = 0xFFFFFFFF;
        queue->rewind = 0xFFFFFFFF;
        queue->cursor = 0;
    }
}

uint32 current_action(uint32 index)
{
    FUNCTION_MARKER(0x80031954, "SLUS_004.64");
    const ACTION_QUEUE *queue;
    XASSERT(index < 8);
    queue = &action_queues[index];
    return queue->active ? queue->entries[queue->cursor].id : 0xFFFFFFFF;
}

void append_action(uint32 object, uint32 action, uint32 enabled, uint32 x, uint32 y, uint32 z)
{
    FUNCTION_MARKER(0x800319C0, "SLUS_004.64");
    ACTION_QUEUE *queue;
    uint32 cursor;
    XASSERT(object < 8);
    queue = &action_queues[object];
    cursor = queue->cursor;
    for (uint32 scanned = 0; scanned < 32; ++scanned)
    {
        if (queue->entries[cursor].id == 0xFFFFFFFF)
            break;
        cursor = cursor + 1 & 31;
    }
    queue->active = 1;
    queue->entries[cursor] = (ACTOR_ACTION){action, enabled, x, y, z};
    queue->entries[cursor + 1 & 31].id = 0xFFFFFFFF;
    queue->repeat = 0xFFFFFFFF;
    queue->rewind = 0xFFFFFFFF;
}

void set_next_action(uint32 object, uint32 action, uint32 enabled, uint32 x, uint32 y, uint32 z)
{
    FUNCTION_MARKER(0x80031B14, "SLUS_004.64");
    ACTION_QUEUE *queue;
    uint32 cursor;
    XASSERT(object < 8);
    queue = &action_queues[object];
    cursor = queue->cursor;
    cursor = cursor + 1 & 31;
    queue->active = 1;
    queue->entries[cursor] = (ACTOR_ACTION){action, enabled, x, y, z};
    queue->entries[cursor + 1 & 31].id = 0xFFFFFFFF;
    queue->repeat = 0xFFFFFFFF;
    queue->rewind = 0xFFFFFFFF;
}

void start_action(uint32 object, uint32 action, uint32 enabled, uint32 x, uint32 y, uint32 z)
{
    FUNCTION_MARKER(0x80031C20, "SLUS_004.64");
    ACTION_QUEUE *queue;
    uint32 cursor;
    XASSERT(object < 8);
    queue = &action_queues[object];
    cursor = queue->cursor;
    queue->active = 1;
    queue->entries[cursor] = (ACTOR_ACTION){action, enabled, x, y, z};
    queue->entries[cursor + 1 & 31].id = 0xFFFFFFFF;
    queue->repeat = 0xFFFFFFFF;
    queue->rewind = 0;
}

static void append_animation(uint32 object, uint32 action)
{
    FUNCTION_MARKER(0x80031D18, "SLUS_004.64");
    append_action(object, action, 1, 0, 0, 0);
}

void loop_next_animation(uint32 object, uint32 action)
{
    FUNCTION_MARKER(0x80031E68, "SLUS_004.64");
    set_next_animation(object, action);
    repeat_action(object, action);
}

void loop_animation(uint32 object, uint32 action)
{
    FUNCTION_MARKER(0x80031EA4, "SLUS_004.64");
    start_animation(object, action);
    repeat_action(object, action);
}

void queue_animation_pair(uint32 object, uint32 action0, uint32 action1)
{
    FUNCTION_MARKER(0x80031EE0, "SLUS_004.64");
    set_next_animation(object, action0);
    append_animation(object, action1);
    repeat_action(object, action1);
}

void start_animation_pair(uint32 object, uint32 action0, uint32 action1)
{
    FUNCTION_MARKER(0x80031F28, "SLUS_004.64");
    start_animation(object, action0);
    set_next_animation(object, action1);
    repeat_action(object, action1);
}

void queue_animation_triple(uint32 object, uint32 action0, uint32 action1, uint32 final_action)
{
    FUNCTION_MARKER(0x80031F70, "SLUS_004.64");
    set_next_animation(object, action0);
    append_animation(object, action1);
    append_animation(object, final_action);
    repeat_action(object, final_action);
}

void start_animation_triple(uint32 object, uint32 action0, uint32 action1, uint32 final_action)
{
    FUNCTION_MARKER(0x80031FD0, "SLUS_004.64");
    start_animation(object, action0);
    set_next_animation(object, action1);
    append_animation(object, final_action);
    repeat_action(object, final_action);
}

static void set_next_animation(uint32 object, uint32 action)
{
    FUNCTION_MARKER(0x80032030, "SLUS_004.64");
    set_next_action(object, action, 1, 0, 0, 0);
}

static void start_animation(uint32 object, uint32 action)
{
    FUNCTION_MARKER(0x8003213C, "SLUS_004.64");
    start_action(object, action, 1, 0, 0, 0);
}

void loop_action(uint32 object, uint32 action, uint32 enabled, uint32 x, uint32 y, uint32 z)
{
    FUNCTION_MARKER(0x8003222C, "SLUS_004.64");
    ACTION_QUEUE *queue;
    uint32 cursor;
    XASSERT(object < 8);
    queue = &action_queues[object];
    cursor = queue->cursor;
    queue->active = 1;
    queue->entries[cursor] = (ACTOR_ACTION){action, enabled, x, y, z};
    queue->entries[cursor + 1 & 31].id = 0xFFFFFFFF;
    queue->repeat = action;
    queue->rewind = 0;
}

void repeat_action(uint32 object, uint32 value)
{
    FUNCTION_MARKER(0x80032320, "SLUS_004.64");
    XASSERT(object < 8);
    action_queues[object].rewind = 0;
    action_queues[object].repeat = value;
}

void rewind_actions(uint32 object, uint32 step, uint32 match)
{
    FUNCTION_MARKER(0x80032354, "SLUS_004.64");
    XASSERT(object < 8);
    action_queues[object].rewind = step;
    action_queues[object].repeat = match;
}

uint32 action_step_x(uint32 object)
{
    FUNCTION_MARKER(0x8003240C, "SLUS_004.64");
    const ACTION_QUEUE *queue;
    XASSERT(object < 8);
    queue = &action_queues[object];
    return queue->entries[queue->cursor].x;
}

uint32 action_step_y(uint32 object)
{
    FUNCTION_MARKER(0x8003244C, "SLUS_004.64");
    const ACTION_QUEUE *queue;
    XASSERT(object < 8);
    queue = &action_queues[object];
    return queue->entries[queue->cursor].y;
}

uint32 action_step_z(uint32 object)
{
    FUNCTION_MARKER(0x8003248C, "SLUS_004.64");
    const ACTION_QUEUE *queue;
    XASSERT(object < 8);
    queue = &action_queues[object];
    return queue->entries[queue->cursor].z;
}

void script_action(uint32 object, sint32 mode, uint32 action, uint32 x, uint32 y, uint32 z)
{
    FUNCTION_MARKER(0x800324CC, "SLUS_004.64");
    if (mode == 0)
        start_action(object, action, 1, x, y, z);
    else if (mode == 1)
        set_next_action(object, action, 1, x, y, z);
    else if (mode == 2)
        append_action(object, action, 1, x, y, z);
}

void reset_actor_actions(void)
{
    FUNCTION_MARKER(0x80016690, "SLUS_004.64");
    reset_action_queues();
    loop_action(1, 0, 1, 0, 0, 0);
    loop_action(2, 0, 1, 0, 0, 0);
    loop_action(3, 26, 1, 0, 0, 0);
    if (!battle_active)
        loop_action(4, 0, 1, 0, 0, 0);
    else
        loop_enemy_idle(NULL);
}

void restore_actor_action(uint32 object, uint32 action)
{
    uint32 selected;
    FUNCTION_MARKER(0x80019378, "SLUS_004.64");
    selected = action;
    if (object != 3)
    {
        if (action == 32 || action == 34)
            selected = 32;
        else if (action - 1 < 26 || action - 35 < 2 || action - 37 < 2 || action == 39)
            selected = 0;
    }
    else if (actor_mode[3] != 0)
        selected = 26;
    start_action(object, selected, 1, 0, 0, 0);
    repeat_action(object, selected);
}

uint32 loop_enemy_idle(uint32 *queued_action)
{
    uint32 action;
    FUNCTION_MARKER(0x8002AC0C, "SLUS_004.64");
    action = battle_action_base + 4;
    loop_action(4, action, 1, 0, 0, 0);
    actor_mode[4] = 4;
    if (queued_action != NULL)
        *queued_action = action;
    return 4;
}
