#include "functions.h"

static sint32 segments_cross(sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 left, sint32 top, sint32 right, sint32 bottom);
static sint32 segment_hits_rectangle(sint32 left, sint32 top, sint32 right, sint32 bottom, sint32 x0, sint32 z0, sint32 x1, sint32 z1);
static sint32 diameter_hits_segment(sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 left, sint32 top, sint32 right, sint32 bottom);
static sint32 circle_hits_segment(sint32 center_x, sint32 center_z, sint32 radius, sint32 x0, sint32 z0, sint32 x1, sint32 z1);
static uint32 circle_hits_diameter(uint32 x, uint32 z, uint32 radius, uint32 x0, uint32 z0, uint32 x1, uint32 z1);
static uint32 circle_hits_rectangle(uint32 x, uint32 z, uint32 radius, uint32 x0, uint32 z0, uint32 x1, uint32 z1);
static sint32 diameters_overlap(sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 left, sint32 top, sint32 right, sint32 bottom);
static sint32 diameter_hits_rectangle(sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 left, sint32 top, sint32 right, sint32 bottom);
static sint32 rectangles_share_corner(sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 left, sint32 top, sint32 right, sint32 bottom);

static void transform_point(const VECTOR *scale, sint32 *x, sint32 *y, sint32 *z)
{
    SVECTOR input = {0};
    VECTOR output;
    sint32 flags;
    input.vx = (sint16)((sint32)((uint32)*x * (uint32)scale->vx) >> 12);
    input.vy = (sint16)((sint32)((uint32)*y * (uint32)scale->vy) >> 12);
    input.vz = (sint16)((sint32)((uint32)*z * (uint32)scale->vz) >> 12);
    RotTrans(&input, &output, &flags);
    *x = output.vx;
    *y = output.vy;
    *z = output.vz;
}

static void transform_collision(sint32 index, sint32 *x0, sint32 *y0, sint32 *z0, sint32 *x1, sint32 *y1, sint32 *z1)
{
    sint32 parent;
    FUNCTION_MARKER(0x8001B6CC, "SLUS_004.64");
    if (!index)
        return;
    for (;;)
    {
        MATRIX rotation;
        MODEL *model;
        XASSERT(index > 0 && index < 64);
        model = &scene_models[index];
        SetTransMatrix(&model->coord.coord);
        RotMatrix(&model->rotation, &rotation);
        SetRotMatrix(&rotation);
        transform_point(&model->scale, x0, y0, z0);
        transform_point(&model->scale, x1, y1, z1);
        parent = world.objects[index].parent;
        if (!parent || parent >= (sint32)world.object_count)
            break;
        index = parent;
    }
}

ROOM_COLLISION collisions[100] = {
    {0xFFFFFFFF},
};

static uint32 segment_hits[32] = {0xFFFFFFFF};
uint32 actor_collision_base;

static uint32 collision_bounds(uint32 index, sint32 *x0, sint32 *z0, sint32 *x1, sint32 *z1)
{
    sint32 transform;
    sint32 first_x;
    sint32 first_y;
    sint32 first_z;
    sint32 second_x;
    sint32 second_y;
    sint32 second_z;
    FUNCTION_MARKER(0x8001BA90, "SLUS_004.64");
    transform = collisions[index].owner;
    if (!transform || transform >= (sint32)world.object_count)
    {
        *x0 = collisions[index].x0;
        *z0 = collisions[index].z0;
        *x1 = collisions[index].x1;
        *z1 = collisions[index].z1;
        return (uint32)*z1;
    }
    first_x = collisions[index].x0;
    first_y = 0;
    first_z = collisions[index].z0;
    second_x = collisions[index].x1;
    second_y = 0;
    second_z = collisions[index].z1;
    transform_collision(transform, &first_x, &first_y, &first_z, &second_x, &second_y, &second_z);
    *x0 = first_x;
    *z0 = first_z;
    *x1 = second_x;
    *z1 = second_z;
    return second_z;
}

static uint32 shifted_collision_bounds(uint32 index, sint32 *x0, sint32 *z0, sint32 *x1, sint32 *z1, uint32 offset_x, uint32 offset_z)
{
    uint32 result;
    sint32 transform, first_x, first_y, first_z, second_x, second_y, second_z;
    FUNCTION_MARKER(0x8001BC50, "SLUS_004.64");
    transform = collisions[index].owner;
    if (transform == 0 || transform >= (sint32)world.object_count)
    {
        *x0 = offset_x + collisions[index].x0;
        *z0 = offset_z + collisions[index].z0;
        *x1 = offset_x + collisions[index].x1;
        result = offset_z + collisions[index].z1;
    }
    else
    {
        first_x = offset_x + collisions[index].x0;
        first_y = 0;
        first_z = offset_z + collisions[index].z0;
        second_x = offset_x + collisions[index].x1;
        second_y = 0;
        second_z = offset_z + collisions[index].z1;
        transform_collision(transform, &first_x, &first_y, &first_z, &second_x, &second_y, &second_z);
        *x0 = first_x;
        *z0 = first_z;
        *x1 = second_x;
        result = second_z;
    }
    *z1 = result;
    return result;
}

uint32 probe_collision(sint32 x, sint32 z, sint32 radius, uint32 *event, uint32 *owner, uint32 *hit_index, uint32 ignored_index, uint32 ignored_owner)
{
    uint32 index;
    uint32 modes;
    uint32 kind;
    uint32 hit;
    sint32 x0;
    sint32 z0;
    sint32 x1;
    sint32 z1;
    FUNCTION_MARKER(0x8001BE34, "SLUS_004.64");
    if (progress.half_scale != 0)
        radius >>= 1;
    x >>= 7;
    z >>= 7;
    radius >>= 7;
    *event = 0;
    *owner = 0;
    index = 0;
    while (collisions[index].active != 0xFFFFFFFF)
    {
        if (index != ignored_index)
        {
            if ((collisions[index].owner != ignored_owner || ignored_owner == 0xFFFFFFFF) && collisions[index].enabled != 0)
            {
                modes = collisions[index].floor_mask;
                if (modes == 0 || (sint32)(modes & (uint32)1 << (world.current_floor & 31)) > 0)
                {
                    collision_bounds(index, &x0, &z0, &x1, &z1);
                    x0 >>= 7;
                    z0 >>= 7;
                    x1 >>= 7;
                    z1 >>= 7;
                    kind = collisions[index].kind;
                    if (kind == 1)
                        hit = circle_hits_diameter(x, z, radius, x0, z0, x1, z1);
                    else if (kind == 2)
                        hit = circle_hits_rectangle(x, z, radius, x0, z0, x1, z1);
                    else
                        hit = circle_hits_segment(x, z, radius, x0, z0, x1, z1);
                    if (hit == 1)
                    {
                        if (*event == 0 && collisions[index].active != 0)
                            *event = collisions[index].event;
                        if (collisions[index].enabled != 0)
                        {
                            *owner = collisions[index].owner;
                            *hit_index = index;
                            return 1;
                        }
                    }
                }
            }
        }
        ++index;
    }
    return 0;
}

uint32 probe_actor_collision(sint32 x, sint32 z, sint32 radius, uint32 *event, uint32 *owner, uint32 *hit_index, uint32 ignored_index, uint32 ignored_owner)
{
    uint32 index;
    uint32 modes;
    uint32 kind;
    uint32 hit;
    sint32 x0;
    sint32 z0;
    sint32 x1;
    sint32 z1;
    FUNCTION_MARKER(0x8001C194, "SLUS_004.64");
    if (progress.half_scale != 0)
        radius >>= 1;
    x >>= 7;
    z >>= 7;
    radius >>= 7;
    *event = 0;
    *owner = 0;
    index = actor_collision_base;
    while (collisions[index].active != 0xFFFFFFFF)
    {
        if (index != ignored_index)
        {
            if ((collisions[index].owner != ignored_owner || ignored_owner == 0xFFFFFFFF) && collisions[index].enabled != 0)
            {
                modes = collisions[index].floor_mask;
                if (modes == 0 || (sint32)(modes & (uint32)1 << (world.current_floor & 31)) > 0)
                {
                    collision_bounds(index, &x0, &z0, &x1, &z1);
                    x0 >>= 7;
                    z0 >>= 7;
                    x1 >>= 7;
                    z1 >>= 7;
                    kind = collisions[index].kind;
                    if (kind == 1)
                        hit = circle_hits_diameter(x, z, radius, x0, z0, x1, z1);
                    else if (kind == 2)
                        hit = circle_hits_rectangle(x, z, radius, x0, z0, x1, z1);
                    else
                        hit = circle_hits_segment(x, z, radius, x0, z0, x1, z1);
                    if (hit == 1)
                    {
                        if (*event == 0 && collisions[index].active != 0)
                            *event = collisions[index].event;
                        if (collisions[index].enabled != 0)
                        {
                            *owner = collisions[index].owner;
                            *hit_index = index;
                            return 1;
                        }
                    }
                }
            }
        }
        ++index;
    }
    return 0;
}

uint32 test_moved_collision(uint32 index, uint32 x, uint32 z, uint32 *owner, uint32 ignored_index, uint32 ignored_owner)
{
    sint32 x0, z0, x1, z1, left, top, right, bottom, hit;
    uint32 kind, candidate_kind, scan = 0, modes;
    FUNCTION_MARKER(0x8001C510, "SLUS_004.64");
    shifted_collision_bounds(index, &x0, &z0, &x1, &z1, x, z);
    x0 >>= 7;
    z0 >>= 7;
    x1 >>= 7;
    z1 >>= 7;
    kind = collisions[index].kind;
    while (collisions[scan].active != 0xFFFFFFFF)
    {
        if (scan == ignored_index || scan == index)
            goto next_candidate;
        if (collisions[scan].enabled == 0)
            goto next_candidate;
        if (collisions[scan].owner == ignored_owner && ignored_owner != 0xFFFFFFFF)
            goto next_candidate;
        modes = collisions[scan].floor_mask;
        if (modes != 0 && (sint32)(modes & (uint32)1 << (world.current_floor & 31)) <= 0)
            goto next_candidate;
        collision_bounds(scan, &left, &top, &right, &bottom);
        left >>= 7;
        top >>= 7;
        right >>= 7;
        bottom >>= 7;
        *owner = scan;
        if (kind > 2)
            goto next_candidate;
        candidate_kind = collisions[scan].kind;
        if (candidate_kind > 2)
            goto next_candidate;
        if (kind == 0)
        {
            if (candidate_kind == 0)
                hit = segments_cross(x0, z0, x1, z1, left, top, right, bottom);
            else if (candidate_kind == 1)
                hit = diameter_hits_segment(x0, z0, x1, z1, left, top, right, bottom);
            else
                hit = segment_hits_rectangle(left, top, right, bottom, x0, z0, x1, z1);
        }
        else if (kind == 1)
        {
            if (candidate_kind == 0)
                hit = diameter_hits_segment(x0, z0, x1, z1, left, top, right, bottom);
            else if (candidate_kind == 1)
                hit = diameters_overlap(x0, z0, x1, z1, left, top, right, bottom);
            else
                hit = diameter_hits_rectangle(x0, z0, x1, z1, left, top, right, bottom);
        }
        else
        {
            if (candidate_kind == 0)
                hit = segment_hits_rectangle(x0, z0, x1, z1, left, top, right, bottom);
            else if (candidate_kind == 1)
                hit = diameter_hits_rectangle(left, top, right, bottom, x0, z0, x1, z1);
            else
                hit = rectangles_share_corner(x0, z0, x1, z1, left, top, right, bottom);
        }
        if (hit != 0)
            return 1;
    next_candidate:
        ++scan;
    }
    *owner = 0;
    return 0;
}

sint32 segment_blocked(uint32 x0, uint32 z0, uint32 x1, uint32 z1)
{
    sint32 start_x;
    sint32 start_z;
    sint32 end_x;
    sint32 end_z;
    sint32 left;
    sint32 top;
    sint32 right;
    sint32 bottom;
    uint32 index;
    uint32 excluded;
    uint32 mask;
    sint32 type;
    sint32 hit;
    FUNCTION_MARKER(0x8001CB14, "SLUS_004.64");
    start_x = (sint32)x0 >> 7;
    start_z = (sint32)z0 >> 7;
    end_x = (sint32)x1 >> 7;
    end_z = (sint32)z1 >> 7;
    if (collisions[0].active == 0xFFFFFFFF)
        return 0;
    index = 0;
    do
    {
        if (!collisions[index].active || !collisions[index].enabled)
            goto next_region;
        excluded = actor_collision_base;
        excluded += script_save.info[INFO_ACTOR] - 1;
        if (index == excluded)
            goto next_region;
        mask = collisions[index].floor_mask;
        if (mask && (sint32)((uint32)1 << (world.current_floor & 31) & mask) <= 0)
            goto next_region;
        collision_bounds(index, &left, &top, &right, &bottom);
        left >>= 7;
        top >>= 7;
        right >>= 7;
        bottom >>= 7;
        type = collisions[index].kind;
        if (type == 0)
            hit = segments_cross(start_x, start_z, end_x, end_z, left, top, right, bottom);
        else if (type == 1)
            hit = diameter_hits_segment(start_x, start_z, end_x, end_z, left, top, right, bottom);
        else if (type == 2)
            hit = segment_hits_rectangle(left, top, right, bottom, start_x, start_z, end_x, end_z);
        else
            goto next_region;
        if (hit)
            return 1;
    next_region:
        ++index;
    } while (collisions[index].active != 0xFFFFFFFF);
    return 0;
}

void collect_segment_hits(sint32 x0, sint32 z0, sint32 x1, sint32 z1)
{
    uint32 index = 0, count = 0, modes, kind;
    sint32 left, top, right, bottom, hit;
    FUNCTION_MARKER(0x8001CDC4, "SLUS_004.64");
    x0 >>= 7;
    z0 >>= 7;
    x1 >>= 7;
    z1 >>= 7;
    while (collisions[index].active != 0xFFFFFFFF)
    {
        if (collisions[index].owner != script_save.info[INFO_ACTOR] && collisions[index].enabled != 0)
        {
            modes = collisions[index].floor_mask;
            if (modes == 0 || (sint32)(modes & (uint32)1 << (world.current_floor & 31)) > 0)
            {
                collision_bounds(index, &left, &top, &right, &bottom);
                left >>= 7;
                top >>= 7;
                right >>= 7;
                bottom >>= 7;
                kind = collisions[index].kind;
                hit = 0;
                if (kind == 1)
                    hit = diameter_hits_segment(x0, z0, x1, z1, left, top, right, bottom);
                else if (kind == 2)
                    hit = segment_hits_rectangle(left, top, right, bottom, x0, z0, x1, z1);
                if (hit != 0)
                {
                    segment_hits[count] = index;
                    ++count;
                }
                if (count >= 31)
                {
                    segment_hits[count] = 0xFFFFFFFF;
                    return;
                }
            }
        }
        ++index;
    }
    segment_hits[count] = 0xFFFFFFFF;
}

uint32 segment_hit_contains(uint32 collision)
{
    uint32 index, value;
    FUNCTION_MARKER(0x8001D064, "SLUS_004.64");
    for (index = 0; index < 32; ++index)
    {
        value = segment_hits[index];
        if (value == 0xFFFFFFFF)
            return 0;
        if (value == collision)
            return 1;
    }
    return 0;
}

uint32 find_collision_event(uint32 x, uint32 z, uint32 radius, uint32 *hit, sint32 *out_value, sint32 *out_index, sint32 excluded)
{
    uint32 index;
    uint32 mask;
    uint32 mode;
    uint32 result;
    uint32 value;
    uint32 selected;
    sint32 x0;
    sint32 z0;
    sint32 x1;
    sint32 z1;
    FUNCTION_MARKER(0x8001D594, "SLUS_004.64");
    if (progress.half_scale)
        radius = (sint32)radius >> 1;
    x = (sint32)x >> 7;
    z = (sint32)z >> 7;
    radius = (sint32)radius >> 7;
    *hit = 0;
    *out_value = 0;
    if (collisions[0].active == 0xFFFFFFFF)
        return 0;
    index = 0;
    for (;;)
    {
        if (index != (uint32)excluded)
        {
            mask = collisions[index].floor_mask;
            selected = 1;
            if (mask)
            {
                selected = (sint32)(mask & (uint32)1 << (world.current_floor & 31)) > 0;
            }
            if (selected)
            {
                collision_bounds(index, &x0, &z0, &x1, &z1);
                x0 >>= 7;
                z0 >>= 7;
                x1 >>= 7;
                z1 >>= 7;
                mode = collisions[index].kind;
                if (mode == 1)
                    result = circle_hits_diameter(x, z, radius, x0, z0, x1, z1);
                else if (mode == 2)
                    result = circle_hits_rectangle(x, z, radius, x0, z0, x1, z1);
                else
                    result = circle_hits_segment((sint32)x, (sint32)z, (sint32)radius, x0, z0, x1, z1);
                if (result == 1)
                {
                    value = collisions[index].event;
                    if (value && collisions[index].active)
                    {
                        if (!*hit)
                            *hit = value;
                        value = collisions[index].owner;
                        *out_value = value;
                        *out_index = index;
                        return 1;
                    }
                }
            }
        }
        ++index;
        if (collisions[index].active == 0xFFFFFFFF)
            return 0;
    }
}

static uint32 count_collision_regions(void)
{
    uint32 index;
    FUNCTION_MARKER(0x80023BC0, "SLUS_004.64");
    index = 0;
    if (collisions[0].active != 0xFFFFFFFF)
    {
        index = 1;
        while (collisions[index].active != 0xFFFFFFFF)
        {
            ++index;
        }
    }
    return index;
}

sint32 append_actor_collisions(void)
{
    uint32 index;
    uint32 end;
    uint32 mask;
    uint32 count;
    FUNCTION_MARKER(0x80023C18, "SLUS_004.64");
    index = count_collision_regions();
    XASSERT(index < 96);
    actor_collision_base = index;
    if ((sint32)index < (sint32)(index + 4))
    {
        mask = (uint32)1 << (world.current_floor & 31);
        end = actor_collision_base + 4;
        do
        {
            collisions[index].active = 0;
            collisions[index].kind = 2;
            collisions[index].x0 = -400;
            collisions[index].z0 = 0;
            collisions[index].x1 = 400;
            collisions[index].z1 = 0;
            collisions[index].event = 0;
            collisions[index].reserved = 0;
            collisions[index].owner = 0;
            collisions[index].enabled = 0;
            collisions[index].floor_mask = mask;
            count = world.collision_count;
            ++index;
            world.collision_count = count + 1;
        } while ((sint32)index < (sint32)end);
    }
    end = actor_collision_base + 4;
    collisions[end].active = 0xFFFFFFFF;
    return -1;
}

uint32 actor_collision_index(uint32 object)
{
    FUNCTION_MARKER(0x80023D88, "SLUS_004.64");
    return object + actor_collision_base - 1;
}

sint32 sync_actor_collision(sint32 index, sint32 mode)
{
    uint32 slot;
    uint32 value;
    uint32 shift;
    FUNCTION_MARKER(0x80023D9C, "SLUS_004.64");
    slot = index + actor_collision_base - 1;
    XASSERT(slot < 100);
    collisions[slot].x0 = (uint32)scene_models[index].coord.coord.t[0] - 400;
    collisions[slot].z0 = (uint32)scene_models[index].coord.coord.t[2] - 400;
    collisions[slot].x1 = (uint32)scene_models[index].coord.coord.t[0] + 400;
    value = scene_models[index].coord.coord.t[2];
    shift = world.current_floor;
    collisions[slot].z1 = value + 400;
    /* MIPS variable shifts use only the low five bits */
    collisions[slot].floor_mask = (uint32)1 << (shift & 31);
    value = actor_first_part[index];
    collisions[slot].enabled = mode & value;
    return (sint32)value;
}

uint32 set_actor_collision(uint32 object, uint32 enabled)
{
    uint32 slot;
    uint32 value;
    uint32 mode;
    FUNCTION_MARKER(0x80023EC8, "SLUS_004.64");
    slot = object + actor_collision_base - 1;
    XASSERT(slot < 100);
    value = (uint32)scene_models[object].coord.coord.t[0] - 400;
    collisions[slot].x0 = value;
    value = (uint32)scene_models[object].coord.coord.t[2] - 400;
    collisions[slot].z0 = value;
    value = (uint32)scene_models[object].coord.coord.t[0] + 400;
    collisions[slot].x1 = value;
    mode = world.current_floor;
    value = scene_models[object].coord.coord.t[2];
    collisions[slot].enabled = enabled;
    collisions[slot].z1 = value + 400;
    value = (uint32)1 << (mode & 31);
    collisions[slot].floor_mask = value;
    return value;
}

uint32 set_actor_collision_mask(uint32 object, uint32 enabled)
{
    uint32 shift;
    uint32 slot;
    uint32 value;
    FUNCTION_MARKER(0x80023FD8, "SLUS_004.64");
    shift = world.current_floor;
    slot = object + actor_collision_base - 1;
    XASSERT(slot < 100);
    collisions[slot].floor_mask = (uint32)1 << (shift & 31);
    value = actor_first_part[object];
    collisions[slot].enabled = enabled & value;
    return value;
}

uint32 sync_actor_collisions(sint32 mode)
{
    sint32 index;
    FUNCTION_MARKER(0x80024048, "SLUS_004.64");
    for (index = 1; index < 5; ++index)
    {
        sync_actor_collision(index, mode);
    }
    return 0;
}

sint32 geometry_divide(uint32 numerator, uint32 denominator)
{
    if (!denominator)
    {
        trap(7);
        abort();
    }
    if (denominator == 0xFFFFFFFF && numerator == 0x80000000)
    {
        trap(6);
        abort();
    }
    return (sint32)numerator / (sint32)denominator;
}

uint32 collision_distance_xz(uint32 x0, uint32 z0, uint32 x1, uint32 z1)
{
    uint32 dx;
    uint32 dz;
    uint32 square;
    FUNCTION_MARKER(0x80036858, "SLUS_004.64");
    dx = x1 - x0;
    dz = z1 - z0;
    square = dx * dx + dz * dz;
    if ((sint32)square <= 0)
        return 0;
    return SquareRoot0((sint32)square);
}

static sint32 intersect_segments(sint32 *out_x, sint32 *out_z, sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 x2, sint32 z2, sint32 x3, sint32 z3)
{
    uint32 dx1;
    uint32 dz1;
    uint32 dx2;
    uint32 dz2;
    uint32 dz1_dx2;
    uint32 dz2_dx1;
    uint32 denominator;
    sint32 min_x0;
    sint32 max_x0;
    sint32 min_z0;
    sint32 max_z0;
    sint32 min_x1;
    sint32 max_x1;
    sint32 min_z1;
    sint32 max_z1;
    sint32 intersect_x;
    sint32 intersect_z;
    FUNCTION_MARKER(0x8003749C, "SLUS_004.64");
    dz1 = z1 - (uint32)z0;
    dx2 = x3 - (uint32)x2;
    dz1_dx2 = dz1 * dx2;
    dx1 = x1 - (uint32)x0;
    dz2 = z3 - (uint32)z2;
    dz2_dx1 = dz2 * dx1;
    denominator = dz1_dx2 - dz2_dx1;
    min_x0 = x0 < x1 ? x0 : x1;
    max_x0 = x0 < x1 ? x1 : x0;
    min_z0 = z0 < z1 ? z0 : z1;
    max_z0 = z0 < z1 ? z1 : z0;
    min_x1 = x2 < x3 ? x2 : x3;
    max_x1 = x2 < x3 ? x3 : x2;
    min_z1 = z2 < z3 ? z2 : z3;
    max_z1 = z2 < z3 ? z3 : z2;
    if (!denominator)
    {
        if ((z0 * dx1 - dz1 * x0 - z2 * dx1) * dx2 + dz2_dx1 * x2 != 0)
            return 0;
        *out_x = (sint32)((uint32)x0 + (uint32)x1 + (uint32)x2 + (uint32)x3) >> 2;
        *out_z = (sint32)((uint32)z0 + (uint32)z1 + (uint32)z2 + (uint32)z3) >> 2;
        return (min_x1 >= min_x0 && min_x1 <= max_x0 || max_x1 >= min_x0 && max_x1 <= max_x0) && (min_z1 >= min_z0 && min_z1 <= max_z0 || max_z1 >= min_z0 && max_z1 <= max_z0);
    }
    intersect_x = geometry_divide(dx1 * dx2 * z2 - dz2_dx1 * x2 - dx1 * dx2 * z0 + dz1_dx2 * x0, denominator);
    intersect_z = geometry_divide(dz1 * dz2 * x0 - dz2_dx1 * z0 + dz1_dx2 * z2 - dz1 * dz2 * x2, denominator);
    *out_x = intersect_x;
    *out_z = intersect_z;
    if (*out_x < min_x0 || *out_x > max_x0 || *out_z < min_z0 || *out_z > max_z0 || *out_x < min_x1 || *out_x > max_x1)
        return 0;
    return *out_z >= min_z1 && *out_z <= max_z1;
}

static sint32 segments_cross(sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 left, sint32 top, sint32 right, sint32 bottom)
{
    sint32 intersect_x;
    sint32 intersect_z;
    FUNCTION_MARKER(0x80036CA0, "SLUS_004.64");
    return intersect_segments(&intersect_x, &intersect_z, x0, z0, x1, z1, left, top, right, bottom) == 1;
}

static sint32 segment_hits_rectangle(sint32 left, sint32 top, sint32 right, sint32 bottom, sint32 x0, sint32 z0, sint32 x1, sint32 z1)
{
    sint32 min_x;
    sint32 max_x;
    sint32 min_z;
    sint32 max_z;
    sint32 intersect_x;
    sint32 intersect_z;
    FUNCTION_MARKER(0x80036A84, "SLUS_004.64");
    min_x = left < right ? left : right;
    max_x = left < right ? right : left;
    min_z = top < bottom ? top : bottom;
    max_z = top < bottom ? bottom : top;
    if (intersect_segments(&intersect_x, &intersect_z, x0, z0, x1, z1, left, top, right, top) ||

        intersect_segments(&intersect_x, &intersect_z, x0, z0, x1, z1, right, top, right, bottom) ||

        intersect_segments(&intersect_x, &intersect_z, x0, z0, x1, z1, right, bottom, left, bottom) ||

        intersect_segments(&intersect_x, &intersect_z, x0, z0, x1, z1, left, bottom, left, top) ||

        x0 >= min_x && x0 <= max_x && z0 >= min_z && z0 <= max_z)
        return 1;
    return x1 >= min_x && x1 <= max_x && z1 >= min_z && z1 <= max_z;
}

static sint32 diameter_hits_segment(sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 left, sint32 top, sint32 right, sint32 bottom)
{
    uint32 length;
    FUNCTION_MARKER(0x80036D00, "SLUS_004.64");
    length = collision_distance_xz(x0, z0, x1, z1);
    return circle_hits_segment((sint32)((uint32)x0 + (uint32)x1) >> 1, (sint32)((uint32)z0 + (uint32)z1) >> 1, (sint32)length >> 1, left, top, right, bottom) != 0;
}

static sint32 circle_hits_segment(sint32 center_x, sint32 center_z, sint32 radius, sint32 x0, sint32 z0, sint32 x1, sint32 z1)
{
    uint32 dx;
    uint32 dz;
    uint32 reverse_dx;
    uint32 z_square;
    uint32 x_product;
    uint32 denominator;
    uint32 cross;
    sint32 projection_x;
    sint32 projection_z;
    FUNCTION_MARKER(0x80036EEC, "SLUS_004.64");
    if (radius >= (sint32)collision_distance_xz(center_x, center_z, x0, z0) || radius >= (sint32)collision_distance_xz(center_x, center_z, x1, z1))
        return 1;
    dz = z1 - (uint32)z0;
    z_square = dz * dz;
    dx = x1 - (uint32)x0;
    reverse_dx = 0 - dx;
    x_product = reverse_dx * dx;
    denominator = z_square - x_product;
    if (!denominator)
        return 0;
    cross = dx * dz;
    projection_x = geometry_divide(cross * center_z - x_product * center_x - cross * z0 + z_square * x0, denominator);
    cross = dz * reverse_dx;
    projection_z = geometry_divide(cross * x0 - x_product * z0 + z_square * center_z - cross * center_x, denominator);
    if (radius < (sint32)collision_distance_xz(center_x, center_z, projection_x, projection_z) || projection_x < (x0 < x1 ? x0 : x1) || projection_x > (x0 < x1 ? x1 : x0))
        return 0;
    return projection_z >= (z0 < z1 ? z0 : z1) && projection_z <= (z0 < z1 ? z1 : z0);
}

static uint32 circle_hits_diameter(uint32 x, uint32 z, uint32 radius, uint32 x0, uint32 z0, uint32 x1, uint32 z1)
{
    uint32 midpoint_x;
    uint32 midpoint_z;
    uint32 half_length;
    FUNCTION_MARKER(0x8003716C, "SLUS_004.64");
    midpoint_x = (sint32)(x0 + x1) >> 1;
    midpoint_z = (sint32)(z0 + z1) >> 1;
    half_length = collision_distance_xz(midpoint_x, midpoint_z, x1, z1);
    return (sint32)(half_length + radius) >= (sint32)collision_distance_xz(x, z, midpoint_x, midpoint_z);
}

static uint32 circle_hits_rectangle(uint32 x, uint32 z, uint32 radius, uint32 x0, uint32 z0, uint32 x1, uint32 z1)
{
    sint32 left;
    sint32 right;
    sint32 top;
    sint32 bottom;
    sint32 center_x;
    sint32 center_z;
    sint32 lower_x;
    sint32 upper_x;
    sint32 lower_z;
    sint32 upper_z;
    FUNCTION_MARKER(0x80037200, "SLUS_004.64");
    center_x = x;
    center_z = z;
    left = (sint32)x0 < (sint32)x1 ? (sint32)x0 : (sint32)x1;
    right = (sint32)x0 < (sint32)x1 ? (sint32)x1 : (sint32)x0;
    top = (sint32)z0 < (sint32)z1 ? (sint32)z0 : (sint32)z1;
    bottom = (sint32)z0 < (sint32)z1 ? (sint32)z1 : (sint32)z0;
    if (center_x >= left && center_x <= right && center_z >= top && center_z <= bottom)
        return 1;
    lower_x = x - radius;
    upper_x = x + radius;
    lower_z = z - radius;
    upper_z = z + radius;
    if (lower_x < left && upper_x < left || lower_x > right && upper_x > right || lower_z < top && upper_z < top || lower_z > bottom && upper_z > bottom)
        return 0;
    if ((sint32)collision_distance_xz(x, z, x0, z0) < (sint32)radius ||

        (sint32)collision_distance_xz(x, z, x0, z1) < (sint32)radius ||

        (sint32)collision_distance_xz(x, z, x1, z1) < (sint32)radius ||

        (sint32)collision_distance_xz(x, z, x1, z0) < (sint32)radius)
        return 1;
    if (center_x >= left && center_x <= right)
    {
        if (center_z < top && upper_z >= top || center_z > bottom && lower_z <= bottom)
            return 1;
    }
    if (center_z < top || center_z > bottom)
        return 0;
    if (center_x < left && upper_x >= left)
        return 1;
    return center_x > right && lower_x <= right;
}

static sint32 diameters_overlap(sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 left, sint32 top, sint32 right, sint32 bottom)
{
    uint32 diameter;
    FUNCTION_MARKER(0x80036DA4, "SLUS_004.64");
    diameter = collision_distance_xz(x0, z0, x1, z1);
    return circle_hits_diameter(((uint32)((sint32)((uint32)x0 + (uint32)x1) >> 1)), ((uint32)((sint32)((uint32)z0 + (uint32)z1) >> 1)), ((uint32)((sint32)diameter >> 1)), left, top, right, bottom) != 0;
}

static sint32 diameter_hits_rectangle(sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 left, sint32 top, sint32 right, sint32 bottom)
{
    uint32 diameter;
    FUNCTION_MARKER(0x80036E48, "SLUS_004.64");
    diameter = collision_distance_xz(x0, z0, x1, z1);
    return circle_hits_rectangle(((uint32)((sint32)((uint32)x0 + (uint32)x1) >> 1)), ((uint32)((sint32)((uint32)z0 + (uint32)z1) >> 1)), ((uint32)((sint32)diameter >> 1)), left, top, right, bottom) != 0;
}

static sint32 rectangles_share_corner(sint32 x0, sint32 z0, sint32 x1, sint32 z1, sint32 left, sint32 top, sint32 right, sint32 bottom)
{
    sint32 first_left, first_right, first_top, first_bottom;
    sint32 second_left, second_right, second_top, second_bottom;
    FUNCTION_MARKER(0x800368AC, "SLUS_004.64");
    first_left = x1 < x0 ? x1 : x0;
    first_right = x1 < x0 ? x0 : x1;
    first_top = z1 < z0 ? z1 : z0;
    first_bottom = z1 < z0 ? z0 : z1;
    second_left = right < left ? right : left;
    second_right = right < left ? left : right;
    second_top = bottom < top ? bottom : top;
    second_bottom = bottom < top ? top : bottom;
    if (second_left >= first_left && first_right >= second_left && second_top >= first_top && first_bottom >= second_top ||

        second_right >= first_left && first_right >= second_right && second_bottom >= first_top && first_bottom >= second_bottom ||

        second_left >= first_left && first_right >= second_left && second_bottom >= first_top && first_bottom >= second_bottom ||

        second_right >= first_left && first_right >= second_right && second_top >= first_top && first_bottom >= second_top ||

        first_left >= second_left && second_right >= first_left && first_top >= second_top && second_bottom >= first_top ||

        first_right >= second_left && second_right >= first_right && first_bottom >= second_top && second_bottom >= first_bottom ||

        first_left >= second_left && second_right >= first_left && first_bottom >= second_top && second_bottom >= first_bottom ||

        first_right >= second_left && second_right >= first_right && first_top >= second_top && second_bottom >= first_top)
        return 1;
    return 0;
}
