#include "functions.h"

typedef struct MOVIE_CLIP
{
    const char *path;
    uint32 frames;
    sint32 x;
    sint32 y;
} MOVIE_CLIP;

static const MOVIE_CLIP movies[] = {
    {"DATA/MOVIE/OP0323.STR",   1573, 0,  0 },
    {"DATA/MOVIE/MV01.STR",     422,  16, 12},
    {"DATA/MOVIE/MV02.STR",     635,  16, 12},
    {"DATA/MOVIE/MV03.STR",     357,  16, 12},
    {"DATA/MOVIE/MV04.STR",     482,  16, 12},
    {"DATA/MOVIE/MV05.STR",     527,  16, 12},
    {"DATA/MOVIE/MV06.STR",     441,  16, 12},
    {"DATA/MOVIE/MV07.STR",     479,  16, 12},
    {"DATA/MOVIE/MV08.STR",     525,  16, 12},
    {"DATA/MOVIE/MV09.STR",     1045, 16, 12},
    {"DATA/MOVIE/MV10.STR",     1202, 16, 12},
    {"DATA/MOVIE/MV11.STR",     1315, 16, 12},
    {"DATA/MOVIE/MV12.STR",     598,  16, 12},
    {"DATA/MOVIE/MV13.STR",     593,  16, 12},
    {"DATA/MOVIE/MV14.STR",     620,  16, 12},
    {"DATA/MOVIE/MV15.STR",     539,  16, 12},
    {"DATA/MOVIE/MV16.STR",     1143, 16, 12},
    {"DATA/MOVIE/MV17.STR",     1166, 16, 12},
    {"DATA/MOVIE/MV18.STR",     430,  16, 12},
    {"DATA/MOVIE/MV19.STR",     3253, 16, 12},
    {"DATA/MOVIE/ED0525.STR",   2308, 0,  0 },
    {"DATA/MOVIE/OP0525.STR",   1573, 0,  0 },
    {"DATA/MOVIE/GAMEOVER.STR", 95,   0,  0 },
    {"DATA/MOVIE/RSLOGO.STR",   103,  0,  8 },
    {"DATA/MOVIE/DIGEST.STR",   838,  16, 12},
    {"DATA/MOVIE/OVER2.STR",    163,  0,  0 },
};

typedef struct MOVIE_INPUT_CONTEXT
{
    uint32 mode, held, interrupted;
} MOVIE_INPUT_CONTEXT;

static sint32 movie_input_tick(void *context)
{
    MOVIE_INPUT_CONTEXT *input = (MOVIE_INPUT_CONTEXT *)context;
    uint32 buttons = PadRead(1);
    if (input->mode == 1 || input->mode == 2)
    {
        if (buttons & 0x800 && buttons & 0x20)
            input->interrupted = 1;
        else if (input->mode == 2 && buttons & 0x800 && buttons & 0x100)
        {
            game.exit_code = 100;
            input->interrupted = 1;
        }
    }
    else if (input->mode == 0)
    {
        if (buttons && !input->held)
            input->interrupted = 1;
        else if (!buttons)
            input->held = 0;
    }
    return input->interrupted ? 0 : 1;
}

static sint32 present_movie(const MOVIE_CLIP *clip, uint32 mode)
{
    XportFmvPresentation presentation = {0};
    MOVIE_INPUT_CONTEXT input = {0};
    sint32 result;
    FUNCTION_MARKER(0x80030B9C, "SLUS_004.64");
    presentation.width = 320;
    presentation.height = 240;
    presentation.video_x = clip->x;
    presentation.video_y = clip->y;
    presentation.controllers = 1;
    presentation.skip_buttons = PADRdown | PADstart;
    input.mode = mode;
    input.held = 1;
    presentation.context = &input;
    presentation.tick = movie_input_tick;
    result = xport_fmv_play_presented(clip->path, clip->frames, 0, &presentation);
#ifndef AP_WEB
    // native STR playback unmounts the temporary CD source on exit
    if (!mount_resource_source())
        abort();
#endif
    if (input.interrupted)
        result = 2;
    define_display_buffers(0, 0, 0, 240);
    if (result < 0)
        xport_message_error("OverBlood: Movie playback failed", clip->path);
    return result;
}

sint32 play_movie(sint32 movie, uint32 mode)
{
    PSX_RECT rectangle;
    sint32 result;
    FUNCTION_MARKER(0x80020E78, "SLUS_004.64");
    DrawSync(0);
    VSync(2);
    ResetGraph(0);
    clear_framebuffers();
    setup_reverb();
    PadInit(0);
    XASSERT((uint32)movie < sizeof(movies) / sizeof(movies[0]));
    SetDispMask(0);
    VSync(0);
    rectangle.x = 0;
    rectangle.y = 0;
    rectangle.w = 480;
    rectangle.h = 480;
    ClearImage(&rectangle, 0, 0, 0);
    result = present_movie(&movies[movie], mode);
    VSync(0);
    rectangle.x = 0;
    rectangle.y = 0;
    rectangle.w = 480;
    rectangle.h = 480;
    ClearImage(&rectangle, 0, 0, 0);
    DrawSync(0);
    VSync(0);
    GsSwapDispBuff();
    return result;
}

void restore_movie_scene(void)
{
    FUNCTION_MARKER(0x800210B8, "SLUS_004.64");
    VSyncCallback(tick_audio_vsync);
    ResetGraph(1);
    SetGraphDebug(0);
    clear_guest_bank_selection();
}

static void restore_movie_display(void)
{
    FUNCTION_MARKER(0x800210F8, "SLUS_004.64");
    VSyncCallback(tick_audio_vsync);
    ResetGraph(1);
    SetGraphDebug(0);
}

void play_scene_movie(sint32 movie)
{
    FUNCTION_MARKER(0x80021130, "SLUS_004.64");
    if (media_enabled == 0)
        return;
    play_movie(movie, 2);
    enable_loading_sprite();
    restore_movie_scene();
    restore_interface_textures();
    load_base_animations();
    reload_room_textures();
    clear_res_callback();
    reset_actor_actions();
    set_actor_floor(script_save.info[INFO_ACTOR], world.current_floor);
    set_actor_display_height(script_save.info[INFO_ACTOR], world.current_floor);
}

void play_skippable_movie(sint32 movie)
{
    FUNCTION_MARKER(0x800211BC, "SLUS_004.64");
    if (media_enabled != 0)
    {
        play_movie(movie, 0);
        restore_movie_display();
    }
}

void play_scene_movies(sint32 first_movie, sint32 second_movie)
{
    FUNCTION_MARKER(0x800211EC, "SLUS_004.64");
    if (media_enabled == 0)
        return;
    play_movie(first_movie, 2);
    play_movie(second_movie, 2);
    enable_loading_sprite();
    restore_movie_scene();
    restore_interface_textures();
    load_base_animations();
    reload_room_textures();
    clear_res_callback();
    reset_actor_actions();
    set_actor_floor(script_save.info[INFO_ACTOR], world.current_floor);
    set_actor_display_height(script_save.info[INFO_ACTOR], world.current_floor);
}

void play_transition_movies(sint32 first_movie, sint32 second_movie, uint32 object, uint32 resource)
{
    FUNCTION_MARKER(0x80021288, "SLUS_004.64");
    if (media_enabled == 0)
        return;
    if (first_movie >= 0)
        play_movie(first_movie, 2);
    if (second_movie >= 0)
        play_movie(second_movie, 2);
    enable_loading_sprite();
    restore_movie_display();
    restore_interface_textures();
    load_base_animations();
    clear_res_callback();
    model_effects[0].active = 0xFFFFFFFF;
    change_room(resource, object, room_transition);
    mark_room_visited(object);
    reset_actor_actions();
}
