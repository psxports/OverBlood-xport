#include "functions.h"

uint32 resource_staging[0x70000 / sizeof(uint32)];

sint32 bind_krom_font(void)
{
    static uint8 pixels[0x1B8DE];
    size_t bytes;
    if (!xport_file_read("DATA/KROM15.BIN", pixels, sizeof(pixels), &bytes) || bytes != sizeof(pixels))
        return 0;
    return krom_bind_font(pixels, (uint32)bytes, 0x2000, 0x5D68);
}

void uppercase_resource_name(uint8 *destination, const uint8 *source, sint32 length)
{
    sint32 index;
    uint32 character;
    FUNCTION_MARKER(0x800222D0, "SLUS_004.64");
    for (index = 0; index < length; ++index)
    {
        character = *source;
        if (character - 0x61 < 26)
            character += 0xE0;
        else
            character = *source;
        *destination = (uint8)character;
        ++destination;
        ++source;
    }
    *destination = 0;
}

static void data_path(char path[512], const char *name)
{
    size_t i = 5;
    memcpy(path, "DATA/", i);
    while (*name)
    {
        char c = *name++;
        if (i >= 511)
            abort();
        if (c >= 'a' && c <= 'z')
            c -= 'a' - 'A';
        path[i++] = c == '\\' ? '/' : c;
    }
    path[i] = 0;
}

sint32 load_resource_file(const char *name, uint8 *destination, uint32 capacity)
{
    char path[512];
    size_t length, bytes;
    data_path(path, name);
    reset_graph_after_sync();
    if (!xport_file_size(path, &length) || length > capacity || length > INT32_MAX || !xport_file_read(path, destination, length, &bytes) || bytes != length)
        abort();
    draw_loading_spr();
    return (sint32)bytes;
}

uint32 load_named_resource_slice(const char *name, uint8 *destination, uint32 offset, uint32 length)
{
    char path[512];
    data_path(path, name);
    reset_graph_after_sync();
    FILE *file = xport_fopen(path, "rb");
    if (!file)
        abort();
    if (offset > INT32_MAX || fseek(file, (long)offset, SEEK_SET) || xport_fread(destination, 1, length, file) != length)
    {
        fclose(file);
        abort();
    }
    fclose(file);
    return length;
}

void resource_load_error(const char *message)
{
    print_to_both_buffers(message, -144, -104, 320, 200);
}
