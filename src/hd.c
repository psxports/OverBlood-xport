#include "hd.h"
#include "psx_gpu.h"
#include "vid.h"
#include "vid_psx_sampling.h"
#include <math.h>

enum
{
    HD_PARTS = 64,
    HD_PASSES = 6,
    HD_UI_LIMIT = 1024
};

typedef struct HD_POSE
{
    QUATF rotation;
    float scale[3], position[3];
} HD_POSE;

typedef struct HD_OBJECT
{
    const GsNativeModel *mesh;
    HD_POSE pose;
    uint32 flags;
    const GsCOORDINATE2 *parent;
} HD_OBJECT;

typedef struct HD_VIEW
{
    HD_POSE camera;
    float projection;
    float lighting[7][4];
    float fog[4];
    const GsCOORDINATE2 *parent;
    uint32 mode;
} HD_VIEW;

typedef struct HD_FRAME
{
    HD_OBJECT objects[HD_GROUPS][HD_PARTS];
    HD_VIEW views[2];
    uint32 counts[HD_GROUPS];
} HD_FRAME;

typedef struct HD_BATCH
{
    VID_GEOMETRY *mesh;
    VID_INDEX *indices;
    const GsNativeModel *parts[HD_PARTS];
    uint32 start[HD_PASSES + 1];
    uint32 offset[HD_PARTS + 1][HD_PASSES];
    uint32 *source_indices;
    uint64 visible;
} HD_BATCH;

typedef struct HD_UI
{
    GsSPRITE sprite;
    uint32 priority, textured, simple, anchor;
} HD_UI;

static HD_FRAME frames[2];
static HD_FRAME *current = frames, *previous = frames + 1;
static HD_BATCH batches[HD_GROUPS];
static HD_UI ui[HD_UI_LIMIT];
static uint32 uploaded_rows[GPU_VRAM_HEIGHT];
static uint32 uploaded;
static const GsNativeOT *frozen;
static uint32 fade = 128;
static uint32 ui_count, capturing, active, history, version;
static VID_TEXTURE *vram, *transforms;
static VID_SHADER *shader;
static VID_MATERIAL *materials[2][HD_PASSES];
static VID_GEOMETRY *overlay;

static float mix_value(float a, float b, float t)
{
    return a + (b - a) * t;
}

static void split_pose(const MATRIXF *matrix, HD_POSE *pose)
{
    MATRIXF rotation = *matrix;
    for (uint32 i = 0; i < 3; ++i)
    {
        float *row = rotation.m[i];
        float length = sqrtf(row[0] * row[0] + row[1] * row[1] + row[2] * row[2]);
        pose->scale[i] = length;
        pose->position[i] = matrix->t[i];
        for (uint32 j = 0; j < 3; ++j)
        {
            row[j] = length > 0.00001f ? row[j] / length : (float)(i == j);
        }
    }
    MatrixQuatf(&rotation, &pose->rotation);
}

static void interpolate(const HD_POSE *a, const HD_POSE *b, float phase, MATRIXF *matrix)
{
    QUATF rotation;
    SlerpQuatf(&a->rotation, &b->rotation, phase, &rotation);
    QuatMatrixf(&rotation, matrix);
    for (uint32 i = 0; i < 3; ++i)
    {
        float scale = mix_value(a->scale[i], b->scale[i], phase);
        matrix->t[i] = mix_value(a->position[i], b->position[i], phase);
        for (uint32 j = 0; j < 3; ++j)
        {
            matrix->m[i][j] *= scale;
        }
    }
}

static void world_matrix(const GsCOORDINATE2 *coord, MATRIXF *matrix)
{
    IdentityMatrixf(matrix);
    uint32 depth = 0;
    for (; coord; coord = coord->super)
    {
        if (++depth > HD_PARTS + 35)
            abort();
        MATRIXF local, result;
        for (uint32 i = 0; i < 3; ++i)
        {
            local.t[i] = (float)coord->coord.t[i];
            for (uint32 j = 0; j < 3; ++j)
            {
                local.m[i][j] = coord->coord.m[i][j] / 4096.0f;
            }
        }
        CompMatrixf(&local, matrix, &result);
        *matrix = result;
    }
}

static void capture_view(HD_VIEW *view, const GsNativeRefView *source, uint32 item)
{
    MATRIXF parent, rotation, local, camera;
    const uint32 *v = source->coordinates;
    float dx = (float)(sint32)v[3] - (float)(sint32)v[0];
    float dy = (float)(sint32)v[4] - (float)(sint32)v[1];
    float dz = (float)(sint32)v[5] - (float)(sint32)v[2];
    float horizontal = sqrtf(dx * dx + dz * dz);
    float pitch = horizontal || dy ? atan2f(dy, horizontal) : 0;
    float yaw = horizontal ? atan2f(dx, dz) : 0;
    float roll = (sint32)source->roll * (RAD12 / 360.0f);
    float cp = cosf(pitch), sp = sinf(pitch), cy = cosf(yaw), sy = sinf(yaw);
    float cr = cosf(roll), sr = sinf(roll);
    IdentityMatrixf(&rotation);
    rotation.m[0][0] = cr * cy - sr * sp * sy;
    rotation.m[0][1] = sr * cp;
    rotation.m[0][2] = -cr * sy - sr * sp * cy;
    rotation.m[1][0] = -sr * cy - cr * sp * sy;
    rotation.m[1][1] = cr * cp;
    rotation.m[1][2] = sr * sy - cr * sp * cy;
    rotation.m[2][0] = sy * cp;
    rotation.m[2][1] = sp;
    rotation.m[2][2] = cy * cp;
    TransposeMatrixf(&rotation, &local);
    for (uint32 i = 0; i < 3; ++i)
    {
        local.t[i] = (float)(sint32)v[i];
    }
    world_matrix(source->super, &parent);
    CompMatrixf(&parent, &local, &camera);
    split_pose(&camera, &view->camera);
    view->parent = source->super;
    view->mode = progress.camera_mode;
    view->projection = projection_distance;
    static const float defaults[3][4] = {
        {-180, 100, -255, 100},
        {255,  -50, 230,  100},
        {-50,  50,  50,   144},
    };
    for (uint32 i = 0; i < 3; ++i)
    {
        const uint32 *light = world.lights[i];
        float *d = view->lighting[i];
        float length = 0;
        for (uint32 j = 0; j < 3; ++j)
        {
            d[j] = item ? defaults[i][j] : (float)(sint32)light[j + 1];
            length += d[j] * d[j];
            view->lighting[i + 3][j] = (item ? defaults[i][3] : light[0] ? (float)(uint8)light[j + 4] : 0) / 255.0f;
        }
        if (length)
        {
            for (uint32 j = 0; j < 3; ++j)
            {
                d[j] /= -sqrtf(length);
            }
        }
        view->lighting[6][i] = (item ? 900.0f : (float)world.ambient[i]) / 4096.0f;
        view->fog[i] = (uint8)world.fog_color[i] / 255.0f;
    }
    view->fog[3] = !item && world.fog_mode ? (float)(sint16)world.fog_depth : 0;
    view->lighting[6][3] = progress.half_scale ? 4.0f : 1.0f;
}

void hd_reset(void)
{
    history = 0;
}

sint32 hd_selected(void)
{
    return active;
}

void hd_freeze(const GsNativeOT *table)
{
    frozen = table;
}

static void select_renderer(void)
{
    if (active != !!xport_hd)
    {
        active = !!xport_hd;
        init_frame_clock();
    }
    gpu_set_raster(!active);
}

static void begin_frame(void)
{
    frozen = NULL;
    HD_FRAME *next = previous;
    previous = current;
    current = next;
    memset(current, 0, sizeof(*current));
    fade = 128;
    ui_count = 0;
    capturing = 1;
    select_renderer();
}

void hd_begin_scene(void)
{
    begin_frame();
    capture_view(&current->views[0], &scene_view, 0);
}

void hd_capture(uint32 group, uint32 part, const MODEL *model)
{
    MATRIXF world_pose;
    // match OG visibility of the paired light shafts under the three R0001 fixtures
    if (group == HD_ROOM && script_save.info[INFO_ROOM] == 1)
    {
        uint32 parent = world.objects[part].parent;
        if (parent == 22 || parent == 25 || parent == 28)
            return;
    }
    HD_OBJECT *object = &current->objects[group][part];
    if (group >= HD_ITEM)
        capture_view(&current->views[1], &item_view, 1);
    world_matrix(&model->coord, &world_pose);
    split_pose(&world_pose, &object->pose);
    object->mesh = &model->mesh;
    object->flags = model->flags;
    object->parent = model->coord.super;
    if (current->counts[group] <= part)
        current->counts[group] = part + 1;
}

void hd_finish_scene(void)
{
    capturing = 0;
    if (history < 2)
        ++history;
    if (current->views[0].parent != previous->views[0].parent || current->views[0].mode != previous->views[0].mode || frame_clock.paused)
        history = 1;
}

static void clear_batch(HD_BATCH *batch)
{
    if (batch->mesh)
        vid_mesh_free(batch->mesh);
    if (batch->indices)
        vid_index_free(batch->indices);
    free(batch->source_indices);
    memset(batch, 0, sizeof(*batch));
}

void hd_release(void)
{
    for (uint32 i = 0; i < HD_GROUPS; ++i)
    {
        clear_batch(&batches[i]);
    }
    history = 0;
    frozen = NULL;
    memset(frames, 0, sizeof(frames));
    ui_count = 0;
}

static void shutdown_hd(void)
{
    hd_release();
    if (overlay)
        vid_mesh_free(overlay);
    for (uint32 i = 0; i < 2; ++i)
    {
        for (uint32 j = 0; j < HD_PASSES; ++j)
        {
            if (materials[i][j])
                vid_mat_free(materials[i][j]);
        }
    }
    if (shader)
        vid_shader_free(shader);
    if (transforms)
        vid_tex_free(transforms);
    if (vram)
        vid_tex_free(vram);
}

static uint16 half_word(const uint8 *p)
{
    return (uint16)(p[0] | p[1] << 8);
}

static uint32 polygon_size(uint32 code)
{
    uint32 count = code & 8 ? 4 : 3;
    uint32 bytes = 4 + ((code & 4) ? count * 4 : 0);
    if (code & 1)
        bytes += (code & 16 ? count : 1) * 4 + 2 * count;
    else
        bytes += (code & 4 ? 0 : 4) + (code & 16 ? 4 * count : 2 + 2 * count);
    return (bytes + 3) & ~3u;
}

static uint32 polygon_pass(const uint8 *p, uint32 flags)
{
    if (!(p[3] & 2) && !(flags & 0x40000000))
        return 0;
    uint32 blend = p[3] & 4 ? half_word(p + 10) >> 5 : flags >> 28;
    return 1 + (blend & 3);
}

static void decode_polygon(VID_VERTEX16 *vertices, const GsNativeModel *model, const uint8 *p, uint32 part, uint32 pass)
{
    uint32 code = p[3], count = code & 8 ? 4 : 3;
    uint32 textured = code & 4, unlit = code & 1, smooth = code & 16;
    const uint8 *colors = p + 4 + (textured ? count * 4 : 0);
    const uint8 *indices = colors + (unlit && smooth ? 4 * count : unlit || !textured ? 4 : 0);
    uint32 min_u = 255, min_v = 255, max_u = 0, max_v = 0;
    for (uint32 i = 0; i < count; ++i)
    {
        VID_VERTEX16 *vertex = vertices + i;
        uint32 index = half_word(indices + (unlit ? i * 2 : smooth ? 2 + i * 4 : 2 + i * 2));
        if (index >= model->vertex_count)
            abort();
        memset(vertex, 0, sizeof(*vertex));
        memcpy(vertex->pos, model->vertices + 8 * index, 6);
        vertex->pos[3] = (sint16)part;
        if (!unlit)
        {
            uint32 normal = half_word(indices + (smooth ? 4 * i : 0));
            if (normal >= model->normal_count)
                abort();
            memcpy(vertex->n, model->normals + normal * 8, 6);
        }
        if (textured && !unlit)
            memset(vertex->color, 128, 3);
        else
            memcpy(vertex->color, colors + (unlit && smooth ? i * 4 : 0), 3);
        vertex->color[3] = 255;
        vertex->tex[3] = (uint16)(code | (pass ? 256 : 0));
        if (textured)
        {
            uint32 u = p[4 + i * 4], v = p[5 + i * 4];
            vertex->uv[0] = (sint16)u;
            vertex->uv[1] = (sint16)v;
            vertex->tex[0] = half_word(p + 10);
            vertex->tex[1] = half_word(p + 6);
            if (u < min_u)
                min_u = u;
            if (u > max_u)
                max_u = u;
            if (v < min_v)
                min_v = v;
            if (v > max_v)
                max_v = v;
        }
    }
    if (textured)
    {
        for (uint32 i = 0; i < count; ++i)
        {
            vertices[i].rect[0] = (uint16)(min_u | (min_v << 8));
            vertices[i].rect[1] = (uint16)(max_u - min_u | ((max_v - min_v) << 8));
        }
    }
}

static void emit_indices(uint32 *dst, uint32 base, uint32 count)
{
    static const uint32 order[] = {0, 1, 2, 2, 1, 3};
    for (uint32 i = 0; i < count; ++i)
    {
        dst[i] = base + order[i];
    }
}

static void visible_indices(HD_BATCH *batch, uint64 visible)
{
    if (batch->visible == visible || !batch->indices)
        return;
    uint32 *indices = vid_index_data(batch->indices);
    uint32 count = 0;
    for (uint32 pass = 0; pass < HD_PASSES; ++pass)
    {
        batch->start[pass] = count;
        for (uint32 part = 0; part < HD_PARTS; ++part)
        {
            if (!(visible & ((uint64)1 << part)))
                continue;
            uint32 begin = batch->offset[part][pass];
            uint32 length = batch->offset[part + 1][pass] - begin;
            memcpy(indices + count, batch->source_indices + begin, length * sizeof(*indices));
            count += length;
        }
    }
    batch->start[HD_PASSES] = count;
    if (count)
        vid_index_commit(batch->indices, count);
    batch->visible = visible;
}

static void prepare_batch(uint32 group)
{
    HD_BATCH *batch = &batches[group];
    uint32 total = 0, counts[HD_PASSES] = {0}, changed = 0;
    const GsNativeModel *sources[HD_PARTS];
    uint64 visible = 0;
    uint32 shadow = group >= HD_SHADOW && group < HD_EFFECT;
    for (uint32 i = 0; i < HD_PARTS; ++i)
    {
        const GsNativeModel *mesh = current->objects[group][i].mesh;
        if (mesh)
            visible |= (uint64)1 << i;
        sources[i] = mesh ? mesh : batch->parts[i];
        if (sources[i] != batch->parts[i])
            changed = 1;
    }
    if (!changed)
    {
        visible_indices(batch, visible);
        return;
    }
    clear_batch(batch);
    for (uint32 stage = 0; stage < 2; ++stage)
    {
        VID_VERTEX16 *vertices = stage ? vid_mesh_data_16(batch->mesh) : NULL;
        uint32 *indices = batch->source_indices;
        total = 0;
        for (uint32 part = 0; part < HD_PARTS; ++part)
        {
            const HD_OBJECT *object = &current->objects[group][part];
            if (stage)
                memcpy(batch->offset[part], counts, sizeof(counts));
            const GsNativeModel *mesh = sources[part];
            if (!mesh)
                continue;
            batch->parts[part] = mesh;
            const uint8 *p = mesh->primitives;
            uint32 available = mesh->primitive_bytes;
            for (uint32 i = 0; i < mesh->primitive_count; ++i)
            {
                if (available < 4)
                    abort();
                uint32 bytes = polygon_size(p[3]);
                if (available < bytes)
                    abort();
                uint32 n = p[3] & 8 ? 6 : 3;
                uint32 pass = shadow ? 5 : polygon_pass(p, object->flags);
                uint32 extra = !shadow && pass && (p[3] & 4);
                if (stage)
                {
                    decode_polygon(vertices + total, mesh, p, part, pass);
                    emit_indices(indices + counts[pass], total, n);
                    if (extra)
                        emit_indices(indices + counts[0], total, n);
                }
                counts[pass] += n;
                if (extra)
                    counts[0] += n;
                total += n == 6 ? 4 : 3;
                available -= bytes;
                p += bytes;
                if (shadow)
                    break;
            }
        }
        if (!total)
            return;
        if (!stage)
        {
            for (uint32 i = 0; i < HD_PASSES; ++i)
            {
                batch->start[i + 1] = batch->start[i] + counts[i];
                counts[i] = batch->start[i];
            }
            batch->mesh = vid_mesh_create_16(total);
            batch->indices = vid_index_create(batch->start[HD_PASSES]);
            batch->source_indices = malloc(batch->start[HD_PASSES] * sizeof(uint32));
            if (!batch->mesh || !batch->indices || !batch->source_indices)
                abort();
        }
    }
    vid_mesh_commit(batch->mesh);
    memcpy(batch->offset[HD_PARTS], counts, sizeof(counts));
    visible_indices(batch, visible);
    vid_mesh_static(batch->mesh);
}

static const char vertex_shader[] = "layout(location=0)in vec4 aPos;layout(location=1)in vec2 aUV;layout(location=2)in vec4 aColor;"
                                    "layout(location=3)in vec4 aNormal;layout(location=4)in vec4 aExtra;"
                                    "layout(location=5)in uvec4 aTex;layout(location=6)in uvec2 aRect;"
                                    "uniform vec4 uDraw[13];uniform highp sampler2D uAux0;"
                                    "out vec2 vUV;out vec4 vColor;out float vDepth;out vec2 vFog;out vec3 point;"
                                    "flat out uvec4 tex;flat out uvec2 bounds;"
                                    "void main(){vUV=aUV;tex=aTex;bounds=aRect;vFog=vec2(0);vDepth=0.;point=vec3(0);"
                                    "vColor=aColor/255.;int group=int(uDraw[0].z);"
                                    "if(group<0){gl_Position=vec4(aExtra.xy,0.,1.);return;}"
                                    "int x=int(aPos.w)*3;"
                                    "vec4 a=texelFetch(uAux0,ivec2(x,group),0),b=texelFetch(uAux0,ivec2(x+1,group),0),c=texelFetch(uAux0,ivec2(x+2,group),0);"
                                    "vec4 local=vec4(aPos.xyz,1);vec4 world=vec4(dot(a,local),dot(b,local),dot(c,local),1);"
                                    "point=vec3(dot(uDraw[1],world),dot(uDraw[2],world),dot(uDraw[3],world));"
                                    "gl_Position=vec4(point.x*uDraw[0].x,-point.y*uDraw[0].y,point.z*1.00097656-64.03125,point.z);"
                                    "vDepth=point.z;"
                                    "if(uDraw[0].w==5.){gl_Position.z-=0.02;return;}"
                                    "if((tex.w&1u)==0u){vec3 n=vec3(dot(a.xyz,aNormal.xyz),dot(b.xyz,aNormal.xyz),dot(c.xyz,aNormal.xyz))/4096.;"
                                    "vec3 lit=uDraw[10].xyz*uDraw[10].w;"
                                    "for(int i=0;i<3;i++){lit+=uDraw[i+7].rgb*max(0.,dot(n,uDraw[i+4].xyz));}"
                                    "vColor.rgb=clamp(vColor.rgb*lit,0.,1.);}}";

static const char fragment_shader[] = "uniform vec4 uDraw[13];in vec3 point;flat in uvec4 tex;flat in uvec2 bounds;"
                                      "uint vidPsxWord(ivec2 p){uvec4 c=uvec4(floor(texelFetch(uTex,p,0)*vec4(31.,31.,31.,1.)+.5));"
                                      "return c.x|(c.y<<5)|(c.z<<10)|(c.w<<15);}\n" VID_PSX_SAMPLING_GLSL "void main(){int passId=int(uDraw[0].w);bool ui=uDraw[0].z<0.;"
                                      "float weight=ui?1.:1./max(vColor.a,1e-10);vec2 uv=vUV*weight;if(passId==5){vec2 d=(uv-uDraw[12].xy)*uDraw[12].zw;float shadow=1.-smoothstep(.12,1.,dot(d,d));"
                                      "outColor=vec4(0.,0.,0.,shadow*.52);return;}"
                                      "vec3 base=vColor.rgb*weight;"
                                      "if((tex.w&4u)!=0u){ivec4 region=ivec4(int(bounds.x&255u),int(bounds.x>>8),int(bounds.y&255u)+1,int(bounds.y>>8)+1);"
                                      "uint word;uint mask=(tex.w&256u)==0u?0u:passId==0?1u:2u;"
                                      "vec4 sampleColor=vidPsxSample(uv-vec2(region.xy),tex.x,tex.y,region,0u,mask,!ui||(tex.w&512u)!=0u,false,word);"
                                      "if(sampleColor.a==0.)discard;base=clamp(base*sampleColor.rgb*(255./128.),0.,1.);}"
                                      "if(!ui&&uDraw[11].w!=0.&&(tex.w&1u)==0u){"
                                      "float radial=max(length(point)*weight,1.);float cue=clamp(1.25-uDraw[11].w*uDraw[0].y*120./(256.*radial),0.,1.);"
                                      "base=mix(base,passId>1?vec3(0):uDraw[11].rgb,cue);}"
                                      "outColor=vec4(base,passId==1?(ui&&vColor.a<1.?vColor.a:.5):passId==4?.25:1.);}";

static void init_hd(void)
{
    static const uint32 blends[] = {VID_BLEND_NONE, VID_BLEND_ALPHA, VID_BLEND_ADD, VID_BLEND_SUBTRACT, VID_BLEND_ADD, VID_BLEND_ALPHA};
    xport_set_cleanup(shutdown_hd);
    shader = vid_shader_create(vertex_shader, fragment_shader);
    vram = vid_tex_create_fmt(GPU_VRAM_WIDTH, GPU_VRAM_HEIGHT, VID_RGBA5551);
    transforms = vid_tex_create_fmt(HD_PARTS * 3, HD_GROUPS, VID_RGBA32F);
    overlay = vid_mesh_create_16((HD_UI_LIMIT + 1) * 6);
    if (!shader || !vram || !transforms || !overlay)
        abort();
    memset(vid_tex_data(transforms), 0, HD_GROUPS * HD_PARTS * 12 * sizeof(float));
    vid_tex_commit(transforms);
    version = ~gpu_vram_version();
    for (uint32 i = 0; i < 2; ++i)
    {
        for (uint32 j = 0; j < HD_PASSES; ++j)
        {
            VID_MATERIAL *material = materials[i][j] = vid_mat_create();
            if (!material)
                abort();
            VID_MATERIAL_DATA *data = vid_mat_data(material);
            data->texture = vram;
            data->aux[0] = transforms;
            data->shader = shader;
            data->blend = blends[j];
            data->cull = !i && j != 5;
            data->depth_test = !i;
            data->depth_write = !i && !j;
            data->depth_compare = VID_DEPTH_LEQUAL;
            vid_mat_commit(material);
        }
    }
}

static void write_rows(float *rows, const MATRIXF *m)
{
    for (uint32 i = 0; i < 3; ++i)
    {
        memcpy(rows + i * 4, m->m[i], 3 * sizeof(float));
        rows[i * 4 + 3] = m->t[i];
    }
}

static void update_objects(float phase)
{
    float *rows = (float *)vid_tex_data(transforms);
    uint32 last = 0;
    for (uint32 g = 0; g < HD_GROUPS; ++g)
    {
        if (!current->counts[g])
            continue;
        last = g + 1;
        prepare_batch(g);
        for (uint32 i = 0; i < current->counts[g]; ++i)
        {
            const HD_OBJECT *b = &current->objects[g][i], *a = &previous->objects[g][i];
            if (!b->mesh)
                continue;
            MATRIXF m;
            interpolate(a->mesh == b->mesh && a->parent == b->parent && history == 2 ? &a->pose : &b->pose, &b->pose, phase, &m);
            write_rows(rows + (g * HD_PARTS + i) * 12, &m);
        }
    }
    if (last)
        vid_tex_commit_rows(transforms, 0, last);
}

static void draw_groups(uint32 first, uint32 end, float phase, float aspect)
{
    uint32 item = first >= HD_ITEM;
    const HD_VIEW *b = &current->views[item], *a = &previous->views[item];
    if (!b->projection || (item && !current->counts[HD_ITEM] && !current->counts[HD_ITEM + 1]))
        return;
    if (history != 2 || !a->projection)
        a = b;
    MATRIXF camera, view;
    interpolate(&a->camera, &b->camera, phase, &camera);
    TransposeMatrixf(&camera, &view);
    for (uint32 i = 0; i < 3; ++i)
    {
        view.t[i] = 0;
        for (uint32 j = 0; j < 3; ++j)
        {
            view.t[i] -= view.m[i][j] * camera.t[j];
        }
    }
    float u[13][4] = {0};
    u[0][1] = mix_value(a->projection, b->projection, phase) / 120.0f;
    u[0][0] = u[0][1] / aspect;
    write_rows(u[1], &view);
    for (uint32 i = 0; i < 7; ++i)
    {
        for (uint32 j = 0; j < 4; ++j)
        {
            u[4 + i][j] = mix_value(a->lighting[i][j], b->lighting[i][j], phase);
        }
    }
    for (uint32 i = 0; i < 4; ++i)
    {
        u[11][i] = a->fog[3] && b->fog[3] ? mix_value(a->fog[i], b->fog[i], phase) : b->fog[i];
    }
    if (item && !vid_clear_depth())
        abort();
    static const uint32 passes[] = {0, 5, 1, 2, 3, 4};
    for (uint32 k = 0; k < HD_PASSES; ++k)
    {
        uint32 pass = passes[k];
        for (uint32 g = first; g < end; ++g)
        {
            HD_BATCH *batch = &batches[g];
            if (!current->counts[g] || !batch->mesh)
                continue;
            uint32 count = batch->start[pass + 1] - batch->start[pass];
            if (!count)
                continue;
            u[0][2] = (float)g;
            u[0][3] = (float)pass;
            u[10][3] = g >= HD_ACTOR && g < HD_SHADOW ? b->lighting[6][3] : 1;
            if (pass == 5)
            {
                const uint8 *p = batch->parts[0]->primitives;
                for (uint32 axis = 0; axis < 2; ++axis)
                {
                    float lo = p[4 + axis], hi = p[16 + axis];
                    u[12][axis] = (lo + hi) * 0.5f;
                    u[12][axis + 2] = lo == hi ? 0 : 2.0f / (hi - lo);
                }
            }
            vid_uniforms(u[0], 13);
            vid_pass(materials[0][pass]);
            if (!vid_submit(batch->mesh, batch->indices, batch->start[pass], count))
                abort();
        }
    }
}

void hd_fade(uint32 level)
{
    fade = level;
}

void hd_begin_ui(void)
{
    begin_frame();
    history = 0;
}

static void record_ui(const GsSPRITE *sprite, const GsNativeOT *ot, uint16 priority, uint32 textured, uint32 fast)
{
    if (!capturing || (sint32)sprite->attribute < 0 || !sprite->w || !sprite->h)
        return;
    if (ui_count == HD_UI_LIMIT)
        abort();
    uint32 layer = ot == &panel_ot[scene_buffer] ? 3 : ot == &scene_ot[scene_buffer] ? 2 : ot == &inventory_ot[scene_buffer] ? 1 : 0;
    uint32 key = layer * 65536 + priority;
    uint32 i = ui_count++;
    while (i && ui[i - 1].priority <= key)
    {
        ui[i] = ui[i - 1];
        --i;
    }
    HD_UI *entry = &ui[i];
    entry->priority = key;
    entry->textured = textured;
    entry->simple = fast || (sprite->attribute & 0x08000000) || (sprite->scalex == 4096 && sprite->scaley == 4096 && !sprite->rotate && !(sprite->attribute & 0x00C00000));
    entry->sprite = *sprite;
    entry->anchor = !textured && ot == &inventory_ot[scene_buffer] && sprite->y <= -94 && sprite->x >= 57;
}

void hd_logo(void)
{
    GsSPRITE s = {0};
    hd_begin_ui();
    s.attribute = 0x02000000;
    s.r = s.g = s.b = 128;
    s.x = -160;
    s.y = -120;
    s.w = 256;
    s.h = 240;
    record_ui(&s, NULL, 0, 1, 1);
    s.x = 96;
    s.w = 64;
    s.tpage = 4;
    record_ui(&s, NULL, 0, 1, 1);
    hd_finish_scene();
}

void hd_sprite(const GsSPRITE *sprite, const GsNativeOT *ot, uint16 priority)
{
    record_ui(sprite, ot, priority, 1, 0);
    GsSortSpriteNative(sprite, ot, priority);
}

void hd_fast_sprite(const GsSPRITE *sprite, const GsNativeOT *ot, uint16 priority)
{
    record_ui(sprite, ot, priority, 1, 1);
    GsSortFastSpriteNative(sprite, ot, priority);
}

void hd_box(const void *source, const GsNativeOT *ot, uint16 priority)
{
    GsSPRITE box = {0};
    memcpy(&box, source, 12);
    memcpy(&box.r, (const uint8 *)source + 12, 3);
    record_ui(&box, ot, priority, 0, 1);
    GsSortBoxFillNative(source, ot, priority);
}

static uint32 ui_pass(const HD_UI *entry)
{
    uint32 flags = entry->sprite.attribute;
    return flags & 0x40000000 ? 1 + ((flags >> 28) & 3) : 0;
}

static void draw_ui(float aspect)
{
    if (!ui_count && fade == 128)
        return;
    VID_VERTEX16 *vertices = vid_mesh_data_16(overlay);
    uint32 total = ui_count + (fade != 128);
    for (uint32 i = 0; i < total; ++i)
    {
        HD_UI dim = {0};
        dim.sprite.x = -160;
        dim.sprite.y = -120;
        dim.sprite.w = 320;
        dim.sprite.h = 240;
        dim.simple = 1;
        const HD_UI *entry = i < ui_count ? &ui[i] : &dim;
        const GsSPRITE *s = &entry->sprite;
        float angle = s->rotate * (RAD12 / 360.0f);
        float cs = cosf(angle), sn = sinf(angle);
        static const uint32 corners[] = {0, 1, 2, 2, 1, 3};
        for (uint32 j = 0; j < 6; ++j)
        {
            VID_VERTEX16 *v = vertices + i * 6 + j;
            memset(v, 0, sizeof(*v));
            uint32 right = corners[j] & 1, bottom = corners[j] >> 1;
            float x = right ? s->w : 0, y = bottom ? s->h : 0;
            if (!entry->simple)
            {
                float dx = x - s->mx, dy = y - s->my;
                x = (dx * cs - dy * sn) * s->scalex / 4096.0f;
                y = (dy * cs + dx * sn) * s->scaley / 4096.0f;
            }
            x += s->x;
            y += s->y;
            if (entry->anchor)
                x += 120 * aspect - 160;
            v->extra[0] = x / (!entry->textured && s->w == 320 ? 160.0f : 120 * aspect);
            v->extra[1] = -y / 120;
            v->color[0] = s->r;
            v->color[1] = s->g;
            v->color[2] = s->b;
            v->color[3] = i == ui_count ? (uint8)(255 - 255 * fade / 128) : 255;
            if (entry->textured)
            {
                if (s->attribute & 64)
                    memset(v->color, 128, 3);
                v->tex[0] = (uint16)((s->tpage & 31) | ((s->attribute >> 17) & 384));
                v->tex[1] = (uint16)((s->cx >> 4) | (s->cy << 6));
                v->tex[3] = (uint16)(4 | (ui_pass(entry) ? 256 : 0));
                if (s->h == 240 && (s->w == 256 || s->w == 64))
                    v->tex[3] |= 512;
                v->rect[0] = (uint16)(s->u | (s->v << 8));
                v->rect[1] = (uint16)((s->w - 1) | ((s->h - 1) << 8));
                v->uv[0] = (sint16)(s->u + ((right ^ !!(s->attribute & 0x800000)) ? s->w : 0));
                v->uv[1] = (sint16)(s->v + ((bottom ^ !!(s->attribute & 0x400000)) ? s->h : 0));
            }
        }
    }
    vid_mesh_commit_range(overlay, 0, total * 6);
    float u[13][4] = {0};
    u[0][2] = -1;
    for (uint32 i = 0; i < total;)
    {
        uint32 pass = i == ui_count ? 1 : ui_pass(&ui[i]);
        uint32 last = i + 1;
        if (i < ui_count && !(pass && ui[i].textured))
        {
            while (last < ui_count && ui_pass(&ui[last]) == pass && (!pass || !ui[last].textured))
            {
                ++last;
            }
        }
        if (i < ui_count && pass && ui[i].textured)
        {
            u[0][3] = 0;
            vid_uniforms(u[0], 13);
            vid_pass(materials[1][0]);
            if (!vid_submit(overlay, NULL, i * 6, 6))
                abort();
        }
        u[0][3] = (float)pass;
        vid_uniforms(u[0], 13);
        vid_pass(materials[1][pass]);
        if (!vid_submit(overlay, NULL, i * 6, (last - i) * 6))
            abort();
        i = last;
    }
}

sint32 hd_present(float phase)
{
    if (frozen && frame_clock.paused)
    {
        select_renderer();
        if (!active)
        {
            gpu_frame_begin();
            submit_table(frozen);
            gs_publish_display_buffer();
            gpu_frame_end();
        }
    }
    if (!active)
        return 0;
    sint32 width, height;
    vid_resize(&width, &height);
    if (width <= 0 || height <= 0)
        return 1;
    if (!shader)
        init_hd();
    if (version != gpu_vram_version())
    {
        version = gpu_vram_version();
        uint16 *pixels = (uint16 *)vid_tex_data(vram);
        uint32 first = GPU_VRAM_HEIGHT, last = 0;
        for (uint32 y = 0; y < GPU_VRAM_HEIGHT; ++y)
        {
            uint32 row = gpu_vram_row_version(y);
            if (uploaded && uploaded_rows[y] == row)
                continue;
            uploaded_rows[y] = row;
            if (y < first)
                first = y;
            last = y;
            for (uint32 x = 0; x < GPU_VRAM_WIDTH; ++x)
            {
                uint32 index = y * GPU_VRAM_WIDTH + x;
                uint16 w = VRAM[index];
                pixels[index] = (uint16)(((w & 31) << 11) | ((w & 992) << 1) | ((w & 31744) >> 9) | (w >> 15));
            }
        }
        if (first <= last)
            vid_tex_commit_rows(vram, first, last + 1 - first);
        uploaded = 1;
    }
    update_objects(phase);
    if (!vid_begin(0, 0, 0))
        abort();
    float aspect = (float)width / height;
    vid_viewport((VID_RECT){0, 0, width, height});
    draw_groups(0, HD_ITEM, phase, aspect);
    draw_groups(HD_ITEM, HD_GROUPS, phase, aspect);
    draw_ui(aspect);
    if (!vid_end())
        abort();
    return 1;
}
