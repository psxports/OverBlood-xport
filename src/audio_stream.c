#include "functions.h"

typedef struct XA_PLAYBACK
{
    uint32 mode;
    uint32 track;
    const char *path;
    uint32 channel;
    uint32 loop;
    uint32 left;
    uint32 right;
    uint32 start_sector;
    uint32 end_sector;
    uint32 sector;
} XA_PLAYBACK;

static XA_PLAYBACK xa;

static const char *const music_files[] = {
    "DATA/VOICEXA/BGM90.STR",
    "DATA/VOICEXA/BGM65.STR",
    NULL,
};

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
    "DATA/VOICEXA/VXA0501.STR",
    "DATA/VOICEXA/VXA0502.STR",
    "DATA/VOICEXA/VXA0503.STR",
    "DATA/VOICEXA/VXA0504.STR",
    "DATA/VOICEXA/VXA1501.STR",
    "DATA/VOICEXA/VXA1502.STR",
    "DATA/VOICEXA/RXA3001.STR",
    "DATA/VOICEXA/RXA9001.STR",
    "DATA/VOICEXA/VXA0505.STR",
    "DATA/VOICEXA/VXA0506.STR",
    "DATA/VOICEXA/VXA0507.STR",
    "DATA/VOICEXA/VXA1503.STR",
    NULL,
};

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

static void enable_xa_volume(uint32 left, uint32 right)
{
    FUNCTION_MARKER(0x800393F0, "SLUS_004.64");
    SsSetSerialAttr(0, 0, 1);
    SsSetSerialVol(0, (sint16)left, (sint16)right);
}

static uint32 stop_xa_stream(void)
{
    xa.mode = 0;
    SsSetSerialAttr(0, 0, 0);
    SsSetSerialVol(0, 0, 0);
    xport_xa_stream_close();
    return 0x1325;
}

uint32 stop_xa_track(void)
{
    FUNCTION_MARKER(0x80017A74, "SLUS_004.64");
    if (!xa.track)
        return 0;
    xa.track = 0;
    return stop_xa_stream();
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

static void start_xa_stream(const char *path, uint32 channel, uint32 duration, uint32 loop, uint32 volume)
{
    uint32 first;
    xa.mode = 0;
    if (xport_xa_stream_open_file(path, &first, NULL) != 0)
    {
        stop_xa_track();
        return;
    }
    xa.path = path;
    xa.channel = channel;
    xa.left = xa.right = volume;
    xa.start_sector = xa.sector = first;
    xa.end_sector = first + duration;
    xa.loop = loop;
    xport_xa_stream_mode(150, 1, 1);
    xport_xa_stream_filter(1, (uint8)channel);
    enable_xa_volume(volume, volume);
    if (xport_xa_stream_play(1))
        stop_xa_track();
    else
        xa.mode = 1;
}

void pause_xa_stream(void)
{
    FUNCTION_MARKER(0x800388B4, "SLUS_004.64");
    if (xa.mode != 1 || xport_xa_stream_play(0))
        return;
    xa.mode = 3;
    xport_xa_stream_position(NULL, &xa.sector);
    SsSetSerialAttr(0, 0, 0);
    SsSetSerialVol(0, 0, 0);
}

void resume_xa_stream(void)
{
    FUNCTION_MARKER(0x80038938, "SLUS_004.64");
    if (xa.mode != 3)
        return;
    if (xport_xa_stream_play(1))
    {
        stop_xa_track();
        return;
    }
    enable_xa_volume(xa.left, xa.right);
    xa.mode = 1;
}

static void tick_xa_stream(void)
{
    sint32 status = xport_xa_stream_status();
    if (status <= 0 || xport_xa_stream_position(NULL, &xa.sector))
    {
        stop_xa_track();
        return;
    }
    if (status == 2 || xa.sector > xa.end_sector)
    {
        if (xa.loop)
            start_xa_stream(xa.path, xa.channel, xa.end_sector - xa.start_sector, 1, xa.left);
        else
            stop_xa_stream();
    }
}

void tick_audio_vsync(void)
{
    FUNCTION_MARKER(0x800214B4, "SLUS_004.64");
    if (xa.mode == 1)
        tick_xa_stream();
    SsSeqCalledTbyT();
}

void play_xa_music(sint32 value, uint32 mode)
{
    sint32 number;
    sint32 group;
    sint32 channel;
    uint32 duration;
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
    group = number / 8;
    channel = number % 8;
    if (!mode)
    {
        update_actor_animations();
        refresh_actor_matrices();
        if (!game.suppress_music_frame)
            update_scene_frame();
    }
    duration = music_durations[group][channel];
    start_xa_stream(music_files[group], (uint32)channel, duration, 1, 80);
}

void play_voice(sint32 value, uint32 mode)
{
    sint32 number;
    sint32 group;
    sint32 channel;
    uint32 duration;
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
        start_xa_stream(voice_files[group], (uint32)channel, 20000, 0, 96);
        while (poll_pad())
        {
        }
        stop_xa_stream();
        return;
    }
    duration = voice_durations[group][channel];
    if (!mode)
        update_scene_frame();
    start_xa_stream(voice_files[group], (uint32)channel, duration, 0, 96);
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
