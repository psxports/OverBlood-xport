#include "functions.h"
#include "hd.h"

uint32 scene_faded;

HEALTH_BAR health_bar = {0, 0, 30, 5, 100};
uint32 room_subdivision = 1;
uint32 shadow_height[8];

#include "psx_gpu.h"

static GsNativeOT room_ot[2];
GsNativeOT scene_ot[2], inventory_ot[2], panel_ot[2], menu_ot[2];
uint32 frame_packets[2][21600];
static uint32 scene_tags[2][1024], room_tags[2][1024], inventory_tags[2][512], panel_tags[2][256];
static uint32 menu_tags[2][4], transition_tags[2][4], transition_packets[2][40];
static GsNativeOT transition_ot[2];
static GsSPRITE transition_tiles[4];

static struct
{
    uint32 mode, buffer, level, start, target, step;
    uint32 attribute;
    sint16 x, y;
    uint16 width, height;
} transition;

static void bind_table(GsNativeOT *table, uint32 *tags, uint32 count, uint32 offset, uint32 point)
{
    if (!gpu_register_packet_range(tags, count * sizeof(*tags)))
        abort();
    table->org = tags;
    table->count = count;
    table->offset = offset;
    table->point = point;
    table->tag = tags + count - 1;
}

void init_rendering(void)
{
    uint32 index;
    FUNCTION_MARKER(0x8001A450, "SLUS_004.64");
    ResetGraph(0);
    SetGraphDebug(0);
    PadInit(1);
    pad_buttons = 0;
    GsInitGraph(320, 240, 4, 1, 0);
    GsDefDispBuff(0, 0, 0, 240);
    GsInit3D();
    InitGeom();
    for (index = 0; index < 2; ++index)
    {
        if (!gpu_register_packet_range(frame_packets[index], sizeof(frame_packets[index])) || !gpu_register_packet_range(transition_packets[index], sizeof(transition_packets[index])))
            abort();
        bind_table(&scene_ot[index], scene_tags[index], 1024, 1, 0);
        bind_table(&room_ot[index], room_tags[index], 1024, 0, 2);
        bind_table(&inventory_ot[index], inventory_tags[index], 512, 0, 0);
        bind_table(&panel_ot[index], panel_tags[index], 256, 0, 0);
    }
}

uint32 init_menu_ot(void)
{
    uint32 index;
    FUNCTION_MARKER(0x8003D52C, "SLUS_004.64");
    for (index = 0; index < 2; ++index)
    {
        bind_table(&menu_ot[index], menu_tags[index], 4, 0, 0);
    }
    return 0;
}

void set_packet_buffer(uint32 *work)
{
    FUNCTION_MARKER(0x8004E594, "SLUS_004.64");
    GsSetWorkBase(work);
}

void submit_table(const GsNativeOT *table)
{
    FUNCTION_MARKER(0x8004E5A4, "SLUS_004.64");
    DrawOTag(table->tag);
}

static void tint_transition_tile(uint32 value, GsSPRITE *sprite)
{
    FUNCTION_MARKER(0x800414BC, "SLUS_004.64");
    sprite->r = sprite->g = sprite->b = (uint8)value;
}

static uint32 tint_transition(uint32 value)
{
    uint32 offset;
    FUNCTION_MARKER(0x80041444, "SLUS_004.64");
    for (offset = 0; offset < 2; ++offset)
    {
        tint_transition_tile(value, &transition_tiles[offset]);
        tint_transition_tile(value, &transition_tiles[2 + offset]);
    }
    return 0;
}

static uint32 flip_transition_buffer(void)
{
    FUNCTION_MARKER(0x80041410, "SLUS_004.64");
    transition.buffer = transition.buffer == 0;
    return 1;
}

static sint32 clamp_transition(void)
{
    sint32 result;
    sint32 target;
    FUNCTION_MARKER(0x8004132C, "SLUS_004.64");
    result = transition.step;
    if (result > 0)
    {
        target = transition.target;
        if (((sint32)transition.level) >= target)
        {
            transition.mode = 2;
            transition.level = target;
            return 2;
        }
        result = transition.step;
    }
    if (result < 0)
    {
        target = transition.target;
        result = 2;
        if (target >= ((sint32)transition.level))
        {
            transition.mode = 2;
            transition.level = target;
        }
    }
    return result;
}

static void begin_transition_frame(void)
{
    uint32 buffer;
    FUNCTION_MARKER(0x800413A8, "SLUS_004.64");
    set_packet_buffer(transition_packets[transition.buffer]);
    buffer = transition.buffer;
    GsClearOtNative(0, 0, &transition_ot[buffer]);
}

static void sort_transition_tiles(sint32 value)
{
    uint32 offset;
    GsSPRITE *tile0;
    GsSPRITE *tile1;
    uint32 buffer;
    FUNCTION_MARKER(0x80041258, "SLUS_004.64");
    for (offset = 0; offset < 2; ++offset)
    {
        tile0 = &transition_tiles[offset];
        buffer = transition.buffer;
        hd_fast_sprite(tile0, &transition_ot[buffer], 1);
        tile1 = &transition_tiles[2 + offset];
        buffer = transition.buffer;
        hd_fast_sprite(tile1, &transition_ot[buffer], 1);
        tint_transition_tile(value, tile0);
        tint_transition_tile(value, tile1);
    }
}

static void draw_transition(void)
{
    uint32 buffer;
    FUNCTION_MARKER(0x800411C8, "SLUS_004.64");
    flip_transition_buffer();
    begin_transition_frame();
    transition.level += transition.step;
    clamp_transition();
    hd_fade(transition.level);
    sort_transition_tiles((sint32)transition.level);
    ResetGraph(1);
    buffer = transition.buffer;
    submit_table(&transition_ot[buffer]);
}

uint32 poll_transition(void)
{
    uint32 buffer;
    FUNCTION_MARKER(0x80041114, "SLUS_004.64");
    if ((sint32)transition.mode == 1)
    {
        draw_transition();
        present_modal_frame(1);
    }
    else if ((sint32)transition.mode == 2)
    {
        define_display_buffers(0, 0, 0, 240);
        transition.mode = 0;
    }
    else if ((sint32)transition.mode == 3)
    {
        ResetGraph(1);
        buffer = transition.buffer;
        submit_table(&transition_ot[buffer]);
        present_modal_frame(1);
    }
    return transition.mode;
}

static uint32 init_transition_tiles(void)
{
    uint32 page;
    FUNCTION_MARKER(0x800414CC, "SLUS_004.64");
    transition_tiles[0].attribute = 0x0A000000;
    page = GetTPage(2, 0, 0, 0);
    transition_tiles[0].tpage = (uint16)page;
    transition_tiles[0].u = 0;
    transition_tiles[0].v = 240;
    transition_tiles[0].w = 256;
    transition_tiles[0].h = 16;
    transition_tiles[0].x = -160;
    transition_tiles[0].y = -120;
    transition_tiles[1].attribute = 0x0A000000;
    page = GetTPage(2, 0, 256, 0);
    transition_tiles[1].tpage = (uint16)page;
    transition_tiles[1].u = 0;
    transition_tiles[1].v = 240;
    transition_tiles[1].w = 64;
    transition_tiles[1].h = 16;
    transition_tiles[1].x = 96;
    transition_tiles[1].y = -120;
    transition_tiles[2].attribute = 0x0A000000;
    page = GetTPage(2, 0, 0, 256);
    transition_tiles[2].tpage = (uint16)page;
    transition_tiles[2].u = 0;
    transition_tiles[2].v = 0;
    transition_tiles[2].w = 256;
    transition_tiles[2].h = 224;
    transition_tiles[2].x = -160;
    transition_tiles[2].y = -104;
    transition_tiles[3].attribute = 0x0A000000;
    page = GetTPage(2, 0, 256, 256);
    transition_tiles[3].tpage = (uint16)page;
    transition_tiles[3].u = 0;
    transition_tiles[3].v = 0;
    transition_tiles[3].w = 64;
    transition_tiles[3].h = 224;
    transition_tiles[3].x = 96;
    transition_tiles[3].y = -104;
    return page;
}

void start_transition(uint32 start, uint32 end, uint32 mode)
{
    uint32 index, step;
    FUNCTION_MARKER(0x80040F0C, "SLUS_004.64");
    present_modal_frame(1);
    for (index = 0; index < 2; ++index)
    {
        bind_table(&transition_ot[index], transition_tags[index], 4, 0, 0);
    }
    init_transition_tiles();
    transition.buffer = 0;
    ResetGraph(1);
    define_display_buffers(0, 0, 0, 0);
    GsSwapDispBuff();
    if (start == 0 || end == 0)
    {
        transition.start = start;
        transition.target = end;
        transition.level = start;
        transition.step = ((sint32)end < (sint32)start ? 0 - mode : mode);
        tint_transition(transition.start);
        transition.mode = 1;
    }
    else if (start == 255 || end == 255)
    {
        if (start == 255)
        {
            transition.start = 255;
            transition.target = 0;
            transition.level = 255;
            step = 0 - (mode << 1);
        }
        else
        {
            transition.start = 0;
            transition.target = end;
            transition.level = 0;
            step = mode << 1;
        }
        transition.step = step;
        tint_transition(128);
        transition.attribute = 0x50000000;
        transition.x = -160;
        transition.y = -120;
        transition.width = 320;
        transition.height = 240;
        transition.mode = 3;
    }
    present_modal_frame(1);
}

static void draw_flat_box(GsNativeOT *ordering_table, uint32 red, uint32 green, uint32 blue, uint32 x, uint32 y, uint32 width, uint32 height, uint32 priority)
{
    uint32 box[4];
    FUNCTION_MARKER(0x800287DC, "SLUS_004.64");
    box[0] = 0;
    box[1] = (uint16)x | (uint32)(uint16)y << 16;
    box[2] = (uint16)width | (uint32)(uint16)height << 16;
    box[3] = (uint8)red | (uint32)(uint8)green << 8 | (uint32)(uint8)blue << 16;
    hd_box(box, ordering_table, priority);
}

static void draw_overlay_box(GsNativeOT *ordering_table, uint32 attribute, uint32 red, uint32 green, uint32 blue, uint32 x, uint32 y, uint32 width, uint32 height, uint32 priority)
{
    uint32 box[4];
    FUNCTION_MARKER(0x80028838, "SLUS_004.64");
    box[0] = attribute;
    box[1] = (uint16)x | (uint32)(uint16)y << 16;
    box[2] = (uint16)width | (uint32)(uint16)height << 16;
    box[3] = (uint8)red | (uint32)(uint8)green << 8 | (uint32)(uint8)blue << 16;
    hd_box(box, ordering_table, priority);
}

static void draw_health_bar(GsNativeOT *ordering_table)
{
    uint32 value;
    uint32 countdown;
    uint32 width;
    FUNCTION_MARKER(0x80028480, "SLUS_004.64");
    if (health_bar.draining != 0)
    {
        value = health_bar.value;
        if ((sint32)value < 0)
            goto depleted;
        countdown = health_bar.remaining - 1;
        health_bar.remaining = countdown;
        if ((sint32)countdown <= 0)
        {
            health_bar.value = value - 1;
            health_bar.remaining = health_bar.interval;
        }
    }
    value = health_bar.value;
    if ((sint32)value < 0)
    {
    depleted:;
        health_bar.value = 0;
        health_bar.remaining = health_bar.interval;
        set_scene_exit(0);
        health_bar.visible = 0;
        value = health_bar.value;
        if ((sint32)value < 0)
            value = 0;
    }
    width = (sint32)((100 - value) * 80) / 100;
    draw_flat_box(ordering_table, 64, 0, 48, 140 - width, (uint32)-96, width, 6, 0);
    draw_flat_box(ordering_table, 0, 0, 96, 60, (uint32)-96, 80, 6, 0);
    draw_flat_box(ordering_table, 8, 8, 8, 59, (uint32)-97, 82, 8, 0);
    draw_flat_box(ordering_table, 96, 96, 96, 58, (uint32)-98, 84, 10, 0);
    draw_flat_box(ordering_table, 0, 0, 0, 57, (uint32)-99, 86, 12, 0);
}

static void draw_gray_overlay(void)
{
    uint32 level, attribute;
    GsNativeOT *ordering_table;
    FUNCTION_MARKER(0x8001446C, "SLUS_004.64");
    level = script_save.info[10];
    if (script_save.info[9] == 1)
        attribute = 0x60000000;
    else if (script_save.info[9] == 2)
        attribute = 0x50000000;
    else
        return;
    ordering_table = &scene_ot[scene_buffer];
    draw_overlay_box(ordering_table, attribute, level, level, level, (uint32)-160, (uint32)-120, 320, 240, 0);
}

static void draw_color_overlay(void)
{
    uint32 mode, attribute;
    GsNativeOT *ordering_table;
    FUNCTION_MARKER(0x80014520, "SLUS_004.64");
    mode = script_save.info[36];
    if ((sint32)mode >= 4)
        mode = 3;
    if (mode == 2)
        attribute = 0x40000000;
    else if (mode == 1)
        attribute = 0x70000000;
    else if (mode == 3)
        attribute = 0;
    else
        return;
    ordering_table = &scene_ot[scene_buffer];
    draw_overlay_box(ordering_table, attribute, script_save.info[33], script_save.info[34], script_save.info[35], (uint32)-160, (uint32)-120, 320, 240, 0);
}

uint32 set_draining_bar(uint32 enabled, sint32 value, uint32 duration)
{
    FUNCTION_MARKER(0x800286BC, "SLUS_004.64");
    health_bar.visible = enabled;
    if (enabled)
    {
        if (value >= 0)
            health_bar.value = value;
        health_bar.draining = duration != 0;
        health_bar.interval = duration;
        health_bar.remaining = duration;
        return 1;
    }
    health_bar.value = 100;
    health_bar.draining = 0;
    health_bar.interval = 60;
    health_bar.remaining = 60;
    return 60;
}

void set_health_bar(uint32 enabled, uint32 value, uint32 duration)
{
    FUNCTION_MARKER(0x80028740, "SLUS_004.64");
    health_bar.visible = enabled;
    if (enabled != 0)
    {
        if ((sint32)value >= 0)
            health_bar.value = value;
        health_bar.draining = 0;
        health_bar.interval = duration;
        health_bar.remaining = duration;
    }
    else
    {
        health_bar.value = 100;
        health_bar.draining = 0;
        health_bar.interval = 60;
        health_bar.remaining = 60;
    }
}

void sort_model(const MODEL *model, const GsNativeOT *ot, uint32 shift)
{
    FUNCTION_MARKER(0x8004B4F0, "SLUS_004.64");
    if (!hd_selected() || frame_clock.paused)
        gs_sort_object4_native(model->flags, &model->mesh, ot, shift);
}

static void draw_model(MODEL *model, GsNativeOT *ot, uint32 shift)
{
    MATRIX light, screen;
    GsGetLwsNative(&model->coord, &light, &screen);
    GsSetLightMatrix(&light);
    GsGetLsNative(&model->coord, &screen);
    SetRotMatrix(&screen);
    SetTransMatrix(&screen);
    sort_model(model, ot, shift);
}

static void position_shadow(MODEL *shadow, const MODEL *actor, uint32 index)
{
    FUNCTION_MARKER(0x80015B2C, "SLUS_004.64");
    shadow->coord.coord.t[0] = actor->coord.coord.t[0];
    shadow->coord.coord.t[1] = world.actor_height[index];
    shadow->coord.coord.t[2] = actor->coord.coord.t[2];
    shadow->rotation.vx = 0;
    shadow->rotation.vy = actor->rotation.vy;
    shadow->rotation.vz = 0;
    shadow->scale.vx = actor->scale.vx;
    shadow->scale.vy = actor->scale.vy;
    shadow->scale.vz = actor->scale.vz;
    shadow->coord.super = NULL;
}

static void update_billboard_matrix(MODEL *object)
{
    FUNCTION_MARKER(0x800149CC, "SLUS_004.64");
    MATRIX *matrix = &object->coord.coord;
    object->translation.vx = matrix->t[0];
    object->translation.vy = matrix->t[1];
    object->translation.vz = matrix->t[2];
    RotMatrixYXZ(&object->rotation, matrix);
    ScaleMatrix(matrix, &object->scale);
    TransMatrix(matrix, &object->translation);
    object->coord.flg = 0;
}

static void billboard_angles(uint32 *pitch, uint32 *yaw, uint32 *roll)
{
    camera_angles(pitch, yaw, roll);
    if (progress.camera_mode == 2)
    {
        const MODEL *actor = &scene_models[script_save.info[INFO_ACTOR]];
        *pitch += actor->rotation.vx;
        *yaw += actor->rotation.vy;
    }
}

static void rotate_effect(MODEL *model, const MODEL_EFFECT *effect)
{
    FUNCTION_MARKER(0x800146C0, "SLUS_004.64");
    uint32 pitch, yaw, roll;
    billboard_angles(&pitch, &yaw, &roll);
    model->rotation.vx = (sint16)((effect->flags & 1) ? pitch : effect->pitch);
    model->rotation.vy = (sint16)((effect->flags & 2) ? yaw : effect->yaw);
    model->rotation.vz = (sint16)effect->roll;
    model->coord.flg = 0;
    update_billboard_matrix(model);
}

void update_billboards(void)
{
    FUNCTION_MARKER(0x80014830, "SLUS_004.64");
    uint32 pitch, yaw, roll, index;
    billboard_angles(&pitch, &yaw, &roll);
    for (index = 0; (sint32)index < (sint32)world.object_count; ++index)
    {
        MODEL *model = &scene_models[index];
        uint32 flags = world.objects[index].rotation_flags;
        if (flags == 0)
            continue;
        if (flags & 1)
            model->rotation.vx = (sint16)pitch;
        if (flags & 2)
            model->rotation.vy = (sint16)yaw;
        if (flags & 4)
            model->rotation.vz = (sint16)roll;
        update_billboard_matrix(model);
    }
}

static void draw_room_models(uint32 current, GsNativeOT *ot)
{
    uint32 index;
    for (index = 8; index < world.model_count; ++index)
    {
        MODEL *model = &scene_models[index];
        if ((world.objects[index].floor_mask & 1u << (world.current_floor & 31)) != 0 != current || model->id == 0xFFFFFFFF || !model->mesh.primitives || (sint32)model->flags < 0)
            continue;
        model->flags &= 0xFFFFF1FF;
        if (world.objects[index].draw_mode && room_subdivision)
            model->flags |= 0x400;
        hd_capture(HD_ROOM, index, model);
        draw_model(model, ot, 4);
    }
}

void draw_scene(void)
{
    uint32 buffer, group, index, mode;
    GsNativeOT *table;
    FUNCTION_MARKER(0x80013394, "SLUS_004.64");
    hd_begin_scene();
    gpu_frame_begin();
    GsSetRefView2Native(&scene_view);
    buffer = GsGetActiveBuff();
    scene_buffer = buffer;
    set_packet_buffer(frame_packets[buffer]);
    buffer = scene_buffer;
    GsClearOtNative(0, 0, &scene_ot[buffer]);
    buffer = scene_buffer;
    GsClearOtNative(0, 0, &room_ot[buffer]);
    if (inventory.mode != 0 || health_bar.visible != 0)
    {
        buffer = scene_buffer;
        GsClearOtNative(0, 0, &inventory_ot[buffer]);
    }
    buffer = scene_buffer;
    GsClearOtNative(0, 0, &panel_ot[buffer]);
    if (panel_phase() != 0)
    {
        update_panel();
        panel_restore = 1;
        goto overlays;
    }
    if (panel_restore == 1)
    {
        stop_xa_track();
        restore_panel_scene();
        panel_restore = 2;
    }
    if (progress.half_scale != 0)
        apply_bright_lighting();
    for (group = 1; group < 5; ++group)
    {
        MODEL_BANK *bank = &actor_models[group];
        if (!actor_first_part[group])
            continue;
        for (index = actor_first_part[group] - 1; (sint32)index < (sint32)bank->count; ++index)
        {
            MODEL *model = &bank->parts[index];
            if (model->id != 0xFFFFFFFF && model->mesh.primitives && (sint32)model->flags >= 0)
            {
                model->flags &= 0xFFFFF1FF;
                hd_capture(HD_ACTOR + group - 1, index, model);
                draw_model(model, &scene_ot[scene_buffer], 4);
            }
        }
    }
    if (progress.half_scale)
        apply_room_lighting();
    if (progress.equipped_model)
    {
        group = script_save.info[INFO_ACTOR];
        if (actor_first_part[group] && (progress.camera_mode != 2 || battle_active))
        {
            MODEL *model;
            XASSERT(progress.equipped_model <= 35);
            model = &actor_models[6].parts[progress.equipped_model - 1];
            model->coord.super = &actor_models[group].parts[2].coord;
            model->coord.coord.t[0] = 0;
            model->coord.coord.t[1] = 0;
            model->coord.coord.t[2] = 0;
            if (model->id != 0xFFFFFFFF && model->mesh.primitives)
            {
                hd_capture(HD_ACTOR + group - 1, 35, model);
                draw_model(model, &scene_ot[scene_buffer], 4);
            }
        }
    }
    if ((sint32)script_save.info[10] > 0 && (sint32)script_save.info[9] > 0)
        draw_gray_overlay();
    if ((sint32)script_save.info[32] > 0 && (sint32)script_save.info[36] > 0)
        draw_color_overlay();
    for (group = 1; group < 5; ++group)
    {
        MODEL *shadow;
        if (!actor_ground_model[group] || !actor_first_part[group])
            continue;
        XASSERT(actor_ground_model[group] <= 16);
        shadow = &effect_models[actor_ground_model[group] - 1];
        position_shadow(shadow, &scene_models[group], group);
        shadow->scale.vx = ((sint32)(0x2000 - shadow_height[group]) >> 1) >> (progress.half_scale & 31);
        shadow->scale.vz = shadow->scale.vx;
        update_model_matrix(shadow);
        if (shadow->id != 0xFFFFFFFF && shadow->mesh.primitives)
        {
            hd_capture(HD_SHADOW + group - 1, 0, shadow);
            draw_model(shadow, &panel_ot[scene_buffer], 6);
        }
    }
    for (index = 0; index < 32; ++index)
    {
        MODEL_EFFECT *effect = &model_effects[index];
        MODEL *model;
        if (effect->active == 0xFFFFFFFF)
            break;
        if (!effect->active)
            continue;
        XASSERT(effect->model < 16 && effect->parent < 64);
        model = &effect_models[effect->model];
        model->scale.vx = effect->scale_x;
        model->scale.vy = effect->scale_y;
        model->scale.vz = effect->scale_z;
        model->coord.coord.t[0] = effect->x;
        model->coord.coord.t[1] = effect->y;
        model->coord.coord.t[2] = effect->z;
        model->coord.super = effect->parent ? &scene_models[effect->parent].coord : NULL;
        rotate_effect(model, effect);
        if (model->id != 0xFFFFFFFF && model->mesh.primitives)
        {
            hd_capture(HD_EFFECT + index, 0, model);
            draw_model(model, &scene_ot[scene_buffer], 4);
        }
    }
    draw_room_models(1, &room_ot[scene_buffer]);
    draw_room_models(0, &scene_ot[scene_buffer]);
overlays:
    if (frame_clock.paused != 0 && game.debug_mode == 0)
    {
        mode = inventory.mode;
        interface_sprites[18].x = 0;
        interface_sprites[18].y = 0;
        table = mode == 0 ? scene_ot : inventory_ot;
        buffer = scene_buffer;
        hd_sprite(&interface_sprites[18], &table[buffer], 0);
    }
    mode = inventory.mode;
    if (mode == 2)
        draw_pickup();
    else if (mode == 1)
        draw_inventory();
    else if (mode == 3)
        draw_item_prompt();
    if (frame_clock.timer_mode == 1)
        draw_countdown();
    if (health_bar.visible != 0)
    {
        buffer = scene_buffer;
        draw_health_bar(&inventory_ot[buffer]);
    }
    if (panel_phase() != 0)
    {
        if (inventory.mode == 0)
        {
            advance_messages();
            buffer = scene_buffer;
            draw_dialogue(&room_ot[buffer]);
            if (inventory.mode != 0 || health_bar.visible != 0)
                goto menu_overlay;
        }
        else
        {
        menu_overlay:
            buffer = scene_buffer;
            table = GsSortOtNative(&inventory_ot[buffer], &room_ot[buffer]);
        }
        buffer = scene_buffer;
        table = GsSortOtNative(&panel_ot[buffer], &scene_ot[buffer]);
        buffer = scene_buffer;
        table = GsSortOtNative(&scene_ot[buffer], &room_ot[buffer]);
    }
    else
    {
        if (inventory.mode == 0)
        {
            advance_messages();
            buffer = scene_buffer;
            draw_dialogue(&room_ot[buffer]);
            if (inventory.mode != 0 || health_bar.visible != 0)
                goto game_overlay;
        }
        else
        {
        game_overlay:
            buffer = scene_buffer;
            table = GsSortOtNative(&inventory_ot[buffer], &room_ot[buffer]);
        }
        buffer = scene_buffer;
        table = GsSortOtNative(&scene_ot[buffer], &room_ot[buffer]);
        buffer = scene_buffer;
        table = GsSortOtNative(&panel_ot[buffer], &room_ot[buffer]);
    }
    DrawSync(0);
    ResetGraph(1);
    GsSwapDispBuff();
    GsSortClearNative(0, 0, 0, table->tag);
    submit_table(table);
    if (game.debug_mode != 0)
        draw_debug_page();
    if (frame_clock.paused)
        hd_freeze(table);
    if (!hd_selected())
        gs_publish_display_buffer();
    hd_finish_scene();
    gpu_frame_end();
    schedule_scene_frame();
}

void define_display_buffers(uint32 x0, uint32 y0, uint32 x1, uint32 y1)
{
    FUNCTION_MARKER(0x8004DF4C, "SLUS_004.64");
    GsDefDispBuff(x0, y0, x1, y1);
}

sint32 clear_framebuffers(void)
{
    PSX_RECT rectangle;
    FUNCTION_MARKER(0x800378E8, "SLUS_004.64");
    rectangle.x = 0;
    rectangle.y = 0;
    rectangle.w = 320;
    rectangle.h = 480;
    ClearImage(&rectangle, 0, 0, 0);
    return DrawSync(0);
}

uint32 fade_scene_out(uint32 mode)
{
    FUNCTION_MARKER(0x80028898, "SLUS_004.64");
    draw_scene();
    draw_scene();
    DrawSync(0);
    start_transition(128, 0, mode);
    while (poll_transition() != 0)
    {
    }
    scene_faded = 1;
    return 1;
}

void fade_scene_in(uint32 mode)
{
    PSX_RECT rectangle;
    FUNCTION_MARKER(0x800288F4, "SLUS_004.64");
    present_modal_frame(1);
    rectangle.x = 0;
    rectangle.y = 0;
    rectangle.w = 320;
    rectangle.h = 480;
    ClearImage(&rectangle, 0, 0, 0);
    DrawSync(0);
    if (GsGetActiveBuff())
        GsSwapDispBuff();
    draw_script_frame();
    DrawSync(0);
    start_transition(0, 128, mode);
    while (poll_transition())
    {
        ;
    }
    apply_room_lighting();
    scene_faded = 0;
}

void increase_gray_overlay(uint32 step)
{
    uint32 value;
    FUNCTION_MARKER(0x800289A8, "SLUS_004.64");
    script_save.info[9] = 1;
    script_save.info[10] = 0;
    do
    {
        update_scene_frame();
        value = script_save.info[10] + (step << 1);
        script_save.info[10] = value;
    } while ((sint32)value < 256);
    script_save.info[10] = 255;
    update_scene_frame();
}

void decrease_gray_overlay(uint32 step)
{
    uint32 value;
    FUNCTION_MARKER(0x80028A20, "SLUS_004.64");
    script_save.info[9] = 1;
    script_save.info[10] = 255;
    do
    {
        update_scene_frame();
        value = script_save.info[10] - (step << 1);
        script_save.info[10] = value;
    } while ((sint32)value > 0);
    script_save.info[10] = 0;
    update_scene_frame();
}

void show_error_screen(const char *message)
{
    PSX_RECT rectangle;
    FUNCTION_MARKER(0x80028C44, "SLUS_004.64");
    rectangle.x = 0;
    rectangle.y = 0;
    rectangle.w = 320;
    rectangle.h = 480;
    ClearImage(&rectangle, 32, 32, 64);
    FntLoad(960, 256);
    SetDumpFnt(FntOpen(-144, -104, 320, 200, 0, 512));
    print_to_both_buffers(message, -100, -20, 280, 100);
}

void print_to_both_buffers(const char *message, sint32 x, sint32 y, sint32 width, sint32 height)
{
    uint32 index;
    FUNCTION_MARKER(0x80037934, "SLUS_004.64");
    SetDumpFnt(FntOpen(x, y, width, height, 0, 256));
    for (index = 0; index < 2; ++index)
    {
        GsSwapDispBuff();
        FntPrint(message);
        FntFlush(-1);
        DrawSync(0);
    }
    SetDumpFnt(FntOpen(-144, -104, 320, 200, 0, 512));
}

sint32 reset_graph_after_sync(void)
{
    FUNCTION_MARKER(0x8001EFF8, "SLUS_004.64");
    DrawSync(0);
    psx_native_poll_events();
    return ResetGraph(1);
}
