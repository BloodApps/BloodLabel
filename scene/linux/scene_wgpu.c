// The GPU side of the package `scene`: our own wgpu pipelines draw meshes into a texture, and `ui`
// shows that texture like a picture (see ui-patch/files/linux/br_scene_host.h). Nothing is copied
// through memory on that way. All functions are for the UI thread.
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__) && __has_include(<webgpu/webgpu.h>) && __has_include(<webgpu/wgpu.h>)
#include <webgpu/webgpu.h>
#include <webgpu/wgpu.h>
#include "br_scene_host.h"

static const char shader_source[] = {
#embed "scene.wgsl.inc"
    , 0
};

#define RENDERERS    4
#define MAX_MESHES   32
#define MAX_TEXTURES 16
#define MAX_DRAWS    64
#define FRAME_FLOATS 132
#define DRAW_FLOATS  28
#define VERTEX_SIZE  (11 * 4)
#define LEVELS       4
#define SAMPLES      4
#define HDR_FORMAT   WGPUTextureFormat_RGBA16Float
#define OUT_FORMAT   WGPUTextureFormat_RGBA8UnormSrgb

typedef struct {
    WGPUBuffer vertices, indices;
    uint32_t   count;
} Mesh;

typedef struct {
    WGPUTexture     tex;
    WGPUTextureView view;
    WGPUBindGroup   group;
} Texture;

typedef struct {
    WGPUTexture     tex;
    WGPUTextureView view;
} Target;

typedef struct {
    bool         used, failed;
    uint64_t     host;
    WGPUInstance instance;
    WGPUDevice   device;
    WGPUQueue    queue;
    bool         software;

    WGPUShaderModule    shader;
    WGPUBindGroupLayout frame_bgl, tex_bgl, finish_bgl;
    WGPUPipelineLayout  mesh_pl, finish_pl;
    WGPURenderPipeline  backdrop, opaque, blended, bright, down, up, finish;
    WGPUBuffer          frame_buf, draw_buf, readback;
    uint64_t            readback_size;
    WGPUBindGroup       frame_group, finish_group;
    WGPUBindGroup       level_group[LEVELS + 1]; // reads hdr, then each glow level
    WGPUSampler         sampler;

    Mesh     meshes[MAX_MESHES];
    uint32_t mesh_count;
    Texture  textures[MAX_TEXTURES];
    uint32_t texture_count;

    uint32_t w, h;
    Target   msaa, depth, hdr, level[LEVELS], out;
    uint32_t shown_slot;
} Renderer;

static Renderer renderers[RENDERERS];

static Renderer *get(int64_t id) {
    if (id < 1 || id > RENDERERS || !renderers[id - 1].used) return NULL;
    return &renderers[id - 1];
}

static WGPUStringView sv(const char *s) { return (WGPUStringView){ .data = s, .length = strlen(s) }; }

static void on_scope(WGPUPopErrorScopeStatus st, WGPUErrorType type, WGPUStringView msg, void *u1, void *u2) {
    (void)u2;
    if (st != WGPUPopErrorScopeStatus_Success || type != WGPUErrorType_NoError) {
        *(bool *)u1 = true;
        fprintf(stderr, "scene: %.*s\n", (int)msg.length, msg.data ? msg.data : "");
    }
}

// wgpu answers with a handle even when it could not make the object; only the error scopes tell.
static void guard(Renderer *r) {
    wgpuDevicePushErrorScope(r->device, WGPUErrorFilter_Validation);
    wgpuDevicePushErrorScope(r->device, WGPUErrorFilter_OutOfMemory);
}

// True when everything since `guard` worked. wgpu-native answers each pop before it returns.
static bool check(Renderer *r) {
    bool failed = false;
    WGPUPopErrorScopeCallbackInfo pop = WGPU_POP_ERROR_SCOPE_CALLBACK_INFO_INIT;
    pop.mode = WGPUCallbackMode_AllowSpontaneous;
    pop.callback = on_scope;
    pop.userdata1 = &failed;
    wgpuDevicePopErrorScope(r->device, pop);
    wgpuDevicePopErrorScope(r->device, pop);
    return !failed;
}

static void drop_target(Target *t) {
    if (t->view) wgpuTextureViewRelease(t->view);
    if (t->tex) wgpuTextureRelease(t->tex);
    memset(t, 0, sizeof(*t));
}

static bool make_target(Renderer *r, Target *t, uint32_t w, uint32_t h, WGPUTextureFormat format,
                        WGPUTextureUsage usage, uint32_t samples) {
    WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
    td.usage = usage;
    td.size = (WGPUExtent3D){ w, h, 1 };
    td.format = format;
    td.sampleCount = samples;
    t->tex = wgpuDeviceCreateTexture(r->device, &td);
    t->view = t->tex ? wgpuTextureCreateView(t->tex, NULL) : NULL;
    return t->view != NULL;
}

static WGPUBindGroup texture_group(Renderer *r, WGPUTextureView view) {
    WGPUBindGroupEntry e[2];
    memset(e, 0, sizeof(e));
    e[0].binding = 0; e[0].textureView = view;
    e[1].binding = 1; e[1].sampler = r->sampler;
    WGPUBindGroupDescriptor d = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    d.layout = r->tex_bgl; d.entryCount = 2; d.entries = e;
    return wgpuDeviceCreateBindGroup(r->device, &d);
}

typedef struct {
    const char        *vs, *fs;
    WGPUPipelineLayout layout;
    WGPUTextureFormat  format;
    const WGPUBlendState *blend;
    bool               mesh, depth, depth_write;
    uint32_t           samples;
} Pipe;

static WGPURenderPipeline make_pipeline(Renderer *r, Pipe p) {
    WGPUColorTargetState target = WGPU_COLOR_TARGET_STATE_INIT;
    target.format = p.format;
    target.blend = p.blend;
    target.writeMask = WGPUColorWriteMask_All;
    WGPUFragmentState frag = WGPU_FRAGMENT_STATE_INIT;
    frag.module = r->shader;
    frag.entryPoint = sv(p.fs);
    frag.targetCount = 1;
    frag.targets = &target;
    WGPUVertexAttribute attr[4];
    for (int i = 0; i < 4; i++) attr[i] = (WGPUVertexAttribute)WGPU_VERTEX_ATTRIBUTE_INIT;
    attr[0].format = WGPUVertexFormat_Float32x3; attr[0].offset = 0;  attr[0].shaderLocation = 0;
    attr[1].format = WGPUVertexFormat_Float32x3; attr[1].offset = 12; attr[1].shaderLocation = 1;
    attr[2].format = WGPUVertexFormat_Float32x2; attr[2].offset = 24; attr[2].shaderLocation = 2;
    attr[3].format = WGPUVertexFormat_Float32x3; attr[3].offset = 32; attr[3].shaderLocation = 3;
    WGPUVertexBufferLayout vb = WGPU_VERTEX_BUFFER_LAYOUT_INIT;
    vb.arrayStride = VERTEX_SIZE;
    vb.stepMode = WGPUVertexStepMode_Vertex;
    vb.attributeCount = 4;
    vb.attributes = attr;
    WGPUDepthStencilState ds = WGPU_DEPTH_STENCIL_STATE_INIT;
    ds.format = WGPUTextureFormat_Depth32Float;
    ds.depthWriteEnabled = p.depth_write ? WGPUOptionalBool_True : WGPUOptionalBool_False;
    ds.depthCompare = p.depth_write ? WGPUCompareFunction_LessEqual : WGPUCompareFunction_Always;
    WGPURenderPipelineDescriptor d = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
    d.layout = p.layout;
    d.vertex.module = r->shader;
    d.vertex.entryPoint = sv(p.vs);
    if (p.mesh) { d.vertex.bufferCount = 1; d.vertex.buffers = &vb; }
    d.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    d.primitive.cullMode = WGPUCullMode_None;
    if (p.depth) d.depthStencil = &ds;
    d.multisample.count = p.samples;
    d.multisample.mask = 0xFFFFFFFFu;
    d.fragment = &frag;
    return wgpuDeviceCreateRenderPipeline(r->device, &d);
}

static bool build(Renderer *r) {
    guard(r);
    WGPUShaderSourceWGSL wgsl = WGPU_SHADER_SOURCE_WGSL_INIT;
    wgsl.code = sv(shader_source);
    WGPUShaderModuleDescriptor smd = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    smd.nextInChain = &wgsl.chain;
    r->shader = wgpuDeviceCreateShaderModule(r->device, &smd);
    if (!check(r) || !r->shader) return false;

    guard(r);
    WGPUBindGroupLayoutEntry f[2];
    for (int i = 0; i < 2; i++) f[i] = (WGPUBindGroupLayoutEntry)WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
    f[0].binding = 0;
    f[0].visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
    f[0].buffer.type = WGPUBufferBindingType_Uniform;
    f[1].binding = 1;
    f[1].visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
    f[1].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    WGPUBindGroupLayoutDescriptor ld = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
    ld.entryCount = 2; ld.entries = f;
    r->frame_bgl = wgpuDeviceCreateBindGroupLayout(r->device, &ld);

    WGPUBindGroupLayoutEntry t[3];
    for (int i = 0; i < 3; i++) {
        t[i] = (WGPUBindGroupLayoutEntry)WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
        t[i].binding = (uint32_t)i;
        t[i].visibility = WGPUShaderStage_Fragment;
    }
    t[0].texture.sampleType = WGPUTextureSampleType_Float;
    t[0].texture.viewDimension = WGPUTextureViewDimension_2D;
    t[1].sampler.type = WGPUSamplerBindingType_Filtering;
    t[2].texture = t[0].texture;
    ld.entryCount = 2; ld.entries = t;
    r->tex_bgl = wgpuDeviceCreateBindGroupLayout(r->device, &ld);
    ld.entryCount = 3;
    r->finish_bgl = wgpuDeviceCreateBindGroupLayout(r->device, &ld);

    WGPUBindGroupLayout both[2] = { r->frame_bgl, r->tex_bgl };
    WGPUPipelineLayoutDescriptor pd = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
    pd.bindGroupLayoutCount = 2; pd.bindGroupLayouts = both;
    r->mesh_pl = wgpuDeviceCreatePipelineLayout(r->device, &pd);
    both[1] = r->finish_bgl;
    r->finish_pl = wgpuDeviceCreatePipelineLayout(r->device, &pd);
    if (!check(r)) return false;

    guard(r);
    WGPUBlendState over = {
        .color = { .operation = WGPUBlendOperation_Add, .srcFactor = WGPUBlendFactor_One, .dstFactor = WGPUBlendFactor_OneMinusSrcAlpha },
        .alpha = { .operation = WGPUBlendOperation_Add, .srcFactor = WGPUBlendFactor_One, .dstFactor = WGPUBlendFactor_OneMinusSrcAlpha },
    };
    WGPUBlendState add = {
        .color = { .operation = WGPUBlendOperation_Add, .srcFactor = WGPUBlendFactor_One, .dstFactor = WGPUBlendFactor_One },
        .alpha = { .operation = WGPUBlendOperation_Add, .srcFactor = WGPUBlendFactor_One, .dstFactor = WGPUBlendFactor_One },
    };
    r->backdrop = make_pipeline(r, (Pipe){ "full_vs", "backdrop_fs", r->mesh_pl, HDR_FORMAT, NULL, false, true, false, SAMPLES });
    r->opaque = make_pipeline(r, (Pipe){ "mesh_vs", "mesh_fs", r->mesh_pl, HDR_FORMAT, NULL, true, true, true, SAMPLES });
    r->blended = make_pipeline(r, (Pipe){ "mesh_vs", "mesh_fs", r->mesh_pl, HDR_FORMAT, &over, true, true, true, SAMPLES });
    r->bright = make_pipeline(r, (Pipe){ "full_vs", "bright_fs", r->mesh_pl, HDR_FORMAT, NULL, false, false, false, 1 });
    r->down = make_pipeline(r, (Pipe){ "full_vs", "down_fs", r->mesh_pl, HDR_FORMAT, NULL, false, false, false, 1 });
    r->up = make_pipeline(r, (Pipe){ "full_vs", "up_fs", r->mesh_pl, HDR_FORMAT, &add, false, false, false, 1 });
    r->finish = make_pipeline(r, (Pipe){ "full_vs", "finish_fs", r->finish_pl, OUT_FORMAT, NULL, false, false, false, 1 });

    WGPUSamplerDescriptor sd = WGPU_SAMPLER_DESCRIPTOR_INIT;
    sd.addressModeU = sd.addressModeV = sd.addressModeW = WGPUAddressMode_ClampToEdge;
    sd.magFilter = sd.minFilter = WGPUFilterMode_Linear;
    sd.mipmapFilter = WGPUMipmapFilterMode_Linear;
    sd.maxAnisotropy = 8;
    r->sampler = wgpuDeviceCreateSampler(r->device, &sd);

    WGPUBufferDescriptor bd = WGPU_BUFFER_DESCRIPTOR_INIT;
    bd.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
    bd.size = FRAME_FLOATS * 4;
    r->frame_buf = wgpuDeviceCreateBuffer(r->device, &bd);
    bd.usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst;
    bd.size = MAX_DRAWS * DRAW_FLOATS * 4;
    r->draw_buf = wgpuDeviceCreateBuffer(r->device, &bd);
    WGPUBindGroupEntry be[2];
    memset(be, 0, sizeof(be));
    be[0].binding = 0; be[0].buffer = r->frame_buf; be[0].size = FRAME_FLOATS * 4;
    be[1].binding = 1; be[1].buffer = r->draw_buf; be[1].size = MAX_DRAWS * DRAW_FLOATS * 4;
    WGPUBindGroupDescriptor bgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    bgd.layout = r->frame_bgl; bgd.entryCount = 2; bgd.entries = be;
    r->frame_group = wgpuDeviceCreateBindGroup(r->device, &bgd);
    return check(r);
}

int64_t br_scene_texture(int64_t id, const uint8_t *rgba, size_t len, uint32_t w, uint32_t h, uint32_t levels);

void br_scene_close(int64_t id) {
    Renderer *r = get(id);
    if (!r) return;
    if (r->shown_slot) br_ui_scene_show(r->host, r->shown_slot, NULL);
    for (uint32_t i = 0; i < r->mesh_count; i++) {
        wgpuBufferRelease(r->meshes[i].vertices);
        wgpuBufferRelease(r->meshes[i].indices);
    }
    for (uint32_t i = 0; i < r->texture_count; i++) {
        if (r->textures[i].group) wgpuBindGroupRelease(r->textures[i].group);
        if (r->textures[i].view) wgpuTextureViewRelease(r->textures[i].view);
        if (r->textures[i].tex) wgpuTextureRelease(r->textures[i].tex);
    }
    drop_target(&r->msaa); drop_target(&r->depth); drop_target(&r->hdr); drop_target(&r->out);
    for (int i = 0; i < LEVELS; i++) drop_target(&r->level[i]);
    for (int i = 0; i <= LEVELS; i++) if (r->level_group[i]) wgpuBindGroupRelease(r->level_group[i]);
    if (r->finish_group) wgpuBindGroupRelease(r->finish_group);
    if (r->frame_group) wgpuBindGroupRelease(r->frame_group);
    if (r->frame_buf) wgpuBufferRelease(r->frame_buf);
    if (r->draw_buf) wgpuBufferRelease(r->draw_buf);
    if (r->readback) wgpuBufferRelease(r->readback);
    if (r->sampler) wgpuSamplerRelease(r->sampler);
    WGPURenderPipeline pipes[] = { r->backdrop, r->opaque, r->blended, r->bright, r->down, r->up, r->finish };
    for (size_t i = 0; i < sizeof(pipes) / sizeof(pipes[0]); i++) if (pipes[i]) wgpuRenderPipelineRelease(pipes[i]);
    if (r->mesh_pl) wgpuPipelineLayoutRelease(r->mesh_pl);
    if (r->finish_pl) wgpuPipelineLayoutRelease(r->finish_pl);
    if (r->frame_bgl) wgpuBindGroupLayoutRelease(r->frame_bgl);
    if (r->tex_bgl) wgpuBindGroupLayoutRelease(r->tex_bgl);
    if (r->finish_bgl) wgpuBindGroupLayoutRelease(r->finish_bgl);
    if (r->shader) wgpuShaderModuleRelease(r->shader);
    if (r->queue) wgpuQueueRelease(r->queue);
    if (r->device) wgpuDeviceRelease(r->device);
    memset(r, 0, sizeof(*r));
}

// A renderer for the window `host`. Answers its id, -1 when the window has no graphics device,
// -2 when the pipelines cannot be built on it. `name` gets the adapter's name.
int64_t br_scene_open(uint64_t host, uint8_t *name, size_t name_cap) {
    BrSceneGpu gpu;
    if (!br_ui_scene_gpu(host, &gpu)) return -1;
    int slot = 0;
    while (slot < RENDERERS && renderers[slot].used) slot++;
    if (slot == RENDERERS) return -2;
    Renderer *r = &renderers[slot];
    memset(r, 0, sizeof(*r));
    r->used = true;
    r->host = host;
    r->instance = (WGPUInstance)gpu.instance;
    r->device = (WGPUDevice)gpu.device;
    r->queue = (WGPUQueue)gpu.queue;
    // The window may close first.
    wgpuDeviceAddRef(r->device);
    wgpuQueueAddRef(r->queue);
    if (name_cap) name[0] = 0;
    WGPUAdapterInfo info = WGPU_ADAPTER_INFO_INIT;
    if (wgpuAdapterGetInfo((WGPUAdapter)gpu.adapter, &info) == WGPUStatus_Success) {
        r->software = info.adapterType == WGPUAdapterType_CPU;
        if (name_cap) {
            size_t n = info.device.length < name_cap - 1 ? info.device.length : name_cap - 1;
            if (info.device.data) memcpy(name, info.device.data, n);
            name[info.device.data ? n : 0] = 0;
        }
        wgpuAdapterInfoFreeMembers(info);
    }
    int64_t id = slot + 1;
    static const uint8_t white[4] = { 255, 255, 255, 0 };
    if (!build(r) || br_scene_texture(id, white, sizeof(white), 1, 1, 1) != 0) {
        br_scene_close(id);
        return -2;
    }
    return id;
}

// 1 when the adapter draws on the processor, without a graphics card.
uint32_t br_scene_software(int64_t id) {
    Renderer *r = get(id);
    return r && r->software;
}

// Vertices are 11 numbers each: position, normal, texture coordinate, tangent.
int64_t br_scene_mesh(int64_t id, const float *vertices, size_t nf, const uint32_t *indices, size_t ni) {
    Renderer *r = get(id);
    if (!r || r->mesh_count == MAX_MESHES || nf == 0 || nf % 11 != 0 || ni == 0 || ni % 3 != 0 || ni > (1u << 24) || nf > (1u << 24)) return -1;
    for (size_t i = 0; i < ni; i++) if (indices[i] >= nf / 11) return -1;
    guard(r);
    WGPUBufferDescriptor bd = WGPU_BUFFER_DESCRIPTOR_INIT;
    bd.usage = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
    bd.size = nf * 4;
    Mesh m = { .count = (uint32_t)ni };
    m.vertices = wgpuDeviceCreateBuffer(r->device, &bd);
    bd.usage = WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst;
    bd.size = ni * 4;
    m.indices = wgpuDeviceCreateBuffer(r->device, &bd);
    wgpuQueueWriteBuffer(r->queue, m.vertices, 0, vertices, nf * 4);
    wgpuQueueWriteBuffer(r->queue, m.indices, 0, indices, ni * 4);
    if (!check(r)) { wgpuBufferRelease(m.vertices); wgpuBufferRelease(m.indices); return -1; }
    r->meshes[r->mesh_count] = m;
    return r->mesh_count++;
}

// RGBA8 sRGB texels of all `levels` mip levels, largest first. Answers the texture's number.
int64_t br_scene_texture(int64_t id, const uint8_t *rgba, size_t len, uint32_t w, uint32_t h, uint32_t levels) {
    Renderer *r = get(id);
    if (!r || r->texture_count == MAX_TEXTURES || w == 0 || h == 0 || w > 8192 || h > 8192 || levels == 0 || levels > 14) return -1;
    size_t need = 0;
    for (uint32_t i = 0; i < levels; i++) need += (size_t)((w >> i) ? (w >> i) : 1) * ((h >> i) ? (h >> i) : 1) * 4;
    if (len < need) return -1;
    guard(r);
    WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
    td.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
    td.size = (WGPUExtent3D){ w, h, 1 };
    td.format = WGPUTextureFormat_RGBA8UnormSrgb;
    td.mipLevelCount = levels;
    Texture t = { .tex = wgpuDeviceCreateTexture(r->device, &td) };
    size_t at = 0;
    for (uint32_t i = 0; i < levels; i++) {
        uint32_t lw = (w >> i) ? (w >> i) : 1, lh = (h >> i) ? (h >> i) : 1;
        WGPUTexelCopyTextureInfo dst = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
        dst.texture = t.tex;
        dst.mipLevel = i;
        WGPUTexelCopyBufferLayout lay = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
        lay.bytesPerRow = lw * 4;
        lay.rowsPerImage = lh;
        WGPUExtent3D ext = { lw, lh, 1 };
        wgpuQueueWriteTexture(r->queue, &dst, rgba + at, (size_t)lw * lh * 4, &lay, &ext);
        at += (size_t)lw * lh * 4;
    }
    t.view = wgpuTextureCreateView(t.tex, NULL);
    t.group = texture_group(r, t.view);
    if (!check(r) || !t.group) return -1;
    r->textures[r->texture_count] = t;
    return r->texture_count++;
}

// The picture is `w` by `h` pixels from the next frame on. Call `br_scene_show` again afterwards.
int64_t br_scene_resize(int64_t id, uint32_t w, uint32_t h) {
    Renderer *r = get(id);
    if (!r || w == 0 || h == 0 || w > 8192 || h > 8192) return -1;
    if (r->w == w && r->h == h && !r->failed) return 0;
    drop_target(&r->msaa); drop_target(&r->depth); drop_target(&r->hdr); drop_target(&r->out);
    for (int i = 0; i < LEVELS; i++) drop_target(&r->level[i]);
    for (int i = 0; i <= LEVELS; i++) if (r->level_group[i]) { wgpuBindGroupRelease(r->level_group[i]); r->level_group[i] = NULL; }
    if (r->finish_group) { wgpuBindGroupRelease(r->finish_group); r->finish_group = NULL; }
    r->w = r->h = 0;
    guard(r);
    WGPUTextureUsage both = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
    bool ok = make_target(r, &r->msaa, w, h, HDR_FORMAT, WGPUTextureUsage_RenderAttachment, SAMPLES)
        && make_target(r, &r->depth, w, h, WGPUTextureFormat_Depth32Float, WGPUTextureUsage_RenderAttachment, SAMPLES)
        && make_target(r, &r->hdr, w, h, HDR_FORMAT, both, 1)
        && make_target(r, &r->out, w, h, OUT_FORMAT, both | WGPUTextureUsage_CopySrc, 1);
    for (int i = 0; ok && i < LEVELS; i++) {
        uint32_t lw = w >> (i + 1), lh = h >> (i + 1);
        ok = make_target(r, &r->level[i], lw ? lw : 1, lh ? lh : 1, HDR_FORMAT, both, 1);
    }
    if (ok) {
        r->level_group[0] = texture_group(r, r->hdr.view);
        for (int i = 0; i < LEVELS; i++) r->level_group[i + 1] = texture_group(r, r->level[i].view);
        WGPUBindGroupEntry e[3];
        memset(e, 0, sizeof(e));
        e[0].binding = 0; e[0].textureView = r->hdr.view;
        e[1].binding = 1; e[1].sampler = r->sampler;
        e[2].binding = 2; e[2].textureView = r->level[0].view;
        WGPUBindGroupDescriptor d = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
        d.layout = r->finish_bgl; d.entryCount = 3; d.entries = e;
        r->finish_group = wgpuDeviceCreateBindGroup(r->device, &d);
    }
    if (!check(r) || !ok || !r->finish_group) return -1;
    r->w = w; r->h = h;
    r->failed = false;
    return 0;
}

static WGPURenderPassEncoder begin(WGPUCommandEncoder enc, WGPUTextureView view, WGPUTextureView resolve,
                                   WGPUTextureView depth, WGPULoadOp load) {
    WGPURenderPassColorAttachment ca = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
    ca.view = view;
    ca.resolveTarget = resolve;
    ca.loadOp = load;
    // The samples themselves are not needed after they are resolved.
    ca.storeOp = resolve ? WGPUStoreOp_Discard : WGPUStoreOp_Store;
    ca.clearValue = (WGPUColor){ 0, 0, 0, 1 };
    WGPURenderPassDepthStencilAttachment da = WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;
    da.view = depth;
    da.depthLoadOp = WGPULoadOp_Clear;
    da.depthStoreOp = WGPUStoreOp_Discard;
    da.depthClearValue = 1.0f;
    WGPURenderPassDescriptor d = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    d.colorAttachmentCount = 1;
    d.colorAttachments = &ca;
    if (depth) d.depthStencilAttachment = &da;
    return wgpuCommandEncoderBeginRenderPass(enc, &d);
}

static void full(WGPUCommandEncoder enc, Renderer *r, WGPURenderPipeline pso, WGPUTextureView into,
                 WGPUBindGroup source, WGPULoadOp load) {
    WGPURenderPassEncoder p = begin(enc, into, NULL, NULL, load);
    wgpuRenderPassEncoderSetPipeline(p, pso);
    wgpuRenderPassEncoderSetBindGroup(p, 0, r->frame_group, 0, NULL);
    wgpuRenderPassEncoderSetBindGroup(p, 1, source, 0, NULL);
    wgpuRenderPassEncoderDraw(p, 3, 1, 0, 0);
    wgpuRenderPassEncoderEnd(p);
    wgpuRenderPassEncoderRelease(p);
}

// Draws one picture and hands it to the graphics queue. `frame` is the uniform block of the shader,
// `draws` one block for each draw, `list` for each draw its mesh, texture and 1 for blending.
int64_t br_scene_render(int64_t id, const float *frame, size_t nf, const float *draws, size_t nd,
                        const uint32_t *list, size_t nl) {
    Renderer *r = get(id);
    if (!r || !r->w || r->failed || nf != FRAME_FLOATS || nd % DRAW_FLOATS != 0 || nd / DRAW_FLOATS > MAX_DRAWS) return -1;
    size_t n = nd / DRAW_FLOATS;
    if (nl != n * 3) return -1;
    for (size_t i = 0; i < n; i++)
        if (list[i * 3] >= r->mesh_count || list[i * 3 + 1] >= r->texture_count) return -1;

    float u[FRAME_FLOATS];
    memcpy(u, frame, sizeof(u));
    u[44] = (float)r->w; u[45] = (float)r->h; u[46] = 1.0f / (float)r->w; u[47] = 1.0f / (float)r->h;

    guard(r);
    wgpuQueueWriteBuffer(r->queue, r->frame_buf, 0, u, sizeof(u));
    if (n) wgpuQueueWriteBuffer(r->queue, r->draw_buf, 0, draws, nd * 4);
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(r->device, NULL);

    WGPURenderPassEncoder p = begin(enc, r->msaa.view, r->hdr.view, r->depth.view, WGPULoadOp_Clear);
    wgpuRenderPassEncoderSetBindGroup(p, 0, r->frame_group, 0, NULL);
    wgpuRenderPassEncoderSetBindGroup(p, 1, r->textures[0].group, 0, NULL);
    wgpuRenderPassEncoderSetPipeline(p, r->backdrop);
    wgpuRenderPassEncoderDraw(p, 3, 1, 0, 0);
    for (size_t i = 0; i < n; i++) {
        const Mesh *m = &r->meshes[list[i * 3]];
        wgpuRenderPassEncoderSetPipeline(p, list[i * 3 + 2] ? r->blended : r->opaque);
        wgpuRenderPassEncoderSetBindGroup(p, 1, r->textures[list[i * 3 + 1]].group, 0, NULL);
        wgpuRenderPassEncoderSetVertexBuffer(p, 0, m->vertices, 0, WGPU_WHOLE_SIZE);
        wgpuRenderPassEncoderSetIndexBuffer(p, m->indices, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
        wgpuRenderPassEncoderDrawIndexed(p, m->count, 1, 0, 0, (uint32_t)i);
    }
    wgpuRenderPassEncoderEnd(p);
    wgpuRenderPassEncoderRelease(p);

    // Glow: keep what is very bright, make it smaller step by step, then add the steps up again.
    full(enc, r, r->bright, r->level[0].view, r->level_group[0], WGPULoadOp_Clear);
    for (int i = 1; i < LEVELS; i++) full(enc, r, r->down, r->level[i].view, r->level_group[i], WGPULoadOp_Clear);
    for (int i = LEVELS - 2; i >= 0; i--) full(enc, r, r->up, r->level[i].view, r->level_group[i + 2], WGPULoadOp_Load);
    full(enc, r, r->finish, r->out.view, r->finish_group, WGPULoadOp_Clear);

    WGPUCommandBuffer cb = wgpuCommandEncoderFinish(enc, NULL);
    wgpuCommandEncoderRelease(enc);
    bool ok = check(r);
    if (ok && cb) wgpuQueueSubmit(r->queue, 1, &cb);
    if (cb) wgpuCommandBufferRelease(cb);
    if (!ok) { r->failed = true; return -1; }
    return 0;
}

// Shows the picture as external image `slot` of the window; the image box then draws it directly.
int64_t br_scene_show(int64_t id, uint32_t slot) {
    Renderer *r = get(id);
    if (!r || !r->w || !br_ui_scene_show(r->host, slot, r->out.view)) return -1;
    r->shown_slot = slot;
    return 0;
}

// Waits until the graphics device has finished what was handed to it. For measuring.
void br_scene_wait(int64_t id) {
    Renderer *r = get(id);
    if (r) wgpuDevicePoll(r->device, true, NULL);
}

static void on_map(WGPUMapAsyncStatus st, WGPUStringView msg, void *u1, void *u2) {
    (void)msg; (void)u2;
    atomic_store((atomic_int *)u1, st == WGPUMapAsyncStatus_Success ? 1 : 2);
}

// Copies the last picture into `rgba` (w * h * 4 bytes, sRGB). This is the slow way through memory,
// only for tests and for measuring what the direct way saves.
int64_t br_scene_read(int64_t id, uint8_t *rgba, size_t len) {
    Renderer *r = get(id);
    if (!r || !r->w || len < (size_t)r->w * r->h * 4) return -1;
    uint32_t row = r->w * 4, padded = (row + 255u) & ~255u;
    uint64_t size = (uint64_t)padded * r->h;
    guard(r);
    if (!r->readback || r->readback_size != size) {
        if (r->readback) wgpuBufferRelease(r->readback);
        WGPUBufferDescriptor bd = WGPU_BUFFER_DESCRIPTOR_INIT;
        bd.usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst;
        bd.size = size;
        r->readback = wgpuDeviceCreateBuffer(r->device, &bd);
        r->readback_size = size;
    }
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(r->device, NULL);
    WGPUTexelCopyTextureInfo src = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    src.texture = r->out.tex;
    WGPUTexelCopyBufferInfo dst = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
    dst.buffer = r->readback;
    dst.layout.bytesPerRow = padded;
    dst.layout.rowsPerImage = r->h;
    WGPUExtent3D ext = { r->w, r->h, 1 };
    wgpuCommandEncoderCopyTextureToBuffer(enc, &src, &dst, &ext);
    WGPUCommandBuffer cb = wgpuCommandEncoderFinish(enc, NULL);
    wgpuCommandEncoderRelease(enc);
    if (!check(r)) { if (cb) wgpuCommandBufferRelease(cb); return -1; }
    wgpuQueueSubmit(r->queue, 1, &cb);
    wgpuCommandBufferRelease(cb);

    atomic_int done = 0;
    WGPUBufferMapCallbackInfo ci = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
    ci.mode = WGPUCallbackMode_AllowSpontaneous;
    ci.callback = on_map;
    ci.userdata1 = &done;
    wgpuBufferMapAsync(r->readback, WGPUMapMode_Read, 0, (size_t)size, ci);
    while (!atomic_load(&done)) wgpuDevicePoll(r->device, true, NULL);
    if (atomic_load(&done) != 1) return -1;
    const uint8_t *p = wgpuBufferGetConstMappedRange(r->readback, 0, (size_t)size);
    if (p) for (uint32_t y = 0; y < r->h; y++) memcpy(rgba + (size_t)y * row, p + (size_t)y * padded, row);
    wgpuBufferUnmap(r->readback);
    return p ? 0 : -1;
}

uint32_t br_scene_on_screen(uint64_t host) { return br_ui_on_screen(host); }
uint32_t br_scene_scale_milli(uint64_t host) { return br_ui_scale_milli(host); }

#else
// Without wgpu-native there is no renderer, and the caller shows its still picture.
int64_t br_scene_open(uint64_t host, uint8_t *name, size_t name_cap) { (void)host; if (name_cap) name[0] = 0; return -1; }
void br_scene_close(int64_t id) { (void)id; }
uint32_t br_scene_software(int64_t id) { (void)id; return 0; }
int64_t br_scene_mesh(int64_t id, const float *v, size_t nf, const uint32_t *i, size_t ni) { (void)id; (void)v; (void)nf; (void)i; (void)ni; return -1; }
int64_t br_scene_texture(int64_t id, const uint8_t *p, size_t len, uint32_t w, uint32_t h, uint32_t levels) { (void)id; (void)p; (void)len; (void)w; (void)h; (void)levels; return -1; }
int64_t br_scene_resize(int64_t id, uint32_t w, uint32_t h) { (void)id; (void)w; (void)h; return -1; }
int64_t br_scene_render(int64_t id, const float *f, size_t nf, const float *d, size_t nd, const uint32_t *l, size_t nl) { (void)id; (void)f; (void)nf; (void)d; (void)nd; (void)l; (void)nl; return -1; }
int64_t br_scene_show(int64_t id, uint32_t slot) { (void)id; (void)slot; return -1; }
void br_scene_wait(int64_t id) { (void)id; }
int64_t br_scene_read(int64_t id, uint8_t *rgba, size_t len) { (void)id; (void)rgba; (void)len; return -1; }
uint32_t br_scene_on_screen(uint64_t host) { (void)host; return 0; }
uint32_t br_scene_scale_milli(uint64_t host) { (void)host; return 0; }
#endif
