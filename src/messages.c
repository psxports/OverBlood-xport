#include "functions.h"

static uint8 room_messages[2939];
static uint32 message_size;
static char message_line[260];
static uint8 expanded[6880];
static uint32 packed[1600];
static GsSPRITE dialogue[2];
MESSAGE_QUEUE messages;
GsSPRITE item_lines[4], item_options[4];
uint32 line_visible[4], line_target[4];

void load_room_messages(const uint8 *data, uint32 size)
{
    if (size > sizeof(room_messages))
        abort();
    memcpy(room_messages, data, size);
    message_size = size;
}

void print_message_range(void)
{
    char range[48];
    snprintf(range, sizeof(range), "%p-%p", (void *)room_messages, (void *)(room_messages + message_size));
    FntPrint("MES-ADDR = %s\n", range);
}

static TEXT_LAYOUT layout;
static const char system_lines[29][40] = {
    "[Hand to hand combat]",                   // 1000
    "[Fight with the hand gun]",               // 1001
    "[Fight with the torch]",                  // 1002
    "[Fight with the iron rod]",               // 1003
    "",                                        // 1004
    "",                                        // 1005
    "[You must equip weapon first]",           // 1006
    "[Unable to use item]",                    // 1007
    "[Reloaded gun]",                          // 1008
    "[The clip is empty]",                     // 1009
    "[Return to Title Screen]",                // 1010
    "[Continue Game]",                         // 1011
    "This item has no effect here.",           // 1012
    "This item has no effect here.",           // 1013
    "Pipo has no effect here.",                // 1014
    "",                                        // 1015
    "I have no serious injuries to heal.",     // 1016
    "[Used: Emergency Spray]",                 // 1017
    "I'm not carrying anything.",              // 1018
    "I don't need to use this item right now", // 1019
    "I don't need to use this item right now", // 1020
    "I have no serious injuries to heal.",     // 1021
    "[Not possible to switch characters]",     // 1022
    "[Not possible to switch characters]",     // 1023
    "[Not possible to switch characters]",     // 1024
    "[Not possible to switch camera]",         // 1025
    "[Not possible to switch characters]",     // 1026
    "[Not possible to switch characters]",     // 1027
    "[Not possible to switch characters]",     // 1028
};

static const char descriptions[34][4][40] = {
    {"[JACKET]",              "A down jacket.",                   "Provides warmth.",                       ""                                    },
    {"[JACKET]",              "A down jacket.",                   "Provides warmth.",                       ""                                    },
    {"[MEMORY CHIP]",         "A technologically advanced",       "micro-chip.",                            ""                                    },
    {"[SILVER CARD KEY]",     "This card acts as a key",          "to some kind of lock.",                  ""                                    },
    {"[MEMO]",                "\"91861\",",                       "\"16819\",",                             "\"61891\","                          },
    {"[LASER KNIFE]",         "A blade made of energy.",          "Capable of cutting through",             "most metals."                        },
    {"[ANTI-GRAVITY DEVICE]", "Small device used to",             "neutralize the effects of gravity.",     "Not at full power."                  },
    {"[SAMPLE CASE]",         "Contains a volatile fluid",        "that will explode if shaken",            "or heated."                          },
    {"[OIL CONTAINER]",       "This container holds oil",         "that is used to lubricate",              "machinery."                          },
    {"[BROKEN THERMOSTAT]",   "This device is used to cool",      "or heat samples.  It is broken",         "and will now only heat samples."     },
    {"[CHEMICALS BOTTLE]",    "NAKANIEKITAIGAHAITTEIRU",          "RABERUNIGEKIYAKUNOMOJI",                 ""                                    },
    {"[CAPSULE]",             "Labeled ARNA Virus.",              "This is machine sealed and",             "cannot be opened."                   },
    {"[HAND GUN]",            "9mm Hand Gun.",                    "Remaining Bullets -",                    "(%s)"                                },
    {"[SILVER KEY]",          "This is a key to a high",          "security style lock.",                   ""                                    },
    {"[VOICE RECORDER]",      "This is used to Load",             "or Save games.",                         ""                                    },
    {"[IRON RODS]",           "Strong iron rods.",                "There are two of them.",                 ""                                    },
    {"[STUN GUN]",            "This is a High Voltage device",    "that stuns it's victim for ",            "a period of time."                   },
    {"[METAL GRATE]",         "This is a thin grate that is",     "strong enough to hold the",              "weight of an adult human."           },
    {"[BURNER]",              "This is a small blow torch.",      "It can cut through some types",          "of metal."                           },
    {"[CLIP]",                "This is ammunition for the",       "hand gun.  Clips hold 10 bullets each.", "(%s)"                                },
    {"[RED CARD KEY]",        "This card acts as a key",          "to some kind of lock.",                  ""                                    },
    {"[COMPACT DATA DISC]",   "This is a form of media",          "that is used to store various data.",    "It can be used at certain terminals."},
    {"[GOLD CARD KEY]",       "This card acts as a key",          "to some kind of lock.",                  ""                                    },
    {"[EMERGENCY SPRAY]",     "This is a fast acting first aid",  "device.  Simply apply to wound.",        "(%s)"                                },
    {"[ALLEN WRENCH]",        "This is a stainless steel wrench", "used to tighten or loosen bolts.",       ""                                    },
    {"[CORD]",                "OOGATANOCOAD.ATUDENOGOMUDE",       "OOWARETEIRU",                            ""                                    },
    {"[BARE CORD]",           "GOMUGATOTETENAKUNATTEIRU",         "",                                       ""                                    },
    {"[DEAD BATTERY]",        "This battery is out of power.",    "",                                       ""                                    },
    {"[CHARGED BATTERY]",     "This battery has some power",      "left in it.",                            ""                                    },
    {"[IDENTIFICATION CARD]", "This is an ID card for base",      "personnel.  It's labeled",               "Raz Karcy!"                          },
    {"[ICE BOX]",             "ZETTAIREIDOMADEHIYASERU",          "TYOUTEIONKEITAIREIZOUKU",                ""                                    },
    {"[SMALL BOMBE]",         "TIISAKUTEOMOIBONBE",               "HARETUSITENAKAWAKARA",                   ""                                    },
    {"[SAMPLE CASE]",         "Contains a volatile fluid",        "that will explode if shaken",            "or heated."                          },
    {"[PORTABLE FOOD]",       "HIJOUYOUNOKEITAISYOKU",            "(%s)",                                   ""                                    },
};

static const uint8 glyph_width[192] = {
    43, 0, 0, 0, 51, 0, 0, 0, 52, 0, 0, 0, 0, 0, 0, 0,

    0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0,

    4,  3, 5, 6, 6,  8, 8, 3, 4,  4, 6, 6, 3, 6, 3, 7,

    6,  4, 6, 6, 6,  6, 6, 6, 6,  6, 3, 3, 6, 6, 6, 6,

    8,  8, 8, 8, 8,  8, 7, 8, 8,  3, 6, 8, 8, 8, 8, 8,

    8,  8, 8, 8, 6,  8, 8, 8, 8,  8, 7, 4, 8, 4, 6, 6,

    3,  6, 6, 6, 6,  6, 4, 6, 6,  3, 3, 5, 3, 8, 6, 6,

    6,  6, 5, 6, 5,  6, 6, 8, 6,  6, 6, 4, 5, 4, 7, 4,

    8,  8, 8, 8, 8,  8, 8, 8, 7,  7, 7, 7, 3, 3, 3, 3,

    8,  8, 8, 8, 8,  8, 8, 8, 8,  8, 8, 8, 8, 8, 7, 7,

    6,  6, 6, 6, 6,  6, 8, 5, 6,  6, 6, 6, 3, 3, 3, 3,

    7,  6, 6, 6, 6,  6, 6, 6, 6,  6, 6, 6, 6, 6, 6, 6,
};

static const uint8 *skip_message_spaces(const uint8 *text, const uint8 *end)
{
    FUNCTION_MARKER(0x800356C0, "SLUS_004.64");
    while (text < end && (*text == ' ' || *text == '\t'))
    {
        ++text;
    }
    return text;
}

const uint8 *copy_message_line(char *destination, uint32 capacity, const uint8 *source, const uint8 *end, uint32 *remaining)
{
    const uint8 *cursor;
    FUNCTION_MARKER(0x800356EC, "SLUS_004.64");
    cursor = skip_message_spaces(source, end);
    while (cursor < end)
    {
        if (end - cursor >= 2 && cursor[0] == 13 && cursor[1] == 10)
        {
            cursor += 2;
            break;
        }
        if (capacity < 2)
            abort();
        *destination++ = (char)*cursor++;
        --capacity;
        if ((sint32)*remaining <= 0)
            break;
        --*remaining;
    }
    if (!capacity)
        abort();
    *destination = 0;
    return cursor;
}

static uint32 find_room_message(sint32 number)
{
    uint8 key[4];
    const uint8 *cursor = room_messages;
    const uint8 *end = cursor + message_size;
    uint32 count = 0;
    FUNCTION_MARKER(0x800354B0, "SLUS_004.64");
    key[0] = (uint8)(number / 100 + 48);
    key[1] = (uint8)(number % 100 / 10 + 48);
    key[2] = (uint8)(number % 10 + 48);
    key[3] = ':';
    while (end - cursor >= 4 && memcmp(cursor, key, 4))
    {
        ++cursor;
    }
    if (end - cursor < 4)
    {
        message_line[0] = 0;
        return 0;
    }
    cursor = skip_message_spaces(cursor + 4, end);
    while (cursor < end && count < 129)
    {
        if (end - cursor >= 2 && cursor[0] == 13 && cursor[1] == 10)
            break;
        message_line[count * 2] = (char)*cursor++;
        message_line[count * 2 + 1] = cursor < end ? (char)*cursor++ : 0;
        ++count;
    }
    message_line[2 * count] = message_line[2 * count + 1] = 0;
    return count;
}

static void select_message(uint32 text, uint32 stride)
{
    const char *line;
    uint32 offset;
    if ((sint32)text < 1000)
    {
        find_room_message((sint32)text);
        return;
    }
    if (text - 1000 >= sizeof(system_lines) / stride)
        abort();
    offset = (text - 1000) * stride;
    line = (const char *)&system_lines + offset;
    strcpy(message_line, line);
}

static void format_item_count(char *destination, sint32 number)
{
    sint32 hundreds, tens, units;
    FUNCTION_MARKER(0x8002DF08, "SLUS_004.64");
    hundreds = number / 100;
    tens = number % 100 / 10;
    units = number % 10;
    if (hundreds)
    {
        *destination++ = (char)('0' + hundreds);
        *destination++ = 0;
    }
    if (tens || hundreds)
    {
        *destination++ = (char)('0' + tens);
        *destination++ = 0;
    }
    *destination++ = (char)('0' + units);
    *destination = 0;
    destination[1] = 0;
}

static uint32 unpack_font_glyph(uint8 *destination, const uint32 *source)
{
    uint32 index;
    uint32 row;
    uint32 value;
    FUNCTION_MARKER(0x8002DBE4, "SLUS_004.64");
    for (index = 0; index < 17; ++index)
    {
        *destination = 0;
        ++destination;
    }
    for (row = 0; row < 16; ++row)
    {
        for (index = 0; index < 8; ++index)
        {
            value = *source;
            *destination = (uint8)(value >> (4 * index) & 7);
            ++destination;
        }
        for (index = 0; index < 9; ++index)
        {
            *destination = 0;
            ++destination;
        }
        ++source;
    }
    return 0;
}

static uint32 outline_glyph(uint8 *pixels)
{
    uint32 row;
    uint32 column;
    uint32 previous;
    uint32 current;
    uint32 offset;
    FUNCTION_MARKER(0x8002DA34, "SLUS_004.64");
    for (row = 0; row < 17; ++row)
    {
        previous = 0;
        for (column = 0; column < 17; ++column)
        {
            offset = row * 17 + column;
            current = pixels[offset];
            if (current == 0 && (previous != 0 || (uint32)(column == 16 ? 0 : pixels[offset + 1]) != 0))
                pixels[offset] = 2;
            previous = current;
        }
    }
    for (column = 0; column < 17; ++column)
    {
        previous = 0;
        for (row = 0; row < 17; ++row)
        {
            offset = column + row * 17;
            current = pixels[offset];
            if (current == 0 && (previous != 0 || (uint32)(row == 16 ? 0 : pixels[offset + 17]) != 0))
                pixels[offset] = 2;
            previous = current;
        }
    }
    return 0;
}

static uint32 unpack_kanji(uint8 *pixels, const uint8 *glyph)
{
    uint32 index;
    uint32 row;
    sint32 bit;
    uint32 value;
    FUNCTION_MARKER(0x8002DB28, "SLUS_004.64");
    for (index = 0; index < 17; ++index)
    {
        *pixels++ = 0;
    }
    for (row = 0; row < 15; ++row)
    {
        *pixels++ = 0;
        for (bit = 7; bit >= 0; --bit)
        {
            value = glyph[0] | (uint32)glyph[1] << 8;
            *pixels++ = (uint8)(value >> bit & 1);
        }
        for (bit = 15; bit >= 8; --bit)
        {
            value = glyph[0] | (uint32)glyph[1] << 8;
            *pixels++ = (uint8)(value >> bit & 1);
        }
        glyph += 2;
    }
    for (index = 0; index < 17; ++index)
    {
        *pixels++ = 0;
    }
    return 0;
}

static uint32 pack_text_pixels(sint32 width)
{
    uint32 row;
    uint32 column;
    uint32 digit;
    uint32 output = 0, input = 0;
    uint32 bits;
    uint32 value;
    FUNCTION_MARKER(0x8002DC84, "SLUS_004.64");
    if (width < 0 || width > 43)
        abort();
    for (row = 0; row < 20; ++row)
    {
        for (column = 0; (sint32)column < width; ++column)
        {
            bits = 0;
            for (digit = 0; digit < 8; ++digit)
            {
                value = expanded[input++];
                bits |= (value & 15) << (4 * digit);
            }
            packed[output++] = bits;
        }
    }
    return 0;
}

sint32 clear_text_area(const TEXT_LAYOUT *descriptor)
{
    PSX_RECT rectangle;
    FUNCTION_MARKER(0x8002D9E8, "SLUS_004.64");
    rectangle.x = (sint16)descriptor->x;
    rectangle.y = (sint16)descriptor->y;
    rectangle.w = 80;
    rectangle.h = 240;
    return ClearImage(&rectangle, 0, 0, 0);
}

static void render_message(char *line)
{
    PSX_RECT rectangle;
    uint32 palette[2];
    uint32 glyph[16];
    uint8 pixels[304];
    uint32 stride;
    uint32 cursor;
    uint32 position;
    uint32 character;
    uint32 width;
    uint32 row;
    uint32 column;
    uint32 offset;
    uint32 value;
    uint8 *text = (uint8 *)line;
    sint32 cell;
    FUNCTION_MARKER(0x8002D700, "SLUS_004.64");
    palette[0] = (uint16)layout.background;
    value = (uint16)layout.foreground;
    palette[1] = 0x3DEF;
    palette[0] |= value << 16;
    rectangle.x = (sint16)(uint16)layout.clut_x;
    rectangle.y = (sint16)(uint16)layout.clut_y;
    rectangle.w = 4;
    rectangle.h = 1;
    LoadImagePSX(&rectangle, palette);
    stride = (1024 - layout.x) * 4;
    layout.width = (sint32)stride / 4;
    layout.height = 20;
    memset(expanded, 0, sizeof(expanded));
    memset(packed, 0, sizeof(packed));
    cursor = 0;
    layout.consumed = 0;
    position = 0;
    while (text[cursor])
    {
        if (text[cursor] >= 128)
            text[cursor] = (uint8)(text[cursor] + 0xC0);
        character = text[cursor];
        if (character == 13 && text[cursor + 1] == 10 || character == '|')
            break;
        width = glyph_width[character];
        if (width > 17 || position + 16 * stride + width > sizeof(expanded))
            abort();
        if (character != 32)
        {
            cell = (sint32)character - 32;
            rectangle.x = (sint16)((cell - cell / 16 * 16) * 2 + 880);
            rectangle.y = (sint16)(((sint32)character - 32) / 16 * 16 + 352);
            rectangle.w = 2;
            rectangle.h = 16;
            StoreImage(&rectangle, glyph);
            DrawSync(0);
            unpack_font_glyph(pixels, glyph);
            offset = 0;
            for (row = 0; row < 17; ++row)
            {
                for (column = 0; column < width; ++column)
                {
                    expanded[position + column + offset] = pixels[row * 17 + column];
                }
                offset += stride;
            }
        }
        ++cursor;
        ++layout.consumed;
        position += 1 + width;
    }
    pack_text_pixels(40);
    rectangle.x = (sint16)(uint16)layout.x;
    rectangle.y = (sint16)(uint16)layout.y;
    rectangle.w = (sint16)((sint32)stride / 4);
    rectangle.h = 20;
    LoadImagePSX(&rectangle, packed);
}

uint32 render_kanji(TEXT_LAYOUT *descriptor, const uint8 *text, uint32 size)
{
    PSX_RECT rectangle;
    const uint8 *glyph;
    uint32 palette[2];
    uint8 pixels[296];
    uint32 capacity;
    uint32 words;
    uint32 cursor;
    uint32 trail_idx;
    uint32 character;
    uint32 position;
    uint32 value;
    uint32 row;
    uint32 column;
    uint32 offset;
    FUNCTION_MARKER(0x8002D430, "SLUS_004.64");
    palette[0] = (uint16)descriptor->background;
    palette[1] = 0x8000;
    palette[0] |= (uint32)((uint16)descriptor->foreground) << 16;
    rectangle.x = (sint16)(uint16)descriptor->clut_x;
    rectangle.y = (sint16)(uint16)descriptor->clut_y;
    rectangle.w = 4;
    rectangle.h = 1;
    LoadImagePSX(&rectangle, palette);
    capacity = (sint32)((1024 - descriptor->x) * 4) / 17;
    value = capacity * 17;
    words = (sint32)value / 8;
    if (value & 7)
        ++words;
    if (!size || !words || words > 43)
        abort();
    descriptor->width = words * 2;
    descriptor->height = 20;
    memset(expanded, 0, sizeof(expanded));
    cursor = 0;
    descriptor->consumed = 0;
    character = text[cursor];
    position = 0;
    trail_idx = cursor + 1;
    while (cursor + 1 < size && character != 0)
    {
        character = text[cursor];
        if (character == 13 && text[trail_idx] == 10)
            break;
        value = character == 0x81 ? text[trail_idx] : 0;
        if (character == 0x81 && value == 0x62)
            break;
        if (character != 0x81 || value != 0x40)
        {
            glyph = Krom2RawAdd2((uint32)text[cursor] << 8 | text[trail_idx]);
            unpack_kanji(pixels, glyph);
            if (descriptor->outline != 0)
                outline_glyph(pixels);
            offset = 0;
            for (row = 0; row < 17; ++row)
            {
                for (column = 0; column < 17; ++column)
                {
                    expanded[position + column + offset] = pixels[row * 17 + column];
                }
                offset += words * 8;
            }
        }
        trail_idx += 2;
        value = descriptor->consumed;
        cursor += 2;
        position += 17;
        ++value;
        descriptor->consumed = value;
        if (value == capacity || cursor >= size)
            break;
        character = text[cursor];
    }
    pack_text_pixels((sint32)words);
    rectangle.x = (sint16)(uint16)descriptor->x;
    rectangle.y = (sint16)(uint16)descriptor->y;
    rectangle.w = (sint16)(words * 2);
    rectangle.h = 20;
    LoadImagePSX(&rectangle, packed);
    return words * 2;
}

static uint32 init_item_line(uint32 index)
{
    GsSPRITE *sprite;
    FUNCTION_MARKER(0x8002F7C0, "SLUS_004.64");
    if (index >= 4)
        abort();
    sprite = &item_lines[index];
    sprite->attribute = 64;
    sprite->w = 256;
    sprite->h = 20;
    sprite->x = (sint16)(-296 - index * 100);
    sprite->y = (sint16)(index * 20 - 80);
    sprite->mx = sprite->my = 16;
    sprite->tpage = GetTPage(0, 0, 960, 256);
    sprite->u = 0;
    sprite->v = (uint8)(index * 20 + 385);
    sprite->cx = 896;
    sprite->cy = 496;
    sprite->r = sprite->g = sprite->b = 128;
    sprite->rotate = 0;
    sprite->scalex = sprite->scaley = 4096;
    line_visible[index] = 1;
    return 1;
}

static void draw_first_line(uint32 text)
{
    uint32 length;
    FUNCTION_MARKER(0x800195E4, "SLUS_004.64");
    select_message(text, 40);
    layout.outline = 1;
    layout.foreground = 0x7FFF;
    layout.background = 0;
    layout.x = 943;
    layout.y = 385;
    layout.clut_x = 960;
    layout.clut_y = 496;
    length = (uint32)strlen(message_line);
    layout.length = length >> 1;
    layout.lines = 1;
    render_message(message_line);
}

static void draw_second_line(uint32 text)
{
    uint32 length;
    FUNCTION_MARKER(0x800196C8, "SLUS_004.64");
    messages.empty_second = 0;
    select_message(text, 40);
    if (strlen(message_line) == 0)
    {
        messages.empty_second = 1;
        return;
    }
    layout.outline = 1;
    layout.foreground = 0x7FFF;
    layout.background = 0;
    layout.x = 943;
    layout.y = 405;
    layout.clut_x = 960;
    layout.clut_y = 496;
    length = (uint32)strlen(message_line);
    layout.length = length >> 1;
    layout.lines = 1;
    render_message(message_line);
}

void update_choice_text(uint32 text0, uint32 text1)
{
    uint32 state, index, length, flags;
    FUNCTION_MARKER(0x8002F4A4, "SLUS_004.64");
    state = inventory.text_step;
    if (state > 10)
        return;
    if (state == 0)
    {
        for (index = 4; index != 0; --index)
        {
            line_visible[index - 1] = 0;
        }
        layout.outline = 1;
        layout.foreground = 0xFFFF;
        layout.background = 0;
        layout.x = 960;
        layout.y = 385;
        layout.clut_x = 896;
        layout.clut_y = 496;
        state = inventory.text_step;
        layout.length = ((uint32)0) >> 1;
        layout.lines = 4;
        inventory.text_step = state + 1;
    }
    else if (state == 6 || state == 8)
    {
        select_message((state == 6 ? text0 : text1), 36);
        layout.x = 960;
        layout.y = (state == 6 ? 385 : 405);
        length = (uint32)strlen(message_line);
        layout.length = length >> 1;
        render_message(message_line);
        index = state == 6 ? 0 : 1;
        init_item_line(index);
        item_lines[index].y = state == 6 ? 80 : 100;
        line_target[index] = -70;
        flags = item_lines[index].attribute;
        state = inventory.text_step;
        item_lines[index].attribute = flags & 0xFFFFFFBF;
        inventory.text_step = state + 1;
    }
    else
        inventory.text_step += 1;
}

void update_pickup_text(uint32 item)
{
    char message[128];
    uint32 state, value, flags;
    sint32 index;
    FUNCTION_MARKER(0x8002FE68, "SLUS_004.64");
    state = inventory.text_step;
    switch (state)
    {
        case 0:
            for (index = 3; index >= 0; --index)
            {
                line_visible[index] = 0;
            }
            layout.outline = 1;
            layout.foreground = 0xFFFF;
            layout.background = 0;
            layout.x = 960;
            layout.y = 385;
            layout.clut_x = 896;
            layout.clut_y = 496;
            state = inventory.text_step;
            layout.length = ((uint32)0) >> 1;
            layout.lines = 4;
            inventory.text_step = state + 1;
            break;
        case 1:
        case 3:
        case 5:
        case 7:
        case 9:
        case 10:
            inventory.text_step += 1;
            break;
        case 2:
            value = inventory.selected;
            if (value >= 34)
                abort();
            strcpy(message, descriptions[value][0]);
            value = (uint32)strlen(message);
            value = ((320 - (value << 3)) >> 1) - 160;
            line_target[0] = value;
            layout.x = 960;
            layout.y = 385;
            value = (uint32)strlen(message);
            layout.length = value >> 1;
            render_message(message);
            init_item_line(0);
            state = inventory.text_step;
            item_lines[0].y = -60;
            inventory.text_step = state + 1;
            break;
        case 4:
            layout.x = 960;
            layout.y = 405;
            value = (uint32)strlen("FOUND");
            layout.length = value >> 1;
            strcpy(message, "FOUND");
            render_message(message);
            init_item_line(1);
            state = inventory.text_step;
            item_lines[1].y = -40;
            line_target[1] = 0xFFFFFFEC;
            inventory.text_step = state + 1;
            break;
        case 6:
            layout.x = 960;
            layout.y = 425;
            value = (uint32)strlen("TAKE");
            layout.length = value >> 1;
            strcpy(message, "TAKE");
            render_message(message);
            init_item_line(2);
            item_lines[2].y = 80;
            line_target[2] = 0xFFFFFFBA;
            flags = item_lines[2].attribute;
            state = inventory.text_step;
            item_lines[2].attribute = flags & 0xFFFFFFBF;
            inventory.text_step = state + 1;
            break;
        case 8:
            layout.x = 960;
            layout.y = 445;
            value = (uint32)strlen("LEAVE");
            layout.length = value >> 1;
            strcpy(message, "LEAVE");
            render_message(message);
            init_item_line(3);
            item_lines[3].y = 100;
            line_target[3] = 0xFFFFFFBA;
            flags = item_lines[3].attribute;
            inventory.text_step += 1;
            item_lines[3].attribute = flags & 0xFFFFFFBF;
            break;
        default:
            break;
    }
}

void draw_item_options(void)
{
    char message[128];
    char number[16];
    uint32 value;
    FUNCTION_MARKER(0x8002E030, "SLUS_004.64");
    layout.outline = 1;
    layout.foreground = 0xFFFF;
    layout.background = 0;
    layout.x = 960;
    layout.y = 256;
    layout.clut_x = 896;
    layout.clut_y = 496;
    layout.x = 960;
    format_item_count(number, 45);
    message[0] = 0;
    snprintf(message, sizeof(message), "USE     DONE    (%s)", number);
    value = (uint32)strlen(message);
    layout.length = value >> 1;
    layout.lines = 6;
    layout.y = 485;
    render_message(message);
    init_option_sprite(&item_options[0], 960, 256, 0, 229, 76, 150, 44, 20, layout.clut_x, layout.clut_y);
    init_option_sprite(&item_options[1], 960, 256, 52, 229, 76, 192, 48, 20, layout.clut_x, layout.clut_y);
    slice_sprite(&interface_sprites[5], &item_options[2], 0, 20, 20, 20);
    slice_sprite(&interface_sprites[5], &item_options[3], 0, 40, 20, 20);
    item_options[2].x = 56;
    item_options[2].y = 150;
    item_options[3].x = 56;
    item_options[3].y = 192;
}

void draw_item_description(uint32 item)
{
    uint32 count;
    uint32 value;
    static char amount[7];
    char formatted[48];
    uint32 line;
    uint32 y;
    const char *format;
    sint32 length;
    FUNCTION_MARKER(0x8002FA84, "SLUS_004.64");
    if (item >= 34)
        abort();
    if (inventory.text_step > 10)
        return;
    switch ((inventory.text_step))
    {
        case 0:
            for (count = 0; count < 4; ++count)
            {
                line_visible[3 - count] = 0;
            }
            if (item == 12)
                value = inventory.charges;
            else
                value = inventory.count[item];
            format_item_count(amount, (sint32)value);
            layout.outline = 1;
            layout.foreground = 65535;
            layout.background = 0;
            layout.x = 960;
            layout.y = 385;
            layout.clut_x = 896;
            layout.clut_y = 496;
            value = inventory.text_step;
            layout.length = (uint32)0 >> 1;
            layout.lines = 4;
            inventory.text_step = value + 1;
            return;
        case 2:
            y = 385;
            line = 0;
            break;
        case 4:
            y = 405;
            line = 1;
            break;
        case 6:
            y = 425;
            line = 2;
            break;
        case 8:
            y = 445;
            line = 3;
            break;
        default:
            inventory.text_step += 1;
            return;
    }
    format = descriptions[item][line];
    length = snprintf(formatted, sizeof(formatted), format, amount);
    if (length < 0 || (uint32)length >= sizeof(formatted))
        abort();
    layout.x = 960;
    layout.y = y;
    layout.length = (uint32)length >> 1;
    render_message(formatted);
    init_item_line(line);
    inventory.text_step += 1;
}

static void init_dialogue_sprites(void)
{
    uint32 page;
    FUNCTION_MARKER(0x800197D4, "SLUS_004.64");
    dialogue[0].attribute = 64;
    dialogue[0].w = 68;
    dialogue[0].h = 40;
    dialogue[0].x = -132;
    dialogue[0].y = 80;
    dialogue[0].mx = 16;
    dialogue[0].my = 16;
    page = GetTPage(0, 0, 896, 256);
    dialogue[0].tpage = page;
    dialogue[0].u = 0xBC;
    dialogue[0].v = 0x81;
    dialogue[0].cx = 960;
    dialogue[0].cy = 496;
    dialogue[0].r = 0x80;
    dialogue[0].g = 0x80;
    dialogue[0].b = 0x80;
    dialogue[0].rotate = 0;
    dialogue[0].scalex = 4096;
    dialogue[0].scaley = 4096;
    dialogue[1].attribute = 64;
    dialogue[1].w = 228;
    dialogue[1].h = 40;
    dialogue[1].x = -64;
    dialogue[1].y = 80;
    dialogue[1].mx = 16;
    dialogue[1].my = 16;
    page = GetTPage(0, 0, 960, 256);
    dialogue[1].tpage = page;
    dialogue[1].u = 0;
    dialogue[1].v = 0x81;
    dialogue[1].cx = 960;
    dialogue[1].cy = 496;
    dialogue[1].r = 0x80;
    dialogue[1].g = 0x80;
    dialogue[1].b = 0x80;
    dialogue[1].rotate = 0;
    dialogue[1].scalex = 4096;
    dialogue[1].scaley = 4096;
}

void draw_dialogue(GsNativeOT *ordering_table)
{
    uint32 text;
    FUNCTION_MARKER(0x800194B4, "SLUS_004.64");
    text = messages.text0;
    if ((sint32)text <= 0)
        return;
    if ((sint32)messages.remaining <= 0)
        return;
    if (messages.remaining == messages.duration)
    {
        draw_first_line(text);
    }
    if (messages.remaining == messages.duration - 2)
    {
        text = messages.text1;
        if (text != 0)
            draw_second_line(text);
        init_dialogue_sprites();
    }
    if ((sint32)(messages.duration - 4) >= (sint32)messages.remaining)
    {
        if (messages.text1 == 0 || messages.empty_second != 0)
        {
            dialogue[0].h = 20;
            dialogue[1].h = 20;
            dialogue[0].x = -132;
            dialogue[0].y = 90;
            dialogue[1].x = -64;
            dialogue[1].y = 90;
        }
        GsSortSpriteNative(&dialogue[0], ordering_table, 0);
        GsSortSpriteNative(&dialogue[1], ordering_table, 0);
    }
    messages.remaining -= 1;
}

void skip_dialogue(void)
{
    uint32 mask;
    FUNCTION_MARKER(0x80014C74, "SLUS_004.64");
    if (!messages.active)
        return;
    mask = pad_blocked;
    if (mask)
    {
        if (pad_buttons & mask)
            pad_buttons &= ~mask;
        else
            pad_blocked = 0;
    }
    if (pad_buttons & 0x40)
    {
        mask = pad_blocked;
        messages.remaining = 0;
        scene_events.push = 0;
        scene_events.second_push = 0;
        scene_events.contact = 0;
        pad_blocked = mask | 0x40;
    }
}

uint32 reset_messages(void)
{
    FUNCTION_MARKER(0x8001F87C, "SLUS_004.64");
    messages.read_pos = 0;
    messages.write_pos = 0;
    messages.entries[0].duration = 0xFFFFFFFF;
    messages.active = 0;
    messages.remaining = 0;
    return 0xFFFFFFFF;
}

uint32 start_messages(void)
{
    FUNCTION_MARKER(0x8001F92C, "SLUS_004.64");
    messages.active = 1;
    messages.remaining = 0;
    return 1;
}

sint32 queue_message(uint32 text0, uint32 text1, uint32 action)
{
    uint32 cursor;
    MESSAGE_ENTRY *entry;
    FUNCTION_MARKER(0x8001F8A0, "SLUS_004.64");
    cursor = messages.write_pos;
    entry = &messages.entries[cursor];
    entry->duration = action;
    entry->text0 = text0;
    entry->text1 = text1;
    ++cursor;
    messages.write_pos = cursor;
    if ((sint32)cursor >= 32)
        messages.write_pos = 0;
    cursor = messages.write_pos;
    messages.entries[cursor].duration = 0xFFFFFFFF;
    return -1;
}

sint32 advance_messages(void)
{
    uint32 cursor;
    MESSAGE_ENTRY *entry;
    sint32 result;
    FUNCTION_MARKER(0x8001FAC8, "SLUS_004.64");
    if (messages.active != 0 && (sint32)messages.remaining <= 0)
    {
        cursor = messages.read_pos;
        entry = &messages.entries[cursor];
        if (entry->duration != 0xFFFFFFFF)
        {
            messages.text0 = entry->text0;
            messages.text1 = entry->text1;
            messages.remaining = entry->duration;
            messages.duration = messages.remaining;
            ++cursor;
            messages.read_pos = cursor;
            if ((sint32)cursor >= 32)
                messages.read_pos = 0;
        }
    }
    result = -1;
    if (messages.entries[messages.read_pos].duration == 0xFFFFFFFF)
    {
        result = messages.remaining;
        if (result <= 0)
        {
            messages.active = 0;
            messages.remaining = 0;
        }
    }
    return result;
}

void dismiss_message(void)
{
    FUNCTION_MARKER(0x8001F940, "SLUS_004.64");
    messages.active = 0;
    messages.remaining = 0;
}

uint32 wait_for_script_messages(void)
{
    uint32 result;
    FUNCTION_MARKER(0x8001FA08, "SLUS_004.64");
    for (;;)
    {
        skip_dialogue();
        result = frame_clock.timer_mode;
        if (result == 2)
            return result;
        result = game.exit_code;
        if (result != 0)
            return result;
        result = game.ending;
        if (result != 0)
            return result;
        if ((sint32)messages.remaining <= 0)
        {
            result = messages.entries[messages.read_pos].duration;
            if (result == 0xFFFFFFFF)
                return result;
        }
        draw_script_frame();
        dispatch_contact_event();
        scene_faded = 0;
    }
}

uint32 wait_for_scene_messages(void)
{
    uint32 value;
    FUNCTION_MARKER(0x8001F950, "SLUS_004.64");
    for (;;)
    {
        value = frame_clock.timer_mode;
        if (value == 2)
            return value;
        value = game.exit_code;
        if (value != 0)
            return value;
        value = game.ending;
        if (value != 0)
            return value;
        if ((sint32)messages.remaining <= 0)
        {
            value = messages.entries[messages.read_pos].duration;
            if (value == 0xFFFFFFFF)
                return value;
        }
        update_scene_frame();
        dispatch_scene_events();
        scene_faded = 0;
    }
}
