#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <unordered_map>
#include <vector>

#include "blood_engine_abi.h"

#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_win32.h"
#include "imgui/backends/imgui_impl_dx12.h"

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

// Complementary ABI sanity checks referencing blood_engine_abi.h directly (all 12 M2 structs).
static_assert(sizeof(MeshVertex) == 32 && alignof(MeshVertex) == 4, "MeshVertex ABI mismatch");
static_assert(sizeof(RenderInstance) == 112 && alignof(RenderInstance) == 4, "RenderInstance ABI mismatch");
static_assert(sizeof(CameraFrame) == 160 && alignof(CameraFrame) == 4, "CameraFrame ABI mismatch");
static_assert(sizeof(GpuLight) == 48 && alignof(GpuLight) == 4, "GpuLight ABI mismatch");
static_assert(sizeof(PostProcessConfig) == 48 && alignof(PostProcessConfig) == 4, "PostProcessConfig ABI mismatch");
static_assert(sizeof(Sprite2DInstance) == 64 && alignof(Sprite2DInstance) == 4, "Sprite2DInstance ABI mismatch");
static_assert(sizeof(Light2DInstance) == 36 && alignof(Light2DInstance) == 4, "Light2DInstance ABI mismatch");
static_assert(sizeof(InputSnapshot) == 60 && alignof(InputSnapshot) == 4, "InputSnapshot ABI mismatch");
static_assert(sizeof(EditorUiState) == 144 && alignof(EditorUiState) == 8, "EditorUiState ABI mismatch");
static_assert(sizeof(HierarchyItem) == 48 && alignof(HierarchyItem) == 4, "HierarchyItem ABI mismatch");
static_assert(sizeof(AssetEntry) == 80 && alignof(AssetEntry) == 4, "AssetEntry ABI mismatch");
static_assert(sizeof(ConsoleEntry) == 132 && alignof(ConsoleEntry) == 1, "ConsoleEntry ABI mismatch");

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

constexpr UINT kFramesInFlight = 3u;
constexpr uint32_t kMaxInstances = 8192u;
constexpr uint32_t kMaxLights = 64u;
constexpr uint32_t kMaxSprites = 4096u;
constexpr uint32_t kMaxLights2D = 64u;
constexpr UINT kSrvHeapCapacity = 4096u;
constexpr UINT kRtvCount = kFramesInFlight + 1u; // 3 swapchain backbuffers + 1 R32_UINT pick target
constexpr UINT kPickRtvIndex = kFramesInFlight;
constexpr uint32_t kNoEntityId = 0xFFFFFFFFu;
constexpr UINT kFrameCbAlignedBytes = 256u;

constexpr uint32_t kPostFlagCsm = 1u;
constexpr uint32_t kPostFlagIbl = 2u;
constexpr uint32_t kPostFlagSsao = 4u;
constexpr uint32_t kPostFlagBloom = 8u;
constexpr uint32_t kPostFlagMode2D = 16u;

struct FrameCbData {
    float view_proj[16];
    float inv_view_proj[16];
    float eye_x;
    float eye_y;
    float eye_z;
    float near_z;
    float sun_dx;
    float sun_dy;
    float sun_dz;
    float sun_intensity;
    uint32_t render_path;
    uint32_t shading_mode;
    uint32_t post_flags;
    float bloom_threshold;
    float bloom_intensity;
    float exposure;
    float ssao_radius;
    float ssao_strength;
    float fog_density;
    float fog_r;
    float fog_g;
    float fog_b;
    uint32_t selected_entity_id;
    uint32_t light_count;
    uint32_t light2d_count;
    float viewport_w;
    float viewport_h;
    float cb_pad0;
    float cb_pad1;
    float cb_pad2;
};
static_assert(sizeof(FrameCbData) == 240 && sizeof(FrameCbData) <= kFrameCbAlignedBytes, "FrameCbData layout mismatch");

struct FrameContext {
    ID3D12CommandAllocator* cmd_alloc = nullptr;
    ID3D12Resource* cb_buf = nullptr;
    uint8_t* cb_mapped = nullptr;
    ID3D12Resource* inst_buf = nullptr;
    RenderInstance* inst_mapped = nullptr;
    ID3D12Resource* light_buf = nullptr;
    GpuLight* light_mapped = nullptr;
    ID3D12Resource* sprite_buf = nullptr;
    Sprite2DInstance* sprite_mapped = nullptr;
    ID3D12Resource* light2d_buf = nullptr;
    Light2DInstance* light2d_mapped = nullptr;
    ID3D12Resource* pick_readback = nullptr;
    uint32_t pick_row_pitch = 0u;
    bool has_pick_data = false;
    uint64_t fence_value = 0u;
};

struct GpuMesh {
    ID3D12Resource* vb = nullptr;
    ID3D12Resource* ib = nullptr;
    D3D12_VERTEX_BUFFER_VIEW vb_view = {};
    D3D12_INDEX_BUFFER_VIEW ib_view = {};
    uint32_t index_count = 0u;
};

struct GpuTexture {
    ID3D12Resource* res = nullptr;
    uint32_t srv_index = UINT32_MAX;
    bool clamp_edge = false;
};

struct PendingTexUpload {
    ID3D12Resource* dst = nullptr;
    ID3D12Resource* staging = nullptr;
    uint32_t width = 0u;
    uint32_t height = 0u;
    uint32_t row_pitch = 0u;
};

struct RetiredResource {
    ID3D12Resource* res = nullptr;
    uint64_t fence_value = 0u;
};

// 3D Multi-light PBR + albedo sampling + PostProcessConfig + shading modes (matching native/shaders_abi.hlsli).
const char* kPbrShaderSrc = R"(
static const float PI = 3.14159265359;
static const uint MAX_LIGHTS = 64u;
static const uint POST_FLAG_IBL = 2u;
static const uint POST_FLAG_BLOOM = 8u;
static const uint CLUSTER_X = 16u;
static const uint CLUSTER_Y = 9u;
static const uint CLUSTER_Z = 24u;

cbuffer FrameCB : register(b0) {
    float4 vp_c0;
    float4 vp_c1;
    float4 vp_c2;
    float4 vp_c3;
    float4 ivp_c0;
    float4 ivp_c1;
    float4 ivp_c2;
    float4 ivp_c3;
    float3 eye_pos;
    float  near_z;
    float3 sun_dir;
    float  sun_intensity;
    uint   render_path;
    uint   shading_mode;
    uint   post_flags;
    float  bloom_threshold;
    float  bloom_intensity;
    float  exposure;
    float  ssao_radius;
    float  ssao_strength;
    float  fog_density;
    float3 fog_color;
    uint   selected_entity_id;
    uint   light_count;
    uint   light2d_count;
    float  viewport_w;
    float  viewport_h;
    float  cb_pad0;
    float  cb_pad1;
    float  cb_pad2;
};

struct GpuRenderInstance {
    float4 model_c0;
    float4 model_c1;
    float4 model_c2;
    float4 model_c3;
    float3 albedo;
    float  metallic;
    float  roughness;
    float  emissive;
    uint   mesh_id;
    uint   entity_id;
    uint   tex_id;
    uint   material_id;
    uint   flags;
    uint   pad0;
};

struct GpuLightRec {
    float3 pos;
    float  range;
    float3 color;
    float  intensity;
    float3 dir;
    uint   kind;
};

StructuredBuffer<GpuRenderInstance> g_instances : register(t0);
StructuredBuffer<GpuLightRec>       g_lights    : register(t1);
Texture2D<float4>                   g_albedo_tex : register(t2);
SamplerState                        g_samp_wrap  : register(s0);
SamplerState                        g_samp_clamp : register(s1);

cbuffer DrawCB : register(b1) {
    uint g_instance_index;
    uint g_has_tex;
    uint g_use_clamp;
    uint g_draw_pad;
};

struct VSIn {
    float3 pos  : POSITION;
    float3 norm : NORMAL;
    float2 uv   : TEXCOORD0;
};

struct PSIn {
    float4 pos       : SV_POSITION;
    float3 world_pos : TEXCOORD0;
    float3 world_n   : TEXCOORD1;
    float2 uv        : TEXCOORD2;
    nointerpolation uint inst_index : TEXCOORD3;
};

struct PSOut {
    float4 color   : SV_TARGET0;
    uint   pick_id : SV_TARGET1;
};

PSIn VSMain(VSIn v) {
    GpuRenderInstance inst = g_instances[g_instance_index];

    float4 world_pos = inst.model_c0 * v.pos.x
                     + inst.model_c1 * v.pos.y
                     + inst.model_c2 * v.pos.z
                     + inst.model_c3;

    float3 c0 = inst.model_c0.xyz;
    float3 c1 = inst.model_c1.xyz;
    float3 c2 = inst.model_c2.xyz;
    float3 cof0 = cross(c1, c2);
    float3 cof1 = cross(c2, c0);
    float3 cof2 = cross(c0, c1);
    float det = dot(c0, cof0);
    float sign_det = (det < 0.0) ? -1.0 : 1.0;
    float3 world_n = (abs(det) > 1e-9)
        ? (cof0 * v.norm.x + cof1 * v.norm.y + cof2 * v.norm.z) * sign_det
        : (c0 * v.norm.x + c1 * v.norm.y + c2 * v.norm.z);

    PSIn o;
    o.pos = vp_c0 * world_pos.x
          + vp_c1 * world_pos.y
          + vp_c2 * world_pos.z
          + vp_c3 * world_pos.w;
    o.world_pos = world_pos.xyz;
    o.world_n = world_n;
    o.uv = v.uv;
    o.inst_index = g_instance_index;
    return o;
}

float3 SrgbToLinear(float3 c) {
    c = saturate(c);
    float3 lo = c / 12.92;
    float3 hi = pow(max((c + 0.055) / 1.055, 1e-6), 2.4);
    return lerp(lo, hi, step(0.04045, c));
}

float3 FresnelSchlick(float cos_theta, float3 f0) {
    float om = saturate(1.0 - cos_theta);
    float om2 = om * om;
    return f0 + (1.0 - f0) * (om2 * om2 * om);
}

float3 FresnelSchlickRoughness(float cos_theta, float3 f0, float roughness) {
    float om = saturate(1.0 - cos_theta);
    float om2 = om * om;
    float3 max_f = max(float3(1.0 - roughness, 1.0 - roughness, 1.0 - roughness), f0);
    return f0 + (max_f - f0) * (om2 * om2 * om);
}

float DistributionGgx(float ndoth, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float denom = ndoth * ndoth * (a2 - 1.0) + 1.0;
    return a2 / max(PI * denom * denom, 1e-6);
}

float GeometrySchlickGgx(float ndotx, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) * 0.125;
    return ndotx / max(ndotx * (1.0 - k) + k, 1e-6);
}

float3 EvalDirectLight(float3 n, float3 v, float3 l, float3 light_col,
                       float3 albedo, float metallic, float roughness, float3 f0) {
    float ndotl = max(dot(n, l), 0.0);
    if (ndotl <= 0.0) return float3(0.0, 0.0, 0.0);
    float ndotv = max(dot(n, v), 1e-4);
    float3 h = normalize(v + l);
    float ndoth = max(dot(n, h), 0.0);
    float vdoth = max(dot(v, h), 0.0);

    float ndf = DistributionGgx(ndoth, roughness);
    float g = GeometrySchlickGgx(ndotv, roughness) * GeometrySchlickGgx(ndotl, roughness);
    float3 f = FresnelSchlick(vdoth, f0);
    float3 spec = (ndf * g * f) / max(4.0 * ndotv * ndotl, 1e-4);
    float3 kd = (1.0 - f) * (1.0 - metallic);
    return (kd * albedo / PI + spec) * light_col * ndotl;
}

float3 EvalStudioEnv(float3 r, float roughness) {
    float3 ground_col = float3(0.055, 0.062, 0.088);
    float3 horizon_col = float3(0.26, 0.31, 0.42);
    float3 zenith_col = float3(0.18, 0.25, 0.44);
    float3 env = (r.y >= 0.0)
        ? lerp(horizon_col, zenith_col, saturate(r.y))
        : lerp(horizon_col, ground_col, saturate(-r.y * 1.4));

    float gloss = saturate(1.0 - roughness);
    float b1 = pow(max(dot(r, normalize(float3(0.42, 0.84, 0.34))), 1e-6), 4.0 + gloss * gloss * 48.0);
    float b2 = pow(max(dot(r, normalize(float3(-0.70, 0.45, -0.55))), 1e-6), 3.0 + gloss * gloss * 28.0);
    env += float3(1.85, 1.75, 1.55) * (b1 * (0.25 + 0.85 * gloss));
    env += float3(0.62, 0.82, 1.25) * (b2 * (0.20 + 0.65 * gloss));

    float3 blurry = lerp(ground_col, float3(0.28, 0.34, 0.48), saturate(r.y * 0.5 + 0.5));
    return lerp(env, blurry, roughness * roughness * 0.85);
}

float3 ClusterHeat(uint count) {
    if (count == 0u) return float3(0.18, 0.28, 0.56);
    if (count == 1u) return float3(0.22, 0.62, 0.86);
    if (count == 2u) return float3(0.28, 0.82, 0.62);
    if (count == 3u) return float3(0.76, 0.90, 0.36);
    if (count == 4u) return float3(0.98, 0.78, 0.30);
    if (count == 5u) return float3(0.98, 0.46, 0.34);
    return float3(0.92, 0.30, 0.74);
}

float3 AcesFilmic(float3 c) {
    c = max(c, 0.0);
    return saturate((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14));
}

float3 LinearToSrgb(float3 c) {
    c = saturate(c);
    float3 lo = c * 12.92;
    float3 hi = 1.055 * pow(max(c, 1e-6), 1.0 / 2.4) - 0.055;
    return lerp(lo, hi, step(0.0031308, c));
}

PSOut PSMain(PSIn p) {
    GpuRenderInstance inst = g_instances[p.inst_index];
    PSOut out_val;
    out_val.pick_id = (inst.entity_id == 0xFFFFFFFFu) ? 0u : (inst.entity_id + 1u);

    float3 v = normalize(eye_pos - p.world_pos);
    float3 n = normalize(p.world_n);
    if (dot(n, v) < 0.0) n = -n;

    if (shading_mode == 1u) {
        out_val.color = float4(saturate(n * 0.5 + 0.5), 1.0);
        return out_val;
    }

    if (shading_mode == 2u) {
        float3 wire_col = (inst.entity_id != 0xFFFFFFFFu && inst.entity_id == selected_entity_id)
            ? float3(1.0, 0.78, 0.22)
            : float3(0.24, 0.90, 1.0);
        out_val.color = float4(LinearToSrgb(wire_col), 1.0);
        return out_val;
    }

    float sun_len = length(sun_dir);
    float3 l_sun = (sun_len > 1e-5) ? (sun_dir / sun_len) : normalize(float3(0.52, 0.80, 0.42));

    if (shading_mode == 3u) {
        uint tile_x = min((uint)(max(p.pos.x, 0.0) * (float)CLUSTER_X / max(viewport_w, 1.0)), CLUSTER_X - 1u);
        uint tile_y = min((uint)(max(p.pos.y, 0.0) * (float)CLUSTER_Y / max(viewport_h, 1.0)), CLUSTER_Y - 1u);
        float dist = max(length(p.world_pos - eye_pos), 0.05);
        float nz = max(near_z, 0.05);
        float log_t = saturate(log(max(dist / nz, 1.0)) / log(60.0 / nz));
        uint slice_z = min((uint)(log_t * (float)CLUSTER_Z), CLUSTER_Z - 1u);

        uint local_lights = 0u;
        uint n_lights = min(light_count, MAX_LIGHTS);
        for (uint li = 0u; li < n_lights; ++li) {
            GpuLightRec gl = g_lights[li];
            if (gl.intensity <= 0.0) continue;
            if (gl.kind == 0u) {
                local_lights++;
            } else {
                float ld = length(gl.pos - p.world_pos);
                if (ld <= max(gl.range, 0.1) * 1.15) local_lights++;
            }
        }
        float checker = (((tile_x + tile_y + slice_z) & 1u) != 0u) ? 1.06 : 0.88;
        float depth_tint = 0.72 + 0.36 * (1.0 - (float)slice_z / (float)CLUSTER_Z);
        float ndl = 0.55 + 0.45 * max(dot(n, l_sun), 0.0);
        float3 col_c = ClusterHeat(local_lights) * (checker * depth_tint * ndl);
        uint next_tx = (uint)((max(p.pos.x, 0.0) + 1.0) * (float)CLUSTER_X / max(viewport_w, 1.0));
        uint next_ty = (uint)((max(p.pos.y, 0.0) + 1.0) * (float)CLUSTER_Y / max(viewport_h, 1.0));
        if (next_tx != tile_x || next_ty != tile_y) {
            col_c = lerp(col_c, float3(0.96, 0.98, 1.0), 0.55);
        }
        out_val.color = float4(LinearToSrgb(saturate(col_c)), 1.0);
        return out_val;
    }

    float3 albedo = saturate(inst.albedo);
    if (g_has_tex != 0u) {
        float4 texel = (g_use_clamp != 0u)
            ? g_albedo_tex.SampleLevel(g_samp_clamp, p.uv, 0.0)
            : g_albedo_tex.SampleLevel(g_samp_wrap, p.uv, 0.0);
        albedo *= SrgbToLinear(texel.rgb);
    }

    float metallic = saturate(inst.metallic);
    float roughness = clamp(inst.roughness, 0.045, 1.0);
    float3 f0 = lerp(float3(0.04, 0.04, 0.04), albedo, metallic);
    float3 sun_col = float3(1.00, 0.96, 0.89) * max(sun_intensity, 0.0);

    float3 color = EvalDirectLight(n, v, l_sun, sun_col, albedo, metallic, roughness, f0);
    color += EvalDirectLight(n, v, normalize(float3(-0.65, 0.38, -0.58)),
                             float3(0.34, 0.46, 0.74), albedo, metallic, roughness, f0);

    uint n_lights = min(light_count, MAX_LIGHTS);
    for (uint i = 0u; i < n_lights; ++i) {
        GpuLightRec gl = g_lights[i];
        if (gl.intensity <= 0.0) continue;
        float3 lcol = max(gl.color, 0.0) * gl.intensity;
        if (gl.kind == 0u) {
            float dlen = length(gl.dir);
            float3 ldir = (dlen > 1e-5) ? (gl.dir / dlen) : float3(0.0, 1.0, 0.0);
            color += EvalDirectLight(n, v, ldir, lcol, albedo, metallic, roughness, f0);
        } else {
            float3 to_l = gl.pos - p.world_pos;
            float dist_sq = dot(to_l, to_l);
            float range = max(gl.range, 0.05);
            if (dist_sq >= range * range) continue;
            float dist = sqrt(dist_sq);
            float ratio = dist / range;
            float r2 = ratio * ratio;
            float win = saturate(1.0 - r2 * r2);
            float att = (win * win) / (1.0 + dist_sq * 0.35);
            float3 ldir = (dist > 1e-5) ? (to_l / dist) : float3(0.0, 1.0, 0.0);
            if (gl.kind == 2u) {
                float slen = length(gl.dir);
                float3 spot_fwd = (slen > 1e-5) ? (gl.dir / slen) : float3(0.0, -1.0, 0.0);
                float cone = smoothstep(0.65, 0.90, dot(-ldir, spot_fwd));
                if (cone <= 0.0) continue;
                att *= cone;
            }
            color += EvalDirectLight(n, v, ldir, lcol * att, albedo, metallic, roughness, f0);
        }
    }

    float ndotv = max(dot(n, v), 1e-4);
    if ((post_flags & POST_FLAG_IBL) != 0u) {
        float hemi = n.y * 0.5 + 0.5;
        float3 hemi_col = lerp(float3(0.05, 0.055, 0.075), float3(0.22, 0.28, 0.42), hemi);
        float3 f_env = FresnelSchlickRoughness(ndotv, f0, roughness);
        float3 kd_env = (1.0 - f_env) * (1.0 - metallic);
        float3 refl = reflect(-v, n);
        float3 env_spec = EvalStudioEnv(refl, roughness) * f_env * (1.0 - roughness * 0.35);
        color += (kd_env * albedo * hemi_col) * 0.85 + env_spec;
    } else {
        color += albedo * 0.08;
    }

    if (inst.emissive > 0.0) {
        float bloom_boost = ((post_flags & POST_FLAG_BLOOM) != 0u) ? (1.0 + max(bloom_intensity, 0.0) * 0.35) : 1.0;
        color += albedo * (inst.emissive * bloom_boost);
    }

    if (inst.entity_id != 0xFFFFFFFFu && inst.entity_id == selected_entity_id) {
        float rim = pow(max(saturate(1.0 - ndotv), 1e-6), 2.2);
        float3 sel_tint = float3(1.0, 0.72, 0.16);
        color = lerp(color, color + sel_tint * 0.22, 0.35) + sel_tint * (rim * 1.10);
    }

    float dist_eye = length(p.world_pos - eye_pos);
    float fd = clamp(fog_density, 0.0, 2.0);
    if (fd > 0.0) {
        float fog_t = clamp(1.0 - exp(-fd * dist_eye), 0.0, 0.85);
        color = lerp(color, clamp(fog_color, 0.0, 10.0), fog_t);
    }

    float exp_val = clamp(exposure, 0.05, 16.0);
    out_val.color = float4(LinearToSrgb(AcesFilmic(color * exp_val)), 1.0);
    return out_val;
}
)";

// 2D Sprite + Tilemap bevel + Light2D shader (matching native/shaders_abi.hlsli).
const char* kSprite2DShaderSrc = R"(
static const uint MAX_LIGHTS_2D = 64u;

cbuffer FrameCB : register(b0) {
    float4 vp_c0;
    float4 vp_c1;
    float4 vp_c2;
    float4 vp_c3;
    float4 ivp_c0;
    float4 ivp_c1;
    float4 ivp_c2;
    float4 ivp_c3;
    float3 eye_pos;
    float  near_z;
    float3 sun_dir;
    float  sun_intensity;
    uint   render_path;
    uint   shading_mode;
    uint   post_flags;
    float  bloom_threshold;
    float  bloom_intensity;
    float  exposure;
    float  ssao_radius;
    float  ssao_strength;
    float  fog_density;
    float3 fog_color;
    uint   selected_entity_id;
    uint   light_count;
    uint   light2d_count;
    float  viewport_w;
    float  viewport_h;
    float  cb_pad0;
    float  cb_pad1;
    float  cb_pad2;
};

struct GpuSprite2D {
    float4 rect;
    float4 color;
    float4 uv;
    uint   tex_id;
    uint   tile_mask;
    int    z_order;
    uint   flags;
};

struct GpuLight2D {
    float x;
    float y;
    float radius;
    float falloff;
    float r;
    float g;
    float b;
    float intensity;
    uint  kind;
};

StructuredBuffer<GpuSprite2D> g_sprites    : register(t3);
StructuredBuffer<GpuLight2D>  g_lights2d   : register(t4);
Texture2D<float4>             g_albedo_tex : register(t2);
SamplerState                  g_samp_wrap  : register(s0);
SamplerState                  g_samp_clamp : register(s1);

cbuffer DrawCB : register(b1) {
    uint g_sprite_index;
    uint g_has_tex;
    uint g_use_clamp;
    uint g_draw_pad;
};

struct VS2DOut {
    float4 pos       : SV_POSITION;
    float2 world_pos : TEXCOORD0;
    float2 uv        : TEXCOORD1;
    float2 local_uv  : TEXCOORD2;
    nointerpolation uint sprite_index : TEXCOORD3;
};

VS2DOut VSMain2D(uint vid : SV_VertexID) {
    GpuSprite2D s = g_sprites[g_sprite_index];

    float2 corner;
    if (vid == 0u) corner = float2(0.0, 0.0);
    else if (vid == 1u) corner = float2(1.0, 0.0);
    else if (vid == 2u) corner = float2(1.0, 1.0);
    else if (vid == 3u) corner = float2(0.0, 0.0);
    else if (vid == 4u) corner = float2(1.0, 1.0);
    else corner = float2(0.0, 1.0);

    float wx = s.rect.x + corner.x * s.rect.z;
    float wy = s.rect.y + corner.y * s.rect.w;
    // Sprite bottom (y, corner.y=0) -> v1 (1.0); sprite top (y+h, corner.y=1) -> v0 (0.0).
    float ty = 1.0 - corner.y;

    VS2DOut o;
    o.pos = vp_c0 * wx + vp_c1 * wy + vp_c3;
    o.world_pos = float2(wx, wy);
    o.uv = float2(lerp(s.uv.x, s.uv.z, corner.x), lerp(s.uv.y, s.uv.w, ty));
    o.local_uv = float2(corner.x, ty);
    o.sprite_index = g_sprite_index;
    return o;
}

float3 EvalLights2D(float2 wp) {
    if (light2d_count == 0u) return float3(1.0, 1.0, 1.0);
    float3 amb = float3(0.0, 0.0, 0.0);
    bool has_amb = false;
    float3 direct = float3(0.0, 0.0, 0.0);
    uint n = min(light2d_count, MAX_LIGHTS_2D);

    for (uint i = 0u; i < n; ++i) {
        GpuLight2D l = g_lights2d[i];
        if (l.intensity <= 0.0) continue;
        float3 lcol = max(float3(l.r, l.g, l.b), 0.0);
        if (l.kind == 1u) {
            amb += lcol * l.intensity;
            has_amb = true;
        } else {
            float dx = wp.x - l.x;
            float dy = wp.y - l.y;
            float radius = max(l.radius, 1e-4);
            float dist = sqrt(dx * dx + dy * dy);
            if (dist >= radius) continue;
            float norm_d = saturate(1.0 - dist / radius);
            float edge_fade = smoothstep(0.0, 0.22, norm_d);
            float att = pow(max(norm_d, 1e-6), clamp(l.falloff, 0.5, 4.0)) * edge_fade;
            if (l.kind == 2u && dist > 1e-4) {
                att *= smoothstep(0.0, 0.65, -dy / dist);
            }
            direct += lcol * (l.intensity * att * 0.65);
        }
    }
    if (!has_amb) amb = float3(0.24, 0.24, 0.28);
    float3 sum = max(amb + direct, 0.0);
    return min(sum, float3(1.35, 1.35, 1.35));
}

float4 PSMain2D(VS2DOut p) : SV_TARGET0 {
    GpuSprite2D s = g_sprites[p.sprite_index];
    float4 col = s.color;

    if (g_has_tex != 0u) {
        float4 texel = (g_use_clamp != 0u)
            ? g_albedo_tex.SampleLevel(g_samp_clamp, p.uv, 0.0)
            : g_albedo_tex.SampleLevel(g_samp_wrap, p.uv, 0.0);
        col *= texel;
    }

    if (col.a <= 0.002) discard;

    bool is_beveled = (s.tile_mask != 0u) || ((s.flags & 1u) != 0u);
    if (is_beveled) {
        float tx = p.local_uv.x;
        float ty = p.local_uv.y;
        bool has_n = (s.tile_mask & 1u) != 0u;
        bool has_e = (s.tile_mask & 2u) != 0u;
        bool has_s = (s.tile_mask & 4u) != 0u;
        bool has_w = (s.tile_mask & 8u) != 0u;
        float bevel = 0.14;
        float seam = 0.035;

        if ((has_n && ty < seam) || (has_s && ty > 1.0 - seam) ||
            (has_w && tx < seam) || (has_e && tx > 1.0 - seam)) {
            col.rgb *= float3(0.84, 0.84, 0.86);
        }
        if (!has_n && ty < bevel) {
            float k = 1.0 - ty / bevel;
            col.rgb = saturate(col.rgb + float3(0.18, 0.22, 0.16) * k);
        }
        if (!has_w && tx < bevel) {
            float k = 1.0 - tx / bevel;
            col.rgb = saturate(col.rgb + float3(0.11, 0.12, 0.14) * k);
        }
        if (!has_s && ty > 1.0 - bevel) {
            float k = (ty - (1.0 - bevel)) / bevel;
            col.rgb *= (1.0 - 0.36 * k);
        }
        if (!has_e && tx > 1.0 - bevel) {
            float k = (tx - (1.0 - bevel)) / bevel;
            col.rgb *= (1.0 - 0.28 * k);
        }
    }

    if (s.tex_id == 13u) {
        col.rgb = saturate(col.rgb * float3(1.15, 1.10, 1.02));
        col.a *= 0.85;
    } else if (s.tex_id != 11u && light2d_count > 0u) {
        col.rgb = saturate(col.rgb * EvalLights2D(p.world_pos));
    }

    return col;
}
)";

HWND g_hwnd = nullptr;
int32_t g_width = 1280;
int32_t g_height = 720;
bool g_should_close = false;
bool g_minimized = false;
bool g_needs_resize = false;
uint32_t g_pending_resize_w = 0u;
uint32_t g_pending_resize_h = 0u;
POINT g_last_mouse = {};
bool g_has_mouse = false;
float g_scroll_accum = 0.0f;

ID3D12Device* g_device = nullptr;
ID3D12CommandQueue* g_queue = nullptr;
IDXGISwapChain3* g_swapchain = nullptr;
ID3D12DescriptorHeap* g_rtv_heap = nullptr;
ID3D12DescriptorHeap* g_dsv_heap = nullptr;
ID3D12DescriptorHeap* g_srv_heap = nullptr;
UINT g_rtv_size = 0u;
UINT g_srv_size = 0u;
std::vector<uint32_t> g_srv_free_list;

ID3D12Resource* g_backbuffers[kFramesInFlight] = {};
ID3D12Resource* g_depth_buf = nullptr;
ID3D12Resource* g_pick_buf = nullptr;
FrameContext g_frames[kFramesInFlight] = {};
UINT g_last_pick_frame = 0u;

ID3D12GraphicsCommandList* g_cmd = nullptr;
ID3D12Fence* g_fence = nullptr;
HANDLE g_fence_event = nullptr;
uint64_t g_next_fence_value = 0u;

ID3D12RootSignature* g_root_sig_3d = nullptr;
ID3D12PipelineState* g_pso_3d = nullptr;
ID3D12PipelineState* g_pso_3d_wire = nullptr;

ID3D12RootSignature* g_root_sig_2d = nullptr;
ID3D12PipelineState* g_pso_2d = nullptr;
ID3D12PipelineState* g_pso_2d_add = nullptr;

GpuTexture g_default_white_tex = {};
std::unordered_map<uint32_t, GpuMesh> g_meshes;
std::unordered_map<uint32_t, GpuTexture> g_textures;
std::vector<PendingTexUpload> g_pending_tex_uploads;
std::vector<RetiredResource> g_retired_resources;
std::vector<size_t> g_sprite_order;

uint32_t AlignUp(uint32_t value, uint32_t alignment) {
    return (value + alignment - 1u) & ~(alignment - 1u);
}

void CopyBoundedString(char* dst, size_t dst_cap, const uint8_t* src, size_t src_len) {
    if (!dst || dst_cap == 0u) return;
    size_t i = 0u;
    const size_t max_copy = std::min(dst_cap - 1u, src_len);
    for (; i < max_copy && src[i] != 0u; ++i) {
        dst[i] = static_cast<char>(src[i]);
    }
    dst[i] = '\0';
}

void InitSrvFreeList() {
    g_srv_free_list.clear();
    g_srv_free_list.reserve(kSrvHeapCapacity);
    for (uint32_t i = kSrvHeapCapacity; i > 0u; --i) {
        g_srv_free_list.push_back(i - 1u);
    }
}

uint32_t SrvAllocSlot() {
    if (g_srv_free_list.empty() || !g_srv_heap) return UINT32_MAX;
    const uint32_t idx = g_srv_free_list.back();
    g_srv_free_list.pop_back();
    return idx;
}

void SrvFreeSlot(uint32_t idx) {
    if (idx < kSrvHeapCapacity && g_srv_free_list.size() < kSrvHeapCapacity) {
        g_srv_free_list.push_back(idx);
    }
}

D3D12_CPU_DESCRIPTOR_HANDLE SrvCpuHandle(uint32_t idx) {
    D3D12_CPU_DESCRIPTOR_HANDLE h = g_srv_heap->GetCPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<SIZE_T>(idx) * g_srv_size;
    return h;
}

D3D12_GPU_DESCRIPTOR_HANDLE SrvGpuHandle(uint32_t idx) {
    D3D12_GPU_DESCRIPTOR_HANDLE h = g_srv_heap->GetGPUDescriptorHandleForHeapStart();
    h.ptr += static_cast<SIZE_T>(idx) * g_srv_size;
    return h;
}

void SrvAlloc(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu, D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu) {
    const uint32_t idx = SrvAllocSlot();
    if (!out_cpu || !out_gpu || idx == UINT32_MAX) {
        if (out_cpu) out_cpu->ptr = 0u;
        if (out_gpu) out_gpu->ptr = 0u;
        return;
    }
    *out_cpu = SrvCpuHandle(idx);
    *out_gpu = SrvGpuHandle(idx);
}

void SrvFree(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle, D3D12_GPU_DESCRIPTOR_HANDLE) {
    if (!g_srv_heap || g_srv_size == 0u) return;
    const SIZE_T base = g_srv_heap->GetCPUDescriptorHandleForHeapStart().ptr;
    if (cpu_handle.ptr < base) return;
    const uint32_t idx = static_cast<uint32_t>((cpu_handle.ptr - base) / g_srv_size);
    SrvFreeSlot(idx);
}

void WaitForFenceValue(uint64_t value) {
    if (!g_fence || !g_fence_event || value == 0u) return;
    if (g_fence->GetCompletedValue() < value) {
        g_fence->SetEventOnCompletion(value, g_fence_event);
        WaitForSingleObject(g_fence_event, INFINITE);
    }
}

void WaitForGpuIdle() {
    if (!g_queue || !g_fence) return;
    const uint64_t sig = ++g_next_fence_value;
    g_queue->Signal(g_fence, sig);
    WaitForFenceValue(sig);
}

void DrainRetiredResources(bool force_all) {
    if (!g_fence && !force_all) return;
    const uint64_t completed = force_all ? UINT64_MAX : g_fence->GetCompletedValue();
    size_t write_idx = 0u;
    for (size_t i = 0u; i < g_retired_resources.size(); ++i) {
        RetiredResource rr = g_retired_resources[i];
        if (force_all || rr.fence_value <= completed) {
            if (rr.res) rr.res->Release();
        } else {
            g_retired_resources[write_idx++] = rr;
        }
    }
    g_retired_resources.resize(write_idx);
}

void RetireResource(ID3D12Resource* res) {
    if (!res) return;
    g_retired_resources.push_back(RetiredResource{res, g_next_fence_value + 1u});
}

bool CreateUploadBuffer(size_t bytes, ID3D12Resource** out_res) {
    if (!g_device || !out_res || bytes == 0u) return false;
    D3D12_HEAP_PROPERTIES heap = {};
    heap.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC bd = {};
    bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bd.Width = static_cast<UINT64>(bytes);
    bd.Height = 1u;
    bd.DepthOrArraySize = 1u;
    bd.MipLevels = 1u;
    bd.SampleDesc.Count = 1u;
    bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    return SUCCEEDED(g_device->CreateCommittedResource(
        &heap, D3D12_HEAP_FLAG_NONE, &bd,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(out_res)));
}

void CancelPendingUploadFor(ID3D12Resource* dst) {
    if (!dst) return;
    size_t write_idx = 0u;
    for (size_t i = 0u; i < g_pending_tex_uploads.size(); ++i) {
        if (g_pending_tex_uploads[i].dst == dst) {
            RetireResource(g_pending_tex_uploads[i].staging);
        } else {
            g_pending_tex_uploads[write_idx++] = g_pending_tex_uploads[i];
        }
    }
    g_pending_tex_uploads.resize(write_idx);
}

void FlushPendingTextureUploads(ID3D12GraphicsCommandList* cmd) {
    if (!cmd || g_pending_tex_uploads.empty()) return;

    for (const PendingTexUpload& up : g_pending_tex_uploads) {
        if (!up.dst || !up.staging) continue;

        D3D12_TEXTURE_COPY_LOCATION src_loc = {};
        src_loc.pResource = up.staging;
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src_loc.PlacedFootprint.Offset = 0u;
        src_loc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        src_loc.PlacedFootprint.Footprint.Width = up.width;
        src_loc.PlacedFootprint.Footprint.Height = up.height;
        src_loc.PlacedFootprint.Footprint.Depth = 1u;
        src_loc.PlacedFootprint.Footprint.RowPitch = up.row_pitch;

        D3D12_TEXTURE_COPY_LOCATION dst_loc = {};
        dst_loc.pResource = up.dst;
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst_loc.SubresourceIndex = 0u;

        cmd->CopyTextureRegion(&dst_loc, 0u, 0u, 0u, &src_loc, nullptr);

        D3D12_RESOURCE_BARRIER b = {};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = up.dst;
        b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        cmd->ResourceBarrier(1u, &b);

        RetireResource(up.staging);
    }
    g_pending_tex_uploads.clear();
}

bool CreateTextureResource(uint32_t width, uint32_t height, bool clamp_edge,
                           const uint8_t* rgba, uint32_t existing_srv,
                           GpuTexture& out_tex) {
    if (!g_device || width == 0u || height == 0u || !rgba) return false;

    const uint32_t src_row_bytes = width * 4u;
    const uint32_t row_pitch = AlignUp(src_row_bytes, D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);
    const size_t staging_bytes = static_cast<size_t>(row_pitch) * static_cast<size_t>(height);

    D3D12_HEAP_PROPERTIES default_heap = {};
    default_heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC td = {};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = static_cast<UINT64>(width);
    td.Height = height;
    td.DepthOrArraySize = 1u;
    td.MipLevels = 1u;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1u;
    td.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    td.Flags = D3D12_RESOURCE_FLAG_NONE;

    ID3D12Resource* tex_res = nullptr;
    if (FAILED(g_device->CreateCommittedResource(
            &default_heap, D3D12_HEAP_FLAG_NONE, &td,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&tex_res)))) {
        return false;
    }

    ID3D12Resource* staging = nullptr;
    if (!CreateUploadBuffer(staging_bytes, &staging)) {
        tex_res->Release();
        return false;
    }

    uint8_t* mapped = nullptr;
    if (FAILED(staging->Map(0u, nullptr, reinterpret_cast<void**>(&mapped))) || !mapped) {
        staging->Release();
        tex_res->Release();
        return false;
    }
    for (uint32_t y = 0u; y < height; ++y) {
        std::memcpy(mapped + static_cast<size_t>(y) * row_pitch,
                    rgba + static_cast<size_t>(y) * src_row_bytes,
                    src_row_bytes);
    }
    staging->Unmap(0u, nullptr);

    const uint32_t srv_idx = (existing_srv != UINT32_MAX) ? existing_srv : SrvAllocSlot();
    if (srv_idx == UINT32_MAX) {
        staging->Release();
        tex_res->Release();
        return false;
    }

    D3D12_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
    srv_desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srv_desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srv_desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srv_desc.Texture2D.MipLevels = 1u;
    g_device->CreateShaderResourceView(tex_res, &srv_desc, SrvCpuHandle(srv_idx));

    g_pending_tex_uploads.push_back(PendingTexUpload{tex_res, staging, width, height, row_pitch});
    out_tex.res = tex_res;
    out_tex.srv_index = srv_idx;
    out_tex.clamp_edge = clamp_edge;
    return true;
}

bool CreatePickReadbackBuffers(uint32_t width, uint32_t height) {
    const uint32_t row_pitch = AlignUp(width * static_cast<uint32_t>(sizeof(uint32_t)),
                                       D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);
    const UINT64 bytes = static_cast<UINT64>(row_pitch) * static_cast<UINT64>(height);
    D3D12_HEAP_PROPERTIES readback_heap = {};
    readback_heap.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC bd = {};
    bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bd.Width = bytes;
    bd.Height = 1u;
    bd.DepthOrArraySize = 1u;
    bd.MipLevels = 1u;
    bd.SampleDesc.Count = 1u;
    bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    for (UINT i = 0u; i < kFramesInFlight; ++i) {
        if (g_frames[i].pick_readback) {
            g_frames[i].pick_readback->Release();
            g_frames[i].pick_readback = nullptr;
        }
        g_frames[i].pick_row_pitch = row_pitch;
        g_frames[i].has_pick_data = false;
        if (FAILED(g_device->CreateCommittedResource(
                &readback_heap, D3D12_HEAP_FLAG_NONE, &bd,
                D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                IID_PPV_ARGS(&g_frames[i].pick_readback)))) {
            return false;
        }
    }
    return true;
}

bool CreateSizeDependentTargets(uint32_t width, uint32_t height) {
    if (width == 0u || height == 0u || !g_device || !g_swapchain) return false;

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_rtv_heap->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0u; i < kFramesInFlight; ++i) {
        if (FAILED(g_swapchain->GetBuffer(i, IID_PPV_ARGS(&g_backbuffers[i])))) {
            return false;
        }
        g_device->CreateRenderTargetView(g_backbuffers[i], nullptr, rtv);
        rtv.ptr += g_rtv_size;
    }

    D3D12_HEAP_PROPERTIES default_heap = {};
    default_heap.Type = D3D12_HEAP_TYPE_DEFAULT;

    // Reverse-Z D32_FLOAT depth buffer (clear = 0.0f).
    D3D12_RESOURCE_DESC depth_desc = {};
    depth_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    depth_desc.Width = static_cast<UINT64>(width);
    depth_desc.Height = height;
    depth_desc.DepthOrArraySize = 1u;
    depth_desc.MipLevels = 1u;
    depth_desc.Format = DXGI_FORMAT_D32_FLOAT;
    depth_desc.SampleDesc.Count = 1u;
    depth_desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_CLEAR_VALUE depth_clear = {};
    depth_clear.Format = DXGI_FORMAT_D32_FLOAT;
    depth_clear.DepthStencil.Depth = 0.0f;
    if (FAILED(g_device->CreateCommittedResource(
            &default_heap, D3D12_HEAP_FLAG_NONE, &depth_desc,
            D3D12_RESOURCE_STATE_DEPTH_WRITE, &depth_clear,
            IID_PPV_ARGS(&g_depth_buf)))) {
        return false;
    }
    g_device->CreateDepthStencilView(g_depth_buf, nullptr, g_dsv_heap->GetCPUDescriptorHandleForHeapStart());

    // R32_UINT entity pick render target (clear = 0u -> decoded as 0xFFFFFFFFu miss).
    D3D12_RESOURCE_DESC pick_desc = {};
    pick_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    pick_desc.Width = static_cast<UINT64>(width);
    pick_desc.Height = height;
    pick_desc.DepthOrArraySize = 1u;
    pick_desc.MipLevels = 1u;
    pick_desc.Format = DXGI_FORMAT_R32_UINT;
    pick_desc.SampleDesc.Count = 1u;
    pick_desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    D3D12_CLEAR_VALUE pick_clear = {};
    pick_clear.Format = DXGI_FORMAT_R32_UINT;
    if (FAILED(g_device->CreateCommittedResource(
            &default_heap, D3D12_HEAP_FLAG_NONE, &pick_desc,
            D3D12_RESOURCE_STATE_RENDER_TARGET, &pick_clear,
            IID_PPV_ARGS(&g_pick_buf)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE pick_rtv = g_rtv_heap->GetCPUDescriptorHandleForHeapStart();
    pick_rtv.ptr += static_cast<SIZE_T>(kPickRtvIndex) * g_rtv_size;
    g_device->CreateRenderTargetView(g_pick_buf, nullptr, pick_rtv);

    return CreatePickReadbackBuffers(width, height);
}

void ReleaseSizeDependentTargets() {
    for (UINT i = 0u; i < kFramesInFlight; ++i) {
        if (g_backbuffers[i]) {
            g_backbuffers[i]->Release();
            g_backbuffers[i] = nullptr;
        }
        if (g_frames[i].pick_readback) {
            g_frames[i].pick_readback->Release();
            g_frames[i].pick_readback = nullptr;
        }
        g_frames[i].has_pick_data = false;
    }
    if (g_depth_buf) {
        g_depth_buf->Release();
        g_depth_buf = nullptr;
    }
    if (g_pick_buf) {
        g_pick_buf->Release();
        g_pick_buf = nullptr;
    }
}

void ResizeTargets(uint32_t new_w, uint32_t new_h) {
    if (new_w == 0u || new_h == 0u || !g_swapchain) return;
    if (static_cast<int32_t>(new_w) == g_width && static_cast<int32_t>(new_h) == g_height) return;

    // WaitForGpuIdle is restricted strictly to resize and shutdown.
    WaitForGpuIdle();
    DrainRetiredResources(true);
    ReleaseSizeDependentTargets();

    if (SUCCEEDED(g_swapchain->ResizeBuffers(kFramesInFlight, new_w, new_h, DXGI_FORMAT_R8G8B8A8_UNORM, 0u))) {
        g_width = static_cast<int32_t>(new_w);
        g_height = static_cast<int32_t>(new_h);
        CreateSizeDependentTargets(new_w, new_h);
    }
}

D3D12_STATIC_SAMPLER_DESC MakeStaticSampler(UINT reg, D3D12_TEXTURE_ADDRESS_MODE mode) {
    D3D12_STATIC_SAMPLER_DESC s = {};
    s.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    s.AddressU = mode;
    s.AddressV = mode;
    s.AddressW = mode;
    s.MipLODBias = 0.0f;
    s.MaxAnisotropy = 1u;
    s.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    s.BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
    s.MinLOD = 0.0f;
    s.MaxLOD = D3D12_FLOAT32_MAX;
    s.ShaderRegister = reg;
    s.RegisterSpace = 0u;
    s.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    return s;
}

bool CreatePipelines() {
    D3D12_STATIC_SAMPLER_DESC samplers[2] = {
        MakeStaticSampler(0u, D3D12_TEXTURE_ADDRESS_MODE_WRAP),
        MakeStaticSampler(1u, D3D12_TEXTURE_ADDRESS_MODE_CLAMP),
    };

    // 3D Root Signature: b0 (CBV), t0 (instances), t1 (lights), b1 (4 uints), t2 (texture table).
    D3D12_DESCRIPTOR_RANGE tex_range = {};
    tex_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    tex_range.NumDescriptors = 1u;
    tex_range.BaseShaderRegister = 2u;
    tex_range.RegisterSpace = 0u;
    tex_range.OffsetInDescriptorsFromTableStart = 0u;

    D3D12_ROOT_PARAMETER params3d[5] = {};
    params3d[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params3d[0].Descriptor.ShaderRegister = 0u;
    params3d[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params3d[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params3d[1].Descriptor.ShaderRegister = 0u;
    params3d[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params3d[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params3d[2].Descriptor.ShaderRegister = 1u;
    params3d[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    params3d[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params3d[3].Constants.ShaderRegister = 1u;
    params3d[3].Constants.Num32BitValues = 4u;
    params3d[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params3d[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params3d[4].DescriptorTable.NumDescriptorRanges = 1u;
    params3d[4].DescriptorTable.pDescriptorRanges = &tex_range;
    params3d[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC rsd3d = {};
    rsd3d.NumParameters = 5u;
    rsd3d.pParameters = params3d;
    rsd3d.NumStaticSamplers = 2u;
    rsd3d.pStaticSamplers = samplers;
    rsd3d.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd3d, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(g_device->CreateRootSignature(0u, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                             IID_PPV_ARGS(&g_root_sig_3d)))) {
        sig_blob->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    sig_blob->Release();
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    ID3DBlob* vs3d = nullptr;
    ID3DBlob* ps3d = nullptr;
    if (FAILED(D3DCompile(kPbrShaderSrc, std::strlen(kPbrShaderSrc), nullptr, nullptr, nullptr,
                          "VSMain", "vs_5_0", 0u, 0u, &vs3d, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(D3DCompile(kPbrShaderSrc, std::strlen(kPbrShaderSrc), nullptr, nullptr, nullptr,
                          "PSMain", "ps_5_0", 0u, 0u, &ps3d, &err_blob))) {
        vs3d->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    D3D12_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u,  0u, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0u },
        { "NORMAL",   0u, DXGI_FORMAT_R32G32B32_FLOAT, 0u, 12u, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0u },
        { "TEXCOORD", 0u, DXGI_FORMAT_R32G32_FLOAT,    0u, 24u, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0u },
    };

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc = {};
    pso_desc.pRootSignature = g_root_sig_3d;
    pso_desc.VS = { vs3d->GetBufferPointer(), vs3d->GetBufferSize() };
    pso_desc.PS = { ps3d->GetBufferPointer(), ps3d->GetBufferSize() };
    pso_desc.InputLayout = { layout, 3u };
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 2u;
    pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pso_desc.RTVFormats[1] = DXGI_FORMAT_R32_UINT;
    pso_desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    pso_desc.SampleDesc.Count = 1u;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.RasterizerState.DepthClipEnable = TRUE;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.BlendState.RenderTarget[1].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.DepthStencilState.DepthEnable = TRUE;
    pso_desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    pso_desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;

    if (FAILED(g_device->CreateGraphicsPipelineState(&pso_desc, IID_PPV_ARGS(&g_pso_3d)))) {
        vs3d->Release();
        ps3d->Release();
        return false;
    }

    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_WIREFRAME;
    if (FAILED(g_device->CreateGraphicsPipelineState(&pso_desc, IID_PPV_ARGS(&g_pso_3d_wire)))) {
        vs3d->Release();
        ps3d->Release();
        return false;
    }
    vs3d->Release();
    ps3d->Release();

    // 2D Root Signature: b0 (CBV), t3 (sprites), t4 (lights2d), b1 (4 uints), t2 (texture table).
    D3D12_ROOT_PARAMETER params2d[5] = {};
    params2d[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params2d[0].Descriptor.ShaderRegister = 0u;
    params2d[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params2d[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params2d[1].Descriptor.ShaderRegister = 3u;
    params2d[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params2d[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params2d[2].Descriptor.ShaderRegister = 4u;
    params2d[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    params2d[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params2d[3].Constants.ShaderRegister = 1u;
    params2d[3].Constants.Num32BitValues = 4u;
    params2d[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params2d[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params2d[4].DescriptorTable.NumDescriptorRanges = 1u;
    params2d[4].DescriptorTable.pDescriptorRanges = &tex_range;
    params2d[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC rsd2d = {};
    rsd2d.NumParameters = 5u;
    rsd2d.pParameters = params2d;
    rsd2d.NumStaticSamplers = 2u;
    rsd2d.pStaticSamplers = samplers;
    rsd2d.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    if (FAILED(D3D12SerializeRootSignature(&rsd2d, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(g_device->CreateRootSignature(0u, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                             IID_PPV_ARGS(&g_root_sig_2d)))) {
        sig_blob->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    sig_blob->Release();
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    ID3DBlob* vs2d = nullptr;
    ID3DBlob* ps2d = nullptr;
    if (FAILED(D3DCompile(kSprite2DShaderSrc, std::strlen(kSprite2DShaderSrc), nullptr, nullptr, nullptr,
                          "VSMain2D", "vs_5_0", 0u, 0u, &vs2d, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(D3DCompile(kSprite2DShaderSrc, std::strlen(kSprite2DShaderSrc), nullptr, nullptr, nullptr,
                          "PSMain2D", "ps_5_0", 0u, 0u, &ps2d, &err_blob))) {
        vs2d->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso2d_desc = {};
    pso2d_desc.pRootSignature = g_root_sig_2d;
    pso2d_desc.VS = { vs2d->GetBufferPointer(), vs2d->GetBufferSize() };
    pso2d_desc.PS = { ps2d->GetBufferPointer(), ps2d->GetBufferSize() };
    pso2d_desc.InputLayout = { nullptr, 0u };
    pso2d_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso2d_desc.NumRenderTargets = 1u;
    pso2d_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pso2d_desc.DSVFormat = DXGI_FORMAT_UNKNOWN;
    pso2d_desc.SampleDesc.Count = 1u;
    pso2d_desc.SampleMask = UINT_MAX;
    pso2d_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso2d_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso2d_desc.RasterizerState.DepthClipEnable = FALSE;
    pso2d_desc.DepthStencilState.DepthEnable = FALSE;

    D3D12_RENDER_TARGET_BLEND_DESC& rtb = pso2d_desc.BlendState.RenderTarget[0];
    rtb.BlendEnable = TRUE;
    rtb.SrcBlend = D3D12_BLEND_SRC_ALPHA;
    rtb.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    rtb.BlendOp = D3D12_BLEND_OP_ADD;
    rtb.SrcBlendAlpha = D3D12_BLEND_ONE;
    rtb.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    rtb.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    rtb.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    if (FAILED(g_device->CreateGraphicsPipelineState(&pso2d_desc, IID_PPV_ARGS(&g_pso_2d)))) {
        vs2d->Release();
        ps2d->Release();
        return false;
    }

    rtb.DestBlend = D3D12_BLEND_ONE;
    rtb.DestBlendAlpha = D3D12_BLEND_ONE;
    if (FAILED(g_device->CreateGraphicsPipelineState(&pso2d_desc, IID_PPV_ARGS(&g_pso_2d_add)))) {
        vs2d->Release();
        ps2d->Release();
        return false;
    }

    vs2d->Release();
    ps2d->Release();
    return true;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) {
        return TRUE;
    }
    switch (msg) {
        case WM_MOUSEWHEEL:
            g_scroll_accum += static_cast<float>(GET_WHEEL_DELTA_WPARAM(wp)) / static_cast<float>(WHEEL_DELTA);
            return 0;
        case WM_SIZE: {
            const uint32_t w = static_cast<uint32_t>(LOWORD(lp));
            const uint32_t h = static_cast<uint32_t>(HIWORD(lp));
            if (wp == SIZE_MINIMIZED || w == 0u || h == 0u) {
                g_minimized = true;
            } else {
                g_minimized = false;
                g_pending_resize_w = w;
                g_pending_resize_h = h;
                g_needs_resize = true;
            }
            return 0;
        }
        case WM_CLOSE:
        case WM_DESTROY:
            g_should_close = true;
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

void ApplyStudioTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 5.0f;
    style.ChildRounding = 4.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 3.0f;
    style.TabRounding = 4.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;

    ImVec4* c = style.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.067f, 0.082f, 0.118f, 0.94f);
    c[ImGuiCol_ChildBg] = ImVec4(0.055f, 0.067f, 0.098f, 0.90f);
    c[ImGuiCol_TitleBg] = ImVec4(0.055f, 0.067f, 0.098f, 1.00f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.094f, 0.118f, 0.173f, 1.00f);
    c[ImGuiCol_MenuBarBg] = ImVec4(0.067f, 0.082f, 0.118f, 1.00f);
    c[ImGuiCol_Border] = ImVec4(0.165f, 0.208f, 0.286f, 0.85f);
    c[ImGuiCol_FrameBg] = ImVec4(0.102f, 0.125f, 0.180f, 1.00f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.149f, 0.184f, 0.259f, 1.00f);
    c[ImGuiCol_Button] = ImVec4(0.133f, 0.165f, 0.235f, 1.00f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.200f, 0.255f, 0.365f, 1.00f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.267f, 0.353f, 0.510f, 1.00f);
    c[ImGuiCol_Header] = ImVec4(0.165f, 0.220f, 0.333f, 0.90f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.235f, 0.314f, 0.467f, 0.95f);
    c[ImGuiCol_HeaderActive] = ImVec4(0.302f, 0.408f, 0.600f, 1.00f);
    c[ImGuiCol_Tab] = ImVec4(0.082f, 0.102f, 0.149f, 1.00f);
    c[ImGuiCol_TabActive] = ImVec4(0.165f, 0.220f, 0.333f, 1.00f);
}

const char* AssetKindBadge(uint8_t kind, ImVec4& out_col) {
    switch (kind) {
        case 0u: out_col = ImVec4(0.35f, 0.72f, 0.98f, 1.0f); return "SCN";
        case 1u: out_col = ImVec4(0.92f, 0.68f, 0.26f, 1.0f); return "MSH";
        case 2u: out_col = ImVec4(0.28f, 0.84f, 0.58f, 1.0f); return "TEX";
        case 3u: out_col = ImVec4(0.76f, 0.52f, 0.98f, 1.0f); return "SHD";
        case 4u: out_col = ImVec4(0.94f, 0.44f, 0.52f, 1.0f); return "SCR";
        case 5u: out_col = ImVec4(0.36f, 0.86f, 0.86f, 1.0f); return "AUD";
        default: out_col = ImVec4(0.62f, 0.67f, 0.76f, 1.0f); return "DAT";
    }
}

void DrawEditorUi(const HierarchyItem* hierarchy, size_t hier_count,
                  const AssetEntry* assets, size_t asset_count,
                  const ConsoleEntry* logs, size_t log_count,
                  EditorUiState* ui) {
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

    if (!ui) {
        ImGui::Render();
        return;
    }

    // Reset all one-shot actions before rendering new UI events.
    ui->sel_changed = 0u;
    ui->act_spawn_mesh = 0u;
    ui->act_duplicate = 0u;
    ui->act_delete = 0u;
    ui->act_undo = 0u;
    ui->act_redo = 0u;
    ui->act_toggle_play = 0u;
    ui->act_toggle_pause = 0u;
    ui->act_step_frame = 0u;
    ui->act_save = 0u;
    ui->act_load = 0u;
    ui->act_reparent_root = 0u;
    ui->act_toggle_seq = 0u;

    // 1. Top Toolbar (M1 + M2 Render/Post/2D/Sequencer controls)
    if (ImGui::Begin("Toolbar", nullptr, ImGuiWindowFlags_NoScrollbar)) {
        auto toggle_btn = [&](const char* label, bool active, const ImVec4& col) -> bool {
            if (active) ImGui::PushStyleColor(ImGuiCol_Button, col);
            const bool pressed = ImGui::Button(label);
            if (active) ImGui::PopStyleColor();
            return pressed;
        };

        const ImVec4 active_blue(0.24f, 0.45f, 0.78f, 1.0f);
        const ImVec4 active_teal(0.14f, 0.56f, 0.62f, 1.0f);

        if (toggle_btn("Select (Q)", ui->gizmo_mode == 0u, active_blue)) ui->gizmo_mode = 0u;
        ImGui::SameLine();
        if (toggle_btn("Move (W)", ui->gizmo_mode == 1u, active_blue)) ui->gizmo_mode = 1u;
        ImGui::SameLine();
        if (toggle_btn("Rotate (E)", ui->gizmo_mode == 2u, active_blue)) ui->gizmo_mode = 2u;
        ImGui::SameLine();
        if (toggle_btn("Scale (R)", ui->gizmo_mode == 3u, active_blue)) ui->gizmo_mode = 3u;
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        if (ui->is_playing != 0u) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.20f, 0.26f, 1.0f));
            if (ImGui::Button("Stop")) ui->act_toggle_play = 1u;
            ImGui::PopStyleColor();
            ImGui::SameLine();
            if (ImGui::Button(ui->is_paused != 0u ? "Resume" : "Pause")) ui->act_toggle_pause = 1u;
            ImGui::SameLine();
            if (ImGui::Button("Step")) ui->act_step_frame = 1u;
        } else {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.16f, 0.56f, 0.34f, 1.0f));
            if (ImGui::Button("Play")) ui->act_toggle_play = 1u;
            ImGui::PopStyleColor();
        }
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        ImGui::BeginDisabled(ui->can_undo == 0u || ui->is_playing != 0u);
        if (ImGui::Button("Undo")) ui->act_undo = 1u;
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(ui->can_redo == 0u || ui->is_playing != 0u);
        if (ImGui::Button("Redo")) ui->act_redo = 1u;
        ImGui::EndDisabled();
        ImGui::SameLine();

        ImGui::BeginDisabled(ui->is_playing != 0u);
        if (ImGui::Button("Save")) ui->act_save = 1u;
        ImGui::SameLine();
        if (ImGui::Button("Load")) ui->act_load = 1u;
        ImGui::EndDisabled();

        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();
        const bool zero_alloc = (ui->frame_heap_allocs == 0u);
        const ImVec4 alloc_col = zero_alloc
            ? ImVec4(0.18f, 0.80f, 0.44f, 1.0f)
            : ImVec4(0.96f, 0.65f, 0.14f, 1.0f);
        ImGui::TextColored(alloc_col, "Alloc/f: %llu", static_cast<unsigned long long>(ui->frame_heap_allocs));

        // Second row: M2 Render Path, Shading Modes, 2D Toggle, Post Flags, Sequencer.
        if (toggle_btn("Fwd+", ui->render_path == 0u, active_blue)) ui->render_path = 0u;
        ImGui::SameLine();
        if (toggle_btn("Deferred", ui->render_path == 1u, active_blue)) ui->render_path = 1u;
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        if (toggle_btn("Lit", ui->shading_mode == 0u, active_blue)) ui->shading_mode = 0u;
        ImGui::SameLine();
        if (toggle_btn("Normals", ui->shading_mode == 1u, active_blue)) ui->shading_mode = 1u;
        ImGui::SameLine();
        if (toggle_btn("Wire", ui->shading_mode == 2u, active_blue)) ui->shading_mode = 2u;
        ImGui::SameLine();
        if (toggle_btn("Clusters", ui->shading_mode == 3u, active_blue)) ui->shading_mode = 3u;
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        if (toggle_btn("2D", ui->mode_2d != 0u, active_teal)) {
            ui->mode_2d = (ui->mode_2d != 0u) ? 0u : 1u;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        if (toggle_btn("Shadows", ui->enable_shadows != 0u, active_teal)) {
            ui->enable_shadows = (ui->enable_shadows != 0u) ? 0u : 1u;
        }
        ImGui::SameLine();
        if (toggle_btn("SSAO", ui->enable_ssao != 0u, active_teal)) {
            ui->enable_ssao = (ui->enable_ssao != 0u) ? 0u : 1u;
        }
        ImGui::SameLine();
        if (toggle_btn("Bloom", ui->enable_bloom != 0u, active_teal)) {
            ui->enable_bloom = (ui->enable_bloom != 0u) ? 0u : 1u;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("|");
        ImGui::SameLine();

        if (ImGui::Button(ui->seq_playing != 0u ? "Seq Pause" : "Seq Play")) {
            ui->act_toggle_seq = 1u;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%.1f/%.1fs | %.1f FPS  %.2f ms  %u dc  %u tris",
                            static_cast<double>(ui->seq_time),
                            static_cast<double>(ui->seq_duration),
                            static_cast<double>(ui->fps),
                            static_cast<double>(ui->frame_ms),
                            ui->draw_calls,
                            ui->tri_count);
    }
    ImGui::End();

    // 2. Outliner Panel
    if (ImGui::Begin("Outliner")) {
        ImGui::Text("Entities: %u  Lights: %u  Sprites: %u",
                    ui->entity_count, ui->active_light_count, ui->active_sprite_count);
        ImGui::Separator();

        ImGui::BeginDisabled(ui->is_playing != 0u);
        if (ImGui::Button("+ Spawn")) {
            ImGui::OpenPopup("SpawnMeshPopup");
        }
        if (ImGui::BeginPopup("SpawnMeshPopup")) {
            if (ImGui::MenuItem("Cube"))     ui->act_spawn_mesh = 1u;
            if (ImGui::MenuItem("Sphere"))   ui->act_spawn_mesh = 2u;
            if (ImGui::MenuItem("Cylinder")) ui->act_spawn_mesh = 4u;
            if (ImGui::MenuItem("Capsule"))  ui->act_spawn_mesh = 5u;
            if (ImGui::MenuItem("Torus"))    ui->act_spawn_mesh = 6u;
            ImGui::EndPopup();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(ui->selected_entity_id == kNoEntityId);
        if (ImGui::Button("Dup")) ui->act_duplicate = 1u;
        ImGui::SameLine();
        if (ImGui::Button("Del")) ui->act_delete = 1u;
        ImGui::SameLine();
        if (ImGui::Button("Unparent")) ui->act_reparent_root = 1u;
        ImGui::EndDisabled();
        ImGui::EndDisabled();

        ImGui::Separator();
        if (hierarchy && hier_count > 0u) {
            for (size_t i = 0u; i < hier_count; ++i) {
                const HierarchyItem& item = hierarchy[i];
                char name_buf[33];
                CopyBoundedString(name_buf, sizeof(name_buf), item.name, sizeof(item.name));
                if (name_buf[0] == '\0') {
                    std::snprintf(name_buf, sizeof(name_buf), "Entity_%u", item.entity_id);
                }
                const float indent = static_cast<float>(item.depth) * 14.0f;
                if (indent > 0.0f) ImGui::Indent(indent);
                ImGui::PushID(static_cast<int>(item.entity_id));
                const bool is_sel = (item.entity_id == ui->selected_entity_id);
                if (ImGui::Selectable(name_buf, is_sel)) {
                    ui->selected_entity_id = item.entity_id;
                }
                ImGui::PopID();
                if (indent > 0.0f) ImGui::Unindent(indent);
            }
        } else {
            ImGui::TextDisabled("Empty scene.");
        }
    }
    ImGui::End();

    // 3. Inspector Panel
    if (ImGui::Begin("Inspector")) {
        if (ui->is_playing != 0u) {
            ImGui::TextColored(ImVec4(0.28f, 0.86f, 0.52f, 1.0f),
                               ui->is_paused != 0u ? "PIE Paused" : "Play-In-Editor Active");
            ImGui::TextDisabled("Press Stop to restore editor scene.");
        } else if (ui->selected_entity_id != kNoEntityId) {
            ImGui::Text("Entity #%u  (Preset %u, Brush %u)",
                        ui->selected_entity_id,
                        static_cast<unsigned>(ui->active_material_preset),
                        static_cast<unsigned>(ui->tilemap_brush));
            ImGui::Separator();

            float pos[3] = { ui->sel_px, ui->sel_py, ui->sel_pz };
            float rot[3] = { ui->sel_rx, ui->sel_ry, ui->sel_rz };
            float scale[3] = { ui->sel_sx, ui->sel_sy, ui->sel_sz };
            float albedo[3] = { ui->sel_r, ui->sel_g, ui->sel_b };

            if (ImGui::DragFloat3("Position", pos, 0.05f)) {
                ui->sel_px = pos[0]; ui->sel_py = pos[1]; ui->sel_pz = pos[2];
                ui->sel_changed = 1u;
            }
            if (ImGui::DragFloat3("Rotation", rot, 0.5f)) {
                ui->sel_rx = rot[0]; ui->sel_ry = rot[1]; ui->sel_rz = rot[2];
                ui->sel_changed = 1u;
            }
            if (ImGui::DragFloat3("Scale", scale, 0.02f, 0.05f, 100.0f)) {
                ui->sel_sx = scale[0]; ui->sel_sy = scale[1]; ui->sel_sz = scale[2];
                ui->sel_changed = 1u;
            }

            ImGui::Separator();
            ImGui::Text("OpenPBR Material");
            if (ImGui::ColorEdit3("Albedo", albedo)) {
                ui->sel_r = albedo[0]; ui->sel_g = albedo[1]; ui->sel_b = albedo[2];
                ui->sel_changed = 1u;
            }
            if (ImGui::SliderFloat("Metallic", &ui->sel_metallic, 0.0f, 1.0f)) {
                ui->sel_changed = 1u;
            }
            if (ImGui::SliderFloat("Roughness", &ui->sel_roughness, 0.04f, 1.0f)) {
                ui->sel_changed = 1u;
            }
            if (ImGui::SliderFloat("Emissive", &ui->sel_emissive, 0.0f, 10.0f)) {
                ui->sel_changed = 1u;
            }
        } else {
            ImGui::TextDisabled("Select an entity in the viewport\nor Outliner to inspect.");
        }
    }
    ImGui::End();

    // 4. Content Browser Panel
    if (ImGui::Begin("Content Browser")) {
        if (assets && asset_count > 0u) {
            for (size_t i = 0u; i < asset_count; ++i) {
                const AssetEntry& a = assets[i];
                char label_buf[73];
                CopyBoundedString(label_buf, sizeof(label_buf), a.label, sizeof(a.label));
                ImVec4 badge_col{};
                const char* badge = AssetKindBadge(a.kind, badge_col);
                ImGui::TextColored(badge_col, "[%s]", badge);
                ImGui::SameLine();
                ImGui::Text("%s (#%u)", label_buf, a.id);
            }
        } else {
            ImGui::TextDisabled("No assets indexed.");
        }
    }
    ImGui::End();

    // 5. Console Panel
    if (ImGui::Begin("Console")) {
        if (logs && log_count > 0u) {
            for (size_t i = 0u; i < log_count; ++i) {
                const ConsoleEntry& entry = logs[i];
                char text_buf[129];
                CopyBoundedString(text_buf, sizeof(text_buf), entry.text, sizeof(entry.text));
                ImVec4 col(0.84f, 0.87f, 0.92f, 1.0f);
                const char* tag = "INFO";
                if (entry.level == 1u) {
                    col = ImVec4(0.96f, 0.72f, 0.22f, 1.0f);
                    tag = "WARN";
                } else if (entry.level >= 2u) {
                    col = ImVec4(0.95f, 0.34f, 0.38f, 1.0f);
                    tag = "ERR ";
                }
                ImGui::TextColored(col, "[%s] %s", tag, text_buf);
            }
        } else {
            ImGui::TextDisabled("Console clean.");
        }
    }
    ImGui::End();

    ImGui::Render();
}

} // namespace

extern "C" {

int32_t gfx_init(const char* title, int32_t width, int32_t height) {
    if (width <= 0 || height <= 0) return -1;
    g_width = width;
    g_height = height;
    g_should_close = false;
    g_minimized = false;
    g_needs_resize = false;
    g_has_mouse = false;
    g_scroll_accum = 0.0f;

    WNDCLASSA wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "BloodEngineWnd";
    RegisterClassA(&wc);

    g_hwnd = CreateWindowExA(
        0u, wc.lpszClassName, title ? title : "Blood Engine Studio",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, width, height,
        nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_hwnd) return -1;

    IDXGIFactory4* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return -2;
    if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&g_device)))) {
        factory->Release();
        return -3;
    }

    D3D12_COMMAND_QUEUE_DESC qd = {};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (FAILED(g_device->CreateCommandQueue(&qd, IID_PPV_ARGS(&g_queue)))) {
        factory->Release();
        return -4;
    }

    DXGI_SWAP_CHAIN_DESC1 scd = {};
    scd.BufferCount = kFramesInFlight;
    scd.Width = static_cast<UINT>(width);
    scd.Height = static_cast<UINT>(height);
    scd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.SampleDesc.Count = 1u;

    IDXGISwapChain1* sc1 = nullptr;
    if (FAILED(factory->CreateSwapChainForHwnd(g_queue, g_hwnd, &scd, nullptr, nullptr, &sc1))) {
        factory->Release();
        return -5;
    }
    sc1->QueryInterface(IID_PPV_ARGS(&g_swapchain));
    sc1->Release();
    factory->Release();

    D3D12_DESCRIPTOR_HEAP_DESC rtvd = {};
    rtvd.NumDescriptors = kRtvCount;
    rtvd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    g_device->CreateDescriptorHeap(&rtvd, IID_PPV_ARGS(&g_rtv_heap));
    g_rtv_size = g_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_DESCRIPTOR_HEAP_DESC dsvd = {};
    dsvd.NumDescriptors = 1u;
    dsvd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    g_device->CreateDescriptorHeap(&dsvd, IID_PPV_ARGS(&g_dsv_heap));

    D3D12_DESCRIPTOR_HEAP_DESC srvd = {};
    srvd.NumDescriptors = kSrvHeapCapacity;
    srvd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srvd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    g_device->CreateDescriptorHeap(&srvd, IID_PPV_ARGS(&g_srv_heap));
    g_srv_size = g_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    InitSrvFreeList();

    if (!CreateSizeDependentTargets(static_cast<uint32_t>(width), static_cast<uint32_t>(height))) {
        return -6;
    }

    if (!CreatePipelines()) {
        return -7;
    }

    const uint8_t white_px[4] = { 255u, 255u, 255u, 255u };
    if (!CreateTextureResource(1u, 1u, true, white_px, UINT32_MAX, g_default_white_tex)) {
        return -8;
    }

    for (UINT i = 0u; i < kFramesInFlight; ++i) {
        FrameContext& fc = g_frames[i];
        if (FAILED(g_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&fc.cmd_alloc)))) {
            return -9;
        }
        if (!CreateUploadBuffer(kFrameCbAlignedBytes, &fc.cb_buf)) return -10;
        fc.cb_buf->Map(0u, nullptr, reinterpret_cast<void**>(&fc.cb_mapped));

        if (!CreateUploadBuffer(sizeof(RenderInstance) * kMaxInstances, &fc.inst_buf)) return -11;
        fc.inst_buf->Map(0u, nullptr, reinterpret_cast<void**>(&fc.inst_mapped));

        if (!CreateUploadBuffer(sizeof(GpuLight) * kMaxLights, &fc.light_buf)) return -12;
        fc.light_buf->Map(0u, nullptr, reinterpret_cast<void**>(&fc.light_mapped));

        if (!CreateUploadBuffer(sizeof(Sprite2DInstance) * kMaxSprites, &fc.sprite_buf)) return -13;
        fc.sprite_buf->Map(0u, nullptr, reinterpret_cast<void**>(&fc.sprite_mapped));

        if (!CreateUploadBuffer(sizeof(Light2DInstance) * kMaxLights2D, &fc.light2d_buf)) return -14;
        fc.light2d_buf->Map(0u, nullptr, reinterpret_cast<void**>(&fc.light2d_mapped));
        fc.fence_value = 0u;
    }

    g_sprite_order.reserve(kMaxSprites);

    g_device->CreateCommandList(0u, D3D12_COMMAND_LIST_TYPE_DIRECT, g_frames[0].cmd_alloc, nullptr, IID_PPV_ARGS(&g_cmd));
    g_cmd->Close();

    g_device->CreateFence(0u, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_fence));
    g_fence_event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    g_next_fence_value = 0u;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ApplyStudioTheme();

    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX12_InitInfo init_info = {};
    init_info.Device = g_device;
    init_info.CommandQueue = g_queue;
    init_info.NumFramesInFlight = static_cast<int>(kFramesInFlight);
    init_info.RTVFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    init_info.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    init_info.SrvDescriptorHeap = g_srv_heap;
    init_info.SrvDescriptorAllocFn = SrvAlloc;
    init_info.SrvDescriptorFreeFn = SrvFree;
    ImGui_ImplDX12_Init(&init_info);

    return 0;
}

int32_t gfx_upload_mesh(uint32_t mesh_id, const MeshVertex* verts, size_t vcount,
                        const uint32_t* indices, size_t icount) {
    if (!g_device) return -1;
    if ((!verts && vcount > 0u) || (!indices && icount > 0u)) return -1;
    if (icount % 3u != 0u) return -2;
    for (size_t i = 0u; i < icount; ++i) {
        if (indices[i] >= vcount) return -3;
    }

    auto existing = g_meshes.find(mesh_id);
    if (existing != g_meshes.end()) {
        RetireResource(existing->second.vb);
        RetireResource(existing->second.ib);
        g_meshes.erase(existing);
    }

    if (vcount == 0u || icount == 0u) {
        return 0;
    }

    GpuMesh mesh = {};
    const size_t vb_bytes = vcount * sizeof(MeshVertex);
    const size_t ib_bytes = icount * sizeof(uint32_t);
    if (!CreateUploadBuffer(vb_bytes, &mesh.vb)) return -4;
    if (!CreateUploadBuffer(ib_bytes, &mesh.ib)) {
        mesh.vb->Release();
        return -5;
    }

    void* mapped = nullptr;
    mesh.vb->Map(0u, nullptr, &mapped);
    std::memcpy(mapped, verts, vb_bytes);
    mesh.vb->Unmap(0u, nullptr);

    mapped = nullptr;
    mesh.ib->Map(0u, nullptr, &mapped);
    std::memcpy(mapped, indices, ib_bytes);
    mesh.ib->Unmap(0u, nullptr);

    mesh.vb_view.BufferLocation = mesh.vb->GetGPUVirtualAddress();
    mesh.vb_view.SizeInBytes = static_cast<UINT>(vb_bytes);
    mesh.vb_view.StrideInBytes = static_cast<UINT>(sizeof(MeshVertex));

    mesh.ib_view.BufferLocation = mesh.ib->GetGPUVirtualAddress();
    mesh.ib_view.SizeInBytes = static_cast<UINT>(ib_bytes);
    mesh.ib_view.Format = DXGI_FORMAT_R32_UINT;
    mesh.index_count = static_cast<uint32_t>(icount);

    g_meshes[mesh_id] = mesh;
    return 0;
}

int32_t gfx_upload_texture(uint32_t tex_id, uint32_t width, uint32_t height,
                           uint32_t clamp_edge, const uint8_t* rgba, size_t byte_len) {
    if (!g_device) return -1;

    uint32_t reuse_srv = UINT32_MAX;
    auto existing = g_textures.find(tex_id);
    if (existing != g_textures.end()) {
        CancelPendingUploadFor(existing->second.res);
        RetireResource(existing->second.res);
        reuse_srv = existing->second.srv_index;
        g_textures.erase(existing);
    }

    if (width == 0u && height == 0u && byte_len == 0u && !rgba) {
        if (reuse_srv != UINT32_MAX) SrvFreeSlot(reuse_srv);
        return 0;
    }
    if (width == 0u || height == 0u || !rgba) {
        if (reuse_srv != UINT32_MAX) SrvFreeSlot(reuse_srv);
        return -1;
    }

    const size_t w = static_cast<size_t>(width);
    const size_t h = static_cast<size_t>(height);
    if (w > std::numeric_limits<size_t>::max() / 4u / h || byte_len < w * h * 4u) {
        if (reuse_srv != UINT32_MAX) SrvFreeSlot(reuse_srv);
        return -1;
    }

    GpuTexture tex = {};
    if (!CreateTextureResource(width, height, clamp_edge != 0u, rgba, reuse_srv, tex)) {
        if (reuse_srv != UINT32_MAX) SrvFreeSlot(reuse_srv);
        return -2;
    }
    g_textures[tex_id] = tex;
    return 0;
}

void gfx_poll_input(InputSnapshot* out) {
    if (!out) return;
    std::memset(out, 0, sizeof(InputSnapshot));

    MSG msg = {};
    while (PeekMessageA(&msg, nullptr, 0u, 0u, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    POINT pt = {};
    GetCursorPos(&pt);
    int32_t dx = 0;
    int32_t dy = 0;
    if (g_has_mouse) {
        dx = pt.x - g_last_mouse.x;
        dy = pt.y - g_last_mouse.y;
    }
    g_last_mouse = pt;
    g_has_mouse = true;

    POINT client_pt = pt;
    if (g_hwnd) ScreenToClient(g_hwnd, &client_pt);
    RECT rc = {};
    if (g_hwnd) GetClientRect(g_hwnd, &rc);

    auto key_down = [](int vk) -> uint8_t {
        return ((GetAsyncKeyState(vk) & 0x8000) != 0) ? 1u : 0u;
    };

    const ImGuiIO& io = ImGui::GetIO();

    out->should_close = g_should_close ? 1u : 0u;
    out->key_esc = key_down(VK_ESCAPE);
    out->key_w = key_down('W');
    out->key_a = key_down('A');
    out->key_s = key_down('S');
    out->key_d = key_down('D');
    out->key_q = key_down('Q');
    out->key_e = key_down('E');
    out->key_r = key_down('R');
    out->key_f = key_down('F');
    out->key_n = key_down('N');
    out->key_c = key_down('C');
    out->key_del = key_down(VK_DELETE);
    out->key_z = key_down('Z');
    out->key_y = key_down('Y');
    out->key_ctrl = key_down(VK_CONTROL);
    out->key_shift = key_down(VK_SHIFT);
    out->key_space = key_down(VK_SPACE);
    out->key_up = key_down(VK_UP);
    out->key_down = key_down(VK_DOWN);
    out->key_left = key_down(VK_LEFT);
    out->key_right = key_down(VK_RIGHT);
    out->mouse_lmb = key_down(VK_LBUTTON);
    out->mouse_rmb = key_down(VK_RBUTTON);
    out->mouse_mmb = key_down(VK_MBUTTON);
    out->ui_wants_mouse = io.WantCaptureMouse ? 1u : 0u;
    out->ui_wants_keyboard = io.WantCaptureKeyboard ? 1u : 0u;
    out->pad0 = 0u;
    out->scroll_delta = g_scroll_accum;
    g_scroll_accum = 0.0f;
    out->mouse_dx = dx;
    out->mouse_dy = dy;
    out->mouse_x = client_pt.x;
    out->mouse_y = client_pt.y;
    out->viewport_w = (rc.right > 0) ? rc.right : g_width;
    out->viewport_h = (rc.bottom > 0) ? rc.bottom : g_height;
    out->hovered_entity_id = kNoEntityId;
}

void gfx_submit_frame(const CameraFrame* cam, const PostProcessConfig* post,
                      const GpuLight* lights, size_t light_count,
                      const RenderInstance* instances, size_t inst_count,
                      const Sprite2DInstance* sprites, size_t sprite_count,
                      const Light2DInstance* lights2d, size_t light2d_count,
                      const HierarchyItem* hierarchy, size_t hier_count,
                      const AssetEntry* assets, size_t asset_count,
                      const ConsoleEntry* logs, size_t log_count,
                      EditorUiState* ui) {
    if (!cam || !g_swapchain || !g_cmd || !g_queue) return;

    if (g_needs_resize && !g_minimized && g_pending_resize_w > 0u && g_pending_resize_h > 0u) {
        g_needs_resize = false;
        ResizeTargets(g_pending_resize_w, g_pending_resize_h);
    }
    if (g_minimized || g_width <= 0 || g_height <= 0 || !g_depth_buf || !g_pick_buf) {
        return;
    }

    const UINT frame_idx = g_swapchain->GetCurrentBackBufferIndex();
    FrameContext& fc = g_frames[frame_idx];
    // Wait only on this frame slot's fence (3-frame-in-flight ring, zero per-frame WaitForGpuIdle stall).
    WaitForFenceValue(fc.fence_value);
    DrainRetiredResources(false);

    PostProcessConfig cfg = {};
    if (post) {
        cfg = *post;
    } else {
        cfg.render_path = 0u;
        cfg.shading_mode = 0u;
        cfg.flags = kPostFlagCsm | kPostFlagIbl | kPostFlagSsao | kPostFlagBloom;
        cfg.bloom_threshold = 1.05f;
        cfg.bloom_intensity = 0.25f;
        cfg.exposure = 1.0f;
        cfg.ssao_radius = 0.45f;
        cfg.ssao_strength = 0.65f;
        cfg.fog_density = 0.0f;
        cfg.fog_r = 0.08f;
        cfg.fog_g = 0.10f;
        cfg.fog_b = 0.15f;
    }

    const size_t clamped_inst = (instances && inst_count > 0u)
        ? std::min<size_t>(inst_count, kMaxInstances) : 0u;
    const size_t clamped_lights = (lights && light_count > 0u)
        ? std::min<size_t>(light_count, kMaxLights) : 0u;
    const size_t clamped_sprites = (sprites && sprite_count > 0u)
        ? std::min<size_t>(sprite_count, kMaxSprites) : 0u;
    const size_t clamped_lights2d = (lights2d && light2d_count > 0u)
        ? std::min<size_t>(light2d_count, kMaxLights2D) : 0u;

    const uint32_t selected_id = ui ? ui->selected_entity_id : kNoEntityId;
    FrameCbData cb = {};
    std::memcpy(&cb, cam, sizeof(CameraFrame));
    cb.render_path = cfg.render_path;
    cb.shading_mode = cfg.shading_mode;
    cb.post_flags = cfg.flags;
    cb.bloom_threshold = cfg.bloom_threshold;
    cb.bloom_intensity = cfg.bloom_intensity;
    cb.exposure = cfg.exposure;
    cb.ssao_radius = cfg.ssao_radius;
    cb.ssao_strength = cfg.ssao_strength;
    cb.fog_density = cfg.fog_density;
    cb.fog_r = cfg.fog_r;
    cb.fog_g = cfg.fog_g;
    cb.fog_b = cfg.fog_b;
    cb.selected_entity_id = selected_id;
    cb.light_count = static_cast<uint32_t>(clamped_lights);
    cb.light2d_count = static_cast<uint32_t>(clamped_lights2d);
    cb.viewport_w = static_cast<float>(g_width);
    cb.viewport_h = static_cast<float>(g_height);
    std::memcpy(fc.cb_mapped, &cb, sizeof(FrameCbData));

    if (clamped_inst > 0u) {
        std::memcpy(fc.inst_mapped, instances, clamped_inst * sizeof(RenderInstance));
    }
    if (clamped_lights > 0u) {
        std::memcpy(fc.light_mapped, lights, clamped_lights * sizeof(GpuLight));
    }
    if (clamped_sprites > 0u) {
        std::memcpy(fc.sprite_mapped, sprites, clamped_sprites * sizeof(Sprite2DInstance));
    }
    if (clamped_lights2d > 0u) {
        std::memcpy(fc.light2d_mapped, lights2d, clamped_lights2d * sizeof(Light2DInstance));
    }

    DrawEditorUi(hierarchy, hier_count, assets, asset_count, logs, log_count, ui);

    const bool is_2d = (cfg.flags & kPostFlagMode2D) != 0u;
    ID3D12PipelineState* start_pso = is_2d
        ? g_pso_2d
        : ((cfg.shading_mode == 2u) ? g_pso_3d_wire : g_pso_3d);

    fc.cmd_alloc->Reset();
    g_cmd->Reset(fc.cmd_alloc, start_pso);

    // Flush any queued texture uploads before any draw calls sample them.
    FlushPendingTextureUploads(g_cmd);

    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = g_backbuffers[frame_idx];
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    g_cmd->ResourceBarrier(1u, &barrier);

    D3D12_CPU_DESCRIPTOR_HANDLE color_rtv = g_rtv_heap->GetCPUDescriptorHandleForHeapStart();
    color_rtv.ptr += static_cast<SIZE_T>(frame_idx) * g_rtv_size;
    D3D12_CPU_DESCRIPTOR_HANDLE pick_rtv = g_rtv_heap->GetCPUDescriptorHandleForHeapStart();
    pick_rtv.ptr += static_cast<SIZE_T>(kPickRtvIndex) * g_rtv_size;
    D3D12_CPU_DESCRIPTOR_HANDLE dsv = g_dsv_heap->GetCPUDescriptorHandleForHeapStart();

    ID3D12DescriptorHeap* heaps[] = { g_srv_heap };
    g_cmd->SetDescriptorHeaps(1u, heaps);

    D3D12_VIEWPORT vp = { 0.0f, 0.0f, static_cast<float>(g_width), static_cast<float>(g_height), 0.0f, 1.0f };
    D3D12_RECT scissor = { 0, 0, g_width, g_height };
    g_cmd->RSSetViewports(1u, &vp);
    g_cmd->RSSetScissorRects(1u, &scissor);

    const float clear_pick[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    g_cmd->ClearRenderTargetView(pick_rtv, clear_pick, 0u, nullptr);

    if (is_2d) {
        const float fog_sum = cfg.fog_r + cfg.fog_g + cfg.fog_b;
        const float clear_2d[4] = {
            (fog_sum > 0.05f) ? std::clamp(cfg.fog_r, 0.0f, 1.0f) : 0.42f,
            (fog_sum > 0.05f) ? std::clamp(cfg.fog_g, 0.0f, 1.0f) : 0.70f,
            (fog_sum > 0.05f) ? std::clamp(cfg.fog_b, 0.0f, 1.0f) : 0.96f,
            1.0f,
        };
        g_cmd->ClearRenderTargetView(color_rtv, clear_2d, 0u, nullptr);
        g_cmd->OMSetRenderTargets(1u, &color_rtv, FALSE, nullptr);

        g_cmd->SetGraphicsRootSignature(g_root_sig_2d);
        g_cmd->SetGraphicsRootConstantBufferView(0u, fc.cb_buf->GetGPUVirtualAddress());
        g_cmd->SetGraphicsRootShaderResourceView(1u, fc.sprite_buf->GetGPUVirtualAddress());
        g_cmd->SetGraphicsRootShaderResourceView(2u, fc.light2d_buf->GetGPUVirtualAddress());
        g_cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        g_sprite_order.clear();
        for (size_t i = 0u; i < clamped_sprites; ++i) g_sprite_order.push_back(i);
        std::stable_sort(g_sprite_order.begin(), g_sprite_order.end(),
                         [sprites](size_t a, size_t b) {
                             return sprites[a].z_order < sprites[b].z_order;
                         });

        ID3D12PipelineState* current_pso = g_pso_2d;
        for (size_t si : g_sprite_order) {
            const Sprite2DInstance& s = sprites[si];
            if (s.w <= 0.0f || s.h <= 0.0f || s.a <= 0.001f) continue;

            ID3D12PipelineState* desired_pso = (s.tex_id == 13u) ? g_pso_2d_add : g_pso_2d;
            if (desired_pso != current_pso) {
                g_cmd->SetPipelineState(desired_pso);
                current_pso = desired_pso;
            }

            uint32_t srv_idx = g_default_white_tex.srv_index;
            uint32_t has_tex = 0u;
            uint32_t use_clamp = 0u;
            if (s.tex_id != 0u) {
                const auto tit = g_textures.find(s.tex_id);
                if (tit != g_textures.end()) {
                    srv_idx = tit->second.srv_index;
                    has_tex = 1u;
                    use_clamp = tit->second.clamp_edge ? 1u : 0u;
                }
            }

            const uint32_t draw_consts[4] = { static_cast<uint32_t>(si), has_tex, use_clamp, 0u };
            g_cmd->SetGraphicsRoot32BitConstants(3u, 4u, draw_consts, 0u);
            g_cmd->SetGraphicsRootDescriptorTable(4u, SrvGpuHandle(srv_idx));
            g_cmd->DrawInstanced(6u, 1u, 0u, 0u);
        }
    } else {
        const float clear_color[4] = { 0.05f, 0.06f, 0.09f, 1.0f };
        g_cmd->ClearRenderTargetView(color_rtv, clear_color, 0u, nullptr);
        g_cmd->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 0.0f, 0u, 0u, nullptr);

        D3D12_CPU_DESCRIPTOR_HANDLE rtvs[2] = { color_rtv, pick_rtv };
        g_cmd->OMSetRenderTargets(2u, rtvs, FALSE, &dsv);

        g_cmd->SetGraphicsRootSignature(g_root_sig_3d);
        g_cmd->SetGraphicsRootConstantBufferView(0u, fc.cb_buf->GetGPUVirtualAddress());
        g_cmd->SetGraphicsRootShaderResourceView(1u, fc.inst_buf->GetGPUVirtualAddress());
        g_cmd->SetGraphicsRootShaderResourceView(2u, fc.light_buf->GetGPUVirtualAddress());
        g_cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        for (size_t i = 0u; i < clamped_inst; ++i) {
            const auto it = g_meshes.find(instances[i].mesh_id);
            if (it == g_meshes.end() || it->second.index_count == 0u) continue;
            const GpuMesh& mesh = it->second;

            uint32_t srv_idx = g_default_white_tex.srv_index;
            uint32_t has_tex = 0u;
            uint32_t use_clamp = 0u;
            if (instances[i].tex_id != 0u) {
                const auto tit = g_textures.find(instances[i].tex_id);
                if (tit != g_textures.end()) {
                    srv_idx = tit->second.srv_index;
                    has_tex = 1u;
                    use_clamp = tit->second.clamp_edge ? 1u : 0u;
                }
            }

            const uint32_t draw_consts[4] = { static_cast<uint32_t>(i), has_tex, use_clamp, 0u };
            g_cmd->SetGraphicsRoot32BitConstants(3u, 4u, draw_consts, 0u);
            g_cmd->SetGraphicsRootDescriptorTable(4u, SrvGpuHandle(srv_idx));
            g_cmd->IASetVertexBuffers(0u, 1u, &mesh.vb_view);
            g_cmd->IASetIndexBuffer(&mesh.ib_view);
            g_cmd->DrawIndexedInstanced(mesh.index_count, 1u, 0u, 0, 0u);
        }
    }

    // Copy R32_UINT pick target to this frame's staging readback buffer.
    if (fc.pick_readback) {
        D3D12_RESOURCE_BARRIER pick_bar = {};
        pick_bar.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        pick_bar.Transition.pResource = g_pick_buf;
        pick_bar.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        pick_bar.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
        pick_bar.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        g_cmd->ResourceBarrier(1u, &pick_bar);

        D3D12_TEXTURE_COPY_LOCATION src_loc = {};
        src_loc.pResource = g_pick_buf;
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src_loc.SubresourceIndex = 0u;

        D3D12_TEXTURE_COPY_LOCATION dst_loc = {};
        dst_loc.pResource = fc.pick_readback;
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst_loc.PlacedFootprint.Offset = 0u;
        dst_loc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R32_UINT;
        dst_loc.PlacedFootprint.Footprint.Width = static_cast<UINT>(g_width);
        dst_loc.PlacedFootprint.Footprint.Height = static_cast<UINT>(g_height);
        dst_loc.PlacedFootprint.Footprint.Depth = 1u;
        dst_loc.PlacedFootprint.Footprint.RowPitch = fc.pick_row_pitch;
        g_cmd->CopyTextureRegion(&dst_loc, 0u, 0u, 0u, &src_loc, nullptr);

        pick_bar.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
        pick_bar.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        g_cmd->ResourceBarrier(1u, &pick_bar);
        fc.has_pick_data = true;
        g_last_pick_frame = frame_idx;
    }

    // Bind color RTV only for Dear ImGui overlay.
    g_cmd->OMSetRenderTargets(1u, &color_rtv, FALSE, nullptr);
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), g_cmd);

    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    g_cmd->ResourceBarrier(1u, &barrier);

    g_cmd->Close();
    ID3D12CommandList* lists[] = { g_cmd };
    g_queue->ExecuteCommandLists(1u, lists);
    g_swapchain->Present(1u, 0u);

    const uint64_t sig = ++g_next_fence_value;
    g_queue->Signal(g_fence, sig);
    fc.fence_value = sig;
}

uint32_t gfx_pick_entity(int32_t mouse_x, int32_t mouse_y) {
    if (mouse_x < 0 || mouse_x >= g_width || mouse_y < 0 || mouse_y >= g_height) {
        return kNoEntityId;
    }
    FrameContext& fc = g_frames[g_last_pick_frame];
    if (!fc.has_pick_data || !fc.pick_readback) {
        return kNoEntityId;
    }
    WaitForFenceValue(fc.fence_value);

    const size_t offset = static_cast<size_t>(mouse_y) * static_cast<size_t>(fc.pick_row_pitch)
                        + static_cast<size_t>(mouse_x) * sizeof(uint32_t);
    const D3D12_RANGE read_range = { offset, offset + sizeof(uint32_t) };
    uint8_t* mapped = nullptr;
    if (FAILED(fc.pick_readback->Map(0u, &read_range, reinterpret_cast<void**>(&mapped))) || !mapped) {
        return kNoEntityId;
    }
    uint32_t raw_id = 0u;
    std::memcpy(&raw_id, mapped + offset, sizeof(uint32_t));
    const D3D12_RANGE empty_write = { 0u, 0u };
    fc.pick_readback->Unmap(0u, &empty_write);
    return (raw_id == 0u) ? kNoEntityId : (raw_id - 1u);
}

int32_t gfx_readback_rgba(uint8_t* out_rgba, size_t out_len, int32_t width, int32_t height) {
    // Windows DX12 stub; RGBA screenshot verification runs on Linux backend.
    (void)out_rgba;
    (void)out_len;
    (void)width;
    (void)height;
    return -1;
}

void gfx_shutdown(void) {
    WaitForGpuIdle();
    DrainRetiredResources(true);

    for (PendingTexUpload& up : g_pending_tex_uploads) {
        if (up.staging) up.staging->Release();
    }
    g_pending_tex_uploads.clear();

    for (auto& kv : g_textures) {
        if (kv.second.res) kv.second.res->Release();
        if (kv.second.srv_index != UINT32_MAX) SrvFreeSlot(kv.second.srv_index);
    }
    g_textures.clear();

    if (g_default_white_tex.res) {
        g_default_white_tex.res->Release();
        g_default_white_tex.res = nullptr;
    }
    if (g_default_white_tex.srv_index != UINT32_MAX) {
        SrvFreeSlot(g_default_white_tex.srv_index);
        g_default_white_tex.srv_index = UINT32_MAX;
    }

    if (ImGui::GetCurrentContext()) {
        ImGui_ImplDX12_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }

    for (auto& kv : g_meshes) {
        if (kv.second.vb) kv.second.vb->Release();
        if (kv.second.ib) kv.second.ib->Release();
    }
    g_meshes.clear();

    for (UINT i = 0u; i < kFramesInFlight; ++i) {
        FrameContext& fc = g_frames[i];
        if (fc.light2d_buf) { fc.light2d_buf->Unmap(0u, nullptr); fc.light2d_buf->Release(); fc.light2d_buf = nullptr; fc.light2d_mapped = nullptr; }
        if (fc.sprite_buf)  { fc.sprite_buf->Unmap(0u, nullptr);  fc.sprite_buf->Release();  fc.sprite_buf = nullptr;  fc.sprite_mapped = nullptr; }
        if (fc.light_buf)   { fc.light_buf->Unmap(0u, nullptr);   fc.light_buf->Release();   fc.light_buf = nullptr;   fc.light_mapped = nullptr; }
        if (fc.inst_buf)    { fc.inst_buf->Unmap(0u, nullptr);    fc.inst_buf->Release();    fc.inst_buf = nullptr;    fc.inst_mapped = nullptr; }
        if (fc.cb_buf)      { fc.cb_buf->Unmap(0u, nullptr);      fc.cb_buf->Release();      fc.cb_buf = nullptr;      fc.cb_mapped = nullptr; }
        if (fc.cmd_alloc)   { fc.cmd_alloc->Release(); fc.cmd_alloc = nullptr; }
    }

    ReleaseSizeDependentTargets();

    if (g_fence_event) { CloseHandle(g_fence_event); g_fence_event = nullptr; }
    if (g_pso_2d_add) { g_pso_2d_add->Release(); g_pso_2d_add = nullptr; }
    if (g_pso_2d) { g_pso_2d->Release(); g_pso_2d = nullptr; }
    if (g_root_sig_2d) { g_root_sig_2d->Release(); g_root_sig_2d = nullptr; }
    if (g_pso_3d_wire) { g_pso_3d_wire->Release(); g_pso_3d_wire = nullptr; }
    if (g_pso_3d) { g_pso_3d->Release(); g_pso_3d = nullptr; }
    if (g_root_sig_3d) { g_root_sig_3d->Release(); g_root_sig_3d = nullptr; }
    if (g_srv_heap) { g_srv_heap->Release(); g_srv_heap = nullptr; }
    if (g_dsv_heap) { g_dsv_heap->Release(); g_dsv_heap = nullptr; }
    if (g_fence) { g_fence->Release(); g_fence = nullptr; }
    if (g_cmd) { g_cmd->Release(); g_cmd = nullptr; }
    if (g_rtv_heap) { g_rtv_heap->Release(); g_rtv_heap = nullptr; }
    if (g_swapchain) { g_swapchain->Release(); g_swapchain = nullptr; }
    if (g_queue) { g_queue->Release(); g_queue = nullptr; }
    if (g_device) { g_device->Release(); g_device = nullptr; }
    if (g_hwnd) { DestroyWindow(g_hwnd); g_hwnd = nullptr; }
    g_sprite_order.clear();
    g_srv_free_list.clear();
}

} // extern "C"
