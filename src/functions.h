#ifndef FUNCTIONS_H
#define FUNCTIONS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "psx.h"
#include "psx_spu.h"
#include "psx_stream.h"

typedef struct PLAYER_CONTROLS
{
    uint32 switch_locked;
    uint32 alternate_movement;
    uint32 enabled;
    uint32 blocked_steps;
    uint32 previous_save;
    uint32 mode;
    uint32 steering;
    uint32 turning;
    uint32 action_queued;
    uint32 partner_x;
    uint32 partner_y;
    uint32 partner_z;
    uint32 looking;
    uint32 special;
    uint32 use_step;
} PLAYER_CONTROLS;

extern PLAYER_CONTROLS controls;

typedef struct SCROLL_STATE
{
    uint32 enabled;
    uint32 limit;
    uint32 offset;
    uint32 direction;
    uint32 step;
    uint32 jumping;
    uint32 launch_speed;
    uint32 velocity;
    uint32 gravity;
    uint32 ground;
    uint32 recovery;
    uint32 previous_save;
} SCROLL_STATE;

extern SCROLL_STATE scrolling;

typedef struct SCENE_EVENTS
{
    uint32 second_item;
    uint32 last;
    uint32 push;
    uint32 second_push;
    uint32 item;
    uint32 contact;
    uint32 option_85;
} SCENE_EVENTS;

extern SCENE_EVENTS scene_events;

extern uint32 room_transition;
extern uint32 room_fade;
extern uint32 scene_faded;
extern uint32 prompt_selection;

typedef struct BATTLE_STATE
{
    uint32 enemy_health;
    uint32 max_health;
    uint32 defeat_phase;
    uint32 player_enabled;
    uint32 decision_timer;
    uint32 aiming;
    uint32 combo;
    uint32 leaping;
    uint32 velocity;
    uint32 launch_speed;
    uint32 acceleration;
    uint32 start_x;
    uint32 start_z;
    uint32 end_x;
    uint32 end_z;
    uint32 leap_frame;
    uint32 leap_duration;
    uint32 cooldown;
    uint32 cooldown_period;
    uint32 weapon;
    uint32 invulnerable;
    uint32 airborne;
    uint32 previous_save_enabled;
    uint32 mode;
    uint32 previous_partner_mode;
    uint32 sound_set;
} BATTLE_STATE;

extern BATTLE_STATE battle;
extern uint32 floor_audio, save_enabled, push_sound, push_owner;
extern const uint32 player_max_health;

enum
{
    EYE_X,
    EYE_Y,
    EYE_Z,
    TARGET_X,
    TARGET_Y,
    TARGET_Z
};

extern GsNativeRefView scene_view, item_view;
extern uint32 look_pitch, look_yaw, camera_height;
extern uint16 projection_distance;
extern const uint16 projection_presets[3];
extern const uint32 camera_height_step, camera_base_height;
extern uint32 camera_shake_enabled, camera_shake_y;

extern GsNativeOT scene_ot[2], inventory_ot[2], panel_ot[2], menu_ot[2];
extern uint32 frame_packets[2][21600];

typedef struct MODEL
{
    uint32 flags;
    GsCOORDINATE2 coord;
    VECTOR scale;
    SVECTOR rotation;
    VECTOR translation;
    GsNativeModel mesh;
    uint32 id;
} MODEL;

typedef struct MODEL_BANK
{
    MODEL parts[35];
    uint32 count;
    uint32 resource;
} MODEL_BANK;

extern MODEL scene_models[64], effect_models[16];
extern MODEL_BANK actor_models[8];

typedef struct HEALTH_BAR
{
    uint32 visible, draining, remaining, interval, value;
} HEALTH_BAR;

extern HEALTH_BAR health_bar;
extern uint32 battle_active, room_subdivision, shadow_height[8];
extern uint32 room_model_count;

typedef struct MESSAGE_ENTRY
{
    uint32 duration, text0, text1;
} MESSAGE_ENTRY;

typedef struct MESSAGE_QUEUE
{
    MESSAGE_ENTRY entries[32];
    uint32 read_pos, write_pos, active, duration, remaining, text0, text1, empty_second;
} MESSAGE_QUEUE;

typedef struct TEXT_LAYOUT
{
    uint32 x, y, clut_x, clut_y, foreground, background, length, lines, outline;
    uint32 width, height, consumed;
} TEXT_LAYOUT;

extern MESSAGE_QUEUE messages;
extern GsSPRITE item_lines[4], item_options[4], interface_sprites[20];
extern uint32 line_visible[4], line_target[4];
const uint8 *copy_message_line(char *destination, uint32 capacity, const uint8 *source, const uint8 *end, uint32 *remaining);

extern uint32 base_animation_count, room_animation_end;

enum
{
    INFO_EVENT_KIND = 0,
    INFO_EVENT_SCRIPT = 1,
    INFO_EVENT_PARAMETER = 2,
    INFO_ROOM = 3,
    INFO_PREVIOUS_ROOM = 4,
    INFO_ACTOR = 5,
    INFO_PARTNER = 6,
    INFO_PANEL_RESULT = 16,
    INFO_PANEL_SELECTION = 17,
    INFO_SWITCH_BASE = 18,
    INFO_KEYPAD_SELECTION = 31
};

typedef struct SCRIPT_SAVE
{
    uint32 info[64];
    uint32 work[256];
    uint32 flags[512];
} SCRIPT_SAVE;

extern SCRIPT_SAVE script_save;
extern uint32 actor_ground_model[8];

typedef struct ACTION_EVENT
{
    uint32 action, x, y, z;
} ACTION_EVENT;

extern ACTION_EVENT action_events[8];

typedef struct ACTOR_ACTION
{
    uint32 id, enabled, x, y, z;
} ACTOR_ACTION;

typedef struct ACTION_QUEUE
{
    ACTOR_ACTION entries[32];
    uint32 active, rewind, repeat, cursor;
} ACTION_QUEUE;

extern ACTION_QUEUE action_queues[8];
extern uint32 battle_action_base;

typedef struct MODEL_EFFECT
{
    uint32 active;
    uint32 flags;
    uint32 model;
    uint32 parent;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 scale_x;
    uint32 scale_y;
    uint32 scale_z;
    uint32 pitch;
    uint32 yaw;
    uint32 roll;
} MODEL_EFFECT;

typedef struct PAIRED_EFFECTS
{
    uint32 enabled;
    uint32 height;
    uint32 scale_step;
    uint32 scale;
    uint32 height_step;
    uint32 displacement;
} PAIRED_EFFECTS;

extern MODEL_EFFECT model_effects[32];
extern PAIRED_EFFECTS paired_effects;

typedef struct GAME_PROGRESS
{
    uint32 model_y_offset;
    uint32 elapsed_ticks;
    uint32 sound_bank;
    uint32 music;
    uint32 floor;
    uint32 special_action_enabled;
    uint32 half_scale;
    uint32 camera_locked;
    uint32 camera_mode;
    uint32 equipped_model;
    uint32 model_code;
    uint32 camera_max_y;
    uint32 camera_min_y;
    uint32 actor_action;
    uint32 partner_action;
    uint32 camera_enabled[4];
    uint32 reserved;
    uint32 footstep_set[8];
    uint32 model_banks[8];
} GAME_PROGRESS;

extern GAME_PROGRESS progress;

typedef struct INVENTORY
{
    uint32 initial_delay;
    uint32 delay;
    uint32 mode;
    uint32 text_step;
    uint32 used_item;
    uint32 response;
    uint32 choice;
    uint32 ready;
    uint32 selected;
    uint32 charges;
    uint32 count[50];
} INVENTORY;

extern INVENTORY inventory;

typedef struct SAVED_ACTOR
{
    uint32 room;
    uint32 floor;
    uint32 action;
    uint32 mode;
    uint32 visible;
    uint32 position[3];
    uint32 rotation[3];
} SAVED_ACTOR;

typedef struct PARTY_STATE
{
    uint32 split;
    uint32 separated_actor;
    uint32 separated_action;
    uint32 available[8];
    SAVED_ACTOR actors[4];
} PARTY_STATE;

extern PARTY_STATE party;
extern uint32 actor_first_part[8], actor_mode[8];

typedef struct MAC_PROGRAM
{
    uint8 signature[16];
    uint32 entry_count;
    uint32 code_start;
    uint32 code_bytes;
    uint32 flags;
    uint32 entries_and_code[(0x80E8 - 32) / 4];
} MAC_PROGRAM;

extern MAC_PROGRAM room_programs[2];
extern uint32 resource_staging[0x70000 / sizeof(uint32)];

typedef struct SCRIPT_STATE
{
    uint32 current;
    uint32 loading;
    uint32 loaded[2];
    uint32 work[128];
    uint32 available[128];
    uint32 instruction_offset;
    uint32 command;
} SCRIPT_STATE;

extern SCRIPT_STATE scripts;

typedef struct ROOM_OBJECT
{
    uint32 visible;
    uint32 floor_mask;
    uint32 parent;
    uint32 push_result;
    uint32 rotation_flags;
    uint32 draw_mode;
    uint32 push_flags;
} ROOM_OBJECT;

typedef struct ROOM_COLLISION
{
    uint32 active;
    uint32 kind;
    uint32 x0;
    uint32 z0;
    uint32 x1;
    uint32 z1;
    uint32 event;
    uint32 reserved;
    uint32 owner;
    uint32 enabled;
    uint32 floor_mask;
} ROOM_COLLISION;

extern ROOM_COLLISION collisions[100];
extern uint32 actor_collision_base;

typedef struct ROOM_ANIMATION
{
    uint32 state;
    uint32 object;
    uint32 transform;
    uint32 axis;
    uint32 factor;
    uint32 speed;
    uint32 lower;
    uint32 upper;
    uint32 loop;
    uint32 reverse;
    uint32 reset_value;
    uint32 end_direction;
    uint32 next_group;
    uint32 group;
    uint32 next_delay;
    uint32 delay;
} ROOM_ANIMATION;

extern ROOM_ANIMATION room_animations[64];

typedef struct ROOM_CAMERA
{
    uint32 active;
    uint32 follow_actor;
    uint32 priority;
    uint32 floor;
    uint32 x;
    uint32 y;
    uint32 z;
    uint32 target_x;
    uint32 target_y;
    uint32 target_z;
    uint32 min_x;
    uint32 min_z;
    uint32 max_x;
    uint32 max_z;
} ROOM_CAMERA;

extern ROOM_CAMERA room_cameras[64];

typedef struct WORLD_STATE
{
    uint32 load_lighting;
    uint32 lights[3][7];
    uint32 ambient[3];
    uint32 fog_mode;
    uint32 fog_color[3];
    uint32 fog_depth;
    uint32 object_count;
    uint32 collision_count;
    uint32 camera_count;
    uint32 animation_count;
    uint32 placement_count;
    uint32 model_count;
    uint32 next_model;
    uint32 placements[32][7];
    ROOM_OBJECT objects[64];
    uint32 current_floor;
    uint32 floor_attributes[4];
    uint32 floor_height[8];
    uint32 actor_height[8];
} WORLD_STATE;

extern WORLD_STATE world;
extern uint32 debug_macros[129];
extern const uint32 room_ids[];

enum
{
    ROOM_FILE_COUNT = 8 * 20
};

extern const char *const room_patterns[8];
extern CdlFILE room_files[ROOM_FILE_COUNT];

enum
{
    RES_HOST,
    RES_NAMED,
    RES_INDEXED
};

typedef struct GAME_FLOW
{
    uint32 debug_mode;
    uint32 model_codes_enabled;
    uint32 restoring_save;
    uint32 suppress_music_frame;
    uint32 exit_prompt;
    uint32 exit_code;
    uint32 ending;
} GAME_FLOW;

typedef struct FRAME_CLOCK
{
    uint32 steps;
    uint32 tick;
    uint32 prev_tick;
    uint32 start_tick;
    uint32 saved_ticks;
    uint32 paused;
    uint32 pause_tick;
    uint32 pause_delay;
    uint32 single_step;
    uint32 timer_mode;
    uint32 timer_start;
    uint32 timer_duration;
} FRAME_CLOCK;

extern GAME_FLOW game;
extern FRAME_CLOCK frame_clock;
extern uint32 panel_restore;
extern uint32 scene_buffer;
extern uint32 pad_buttons;
extern uint32 pad_blocked;
extern const uint32 media_enabled;

/* audio stream */
void tick_audio_vsync(void);
void index_xa_files(void);
uint32 stop_xa_track(void);
void play_xa_music(sint32 value, uint32 mode);
void play_voice(sint32 value, uint32 mode);
void preview_voice(sint32 resource);
void pause_xa_stream(void);
void resume_xa_stream(void);
uint32 xa_track(void);
void restore_xa_track(uint32 track);
uint32 xa_mode(void);
uint32 xa_elapsed_sectors(void);

/* battle */
void finish_battle(void);
uint32 cycle_weapon(void);
void ready_weapon(void);
void update_battle(void);
void attack_or_reload(void);
uint32 adjust_health(uint32 delta);
void start_battle(uint32 mode);
uint32 get_health(void);
uint32 in_battle(void);
uint32 equip_weapon(uint32 mode);
void steer_enemy(uint32 object);

/* camera */
sint32 refresh_camera(void);
sint32 update_camera(void);
void init_views(void);
void set_projection_distance(uint32 value);
void apply_projection(void);
void switch_camera_mode(uint32 advance);
void advance_camera_shake(void);
void set_camera_shake(uint32 enabled, uint32 amplitude, uint32 step);
uint32 camera_angles(uint32 *pitch, uint32 *yaw, uint32 *roll);
void attach_camera(uint32 object, uint32 part);
void set_camera_eye(uint32 x, uint32 y, uint32 z);
uint32 get_camera_eye(uint32 *x, uint32 *y, uint32 *z);
void set_camera_target(uint32 x, uint32 y, uint32 z);
uint32 get_camera_target(uint32 *x, uint32 *y, uint32 *z);
void set_camera_mode(uint32 value);
void rotate_offset(uint32 input_xy, uint32 input_z, uint32 rotation_xy, uint32 rotation_z, VECTOR *output);
uint32 select_room_camera(void);
sint32 normalize_camera_bounds(void);
void set_camera_height_limits(uint32 min_y, uint32 max_y);
uint32 camera_moving(void);
uint32 start_camera_move(uint32 camera, uint32 mode, uint32 parameter, uint32 duration);
void lock_camera(uint32 value);
void enable_camera_mode(uint32 index, uint32 value);

/* collision */
sint32 sync_actor_collision(sint32 index, sint32 mode);
uint32 set_actor_collision(uint32 object, uint32 enabled);
uint32 sync_actor_collisions(sint32 mode);
uint32 probe_collision(sint32 x, sint32 z, sint32 radius, uint32 *event, uint32 *owner, uint32 *hit_index, uint32 ignored_index, uint32 ignored_owner);
uint32 probe_actor_collision(sint32 x, sint32 z, sint32 radius, uint32 *event, uint32 *owner, uint32 *hit_index, uint32 ignored_index, uint32 ignored_owner);
sint32 segment_blocked(uint32 x0, uint32 z0, uint32 x1, uint32 z1);
uint32 set_actor_collision_mask(uint32 object, uint32 enabled);
uint32 collision_distance_xz(uint32 x0, uint32 z0, uint32 x1, uint32 z1);
sint32 geometry_divide(uint32 numerator, uint32 denominator);
sint32 append_actor_collisions(void);
uint32 find_collision_event(uint32 x, uint32 z, uint32 radius, uint32 *hit, sint32 *out_value, sint32 *out_index, sint32 excluded);
void collect_segment_hits(sint32 x0, sint32 z0, sint32 x1, sint32 z1);
uint32 segment_hit_contains(uint32 collision);
uint32 actor_collision_index(uint32 object);
uint32 test_moved_collision(uint32 index, uint32 x, uint32 z, uint32 *owner, uint32 ignored_index, uint32 ignored_owner);

/* controls */
void process_player_input(void);
uint32 step_player_motion(void);
uint32 set_alternate_movement(uint32 enabled);
void disable_player_input(void);
uint32 enable_player_input(void);
void set_scrolling_scene(uint32 enabled);

/* debug menu */
uint32 cycle_debug_page(void);
void run_debug_menu(uint32 *selection, uint32 *value);
void draw_debug_page(void);

/* effects */
uint32 start_actor_burst(void);
uint32 update_actor_burst(void);
void stop_actor_burst(void);
uint32 start_scrolling_effects(void);
uint32 update_paired_effects(void);
uint32 update_scrolling_effects(void);
uint32 set_paired_effects(uint32 enabled, uint32 y_offset);
uint32 clear_model_effects(void);

/* game input */
void show_debug_banner(void);
uint32 poll_pad(void);
void request_title_reset(uint32 enabled);
uint32 wait_cross_press(void);
uint32 poll_title_codes(void);
void handle_pause(void);
uint32 poll_menu_pad(void);

/* game main */
void draw_script_frame(void);
void draw_unpaused_frame(void);
uint32 reset_game_state(void);
void set_scene_exit(uint32 mode);
void update_scene_frame(void);
void set_ending(uint32 value);

/* game time */
uint32 save_elapsed_ticks(void);
void init_frame_clock(void);
void set_countdown(uint32 mode, uint32 seconds);
void begin_pause(void);
void end_pause(void);
void advance_pause_clock(void);
sint32 wait_frame_steps(void);
uint32 countdown_seconds(void);

/* inventory */
uint32 process_inventory_input(void);
uint32 show_pickup(uint32 selected);
uint32 draw_pulsing_box(GsNativeOT *ordering_table, uint32 x, uint32 y, uint32 width, uint32 height, uint32 priority);
void draw_pickup(void);
void draw_inventory(void);
void draw_item_prompt(void);
void clear_item(uint32 index);
uint32 add_item(uint32 index);
void animate_inventory_model(void);
uint32 item_count(uint32 index);
uint32 open_item_prompt(uint32 text0, uint32 text1, uint32 exit_prompt);
sint32 find_available_item(void);
uint32 open_inventory(void);
uint32 show_acquired_item(uint32 selected);
uint32 consume_item(uint32 index);
uint32 equip_item_model(uint32 action);

/* menu */
sint32 start_panel(uint32 resource, uint32 duration, uint32 dismissible);
void restore_panel_scene(void);
sint32 run_title_menu(void);
uint32 close_panel(void);
void reset_panel(void);
uint32 panel_phase(void);
void update_panel(void);

/* messages */
void dismiss_message(void);
uint32 wait_for_script_messages(void);
uint32 wait_for_scene_messages(void);
void load_room_messages(const uint8 *data, uint32 size);
void print_message_range(void);
sint32 clear_text_area(const TEXT_LAYOUT *descriptor);
uint32 render_kanji(TEXT_LAYOUT *descriptor, const uint8 *text, uint32 size);
void update_choice_text(uint32 text0, uint32 text1);
void update_pickup_text(uint32 item);
void draw_item_options(void);
void draw_item_description(uint32 item);
void draw_dialogue(GsNativeOT *ordering_table);
void skip_dialogue(void);
uint32 reset_messages(void);
uint32 start_messages(void);
sint32 queue_message(uint32 text0, uint32 text1, uint32 action);
sint32 advance_messages(void);

/* models */
void allocate_model_files(void);
void print_model_ranges(void);
void print_model_storage(void);
GsCOORDINATE2 *update_model_matrix(MODEL *object);
void load_room_models(const uint8 *source, uint32 bytes);
void load_actor_model(uint32 bank, uint32 value);
uint32 restore_model_banks(void);
uint32 init_model_banks(void);
GsCOORDINATE2 *hide_model(MODEL *object);
GsCOORDINATE2 *show_model(MODEL *object);
GsCOORDINATE2 *set_part_visible(uint32 group, uint32 index, uint32 visible);
uint32 set_first_parts_visible(uint32 group, uint32 visible);
void set_model_visible(sint32 object, uint32 enabled);
void set_model_position(uint32 object, uint32 x, uint32 y, uint32 z);
void set_placement_position(uint32 object, uint32 x, uint32 y, uint32 z);
void set_model_xz(uint32 object, uint32 x, uint32 z);
GsCOORDINATE2 *copy_model_pose(MODEL *target, const MODEL *source);
void spin_item_prompt(void);
void refresh_actor_matrices(void);
void set_party_scale(uint32 mode);
uint32 get_model_component(uint32 index, uint32 property);
void set_model_component(uint32 object, uint32 component, uint32 value);
void add_model_component(uint32 object, uint32 component, uint32 delta);
uint32 align_party_models(void);
void set_model_parent(uint32 parent, uint32 child);
void set_part_parent(uint32 group, uint32 index, uint32 child);

/* movement */
uint32 find_forward_event(uint32 object, uint16 distance);
uint32 move_relative(uint32 object, uint32 x, uint32 y, uint32 z);
uint32 step_out_of_collision(uint32 object, uint32 x, uint32 z);
void follow_player(uint32 object);
void position_companion(uint32 object);
uint32 move_actor(uint32 object, uint32 collision, uint32 x, uint32 y, uint32 z, uint32 action);
uint32 find_free_position(uint32 actor, uint32 object, uint32 *output_x, uint32 *output_z, uint32 distance, uint32 order);
uint32 angle_between_directions(const uint32 *origin, const uint32 *reference, const uint32 *point);
uint32 distance_xz(uint32 x0, uint32 z0, uint32 x1, uint32 z1);
uint32 angle_within(uint32 angle0, uint32 angle1, uint32 tolerance);
sint32 turn_direction(uint32 angle0, uint32 angle1);
uint32 position_blocked(uint32 x, uint32 z, uint32 object, uint32 last_object);

/* movies */
void play_scene_movie(sint32 movie);
void play_scene_movies(sint32 first_movie, sint32 second_movie);
void play_transition_movies(sint32 first_movie, sint32 second_movie, uint32 object, uint32 resource);
sint32 play_movie(sint32 movie, uint32 mode);
void restore_movie_scene(void);
void play_skippable_movie(sint32 movie);

/* party */
uint32 local_point_to_world(uint32 object, uint32 x, uint32 y, uint32 z, uint32 *output_x, uint32 *output_y, uint32 *output_z);
uint32 queue_forward_action(uint32 object, uint32 action);
void update_action_events(void);
uint32 get_action_event(uint32 index, uint32 *action, uint32 *x, uint32 *y, uint32 *z);
void queue_action_sequence_12(uint32 object, uint32 action, uint32 unused, const MODEL *transform);
void show_actor(sint32 index);
void hide_actor(sint32 index);
void assign_party_roles(uint32 actor, uint32 partner);
void set_actor_mode(uint32 object, uint32 value);
void update_actor_modes(void);
void store_actor_pose(SAVED_ACTOR *slot, const MODEL *actor);
void restore_actor_pose(MODEL *actor, const SAVED_ACTOR *slot);
uint32 set_party_split(uint32 enabled);
void restore_separated_actor(void);
void switch_party_actor(void);

/* render */
sint32 clear_framebuffers(void);
uint32 fade_scene_out(uint32 mode);
void fade_scene_in(uint32 mode);
void increase_gray_overlay(uint32 step);
void decrease_gray_overlay(uint32 step);
void show_error_screen(const char *message);
void print_to_both_buffers(const char *message, sint32 x, sint32 y, sint32 width, sint32 height);
void define_display_buffers(uint32 x0, uint32 y0, uint32 x1, uint32 y1);
void draw_scene(void);
void update_billboards(void);
uint32 set_draining_bar(uint32 enabled, sint32 value, uint32 duration);
void set_health_bar(uint32 enabled, uint32 value, uint32 duration);
void init_rendering(void);
uint32 init_menu_ot(void);
void set_packet_buffer(uint32 *work);
void submit_table(const GsNativeOT *table);
uint32 poll_transition(void);
void start_transition(uint32 start, uint32 end, uint32 mode);
void sort_model(const MODEL *model, const GsNativeOT *ot, uint32 shift);
sint32 reset_graph_after_sync(void);

/* resources */
void resource_load_error(const char *message);
void uppercase_resource_name(uint8 *destination, const uint8 *source, sint32 length);
void set_res_callback(uint32 (*callback)(void));
sint32 load_resource_file(const char *path, uint8 *destination, uint32 capacity, sint32 source_mode);
uint32 index_room_files(void);
void clear_res_callback(void);
void format_resource_name(uint8 *destination, const char *name, uint32 mode);
CdlFILE *lookup_res_file(const char *filename, CdlFILE *location);
uint32 load_named_resource_slice(const char *path, uint8 *destination, uint32 offset, uint32 length, uint32 source_mode);
uint32 read_multi_sector_slice(uint32 location, uint8 *destination, uint32 first_sector, uint32 last_sector, uint32 offset, uint32 final_bytes);
sint32 read_host_stream(const char *path, uint8 *destination);
uint32 write_host_file(const char *path, uint8 *source, uint32 length);
sint32 read_resource_blocks(uint32 location, void *destination, uint32 count);
sint32 mount_resource_source(void);
sint32 bind_krom_font(void);
CdlFILE *find_extracted_resource(CdlFILE *result, const char *filename);
uint32 load_resource_slice_native(const char *path, uint8 *destination, uint32 offset, uint32 length, uint32 source_mode, const CdlFILE *file_location);

/* room animation */
uint32 animation_state(uint32 index);
uint32 reset_room_animations(void);
uint32 restore_room_animations(uint32 object);
void finish_room_animation(uint32 index);
uint32 update_room_animations(void);
void reset_animation_component(uint32 index);
void set_animation_state(uint32 index, uint32 value);

/* room archive */
void change_room(uint32 object, uint32 action, uint32 mode);
uint32 reload_current_room(void);
void set_room_transition(uint32 value);
void enter_room(uint32 object, uint32 action, uint32 mode);
void load_script_room(uint32 selector, uint32 room, uint32 parameter);
uint32 reload_room_textures(void);

/* save */
sint32 load_game(void);
void write_debug_save(sint32 identifier);
void load_debug_save(sint32 identifier);
void save_game(void);

/* scripts */
void clear_scene_events(void);
void dispatch_contact_event(void);
void dispatch_scene_events(void);
void load_room_program(uint32 slot, const uint8 *source, uint32 bytes);
uint32 mark_room_visited(uint32 bit);
void initialize_party(void);
void run_room_script(uint32 object, uint32 mode);
sint32 index_room_macros(uint32 object);
uint32 room_animation_flag(uint32 object, uint32 index);

/* sound */
void bind_sequence_runtime(void);
void play_actor_footsteps(void);
void play_footstep(uint32 set, uint32 side);
void setup_reverb(void);
void init_sound(void);
void load_sound_bank(uint32 mode);
void set_party_footsteps(uint32 value);
sint32 select_floor_audio(sint32 index);
uint32 play_sound(uint32 mode);
uint32 stop_all_sounds(void);
uint32 close_sequence(sint16 sequence);
uint32 play_sound_at_volume(uint32 resource, uint32 volume);
void set_sound_volume(uint32 resource, uint32 volume);
uint32 stop_sound(uint32 resource);
void preview_music(sint32 track);
void preview_sound(sint32 resource);
void set_actor_footsteps(uint32 index, uint32 value);

/* textures */
uint32 slice_sprite(const GsSPRITE *source, GsSPRITE *target, uint32 u, uint32 v, uint32 width, uint32 height);
void enable_loading_sprite(void);
uint32 draw_countdown(void);
uint32 init_option_sprite(GsSPRITE *sprite, uint32 page_x, uint32 page_y, uint32 u, uint32 v, uint32 x, uint32 y, uint32 width, uint32 height, uint32 clut_x, uint32 clut_y);
uint32 load_font_textures(void);
uint32 upload_tim(uint32 index, const uint8 *tim, uint32 bytes);
uint32 restore_interface_textures(void);

/* tod */
void reset_action_queues(void);
uint32 current_action(uint32 index);
void append_action(uint32 object, uint32 action, uint32 enabled, uint32 x, uint32 y, uint32 z);
void set_next_action(uint32 object, uint32 action, uint32 enabled, uint32 x, uint32 y, uint32 z);
void start_action(uint32 object, uint32 action, uint32 enabled, uint32 x, uint32 y, uint32 z);
void loop_next_animation(uint32 object, uint32 action);
void loop_animation(uint32 object, uint32 action);
void queue_animation_pair(uint32 object, uint32 action0, uint32 action1);
void start_animation_pair(uint32 object, uint32 action0, uint32 action1);
void queue_animation_triple(uint32 object, uint32 action0, uint32 action1, uint32 final_action);
void start_animation_triple(uint32 object, uint32 action0, uint32 action1, uint32 final_action);
void loop_action(uint32 object, uint32 action, uint32 enabled, uint32 x, uint32 y, uint32 z);
void repeat_action(uint32 object, uint32 value);
void rewind_actions(uint32 object, uint32 step, uint32 match);
uint32 action_step_x(uint32 object);
uint32 action_step_y(uint32 object);
uint32 action_step_z(uint32 object);
void script_action(uint32 object, sint32 mode, uint32 action, uint32 x, uint32 y, uint32 z);
void reset_actor_actions(void);
void restore_actor_action(uint32 object, uint32 action);
uint32 loop_enemy_idle(uint32 *queued_action);
void clear_guest_bank_selection(void);
void print_animation_ranges(void);
void begin_room_animations(void);
void append_room_animation(const uint8 *data, uint32 size);
void finish_room_animations(void);
void load_base_animations(void);
void change_animation_bank(uint32 resource);
void select_guest_animations(sint32 resource);
void load_guest_animations(uint32 resource);
void reload_guest_animations(void);
uint32 step_animation_frames(uint32 object, uint32 sequence, uint32 *frame, uint32 steps);
void update_actor_animations(void);
uint32 get_actor_animation(uint32 object, uint32 *action, uint32 *frame);

/* world */
void set_default_lighting(void);
uint32 set_light_color(uint32 index, uint32 x, uint32 y, uint32 z);
void apply_bright_lighting(void);
uint32 set_party_floor(uint32 floor);
uint32 set_actor_display_height(uint32 actor, uint32 floor);
uint32 set_actor_floor(uint32 object, uint32 position);
sint32 load_room_world(const uint8 *room_header, uint32 length);
void apply_room_lighting(void);
uint32 set_light_direction(uint32 index, uint32 x, uint32 y, uint32 z);
void set_room_ambient(uint32 r, uint32 g, uint32 b);
uint32 set_room_fog(uint32 mode, uint32 depth, uint32 r, uint32 g, uint32 b);

#endif
