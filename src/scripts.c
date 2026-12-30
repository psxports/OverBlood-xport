#include <assert.h>

#include "functions.h"

static void set_script_option_85(uint32 value);

SCENE_EVENTS scene_events;

_Static_assert(sizeof(MAC_PROGRAM) == 0x80E8, "MAC file capacity");

MAC_PROGRAM room_programs[2];
SCRIPT_STATE scripts;
SCRIPT_SAVE script_save;
uint32 actor_ground_model[8];

void initialize_party(void)
{
    FUNCTION_MARKER(0x80017884, "SLUS_004.64");
    script_save.info[INFO_ACTOR] = 1;
    script_save.info[INFO_PARTNER] = 3;
    script_save.info[INFO_ROOM] = 0;
    scripts.loading = 0;
    scripts.current = 0;
}

static uint32 get_save_flag(uint32 bit)
{
    FUNCTION_MARKER(0x80032778, "SLUS_004.64");
    XASSERT(bit < 16384);
    return script_save.flags[bit >> 5] >> (bit & 31) & 1;
}

static uint32 set_save_flag(uint32 bit, uint32 enabled)
{
    uint32 value;
    uint32 mask;
    FUNCTION_MARKER(0x8003271C, "SLUS_004.64");
    XASSERT(bit < 16384);
    value = script_save.flags[bit >> 5];
    mask = (uint32)1 << (bit & 31);
    value = enabled != 0 ? value | mask : value & ~mask;
    script_save.flags[bit >> 5] = value;
    return value;
}

uint32 room_animation_flag(uint32 object, uint32 index)
{
    FUNCTION_MARKER(0x800353EC, "SLUS_004.64");
    return get_save_flag((object << 6) + index + 200);
}

static uint32 set_room_animation_flag(uint32 index, uint32 base, uint32 enabled)
{
    FUNCTION_MARKER(0x800353C0, "SLUS_004.64");
    return set_save_flag((index << 6) + base + 200, enabled);
}

static uint32 mark_item_obtained(uint32 bit)
{
    FUNCTION_MARKER(0x800353A0, "SLUS_004.64");
    return set_save_flag(bit, 1);
}

uint32 mark_room_visited(uint32 bit)
{
    FUNCTION_MARKER(0x8003537C, "SLUS_004.64");
    return set_save_flag(bit + 50, 1);
}

static uint32 *script_field(uint32 kind, uint32 index, uint32 field)
{
    switch (kind)
    {
        case 1:
            XASSERT(index + field < 128);
            return &scripts.work[index + field];
        case 2:
            XASSERT(index + field < 256);
            return &script_save.work[index + field];
        case 3:
            XASSERT(index + field < 64);
            return &script_save.info[index + field];
        case 10:
            XASSERT(index + field < 8);
            return &actor_ground_model[index + field];
        case 5:
            XASSERT(index < 100 && field < 11);
            switch (field)
            {
                case 0:
                    return &collisions[index].active;
                case 1:
                    return &collisions[index].kind;
                case 2:
                    return &collisions[index].x0;
                case 3:
                    return &collisions[index].z0;
                case 4:
                    return &collisions[index].x1;
                case 5:
                    return &collisions[index].z1;
                case 6:
                    return &collisions[index].event;
                case 7:
                    return &collisions[index].reserved;
                case 8:
                    return &collisions[index].owner;
                case 9:
                    return &collisions[index].enabled;
                case 10:
                    return &collisions[index].floor_mask;
                default:
                    abort();
            }
        case 4:
            XASSERT(index < 64 && field < 16);
            switch (field)
            {
                case 0:
                    return &room_animations[index].state;
                case 1:
                    return &room_animations[index].object;
                case 2:
                    return &room_animations[index].transform;
                case 3:
                    return &room_animations[index].axis;
                case 4:
                    return &room_animations[index].factor;
                case 5:
                    return &room_animations[index].speed;
                case 6:
                    return &room_animations[index].lower;
                case 7:
                    return &room_animations[index].upper;
                case 8:
                    return &room_animations[index].loop;
                case 9:
                    return &room_animations[index].reverse;
                case 10:
                    return &room_animations[index].reset_value;
                case 11:
                    return &room_animations[index].end_direction;
                case 12:
                    return &room_animations[index].next_group;
                case 13:
                    return &room_animations[index].group;
                case 14:
                    return &room_animations[index].next_delay;
                case 15:
                    return &room_animations[index].delay;
                default:
                    abort();
            }
        case 6:
            XASSERT(index < 64 && field < 14);
            switch (field)
            {
                case 0:
                    return &room_cameras[index].active;
                case 1:
                    return &room_cameras[index].follow_actor;
                case 2:
                    return &room_cameras[index].priority;
                case 3:
                    return &room_cameras[index].floor;
                case 4:
                    return &room_cameras[index].x;
                case 5:
                    return &room_cameras[index].y;
                case 6:
                    return &room_cameras[index].z;
                case 7:
                    return &room_cameras[index].target_x;
                case 8:
                    return &room_cameras[index].target_y;
                case 9:
                    return &room_cameras[index].target_z;
                case 10:
                    return &room_cameras[index].min_x;
                case 11:
                    return &room_cameras[index].min_z;
                case 12:
                    return &room_cameras[index].max_x;
                case 13:
                    return &room_cameras[index].max_z;
                default:
                    abort();
            }
        case 7:
            XASSERT(index < 3 && field < 7);
            return &world.lights[index][field];
        case 8:
            XASSERT(index + field < 64);
            return &world.objects[index + field].floor_mask;
        case 9:
            XASSERT(index + field < 64);
            return &world.objects[index + field].push_flags;
        case 11:
            XASSERT(index < 32 && field < 7);
            return &world.placements[index][field];
        case 12:
            XASSERT(index < 32 && field < 13);
            switch (field)
            {
                case 0:
                    return &model_effects[index].active;
                case 1:
                    return &model_effects[index].flags;
                case 2:
                    return &model_effects[index].model;
                case 3:
                    return &model_effects[index].parent;
                case 4:
                    return &model_effects[index].x;
                case 5:
                    return &model_effects[index].y;
                case 6:
                    return &model_effects[index].z;
                case 7:
                    return &model_effects[index].scale_x;
                case 8:
                    return &model_effects[index].scale_y;
                case 9:
                    return &model_effects[index].scale_z;
                case 10:
                    return &model_effects[index].pitch;
                case 11:
                    return &model_effects[index].yaw;
                case 12:
                    return &model_effects[index].roll;
                default:
                    abort();
            }
        case 13:
            XASSERT(index + field < 64);
            return &world.objects[index + field].draw_mode;
        default:
            abort();
    }
}

void load_room_program(uint32 slot, const uint8 *source, uint32 bytes)
{
    MAC_PROGRAM *program;
    if (slot >= 2 || bytes < 32 || bytes > sizeof(MAC_PROGRAM) || bytes & 3)
        abort();
    program = &room_programs[slot];
    memcpy(program, source, bytes);
    if (program->entry_count > 128 || program->code_start != 8 + program->entry_count || program->code_start > bytes / 4 || program->code_bytes != bytes - program->code_start * 4)
        abort();
    scripts.loaded[slot] = 1;
}

sint32 index_room_macros(uint32 object)
{
    const MAC_PROGRAM *program;
    sint32 count;
    uint32 index;
    uint32 selected;
    FUNCTION_MARKER(0x800346A0, "SLUS_004.64");
    XASSERT(object < 2);
    program = &room_programs[object];
    count = program->entry_count;
    XASSERT((uint32)count <= 128);
    selected = 0;
    for (index = 0; (sint32)index < count; ++index)
    {
        if (program->entries_and_code[index])
        {
            debug_macros[selected] = index;
            ++selected;
            scripts.available[index] = 1;
        }
        else
            scripts.available[index] = 0;
    }
    debug_macros[selected] = 0xFFFFFFFF;
    return -1;
}

static uint32 *resolve_script_operand(const uint32 *descriptor, uint32 *literal)
{
    static const uint32 source_widths[14] = {0, 1, 1, 1, 16, 11, 14, 7, 1, 1, 1, 7, 13, 1};
    uint32 kind, field, source, add, value, offset;
    FUNCTION_MARKER(0x8003474C, "SLUS_004.64");
    kind = descriptor[0] & 255;
    field = descriptor[0] >> 8 & 255;
    source = descriptor[0] >> 16 & 255;
    add = descriptor[0] >> 24;
    value = descriptor[1];
    /* Frozen MAC inputs establish the descriptor type domain */
    assert(kind < 14);
    if (kind == 0)
    {
        *literal = value;
        return literal;
    }
    assert(source < 14);
    if (field == 255)
        field = 0;
    if (source != 0)
    {
        if (source_widths[source] > 1)
        {
            offset = add == 255 ? 0 : add;
            value = *script_field(source, value, offset);
        }
        else
        {
            value = *script_field(source, value, 0);
            if (add != 255)
                value += add;
        }
    }
    return script_field(kind, value, field);
}

void run_room_script(uint32 object, uint32 mode)
{
    uint32 *operands[16];
    uint32 literals[16], returns[32], values[7];
    const MAC_PROGRAM *program;
    const uint32 *code;
    uint32 code_words, pc, initial_pc, index, opcode, count;
    uint32 running, depth, equal, greater_equal, value, offset, counter;
    FUNCTION_MARKER(0x80032D68, "SLUS_004.64");
    XASSERT(object < 2 && mode < 128);
    if (!scripts.loaded[object])
        return;
    if (scripts.available[mode] == 0)
        return;
    program = &room_programs[object];
    code = program->entries_and_code + program->entry_count;
    code_words = program->code_bytes / 4;
    value = program->entries_and_code[mode];
    pc = value;
    initial_pc = pc;
    if (value == 0)
        return;
    running = 1;
    depth = 0;
    /* Frozen MAC control flow defines flags before every use */
    do
    {
        if (game.exit_code == 100)
            return;
        if (pc >= code_words)
            abort();
        scripts.instruction_offset = pc - initial_pc;
        scripts.command = code[pc++];
        opcode = scripts.command & 0xFFFF;
        count = scripts.command >> 16;
        if (count > 16 || count * 2 > code_words - pc)
            abort();
        for (index = 0; index < count; ++index)
        {
            operands[index] = resolve_script_operand(code + pc, &literals[index]);
            pc += 2;
        }
        switch (opcode)
        {
            case 0x00:
                running = 0;
                break;
            case 0x01:
                values[1] = *operands[1];
                *operands[0] = values[1];
                break;
            case 0x02:
                values[0] = *operands[0];
                values[1] = *operands[1];
                *operands[0] = values[0] + values[1];
                break;
            case 0x03:
                values[0] = *operands[0];
                values[1] = *operands[1];
                *operands[0] = values[0] - values[1];
                break;
            case 0x0E:
                values[0] = *operands[0];
                values[1] = *operands[1];
                *operands[0] = values[0] * values[1];
                break;
            case 0x68:
                values[0] = *operands[0];
                values[1] = *operands[1];
                *operands[0] = values[0] & values[1];
                break;
            case 0x69:
                values[0] = *operands[0];
                values[1] = *operands[1];
                *operands[0] = values[0] | values[1];
                break;
            case 0x6A:
                values[0] = *operands[0];
                values[1] = *operands[1];
                *operands[0] = values[0] ^ values[1];
                break;
            case 0x04:
                values[0] = *operands[0];
                values[1] = *operands[1];
                equal = values[0] == values[1];
                greater_equal = (sint32)values[0] >= (sint32)values[1];
                break;
            case 0x05:
                values[0] = *operands[0];
                pc = values[0];
                break;
            case 0x06:
                if (equal != 0)
                {
                    values[0] = *operands[0];
                    pc = values[0];
                }
                break;
            case 0x07:
                if (equal == 0)
                {
                    values[0] = *operands[0];
                    pc = values[0];
                }
                break;
            case 0x08:
                if (greater_equal != 0)
                {
                    values[0] = *operands[0];
                    pc = values[0];
                }
                break;
            case 0x09:
                if (greater_equal == 0)
                {
                    values[0] = *operands[0];
                    pc = values[0];
                }
                break;
            case 0x0A:
                if (depth >= 32)
                    abort();
                returns[depth] = pc;
                ++depth;
                values[0] = *operands[0];
                pc = values[0];
                break;
            case 0x0B:
                if (depth != 0)
                {
                    --depth;
                    pc = returns[depth];
                }
                break;
            case 0x0C:
                greater_equal = 1;
                break;
            case 0x0D:
                greater_equal = 0;
                break;
            case 0x0F:
                values[0] = *operands[0];
                values[1] = *operands[1];
                value = geometry_divide(values[0], values[1]);
                *operands[0] = value;
                break;
            case 0x10:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                values[3] = *operands[3];
                set_model_position(values[0], values[1], values[2], values[3]);
                break;
            case 0x13:
                values[0] = *operands[0];
                set_party_floor(values[0]);
                break;
            case 0x14:
                values[0] = *operands[0];
                show_acquired_item(values[0]);
                break;
            case 0x17:
                values[0] = *operands[0];
                clear_item(values[0]);
                break;
            case 0x19:
                values[0] = *operands[0];
                equip_item_model(values[0]);
                break;
            case 0x1A:
                reset_messages();
                break;
            case 0x1B:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                queue_message(values[0], values[1], values[2]);
                break;
            case 0x1C:
                start_messages();
                break;
            case 0x1F:
                disable_player_input();
                break;
            case 0x20:
                enable_player_input();
                break;
            case 0x21:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_save_flag(values[0], values[1]);
                break;
            case 0x23:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                set_model_component(values[0], values[1], values[2]);
                break;
            case 0x25:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                add_model_component(values[0], values[1], values[2]);
                break;
            case 0x26:
                values[0] = *operands[0];
                lock_camera(values[0]);
                break;
            case 0x27:
                values[0] = *operands[0];
                values[1] = *operands[1];
                attach_camera(values[0], values[1]);
                break;
            case 0x28:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                set_camera_eye(values[0], values[1], values[2]);
                break;
            case 0x2A:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                set_camera_target(values[0], values[1], values[2]);
                break;
            case 0x2C:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_model_visible(values[0], values[1]);
                break;
            case 0x2D:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                set_part_visible(values[0], values[1], values[2]);
                break;
            case 0x2E:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_animation_state(values[0], values[1]);
                break;
            case 0x30:
                assert(count != 0);
                reset_animation_component(code[pc - 1]);
                break;
            case 0x37:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                rewind_actions(values[0], values[1], values[2]);
                break;
            case 0x3D:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                set_room_animation_flag(values[0], values[1], values[2]);
                break;
            case 0x41:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                values[3] = *operands[3];
                start_camera_move(values[0], values[1], values[2], values[3]);
                break;
            case 0x42:
                values[0] = *operands[0];
                values[1] = *operands[1];
                assign_party_roles(values[0], values[1]);
                break;
            case 0x46:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                values[3] = *operands[3];
                set_light_color(values[0], values[1], values[2], values[3]);
                break;
            case 0x47:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                values[3] = *operands[3];
                set_light_direction(values[0], values[1], values[2], values[3]);
                break;
            case 0x48:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                set_room_ambient(values[0], values[1], values[2]);
                break;
            case 0x4B:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                start_panel(values[0], values[1], values[2]);
                break;
            case 0x4D:
                values[0] = *operands[0];
                set_camera_mode(values[0]);
                break;
            case 0x4E:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_actor_mode(values[0], values[1]);
                break;
            case 0x51:
                values[0] = *operands[0];
                select_guest_animations(values[0]);
                break;
            case 0x53:
                values[0] = *operands[0];
                play_sound(values[0]);
                break;
            case 0x54:
            case 0x72:
                values[0] = *operands[0];
                fade_scene_out(values[0]);
                break;
            case 0x55:
            case 0x73:
                values[0] = *operands[0];
                fade_scene_in(values[0]);
                break;
            case 0x56:
                values[0] = *operands[0];
                set_scene_exit(values[0]);
                break;
            case 0x58:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                set_draining_bar(values[0], values[1], values[2]);
                break;
            case 0x59:
                values[0] = *operands[0];
                adjust_health(values[0]);
                break;
            case 0x5A:
                values[0] = *operands[0];
                values[1] = *operands[1];
                enable_camera_mode(values[0], values[1]);
                break;
            case 0x5B:
                values[0] = *operands[0];
                set_party_footsteps(values[0]);
                break;
            case 0x5D:
                values[0] = *operands[0];
                stop_sound(values[0]);
                break;
            case 0x5F:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_actor_display_height(values[0], values[1]);
                break;
            case 0x61:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_model_parent(values[0], values[1]);
                break;
            case 0x62:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                set_part_parent(values[0], values[1], values[2]);
                break;
            case 0x66:
                close_panel();
                break;
            case 0x6F:
                values[0] = *operands[0];
                set_party_scale(values[0]);
                break;
            case 0x70:
                values[0] = *operands[0];
                select_floor_audio(values[0]);
                break;
            case 0x71:
                values[0] = *operands[0];
                set_room_transition(values[0]);
                break;
            case 0x74:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_camera_height_limits(values[0], values[1]);
                break;
            case 0x77:
                values[0] = *operands[0];
                set_party_split(values[0]);
                break;
            case 0x78:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_actor_floor(values[0], values[1]);
                break;
            case 0x7C:
                values[0] = *operands[0];
                start_battle(values[0]);
                break;
            case 0x7E:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_countdown(values[0], values[1]);
                break;
            case 0x80:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                set_camera_shake(values[0], values[1], values[2]);
                break;
            case 0x81:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_actor_footsteps(values[0], values[1]);
                break;
            case 0x82:
                values[0] = *operands[0];
                set_alternate_movement(values[0]);
                break;
            case 0x83:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_paired_effects(values[0], values[1]);
                break;
            case 0x84:
                values[0] = *operands[0];
                set_scrolling_scene(values[0]);
                break;
            case 0x85:
                values[0] = *operands[0];
                set_script_option_85(values[0]);
                break;
            case 0x89:
                finish_battle();
                break;
            case 0x8A:
                values[0] = *operands[0];
                set_ending(values[0]);
                break;
            case 0x8C:
                values[0] = *operands[0];
                values[1] = *operands[1];
                play_sound_at_volume(values[0], values[1]);
                break;
            case 0x8D:
                values[0] = *operands[0];
                values[1] = *operands[1];
                set_sound_volume(values[0], values[1]);
                break;
            case 0x18:
                values[0] = *operands[0];
                value = item_count(values[0]);
                *operands[1] = value;
                break;
            case 0x22:
                values[0] = *operands[0];
                value = get_save_flag(values[0]);
                *operands[1] = value;
                value = *operands[1];
                equal = value == 0;
                break;
            case 0x24:
                values[0] = *operands[0];
                values[1] = *operands[1];
                value = get_model_component(values[0], values[1]);
                *operands[2] = value;
                break;
            case 0x2F:
                values[0] = *operands[0];
                value = animation_state(values[0]);
                *operands[1] = value;
                value = *operands[1];
                equal = value == 0;
                break;
            case 0x3E:
                values[0] = *operands[0];
                values[1] = *operands[1];
                value = room_animation_flag(values[0], values[1]);
                *operands[2] = value;
                value = *operands[2];
                equal = value == 0;
                break;
            case 0x63:
                value = get_health();
                *operands[0] = value;
                break;
            case 0x64:
                value = xa_mode();
                *operands[0] = value;
                break;
            case 0x7D:
                value = in_battle();
                *operands[0] = value;
                break;
            case 0x7F:
                value = countdown_seconds();
                *operands[0] = value;
                break;
            case 0x8F:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                values[3] = *operands[3];
                value = collision_distance_xz(values[0], values[1], values[2], values[3]);
                *operands[4] = value;
                break;
            case 0x91:
                value = xa_elapsed_sectors();
                *operands[0] = value;
                break;
            case 0x33:
                values[0] = *operands[0];
                script_save.info[INFO_ACTOR] = values[0];
                break;
            case 0x5C:
                values[0] = *operands[0];
                world.load_lighting = values[0];
                break;
            case 0x67:
                values[0] = *operands[0];
                progress.special_action_enabled = values[0];
                break;
            case 0x79:
                values[0] = *operands[0];
                save_enabled = values[0];
                break;
            case 0x88:
                values[0] = *operands[0];
                room_subdivision = values[0];
                break;
            case 0x90:
                values[0] = *operands[0];
                inventory.charges = values[0];
                break;
            case 0x34:
                value = script_save.info[INFO_ACTOR];
                *operands[0] = value;
                break;
            case 0x44:
                value = world.current_floor;
                *operands[0] = value;
                break;
            case 0x4F:
                value = base_animation_count;
                *operands[0] = value;
                break;
            case 0x50:
                value = room_animation_end;
                *operands[0] = value;
                break;
            case 0x86:
                value = camera_shake_y;
                *operands[0] = value;
                break;
            case 0x11:
                model_effects[0].active = 0xFFFFFFFF;
                values[1] = room_transition;
                values[0] = *operands[0];
                change_room(object, values[0], values[1]);
                values[0] = *operands[0];
                mark_room_visited(values[0]);
                break;
            case 0x12:
                model_effects[0].active = 0xFFFFFFFF;
                values[1] = room_transition;
                values[0] = *operands[0];
                change_room(object, values[0], values[1]);
                values[1] = *operands[1];
                set_party_floor(values[1]);
                values[0] = script_save.info[INFO_ACTOR];
                values[2] = *operands[2];
                values[3] = *operands[3];
                set_model_xz(values[0], values[2], values[3]);
                values[0] = *operands[0];
                mark_room_visited(values[0]);
                break;
            case 0x5E:
                model_effects[0].active = 0xFFFFFFFF;
                values[1] = room_transition;
                values[0] = *operands[0];
                change_room(object, values[0], values[1]);
                values[1] = *operands[1];
                set_party_floor(values[1]);
                values[2] = *operands[2];
                values[0] = script_save.info[INFO_ACTOR];
                offset = values[2];
                XASSERT(offset < 32);
                values[1] = world.placements[offset][1];
                values[2] = world.placements[offset][3];
                set_model_xz(values[0], values[1], values[2]);
                values[2] = *operands[2];
                values[0] = script_save.info[INFO_ACTOR];
                offset = values[2];
                XASSERT(offset < 32);
                values[1] = world.placements[offset][4];
                values[2] = world.placements[offset][5];
                values[3] = world.placements[offset][6];
                set_placement_position(values[0], values[1], values[2], values[3]);
                values[0] = *operands[0];
                mark_room_visited(values[0]);
                break;
            case 0x6D:
                model_effects[0].active = 0xFFFFFFFF;
                values[1] = room_transition;
                values[0] = *operands[0];
                load_script_room(object, values[0], values[1]);
                break;
            case 0x15:
                do
                {
                    if (mode != 4 && (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0))
                        break;
                    update_scene_frame();
                } while (inventory.mode != 0);
                value = inventory.response;
                *operands[0] = value;
                break;
            case 0x7B:
                do
                {
                    if (mode != 4 && (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0))
                        break;
                    update_scene_frame();
                } while (inventory.mode != 0);
                value = prompt_selection;
                *operands[0] = value;
                break;
            case 0x16:
                values[0] = *operands[0];
                add_item(values[0]);
                values[0] = *operands[0];
                mark_item_obtained(values[0]);
                break;
            case 0x1D:
                for (;;)
                {
                    if (mode != 4 && (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0))
                        break;
                    if ((sint32)messages.remaining <= 0)
                    {
                        if (messages.entries[messages.read_pos].duration == 0xFFFFFFFF)
                            break;
                    }
                    update_scene_frame();
                }
                break;
            case 0x1E:
                values[0] = *operands[0];
                counter = 0;
                if ((sint32)values[0] > 0)
                {
                    do
                    {
                        if (mode != 4 && (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0))
                            break;
                        ++counter;
                        update_scene_frame();
                        values[0] = *operands[0];
                    } while ((sint32)counter < (sint32)values[0]);
                }
                break;
            case 0x29:
                get_camera_eye(operands[0], operands[1], operands[2]);
                break;
            case 0x2B:
                get_camera_target(operands[0], operands[1], operands[2]);
                break;
            case 0x36:
                values[0] = *operands[0];
                get_actor_animation(values[0], operands[1], operands[2]);
                break;
            case 0x3F:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                values[3] = *operands[3];
                local_point_to_world(values[0], values[1], values[2], values[3], operands[4], operands[5], operands[6]);
                break;
            case 0x40:
                values[0] = *operands[0];
                get_action_event(values[0], operands[1], operands[2], operands[3], operands[4]);
                break;
            case 0x31:
                disable_loading_sprite();
                values[0] = *operands[0];
                values[1] = *operands[1];
                load_actor_model(values[0], values[1]);
                break;
            case 0x32:
                values[0] = *operands[0];
                break;
            case 0x35:
                values[4] = *operands[4];
                values[5] = *operands[5];
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                values[3] = *operands[3];
                script_action(values[0], values[1], values[2], values[3], values[4], values[5]);
                break;
            case 0x49:
                values[4] = *operands[4];
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                values[3] = *operands[3];
                set_room_fog(values[0], values[1], values[2], values[3], values[4]);
                break;
            case 0x38:
                values[0] = *operands[0];
                values[1] = *operands[1];
                action_queues[values[0]].active = values[1];
                break;
            case 0x3B:
                values[0] = *operands[0];
                values[1] = *operands[1];
                XASSERT(values[0] < 8);
                party.available[values[0]] = values[1];
                break;
            case 0x39:
                stop_xa_track();
                values[0] = *operands[0];
                play_scene_movie(values[0]);
                apply_room_lighting();
                break;
            case 0x8B:
                stop_xa_track();
                values[0] = *operands[0];
                values[1] = *operands[1];
                play_scene_movies(values[0], values[1]);
                apply_room_lighting();
                break;
            case 0x8E:
                stop_xa_track();
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                play_transition_movies(values[0], values[1], values[2], object);
                break;
            case 0x4A:
                apply_room_lighting();
                break;
            case 0x3A:
                values[0] = *operands[0];
                play_xa_music(values[0], 0);
                break;
            case 0x57:
                values[0] = *operands[0];
                play_voice(values[0], 0);
                break;
            case 0x3C:
                values[0] = *operands[0];
                finish_room_animation(values[0]);
                update_room_animations();
                break;
            case 0x43:
                value = script_save.info[INFO_ACTOR];
                *operands[0] = value;
                value = script_save.info[INFO_PARTNER];
                *operands[1] = value;
                break;
            case 0x45:
                values[0] = *operands[0];
                XASSERT(values[0] < 8);
                value = world.floor_height[values[0]];
                *operands[1] = value;
                break;
            case 0x4C:
                for (;;)
                {
                    value = panel_phase();
                    if (value == 0 && panel_restore == 2)
                        break;
                    if (mode != 4 && (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0))
                        break;
                    update_scene_frame();
                }
                break;
            case 0x52:
                for (;;)
                {
                    values[0] = *operands[0];
                    if (action_queues[values[0]].active == 0)
                        break;
                    if (mode != 4 && (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0))
                        break;
                    update_scene_frame();
                }
                break;
            case 0x65:
                for (;;)
                {
                    if (xa_mode() == 0)
                        break;
                    if (mode != 4 && (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0))
                        break;
                    update_scene_frame();
                }
                break;
            case 0x6E:
                for (;;)
                {
                    if (camera_moving() != 1)
                        break;
                    if (mode != 4 && (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0))
                        break;
                    update_scene_frame();
                }
                break;
            case 0x92:
                for (;;)
                {
                    value = xa_elapsed_sectors();
                    values[0] = *operands[0];
                    if ((sint32)value >= (sint32)values[0])
                        break;
                    if (mode != 4 && (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0))
                        break;
                    update_scene_frame();
                }
                break;
            case 0x6B:
                values[0] = *operands[0];
                *operands[0] = ~values[0];
                break;
            case 0x6C:
                value = poll_pad();
                *operands[0] = value;
                break;
            case 0x75:
                values[0] = *operands[0];
                values[1] = *operands[1];
                values[2] = *operands[2];
                script_action(values[0], values[1], values[2], 0, 0, 0);
                break;
            case 0x76:
                values[0] = *operands[0];
                counter = 0;
                if ((sint32)values[0] > 0)
                {
                    do
                    {
                        present_modal_frame(1);
                        values[0] = *operands[0];
                        ++counter;
                    } while ((sint32)counter < (sint32)values[0]);
                }
                break;
            case 0x7A:
                values[0] = *operands[0];
                values[1] = *operands[1];
                open_item_prompt(values[0], values[1], 0);
                break;
            case 0x87:
                values[2] = *operands[2];
                values[0] = *operands[0];
                values[1] = *operands[1];
                add_model_component(values[0], values[1], 0 - values[2]);
                break;
            case 0x60:
            default:
                break;
        }
        if (mode != 4 && (frame_clock.timer_mode == 2 || game.exit_code != 0 || game.ending != 0))
            running = 0;
    } while (running != 0);
}

void clear_scene_events(void)
{
    FUNCTION_MARKER(0x80024090, "SLUS_004.64");
    scene_events.push = 0;
    scene_events.second_push = 0;
    scene_events.contact = 0;
    scene_events.item = 0;
    scene_events.second_item = 0;
}

void dispatch_contact_event(void)
{
    uint32 script;
    uint32 object;
    FUNCTION_MARKER(0x80015FA0, "SLUS_004.64");
    script = scene_events.contact;
    if (script != 0)
    {
        object = scripts.current;
        script_save.info[INFO_EVENT_KIND] = 0;
        script_save.info[INFO_EVENT_SCRIPT] = script;
        script_save.info[INFO_EVENT_PARAMETER] = 0;
        run_room_script(object, script);
        script_save.info[INFO_EVENT_PARAMETER] = 0;
        script_save.info[INFO_EVENT_SCRIPT] = 0;
        script_save.info[INFO_EVENT_KIND] = 0;
        scene_events.contact = 0;
    }
}

static void dispatch_push_events(void)
{
    uint32 push_script;
    uint32 extra_script;
    uint32 script;
    uint32 object;
    uint32 input;
    FUNCTION_MARKER(0x80015E28, "SLUS_004.64");
    push_script = scene_events.push;
    extra_script = scene_events.second_push;
    if (push_script != 0)
    {
        object = scripts.current;
        script_save.info[INFO_EVENT_KIND] = 1;
        script_save.info[INFO_EVENT_SCRIPT] = push_script;
        script_save.info[INFO_EVENT_PARAMETER] = 0;
        run_room_script(object, push_script);
        script_save.info[INFO_EVENT_PARAMETER] = 0;
        script_save.info[INFO_EVENT_SCRIPT] = 0;
        script_save.info[INFO_EVENT_KIND] = 0;
    }
    script = scene_events.second_push;
    if (script != 0 && scene_events.push != script)
    {
        object = scripts.current;
        script_save.info[INFO_EVENT_KIND] = 1;
        script_save.info[INFO_EVENT_SCRIPT] = script;
        script_save.info[INFO_EVENT_PARAMETER] = 0;
        run_room_script(object, script);
        script_save.info[INFO_EVENT_PARAMETER] = 0;
        script_save.info[INFO_EVENT_SCRIPT] = 0;
        script_save.info[INFO_EVENT_KIND] = 0;
    }
    scene_events.push = 0;
    scene_events.second_push = 0;
    if (push_script == 0 && extra_script == 0)
        return;
    input = poll_pad();
    pad_buttons = input;
    while (input & 0x40)
    {
        if (game.exit_code != 0 || game.ending != 0)
            break;
        update_scene_frame();
        script = scene_events.contact;
        if (script != 0)
        {
            object = scripts.current;
            script_save.info[INFO_EVENT_KIND] = 0;
            script_save.info[INFO_EVENT_SCRIPT] = script;
            script_save.info[INFO_EVENT_PARAMETER] = 0;
            run_room_script(object, script);
            script_save.info[INFO_EVENT_PARAMETER] = 0;
            script_save.info[INFO_EVENT_SCRIPT] = 0;
            script_save.info[INFO_EVENT_KIND] = 0;
            scene_events.contact = 0;
        }
        input = pad_buttons;
    }
}

static void dispatch_item_events(void)
{
    uint32 script;
    uint32 object;
    uint32 parameter;
    uint32 mask;
    FUNCTION_MARKER(0x80015C74, "SLUS_004.64");
    script = scene_events.item;
    script_save.info[11] = 0;
    if (script != 0)
    {
        script_save.info[INFO_EVENT_KIND] = 2;
        parameter = inventory.used_item;
        object = scripts.current;
        script_save.info[INFO_EVENT_SCRIPT] = script;
        script_save.info[INFO_EVENT_PARAMETER] = parameter;
        run_room_script(object, script);
        script_save.info[INFO_EVENT_PARAMETER] = 0;
        script_save.info[INFO_EVENT_SCRIPT] = 0;
        script_save.info[INFO_EVENT_KIND] = 0;
    }
    script = scene_events.second_item;
    if (script != 0 && scene_events.item != script)
    {
        script_save.info[INFO_EVENT_KIND] = 2;
        parameter = inventory.used_item;
        object = scripts.current;
        script_save.info[INFO_EVENT_SCRIPT] = script;
        script_save.info[INFO_EVENT_PARAMETER] = parameter;
        run_room_script(object, script);
        script_save.info[INFO_EVENT_PARAMETER] = 0;
        script_save.info[INFO_EVENT_SCRIPT] = 0;
        script_save.info[INFO_EVENT_KIND] = 0;
    }
    if ((scene_events.item != 0 || scene_events.second_item != 0) && script_save.info[11] == 0 && (sint32)script_save.info[INFO_ACTOR] > 0)
    {
        if (battle_active == 0)
        {
            reset_messages();
            queue_message(script_save.info[INFO_ACTOR] + 1011, 0, 36000);
            start_messages();
            mask = pad_blocked;
            scene_events.item = 0;
            scene_events.second_item = 0;
            pad_blocked = mask | 0x40;
            disable_player_input();
            wait_for_script_messages();
            enable_player_input();
            reset_messages();
        }
        else
        {
            reset_messages();
            queue_message(script_save.info[INFO_ACTOR] + 1011, 0, 60);
            start_messages();
        }
    }
    scene_events.item = 0;
    scene_events.second_item = 0;
}

void dispatch_scene_events(void)
{
    FUNCTION_MARKER(0x80015C44, "SLUS_004.64");
    dispatch_contact_event();
    dispatch_push_events();
    dispatch_item_events();
}

static void set_script_option_85(uint32 value)
{
    FUNCTION_MARKER(0x8001F168, "SLUS_004.64");
    scene_events.option_85 = value;
}
