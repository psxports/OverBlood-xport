#include "functions.h"

static void advance_script_frame(uint32 mode);
static void advance_scene(uint32 count);
static void step_script_motion(sint32 count);
static void step_scrolling_effects(sint32 count);
static void step_room_animations(sint32 count);
static void step_actor_animations(uint32 count);
static void step_camera(uint32 count);
static void step_billboards(uint32 count);
static void step_actor_modes(sint32 count);
static void step_player_input(sint32 count);
static void play_final_scene(void);

static uint32 title_result = 4294967295;

static const uint32 room_animations_enabled = 1;

GAME_FLOW game;
const uint32 media_enabled = 1;

/* Zero selects the existing native standard GPU owner */
const uint32 xport_gpu_graph_type_address = 0;

void set_scene_exit(uint32 mode)
{
    FUNCTION_MARKER(0x80028408, "SLUS_004.64");
    game.exit_code = mode + 1;
}

void set_ending(uint32 value)
{
    FUNCTION_MARKER(0x80028470, "SLUS_004.64");
    game.ending = value;
}

static void play_intro_movie(void)
{
    FUNCTION_MARKER(0x80021478, "SLUS_004.64");
    if (media_enabled)
    {
        play_movie(23, 1);
        VSyncCallback(tick_audio_vsync);
    }
}

static void play_new_game_movies(void)
{
    FUNCTION_MARKER(0x8002141C, "SLUS_004.64");
    if (media_enabled)
    {
        if (game.exit_code != 100)
        {
            play_movie(21, 2);
            if (game.exit_code != 100)
                play_movie(1, 2);
        }
        restore_movie_scene();
    }
}

static void play_ending_movie(void)
{
    FUNCTION_MARKER(0x80021340, "SLUS_004.64");
    play_movie(20, 1);
    VSyncCallback(tick_audio_vsync);
    ResetGraph(1);
    SetGraphDebug(0);
    game.model_codes_enabled = 1;
}

static sint32 run_title_loop(void)
{
    sint32 result;
    FUNCTION_MARKER(0x8002138C, "SLUS_004.64");
    result = media_enabled;
    if (!result)
        return result;
    for (;;)
    {
        play_movie(24, 0);
        for (;;)
        {
            reset_graph_after_sync();
            result = run_title_menu();
            if (result != -1)
            {
                restore_movie_scene();
                return result;
            }
            if (play_movie(23, 0) != 2)
                break;
        }
    }
}

static void run_game(void)
{
    sint32 result;
    uint32 selection;
    uint32 selection_value;
    uint32 frame;
    PSX_RECT rectangle;
    FUNCTION_MARKER(0x80012698, "SLUS_004.64");
    /* Host CRT and host stack replace __main and the original stack switch */
    init_rendering();
    srandPSX(1);
    clear_framebuffers();
    FntLoad(960, 256);
    allocate_model_files();
    while (!CdInit())
    {
    }
    setup_reverb();
    init_sound();
    ResetCallback();
    VSyncCallback(tick_audio_vsync);
    ResetCallback();
    VSyncCallback(tick_audio_vsync);
    progress.sound_bank = 4;
    load_resource_file("Tim\\Ealogo.tim", (uint8 *)resource_staging, sizeof(resource_staging), RES_NAMED);
    rectangle.x = 0;
    rectangle.y = 0;
    rectangle.w = 320;
    rectangle.h = 240;
    LoadImagePSX(&rectangle, resource_staging + 5);
    VSync(0);
    DrawSync(0);
    SetDispMask(1);
    for (frame = 0; frame < 180; ++frame)
    {
        VSync(0);
        if (PadRead(0) & (PADRdown | PADstart))
            break;
    }
    if (game.debug_mode)
        show_debug_banner();
    else
    {
        play_intro_movie();
        DrawSync(0);
        VSync(0);
    }
    gs_set_subdivision_controls(0xAF0, 0x38, 0x38);
    load_font_textures();
    enable_loading_sprite();
    reset_game_state();
    init_model_banks();
    enable_loading_sprite();
    index_room_files();
    if (media_enabled)
        index_xa_files();
    floor_audio = 4;
    load_sound_bank(0);
    clear_res_callback();
    init_views();
    set_default_lighting();
    SetDumpFnt(FntOpen(-144, -104, 320, 200, 0, 512));
    projection_distance = projection_presets[0];
    set_projection_distance(projection_distance);
    for (;;)
    {
        pad_blocked = 0;
        stop_xa_track();
        initialize_party();
        reset_game_state();
        progress.model_code = 0;
        progress.model_y_offset = 0;
        for (;;)
        {
            title_result = 0xFFFFFFFF;
            result = run_title_loop();
            title_result = result;
            if (result != 1)
                break;
            restore_interface_textures();
            if (load_game() == result)
                goto run_scene;
        }
        if (game.debug_mode)
        {
            init_views();
            set_default_lighting();
            enable_loading_sprite();
            restore_interface_textures();
            restore_model_banks();
            if (!select_floor_audio(4))
                load_base_animations();
            clear_res_callback();
            reset_actor_actions();
            frame_clock.saved_ticks = 0;
            do
            {
                game.suppress_music_frame = 1;
                run_debug_menu(&selection, &selection_value);
                game.suppress_music_frame = 0;
            } while (selection);
        }
        else
        {
            play_new_game_movies();
            init_views();
            set_default_lighting();
            enable_loading_sprite();
            restore_interface_textures();
            restore_model_banks();
            if (!select_floor_audio(4))
                load_base_animations();
            clear_res_callback();
            game.suppress_music_frame = 1;
            change_room(scripts.current, 1, 1);
            game.suppress_music_frame = 0;
            reset_actor_actions();
            frame_clock.saved_ticks = 0;
        }
    run_scene:
        frame_clock.start_tick = VSync(-1);
        init_frame_clock();
        while (!game.exit_code && !game.ending)
        {
            update_scene_frame();
            dispatch_scene_events();
            scene_faded = 0;
        }
        if ((sint32)game.exit_code > 0 && (sint32)game.exit_code != 100)
        {
            run_room_script(scripts.current, 4);
            stop_xa_track();
            play_final_scene();
        }
        play_sound(0);
        if (game.ending)
        {
            stop_xa_track();
            play_ending_movie();
        }
    }
}

void xport_main(void)
{
    if (!mount_resource_source())
    {
#ifndef NDEBUG
        fprintf(stderr, "OBL: Cannot mount extracted resources from DATA\n");
#endif
        abort();
    }
    if (!bind_krom_font())
    {
#ifndef NDEBUG
        fprintf(stderr, "OBL: Cannot load font resource DATA/KROM15.BIN\n");
#endif
        abort();
    }
    bind_sequence_runtime();
    run_game();
}

void draw_script_frame(void)
{
    FUNCTION_MARKER(0x80012C60, "SLUS_004.64");
    handle_pause();
    update_paired_effects();
    if (frame_clock.single_step)
        advance_script_frame(1);
    else
        advance_script_frame(frame_clock.steps);
    draw_scene();
    advance_camera_shake();
}

void draw_unpaused_frame(void)
{
    FUNCTION_MARKER(0x80012CC4, "SLUS_004.64");
    update_paired_effects();
    if (frame_clock.single_step == 0)
        advance_scene(frame_clock.steps);
    else
        advance_scene(1);
    draw_scene();
    advance_camera_shake();
}

static void advance_script_frame(uint32 mode)
{
    uint32 object;
    FUNCTION_MARKER(0x80012E54, "SLUS_004.64");
    step_script_motion((sint32)mode);
    step_scrolling_effects((sint32)mode);
    step_room_animations((sint32)mode);
    step_actor_animations(mode);
    step_camera(mode);
    step_billboards(mode);
    object = scripts.current;
    if (scripts.loaded[object])
        run_room_script(object, 2);
}

static void advance_scene(uint32 count)
{
    uint32 object;
    FUNCTION_MARKER(0x80012DC0, "SLUS_004.64");
    pad_buttons = poll_pad();
    step_player_input((sint32)count);
    step_scrolling_effects((sint32)count);
    step_room_animations((sint32)count);
    step_actor_modes((sint32)count);
    step_actor_animations(count);
    step_camera(count);
    step_billboards(count);
    object = scripts.current;
    if (scripts.loaded[object])
        run_room_script(object, 2);
}

static void step_script_motion(sint32 count)
{
    sint32 index;
    FUNCTION_MARKER(0x80013014, "SLUS_004.64");
    for (index = 0; index < count; ++index)
    {
        step_player_motion();
    }
}

static void step_scrolling_effects(sint32 count)
{
    sint32 index;
    FUNCTION_MARKER(0x80013178, "SLUS_004.64");
    for (index = 0; index < count; ++index)
    {
        update_scrolling_effects();
    }
}

static void step_room_animations(sint32 count)
{
    sint32 index;
    FUNCTION_MARKER(0x80013124, "SLUS_004.64");
    for (index = 0; index < count; ++index)
    {
        if (room_animations_enabled)
            update_room_animations();
    }
}

static void step_actor_animations(uint32 count)
{
    uint32 index;
    FUNCTION_MARKER(0x800131BC, "SLUS_004.64");
    for (index = 0; (sint32)index < (sint32)count; ++index)
    {
        update_actor_animations();
        update_action_events();
        play_actor_footsteps();
        if (battle_active)
            update_battle();
    }
}

static void step_camera(uint32 count)
{
    uint32 index;
    FUNCTION_MARKER(0x800130E0, "SLUS_004.64");
    for (index = 0; (sint32)index < (sint32)count; ++index)
    {
        update_camera();
    }
}

static void step_billboards(uint32 count)
{
    uint32 index;
    FUNCTION_MARKER(0x80013058, "SLUS_004.64");
    for (index = 0; (sint32)index < (sint32)count; ++index)
    {
        update_billboards();
    }
}

static void step_actor_modes(sint32 count)
{
    sint32 index;
    FUNCTION_MARKER(0x8001309C, "SLUS_004.64");
    for (index = 0; index < count; ++index)
    {
        update_actor_modes();
    }
}

static void step_player_input(sint32 count)
{
    sint32 index;
    FUNCTION_MARKER(0x80012FD0, "SLUS_004.64");
    for (index = 0; index < count; ++index)
    {
        process_player_input();
    }
}

static void play_final_scene(void)
{
    FUNCTION_MARKER(0x8002841C, "SLUS_004.64");
    fade_scene_out(2);
    stop_xa_track();
    if (script_save.info[12] == 0)
        play_skippable_movie(22);
    else
        play_skippable_movie(25);
}

uint32 reset_game_state(void)
{
    uint32 index;
    uint32 mode;
    FUNCTION_MARKER(0x800162B0, "SLUS_004.64");
    controls.switch_locked = 0;
    reset_graph_after_sync();
    clear_guest_bank_selection();
    game.restoring_save = 0;
    pad_blocked = 0;
    game.exit_prompt = 0;
    game.suppress_music_frame = 0;
    reset_panel();
    controls.enabled = 1;
    scrolling.enabled = 0;
    battle.player_enabled = 1;
    frame_clock.single_step = 0;
    world.current_floor = 0;
    party.split = 0;
    party.separated_actor = 0;
    progress.sound_bank = 4;
    progress.special_action_enabled = 1;
    progress.half_scale = 0;
    progress.music = 0;
    progress.equipped_model = 0;
    progress.model_banks[0] = 0;
    progress.model_banks[1] = 0;
    progress.model_banks[2] = 4;
    progress.model_banks[3] = 3;
    progress.model_banks[4] = 9;
    progress.model_banks[5] = 7;
    progress.model_banks[6] = 8;
    actor_ground_model[0] = 0;
    actor_ground_model[1] = 1;
    actor_ground_model[2] = 1;
    actor_ground_model[3] = 2;
    actor_ground_model[4] = 1;
    progress.camera_enabled[0] = 1;
    progress.camera_enabled[1] = 1;
    progress.camera_enabled[2] = 1;
    progress.camera_enabled[3] = 1;
    progress.camera_max_y = 2500;
    progress.camera_min_y = 1500;
    look_pitch = 0;
    look_yaw = 0;
    for (index = 1; index < 5; ++index)
    {
        party.available[index] = 1;
    }
    for (index = 0; index < 128; ++index)
    {
        scripts.work[index] = 0;
    }
    for (index = 0; index < 256; ++index)
    {
        script_save.work[index] = 0;
    }
    for (index = 0; index < 512; ++index)
    {
        script_save.flags[index] = 0;
    }
    for (index = 0; index < 64; ++index)
    {
        script_save.info[index] = 0;
    }
    for (index = 0; index < 50; ++index)
    {
        inventory.count[index] = 0;
    }
    for (index = 0; index < 128; ++index)
    {
        scripts.available[index] = 0;
    }
    game.exit_code = 0;
    game.ending = 0;
    frame_clock.timer_mode = 0;
    frame_clock.timer_duration = 100;
    set_draining_bar(0, 100, 60);
    world.load_lighting = 1;
    progress.camera_mode = 0;
    refresh_camera();
    show_actor(1);
    hide_actor(2);
    hide_actor(3);
    hide_actor(4);
    mode = world.current_floor;
    progress.sound_bank = 4;
    progress.footstep_set[1] = 1;
    progress.footstep_set[2] = 1;
    progress.footstep_set[3] = 1;
    progress.footstep_set[4] = 1;
    battle_active = 0;
    controls.mode = 0;
    camera_shake_enabled = 0;
    controls.alternate_movement = 0;
    paired_effects.enabled = 0;
    model_effects[0].active = 0xFFFFFFFF;
    inventory.mode = 0;
    inventory.text_step = 0;
    scene_events.option_85 = 0;
    inventory.charges = 3;
    set_party_floor(mode);
    progress.camera_locked = 0;
    refresh_camera();
    script_save.info[8] = 0;
    script_save.info[9] = 0;
    script_save.info[10] = 0;
    script_save.info[32] = 0;
    script_save.info[36] = 0;
    script_save.info[33] = 0;
    script_save.info[34] = 0;
    script_save.info[35] = 0;
    script_save.info[INFO_PREVIOUS_ROOM] = 0;
    room_subdivision = 1;
    save_enabled = 1;
    reset_action_queues();
    actor_mode[1] = 0;
    actor_mode[2] = 0;
    actor_mode[3] = 0;
    actor_mode[4] = 0;
    frame_clock.paused = 0;
    for (index = 0; index < 8; ++index)
    {
        action_events[index].action = 0;
        action_events[index].x = 0;
        action_events[index].y = 0;
        action_events[index].z = 0;
    }
    script_save.info[INFO_ACTOR] = 1;
    return reset_messages();
}

void update_scene_frame(void)
{
    FUNCTION_MARKER(0x80012BFC, "SLUS_004.64");
    handle_pause();
    update_paired_effects();
    if (frame_clock.single_step)
        advance_scene(1);
    else
        advance_scene(frame_clock.steps);
    draw_scene();
    advance_camera_shake();
}
