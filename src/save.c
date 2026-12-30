#include "functions.h"

uint32 save_enabled = 1;

enum
{
    SAVE_VERSION = 7,
    SAVE_DATA_WORDS = 1406
};

GAME_PROGRESS progress;

_Static_assert(sizeof(paired_effects) == 6 * sizeof(uint32), "save layout: paired_effects");
_Static_assert(sizeof(progress.camera_enabled) == 4 * sizeof(uint32), "save layout: progress.camera_enabled");
_Static_assert(sizeof(progress.footstep_set) == 8 * sizeof(uint32), "save layout: progress.footstep_set");
_Static_assert(sizeof(progress.model_banks) == 8 * sizeof(uint32), "save layout: progress.model_banks");
_Static_assert(sizeof(party.available) == 8 * sizeof(uint32), "save layout: party.available");
_Static_assert(sizeof(actor_ground_model) == 8 * sizeof(uint32), "save layout: actor_ground_model");
_Static_assert(sizeof(model_effects) == 416 * sizeof(uint32), "save layout: model_effects");
_Static_assert(sizeof(party.actors) == 44 * sizeof(uint32), "save layout: party.actors");
_Static_assert(sizeof(script_save.info) == 64 * sizeof(uint32), "save layout: script_save.info");
_Static_assert(sizeof(script_save.work) == 256 * sizeof(uint32), "save layout: script_save.work");
_Static_assert(sizeof(script_save.flags) == 512 * sizeof(uint32), "save layout: script_save.flags");
_Static_assert(sizeof(inventory.count) == 50 * sizeof(uint32), "save layout: inventory.count");

static void encode_save(uint32 *data)
{
    data[0] = SAVE_VERSION;
    data[1] = progress.model_y_offset;
    data[2] = progress.elapsed_ticks;
    data[3] = progress.sound_bank;
    data[4] = progress.music;
    data[5] = progress.floor;
    data[6] = party.split;
    data[7] = party.separated_actor;
    data[8] = party.separated_action;
    data[9] = progress.special_action_enabled;
    data[10] = progress.half_scale;
    data[11] = progress.camera_locked;
    data[12] = progress.camera_mode;
    data[13] = progress.equipped_model;
    data[14] = progress.model_code;
    data[15] = progress.camera_max_y;
    data[16] = progress.camera_min_y;
    data[17] = progress.actor_action;
    data[18] = progress.partner_action;
    data[19] = inventory.charges;
    memcpy(data + 20, &paired_effects, sizeof(paired_effects));
    data[26] = inventory.selected;
    memcpy(data + 27, &progress.camera_enabled, sizeof(progress.camera_enabled));
    data[31] = progress.reserved;
    memcpy(data + 32, &progress.footstep_set, sizeof(progress.footstep_set));
    memcpy(data + 40, &progress.model_banks, sizeof(progress.model_banks));
    memcpy(data + 48, &party.available, sizeof(party.available));
    memcpy(data + 56, &actor_ground_model, sizeof(actor_ground_model));
    memcpy(data + 64, &model_effects, sizeof(model_effects));
    memcpy(data + 480, &party.actors, sizeof(party.actors));
    memcpy(data + 524, &script_save.info, sizeof(script_save.info));
    memcpy(data + 588, &script_save.work, sizeof(script_save.work));
    memcpy(data + 844, &script_save.flags, sizeof(script_save.flags));
    memcpy(data + 1356, &inventory.count, sizeof(inventory.count));
}

static void decode_save(const uint32 *data)
{
    progress.model_y_offset = data[1];
    progress.elapsed_ticks = data[2];
    progress.sound_bank = data[3];
    progress.music = data[4];
    progress.floor = data[5];
    party.split = data[6];
    party.separated_actor = data[7];
    party.separated_action = data[8];
    progress.special_action_enabled = data[9];
    progress.half_scale = data[10];
    progress.camera_locked = data[11];
    progress.camera_mode = data[12];
    progress.equipped_model = data[13];
    progress.model_code = data[14];
    progress.camera_max_y = data[15];
    progress.camera_min_y = data[16];
    progress.actor_action = data[17];
    progress.partner_action = data[18];
    inventory.charges = data[19];
    memcpy(&paired_effects, data + 20, sizeof(paired_effects));
    inventory.selected = data[26];
    memcpy(&progress.camera_enabled, data + 27, sizeof(progress.camera_enabled));
    progress.reserved = data[31];
    memcpy(&progress.footstep_set, data + 32, sizeof(progress.footstep_set));
    memcpy(&progress.model_banks, data + 40, sizeof(progress.model_banks));
    memcpy(&party.available, data + 48, sizeof(party.available));
    memcpy(&actor_ground_model, data + 56, sizeof(actor_ground_model));
    memcpy(&model_effects, data + 64, sizeof(model_effects));
    memcpy(&party.actors, data + 480, sizeof(party.actors));
    memcpy(&script_save.info, data + 524, sizeof(script_save.info));
    memcpy(&script_save.work, data + 588, sizeof(script_save.work));
    memcpy(&script_save.flags, data + 844, sizeof(script_save.flags));
    memcpy(&inventory.count, data + 1356, sizeof(inventory.count));
}

static uint32 verify_save_checksum(const uint32 *data)
{
    uint32 sum = 0, index;
    FUNCTION_MARKER(0x8001820C, "SLUS_004.64");
    for (index = 0; index < SAVE_DATA_WORDS; ++index)
    {
        sum += data[index];
    }
    return sum == data[SAVE_DATA_WORDS];
}

static uint32 update_save_checksum(uint32 *data)
{
    uint32 cursor;
    uint32 checksum;
    FUNCTION_MARKER(0x80018244, "SLUS_004.64");
    checksum = 0;
    for (cursor = 0; cursor < SAVE_DATA_WORDS; ++cursor)
    {
        checksum += data[cursor];
    }
    data[SAVE_DATA_WORDS] = checksum;
    return 0;
}

static uint32 pack_save_game(uint32 *data)
{
    uint32 action, partner, index, slot, actor;
    FUNCTION_MARKER(0x80018284, "SLUS_004.64");
    action = current_action(script_save.info[INFO_ACTOR]);
    partner = script_save.info[INFO_PARTNER];
    progress.actor_action = action;
    if (partner != 0)
        progress.partner_action = current_action(partner);
    else
        progress.partner_action = 0;
    progress.sound_bank = floor_audio;
    progress.floor = world.current_floor;
    save_elapsed_ticks();
    for (index = 0; index < 4; ++index)
    {
        slot = index;
        party.actors[slot].visible = actor_first_part[index + 1];
        party.actors[slot].mode = actor_mode[index + 1];
        if (party.separated_actor - 1 == index)
            continue;
        actor = index + 1;
        party.actors[slot].action = current_action(actor);
        store_actor_pose(&party.actors[slot], &scene_models[actor]);
    }
    actor = party.separated_actor;
    slot = actor - 1;
    if (slot < 4 && party.actors[slot].room == script_save.info[INFO_ROOM])
    {
        party.actors[slot].visible = actor_first_part[actor];
        party.actors[slot].mode = actor_mode[actor];
        party.actors[slot].action = current_action(actor);
        store_actor_pose(&party.actors[slot], &scene_models[actor]);
    }
    encode_save(data);
    return update_save_checksum(data);
}

static uint32 restore_saved_game(void)
{
    uint32 actor, partner, object, action, index, slot, mode, room, result;
    FUNCTION_MARKER(0x800186B4, "SLUS_004.64");
    enable_loading_sprite();
    game.restoring_save = 1;
    init_views();
    set_default_lighting();
    restore_interface_textures();
    if (select_floor_audio(progress.sound_bank) == 0)
        load_base_animations();
    disable_loading_sprite();
    world.current_floor = progress.floor;
    apply_room_lighting();
    actor = script_save.info[INFO_ACTOR];
    partner = script_save.info[INFO_PARTNER];
    scripts.work[0] = 0;
    mode = scripts.current;
    room = script_save.info[INFO_ROOM];
    game.suppress_music_frame = 1;
    script_save.info[INFO_PREVIOUS_ROOM] = 0;
    change_room(mode, room, 0);
    game.suppress_music_frame = 0;
    room_fade = 1;
    script_save.info[INFO_ACTOR] = actor;
    script_save.info[INFO_PARTNER] = partner;
    disable_loading_sprite();
    restore_model_banks();
    reset_actor_actions();
    reset_action_queues();
    refresh_actor_matrices();
    for (index = 1; index < 5; ++index)
    {
        hide_actor((sint32)index);
    }
    reload_guest_animations();
    world.current_floor = progress.floor;
    for (index = 1; index < 5; ++index)
    {
        set_actor_floor(index, party.actors[index - 1].floor);
    }
    for (index = 1; index < 5; ++index)
    {
        set_actor_display_height(index, party.actors[index - 1].floor);
    }
    set_party_floor(progress.floor);
    for (index = 0; index < 4; ++index)
    {
        slot = index;
        if (party.actors[slot].visible != 0)
            show_actor((sint32)(index + 1));
        else
            hide_actor((sint32)(index + 1));
        actor_mode[index + 1] = party.actors[slot].mode;
        object = index + 1;
        restore_actor_pose(&scene_models[object], &party.actors[slot]);
        action = party.actors[slot].action;
        if (object != script_save.info[INFO_ACTOR] && object != script_save.info[INFO_PARTNER])
        {
            start_action(object, action, 1, 0, 0, 0);
            repeat_action(object, action);
        }
    }
    restore_actor_action(script_save.info[INFO_ACTOR], progress.actor_action);
    partner = script_save.info[INFO_PARTNER];
    if (partner != 0)
        restore_actor_action(partner, progress.partner_action);
    select_room_camera();
    refresh_camera();
    frame_clock.saved_ticks = progress.elapsed_ticks;
    result = (uint32)xport_frame();
    frame_clock.start_tick = result;
    game.restoring_save = 0;
    return result;
}

void load_debug_save(sint32 identifier)
{
    char path[64];
    uint32 data[3 * 2048 / sizeof(uint32)] = {0};
    size_t bytes;
    FUNCTION_MARKER(0x800190EC, "SLUS_004.64");
    snprintf(path, sizeof(path), "DATA/FILE/DATA%03d.DAT", identifier);
    if (!xport_file_size(path, &bytes) || bytes > sizeof(data) || !xport_file_read(path, data, sizeof(data), &bytes) || bytes < SAVE_DATA_WORDS * sizeof(uint32))
        return;
    stop_xa_track();
    disable_loading_sprite();
    reset_graph_after_sync();
    reset_game_state();
    decode_save(data);
    restore_saved_game();
    restore_xa_track(progress.music);
}

void write_debug_save(sint32 identifier)
{
    char path[64];
    uint32 payload[SAVE_DATA_WORDS + 1];
    uint32 blocked, music;
    FUNCTION_MARKER(0x80018E7C, "SLUS_004.64");
    blocked = 1;
    if (save_enabled != 0 && health_bar.visible == 0 && frame_clock.timer_mode == 0)
    {
        blocked = (sint32)action_events[script_save.info[INFO_ACTOR]].action > 0;
    }
    if (blocked != 0)
    {
        show_error_screen("    DONT SAVE NOW!");
        play_sound(2);
        wait_cross_press();
        return;
    }
    snprintf(path, sizeof(path), "DATA/FILE/DATA%03d.DAT", identifier);
    music = xa_track();
    progress.music = music;
    stop_xa_track();
    pack_save_game(payload);
    FILE *file = xport_fopen(path, "wb");
    if (file)
    {
        size_t written = fwrite(payload, 1, sizeof(payload), file);
        if (fclose(file) || written != sizeof(payload))
            resource_load_error("Save write error");
    }
    else
        resource_load_error("Save open error");
    reload_guest_animations();
    restore_xa_track(music);
}

void save_game(void)
{
    uint32 blocked, music;
    uint32 payload[SAVE_DATA_WORDS + 1];
    FUNCTION_MARKER(0x80018AD4, "SLUS_004.64");
    if (controls.enabled == 0)
        return;
    blocked = 1;
    if (save_enabled != 0 && health_bar.visible == 0 && frame_clock.timer_mode == 0)
    {
        blocked = (sint32)action_events[script_save.info[INFO_ACTOR]].action > 0;
    }
    if (blocked != 0)
    {
        reset_messages();
        queue_message(1007, 0, 60);
        start_messages();
        play_sound(2);
        return;
    }
    run_room_script(scripts.current, 9);
    music = xa_track();
    progress.music = music;
    stop_xa_track();
    present_modal_frame(2);
    pack_save_game(payload);
    reset_graph_after_sync();
    play_sound(xport_save(payload, sizeof(payload)) == 1 ? 11 : 2);
    reload_room_textures();
    apply_room_lighting();
    apply_projection();
    reload_guest_animations();
    music = progress.music;
    if ((sint32)music > 0)
    {
        if ((sint32)music < 101)
            play_xa_music((sint32)music, 0);
        else
            play_voice((sint32)(progress.music - 100), 0);
    }
}

static sint32 read_save(uint32 *payload)
{
    const sint32 size = (SAVE_DATA_WORDS + 1) * sizeof(*payload);
    return xport_load(payload, size) == size && payload[0] == SAVE_VERSION && verify_save_checksum(payload);
}

sint32 has_valid_save(void)
{
    uint32 payload[SAVE_DATA_WORDS + 1];
    return read_save(payload);
}

sint32 load_game(void)
{
    uint32 payload[SAVE_DATA_WORDS + 1];
    FUNCTION_MARKER(0x80018C40, "SLUS_004.64");
    disable_loading_sprite();
    if (!read_save(payload))
    {
        play_sound(2);
        return 0;
    }
    decode_save(payload);
    play_sound(11);
    disable_loading_sprite();
    reset_game_state();
    decode_save(payload);
    restore_saved_game();
    restore_xa_track(progress.music);
    return 1;
}
