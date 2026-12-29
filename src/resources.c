#include "functions.h"

static FILE *open_resource(const char *path);

#ifdef AP_WEB
    #include <strings.h>
#endif

uint32 resource_staging[0x70000 / sizeof(uint32)];

typedef struct RESOURCE
{
    const char *path;
    uint32 first_sector;
    uint32 bytes;
    uint32 sector_bytes;
} RESOURCE;

static const RESOURCE resources[] = {
#include "resource_catalog.inc"
};

static const RESOURCE *resource_by_name(const char *name)
{
    char key[512];
    size_t index, length = 0;
    if (strncmp(name, "i:\\pax\\ob\\", 10) == 0 || strncmp(name, "I:\\PAX\\OB\\", 10) == 0)
        name += 10;
    while (*name == '/' || *name == '\\')
    {
        ++name;
    }
    while (*name && *name != ';')
    {
        if (length + 1 >= sizeof(key))
            return NULL;
        key[length++] = *name == '\\' ? '/' : *name;
        ++name;
    }
    key[length] = 0;
    for (index = 0; index < sizeof(resources) / sizeof(resources[0]); ++index)
#ifdef AP_WEB
        if (strncasecmp(key, resources[index].path, sizeof(key)) == 0)
#else
        if (_strnicmp(key, resources[index].path, sizeof(key)) == 0)
#endif
            return &resources[index];
    return NULL;
}

static const RESOURCE *resource_by_sector(uint32 sector)
{
    size_t index;
    for (index = 0; index < sizeof(resources) / sizeof(resources[0]); ++index)
    {
        if (sector >= resources[index].first_sector && sector - resources[index].first_sector < (resources[index].bytes + 2047) / 2048)
            return &resources[index];
    }
    return NULL;
}

typedef struct STREAM_SOURCE
{
    const RESOURCE *resource;
    FILE *file;
} STREAM_SOURCE;

static STREAM_SOURCE stream_source;

static void close_resource_source(void *context)
{
    STREAM_SOURCE *source = (STREAM_SOURCE *)context;
    if (source->file != NULL)
        fclose(source->file);
    source->file = NULL;
    source->resource = NULL;
}

static sint32 read_resource_sector(void *context, uint32 sector, uint8 buffer[2352], uint32 *sector_bytes)
{
    STREAM_SOURCE *source = (STREAM_SOURCE *)context;
    const RESOURCE *resource = resource_by_sector(sector);
    uint32 relative, bytes, offset;
    uint8 *output;
    if (resource == NULL)
        return 0;
    if (source->file == NULL || source->resource != resource)
    {
        close_resource_source(source);
        source->file = open_resource(resource->path);
        if (source->file == NULL)
            return 0;
        source->resource = resource;
    }
    relative = sector - resource->first_sector;
    offset = relative * resource->sector_bytes;
    if (offset > INT32_MAX || fseek(source->file, (long)offset, SEEK_SET) != 0)
        return 0;
    output = resource->sector_bytes == 2352 ? buffer : buffer + 24;
    bytes = resource->sector_bytes == 2352 ? 2352 : resource->bytes - relative * 2048;
    if (bytes > resource->sector_bytes)
        bytes = resource->sector_bytes;
    if (xport_fread(output, 1, bytes, source->file) != bytes)
        return 0;
    if (bytes < resource->sector_bytes)
        memset(output + bytes, 0, resource->sector_bytes - bytes);
    *sector_bytes = resource->sector_bytes;
    return 1;
}

static CdlFILE *search_resource_source(void *context, CdlFILE *result, const char *path)
{
    return find_extracted_resource(result, path);
}

sint32 mount_resource_source(void)
{
    const RESOURCE *last = &resources[sizeof(resources) / sizeof(resources[0]) - 1];
    XPORT_CD_SOURCE source;
    source.context = &stream_source;
    source.sectors = last->first_sector + (last->bytes + 2047) / 2048;
    source.read_sector = read_resource_sector;
    source.search_file = search_resource_source;
    source.close = close_resource_source;
    return xport_cd_mount_source(&source);
}

CdlFILE *find_extracted_resource(CdlFILE *result, const char *filename)
{
    const RESOURCE *resource = resource_by_name(filename);
    const char *basename;
#ifndef AP_WEB
    FILE *file;
#endif
    if (resource == NULL)
        return NULL;
#ifndef AP_WEB
    file = open_resource(resource->path);
    if (file == NULL)
        return NULL;
    fclose(file);
#endif
    memset(result, 0, sizeof(*result));
    CdIntToPos((sint32)resource->first_sector, &result->pos);
    result->size = resource->bytes;
    basename = strrchr(resource->path, '/');
    basename = basename == NULL ? resource->path : basename + 1;
    strncpy(result->name, basename, sizeof(result->name));
    return result;
}

sint32 read_resource_blocks(uint32 location, void *destination, uint32 count)
{
    CdlLOC position;
    const RESOURCE *resource, *opened_resource = NULL;
    FILE *file = NULL;
    uint8 *output = (uint8 *)destination;
    uint32 sector, relative, file_offset, bytes, index;
    sint32 success = 0;
    memcpy(&position, &location, sizeof(position));
    sector = CdPosToInt(&position);
    if (count > UINT32_MAX / 2048 || destination == NULL)
        return 0;
    for (index = 0; index < count; ++index)
    {
        resource = resource_by_sector(sector + index);
        if (resource == NULL)
            goto finished;
        if (resource != opened_resource)
        {
            if (file != NULL)
                fclose(file);
            file = open_resource(resource->path);
            opened_resource = resource;
            if (file == NULL)
                goto finished;
        }
        relative = sector + index - resource->first_sector;
        file_offset = relative * resource->sector_bytes;
        if (resource->sector_bytes == 2352)
            file_offset += 24;
        if (file_offset > INT32_MAX || fseek(file, (long)file_offset, SEEK_SET) != 0)
            goto finished;
        bytes = resource->bytes - relative * 2048;
        if (bytes > 2048)
            bytes = 2048;
        if (xport_fread(output + index * 2048, 1, bytes, file) != bytes)
            goto finished;
        if (bytes < 2048)
            memset(output + index * 2048 + bytes, 0, 2048 - bytes);
    }
    success = 1;
finished:
    if (file != NULL)
        fclose(file);
    return success;
}

static uint32 (*res_callback)(void);

void set_res_callback(uint32 (*callback)(void))
{
    FUNCTION_MARKER(0x8003943C, "SLUS_004.64");
    res_callback = callback;
}

static sint32 read_res_file(const char *filename, uint8 *destination, uint32 capacity)
{
    CdlFILE file;
    uint32 count, packed;
    FUNCTION_MARKER(0x8003944C, "SLUS_004.64");
    while (find_extracted_resource(&file, filename) == 0)
    {
    }
    count = (file.size + 2047) / 2048;
    if (count > capacity / 2048)
        abort();
    memcpy(&packed, &file.pos, 4);
    if (!read_resource_blocks(packed, destination, count))
    {
#ifndef NDEBUG
        fprintf(stderr, "OBL: Cannot read extracted resource %s\n", filename);
#endif
        abort();
    }
    if (res_callback)
        res_callback();
    return (sint32)file.size;
}

static uint32 read_res_sectors(uint32 location, uint8 *destination, uint32 count)
{
    FUNCTION_MARKER(0x80039CCC, "SLUS_004.64");
    if (count > UINT32_MAX / 2048 || !read_resource_blocks(location, destination, count))
    {
#ifndef NDEBUG
        fprintf(stderr, "OBL: Cannot read extracted resource blocks at %08X\n", location);
#endif
        abort();
    }
    if (res_callback)
        res_callback();
    return 1;
}

CdlFILE *lookup_res_file(const char *filename, CdlFILE *location)
{
    FUNCTION_MARKER(0x80039A00, "SLUS_004.64");
    while (find_extracted_resource(location, filename) == 0)
    {
    }
    return location;
}

static sint32 read_host_chunk(sint32 handle, uint32 count, uint8 *buffer)
{
    FUNCTION_MARKER(0x8006EA1C, "SLUS_004.64");
    return PCread(handle, (char *)buffer, (sint32)count);
}

static sint32 read_host_buffer(sint32 handle, uint8 *buffer, uint32 count)
{
    uint32 total = 0, chunk;
    sint32 actual;
    FUNCTION_MARKER(0x8006E698, "SLUS_004.64");
    while (count != 0)
    {
        chunk = count > 0x8000 ? 0x8000 : count;
        actual = read_host_chunk(handle, chunk, buffer);
        total += actual;
        if (actual == -1)
            return -1;
        buffer += (uint32)actual;
        count -= actual;
        if (actual < (sint32)chunk)
            break;
    }
    return (sint32)total;
}

sint32 read_host_stream(const char *path, uint8 *destination)
{
    sint32 handle, size;
    uint32 remaining, position, transferred;
    uint8 *current;
    FUNCTION_MARKER(0x80035814, "SLUS_004.64");
    handle = PCopen((char *)path, 0, 0);
    if (handle == -1)
        return -1;
    size = PClseek(handle, 0, 2);
    if (size < 0)
    {
        PCclose(handle);
        return -1;
    }
    remaining = size;
    current = destination;
    position = 0;
    for (;;)
    {
        PClseek(handle, (sint32)position, 0);
        transferred = read_host_buffer(handle, current, ((sint32)remaining > 65534 ? 65534 : (sint32)remaining));
        if (transferred > remaining)
        {
            PCclose(handle);
            return -1;
        }
        remaining -= transferred;
        if (transferred == 0)
            break;
        current += transferred;
        if ((sint32)remaining <= 0)
            break;
        position += transferred;
    }
    PCclose(handle);
    return size;
}

static uint32 read_slice_blocks(uint32 location, uint8 *destination, uint32 first_sector, uint32 last_sector, uint32 offset, uint32 final_bytes)
{
    uint32 difference;
    uint32 bytes;
    difference = last_sector - first_sector;
    read_res_sectors(location, destination, difference + 1);
    bytes = final_bytes + 2048 - offset + ((difference - 1) << 11);
    memmove(destination, destination + offset, bytes);
    return bytes;
}

uint32 read_multi_sector_slice(uint32 location, uint8 *destination, uint32 first_sector, uint32 last_sector, uint32 offset, uint32 final_bytes)
{
    FUNCTION_MARKER(0x80039BE4, "SLUS_004.64");
    return read_slice_blocks(location, destination, first_sector, last_sector, offset, final_bytes);
}

static uint32 read_single_sector_slice(uint32 location, uint8 *destination, uint32 start_block, uint32 first_byte, uint32 last_byte)
{
    uint32 length;
    FUNCTION_MARKER(0x80039A44, "SLUS_004.64");
    read_res_sectors(location, destination, 1);
    length = last_byte - first_byte + 1;
    memmove(destination, destination + first_byte, length);
    return length;
}

static uint32 read_two_sector_slice(uint32 location, uint8 *destination, uint32 start_block, uint32 first_byte, uint32 last_byte)
{
    uint32 length;
    FUNCTION_MARKER(0x80039B14, "SLUS_004.64");
    read_res_sectors(location, destination, 2);
    length = last_byte + 2048 - first_byte;
    memmove(destination, destination + first_byte, length);
    return length;
}

static uint32 resource_slice_core(uint32 packed_location, uint8 *destination, uint32 first_sector, uint32 last_sector, uint32 offset, uint32 final_bytes)
{
    CdlLOC position;
    uint32 block, difference, bytes, running;
    memcpy(&position, &packed_location, 4);
    block = CdPosToInt(&position);
    CdIntToPos((sint32)(block + first_sector), &position);
    memcpy(&packed_location, &position, 4);
    difference = last_sector - first_sector;
    if (difference == 0)
        bytes = read_single_sector_slice(packed_location, destination, first_sector, offset, final_bytes);
    else if (difference + 1 == 2)
        bytes = read_two_sector_slice(packed_location, destination, first_sector, offset, final_bytes);
    else
        bytes = read_slice_blocks(packed_location, destination, first_sector, last_sector, offset, final_bytes);
    if (res_callback)
    {
        do
        {
            if (!res_callback)
                abort();
            running = res_callback();
        } while (running != 0);
    }
    return bytes;
}

static uint32 read_named_res_slice(const char *filename, uint8 *destination, uint32 offset, uint32 length)
{
    CdlFILE file;
    uint32 end, first_sector, last_sector, remainder, final_bytes, packed;
    FUNCTION_MARKER(0x8003954C, "SLUS_004.64");
    first_sector = (sint32)offset / 2048;
    end = offset + length;
    last_sector = (sint32)end / 2048;
    remainder = offset - (first_sector << 11);
    final_bytes = end - (last_sector << 11);
    while (find_extracted_resource(&file, filename) == 0)
    {
    }
    memcpy(&packed, &file.pos, 4);
    return resource_slice_core(packed, destination, first_sector, last_sector, remainder, final_bytes);
}

static uint32 read_res_slice(const CdlFILE *descriptor, uint8 *destination, uint32 offset, uint32 length)
{
    uint32 end, first_sector, last_sector, packed;
    FUNCTION_MARKER(0x800397B0, "SLUS_004.64");
    first_sector = (sint32)offset / 2048;
    end = offset + length;
    last_sector = (sint32)end / 2048;
    memcpy(&packed, &descriptor->pos, sizeof(packed));
    return resource_slice_core(packed, destination, first_sector, last_sector, offset - (first_sector << 11), end - (last_sector << 11));
}

sint32 bind_krom_font(void)
{
    static uint8 pixels[0x1B8DE];
    size_t bytes;
    if (!xport_file_read("DATA/KROM15.BIN", pixels, sizeof(pixels), &bytes) || bytes != sizeof(pixels))
        return 0;
    return krom_bind_font(pixels, (uint32)bytes, 0x2000, 0x5D68);
}

static const char *const resource_formats[] = {
    "i:\\pax\\ob\\%s",
    "\\%s;1",
    "\\%s;1",
};

const char *const room_patterns[] = {
    "Rom\\Rom000\\R????.rom",
    "Rom\\Rom020\\R????.rom",
    "Rom\\Rom040\\R????.rom",
    "Rom\\Rom060\\R????.rom",
    "Rom\\Rom080\\R????.rom",
    "Rom\\Rom100\\R????.rom",
    "Rom\\Rom120\\R????.rom",
    "Rom\\Rom140\\R????.rom",
};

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

void format_resource_name(uint8 *destination, const char *name, uint32 mode)
{
    char formatted[256];
    sint32 length;
    FUNCTION_MARKER(0x80036328, "SLUS_004.64");
    sprintf(formatted, resource_formats[mode], name);
    length = (sint32)strlen(formatted);
    uppercase_resource_name(destination, (const uint8 *)formatted, length);
}

static uint32 present_read_error(void)
{
    FUNCTION_MARKER(0x8003609C, "SLUS_004.64");
    FntFlush(-1);
    VSync(0);
    ResetGraph(1);
    return GsSwapDispBuff();
}

static uint32 show_read_error(const char *path)
{
    FUNCTION_MARKER(0x800360D4, "SLUS_004.64");
    FntLoad(960, 256);
    SetDumpFnt(FntOpen(-144, -104, 320, 200, 0, 512));
    while (PadRead(0) & 0x40)
    {
    }
    do
    {
        FntPrint("read error\n");
        FntPrint("%s", path);
        present_read_error();
    } while (!(PadRead(0) & 0x40));
    while (PadRead(0) & 0x40)
    {
    }
    return 0;
}

static uint32 read_host_slice(const char *path, uint8 *destination, uint32 offset, uint32 length)
{
    sint32 handle;
    uint32 remaining, transferred, total;
    uint8 *current;
    FUNCTION_MARKER(0x80036384, "SLUS_004.64");
    handle = PCopen((char *)path, 0, 0);
    if (handle == -1)
    {
        show_read_error(path);
        return 0;
    }
    PClseek(handle, 0, 2);
    PClseek(handle, (sint32)offset, 0);
    remaining = length;
    current = destination;
    total = 0;
    do
    {
        PClseek(handle, (sint32)(offset + total), 0);
        transferred = read_host_buffer(handle, current, ((sint32)remaining > 65534 ? 65534 : (sint32)remaining));
        if (transferred > remaining)
        {
            PCclose(handle);
            return 0;
        }
        if (transferred == 0)
            break;
        current += transferred;
        remaining -= transferred;
        total += transferred;
    } while ((sint32)remaining > 0);
    PCclose(handle);
    memset(current, 0, 2048);
    return total;
}

static sint32 read_host_file(const char *path, uint8 *destination, uint32 capacity)
{
    FILE *file;
    long length;
    uint32 remaining;
    uint32 offset;
    size_t count;
    size_t received;
    FUNCTION_MARKER(0x80036494, "SLUS_004.64");
    file = open_resource(path);
    if (!file)
    {
        show_read_error(path);
        return 0;
    }
    if (fseek(file, 0, SEEK_END) || (length = ftell(file)) < 0 || length > INT32_MAX)
    {
        fclose(file);
        show_read_error(path);
        return 0;
    }
    if (capacity < 2048 || (uint32)length > capacity - 2048)
    {
        fclose(file);
        return 0;
    }
    remaining = (uint32)length;
    offset = 0;
    do
    {
        if (fseek(file, (long)offset, SEEK_SET))
            break;
        count = remaining > 0xFFFE ? 0xFFFE : remaining;
        received = xport_fread(destination, 1, count, file);
        remaining -= (uint32)received;
        if (!received)
            break;
        destination += (uint32)received;
        if ((sint32)remaining <= 0)
            break;
        offset += (uint32)received;
    } while (1);
    fclose(file);
    /* Original terminal memset starts at the current destination */
    memset(destination, 0, 2048);
    return (sint32)length;
}

static sint32 write_host_chunk(sint32 handle, uint32 count, uint8 *buffer)
{
    FUNCTION_MARKER(0x8006EA34, "SLUS_004.64");
    return PCwrite(handle, (char *)buffer, (sint32)count);
}

static sint32 write_host_buffer(sint32 handle, uint8 *buffer, uint32 count)
{
    uint32 total = 0, chunk;
    sint32 actual;
    FUNCTION_MARKER(0x8006E95C, "SLUS_004.64");
    while (count != 0)
    {
        chunk = count > 0x8000 ? 0x8000 : count;
        actual = write_host_chunk(handle, chunk, buffer);
        total += actual;
        if (actual == -1)
            return -1;
        buffer += (uint32)actual;
        count -= actual;
        if (actual < (sint32)chunk)
            break;
    }
    return (sint32)total;
}

uint32 write_host_file(const char *path, uint8 *source, uint32 length)
{
    sint32 handle;
    uint32 remaining, position, transferred;
    uint8 *current;
    FUNCTION_MARKER(0x8003658C, "SLUS_004.64");
    handle = PCcreat((char *)path, 0);
    remaining = length;
    current = source;
    position = 0;
    for (;;)
    {
        PClseek(handle, (sint32)position, 0);
        transferred = write_host_buffer(handle, current, ((sint32)remaining > 65534 ? 65534 : (sint32)remaining));
        if (transferred > remaining)
        {
            PCclose(handle);
            return 0;
        }
        remaining -= transferred;
        if (transferred == 0)
            break;
        current += transferred;
        if ((sint32)remaining <= 0)
            break;
        position += transferred;
    }
    PCclose(handle);
    return length;
}

sint32 load_resource_file(const char *path, uint8 *destination, uint32 capacity, sint32 source_mode)
{
    uint8 filename[256];
    FUNCTION_MARKER(0x80036184, "SLUS_004.64");
    reset_graph_after_sync();
    format_resource_name(filename, path, source_mode);
    if (source_mode == RES_HOST)
        return read_host_file((const char *)filename, destination, capacity);
    return read_res_file((const char *)filename, destination, capacity);
}

static uint32 load_resource_slice_path(const char *path, uint8 *destination, uint32 offset, uint32 length, uint32 source_mode, const CdlFILE *file_location, sint32 explicit_location)
{
    uint8 filename[256];
    FUNCTION_MARKER(0x8003621C, "SLUS_004.64");
    reset_graph_after_sync();
    format_resource_name(filename, path, source_mode);
    if (source_mode == 1)
        return read_named_res_slice((const char *)filename, destination, offset, length);
    if ((sint32)source_mode < 2)
    {
        if (source_mode == 0)
            return read_host_slice((const char *)filename, destination, offset, length);
        return 1;
    }
    if (source_mode == 2)
    {
        if (explicit_location)
            return read_res_slice(file_location, destination, offset, length);
        return read_named_res_slice((const char *)filename, destination, offset, length);
    }
    return 2;
}

uint32 load_resource_slice_native(const char *path, uint8 *destination, uint32 offset, uint32 length, uint32 source_mode, const CdlFILE *file_location)
{
    return load_resource_slice_path(path, destination, offset, length, source_mode, file_location, 1);
}

uint32 load_named_resource_slice(const char *path, uint8 *destination, uint32 offset, uint32 length, uint32 source_mode)
{
    return load_resource_slice_path(path, destination, offset, length, source_mode, 0, 0);
}

CdlFILE room_files[ROOM_FILE_COUNT];

uint32 index_room_files(void)
{
    uint32 index;
    uint32 resource;
    uint32 digit;
    uint8 digits[4];
    char pattern[256];
    uint8 filename[256];
    char *number;
    sint32 value;
    FUNCTION_MARKER(0x80017598, "SLUS_004.64");
    index = 0;
    for (;;)
    {
        resource = room_ids[index];
        if (resource == 0xFFFFFFFF)
            return 0xFFFFFFFF;
        value = resource;
        strcpy(pattern, room_patterns[value / 20]);
        number = strchr(pattern, '?');
        digits[0] = (uint8)(value / 1000);
        digits[1] = (uint8)(value % 1000 / 100);
        digits[2] = (uint8)(value % 100 / 10);
        digits[3] = (uint8)(value % 100 % 10);
        for (digit = 0; digit < 4; ++digit)
        {
            number[digit] = (char)(digits[digit] + 48);
        }
        format_resource_name(filename, pattern, RES_INDEXED);
        lookup_res_file((const char *)filename, &room_files[resource]);
        ++index;
    }
}

void resource_load_error(const char *message)
{
    print_to_both_buffers(message, -144, -104, 320, 200);
}

static FILE *open_resource(const char *path)
{
    char native_path[512];
    size_t length;
    if (strncmp(path, "i:\\pax\\ob\\", 10) == 0 || strncmp(path, "I:\\PAX\\OB\\", 10) == 0)
        path += 10;
    while (*path == '/' || *path == '\\')
    {
        ++path;
    }
    memcpy(native_path, "DATA/", 5);
    length = 5;
    while (*path && *path != ';')
    {
        if (length + 1 >= sizeof(native_path))
            return NULL;
        native_path[length++] = *path == '\\' ? '/' : *path;
        ++path;
    }
    native_path[length] = 0;
    return xport_fopen(native_path, "rb");
}

void clear_res_callback(void)
{
    FUNCTION_MARKER(0x80016290, "SLUS_004.64");
    set_res_callback(0);
}
