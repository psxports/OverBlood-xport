#include "functions.h"
#include "hd.h"
#include "psx_gpu.h"

static sint32 loading_enabled;

static GsSPRITE loading_sprite;
GsSPRITE interface_sprites[20];
static GsSPRITE font_sprites[160];

uint32 slice_sprite(const GsSPRITE *source, GsSPRITE *target, uint32 u, uint32 v, uint32 width, uint32 height)
{
    FUNCTION_MARKER(0x8001AA28, "SLUS_004.64");
    *target = *source;
    target->w = (uint16)width;
    target->h = (uint16)height;
    target->u = (uint8)(source->u + u);
    target->v = (uint8)(source->v + v);
    target->scaley = source->scalex;
    return (uint16)source->scalex;
}

void enable_loading_sprite(void)
{
    FUNCTION_MARKER(0x80016250, "SLUS_004.64");
    loading_enabled = 1;
    loading_sprite.attribute &= 0xF7FFFFFF;
}

void disable_loading_sprite(void)
{
    loading_enabled = 0;
}

void draw_loading_spr(void)
{
    uint32 active;
    FUNCTION_MARKER(0x80015FF8, "SLUS_004.64");
    if (!loading_enabled)
        return;
    loading_sprite.rotate = (uint32)loading_sprite.rotate + 512;
    active = GsGetActiveBuff();
    scene_buffer = active;
    set_packet_buffer(frame_packets[active]);
    GsClearOtNative(0, 0, &scene_ot[scene_buffer]);
    hd_begin_ui();
    hd_sprite(&loading_sprite, &scene_ot[scene_buffer], 0);
    DrawSync(0);
    ResetGraph(1);
    GsSwapDispBuff();
    GsSortClearNative(0, 0, 0, scene_ot[scene_buffer].tag);
    submit_table(&scene_ot[scene_buffer]);
    gs_publish_display_buffer();
    hd_finish_scene();
    present_modal_frame(1);
}

uint32 draw_countdown(void)
{
    sint32 seconds, remainder;
    uint32 index, digits[3];
    FUNCTION_MARKER(0x800142B4, "SLUS_004.64");
    seconds = countdown_seconds();
    if (seconds == 0)
    {
        set_draining_bar(0, 0, 0);
        set_scene_exit(0);
        frame_clock.timer_mode = 2;
    }
    digits[0] = seconds / 100;
    remainder = seconds % 100;
    digits[1] = remainder / 10;
    digits[2] = remainder % 10;
    interface_sprites[17].x = 100;
    interface_sprites[17].y = 88;
    for (index = 0; index < 3; ++index)
    {
        GsSPRITE *sprite;
        XASSERT(digits[index] < 14);
        sprite = &interface_sprites[digits[index] + 6];
        sprite->x = (sint16)(13 * index + 100);
        sprite->y = 88;
        hd_sprite(sprite, &scene_ot[scene_buffer], 0);
    }
    return 0;
}

uint32 init_option_sprite(GsSPRITE *sprite, uint32 page_x, uint32 page_y, uint32 u, uint32 v, uint32 x, uint32 y, uint32 width, uint32 height, uint32 clut_x, uint32 clut_y)
{
    FUNCTION_MARKER(0x8002F9B0, "SLUS_004.64");
    sprite->attribute = 64;
    sprite->mx = 16;
    sprite->my = 16;
    sprite->w = width;
    sprite->h = height;
    sprite->x = x;
    sprite->y = y;
    sprite->tpage = GetTPage(0, 0, (sint32)page_x, (sint32)page_y);
    sprite->u = u;
    sprite->v = v;
    sprite->cx = clut_x;
    sprite->cy = clut_y;
    sprite->r = 128;
    sprite->g = 128;
    sprite->b = 128;
    sprite->rotate = 0;
    sprite->scalex = 4096;
    sprite->scaley = 4096;
    return 4096;
}

uint32 upload_tim(uint32 index, const uint8 *tim, uint32 bytes)
{
    GpuTimImage image;
    GsSPRITE *descriptor;
    uint32 result;
    sint32 x, y;
    FUNCTION_MARKER(0x8001A598, "SLUS_004.64");
    psx_native_poll_events();
    DrawSync(0);
    SetDispMask(1);
    if (bytes < 8 || !gpu_decode_tim_body(tim + 4, bytes - 4, &image))
        abort();
    result = LoadImagePSX(&image.pixels, (uint32 *)image.pixel_data);
    if ((image.mode & 8) != 0)
        result = LoadImagePSX(&image.clut, (uint32 *)image.clut_data);
    if (index == 0)
        return result;
    XASSERT(index < 20);
    descriptor = &interface_sprites[index];
    descriptor->attribute = (image.mode & 3) << 24 | 0x40;
    descriptor->w = image.pixels.w;
    descriptor->x = 0;
    descriptor->y = 0;
    descriptor->h = image.pixels.h;
    descriptor->mx = 16;
    descriptor->my = 16;
    x = image.pixels.x;
    y = image.pixels.y;
    descriptor->tpage = GetTPage(0, 0, x, y);
    descriptor->u = (uint8)(x % 64);
    descriptor->v = (uint8)(y % 256);
    descriptor->cx = (uint16)image.clut.x;
    descriptor->rotate = 0;
    descriptor->cy = (uint16)image.clut.y;
    descriptor->r = 128;
    descriptor->g = 128;
    descriptor->b = 128;
    descriptor->scalex = 4096;
    descriptor->scaley = 4096;
    return index * 36;
}

uint32 load_font_textures(void)
{
    uint32 row;
    uint32 column;
    uint32 bytes;
    FUNCTION_MARKER(0x80016120, "SLUS_004.64");
    bytes = load_resource_file("Tim\\Messfnt.tim", (uint8 *)resource_staging, sizeof(resource_staging));
    upload_tim(19, (const uint8 *)resource_staging, bytes);
    for (row = 0; row < 10; ++row)
    {
        for (column = 0; column < 16; ++column)
        {
            slice_sprite(&interface_sprites[19], &font_sprites[16 * row + column], 8 * column, 16 * row, 8, 16);
        }
    }
    bytes = load_resource_file("Tim\\Sysfnt.tim", (uint8 *)resource_staging, sizeof(resource_staging));
    upload_tim(5, (const uint8 *)resource_staging, bytes);
    slice_sprite(&interface_sprites[5], &loading_sprite, 20, 20, 44, 44);
    loading_sprite.rotate = 0;
    loading_sprite.attribute &= 0xF7FFFFFF;
    loading_sprite.mx = loading_sprite.my = 22;
    return 22;
}

static uint32 load_interface_textures(uint32 mode)
{
    char path[64];
    const uint8 *archive = (const uint8 *)resource_staging;
    sint32 count;
    uint32 index, result, offset, bytes;
    GsSPRITE *descriptor;
    FUNCTION_MARKER(0x8001A858, "SLUS_004.64");
    snprintf(path, sizeof(path), "Tim\\tim_b%03u.all", mode);
    result = load_resource_file(path, (uint8 *)resource_staging, sizeof(resource_staging));
    if (result == 0)
    {
        resource_load_error("All Tim File Load Error");
        result = wait_cross_press();
    }
    memcpy(&count, archive, sizeof(count));
    if (count > 0)
    {
        if (result < 4 || (uint32)count > (result - 4) / 40)
            abort();
        for (index = 0; (sint32)index < count; ++index)
        {
            memcpy(&offset, archive + 36 + index * 40, sizeof(offset));
            memcpy(&bytes, archive + 40 + index * 40, sizeof(bytes));
            if (offset > result || bytes > result - offset)
                abort();
            upload_tim(index, archive + offset, bytes);
        }
        result = 0;
    }
    if (mode == 0)
    {
        for (index = 0; index < 11; ++index)
        {
            descriptor = &interface_sprites[index + 6];
            descriptor->attribute = descriptor->attribute & 0x8FFFFFFF | 0x40000000;
        }
        result = 0;
    }
    return result;
}

uint32 restore_interface_textures(void)
{
    FUNCTION_MARKER(0x8001A830, "SLUS_004.64");
    return load_interface_textures(0);
}
