#include "functions.h"

static void tick_xa_loop(void);
static void tick_xa_once(void);
static uint32 stop_xa_stream(void);

typedef struct XA_PLAYBACK
{
    uint32 mode;
    uint32 track;
    uint32 last_music;
    uint32 restarting;
    uint32 loop;
    uint32 passed_midpoint;
    uint32 left;
    uint32 right;
    uint32 start_sector;
    uint32 end_sector;
    uint32 sector;
} XA_PLAYBACK;

static XA_PLAYBACK xa;

static const char *const music_files[] = {
    "\\VOICEXA\\BGM90.STR;1",
    "\\VOICEXA\\BGM65.STR;1",
    NULL,
};

static CdlFILE music_streams[2];
static const uint32 music_durations[2][8] = {
    {
     13000, 12100,
     12200, 11500,
     11400, 11300,
     10800, 10300,
     },
    {
     9300,     9200,
     9000,  8500,
     8100,  8100,
     8500,  0,
     },
};

static const char *const voice_files[] = {
    "\\VOICEXA\\VXA0501.STR;1",
    "\\VOICEXA\\VXA0502.STR;1",
    "\\VOICEXA\\VXA0503.STR;1",
    "\\VOICEXA\\VXA0504.STR;1",
    "\\VOICEXA\\VXA1501.STR;1",
    "\\VOICEXA\\VXA1502.STR;1",
    "\\VOICEXA\\RXA3001.STR;1",
    "\\VOICEXA\\RXA9001.STR;1",
    "\\VOICEXA\\VXA0505.STR;1",
    "\\VOICEXA\\VXA0506.STR;1",
    "\\VOICEXA\\VXA0507.STR;1",
    "\\VOICEXA\\VXA1503.STR;1",
    NULL,
};

static CdlFILE voice_streams[12];
static const uint32 voice_durations[12][32] = {
    {400,   450,  600,  100,   200,   300,  120,  380,  320,  140,   280,   380,   630,   660,  700,  200,  500,  80,   820,  320,  120,  410,  280,  420,  100,  300,  120,  670, 170, 220,  180,  640 },
    {180,   200,  280,  380,   210,   400,  600,  220,  500,  300,   300,   100,   300,   0,    0,    0,    0,    660,  0,    500,  370,  180,  180,  660,  170,  0,    160,  420, 230, 190,  610,  110 },
    {100,   110,  0,    0,     347,   160,  0,    430,  100,  347,   260,   260,   710,   590,  190,  540,  110,  130,  160,  460,  340,  550,  690,  500,  330,  600,  500,  500, 540, 540,  310,  760 },
    {190,   120,  510,  720,   600,   290,  350,  320,  694,  720,   300,   160,   160,   70,   550,  550,  150,  570,  250,  410,  80,   0,    700,  580,  570,  560,  550,  550, 460, 410,  400,  400 },
    {1800,  1600, 750,  1800,  950,   978,  2083, 1410, 0,    0,     400,   880,   1000,  400,  1000, 980,  2180, 800,  900,  1450, 1400, 1300, 1400, 1000, 1200, 1320, 2000, 950, 900, 1380, 1050, 1460},
    {1100,  800,  1360, 0,     0,     1000, 1000, 0,    0,    0,     0,     0,     0,     0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,   0,   0,    0,    0   },
    {1700,  3700, 3693, 4400,  660,   2400, 4250, 2500, 1450, 3300,  3500,  1480,  800,   1750, 2400, 2300, 2750, 2700, 3250, 2350, 1150, 2700, 1150, 0,    0,    0,    0,    0,   0,   0,    0,    0   },
    {11900, 9100, 6700, 10500, 10500, 0,    9000, 9150, 9500, 10250, 12800, 10700, 13000, 5500, 1980, 8250, 7100, 6500, 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,   0,   0,    0,    0   },
    {360,   360,  280,  700,   210,   200,  490,  180,  180,  180,   170,   170,   170,   160,  160,  160,  140,  100,  80,   700,  530,  400,  320,  250,  280,  180,  180,  120, 310, 290,  0,    0   },
    {157,   379,  420,  400,   310,   400,  350,  320,  290,  300,   300,   270,   250,   210,  210,  210,  441,  200,  190,  220,  200,  210,  220,  200,  170,  130,  160,  130, 540, 540,  300,  300 },
    {220,   150,  150,  140,   140,   130,  120,  110,  100,  0,     700,   450,   320,   300,  310,  160,  160,  160,  160,  180,  160,  160,  160,  180,  340,  0,    0,    0,   0,   0,    0,    0   },
    {0,     0,    0,    0,     0,     0,    0,    0,    0,    0,     0,     0,     0,     0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,   0,   0,    0,    0   },
};

void index_xa_files(void)
{
    uint32 index;
    const char *path;
    FUNCTION_MARKER(0x800177A8, "SLUS_004.64");
    for (index = 0;; ++index)
    {
        path = voice_files[index];
        if (!path)
            break;
        lookup_res_file(path, &voice_streams[index]);
    }
    for (index = 0;; ++index)
    {
        path = music_files[index];
        if (!path)
            break;
        lookup_res_file(path, &music_streams[index]);
    }
}

static sint32 unpack_cd_sector(const uint8 *position)
{
    CdlLOC location;
    FUNCTION_MARKER(0x80069B68, "SLUS_004.64");
    location.minute = position[0];
    location.second = position[1];
    location.sector = position[2];
    return CdPosToInt(&location);
}

static void enable_xa_volume(uint32 left, uint32 right)
{
    FUNCTION_MARKER(0x800393F0, "SLUS_004.64");
    SsSetSerialAttr(0, 0, 1);
    SsSetSerialVol(0, (sint16)left, (sint16)right);
}

uint32 stop_xa_track(void)
{
    uint32 result;
    FUNCTION_MARKER(0x80017A74, "SLUS_004.64");
    result = xa.track;
    if (result)
    {
        result = stop_xa_stream();
        xa.track = 0;
    }
    return result;
}

uint32 xa_track(void)
{
    return xa.track;
}

void restore_xa_track(uint32 track)
{
    xa.track = 0;
    if ((sint32)track <= 0)
        return;
    if (track <= 100)
        play_xa_music((sint32)track, 0);
    else
        play_voice((sint32)(track - 100), 0);
}

uint32 xa_mode(void)
{
    FUNCTION_MARKER(0x800385E8, "SLUS_004.64");
    return xa.mode;
}

uint32 xa_elapsed_sectors(void)
{
    uint32 elapsed;
    FUNCTION_MARKER(0x80012BBC, "SLUS_004.64");
    elapsed = xa.sector - xa.start_sector;
    return (sint32)elapsed < 0 ? 0 : elapsed;
}

static void tick_xa_stream(void)
{
    FUNCTION_MARKER(0x800389FC, "SLUS_004.64");
    if (xa.loop == 0)
        tick_xa_once();
    else
        tick_xa_loop();
}

void pause_xa_stream(void)
{
    uint8 result[8];
    sint32 position;
    FUNCTION_MARKER(0x800388B4, "SLUS_004.64");
    xa.mode = 3;
    SsSetSerialAttr(0, 0, 0);
    SsSetSerialVol(0, 0, 0);
    while (CdControlB(9, 0, 0) == 0)
    {
    }
    while (CdControlB(0x11, 0, result) == 0)
    {
    }
    position = unpack_cd_sector(result + 5);
    xa.sector = position;
}

void resume_xa_stream(void)
{
    CdlLOC position;
    uint8 result[8];
    FUNCTION_MARKER(0x80038938, "SLUS_004.64");
    if (xa.mode != 3)
        return;
    xa.mode = 1;
    enable_xa_volume(xa.left, xa.right);
    xa.restarting = 1;
    if (xa.passed_midpoint != 0)
        xa.passed_midpoint = 0;
    CdIntToPos((sint32)xa.sector, &position);
    while (CdControlB(2, (uint8 *)&position, result) == 0)
    {
    }
    while (CdControl(0x1B, (uint8 *)&position, result) == 0)
    {
    }
}

static uint32 restart_xa_stream(uint32 command)
{
    CdlLOC position;
    FUNCTION_MARKER(0x80038D6C, "SLUS_004.64");
    xa.restarting = 1;
    CdIntToPos((sint32)xa.start_sector, &position);
    CdControlF((uint8)command, (uint8 *)&position);
    xa.sector = xa.start_sector;
    return 1;
}

static void tick_xa_loop(void)
{
    uint8 result[8];
    sint32 status, current;
    FUNCTION_MARKER(0x80038A38, "SLUS_004.64");
    status = CdSync(1, result);
    if (status == 2)
    {
        CdControlF(0x11, result);
        current = unpack_cd_sector(result + 5);
        xa.sector = current;
        if (((sint32)xa.end_sector) < current)
            goto outside;
        if (current < (sint32)xa.start_sector)
            goto outside;
        if (xa.restarting != 0 && current != (sint32)xa.start_sector)
            xa.restarting = 0;
        return;
    outside:
        if (xa.restarting == 0)
        {
            restart_xa_stream(0x1B);
            xa.restarting = 1;
        }
    }
    else if (status == 5)
        restart_xa_stream(0x1B);
}

static void tick_xa_once(void)
{
    uint8 result[8];
    sint32 status, current;
    uint32 difference;
    FUNCTION_MARKER(0x80038B2C, "SLUS_004.64");
    status = CdSync(1, result);
    if (status == 2)
    {
        CdControlF(0x11, result);
        current = unpack_cd_sector(result + 5);
        xa.sector = current;
        if ((sint32)xa.end_sector < current)
            goto outside;
        if (current < (sint32)xa.start_sector)
            goto outside;
        difference = xa.end_sector - xa.start_sector;
        if ((sint32)(xa.start_sector + ((sint32)(difference + (difference >> 31)) >> 1)) < current)
            xa.passed_midpoint = 1;
        return;
    outside:
        if (xa.passed_midpoint != 0)
            stop_xa_stream();
    }
    else if (status == 5)
        restart_xa_stream(0x1B);
}

static void fade_xa_stream(void)
{
    uint8 result[8];
    uint16 volume[2];
    sint32 status, current;
    FUNCTION_MARKER(0x80038C14, "SLUS_004.64");
    status = CdSync(1, result);
    if (status == 2)
    {
        CdControlF(0x11, result);
        current = unpack_cd_sector(result + 5);
        xa.sector = current;
        if (((sint32)xa.end_sector) < current)
            goto outside;
        if (current < (sint32)xa.start_sector)
            goto outside;
        if (xa.restarting != 0 && current != (sint32)xa.start_sector)
            xa.restarting = 0;
        goto fade;
    outside:
        if (xa.restarting == 0)
        {
            restart_xa_stream(0x1B);
            xa.restarting = 1;
        }
    }
    else if (status == 5)
        stop_xa_stream();
fade:
    SsGetSerialVol(0, volume);
    volume[0] = (uint16)(volume[0] - 1);
    volume[1] = (uint16)(volume[1] - 1);
    SsSetSerialVol(0, (sint16)volume[0], (sint16)volume[1]);
    if (volume[0] == 0 && volume[1] == 0)
        stop_xa_stream();
}

static uint32 stop_xa_stream(void)
{
    FUNCTION_MARKER(0x80038854, "SLUS_004.64");
    xa.mode = 0;
    SsSetSerialAttr(0, 0, 0);
    SsSetSerialVol(0, 0, 0);
    while (CdControlB(9, 0, 0) == 0)
    {
    }
    CdFlush();
    /* Preserve the original SDK return carrier */
    return 0x1325;
}

static uint32 start_xa_stream(const CdlFILE *file, uint32 enabled, uint32 channel, uint32 duration, uint32 loop, uint32 left, uint32 right, void (*callback)(void))
{
    CdlLOC location;
    uint8 packed[3], result[8], mode[8], filter[2];
    uint32 start;
    sint32 pending, status;
    FUNCTION_MARKER(0x800385F8, "SLUS_004.64");
    xa.left = left;
    xa.right = right;
    pending = 0;
    SsSetSerialAttr(0, 0, 0);
    SsSetSerialVol(0, 0, 0);
    packed[0] = file->pos.minute;
    packed[1] = file->pos.second;
    packed[2] = file->pos.sector;
    start = unpack_cd_sector(packed);
    xa.start_sector = start;
    CdIntToPos((sint32)start, &location);
    while (CdControl(0x15, (uint8 *)&location, result) == 0)
    {
        if (callback != 0)
            callback();
    }
    while (pending == 0)
    {
        if (callback != 0)
            callback();
        status = CdSync(1, 0);
        if (status == 5)
            pending = -1;
        else if (status == 2)
            pending = 1;
    }
    mode[0] = 0xC8;
    while (CdControl(0xE, mode, result) == 0)
    {
        if (callback != 0)
            callback();
    }
    filter[0] = (uint8)enabled;
    filter[1] = (uint8)channel;
    while (CdControl(0xD, filter, result) == 0)
    {
        if (callback != 0)
            callback();
    }
    left = xa.left;
    right = xa.right;
    xa.mode = 1;
    xa.loop = loop;
    xa.passed_midpoint = 0;
    enable_xa_volume(left, right);
    start = xa.start_sector;
    xa.restarting = 0;
    xa.end_sector = duration + start;
    xa.sector = start;
    CdIntToPos((sint32)start, &location);
    while (CdControl(0x1B, (uint8 *)&location, result) == 0)
    {
        if (callback != 0)
            callback();
    }
    start = xa.start_sector;
    xa.sector = start;
    return start;
}

void tick_audio_vsync(void)
{
    FUNCTION_MARKER(0x800214B4, "SLUS_004.64");
    if ((sint32)xa.mode == 1)
        tick_xa_stream();
    else if ((sint32)xa.mode == 2)
        fade_xa_stream();
    SsSeqCalledTbyT();
}

void play_xa_music(sint32 value, uint32 mode)
{
    sint32 number;
    sint32 group;
    sint32 channel;
    uint32 duration;
    void (*callback)(void);
    FUNCTION_MARKER(0x800178B0, "SLUS_004.64");
    if (!media_enabled || game.restoring_save)
        return;
    if (value < 0 || value > 16)
        return;
    if (!value)
    {
        stop_xa_stream();
        xa.track = 0;
        return;
    }
    if (xa.track == (uint32)value)
        return;
    number = (uint32)value - 1;
    if (xa.track)
        stop_xa_stream();
    xa.track = value;
    xa.last_music = value;
    group = number / 8;
    channel = number % 8;
    callback = 0;
    if (!mode)
    {
        update_actor_animations();
        refresh_actor_matrices();
        if (!game.suppress_music_frame)
            callback = update_scene_frame;
    }
    duration = music_durations[group][channel];
    start_xa_stream(&music_streams[group], 1, (uint32)channel, duration, 1, 80, 80, callback);
}

void play_voice(sint32 value, uint32 mode)
{
    sint32 number;
    sint32 group;
    sint32 channel;
    uint32 duration;
    void (*callback)(void);
    FUNCTION_MARKER(0x80017AA0, "SLUS_004.64");
    if (!media_enabled || game.restoring_save)
        return;
    if (value < 0 || value > 384)
        return;
    if (!value)
    {
        stop_xa_stream();
        xa.track = 0;
        return;
    }
    number = (uint32)value - 1;
    if (xa.track)
        stop_xa_stream();
    xa.track = (uint32)value + 100;
    group = number / 32;
    channel = number % 32;
    if (!voice_durations[group][channel])
        return;
    if (game.debug_mode && poll_pad() & 0x100)
    {
        start_xa_stream(&voice_streams[group], 1, (uint32)channel, 20000, 0, 96, 96, 0);
        while (poll_pad())
        {
        }
        stop_xa_stream();
        return;
    }
    duration = voice_durations[group][channel];
    callback = mode ? 0 : update_scene_frame;
    start_xa_stream(&voice_streams[group], 1, (uint32)channel, duration, 0, 96, 96, callback);
}

void preview_voice(sint32 resource)
{
#ifndef NDEBUG
    uint32 end_sector, start_sector;
#endif
    FUNCTION_MARKER(0x80023828, "SLUS_004.64");
    play_voice(resource, 1);
    while (xa_mode() != 0)
    {
        if ((poll_pad() & 0x20) != 0)
        {
            stop_xa_stream();
            break;
        }
    }
    play_sound(1);
#ifndef NDEBUG
    end_sector = xa.sector;
    start_sector = xa.start_sector;
    printf("xa=%dsect.\n", (sint32)(end_sector - start_sector));
#endif
}
