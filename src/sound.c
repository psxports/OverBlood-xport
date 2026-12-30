#include "functions.h"

static uint32 play_sequence(uint32 mode, sint32 value, uint32 enabled, uint32 volume);
static void set_sequence_volume(uint32 resource, uint32 volume);
static uint32 stop_sequence(uint32 resource);
static uint32 stop_all_sequences(void);
static uint32 transfer_sound_bank(uint8 *header, uint8 *body);
static void close_sound_bank(sint16 bank);
static sint32 open_sequence(uint32 resource, sint32 bank, uint32 volume);
static uint32 init_sound_slots(uint32 count);
static uint32 close_sequence_handle(sint16 sequence);
static sint32 select_vab_header(uint8 *header, sint16 requested_bank);

uint32 floor_audio = 0xFFFFFFFF;

typedef struct SOUND_SLOT
{
    sint16 sequence;
    uint32 resource;
} SOUND_SLOT;

enum
{
    SOUND_SLOTS = 32,
    SOUND_END = 99
};

static SOUND_SLOT slots[SOUND_SLOTS + 1];
static sint16 sound_bank = -1;
static uint32 vab_header[0x9470 / sizeof(uint32)];
static uint8 sequence_archive[0x2800];
static uint32 sequence_count;
static uint32 spu_heap_records[65][2];

static sint32 open_vab_header(uint8 *header, sint16 requested_bank, uint32 mode, uint32 address)
{
    VabHdr attributes;
    sint16 bank;
    FUNCTION_MARKER(0x8006F470, "SLUS_004.64");
    if (spu_native_transfer_state->completion == 0)
        return -1;
    spu_sequence_vm_transfer_mode(1);
    if ((uint16)mode == 0)
        bank = SsVabOpenHead(header, requested_bank);
    else
    {
        /* Describe the original header span at the native resource boundary */
        memcpy(&attributes, header, sizeof(attributes));
        bank = spu_vab_open_head_sticky(header, 32 + (uint32)(((uint32)attributes.form & 255) == 112 && attributes.ver >= 5 ? 128 : 64) * 16 + (uint32)attributes.ps * 512 + 512, requested_bank, address);
    }
    if (bank == -1)
        spu_sequence_vm_transfer_mode(0);
    return bank;
}

static uint32 release_track_voices(sint16 sequence)
{
    FUNCTION_MARKER(0x80073654, "SLUS_004.64");
    spu_sequence_vm_sequence_key_off(sequence);
    /* The original exits with a zero loop comparison */
    return 0;
}

static uint32 read_track_volume(sint16 sequence, uint16 *left, uint16 *right)
{
    FUNCTION_MARKER(0x8007353C, "SLUS_004.64");
    return spu_sequence_vm_get_sequence_volume(&spu_sequence_scheduler, sequence, left, right);
}

static uint32 write_track_volume(sint16 sequence, sint16 left, sint16 right, sint16 mode)
{
    FUNCTION_MARKER(0x80073058, "SLUS_004.64");
    return spu_sequence_vm_set_sequence_volume(&spu_sequence_scheduler, sequence, left, right, mode);
}

static uint32 read_sequence_delta(sint16 sequence, sint16 separation)
{
    FUNCTION_MARKER(0x80077634, "SLUS_004.64");
    return spu_sequence_scheduler_read_delta(&spu_sequence_scheduler, sequence, separation);
}

static uint32 init_sequence_track(sint16 sequence, sint16 bank, const uint8 *data)
{
    FUNCTION_MARKER(0x80075554, "SLUS_004.64");
    return spu_sequence_scheduler_initialize_track(&spu_sequence_scheduler, sequence, bank, data, read_sequence_delta);
}

static uint32 sequence_key_on(sint16 sequence, sint16 bank, sint16 program, uint16 note, uint16 velocity, uint16 pan)
{
    FUNCTION_MARKER(0x800726EC, "SLUS_004.64");
    return spu_sequence_vm_key_on(&spu_sequence_scheduler, sequence, bank, program, note, velocity, pan);
}

static uint32 sequence_note_on(sint16 sequence, sint16 separation, uint8 note, uint8 velocity)
{
    FUNCTION_MARKER(0x80075D10, "SLUS_004.64");
    return spu_sequence_scheduler_note_on(&spu_sequence_scheduler, sequence, separation, note, velocity, sequence_key_on, spu_sequence_vm_key_off);
}

static uint32 sequence_program_change(sint16 sequence, sint16 separation, uint8 program)
{
    FUNCTION_MARKER(0x80075E04, "SLUS_004.64");
    return spu_sequence_scheduler_program_change(&spu_sequence_scheduler, sequence, separation, program, read_sequence_delta);
}

static uint32 sequence_pitch_bend(sint16 sequence, sint16 separation)
{
    FUNCTION_MARKER(0x80077230, "SLUS_004.64");
    return spu_sequence_scheduler_pitch_bend(&spu_sequence_scheduler, sequence, separation, spu_sequence_vm_sequence_bend, read_sequence_delta);
}

static uint32 sequence_reverb_enable(uint32 mode)
{
    return SpuSetReverb((sint32)mode);
}

static uint32 reset_sequence_controllers(sint16 sequence, sint16 separation)
{
    FUNCTION_MARKER(0x80076580, "SLUS_004.64");
    return spu_sequence_scheduler_reset_controllers(&spu_sequence_scheduler, sequence, separation, sequence_reverb_enable, read_sequence_delta);
}

static uint32 sequence_portamento(sint16 sequence, sint16 separation, uint8 value)
{
    SpuSequenceSchedulerTrack *record;
    ProgAtr program;
    VagAtr attributes;
    uint32 channel, result;
    sint16 tone;
    FUNCTION_MARKER(0x80076418, "SLUS_004.64");
    record = spu_sequence_scheduler.tracks[sequence] + separation;
    channel = record->channel;
    SsUtGetProgAtr(((sint16)record->bank), record->channel_program[channel], &program);
    for (tone = 0; tone < program.tones; ++tone)
    {
        SsUtGetVagAtr(((sint16)record->bank), record->channel_program[channel], tone, &attributes);
        if (value < 64)
            attributes.mode = 2;
        else if (value < 128)
            attributes.mode = 0;
        SsUtSetVagAtr(((sint16)record->bank), record->channel_program[channel], tone, &attributes);
    }
    result = read_sequence_delta(sequence, separation);
    record->delta = result;
    return result;
}

static uint32 sequence_nrpn_lsb(sint16 sequence, sint16 separation, uint8 value)
{
    FUNCTION_MARKER(0x8007664C, "SLUS_004.64");
    return spu_sequence_scheduler_nrpn_lsb(&spu_sequence_scheduler, sequence, separation, value, spu_sequence_dispatch_mark, read_sequence_delta);
}

static uint32 sequence_nrpn_msb(sint16 sequence, sint16 separation, uint8 value)
{
    FUNCTION_MARKER(0x80076780, "SLUS_004.64");
    return spu_sequence_scheduler_nrpn_msb(&spu_sequence_scheduler, sequence, separation, value, read_sequence_delta);
}

static uint32 sequence_rpn_lsb(sint16 sequence, sint16 separation, uint8 value)
{
    FUNCTION_MARKER(0x800768C8, "SLUS_004.64");
    return spu_sequence_scheduler_rpn_lsb(&spu_sequence_scheduler, sequence, separation, value, read_sequence_delta);
}

static uint32 sequence_rpn_msb(sint16 sequence, sint16 separation, uint8 value)
{
    FUNCTION_MARKER(0x80076944, "SLUS_004.64");
    return spu_sequence_scheduler_rpn_msb(&spu_sequence_scheduler, sequence, separation, value, read_sequence_delta);
}

static uint32 apply_tone_command(sint16 bank, sint16 program, sint16 tone, sint16 command, uint8 value)
{
    VagAtr attributes = {0};
    uint32 result;
    FUNCTION_MARKER(0x80076F64, "SLUS_004.64");
    result = spu_vab_nrpn_attr_by_value(command, bank, program, tone, attributes, value);
    if ((uint16)command >= 23)
        return command * 4;
    if (command >= 20)
        return 0x80077208;
    return result;
}

// the SDK callback receives the tone but not the command index
#define DEFINE_TONE_HANDLER(id) \
    static uint32 tone_command_##id(sint16 bank, sint16 program, sint16 tone, VagAtr attributes, uint8 value) \
    { \
        return apply_tone_command(bank, program, tone, id, value); \
    }

DEFINE_TONE_HANDLER(0)
DEFINE_TONE_HANDLER(1)
DEFINE_TONE_HANDLER(2)
DEFINE_TONE_HANDLER(3)
DEFINE_TONE_HANDLER(4)
DEFINE_TONE_HANDLER(5)
DEFINE_TONE_HANDLER(6)
DEFINE_TONE_HANDLER(7)
DEFINE_TONE_HANDLER(8)
DEFINE_TONE_HANDLER(9)
DEFINE_TONE_HANDLER(10)
DEFINE_TONE_HANDLER(11)
DEFINE_TONE_HANDLER(12)
DEFINE_TONE_HANDLER(13)
DEFINE_TONE_HANDLER(14)
DEFINE_TONE_HANDLER(15)
DEFINE_TONE_HANDLER(16)
DEFINE_TONE_HANDLER(17)
DEFINE_TONE_HANDLER(18)
DEFINE_TONE_HANDLER(19)
DEFINE_TONE_HANDLER(20)
DEFINE_TONE_HANDLER(21)
DEFINE_TONE_HANDLER(22)
DEFINE_TONE_HANDLER(23)
#undef DEFINE_TONE_HANDLER

enum
{
    TONE_FALLBACK = 23,
    TONE_COMMAND_COUNT = 128
};

static SpuToneCommand tone_commands[TONE_COMMAND_COUNT] = {
    {tone_command_0,  NULL},
    {tone_command_1,  NULL},
    {tone_command_2,  NULL},
    {tone_command_3,  NULL},
    {tone_command_4,  NULL},
    {tone_command_5,  NULL},
    {tone_command_6,  NULL},
    {tone_command_7,  NULL},
    {tone_command_8,  NULL},
    {tone_command_9,  NULL},
    {tone_command_10, NULL},
    {tone_command_11, NULL},
    {tone_command_12, NULL},
    {tone_command_13, NULL},
    {tone_command_14, NULL},
    {tone_command_15, NULL},
    {tone_command_16, NULL},
    {tone_command_17, NULL},
    {tone_command_18, NULL},
    {tone_command_19, NULL},
    {tone_command_20, NULL},
    {tone_command_21, NULL},
    {tone_command_22, NULL},
    {tone_command_23, NULL},
};

static uint32 sequence_data_entry(sint16 sequence, sint16 separation, uint8 value)
{
    FUNCTION_MARKER(0x800769C0, "SLUS_004.64");
    return spu_sequence_scheduler_data_entry(&spu_sequence_scheduler.tracks[sequence][separation], sequence, separation, value, tone_commands, TONE_COMMAND_COUNT, read_sequence_delta);
}

static uint32 set_voice_volume(sint16 sequence, sint16 bank, sint16 program, uint16 volume, uint16 pan)
{
    FUNCTION_MARKER(0x80073938, "SLUS_004.64");
    return spu_sequence_vm_set_volume(&spu_sequence_scheduler, sequence, bank, program, volume, pan);
}

static uint32 sequence_channel_volume(sint16 sequence, sint16 separation, uint8 value)
{
    return spu_sequence_scheduler_volume(&spu_sequence_scheduler, sequence, separation, value, set_voice_volume, read_sequence_delta);
}

static uint32 sequence_channel_pan(sint16 sequence, sint16 separation, uint8 value)
{
    return spu_sequence_scheduler_pan(&spu_sequence_scheduler, sequence, separation, value, set_voice_volume, read_sequence_delta);
}

static uint32 sequence_channel_expression(sint16 sequence, sint16 separation, uint8 value)
{
    return spu_sequence_scheduler_expression(&spu_sequence_scheduler, sequence, separation, value, set_voice_volume, read_sequence_delta);
}

static uint32 sequence_channel_damper(sint16 sequence, sint16 separation, uint8 value)
{
    return spu_sequence_scheduler_damper(&spu_sequence_scheduler, sequence, separation, value, read_sequence_delta);
}

static uint32 sequence_channel_reverb(sint16 sequence, sint16 separation, uint8 value)
{
    return spu_sequence_scheduler_reverb_depth(&spu_sequence_scheduler, sequence, separation, value, spu_sequence_vm_reverb_depth, read_sequence_delta);
}

static uint32 sequence_control_change(sint16 sequence, sint16 separation, uint8 controller)
{
    FUNCTION_MARKER(0x80075E80, "SLUS_004.64");
    return spu_sequence_scheduler_control_change(&spu_sequence_scheduler, sequence, separation, controller, &spu_sequence_handlers, read_sequence_delta);
}

static uint32 sequence_next_separation(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_next_separation(&spu_sequence_scheduler, sequence, separation);
}

static uint32 sequence_meta_event(sint16 sequence, sint16 separation, uint8 event)
{
    FUNCTION_MARKER(0x800772E0, "SLUS_004.64");
    if (event == 0x2F)
        return spu_sequence_scheduler_end_of_track(&spu_sequence_scheduler, sequence, separation, sequence_next_separation, release_track_voices);
    if (event == 0x51)
        return spu_sequence_scheduler_meta_event(&spu_sequence_scheduler, sequence, separation, read_sequence_delta);
    return 0x51;
}

static uint32 sequence_meta_tick(sint16 sequence, sint16 separation)
{
    return sequence_meta_event(sequence, separation, 0x51);
}

static uint32 read_sequence_event(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_dispatch_event(&spu_sequence_scheduler, sequence, separation, &spu_sequence_handlers, read_sequence_delta, sequence_meta_event);
}

static uint32 play_sequence_tick(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_play_tick(&spu_sequence_scheduler, sequence, separation, read_sequence_event);
}

static uint32 tick_crescendo(sint16 sequence, sint16 separation)
{
    FUNCTION_MARKER(0x80078DFC, "SLUS_004.64");
    return spu_sequence_scheduler_crescendo(&spu_sequence_scheduler, sequence, separation, read_track_volume, write_track_volume);
}

static uint32 tick_decrescendo(sint16 sequence, sint16 separation)
{
    FUNCTION_MARKER(0x80078808, "SLUS_004.64");
    return spu_sequence_scheduler_decrescendo(&spu_sequence_scheduler, sequence, separation, read_track_volume, write_track_volume);
}

static void sequence_tempo_tick(sint16 sequence, sint16 separation)
{
    spu_sequence_scheduler_tempo_ramp(&spu_sequence_scheduler, sequence, separation);
}

static uint32 sequence_pause_tick(sint16 sequence, sint16 separation)
{
    return spu_sequence_scheduler_pause(&spu_sequence_scheduler, sequence, separation, release_track_voices);
}

static void resume_sequence_track(sint16 sequence, sint16 separation)
{
    FUNCTION_MARKER(0x80078AB8, "SLUS_004.64");
    spu_sequence_scheduler_resume(&spu_sequence_scheduler, sequence, separation);
}

static uint32 stop_sequence_track(sint16 sequence, sint16 separation)
{
    FUNCTION_MARKER(0x80078154, "SLUS_004.64");
    return spu_sequence_scheduler_stop(&spu_sequence_scheduler, sequence, separation, release_track_voices);
}

void bind_sequence_runtime(void)
{
    const SpuSequencePumpOps ops = {spu_sequence_vm_flush, play_sequence_tick, tick_crescendo, tick_decrescendo, sequence_tempo_tick, sequence_pause_tick, resume_sequence_track, stop_sequence_track};
    if (!tone_commands[TONE_COMMAND_COUNT - 1].parameter)
    {
        for (uint32 i = TONE_FALLBACK + 1; i < TONE_COMMAND_COUNT; ++i)
        {
            tone_commands[i] = tone_commands[TONE_FALLBACK];
        }
    }
    spu_sequence_bind_pump(&ops);
    spu_sequence_handlers.note_on = sequence_note_on;
    spu_sequence_handlers.program_change = sequence_program_change;
    spu_sequence_handlers.pitch_bend = sequence_pitch_bend;
    spu_sequence_handlers.meta_event = sequence_meta_tick;
    spu_sequence_handlers.control_change = sequence_control_change;
    spu_sequence_handlers.data_entry = sequence_data_entry;
    spu_sequence_handlers.volume = sequence_channel_volume;
    spu_sequence_handlers.pan = sequence_channel_pan;
    spu_sequence_handlers.expression = sequence_channel_expression;
    spu_sequence_handlers.parameter_lsb = sequence_nrpn_lsb;
    spu_sequence_handlers.parameter_msb = sequence_nrpn_msb;
    spu_sequence_handlers.registered_parameter_lsb = sequence_rpn_lsb;
    spu_sequence_handlers.registered_parameter_msb = sequence_rpn_msb;
    spu_sequence_handlers.reverb_depth = sequence_channel_reverb;
    spu_sequence_handlers.reset_controllers = reset_sequence_controllers;
    spu_sequence_handlers.damper = sequence_channel_damper;
    spu_sequence_handlers.portamento = sequence_portamento;
}

static void configure_sequence_table(void)
{
    static SpuSequenceSchedulerTrack tracks[SOUND_SLOTS];
    spu_sequence_scheduler_set_table(&spu_sequence_scheduler, tracks, SOUND_SLOTS, 1);
    bind_sequence_runtime();
}

static void reset_sound_slots(void)
{
    uint32 i;
    slots[SOUND_SLOTS].sequence = SOUND_END;
    slots[SOUND_SLOTS].resource = SOUND_END;
    for (i = 0; i < SOUND_SLOTS; ++i)
    {
        slots[i].resource = 0xFFFFFFFF;
        slots[i].sequence = -1;
    }
}

uint32 play_sound(uint32 mode)
{
    FUNCTION_MARKER(0x8002372C, "SLUS_004.64");
    if (!mode)
        return stop_all_sounds();
    return play_sequence(mode, sound_bank, 1, 127);
}

uint32 play_sound_at_volume(uint32 resource, uint32 volume)
{
    FUNCTION_MARKER(0x80023768, "SLUS_004.64");
    if (resource == 0)
        return stop_all_sounds();
    return play_sequence(resource, sound_bank, 1, volume);
}

void set_sound_volume(uint32 resource, uint32 volume)
{
    FUNCTION_MARKER(0x800237A4, "SLUS_004.64");
    if (resource != 0)
        set_sequence_volume(resource, volume);
}

uint32 stop_sound(uint32 resource)
{
    FUNCTION_MARKER(0x800237C8, "SLUS_004.64");
    return stop_sequence(resource);
}

uint32 stop_all_sounds(void)
{
    FUNCTION_MARKER(0x800237E8, "SLUS_004.64");
    return stop_all_sequences();
}

void preview_music(sint32 track)
{
    FUNCTION_MARKER(0x80023808, "SLUS_004.64");
    play_xa_music(track, 1);
}

void preview_sound(sint32 resource)
{
    FUNCTION_MARKER(0x8002389C, "SLUS_004.64");
    play_sound(resource);
}

static const char *const vab_bodies[] = {
    "EFFECT\\B4F.VB",
    "EFFECT\\B3F.VB",
    "EFFECT\\B2F.VB",
    "EFFECT\\B1F.VB",
    "EFFECT\\B1F.VB",
};

static const char *const vab_headers[] = {
    "EFFECT\\B4F.VH",
    "EFFECT\\B3F.VH",
    "EFFECT\\B2F.VH",
    "EFFECT\\B1F.VH",
    "EFFECT\\B1F.VH",
};

static const char *const sequence_files[] = {
    "EFFECT\\SEQ_B4F.ALL",
    "EFFECT\\SEQ_B3F.ALL",
    "EFFECT\\SEQ_B2F.ALL",
    "EFFECT\\SEQ_B1F.ALL",
    "EFFECT\\SEQ_B1F.ALL",
};

static uint32 validate_sequence_archive(uint32 bytes)
{
    uint32 count, index, offset, length;
    if (bytes < 44 || bytes > sizeof(sequence_archive))
        abort();
    memcpy(&count, sequence_archive, sizeof(count));
    if (count > (bytes - 44) / 40)
        abort();
    for (index = 0; index < count; ++index)
    {
        const uint8 *entry = sequence_archive + 4 + 40 * index;
        memcpy(&offset, entry + 32, sizeof(offset));
        memcpy(&length, entry + 36, sizeof(length));
        if (offset < 44 + count * 40 || offset > bytes || !length || length > bytes - offset)
            abort();
    }
    return count;
}

void load_sound_bank(uint32 mode)
{
    uint32 bytes, count;
    uint8 *staging;
    FUNCTION_MARKER(0x800239E4, "SLUS_004.64");
    XASSERT(mode < 5);
    if (sound_bank != -1)
    {
        stop_all_sounds();
        psx_native_poll_events();
        close_sound_bank(sound_bank);
    }
    staging = (uint8 *)resource_staging;
    bytes = load_resource_file(vab_headers[mode], staging, sizeof(resource_staging));
    if (bytes > sizeof(vab_header))
        abort();
    memcpy(vab_header, staging, bytes);
    bytes = load_resource_file(sequence_files[mode], staging, sizeof(resource_staging));
    if (bytes > sizeof(sequence_archive))
        abort();
    memcpy(sequence_archive, staging, bytes);
    count = validate_sequence_archive(bytes);
    bytes = load_resource_file(vab_bodies[mode], staging, sizeof(resource_staging));
    sound_bank = (sint16)transfer_sound_bank((uint8 *)vab_header, staging);
    init_sound_slots(count);
    ResetCallback();
    setup_reverb();
    VSyncCallback(tick_audio_vsync);
}

static void change_floor_audio(sint32 mode)
{
    FUNCTION_MARKER(0x80023AF4, "SLUS_004.64");
    stop_xa_track();
    load_sound_bank(4 - (uint32)mode);
    load_base_animations();
}

sint32 select_floor_audio(sint32 index)
{
    FUNCTION_MARKER(0x80023B2C, "SLUS_004.64");
    if ((sint32)floor_audio == index)
        return 0;
    if (index < 3)
    {
        if ((sint32)floor_audio < 3)
        {
            floor_audio = index;
            return 0;
        }
        change_floor_audio(2);
    }
    else
        change_floor_audio(index);
    floor_audio = index;
    return 1;
}

static uint32 play_sequence(uint32 mode, sint32 value, uint32 enabled, uint32 volume)
{
    SOUND_SLOT *slot = slots;
    uint32 found = 0, sequence_bits, resource;
    sint16 sequence;
    FUNCTION_MARKER(0x80038DC8, "SLUS_004.64");
    if (mode == 0 || mode > sequence_count)
        return 0xFFFFFFFF;
    sequence_bits = (uint16)slot->sequence;
    if (slot->sequence != SOUND_END)
    {
        for (;;)
        {
            resource = slot->resource;
            if (resource == mode && (uint16)SsIsEos((sint16)sequence_bits, 0) == 0)
            {
                found = 1;
                break;
            }
            ++slot;
            sequence_bits = (uint16)slot->sequence;
            if (slot->sequence == SOUND_END)
                break;
        }
    }
    if (found == 0)
    {
        slot = slots;
        for (;;)
        {
            sequence = slot->sequence;
            if (sequence == -1)
                break;
            if (sequence == SOUND_END)
            {
                slot = slots;
                close_sequence_handle(slot->sequence);
                break;
            }
            if ((uint16)SsIsEos(sequence, 0) == 0)
            {
                close_sequence_handle(slot->sequence);
                break;
            }
            ++slot;
        }
        slot->resource = mode;
        slot->sequence = ((sint16)open_sequence(mode, (sint16)value, (uint32)(sint32)(sint16)volume));
    }
    return SsSeqPlay(slot->sequence, 1, (sint16)enabled);
}

static void set_sequence_volume(uint32 resource, uint32 volume)
{
    SOUND_SLOT *slot = slots;
    uint32 sequence_bits;
    sint16 level = (sint16)volume;
    FUNCTION_MARKER(0x80038F30, "SLUS_004.64");
    for (;;)
    {
        sequence_bits = (uint16)slot->sequence;
        if (slot->sequence == SOUND_END)
            return;
        if (slot->resource == resource && (uint16)SsIsEos((sint16)sequence_bits, 0) != 0)
        {
            SsSeqSetVol(slot->sequence, level, level);
            return;
        }
        ++slot;
    }
}

static uint32 stop_sequence(uint32 resource)
{
    SOUND_SLOT *slot = slots;
    uint32 sequence_bits;
    FUNCTION_MARKER(0x80038FD4, "SLUS_004.64");
    for (;;)
    {
        sequence_bits = (uint16)slot->sequence;
        if (slot->sequence == SOUND_END)
            return SOUND_END;
        if (slot->resource == resource && SsIsEos((sint16)sequence_bits, 0) == 1)
            SsSeqStop(slot->sequence);
        ++slot;
    }
}

static uint32 stop_all_sequences(void)
{
    SOUND_SLOT *cursor;
    uint16 value;
    FUNCTION_MARKER(0x8003905C, "SLUS_004.64");
    cursor = slots;
    for (;;)
    {
        value = cursor->sequence;
        if (cursor->sequence == SOUND_END)
            return (uint32)value << 16;
        if ((sint16)value != -1 && SsIsEos((sint16)value, 0) == 1)
            SsSeqStop(cursor->sequence);
        ++cursor;
    }
}

static uint32 release_sequences(void)
{
    SOUND_SLOT *cursor;
    uint16 sequence;
    FUNCTION_MARKER(0x800390D8, "SLUS_004.64");
    cursor = slots;
    sequence = cursor->sequence;
    while (cursor->sequence != SOUND_END)
    {
        ++cursor;
        if ((sint16)sequence != -1)
            close_sequence_handle((sint16)sequence);
        sequence = cursor->sequence;
    }
    reset_sound_slots();
    return 0;
}

static uint32 transfer_sound_bank(uint8 *header, uint8 *body)
{
    sint16 bank, result;
    FUNCTION_MARKER(0x800391A0, "SLUS_004.64");
    bank = (sint16)select_vab_header(header, -1);
    if (bank < 0)
        abort();
    // native transfer completes synchronously even when the upload fails
    result = SsVabTransBody(body, bank);
    spu_sequence_vm_transfer_mode(0);
    if (result < 0)
        abort();
    return result;
}

static void close_sound_bank(sint16 bank)
{
    FUNCTION_MARKER(0x80039204, "SLUS_004.64");
    release_sequences();
    sequence_count = 0;
    SsVabClose(bank);
}

static sint32 open_sequence(uint32 resource, sint32 bank, uint32 volume)
{
    const uint8 *entry;
    uint32 offset, bytes;
    sint16 sequence;
    FUNCTION_MARKER(0x80039234, "SLUS_004.64");
    if (resource == 0 || resource > sequence_count)
        return -1;
    entry = sequence_archive + 4 + (resource - 1) * 40;
    memcpy(&offset, entry + 32, sizeof(offset));
    memcpy(&bytes, entry + 36, sizeof(bytes));
    sequence = (sint16)spu_sequence_scheduler_open(&spu_sequence_scheduler, sequence_archive + offset, bytes, (sint16)bank, init_sequence_track, &spu_sequence_handlers, &spu_sequence_handlers, spu_tone_commands, spu_tone_commands);
    SsSeqSetVol(sequence, (sint16)volume, (sint16)volume);
    return sequence;
}

uint32 close_sequence(sint16 sequence)
{
    FUNCTION_MARKER(0x800392BC, "SLUS_004.64");
    return close_sequence_handle(sequence);
}

void setup_reverb(void)
{
    FUNCTION_MARKER(0x800392E0, "SLUS_004.64");
    SsUtSetReverbType(-4);
    SpuSetReverb(1);
    SsUtSetReverbDepth(15, 15);
    SsSetRVol(36, 36);
}

static uint32 init_sound_slots(uint32 count)
{
    FUNCTION_MARKER(0x80039320, "SLUS_004.64");
    sequence_count = count;
    configure_sequence_table();
    reset_sound_slots();
    return 0;
}

void init_sound(void)
{
    FUNCTION_MARKER(0x800393A0, "SLUS_004.64");
    SpuStInit();
    SsInitHot();
    SsSetTickMode(0x1000);
    SpuInitMalloc(64, (char *)spu_heap_records);
    setup_reverb();
}

static uint32 close_sequence_handle(sint16 sequence)
{
    FUNCTION_MARKER(0x80078DB4, "SLUS_004.64");
    return spu_sequence_scheduler_close(&spu_sequence_scheduler, sequence, write_track_volume, release_track_voices);
}

static sint32 select_vab_header(uint8 *header, sint16 requested_bank)
{
    FUNCTION_MARKER(0x8006F3D4, "SLUS_004.64");
    return (sint16)open_vab_header(header, requested_bank, 0, 0);
}

void play_footstep(uint32 set, uint32 side)
{
    static const uint32 sounds[8][2] = {
        {5,  6 },
        {7,  7 },
        {8,  8 },
        {9,  9 },
        {10, 10},
        {11, 11},
        {12, 12},
        {0,  0 },
    };
    XASSERT(side < 2);
    if (set == 0 || set > 8)
        return;
    play_sound(sounds[set - 1][side]);
}

void play_actor_footsteps(void)
{
    uint32 object;
    uint32 action;
    uint32 frame;
    sint32 sound;
    sint32 resource;
    FUNCTION_MARKER(0x8002334C, "SLUS_004.64");
    for (object = 1; object < 4; ++object)
    {
        if (!(progress.camera_mode == 2 && script_save.info[INFO_ACTOR] == object || actor_first_part[object]))
            continue;
        get_actor_animation(object, &action, &frame);
        resource = progress.footstep_set[object];
        if (resource > 0)
        {
            if (action == 2 && frame == 1)
                play_footstep(resource, 0);
            if (action == 3 && frame == 1)
                play_footstep(resource, 1);
            if (action == 4 && frame == 1)
                play_footstep(resource, 0);
            if (action == 5 && frame == 1)
                play_footstep(resource, 1);
            if (action == 8 && frame == 1)
                play_footstep(resource, 0);
            if (action == 9 && frame == 1)
                play_footstep(resource, 1);
            if (action == 25 && frame == 2)
                play_footstep(resource, 0);
            if (action == 25 && frame == 4)
                play_footstep(resource, 1);
            if (action == 15 && frame == 2)
                play_footstep(resource, 1);
            if (action == 21 && frame == 6)
                play_footstep(resource, 0);
            if (action == 17 && frame == 5)
                play_footstep(resource, 0);
            if (action == 18 && frame == 5)
                play_footstep(resource, 0);
        }
        sound = push_sound;
        if (sound > 0)
        {
            if (action == 17 && frame == 1)
                play_sound(sound);
            if (action == 18 && frame == 1)
                play_sound(push_sound);
        }
    }
}

void set_actor_footsteps(uint32 index, uint32 value)
{
    FUNCTION_MARKER(0x80023324, "SLUS_004.64");
    XASSERT(index < 8);
    progress.footstep_set[index] = value;
}

void set_party_footsteps(uint32 value)
{
    FUNCTION_MARKER(0x80023308, "SLUS_004.64");
    progress.footstep_set[1] = value;
    progress.footstep_set[2] = value;
    progress.footstep_set[3] = value;
    progress.footstep_set[4] = value;
}
