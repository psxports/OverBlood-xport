#include "functions.h"
#include "hd.h"

static const char *const base_models[] = {
    "Tmd\\CUBE.TMD",
    "Tmd\\CUBE.TMD",
    "Tmd\\CUBE.TMD",
    "Tmd\\CUBE.TMD",
    "Tmd\\CUBE.TMD",
    "Tmd\\CUBE.TMD",
    "Tmd\\CUBE.TMD",
    "Tmd\\CUBE.TMD",
    NULL,
};

static const char *const model_banks[] = {
    "Tmd\\SHAD.TMD",
    "Tmd\\Zeus.tmd",
    NULL,
};

static const char *const actor_paths[] = {
    "Tmd\\RAZC.TMD",
    "Tmd\\RAZN.TMD",
    "Tmd\\RAZV.TMD",
    "Tmd\\PIPO.TMD",
    "Tmd\\MIDIC.TMD",
    "Tmd\\PRAZ.TMD",
    "Tmd\\RAZW.TMD",
    "Tmd\\ITEMW.TMD",
    "Tmd\\ITEMH.TMD",
    "Tmd\\MONS.TMD",
    "Tmd\\MONS2.TMD",
    "Tmd\\MONS3.TMD",
    "Tmd\\DOCA.TMD",
    "Tmd\\DOCB.TMD",
    "Tmd\\KAGE.TMD",
    "Tmd\\WPRAZ.TMD",
    "Tmd\\PIPOR.TMD",
};

static const uint8 alternate_models[] = {13, 13, 13, 16, 12, 5, 6, 7, 8, 14, 14, 11, 12, 13, 14, 11, 3};

typedef struct MODEL_FILES
{
    uint32 base[8][2048 / 4];
    uint32 effects[2][4096 / 4];
    uint32 actor[6][54828 / 4];
    uint32 room[106192 / 4];
} MODEL_FILES;

static MODEL_FILES *files;
static uint32 room_bytes;
uint32 room_model_count;
MODEL scene_models[64], effect_models[16];
MODEL_BANK actor_models[8];

static uint32 draw_memory_error(void)
{
    FUNCTION_MARKER(0x80035F6C, "SLUS_004.64");
    FntFlush(-1);
    present_modal_frame(1);
    ResetGraph(1);
    return GsSwapDispBuff();
}

void allocate_model_files(void)
{
    uint32 index;
    FUNCTION_MARKER(0x80035FA4, "SLUS_004.64");
    files = calloc(1, sizeof(*files));
    if (!files)
    {
        FntLoad(448, 256);
        SetDumpFnt(FntOpen(32, 32, 320, 200, 0, 256));
        for (;;)
        {
            FntPrint("out of memory");
            draw_memory_error();
        }
    }
    for (index = 0; index < 8; ++index)
    {
        actor_models[index].resource = 0xFFFFFFFF;
    }
}

void print_model_ranges(void)
{
    char range[48];
    snprintf(range, sizeof(range), "%p-%p", (void *)files->room, (void *)((uint8 *)files->room + room_bytes));
    FntPrint("ROOM-ADDR = %s\n", range);
}

void print_model_storage(void)
{
    char range[48];
    snprintf(range, sizeof(range), "%p-%p", (void *)files, (void *)(files + 1));
    FntPrint("AREA1 = %s\n", range);
}

GsCOORDINATE2 *update_model_matrix(MODEL *object)
{
    MATRIX *matrix = &object->coord.coord;
    FUNCTION_MARKER(0x8001B21C, "SLUS_004.64");
    object->translation.vx = matrix->t[0];
    object->translation.vy = matrix->t[1];
    object->translation.vz = matrix->t[2];
    RotMatrix(&object->rotation, matrix);
    ScaleMatrix(matrix, &object->scale);
    TransMatrix(matrix, &object->translation);
    object->coord.flg = 0;
    return &object->coord;
}

static void reset_transform(MODEL *object)
{
    MATRIX *matrix = &object->coord.coord;
    matrix->t[0] = matrix->t[1] = matrix->t[2] = 0;
    object->scale.vx = object->scale.vy = object->scale.vz = 4096;
}

static uint32 model_count(const uint8 *data, uint32 bytes, uint32 capacity)
{
    uint32 header[3];
    if (bytes < sizeof(header))
        abort();
    memcpy(header, data, sizeof(header));
    if (header[0] != 65 || header[1] & 1 || header[2] > capacity || header[2] > (bytes - 12) / 28)
        abort();
    return header[2];
}

static void init_model(MODEL *object, uint8 *data, uint32 bytes, uint32 index, uint32 id)
{
    reset_transform(object);
    object->coord.super = NULL;
    GsLinkObject4Native(&object->mesh, data + 12, bytes - 12, index);
    object->flags = 0;
    object->id = id;
    update_model_matrix(object);
}

static void load_base_models(const char *path, uint32 bank)
{
    uint8 *data = (uint8 *)files->base[bank];
    sint32 bytes;
    uint32 count, index;
    FUNCTION_MARKER(0x8001EC00, "SLUS_004.64");
    hd_release();
    bytes = load_resource_file(path, data, sizeof(files->base[bank]));
    if (!bytes)
        return;
    if (bytes < 0)
        abort();
    count = model_count(data, bytes, 8 - world.next_model);
    for (index = 0; index < count; ++index)
    {
        init_model(&scene_models[world.next_model], data, bytes, index, world.next_model);
        ++world.next_model;
    }
}

static void load_model_bank(uint32 bank, const char *path)
{
    uint8 *data = (uint8 *)files->effects[bank];
    sint32 bytes;
    uint32 count, index;
    FUNCTION_MARKER(0x8001ED6C, "SLUS_004.64");
    hd_release();
    bytes = load_resource_file(path, data, sizeof(files->effects[bank]));
    if (!bytes)
        return;
    if (bytes < 0)
        abort();
    count = model_count(data, bytes, 8);
    for (index = 0; index < count; ++index)
    {
        init_model(&effect_models[8 * bank + index], data, bytes, index, index);
    }
}

void load_room_models(const uint8 *source, uint32 bytes)
{
    uint8 *data = (uint8 *)files->room;
    uint32 index;
    FUNCTION_MARKER(0x8001EA94, "SLUS_004.64");
    if (bytes > sizeof(files->room))
        abort();
    hd_release();
    memcpy(data, source, bytes);
    room_bytes = bytes;
    if (!bytes)
        return;
    room_model_count = model_count(data, bytes, 64 - world.next_model);
    for (index = 0; index < room_model_count; ++index)
    {
        init_model(&scene_models[world.next_model], data, bytes, index, world.next_model);
        ++world.next_model;
    }
}

static uint32 begin_model_bank(MODEL_BANK *bank, uint32 count)
{
    FUNCTION_MARKER(0x80035940, "SLUS_004.64");
    bank->count = 0;
    return count;
}

void load_actor_model(uint32 bank, uint32 value)
{
    MODEL_BANK *group;
    uint32 selected, count, index;
    uint8 *data;
    sint32 bytes;
    FUNCTION_MARKER(0x8001F4C4, "SLUS_004.64");
    if (!bank || bank > 6 || value >= 17)
        abort();
    selected = progress.model_code == 1 ? alternate_models[value] : value;
    group = &actor_models[bank];
    if (group->resource == selected)
        return;
    reset_graph_after_sync();
    stop_xa_track();
    bytes = load_resource_file(actor_paths[selected], (uint8 *)resource_staging, sizeof(resource_staging));
    if (bytes <= 0)
        return;
    if ((uint32)bytes > sizeof(files->actor[0]))
        abort();
    data = (uint8 *)files->actor[bank - 1];
    hd_release();
    memcpy(data, resource_staging, bytes);
    count = begin_model_bank(group, model_count(data, bytes, 35));
    for (index = 0; index < count; ++index)
    {
        MODEL *object = &group->parts[index];
        if (group->resource == 0xFFFFFFFF)
            reset_transform(object);
        object->coord.super = &scene_models[bank].coord;
        GsLinkObject4Native(&object->mesh, data + 12, bytes - 12, index);
        if (group->resource == 0xFFFFFFFF)
            update_model_matrix(object);
        object->flags = 0;
        object->id = index + 1;
    }
    update_model_matrix(&scene_models[bank]);
    group->count = count;
    group->resource = selected;
    progress.model_banks[bank] = selected;
    refresh_camera();
}

uint32 restore_model_banks(void)
{
    uint32 index;
    FUNCTION_MARKER(0x8001663C, "SLUS_004.64");
    for (index = 1; index < 7; ++index)
    {
        load_actor_model(index, progress.model_banks[index]);
    }
    return 0;
}

uint32 init_model_banks(void)
{
    uint32 index;
    FUNCTION_MARKER(0x8001F384, "SLUS_004.64");
    world.next_model = 0;
    for (index = 0; base_models[index]; ++index)
    {
        load_base_models(base_models[index], index);
    }
    world.model_count = world.next_model;
    for (index = 0; model_banks[index]; ++index)
    {
        load_model_bank(index, model_banks[index]);
    }
    restore_model_banks();
    return 7;
}

GsCOORDINATE2 *hide_model(MODEL *object)
{
    FUNCTION_MARKER(0x8001E878, "SLUS_004.64");
    object->flags |= 0x80000000;
    object->coord.flg = 0;
    return &object->coord;
}

GsCOORDINATE2 *show_model(MODEL *object)
{
    FUNCTION_MARKER(0x8001E894, "SLUS_004.64");
    object->flags &= 0x7FFFFFFF;
    object->coord.flg = 0;
    return &object->coord;
}

GsCOORDINATE2 *set_part_visible(uint32 group, uint32 index, uint32 visible)
{
    MODEL *object;
    FUNCTION_MARKER(0x8001E91C, "SLUS_004.64");
    if (group >= 8)
        return NULL;
    if (index >= 35)
        abort();
    object = &actor_models[group].parts[index];
    if (visible == 0)
        return hide_model(object);
    return show_model(object);
}

uint32 set_first_parts_visible(uint32 group, uint32 visible)
{
    uint32 index;
    FUNCTION_MARKER(0x8001E9A0, "SLUS_004.64");
    show_actor((sint32)group);
    for (index = 0; index < 2; ++index)
    {
        MODEL *object = &actor_models[group].parts[index];
        if (visible)
            show_model(object);
        else
            hide_model(object);
        object->coord.flg = 0;
    }
    return 0;
}

void set_model_visible(sint32 object, uint32 enabled)
{
    FUNCTION_MARKER(0x80034D8C, "SLUS_004.64");
    if (object < 8)
    {
        if (enabled)
            show_actor(object);
        else
            hide_actor(object);
    }
    else if (enabled)
        show_model(&scene_models[object]);
    else
        hide_model(&scene_models[object]);
}

void set_model_position(uint32 object, uint32 x, uint32 y, uint32 z)
{
    MODEL *actor;
    FUNCTION_MARKER(0x8003259C, "SLUS_004.64");
    XASSERT(object < 64);
    actor = &scene_models[object];
    actor->coord.coord.t[0] = x;
    actor->coord.coord.t[1] = y;
    actor->coord.coord.t[2] = z;
    actor->coord.flg = 0;
    update_model_matrix(actor);
}

void set_placement_position(uint32 object, uint32 x, uint32 y, uint32 z)
{
    MODEL *actor;
    FUNCTION_MARKER(0x80032694, "SLUS_004.64");
    XASSERT(object < 64);
    actor = &scene_models[object];
    actor->coord.coord.t[0] = x;
    actor->coord.coord.t[1] = y;
    actor->coord.coord.t[2] = z;
    actor->coord.flg = 0;
    update_model_matrix(actor);
}

void set_model_xz(uint32 object, uint32 x, uint32 z)
{
    MODEL *actor;
    FUNCTION_MARKER(0x80032624, "SLUS_004.64");
    XASSERT(object < 64);
    actor = &scene_models[object];
    actor->coord.coord.t[0] = x;
    actor->coord.coord.t[2] = z;
    actor->coord.flg = 0;
    update_model_matrix(actor);
}

GsCOORDINATE2 *copy_model_pose(MODEL *target, const MODEL *source)
{
    uint32 axis;
    FUNCTION_MARKER(0x80015A50, "SLUS_004.64");
    for (axis = 0; axis < 3; ++axis)
    {
        target->coord.coord.t[axis] = source->coord.coord.t[axis];
    }
    target->rotation.vx = source->rotation.vx;
    target->rotation.vy = source->rotation.vy;
    target->rotation.vz = source->rotation.vz;
    target->coord.flg = 0;
    return update_model_matrix(target);
}

void spin_item_prompt(void)
{
    MODEL *model = &effect_models[8];
    FUNCTION_MARKER(0x8002E8C8, "SLUS_004.64");
    model->rotation.vy = (sint16)(model->rotation.vy + 50);
    model->rotation.vz = (sint16)(model->rotation.vz + 50);
    model->coord.flg = 0;
    update_model_matrix(model);
}

void refresh_actor_matrices(void)
{
    uint32 object;
    FUNCTION_MARKER(0x80022A08, "SLUS_004.64");
    for (object = 1; object < 5; ++object)
    {
        scene_models[object].coord.flg = 0;
        update_model_matrix(&scene_models[object]);
    }
}

void set_party_scale(uint32 mode)
{
    uint32 object;
    FUNCTION_MARKER(0x800228D0, "SLUS_004.64");
    progress.half_scale = mode;
    for (object = 1; object < 5; ++object)
    {
        VECTOR *scale = &scene_models[object].scale;
        scale->vx = scale->vy = scale->vz = progress.half_scale ? 2048 : 4096;
        set_actor_display_height(object, world.current_floor);
    }
    refresh_actor_matrices();
}

uint32 get_model_component(uint32 index, uint32 property)
{
    MODEL *model;
    FUNCTION_MARKER(0x80032B7C, "SLUS_004.64");
    if (property > 8)
        return 0;
    XASSERT(index < 64);
    model = &scene_models[index];
    switch (property)
    {
        case 0:
        case 1:
        case 2:
            return model->coord.coord.t[property];
        case 3:
            return model->scale.vx;
        case 4:
            return model->scale.vy;
        case 5:
            return model->scale.vz;
        case 6:
            return model->rotation.vx;
        case 7:
            return model->rotation.vy;
        case 8:
            return model->rotation.vz;
    }
    return 0;
}

static void write_model_component(uint32 object, uint32 component, uint32 value)
{
    MODEL *model;
    XASSERT(object < 64);
    model = &scene_models[object];
    switch (component)
    {
        case 0:
        case 1:
        case 2:
            model->coord.coord.t[component] = value;
            break;
        case 3:
            model->scale.vx = value;
            break;
        case 4:
            model->scale.vy = value;
            break;
        case 5:
            model->scale.vz = value;
            break;
        case 6:
            model->rotation.vx = (sint16)value;
            break;
        case 7:
            model->rotation.vy = (sint16)value;
            break;
        case 8:
            model->rotation.vz = (sint16)value;
            break;
    }
    update_model_matrix(model);
    model->coord.flg = 0;
}

void set_model_component(uint32 object, uint32 component, uint32 value)
{
    FUNCTION_MARKER(0x800327A0, "SLUS_004.64");
    if (object)
        write_model_component(object, component, value);
}

void add_model_component(uint32 object, uint32 component, uint32 delta)
{
    FUNCTION_MARKER(0x80032948, "SLUS_004.64");
    if (object)
        write_model_component(object, component, get_model_component(object, component) + delta);
}

uint32 align_party_models(void)
{
    uint32 index;
    FUNCTION_MARKER(0x80020BE0, "SLUS_004.64");
    for (index = 1; index < 5; ++index)
    {
        MODEL *model = &scene_models[index];
        model->coord.coord.t[1] = world.floor_height[world.current_floor] - (progress.half_scale ? 850 : 1700);
        model->coord.flg = 0;
        update_model_matrix(model);
    }
    return 0;
}

void set_model_parent(uint32 parent, uint32 child)
{
    FUNCTION_MARKER(0x80020CB8, "SLUS_004.64");
    XASSERT(parent < 64 && child < 64);
    scene_models[child].coord.super = parent ? &scene_models[parent].coord : NULL;
}

void set_part_parent(uint32 group, uint32 index, uint32 child)
{
    FUNCTION_MARKER(0x80020D0C, "SLUS_004.64");
    XASSERT(group < 8 && (!group || index < 35) && child < 64);
    scene_models[child].coord.super = group ? &actor_models[group].parts[index].coord : NULL;
}
