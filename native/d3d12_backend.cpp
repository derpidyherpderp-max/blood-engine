#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include "blood_engine_abi.h"

#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_win32.h"
#include "imgui/backends/imgui_impl_dx12.h"

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "ole32.lib")

// Complementary ABI sanity checks referencing blood_engine_abi.h directly (all 24 M7 structs).
static_assert(sizeof(MeshVertex) == 32 && alignof(MeshVertex) == 4, "MeshVertex ABI mismatch");
static_assert(sizeof(RenderInstance) == 112 && alignof(RenderInstance) == 4, "RenderInstance ABI mismatch");
static_assert(sizeof(CameraFrame) == 160 && alignof(CameraFrame) == 4, "CameraFrame ABI mismatch");
static_assert(sizeof(GpuLight) == 48 && alignof(GpuLight) == 4, "GpuLight ABI mismatch");
static_assert(sizeof(PostProcessConfig) == 48 && alignof(PostProcessConfig) == 4, "PostProcessConfig ABI mismatch");
static_assert(sizeof(Sprite2DInstance) == 64 && alignof(Sprite2DInstance) == 4, "Sprite2DInstance ABI mismatch");
static_assert(sizeof(Light2DInstance) == 36 && alignof(Light2DInstance) == 4, "Light2DInstance ABI mismatch");
static_assert(sizeof(ParticleInstance) == 48 && alignof(ParticleInstance) == 4, "ParticleInstance ABI mismatch");
static_assert(sizeof(DebugLine3D) == 48 && alignof(DebugLine3D) == 4, "DebugLine3D ABI mismatch");
static_assert(sizeof(InputSnapshot) == 60 && alignof(InputSnapshot) == 4, "InputSnapshot ABI mismatch");
static_assert(sizeof(EditorUiState) == 144 && alignof(EditorUiState) == 8, "EditorUiState ABI mismatch");
static_assert(sizeof(HierarchyItem) == 48 && alignof(HierarchyItem) == 4, "HierarchyItem ABI mismatch");
static_assert(sizeof(AssetEntry) == 80 && alignof(AssetEntry) == 4, "AssetEntry ABI mismatch");
static_assert(sizeof(ConsoleEntry) == 132 && alignof(ConsoleEntry) == 1, "ConsoleEntry ABI mismatch");
static_assert(sizeof(AudioMixerState) == 96 && alignof(AudioMixerState) == 4, "AudioMixerState ABI mismatch");
static_assert(sizeof(ScriptStudioState) == 64 && alignof(ScriptStudioState) == 4, "ScriptStudioState ABI mismatch");
static_assert(sizeof(UiQuad2D) == 64 && alignof(UiQuad2D) == 4, "UiQuad2D ABI mismatch");
static_assert(sizeof(WorldStudioState) == 80 && alignof(WorldStudioState) == 4, "WorldStudioState ABI mismatch");
static_assert(sizeof(ProfilerState) == 160 && alignof(ProfilerState) == 8, "ProfilerState ABI mismatch");
static_assert(sizeof(ExportPakState) == 96 && alignof(ExportPakState) == 8, "ExportPakState ABI mismatch");
static_assert(sizeof(CollaboratorBadge) == 48 && alignof(CollaboratorBadge) == 4, "CollaboratorBadge ABI mismatch");
static_assert(offsetof(CollaboratorBadge, peer_id) == 0, "CollaboratorBadge.peer_id offset mismatch");
static_assert(offsetof(CollaboratorBadge, locked_entity_id) == 4, "CollaboratorBadge.locked_entity_id offset mismatch");
static_assert(offsetof(CollaboratorBadge, color_r) == 8, "CollaboratorBadge.color_r offset mismatch");
static_assert(offsetof(CollaboratorBadge, color_g) == 12, "CollaboratorBadge.color_g offset mismatch");
static_assert(offsetof(CollaboratorBadge, color_b) == 16, "CollaboratorBadge.color_b offset mismatch");
static_assert(offsetof(CollaboratorBadge, active) == 20, "CollaboratorBadge.active offset mismatch");
static_assert(offsetof(CollaboratorBadge, role) == 21, "CollaboratorBadge.role offset mismatch");
static_assert(offsetof(CollaboratorBadge, name) == 24, "CollaboratorBadge.name offset mismatch");
static_assert(sizeof(NetCoDevState) == 144 && alignof(NetCoDevState) == 8, "NetCoDevState ABI mismatch");
static_assert(offsetof(NetCoDevState, bnet_packets_sent) == 0, "NetCoDevState.bnet_packets_sent offset mismatch");
static_assert(offsetof(NetCoDevState, bnet_packets_recv) == 8, "NetCoDevState.bnet_packets_recv offset mismatch");
static_assert(offsetof(NetCoDevState, lamport_clock) == 16, "NetCoDevState.lamport_clock offset mismatch");
static_assert(offsetof(NetCoDevState, rtt_ms) == 24, "NetCoDevState.rtt_ms offset mismatch");
static_assert(offsetof(NetCoDevState, peer_count) == 40, "NetCoDevState.peer_count offset mismatch");
static_assert(offsetof(NetCoDevState, relay_active) == 76, "NetCoDevState.relay_active offset mismatch");
static_assert(offsetof(NetCoDevState, last_chat_msg) == 88, "NetCoDevState.last_chat_msg offset mismatch");
static_assert(offsetof(NetCoDevState, nat_mode) == 136, "NetCoDevState.nat_mode offset mismatch");
static_assert(sizeof(ExtensionInfo) == 64 && alignof(ExtensionInfo) == 4, "ExtensionInfo ABI mismatch");
static_assert(offsetof(ExtensionInfo, ext_index) == 0, "ExtensionInfo.ext_index offset mismatch");
static_assert(offsetof(ExtensionInfo, api_major) == 4, "ExtensionInfo.api_major offset mismatch");
static_assert(offsetof(ExtensionInfo, api_minor) == 6, "ExtensionInfo.api_minor offset mismatch");
static_assert(offsetof(ExtensionInfo, enabled) == 8, "ExtensionInfo.enabled offset mismatch");
static_assert(offsetof(ExtensionInfo, has_panel) == 9, "ExtensionInfo.has_panel offset mismatch");
static_assert(offsetof(ExtensionInfo, has_gizmo) == 10, "ExtensionInfo.has_gizmo offset mismatch");
static_assert(offsetof(ExtensionInfo, has_importer) == 11, "ExtensionInfo.has_importer offset mismatch");
static_assert(offsetof(ExtensionInfo, id) == 12, "ExtensionInfo.id offset mismatch");
static_assert(offsetof(ExtensionInfo, title) == 36, "ExtensionInfo.title offset mismatch");
static_assert(sizeof(HubSdkState) == 128 && alignof(HubSdkState) == 4, "HubSdkState ABI mismatch");
static_assert(offsetof(HubSdkState, project_count) == 0, "HubSdkState.project_count offset mismatch");
static_assert(offsetof(HubSdkState, kit_count) == 4, "HubSdkState.kit_count offset mismatch");
static_assert(offsetof(HubSdkState, install_count) == 8, "HubSdkState.install_count offset mismatch");
static_assert(offsetof(HubSdkState, ext_total) == 12, "HubSdkState.ext_total offset mismatch");
static_assert(offsetof(HubSdkState, ext_enabled) == 16, "HubSdkState.ext_enabled offset mismatch");
static_assert(offsetof(HubSdkState, ext_gizmo_lines) == 20, "HubSdkState.ext_gizmo_lines offset mismatch");
static_assert(offsetof(HubSdkState, selected_kit) == 24, "HubSdkState.selected_kit offset mismatch");
static_assert(offsetof(HubSdkState, active_starter_kit) == 25, "HubSdkState.active_starter_kit offset mismatch");
static_assert(offsetof(HubSdkState, hub_tab) == 26, "HubSdkState.hub_tab offset mismatch");
static_assert(offsetof(HubSdkState, show_hub_modal) == 27, "HubSdkState.show_hub_modal offset mismatch");
static_assert(offsetof(HubSdkState, show_ext_gizmos) == 28, "HubSdkState.show_ext_gizmos offset mismatch");
static_assert(offsetof(HubSdkState, act_launch_kit) == 29, "HubSdkState.act_launch_kit offset mismatch");
static_assert(offsetof(HubSdkState, act_scaffold_kit) == 30, "HubSdkState.act_scaffold_kit offset mismatch");
static_assert(offsetof(HubSdkState, act_toggle_ext_idx) == 31, "HubSdkState.act_toggle_ext_idx offset mismatch");
static_assert(offsetof(HubSdkState, active_project_name) == 32, "HubSdkState.active_project_name offset mismatch");
static_assert(offsetof(HubSdkState, install_summary) == 64, "HubSdkState.install_summary offset mismatch");
static_assert(offsetof(HubSdkState, last_status_msg) == 96, "HubSdkState.last_status_msg offset mismatch");

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

constexpr UINT kFramesInFlight = 3u;
constexpr uint32_t kMaxInstances = 8192u;
constexpr uint32_t kMaxLights = 64u;
constexpr uint32_t kMaxSprites = 4096u;
constexpr uint32_t kMaxLights2D = 64u;
constexpr uint32_t kMaxParticles = 4096u;
constexpr uint32_t kMaxDebugLines = 4096u;
constexpr uint32_t kMaxUiQuads = 256u;
constexpr UINT kSrvHeapCapacity = 4096u;
// RTV heap: [0..2] swapchain backbuffers, [3] RT3 pick/entity_id, [4..6] Deferred G-Buffer RT0..RT2.
constexpr UINT kRtvCount = kFramesInFlight + 4u;
constexpr UINT kPickRtvIndex = kFramesInFlight;
constexpr UINT kGBuf0RtvIndex = kFramesInFlight + 1u;
constexpr UINT kGBuf1RtvIndex = kFramesInFlight + 2u;
constexpr UINT kGBuf2RtvIndex = kFramesInFlight + 3u;
// Permanently reserved contiguous SRV slots [0..4] for Deferred Lighting (t5..t9).
constexpr UINT kGBufSrvBase = 0u;
constexpr UINT kGBufSrvCount = 5u;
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
    ID3D12Resource* particle_buf = nullptr;
    ParticleInstance* particle_mapped = nullptr;
    ID3D12Resource* line_buf = nullptr;
    DebugLine3D* line_mapped = nullptr;
    ID3D12Resource* ui_quad_buf = nullptr;
    UiQuad2D* ui_quad_mapped = nullptr;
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
    uint32_t srv_index = UINT32_MAX;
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
    float  uv_scale;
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
        float uv_s = (inst.uv_scale > 0.0) ? inst.uv_scale : 1.0;
        float2 scaled_uv = p.uv * uv_s;
        float4 texel = (g_use_clamp != 0u)
            ? g_albedo_tex.SampleLevel(g_samp_clamp, scaled_uv, 0.0)
            : g_albedo_tex.SampleLevel(g_samp_wrap, scaled_uv, 0.0);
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

// Deferred Geometry Pass (MRT: RT0=Albedo+Metallic, RT1=WorldNormal+Roughness, RT2=WorldPos+Emissive, RT3=EntityId).
const char* kDeferredGBufferShaderSrc = R"(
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
    float  uv_scale;
};

StructuredBuffer<GpuRenderInstance> g_instances : register(t0);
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

struct PSGBufferOut {
    float4 rt0_albedo_metal : SV_TARGET0;
    float4 rt1_norm_rough   : SV_TARGET1;
    float4 rt2_pos_emissive : SV_TARGET2;
    uint   rt3_pick_id      : SV_TARGET3;
};

float3 SrgbToLinear(float3 c) {
    c = saturate(c);
    float3 lo = c / 12.92;
    float3 hi = pow(max((c + 0.055) / 1.055, 1e-6), 2.4);
    return lerp(lo, hi, step(0.04045, c));
}

float3 LinearToSrgb(float3 c) {
    c = saturate(c);
    float3 lo = c * 12.92;
    float3 hi = 1.055 * pow(max(c, 1e-6), 1.0 / 2.4) - 0.055;
    return lerp(lo, hi, step(0.0031308, c));
}

PSIn VSGBuffer(VSIn v) {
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

PSGBufferOut PSGBuffer(PSIn p) {
    GpuRenderInstance inst = g_instances[p.inst_index];
    float3 albedo = saturate(inst.albedo);
    if (g_has_tex != 0u) {
        float uv_s = (inst.uv_scale > 0.0) ? inst.uv_scale : 1.0;
        float2 scaled_uv = p.uv * uv_s;
        float4 texel = (g_use_clamp != 0u)
            ? g_albedo_tex.SampleLevel(g_samp_clamp, scaled_uv, 0.0)
            : g_albedo_tex.SampleLevel(g_samp_wrap, scaled_uv, 0.0);
        albedo *= SrgbToLinear(texel.rgb);
    }

    float3 v = eye_pos - p.world_pos;
    float v_len = length(v);
    v = (v_len > 1e-5) ? (v / v_len) : float3(0.0, 0.0, 1.0);
    float3 n = (dot(p.world_n, p.world_n) > 1e-8) ? normalize(p.world_n) : float3(0.0, 1.0, 0.0);
    if (dot(n, v) < 0.0) n = -n;

    PSGBufferOut o;
    o.rt0_albedo_metal = float4(LinearToSrgb(albedo), saturate(inst.metallic));
    o.rt1_norm_rough   = float4(n, clamp(inst.roughness, 0.045, 1.0));
    o.rt2_pos_emissive = float4(p.world_pos, max(inst.emissive, 0.0));
    o.rt3_pick_id      = (inst.entity_id == 0xFFFFFFFFu) ? 0u : (inst.entity_id + 1u);
    return o;
}
)";

// Deferred Fullscreen Lighting + SSAO + ACES Filmic resolve pass.
const char* kDeferredLightingShaderSrc = R"(
static const float PI = 3.14159265359;
static const uint MAX_LIGHTS = 64u;
static const uint POST_FLAG_IBL = 2u;
static const uint POST_FLAG_SSAO = 4u;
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

struct GpuLightRec {
    float3 pos;
    float  range;
    float3 color;
    float  intensity;
    float3 dir;
    uint   kind;
};

StructuredBuffer<GpuLightRec> g_lights    : register(t1);
Texture2D<float4>             g_gbuf_rt0  : register(t5);
Texture2D<float4>             g_gbuf_rt1  : register(t6);
Texture2D<float4>             g_gbuf_rt2  : register(t7);
Texture2D<float>              g_depth_tex : register(t8);
Texture2D<uint>               g_pick_tex  : register(t9);

struct VSFsOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

VSFsOut VSFullscreen(uint vid : SV_VertexID) {
    float2 uv = float2((vid << 1u) & 2u, vid & 2u);
    VSFsOut o;
    o.pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    o.uv = uv;
    return o;
}

float3 SrgbToLinear(float3 c) {
    c = saturate(c);
    float3 lo = c / 12.92;
    float3 hi = pow(max((c + 0.055) / 1.055, 1e-6), 2.4);
    return lerp(lo, hi, step(0.04045, c));
}

float3 LinearToSrgb(float3 c) {
    c = saturate(c);
    float3 lo = c * 12.92;
    float3 hi = 1.055 * pow(max(c, 1e-6), 1.0 / 2.4) - 0.055;
    return lerp(lo, hi, step(0.0031308, c));
}

float3 AcesFilmic(float3 c) {
    c = max(c, 0.0);
    return saturate((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14));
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

float ComputeSsao(int px, int py, float center_dist) {
    static const int2 kOffsets[8] = {
        int2(1, 0), int2(-1, 0), int2(0, 1), int2(0, -1),
        int2(1, 1), int2(-1, 1), int2(1, -1), int2(-1, -1)
    };
    float radius = clamp(ssao_radius, 0.05, 4.0);
    float strength = clamp(ssao_strength, 0.0, 3.0);
    if (strength <= 0.001) return 1.0;

    int step_px = clamp((int)round(radius * 18.0 / max(center_dist * 0.30, 1.0)), 2, 10);
    int max_x = max((int)viewport_w - 1, 0);
    int max_y = max((int)viewport_h - 1, 0);
    float max_delta = radius * 2.4;
    float min_delta = 0.035;
    float occ = 0.0;

    [unroll]
    for (int i = 0; i < 8; ++i) {
        int sx = clamp(px + kOffsets[i].x * step_px, 0, max_x);
        int sy = clamp(py + kOffsets[i].y * step_px, 0, max_y);
        int3 sc = int3(sx, sy, 0);
        if (g_depth_tex.Load(sc) <= 0.0) continue;
        float ds = length(g_gbuf_rt2.Load(sc).xyz - eye_pos);
        float delta = center_dist - ds;
        if (delta > min_delta && delta < max_delta) {
            float w = 1.0 - (delta / max_delta);
            occ += w * w;
        }
    }
    return clamp(1.0 - (occ * 0.125) * strength * 1.15, 0.32, 1.0);
}

float4 PSDeferredLight(VSFsOut p) : SV_TARGET0 {
    int px = (int)p.pos.x;
    int py = (int)p.pos.y;
    int3 coord = int3(px, py, 0);
    float depth = g_depth_tex.Load(coord);

    if (depth <= 0.0) {
        float v_sky = saturate(p.uv.y);
        float3 sky;
        if (cb_pad0 > 0.5) {
            float3 day_zenith = float3(0.14, 0.34, 0.68);
            float3 day_azure = float3(0.36, 0.62, 0.88);
            float3 day_horizon = float3(0.76, 0.85, 0.94);
            float3 day_nadir = float3(0.18, 0.24, 0.28);
            if (v_sky < 0.32) {
                sky = lerp(day_zenith, day_azure, pow(max(saturate(v_sky / 0.32), 1e-6), 0.85));
            } else if (v_sky < 0.58) {
                sky = lerp(day_azure, day_horizon, pow(max(saturate((v_sky - 0.32) / 0.26), 1e-6), 1.15));
            } else {
                sky = lerp(day_horizon, day_nadir, pow(max(saturate((v_sky - 0.58) / 0.42), 1e-6), 0.80));
            }
        } else {
            float3 zenith = float3(0.020, 0.026, 0.046);
            float3 horizon = float3(0.078, 0.098, 0.148);
            float3 nadir = float3(0.026, 0.030, 0.046);
            sky = (v_sky < 0.62)
                ? lerp(zenith, horizon, pow(max(saturate(v_sky / 0.62), 1e-6), 1.35))
                : lerp(horizon, nadir, pow(max(saturate((v_sky - 0.62) / 0.38), 1e-6), 0.90));
        }
        if (shading_mode == 3u) {
            uint vw = max((uint)viewport_w, 1u);
            uint vh = max((uint)viewport_h, 1u);
            bool ch = (((uint)max(py, 0) * CLUSTER_Y) % vh) < CLUSTER_Y;
            bool cv = (((uint)max(px, 0) * CLUSTER_X) % vw) < CLUSTER_X;
            if (ch || cv) sky = lerp(sky, float3(0.18, 0.24, 0.36), 0.45);
        }
        float exp_sky = clamp(exposure, 0.05, 16.0);
        return float4(LinearToSrgb((shading_mode == 0u) ? AcesFilmic(sky * exp_sky) : saturate(sky)), 1.0);
    }

    float4 rt0 = g_gbuf_rt0.Load(coord);
    float4 rt1 = g_gbuf_rt1.Load(coord);
    float4 rt2 = g_gbuf_rt2.Load(coord);
    uint raw_pick = g_pick_tex.Load(coord);
    uint entity_id = (raw_pick == 0u) ? 0xFFFFFFFFu : (raw_pick - 1u);

    float3 albedo = SrgbToLinear(rt0.rgb);
    float metallic = saturate(rt0.a);
    float3 n = (dot(rt1.xyz, rt1.xyz) > 1e-8) ? normalize(rt1.xyz) : float3(0.0, 1.0, 0.0);
    float roughness = clamp(rt1.a, 0.045, 1.0);
    float3 world_pos = rt2.xyz;
    float emissive = max(rt2.a, 0.0);

    float3 to_eye = eye_pos - world_pos;
    float dist_eye = length(to_eye);
    float3 v = (dist_eye > 1e-5) ? (to_eye / dist_eye) : float3(0.0, 0.0, 1.0);
    if (dot(n, v) < 0.0) n = -n;

    if (shading_mode == 1u) {
        return float4(saturate(n * 0.5 + 0.5), 1.0);
    }
    if (shading_mode == 2u) {
        float3 wire_col = (entity_id != 0xFFFFFFFFu && entity_id == selected_entity_id)
            ? float3(1.0, 0.78, 0.22)
            : float3(0.24, 0.90, 1.0);
        return float4(LinearToSrgb(wire_col), 1.0);
    }

    float sun_len = length(sun_dir);
    float3 l_sun = (sun_len > 1e-5) ? (sun_dir / sun_len) : normalize(float3(0.52, 0.80, 0.42));

    if (shading_mode == 3u) {
        uint tile_x = min((uint)(max(p.pos.x, 0.0) * (float)CLUSTER_X / max(viewport_w, 1.0)), CLUSTER_X - 1u);
        uint tile_y = min((uint)(max(p.pos.y, 0.0) * (float)CLUSTER_Y / max(viewport_h, 1.0)), CLUSTER_Y - 1u);
        float nz = max(near_z, 0.05);
        float log_t = saturate(log(max(max(dist_eye, 0.05) / nz, 1.0)) / log(60.0 / nz));
        uint slice_z = min((uint)(log_t * (float)CLUSTER_Z), CLUSTER_Z - 1u);
        uint local_lights = 0u;
        uint n_lights = min(light_count, MAX_LIGHTS);
        for (uint li = 0u; li < n_lights; ++li) {
            GpuLightRec gl = g_lights[li];
            if (gl.intensity <= 0.0) continue;
            if (gl.kind == 0u) local_lights++;
            else if (length(gl.pos - world_pos) <= max(gl.range, 0.1) * 1.15) local_lights++;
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
        return float4(LinearToSrgb(saturate(col_c)), 1.0);
    }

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
            float3 to_l = gl.pos - world_pos;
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

    if (emissive > 0.0) {
        float bloom_boost = ((post_flags & POST_FLAG_BLOOM) != 0u) ? (1.0 + max(bloom_intensity, 0.0) * 0.35) : 1.0;
        color += albedo * (emissive * bloom_boost);
    }

    if (entity_id != 0xFFFFFFFFu && entity_id == selected_entity_id) {
        float rim = pow(max(saturate(1.0 - ndotv), 1e-6), 2.2);
        float3 sel_tint = float3(1.0, 0.72, 0.16);
        color = lerp(color, color + sel_tint * 0.22, 0.35) + sel_tint * (rim * 1.10);
    }

    if ((post_flags & POST_FLAG_SSAO) != 0u) {
        color *= ComputeSsao(px, py, dist_eye);
    }

    float fd = clamp(fog_density, 0.0, 2.0);
    if (fd > 0.0) {
        float fog_t = clamp(1.0 - exp(-fd * dist_eye), 0.0, 0.85);
        color = lerp(color, clamp(fog_color, 0.0, 10.0), fog_t);
    }

    float exp_val = clamp(exposure, 0.05, 16.0);
    return float4(LinearToSrgb(AcesFilmic(color * exp_val)), 1.0);
}
)";

// Forward+ open-world 3-stop daytime sky shader (matches Deferred PSDeferredLight sky gradient).
const char* kForwardSkyShaderSrc = R"(
cbuffer FrameCb : register(b0) {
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

#define CLUSTER_X 16u
#define CLUSTER_Y 9u

struct VSFsOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

VSFsOut VSForwardSky(uint vid : SV_VertexID) {
    float2 uv = float2((vid << 1u) & 2u, vid & 2u);
    VSFsOut o;
    o.pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    o.uv = uv;
    return o;
}

float3 LinearToSrgb(float3 c) {
    c = saturate(c);
    float3 lo = c * 12.92;
    float3 hi = 1.055 * pow(max(c, 1e-6), 1.0 / 2.4) - 0.055;
    return lerp(lo, hi, step(0.0031308, c));
}

float3 AcesFilmic(float3 c) {
    c = max(c, 0.0);
    return saturate((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14));
}

float4 PSForwardSky(VSFsOut p) : SV_TARGET0 {
    float v_sky = saturate(p.uv.y);
    float3 sky;
    if (cb_pad0 > 0.5) {
        float3 day_zenith = float3(0.14, 0.34, 0.68);
        float3 day_azure = float3(0.36, 0.62, 0.88);
        float3 day_horizon = float3(0.76, 0.85, 0.94);
        float3 day_nadir = float3(0.18, 0.24, 0.28);
        if (v_sky < 0.32) {
            sky = lerp(day_zenith, day_azure, pow(max(saturate(v_sky / 0.32), 1e-6), 0.85));
        } else if (v_sky < 0.58) {
            sky = lerp(day_azure, day_horizon, pow(max(saturate((v_sky - 0.32) / 0.26), 1e-6), 1.15));
        } else {
            sky = lerp(day_horizon, day_nadir, pow(max(saturate((v_sky - 0.58) / 0.42), 1e-6), 0.80));
        }
    } else {
        float3 zenith = float3(0.020, 0.026, 0.046);
        float3 horizon = float3(0.078, 0.098, 0.148);
        float3 nadir = float3(0.026, 0.030, 0.046);
        sky = (v_sky < 0.62)
            ? lerp(zenith, horizon, pow(max(saturate(v_sky / 0.62), 1e-6), 1.35))
            : lerp(horizon, nadir, pow(max(saturate((v_sky - 0.62) / 0.38), 1e-6), 0.90));
    }
    if (shading_mode == 3u) {
        int px = (int)p.pos.x;
        int py = (int)p.pos.y;
        uint vw = max((uint)viewport_w, 1u);
        uint vh = max((uint)viewport_h, 1u);
        bool ch = (((uint)max(py, 0) * CLUSTER_Y) % vh) < CLUSTER_Y;
        bool cv = (((uint)max(px, 0) * CLUSTER_X) % vw) < CLUSTER_X;
        if (ch || cv) sky = lerp(sky, float3(0.18, 0.24, 0.36), 0.45);
    }
    float exp_sky = clamp(exposure, 0.05, 16.0);
    return float4(LinearToSrgb((shading_mode == 0u) ? AcesFilmic(sky * exp_sky) : saturate(sky)), 1.0);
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

// GPU Compute particle simulation shader (cs_5_0, [numthreads(64,1,1)], matching ParticleInstance 48B).
const char* kParticleComputeShaderSrc = R"(
struct GpuParticle {
    float3 pos;
    float  size;
    float3 vel;
    float  age_norm;
    float4 color;
};

cbuffer ParticleSimCB : register(b0) {
    uint  g_particle_count;
    float g_dt;
    float g_wind_x;
    float g_wind_z;
};

RWStructuredBuffer<GpuParticle> g_particles_uav : register(u0);

[numthreads(64, 1, 1)]
void CSParticleSim(uint3 dtid : SV_DispatchThreadID) {
    uint idx = dtid.x;
    if (idx >= g_particle_count) return;

    GpuParticle p = g_particles_uav[idx];
    float drag = max(1.0 - 0.15 * g_dt, 0.5);
    p.vel.x = p.vel.x * drag + g_wind_x * g_dt;
    p.vel.z = p.vel.z * drag + g_wind_z * g_dt;
    p.pos += p.vel * g_dt;
    p.age_norm = saturate(p.age_norm + g_dt * 0.25);
    g_particles_uav[idx] = p;
}
)";

// 3D reverse-Z depth-tested debug line shader (NavMesh grid flags==0, A* funnel path flags==1).
const char* kDebugLineShaderSrc = R"(
cbuffer FrameCB : register(b0) {
    float4 vp_c0;
    float4 vp_c1;
    float4 vp_c2;
    float4 vp_c3;
};

struct GpuDebugLine {
    float3 p0;
    float  width;
    float3 p1;
    uint   flags;
    float4 color;
};

StructuredBuffer<GpuDebugLine> g_lines : register(t0);

struct VSLineOut {
    float4 pos   : SV_POSITION;
    float4 color : COLOR0;
};

VSLineOut VSLine(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    GpuDebugLine ln = g_lines[iid];
    float3 wp = (vid == 0u) ? ln.p0 : ln.p1;
    float4 clip = vp_c0 * wp.x + vp_c1 * wp.y + vp_c2 * wp.z + vp_c3;
    float bias = (ln.flags == 1u) ? 0.0018 : 0.0012;
    clip.z = min(clip.z + bias * clip.w, clip.w);

    VSLineOut o;
    o.pos = clip;
    o.color = saturate(ln.color);
    return o;
}

float4 PSLine(VSLineOut p) : SV_TARGET0 {
    return p.color;
}
)";

// Camera-facing additive soft radial glow particle billboard shader.
const char* kParticleBillboardShaderSrc = R"(
cbuffer FrameCB : register(b0) {
    float4 vp_c0;
    float4 vp_c1;
    float4 vp_c2;
    float4 vp_c3;
};

struct GpuParticle {
    float3 pos;
    float  size;
    float3 vel;
    float  age_norm;
    float4 color;
};

StructuredBuffer<GpuParticle> g_particles : register(t0);

struct VSParticleOut {
    float4 pos   : SV_POSITION;
    float2 uv    : TEXCOORD0;
    float4 color : COLOR0;
};

VSParticleOut VSParticle(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    GpuParticle pt = g_particles[iid];
    float2 corner;
    if (vid == 0u) corner = float2(-1.0, -1.0);
    else if (vid == 1u) corner = float2( 1.0, -1.0);
    else if (vid == 2u) corner = float2( 1.0,  1.0);
    else if (vid == 3u) corner = float2(-1.0, -1.0);
    else if (vid == 4u) corner = float2( 1.0,  1.0);
    else corner = float2(-1.0,  1.0);

    float3 row0 = float3(vp_c0.x, vp_c1.x, vp_c2.x);
    float3 row1 = float3(vp_c0.y, vp_c1.y, vp_c2.y);
    float r0_len = length(row0);
    float r1_len = length(row1);
    float3 right_dir = (r0_len > 1e-5) ? (row0 / r0_len) : float3(1.0, 0.0, 0.0);
    float3 up_dir    = (r1_len > 1e-5) ? (row1 / r1_len) : float3(0.0, 1.0, 0.0);

    float radius = max(pt.size * 0.75, 0.04);
    float3 wp = pt.pos + (right_dir * corner.x + up_dir * corner.y) * radius;
    float4 clip = vp_c0 * wp.x + vp_c1 * wp.y + vp_c2 * wp.z + vp_c3;
    clip.z = min(clip.z + 0.0008 * clip.w, clip.w);

    VSParticleOut o;
    o.pos = clip;
    o.uv = corner;
    o.color = saturate(pt.color);
    return o;
}

float4 PSParticle(VSParticleOut p) : SV_TARGET0 {
    float r2 = dot(p.uv, p.uv);
    if (r2 >= 1.0) discard;
    float rim = 1.0 - r2;
    float glow = rim * rim * 0.82 + exp(-r2 * 9.5) * 0.65;
    float core = exp(-r2 * 16.0) * 0.35;
    float3 rgb = p.color.rgb * glow + float3(1.0, 0.92, 0.70) * core;
    return float4(saturate(rgb), saturate(p.color.a * glow));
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
ID3D12Resource* g_gbuf_rt0 = nullptr; // Albedo+Metallic (R8G8B8A8_UNORM)
ID3D12Resource* g_gbuf_rt1 = nullptr; // WorldNormal+Roughness (R16G16B16A16_FLOAT)
ID3D12Resource* g_gbuf_rt2 = nullptr; // WorldPos+Emissive (R16G16B16A16_FLOAT)
FrameContext g_frames[kFramesInFlight] = {};
UINT g_last_pick_frame = 0u;

ID3D12GraphicsCommandList* g_cmd = nullptr;
ID3D12Fence* g_fence = nullptr;
HANDLE g_fence_event = nullptr;
uint64_t g_next_fence_value = 0u;

ID3D12RootSignature* g_root_sig_3d = nullptr;
ID3D12PipelineState* g_pso_3d = nullptr;
ID3D12PipelineState* g_pso_3d_wire = nullptr;
ID3D12RootSignature* g_root_sig_fwd_sky = nullptr;
ID3D12PipelineState* g_pso_fwd_sky = nullptr;

ID3D12PipelineState* g_pso_gbuf = nullptr;
ID3D12PipelineState* g_pso_gbuf_wire = nullptr;
ID3D12RootSignature* g_root_sig_def_light = nullptr;
ID3D12PipelineState* g_pso_def_light = nullptr;

ID3D12RootSignature* g_root_sig_2d = nullptr;
ID3D12PipelineState* g_pso_2d = nullptr;
ID3D12PipelineState* g_pso_2d_add = nullptr;

ID3D12Resource* g_particle_uav_buf = nullptr;
ID3D12RootSignature* g_root_sig_compute = nullptr;
ID3D12PipelineState* g_pso_particle_cs = nullptr;
ID3D12RootSignature* g_root_sig_lines = nullptr;
ID3D12PipelineState* g_pso_3d_lines = nullptr;
ID3D12RootSignature* g_root_sig_particles = nullptr;
ID3D12PipelineState* g_pso_particles = nullptr;

GpuTexture g_default_white_tex = {};
std::unordered_map<uint32_t, GpuMesh> g_meshes;
std::unordered_map<uint32_t, GpuTexture> g_textures;
std::vector<PendingTexUpload> g_pending_tex_uploads;
std::vector<RetiredResource> g_retired_resources;
std::vector<size_t> g_sprite_order;

std::vector<ParticleInstance> g_particles;
std::vector<DebugLine3D> g_debug_lines;
std::vector<DebugLine3D> g_frame_lines;
std::vector<UiQuad2D> g_ui_quads;
WorldStudioState g_world_ui = {};
bool g_has_world_ui = false;

enum class StudioWorkspace : int {
    Scene = 0,
    World = 1,
    Code = 2,
    Audio = 3,
    Ship = 4,
};

struct StudioLayout {
    float win_w = 1280.0f;
    float win_h = 720.0f;
    float header_h = 48.0f;
    float bottom_h = 34.0f;
    float left_w = 264.0f;
    float right_w = 312.0f;
    float vp_x = 264.0f;
    float vp_y = 48.0f;
    float vp_w = 704.0f;
    float vp_h = 638.0f;
};

ImFont* g_font_ui = nullptr;
ImFont* g_font_bold = nullptr;
ImFont* g_font_title = nullptr;
ImFont* g_font_mono = nullptr;

StudioWorkspace g_workspace = StudioWorkspace::Scene;
bool g_workspace_auto_synced = false;
bool g_show_left_panel = true;
bool g_show_right_panel = true;
bool g_show_studio_grid = true;
int g_bottom_tab = -1; // -1 = collapsed, 0 = Assets, 1 = Console, 2 = Timeline
int g_ship_right_tab = 0; // 0 = Profiler, 1 = Multiplayer & Co-Dev
char g_outliner_filter[64] = {};
bool g_viewport_rmb_dragging = false;

StudioLayout ComputeStudioLayout(int32_t win_w_i, int32_t win_h_i) {
    StudioLayout l;
    l.win_w = static_cast<float>(std::max<int32_t>(win_w_i, 320));
    l.win_h = static_cast<float>(std::max<int32_t>(win_h_i, 240));
    l.header_h = 48.0f;
    l.bottom_h = (g_bottom_tab >= 0) ? 196.0f : 34.0f;
    l.left_w = g_show_left_panel ? std::clamp(l.win_w * 0.19f, 244.0f, 290.0f) : 0.0f;
    l.right_w = g_show_right_panel ? std::clamp(l.win_w * 0.22f, 286.0f, 336.0f) : 0.0f;
    // Ensure center viewport stays usable on very narrow windows.
    const float max_sides = std::max(0.0f, l.win_w - 220.0f);
    if (l.left_w + l.right_w > max_sides && (l.left_w + l.right_w) > 0.0f) {
        const float s = max_sides / (l.left_w + l.right_w);
        l.left_w = std::floor(l.left_w * s);
        l.right_w = std::floor(l.right_w * s);
    }
    l.vp_x = l.left_w;
    l.vp_y = l.header_h;
    l.vp_w = std::max(120.0f, l.win_w - l.left_w - l.right_w);
    l.vp_h = std::max(120.0f, l.win_h - l.header_h - l.bottom_h);
    return l;
}

struct PendingWorldUiEdits {
    bool dirty_world_mode = false;
    bool dirty_show_navmesh = false;
    bool dirty_show_game_ui = false;
    bool dirty_show_particles = false;
    bool dirty_brush_mode = false;
    bool dirty_brush_radius = false;
    bool dirty_wind_strength = false;
    uint8_t world_mode = 0u;
    uint8_t show_navmesh = 0u;
    uint8_t show_game_ui = 0u;
    uint8_t show_particles = 0u;
    uint8_t brush_mode = 0u;
    uint8_t act_erode = 0u;
    uint8_t act_bake_nav = 0u;
    uint8_t act_rebind_demo = 0u;
    float brush_radius = 1.0f;
    float wind_strength = 0.0f;
};
PendingWorldUiEdits g_world_ui_pending = {};

constexpr UINT kQueriesPerFrame = 4u;
constexpr UINT kTotalTimestampQueries = kQueriesPerFrame * kFramesInFlight;
constexpr size_t kMaxFrameHistory = 120u;

ID3D12QueryHeap* g_timestamp_heap = nullptr;
ID3D12Resource* g_timestamp_readback = nullptr;
uint64_t g_timestamp_freq = 0u;
bool g_frame_has_timestamps[kFramesInFlight] = {};
float g_last_gpu_pbr_us = 0.0f;
float g_last_gpu_post_us = 0.0f;

std::vector<float> g_frame_history_ms;
ProfilerState g_prof_ui = {};
ExportPakState g_export_ui = {};
bool g_has_prof_ui = false;
bool g_has_export_ui = false;

struct PendingM5UiEdits {
    bool dirty_recording = false;
    bool dirty_target_platform = false;
    bool dirty_codec_mode = false;
    uint8_t recording = 1u;
    uint8_t target_platform = 0u;
    uint8_t codec_mode = 0u;
    uint8_t act_export_trace = 0u;
    uint8_t act_reset_stats = 0u;
    uint8_t act_run_export = 0u;
    uint8_t act_verify_pak = 0u;
};
PendingM5UiEdits g_m5_ui_pending = {};

constexpr size_t kMaxCollabBadges = 16u;
std::vector<CollaboratorBadge> g_collab_badges;
NetCoDevState g_net_ui = {};
bool g_has_net_ui = false;

struct PendingM6UiEdits {
    bool dirty_show_frustums = false;
    bool dirty_show_pins = false;
    bool dirty_show_quick_guide = false;
    bool dirty_multi_pie_active = false;
    uint8_t show_frustums = 1u;
    uint8_t show_pins = 1u;
    uint8_t show_quick_guide = 0u;
    uint8_t multi_pie_active = 0u;
    uint8_t act_simulate_wan = 0u;
    uint8_t act_spawn_pin = 0u;
    uint8_t act_toggle_multi_pie = 0u;
    uint8_t act_send_chat = 0u;
};
PendingM6UiEdits g_m6_ui_pending = {};

constexpr size_t kMaxExtensions = 16u;
std::vector<ExtensionInfo> g_ext_infos;
HubSdkState g_hub_sdk_ui = {};
bool g_has_hub_sdk_ui = false;

struct PendingM7UiEdits {
    bool dirty_show_hub_modal = false;
    bool dirty_show_ext_gizmos = false;
    bool dirty_hub_tab = false;
    bool dirty_selected_kit = false;
    uint8_t show_hub_modal = 0u;
    uint8_t show_ext_gizmos = 1u;
    uint8_t hub_tab = 0u;
    uint8_t selected_kit = 0u;
    uint8_t act_launch_kit = 0u;
    uint8_t act_scaffold_kit = 0u;
    uint8_t act_toggle_ext_idx = 255u;
};
PendingM7UiEdits g_m7_ui_pending = {};

// WASAPI 48 kHz stereo render thread + capture ring buffer fallback (131072 floats = 65536 stereo frames).
constexpr size_t kAudioRingSamples = 131072u;
constexpr size_t kAudioRingMask = kAudioRingSamples - 1u;
static_assert((kAudioRingSamples & kAudioRingMask) == 0u, "kAudioRingSamples must be power of 2");

std::mutex g_audio_mutex;
std::vector<float> g_audio_capture_ring;
size_t g_audio_cap_read_idx = 0u;
size_t g_audio_cap_write_idx = 0u;
size_t g_audio_cap_count = 0u;
bool g_audio_initialized = false;

std::vector<float> g_wasapi_ring;
std::atomic<size_t> g_wasapi_read_pos{0u};
std::atomic<size_t> g_wasapi_write_pos{0u};
std::atomic<bool> g_wasapi_active{false};
std::atomic<bool> g_audio_stop_flag{false};
std::thread g_audio_thread;
uint32_t g_audio_sample_rate = 0u;
uint32_t g_audio_block_frames = 0u;

// Win32 native plugin loader (16 slots, ABI version 3).
constexpr int32_t kMaxPluginSlots = 16;
constexpr uint32_t kExpectedPluginAbi = 3u;

using PluginAbiVersionFn = uint32_t (*)(void);
using PluginInitFn = uint64_t (*)(void);
using PluginStepFn = int32_t (*)(uint64_t hot_handle, float dt, uint32_t entity_count, float* out_impulse_y);
using PluginSnapshotSaveFn = int32_t (*)(uint64_t hot_handle, uint8_t* out_buf, size_t out_len, uint32_t* out_written);
using PluginSnapshotLoadFn = int32_t (*)(uint64_t hot_handle, const uint8_t* in_buf, size_t in_len);
using PluginShutdownFn = int32_t (*)(uint64_t hot_handle);

struct PluginSlot {
    bool active = false;
    HMODULE module = nullptr;
    uint64_t hot_handle = 0u;
    PluginAbiVersionFn fn_abi_version = nullptr;
    PluginInitFn fn_init = nullptr;
    PluginStepFn fn_step = nullptr;
    PluginSnapshotSaveFn fn_snapshot_save = nullptr;
    PluginSnapshotLoadFn fn_snapshot_load = nullptr;
    PluginShutdownFn fn_shutdown = nullptr;
};

std::mutex g_plugin_mutex;
std::array<PluginSlot, kMaxPluginSlots> g_plugin_slots = {};

template <typename FnPtr>
bool LoadPluginSymbol(HMODULE mod, const char* name, FnPtr& out_fn) {
    static_assert(sizeof(FnPtr) == sizeof(FARPROC), "Function pointer size mismatch");
    FARPROC proc = GetProcAddress(mod, name);
    if (!proc) return false;
    std::memcpy(&out_fn, &proc, sizeof(out_fn));
    return out_fn != nullptr;
}

void WasapiRenderThreadMain(uint32_t sample_rate, uint32_t block_frames) {
    const HRESULT co_hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool did_co_init = (co_hr == S_OK || co_hr == S_FALSE);

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* audio_client = nullptr;
    IAudioRenderClient* render_client = nullptr;

    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
    if (SUCCEEDED(hr) && enumerator) {
        hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    }
    if (SUCCEEDED(hr) && device) {
        hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                              reinterpret_cast<void**>(&audio_client));
    }

    WAVEFORMATEX wfx = {};
    wfx.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    wfx.nChannels = 2u;
    wfx.nSamplesPerSec = sample_rate;
    wfx.wBitsPerSample = 32u;
    wfx.nBlockAlign = static_cast<WORD>(wfx.nChannels * (wfx.wBitsPerSample / 8u));
    wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;
    wfx.cbSize = 0u;

    const REFERENCE_TIME hns_buffer_dur = 500000; // 50 ms
    if (SUCCEEDED(hr) && audio_client) {
        const DWORD flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        hr = audio_client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, hns_buffer_dur, 0, &wfx, nullptr);
    }

    UINT32 buffer_frames = 0u;
    if (SUCCEEDED(hr) && audio_client) {
        hr = audio_client->GetBufferSize(&buffer_frames);
    }
    if (SUCCEEDED(hr) && audio_client) {
        hr = audio_client->GetService(IID_PPV_ARGS(&render_client));
    }

    if (SUCCEEDED(hr) && audio_client && render_client && buffer_frames > 0u) {
        if (SUCCEEDED(audio_client->Start())) {
            g_wasapi_active.store(true, std::memory_order_release);
            const DWORD sleep_ms = std::clamp<DWORD>(
                static_cast<DWORD>((block_frames * 500u) / std::max(sample_rate, 1u)), 2u, 10u);

            while (!g_audio_stop_flag.load(std::memory_order_acquire)) {
                UINT32 padding = 0u;
                if (FAILED(audio_client->GetCurrentPadding(&padding))) {
                    break;
                }
                const UINT32 avail = (buffer_frames > padding) ? (buffer_frames - padding) : 0u;
                if (avail > 0u) {
                    BYTE* data = nullptr;
                    if (SUCCEEDED(render_client->GetBuffer(avail, &data)) && data) {
                        float* dst = reinterpret_cast<float*>(data);
                        const size_t needed = static_cast<size_t>(avail) * 2u;
                        const size_t r = g_wasapi_read_pos.load(std::memory_order_relaxed);
                        const size_t w = g_wasapi_write_pos.load(std::memory_order_acquire);
                        const size_t ring_avail = w - r;
                        const size_t pop_n = std::min(needed, ring_avail) & ~static_cast<size_t>(1u);
                        for (size_t i = 0u; i < pop_n; ++i) {
                            dst[i] = g_wasapi_ring[(r + i) & kAudioRingMask];
                        }
                        if (pop_n < needed) {
                            std::memset(dst + pop_n, 0, (needed - pop_n) * sizeof(float));
                        }
                        g_wasapi_read_pos.store(r + pop_n, std::memory_order_release);
                        render_client->ReleaseBuffer(avail, 0u);
                    }
                }
                Sleep(sleep_ms);
            }

            audio_client->Stop();
            g_wasapi_active.store(false, std::memory_order_release);
        }
    }

    if (render_client) render_client->Release();
    if (audio_client) audio_client->Release();
    if (device) device->Release();
    if (enumerator) enumerator->Release();
    if (did_co_init) CoUninitialize();
}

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
    // Reserve slots [0..kGBufSrvCount-1] permanently for Deferred G-Buffer + Depth + Pick SRVs.
    for (uint32_t i = kSrvHeapCapacity; i > kGBufSrvCount; --i) {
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
    if (idx >= kGBufSrvCount && idx < kSrvHeapCapacity &&
        g_srv_free_list.size() < static_cast<size_t>(kSrvHeapCapacity - kGBufSrvCount)) {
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
            if (rr.srv_index != UINT32_MAX) SrvFreeSlot(rr.srv_index);
        } else {
            g_retired_resources[write_idx++] = rr;
        }
    }
    g_retired_resources.resize(write_idx);
}

void RetireResource(ID3D12Resource* res) {
    if (!res) return;
    g_retired_resources.push_back(RetiredResource{res, UINT32_MAX, g_next_fence_value + 1u});
}

void RetireTexture(ID3D12Resource* res, uint32_t srv_index) {
    if (!res && srv_index == UINT32_MAX) return;
    g_retired_resources.push_back(RetiredResource{res, srv_index, g_next_fence_value + 1u});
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
                           const uint8_t* rgba, GpuTexture& out_tex) {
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

    // Always allocate a fresh SRV slot so in-flight frames never alias an overwritten descriptor.
    const uint32_t srv_idx = SrvAllocSlot();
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

bool CreateGBufferTarget(uint32_t width, uint32_t height, DXGI_FORMAT fmt,
                         UINT rtv_index, UINT srv_index, ID3D12Resource** out_res) {
    if (!g_device || !out_res) return false;
    D3D12_HEAP_PROPERTIES default_heap = {};
    default_heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC desc = {};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    desc.Width = static_cast<UINT64>(width);
    desc.Height = height;
    desc.DepthOrArraySize = 1u;
    desc.MipLevels = 1u;
    desc.Format = fmt;
    desc.SampleDesc.Count = 1u;
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

    D3D12_CLEAR_VALUE clear_val = {};
    clear_val.Format = fmt;
    if (FAILED(g_device->CreateCommittedResource(
            &default_heap, D3D12_HEAP_FLAG_NONE, &desc,
            D3D12_RESOURCE_STATE_RENDER_TARGET, &clear_val, IID_PPV_ARGS(out_res)))) {
        return false;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_rtv_heap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += static_cast<SIZE_T>(rtv_index) * g_rtv_size;
    g_device->CreateRenderTargetView(*out_res, nullptr, rtv);

    D3D12_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
    srv_desc.Format = fmt;
    srv_desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srv_desc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srv_desc.Texture2D.MipLevels = 1u;
    g_device->CreateShaderResourceView(*out_res, &srv_desc, SrvCpuHandle(srv_index));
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

    // Reverse-Z depth buffer created as R32_TYPELESS for both D32_FLOAT DSV and R32_FLOAT SRV.
    D3D12_RESOURCE_DESC depth_desc = {};
    depth_desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    depth_desc.Width = static_cast<UINT64>(width);
    depth_desc.Height = height;
    depth_desc.DepthOrArraySize = 1u;
    depth_desc.MipLevels = 1u;
    depth_desc.Format = DXGI_FORMAT_R32_TYPELESS;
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
    D3D12_DEPTH_STENCIL_VIEW_DESC dsv_desc = {};
    dsv_desc.Format = DXGI_FORMAT_D32_FLOAT;
    dsv_desc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    dsv_desc.Flags = D3D12_DSV_FLAG_NONE;
    g_device->CreateDepthStencilView(g_depth_buf, &dsv_desc, g_dsv_heap->GetCPUDescriptorHandleForHeapStart());

    D3D12_SHADER_RESOURCE_VIEW_DESC depth_srv = {};
    depth_srv.Format = DXGI_FORMAT_R32_FLOAT;
    depth_srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    depth_srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    depth_srv.Texture2D.MipLevels = 1u;
    g_device->CreateShaderResourceView(g_depth_buf, &depth_srv, SrvCpuHandle(kGBufSrvBase + 3u));

    // RT3: R32_UINT entity pick render target (clear = 0u -> decoded as 0xFFFFFFFFu miss).
    if (!CreateGBufferTarget(width, height, DXGI_FORMAT_R32_UINT,
                             kPickRtvIndex, kGBufSrvBase + 4u, &g_pick_buf)) {
        return false;
    }

    // Deferred G-Buffer MRTs: RT0 (Albedo+Metallic), RT1 (WorldNormal+Roughness), RT2 (WorldPos+Emissive).
    if (!CreateGBufferTarget(width, height, DXGI_FORMAT_R8G8B8A8_UNORM,
                             kGBuf0RtvIndex, kGBufSrvBase + 0u, &g_gbuf_rt0)) {
        return false;
    }
    if (!CreateGBufferTarget(width, height, DXGI_FORMAT_R16G16B16A16_FLOAT,
                             kGBuf1RtvIndex, kGBufSrvBase + 1u, &g_gbuf_rt1)) {
        return false;
    }
    if (!CreateGBufferTarget(width, height, DXGI_FORMAT_R16G16B16A16_FLOAT,
                             kGBuf2RtvIndex, kGBufSrvBase + 2u, &g_gbuf_rt2)) {
        return false;
    }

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
    if (g_gbuf_rt2) {
        g_gbuf_rt2->Release();
        g_gbuf_rt2 = nullptr;
    }
    if (g_gbuf_rt1) {
        g_gbuf_rt1->Release();
        g_gbuf_rt1 = nullptr;
    }
    if (g_gbuf_rt0) {
        g_gbuf_rt0->Release();
        g_gbuf_rt0 = nullptr;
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

    // Deferred Geometry Pass PSOs (reuse g_root_sig_3d; MRT: RT0..RT3 + D32_FLOAT).
    ID3DBlob* vs_gbuf = nullptr;
    ID3DBlob* ps_gbuf = nullptr;
    if (FAILED(D3DCompile(kDeferredGBufferShaderSrc, std::strlen(kDeferredGBufferShaderSrc),
                          nullptr, nullptr, nullptr, "VSGBuffer", "vs_5_0", 0u, 0u, &vs_gbuf, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(D3DCompile(kDeferredGBufferShaderSrc, std::strlen(kDeferredGBufferShaderSrc),
                          nullptr, nullptr, nullptr, "PSGBuffer", "ps_5_0", 0u, 0u, &ps_gbuf, &err_blob))) {
        vs_gbuf->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC gbuf_pso_desc = {};
    gbuf_pso_desc.pRootSignature = g_root_sig_3d;
    gbuf_pso_desc.VS = { vs_gbuf->GetBufferPointer(), vs_gbuf->GetBufferSize() };
    gbuf_pso_desc.PS = { ps_gbuf->GetBufferPointer(), ps_gbuf->GetBufferSize() };
    gbuf_pso_desc.InputLayout = { layout, 3u };
    gbuf_pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    gbuf_pso_desc.NumRenderTargets = 4u;
    gbuf_pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    gbuf_pso_desc.RTVFormats[1] = DXGI_FORMAT_R16G16B16A16_FLOAT;
    gbuf_pso_desc.RTVFormats[2] = DXGI_FORMAT_R16G16B16A16_FLOAT;
    gbuf_pso_desc.RTVFormats[3] = DXGI_FORMAT_R32_UINT;
    gbuf_pso_desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    gbuf_pso_desc.SampleDesc.Count = 1u;
    gbuf_pso_desc.SampleMask = UINT_MAX;
    gbuf_pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    gbuf_pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    gbuf_pso_desc.RasterizerState.DepthClipEnable = TRUE;
    for (UINT rt = 0u; rt < 4u; ++rt) {
        gbuf_pso_desc.BlendState.RenderTarget[rt].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    }
    gbuf_pso_desc.DepthStencilState.DepthEnable = TRUE;
    gbuf_pso_desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    gbuf_pso_desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;

    if (FAILED(g_device->CreateGraphicsPipelineState(&gbuf_pso_desc, IID_PPV_ARGS(&g_pso_gbuf)))) {
        vs_gbuf->Release();
        ps_gbuf->Release();
        return false;
    }

    gbuf_pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_WIREFRAME;
    if (FAILED(g_device->CreateGraphicsPipelineState(&gbuf_pso_desc, IID_PPV_ARGS(&g_pso_gbuf_wire)))) {
        vs_gbuf->Release();
        ps_gbuf->Release();
        return false;
    }
    vs_gbuf->Release();
    ps_gbuf->Release();

    // Deferred Lighting Root Signature: b0 (CBV), t1 (lights SRV), t5..t9 (G-Buffer/Depth/Pick table).
    D3D12_DESCRIPTOR_RANGE gbuf_range = {};
    gbuf_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    gbuf_range.NumDescriptors = kGBufSrvCount;
    gbuf_range.BaseShaderRegister = 5u;
    gbuf_range.RegisterSpace = 0u;
    gbuf_range.OffsetInDescriptorsFromTableStart = 0u;

    D3D12_ROOT_PARAMETER params_def[3] = {};
    params_def[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params_def[0].Descriptor.ShaderRegister = 0u;
    params_def[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params_def[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params_def[1].Descriptor.ShaderRegister = 1u;
    params_def[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    params_def[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params_def[2].DescriptorTable.NumDescriptorRanges = 1u;
    params_def[2].DescriptorTable.pDescriptorRanges = &gbuf_range;
    params_def[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC rsd_def = {};
    rsd_def.NumParameters = 3u;
    rsd_def.pParameters = params_def;
    rsd_def.NumStaticSamplers = 0u;
    rsd_def.pStaticSamplers = nullptr;
    rsd_def.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    if (FAILED(D3D12SerializeRootSignature(&rsd_def, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(g_device->CreateRootSignature(0u, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                             IID_PPV_ARGS(&g_root_sig_def_light)))) {
        sig_blob->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    sig_blob->Release();
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    ID3DBlob* vs_fs = nullptr;
    ID3DBlob* ps_def = nullptr;
    if (FAILED(D3DCompile(kDeferredLightingShaderSrc, std::strlen(kDeferredLightingShaderSrc),
                          nullptr, nullptr, nullptr, "VSFullscreen", "vs_5_0", 0u, 0u, &vs_fs, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(D3DCompile(kDeferredLightingShaderSrc, std::strlen(kDeferredLightingShaderSrc),
                          nullptr, nullptr, nullptr, "PSDeferredLight", "ps_5_0", 0u, 0u, &ps_def, &err_blob))) {
        vs_fs->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC def_pso_desc = {};
    def_pso_desc.pRootSignature = g_root_sig_def_light;
    def_pso_desc.VS = { vs_fs->GetBufferPointer(), vs_fs->GetBufferSize() };
    def_pso_desc.PS = { ps_def->GetBufferPointer(), ps_def->GetBufferSize() };
    def_pso_desc.InputLayout = { nullptr, 0u };
    def_pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    def_pso_desc.NumRenderTargets = 1u;
    def_pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    def_pso_desc.DSVFormat = DXGI_FORMAT_UNKNOWN;
    def_pso_desc.SampleDesc.Count = 1u;
    def_pso_desc.SampleMask = UINT_MAX;
    def_pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    def_pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    def_pso_desc.RasterizerState.DepthClipEnable = FALSE;
    def_pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    def_pso_desc.DepthStencilState.DepthEnable = FALSE;
    def_pso_desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;

    if (FAILED(g_device->CreateGraphicsPipelineState(&def_pso_desc, IID_PPV_ARGS(&g_pso_def_light)))) {
        vs_fs->Release();
        ps_def->Release();
        return false;
    }
    vs_fs->Release();
    ps_def->Release();

    // Forward+ open-world 3-stop daytime sky Root Signature (b0 CBV) and PSO (no depth test/write).
    D3D12_ROOT_PARAMETER param_sky = {};
    param_sky.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    param_sky.Descriptor.ShaderRegister = 0u;
    param_sky.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC rsd_sky = {};
    rsd_sky.NumParameters = 1u;
    rsd_sky.pParameters = &param_sky;
    rsd_sky.NumStaticSamplers = 0u;
    rsd_sky.pStaticSamplers = nullptr;
    rsd_sky.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    if (FAILED(D3D12SerializeRootSignature(&rsd_sky, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(g_device->CreateRootSignature(0u, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                             IID_PPV_ARGS(&g_root_sig_fwd_sky)))) {
        sig_blob->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    sig_blob->Release();
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    ID3DBlob* vs_sky = nullptr;
    ID3DBlob* ps_sky = nullptr;
    if (FAILED(D3DCompile(kForwardSkyShaderSrc, std::strlen(kForwardSkyShaderSrc),
                          nullptr, nullptr, nullptr, "VSForwardSky", "vs_5_0", 0u, 0u, &vs_sky, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(D3DCompile(kForwardSkyShaderSrc, std::strlen(kForwardSkyShaderSrc),
                          nullptr, nullptr, nullptr, "PSForwardSky", "ps_5_0", 0u, 0u, &ps_sky, &err_blob))) {
        vs_sky->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC sky_pso_desc = {};
    sky_pso_desc.pRootSignature = g_root_sig_fwd_sky;
    sky_pso_desc.VS = { vs_sky->GetBufferPointer(), vs_sky->GetBufferSize() };
    sky_pso_desc.PS = { ps_sky->GetBufferPointer(), ps_sky->GetBufferSize() };
    sky_pso_desc.InputLayout = { nullptr, 0u };
    sky_pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    sky_pso_desc.NumRenderTargets = 1u;
    sky_pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    sky_pso_desc.DSVFormat = DXGI_FORMAT_UNKNOWN;
    sky_pso_desc.SampleDesc.Count = 1u;
    sky_pso_desc.SampleMask = UINT_MAX;
    sky_pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    sky_pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    sky_pso_desc.RasterizerState.DepthClipEnable = FALSE;
    sky_pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    sky_pso_desc.DepthStencilState.DepthEnable = FALSE;
    sky_pso_desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;

    if (FAILED(g_device->CreateGraphicsPipelineState(&sky_pso_desc, IID_PPV_ARGS(&g_pso_fwd_sky)))) {
        vs_sky->Release();
        ps_sky->Release();
        return false;
    }
    vs_sky->Release();
    ps_sky->Release();

    // M4 Compute Particle Simulation Root Signature: b0 (4 32-bit constants), u0 (root UAV).
    D3D12_ROOT_PARAMETER params_cs[2] = {};
    params_cs[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params_cs[0].Constants.ShaderRegister = 0u;
    params_cs[0].Constants.Num32BitValues = 4u;
    params_cs[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params_cs[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
    params_cs[1].Descriptor.ShaderRegister = 0u;
    params_cs[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC rsd_cs = {};
    rsd_cs.NumParameters = 2u;
    rsd_cs.pParameters = params_cs;
    rsd_cs.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    if (FAILED(D3D12SerializeRootSignature(&rsd_cs, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(g_device->CreateRootSignature(0u, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                             IID_PPV_ARGS(&g_root_sig_compute)))) {
        sig_blob->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    sig_blob->Release();
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    ID3DBlob* cs_particles = nullptr;
    if (FAILED(D3DCompile(kParticleComputeShaderSrc, std::strlen(kParticleComputeShaderSrc),
                          nullptr, nullptr, nullptr, "CSParticleSim", "cs_5_0", 0u, 0u, &cs_particles, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    D3D12_COMPUTE_PIPELINE_STATE_DESC cs_pso_desc = {};
    cs_pso_desc.pRootSignature = g_root_sig_compute;
    cs_pso_desc.CS = { cs_particles->GetBufferPointer(), cs_particles->GetBufferSize() };
    if (FAILED(g_device->CreateComputePipelineState(&cs_pso_desc, IID_PPV_ARGS(&g_pso_particle_cs)))) {
        cs_particles->Release();
        return false;
    }
    cs_particles->Release();

    // Shared M4 overlay root signature layout: b0 (CBV FrameCB), t0 (root SRV).
    auto create_overlay_rs = [&](ID3D12RootSignature** out_rs) -> bool {
        D3D12_ROOT_PARAMETER oparams[2] = {};
        oparams[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        oparams[0].Descriptor.ShaderRegister = 0u;
        oparams[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

        oparams[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
        oparams[1].Descriptor.ShaderRegister = 0u;
        oparams[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

        D3D12_ROOT_SIGNATURE_DESC orsd = {};
        orsd.NumParameters = 2u;
        orsd.pParameters = oparams;
        orsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

        if (FAILED(D3D12SerializeRootSignature(&orsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
            if (err_blob) err_blob->Release();
            return false;
        }
        const HRESULT hr = g_device->CreateRootSignature(0u, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                                         IID_PPV_ARGS(out_rs));
        sig_blob->Release();
        if (err_blob) { err_blob->Release(); err_blob = nullptr; }
        return SUCCEEDED(hr);
    };

    // 3D Debug Lines PSO (reverse-Z depth-tested LINELIST).
    if (!create_overlay_rs(&g_root_sig_lines)) return false;
    ID3DBlob* vs_line = nullptr;
    ID3DBlob* ps_line = nullptr;
    if (FAILED(D3DCompile(kDebugLineShaderSrc, std::strlen(kDebugLineShaderSrc),
                          nullptr, nullptr, nullptr, "VSLine", "vs_5_0", 0u, 0u, &vs_line, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(D3DCompile(kDebugLineShaderSrc, std::strlen(kDebugLineShaderSrc),
                          nullptr, nullptr, nullptr, "PSLine", "ps_5_0", 0u, 0u, &ps_line, &err_blob))) {
        vs_line->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC line_pso_desc = {};
    line_pso_desc.pRootSignature = g_root_sig_lines;
    line_pso_desc.VS = { vs_line->GetBufferPointer(), vs_line->GetBufferSize() };
    line_pso_desc.PS = { ps_line->GetBufferPointer(), ps_line->GetBufferSize() };
    line_pso_desc.InputLayout = { nullptr, 0u };
    line_pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE;
    line_pso_desc.NumRenderTargets = 1u;
    line_pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    line_pso_desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    line_pso_desc.SampleDesc.Count = 1u;
    line_pso_desc.SampleMask = UINT_MAX;
    line_pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    line_pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    line_pso_desc.RasterizerState.DepthClipEnable = TRUE;
    line_pso_desc.DepthStencilState.DepthEnable = TRUE;
    line_pso_desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    line_pso_desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
    D3D12_RENDER_TARGET_BLEND_DESC& lrtb = line_pso_desc.BlendState.RenderTarget[0];
    lrtb.BlendEnable = TRUE;
    lrtb.SrcBlend = D3D12_BLEND_SRC_ALPHA;
    lrtb.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    lrtb.BlendOp = D3D12_BLEND_OP_ADD;
    lrtb.SrcBlendAlpha = D3D12_BLEND_ONE;
    lrtb.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    lrtb.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    lrtb.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    if (FAILED(g_device->CreateGraphicsPipelineState(&line_pso_desc, IID_PPV_ARGS(&g_pso_3d_lines)))) {
        vs_line->Release();
        ps_line->Release();
        return false;
    }
    vs_line->Release();
    ps_line->Release();

    // Additive Particle Billboard PSO (reverse-Z depth-tested soft radial glow).
    if (!create_overlay_rs(&g_root_sig_particles)) return false;
    ID3DBlob* vs_pt = nullptr;
    ID3DBlob* ps_pt = nullptr;
    if (FAILED(D3DCompile(kParticleBillboardShaderSrc, std::strlen(kParticleBillboardShaderSrc),
                          nullptr, nullptr, nullptr, "VSParticle", "vs_5_0", 0u, 0u, &vs_pt, &err_blob))) {
        if (err_blob) err_blob->Release();
        return false;
    }
    if (FAILED(D3DCompile(kParticleBillboardShaderSrc, std::strlen(kParticleBillboardShaderSrc),
                          nullptr, nullptr, nullptr, "PSParticle", "ps_5_0", 0u, 0u, &ps_pt, &err_blob))) {
        vs_pt->Release();
        if (err_blob) err_blob->Release();
        return false;
    }
    if (err_blob) { err_blob->Release(); err_blob = nullptr; }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pt_pso_desc = {};
    pt_pso_desc.pRootSignature = g_root_sig_particles;
    pt_pso_desc.VS = { vs_pt->GetBufferPointer(), vs_pt->GetBufferSize() };
    pt_pso_desc.PS = { ps_pt->GetBufferPointer(), ps_pt->GetBufferSize() };
    pt_pso_desc.InputLayout = { nullptr, 0u };
    pt_pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pt_pso_desc.NumRenderTargets = 1u;
    pt_pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pt_pso_desc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    pt_pso_desc.SampleDesc.Count = 1u;
    pt_pso_desc.SampleMask = UINT_MAX;
    pt_pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pt_pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pt_pso_desc.RasterizerState.DepthClipEnable = TRUE;
    pt_pso_desc.DepthStencilState.DepthEnable = TRUE;
    pt_pso_desc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    pt_pso_desc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
    D3D12_RENDER_TARGET_BLEND_DESC& prtb = pt_pso_desc.BlendState.RenderTarget[0];
    prtb.BlendEnable = TRUE;
    prtb.SrcBlend = D3D12_BLEND_SRC_ALPHA;
    prtb.DestBlend = D3D12_BLEND_ONE;
    prtb.BlendOp = D3D12_BLEND_OP_ADD;
    prtb.SrcBlendAlpha = D3D12_BLEND_ONE;
    prtb.DestBlendAlpha = D3D12_BLEND_ONE;
    prtb.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    prtb.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    if (FAILED(g_device->CreateGraphicsPipelineState(&pt_pso_desc, IID_PPV_ARGS(&g_pso_particles)))) {
        vs_pt->Release();
        ps_pt->Release();
        return false;
    }
    vs_pt->Release();
    ps_pt->Release();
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

namespace StudioColors {
const ImVec4 kCanvas     = ImVec4(0.051f, 0.059f, 0.078f, 1.00f); // #0D0F14
const ImVec4 kPanel      = ImVec4(0.078f, 0.090f, 0.125f, 1.00f); // #141720
const ImVec4 kCard       = ImVec4(0.098f, 0.114f, 0.157f, 1.00f); // #191D28
const ImVec4 kInput      = ImVec4(0.118f, 0.141f, 0.196f, 1.00f); // #1E2432
const ImVec4 kHover      = ImVec4(0.153f, 0.184f, 0.259f, 1.00f); // #272F42
const ImVec4 kActive     = ImVec4(0.188f, 0.227f, 0.318f, 1.00f); // #303A51
const ImVec4 kBorder     = ImVec4(0.145f, 0.173f, 0.239f, 1.00f); // #252C3D
const ImVec4 kText       = ImVec4(0.933f, 0.949f, 0.973f, 1.00f); // #EEF2F8
const ImVec4 kMuted      = ImVec4(0.545f, 0.584f, 0.667f, 1.00f); // #8B95AA
const ImVec4 kCrimson    = ImVec4(0.878f, 0.243f, 0.322f, 1.00f); // #E03E52
const ImVec4 kCrimsonHov = ImVec4(0.925f, 0.325f, 0.400f, 1.00f); // #EC5366
const ImVec4 kCrimsonAct = ImVec4(0.788f, 0.188f, 0.263f, 1.00f); // #C93043
const ImVec4 kEmerald    = ImVec4(0.133f, 0.773f, 0.545f, 1.00f); // #22C58B
const ImVec4 kEmeraldHov = ImVec4(0.180f, 0.840f, 0.610f, 1.00f);
const ImVec4 kSky        = ImVec4(0.231f, 0.620f, 1.000f, 1.00f); // #3B9EFF
const ImVec4 kAmber      = ImVec4(0.961f, 0.651f, 0.137f, 1.00f); // #F5A623
const ImVec4 kPurple     = ImVec4(0.698f, 0.533f, 0.980f, 1.00f); // #B288FA
const ImVec4 kTeal       = ImVec4(0.180f, 0.820f, 0.760f, 1.00f);
const ImVec4 kAxisX      = ImVec4(0.902f, 0.298f, 0.353f, 1.00f);
const ImVec4 kAxisY      = ImVec4(0.220f, 0.800f, 0.460f, 1.00f);
const ImVec4 kAxisZ      = ImVec4(0.260f, 0.580f, 0.980f, 1.00f);
const ImVec4 kGlassBg    = ImVec4(0.067f, 0.078f, 0.110f, 0.84f);
} // namespace StudioColors

bool FileExistsWin32(const char* path) {
    const DWORD attrs = GetFileAttributesA(path);
    return (attrs != INVALID_FILE_ATTRIBUTES) && ((attrs & FILE_ATTRIBUTE_DIRECTORY) == 0u);
}

void LoadStudioFonts() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    ImFontConfig cfg = {};
    cfg.OversampleH = 3;
    cfg.OversampleV = 2;
    cfg.PixelSnapH = true;

    const char* ui_path = FileExistsWin32("C:\\Windows\\Fonts\\segoeui.ttf")
        ? "C:\\Windows\\Fonts\\segoeui.ttf"
        : (FileExistsWin32("C:\\Windows\\Fonts\\arial.ttf") ? "C:\\Windows\\Fonts\\arial.ttf" : nullptr);
    const char* bold_path = FileExistsWin32("C:\\Windows\\Fonts\\segoeuib.ttf")
        ? "C:\\Windows\\Fonts\\segoeuib.ttf"
        : ui_path;
    const char* mono_path = FileExistsWin32("C:\\Windows\\Fonts\\consola.ttf")
        ? "C:\\Windows\\Fonts\\consola.ttf"
        : ui_path;

    if (ui_path) {
        g_font_ui = io.Fonts->AddFontFromFileTTF(ui_path, 16.5f, &cfg);
    }
    if (!g_font_ui) {
        g_font_ui = io.Fonts->AddFontDefault();
    }
    if (bold_path) {
        g_font_bold = io.Fonts->AddFontFromFileTTF(bold_path, 16.5f, &cfg);
        g_font_title = io.Fonts->AddFontFromFileTTF(bold_path, 20.0f, &cfg);
    }
    if (!g_font_bold) g_font_bold = g_font_ui;
    if (!g_font_title) g_font_title = g_font_bold;

    if (mono_path) {
        g_font_mono = io.Fonts->AddFontFromFileTTF(mono_path, 14.5f, &cfg);
    }
    if (!g_font_mono) g_font_mono = g_font_ui;

    io.FontDefault = g_font_ui;
}

void ApplyStudioTheme() {
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 6.0f;
    style.GrabRounding = 6.0f;
    style.PopupRounding = 8.0f;
    style.ScrollbarRounding = 6.0f;
    style.TabRounding = 6.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.ItemSpacing = ImVec2(8.0f, 7.0f);
    style.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
    style.WindowPadding = ImVec2(12.0f, 10.0f);
    style.ScrollbarSize = 10.0f;
    style.GrabMinSize = 10.0f;

    ImVec4* c = style.Colors;
    c[ImGuiCol_Text]                 = StudioColors::kText;
    c[ImGuiCol_TextDisabled]         = StudioColors::kMuted;
    c[ImGuiCol_WindowBg]             = StudioColors::kPanel;
    c[ImGuiCol_ChildBg]              = StudioColors::kCard;
    c[ImGuiCol_PopupBg]              = ImVec4(0.090f, 0.106f, 0.145f, 0.98f);
    c[ImGuiCol_Border]               = StudioColors::kBorder;
    c[ImGuiCol_BorderShadow]         = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    c[ImGuiCol_FrameBg]              = StudioColors::kInput;
    c[ImGuiCol_FrameBgHovered]       = StudioColors::kHover;
    c[ImGuiCol_FrameBgActive]        = StudioColors::kActive;
    c[ImGuiCol_TitleBg]              = StudioColors::kPanel;
    c[ImGuiCol_TitleBgActive]        = StudioColors::kPanel;
    c[ImGuiCol_MenuBarBg]            = StudioColors::kPanel;
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.067f, 0.078f, 0.110f, 0.60f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.220f, 0.255f, 0.340f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.290f, 0.335f, 0.440f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive]  = StudioColors::kCrimson;
    c[ImGuiCol_CheckMark]            = StudioColors::kCrimson;
    c[ImGuiCol_SliderGrab]           = StudioColors::kCrimson;
    c[ImGuiCol_SliderGrabActive]     = StudioColors::kCrimsonHov;
    c[ImGuiCol_Button]               = StudioColors::kInput;
    c[ImGuiCol_ButtonHovered]        = StudioColors::kHover;
    c[ImGuiCol_ButtonActive]         = StudioColors::kActive;
    c[ImGuiCol_Header]               = ImVec4(0.231f, 0.620f, 1.000f, 0.22f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.231f, 0.620f, 1.000f, 0.32f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.231f, 0.620f, 1.000f, 0.42f);
    c[ImGuiCol_Separator]            = StudioColors::kBorder;
    c[ImGuiCol_Tab]                  = StudioColors::kCard;
    c[ImGuiCol_TabHovered]           = StudioColors::kHover;
    c[ImGuiCol_TabSelected]          = StudioColors::kActive;
    c[ImGuiCol_PlotHistogram]        = StudioColors::kCrimson;
    c[ImGuiCol_PlotHistogramHovered] = StudioColors::kCrimsonHov;
}

bool ContainsCaseInsensitive(const char* haystack, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    if (!haystack || haystack[0] == '\0') return false;
    auto to_low = [](char ch) -> char {
        return (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch + ('a' - 'A')) : ch;
    };
    for (size_t i = 0u; haystack[i] != '\0'; ++i) {
        size_t j = 0u;
        while (needle[j] != '\0' && haystack[i + j] != '\0' &&
               to_low(haystack[i + j]) == to_low(needle[j])) {
            ++j;
        }
        if (needle[j] == '\0') return true;
    }
    return false;
}

const char* AssetKindBadge(uint8_t kind, ImVec4& out_col) {
    switch (kind) {
        case 0u: out_col = StudioColors::kSky; return "SCN";
        case 1u: out_col = StudioColors::kAmber; return "MSH";
        case 2u: out_col = StudioColors::kEmerald; return "TEX";
        case 3u: out_col = StudioColors::kPurple; return "SHD";
        case 4u: out_col = StudioColors::kCrimson; return "SCR";
        case 5u: out_col = StudioColors::kTeal; return "AUD";
        default: out_col = StudioColors::kMuted; return "DAT";
    }
}

void BeginCard(const char* id, const char* title, const ImVec4& dot_col) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, StudioColors::kCard);
    ImGui::PushStyleColor(ImGuiCol_Border, StudioColors::kBorder);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
    ImGui::BeginChild(id, ImVec2(0.0f, 0.0f),
                      ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY,
                      ImGuiWindowFlags_NoScrollbar);
    if (title && title[0] != '\0') {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float dot_r = 3.5f;
        const float font_h = ImGui::GetTextLineHeight();
        dl->AddCircleFilled(ImVec2(p.x + dot_r, p.y + font_h * 0.5f),
                            dot_r, ImGui::ColorConvertFloat4ToU32(dot_col));
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 13.0f);
        if (g_font_bold) ImGui::PushFont(g_font_bold);
        ImGui::TextColored(StudioColors::kMuted, "%s", title);
        if (g_font_bold) ImGui::PopFont();
        ImGui::Spacing();
    }
}

void EndCard() {
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::Spacing();
}

void DrawStatusPill(const char* label, const ImVec4& text_col, const ImVec4& bg_col) {
    if (!label || label[0] == '\0') return;
    const ImVec2 ts = ImGui::CalcTextSize(label);
    const float pad_x = 8.0f;
    const float pad_y = 2.0f;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 sz(ts.x + pad_x * 2.0f, ts.y + pad_y * 2.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, ImVec2(p0.x + sz.x, p0.y + sz.y),
                      ImGui::ColorConvertFloat4ToU32(bg_col), sz.y * 0.5f);
    dl->AddText(ImVec2(p0.x + pad_x, p0.y + pad_y),
                ImGui::ColorConvertFloat4ToU32(text_col), label);
    ImGui::Dummy(sz);
}

bool AccentButton(const char* label, const ImVec4& base, const ImVec4& hov, const ImVec4& act,
                  const ImVec2& size = ImVec2(0.0f, 0.0f)) {
    ImGui::PushStyleColor(ImGuiCol_Button, base);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hov);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, act);
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    const bool clicked = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    return clicked;
}

bool DrawAxisDragFloat(const char* id, const char* axis_lbl, const ImVec4& axis_col,
                       float* val, float speed, float min_v, float max_v) {
    ImGui::PushID(id);
    const float h = ImGui::GetFrameHeight();
    const float cap_w = 20.0f;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, ImVec2(p0.x + cap_w, p0.y + h),
                      ImGui::ColorConvertFloat4ToU32(axis_col),
                      5.0f, ImDrawFlags_RoundCornersLeft);
    const ImVec2 ts = ImGui::CalcTextSize(axis_lbl);
    dl->AddText(ImVec2(p0.x + (cap_w - ts.x) * 0.5f, p0.y + (h - ts.y) * 0.5f),
                IM_COL32(255, 255, 255, 255), axis_lbl);
    ImGui::SetCursorScreenPos(ImVec2(p0.x + cap_w, p0.y));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
    ImGui::SetNextItemWidth(std::max(44.0f, ImGui::GetContentRegionAvail().x));
    const bool changed = ImGui::DragFloat("##v", val, speed, min_v, max_v, "%.2f");
    ImGui::PopStyleVar();
    ImGui::PopID();
    return changed;
}

bool DrawAxisTriplet(const char* row_id, const char* label, float xyz[3],
                     float speed, float min_v, float max_v) {
    ImGui::TextColored(StudioColors::kMuted, "%s", label);
    const float gap = 5.0f;
    const float col_w = std::max(64.0f, (ImGui::GetContentRegionAvail().x - gap * 2.0f) / 3.0f);
    bool changed = false;
    ImGui::PushID(row_id);
    ImGui::BeginGroup();
    const ImVec2 start = ImGui::GetCursorScreenPos();

    ImGui::SetCursorScreenPos(start);
    ImGui::BeginChild("ax", ImVec2(col_w, ImGui::GetFrameHeight()), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    changed |= DrawAxisDragFloat("x", "X", StudioColors::kAxisX, &xyz[0], speed, min_v, max_v);
    ImGui::EndChild();

    ImGui::SetCursorScreenPos(ImVec2(start.x + col_w + gap, start.y));
    ImGui::BeginChild("ay", ImVec2(col_w, ImGui::GetFrameHeight()), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    changed |= DrawAxisDragFloat("y", "Y", StudioColors::kAxisY, &xyz[1], speed, min_v, max_v);
    ImGui::EndChild();

    ImGui::SetCursorScreenPos(ImVec2(start.x + (col_w + gap) * 2.0f, start.y));
    ImGui::BeginChild("az", ImVec2(col_w, ImGui::GetFrameHeight()), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    changed |= DrawAxisDragFloat("z", "Z", StudioColors::kAxisZ, &xyz[2], speed, min_v, max_v);
    ImGui::EndChild();

    ImGui::EndGroup();
    ImGui::PopID();
    return changed;
}

void BuildStudioFrameLines(bool is_2d) {
    g_frame_lines.clear();
    if (!is_2d && g_show_studio_grid && (!g_has_world_ui || g_world_ui.world_mode == 0u)) {
        constexpr int kHalfExtent = 20;
        constexpr float kExtent = static_cast<float>(kHalfExtent);
        constexpr float kGridY = 0.002f;
        for (int i = -kHalfExtent; i <= kHalfExtent; ++i) {
            const float f = static_cast<float>(i);
            const bool is_origin = (i == 0);
            const bool is_major = (i % 5 == 0);
            if (is_origin) {
                g_frame_lines.push_back(DebugLine3D{ -kExtent, kGridY, 0.0f, 1.0f, kExtent, kGridY, 0.0f, 1u, 0.85f, 0.27f, 0.33f, 0.90f });
                g_frame_lines.push_back(DebugLine3D{ 0.0f, kGridY, -kExtent, 1.0f, 0.0f, kGridY, kExtent, 1u, 0.26f, 0.56f, 0.95f, 0.90f });
            } else {
                const float r = is_major ? 0.30f : 0.17f;
                const float g = is_major ? 0.34f : 0.20f;
                const float b = is_major ? 0.43f : 0.27f;
                const float a = is_major ? 0.72f : 0.45f;
                g_frame_lines.push_back(DebugLine3D{ -kExtent, kGridY, f, 1.0f, kExtent, kGridY, f, 0u, r, g, b, a });
                g_frame_lines.push_back(DebugLine3D{ f, kGridY, -kExtent, 1.0f, f, kGridY, kExtent, 0u, r, g, b, a });
            }
        }
    }
    const size_t avail = (g_frame_lines.size() < kMaxDebugLines) ? (kMaxDebugLines - g_frame_lines.size()) : 0u;
    const size_t copy_n = std::min(g_debug_lines.size(), avail);
    for (size_t i = 0u; i < copy_n; ++i) {
        g_frame_lines.push_back(g_debug_lines[i]);
    }
}

void DrawGameUiQuadsImGui(const StudioLayout& lay) {
    if (g_ui_quads.empty()) return;
    if (g_has_world_ui && g_world_ui.show_game_ui == 0u) return;

    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    if (!bg) return;

    bg->PushClipRect(ImVec2(lay.vp_x, lay.vp_y), ImVec2(lay.vp_x + lay.vp_w, lay.vp_y + lay.vp_h), true);
    for (const UiQuad2D& q : g_ui_quads) {
        if (!std::isfinite(q.x) || !std::isfinite(q.y) || !std::isfinite(q.w) || !std::isfinite(q.h) ||
            q.w <= 0.0f || q.h <= 0.0f || q.a <= 0.002f) {
            continue;
        }
        const float qx = lay.vp_x + q.x;
        const float qy = lay.vp_y + q.y;
        const ImVec2 p0(qx, qy);
        const ImVec2 p1(qx + q.w, qy + q.h);
        const ImU32 fill_col = ImGui::ColorConvertFloat4ToU32(
            ImVec4(std::clamp(q.r, 0.0f, 1.0f),
                   std::clamp(q.g, 0.0f, 1.0f),
                   std::clamp(q.b, 0.0f, 1.0f),
                   std::clamp(q.a, 0.0f, 1.0f)));
        const float bpx = std::isfinite(q.border_px) ? std::clamp(q.border_px, 0.0f, 4.0f) : 0.0f;
        const ImU32 border_col = ImGui::ColorConvertFloat4ToU32(
            ImVec4(std::min(std::clamp(q.r, 0.0f, 1.0f) + 0.20f, 1.0f),
                   std::min(std::clamp(q.g, 0.0f, 1.0f) + 0.26f, 1.0f),
                   std::min(std::clamp(q.b, 0.0f, 1.0f) + 0.34f, 1.0f),
                   std::max(std::clamp(q.a, 0.0f, 1.0f), 0.85f)));
        char lbl[25];
        CopyBoundedString(lbl, sizeof(lbl), q.label, sizeof(q.label));

        if (q.kind == 0u) {
            bg->AddRectFilled(p0, p1, fill_col, 4.0f);
            if (bpx >= 0.5f) {
                bg->AddRect(p0, p1, border_col, 4.0f, 0, bpx);
            }
            if (lbl[0] != '\0') {
                bg->AddText(ImVec2(qx + 8.0f, qy + 5.0f), IM_COL32(224, 234, 248, 255), lbl);
            }
        } else if (q.kind == 1u) {
            bg->AddRectFilled(p0, p1, IM_COL32(18, 24, 36, 210), 2.0f);
            bg->AddRectFilled(p0, p1, fill_col, 2.0f);
            if (q.h >= 6.0f) {
                bg->AddRectFilled(p0, ImVec2(p1.x, qy + 2.0f), IM_COL32(255, 255, 255, 48), 1.0f);
            }
            if (lbl[0] != '\0') {
                const float ty = qy + std::max(0.0f, (q.h - ImGui::GetFontSize()) * 0.5f);
                bg->AddText(ImVec2(qx + 6.0f, ty), IM_COL32(244, 248, 255, 255), lbl);
            }
        } else if (q.kind == 2u) {
            bg->AddRectFilled(p0, p1, fill_col, 4.0f);
            bg->AddRect(p0, p1, border_col, 4.0f, 0, std::max(bpx, 1.0f));
            if (lbl[0] != '\0') {
                const float ty = qy + std::max(0.0f, (q.h - ImGui::GetFontSize()) * 0.5f);
                bg->AddText(ImVec2(qx + 9.0f, ty + 1.0f), IM_COL32(10, 14, 22, 190), lbl);
                bg->AddText(ImVec2(qx + 8.0f, ty), IM_COL32(236, 244, 255, 255), lbl);
            }
        } else if (q.kind == 3u && lbl[0] != '\0') {
            const float ty = qy + std::max(0.0f, (q.h - ImGui::GetFontSize()) * 0.5f);
            bg->AddText(ImVec2(qx + 1.0f, ty + 1.0f), IM_COL32(10, 14, 22, 200), lbl);
            bg->AddText(ImVec2(qx, ty), fill_col, lbl);
        }
    }
    bg->PopClipRect();
}

const char* ActiveProjectDisplayName(char out_buf[33]) {
    out_buf[0] = '\0';
    if (g_has_hub_sdk_ui) {
        CopyBoundedString(out_buf, 33u, g_hub_sdk_ui.active_project_name, sizeof(g_hub_sdk_ui.active_project_name));
    }
    if (out_buf[0] == '\0') {
        std::snprintf(out_buf, 33u, "Untitled Project");
    }
    return out_buf;
}

void OpenHubModal(uint8_t tab) {
    g_hub_sdk_ui.show_hub_modal = 1u;
    g_hub_sdk_ui.hub_tab = tab;
    g_m7_ui_pending.dirty_show_hub_modal = true;
    g_m7_ui_pending.show_hub_modal = 1u;
    g_m7_ui_pending.dirty_hub_tab = true;
    g_m7_ui_pending.hub_tab = tab;
}

void RequestLaunchKit(uint8_t selected_idx, uint8_t kit_wire_id) {
    g_hub_sdk_ui.selected_kit = selected_idx;
    g_m7_ui_pending.dirty_selected_kit = true;
    g_m7_ui_pending.selected_kit = selected_idx;
    g_m7_ui_pending.act_launch_kit = kit_wire_id;
    g_hub_sdk_ui.show_hub_modal = 0u;
    g_m7_ui_pending.dirty_show_hub_modal = true;
    g_m7_ui_pending.show_hub_modal = 0u;
    g_workspace = StudioWorkspace::Scene;
}

constexpr ImGuiWindowFlags kShellFlags =
    ImGuiWindowFlags_NoTitleBar |
    ImGuiWindowFlags_NoResize |
    ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoCollapse |
    ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus;

void DrawHeaderBar(const StudioLayout& lay, EditorUiState* ui) {
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(lay.win_w, lay.header_h), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, StudioColors::kPanel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f, 0.0f));

    if (ImGui::Begin("##BloodHeader", nullptr, kShellFlags | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float cy = lay.header_h * 0.5f;

        // Bottom hairline border.
        dl->AddLine(ImVec2(0.0f, lay.header_h - 1.0f), ImVec2(lay.win_w, lay.header_h - 1.0f),
                    ImGui::ColorConvertFloat4ToU32(StudioColors::kBorder), 1.0f);

        // Brand emblem: crimson rounded square with "B".
        const ImVec2 logo_p0(14.0f, cy - 13.0f);
        const ImVec2 logo_p1(40.0f, cy + 13.0f);
        dl->AddRectFilled(logo_p0, logo_p1, ImGui::ColorConvertFloat4ToU32(StudioColors::kCrimson), 6.0f);
        if (g_font_bold) ImGui::PushFont(g_font_bold);
        const ImVec2 bsz = ImGui::CalcTextSize("B");
        dl->AddText(ImVec2(logo_p0.x + (26.0f - bsz.x) * 0.5f, logo_p0.y + (26.0f - bsz.y) * 0.5f),
                    IM_COL32(255, 255, 255, 255), "B");
        if (g_font_bold) ImGui::PopFont();

        ImGui::SetCursorPos(ImVec2(48.0f, (lay.header_h - ImGui::GetFrameHeight()) * 0.5f));
        if (g_font_bold) ImGui::PushFont(g_font_bold);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));
        ImGui::Button("BLOOD STUDIO");
        ImGui::PopStyleColor(3);
        if (g_font_bold) ImGui::PopFont();

        ImGui::SameLine();
        if (ImGui::Button("File")) {
            ImGui::OpenPopup("StudioFileMenu");
        }
        if (ImGui::BeginPopup("StudioFileMenu")) {
            if (ImGui::MenuItem("New Blank Project")) {
                RequestLaunchKit(4u, 5u);
            }
            if (ImGui::MenuItem("Browse Templates / Hub...")) {
                OpenHubModal(1u);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Save Scene", nullptr, false, ui->is_playing == 0u)) {
                ui->act_save = 1u;
            }
            if (ImGui::MenuItem("Load Scene", nullptr, false, ui->is_playing == 0u)) {
                ui->act_load = 1u;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Export Game (.bpak)...")) {
                g_workspace = StudioWorkspace::Ship;
            }
            if (ImGui::MenuItem("Quick Start Guide", "F1")) {
                g_net_ui.show_quick_guide = 1u;
                g_m6_ui_pending.dirty_show_quick_guide = true;
                g_m6_ui_pending.show_quick_guide = 1u;
            }
            ImGui::EndPopup();
        }

        ImGui::SameLine();
        char proj_buf[33];
        ActiveProjectDisplayName(proj_buf);
        char pill_lbl[44];
        std::snprintf(pill_lbl, sizeof(pill_lbl), "%s##proj_pill", proj_buf);
        ImGui::PushStyleColor(ImGuiCol_Button, StudioColors::kCard);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, StudioColors::kHover);
        ImGui::PushStyleColor(ImGuiCol_Text, StudioColors::kMuted);
        if (ImGui::Button(pill_lbl)) {
            OpenHubModal(0u);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Open Projects & Templates Hub");
        }
        ImGui::PopStyleColor(3);

        ImGui::SameLine();
        ImGui::BeginDisabled(ui->can_undo == 0u || ui->is_playing != 0u);
        if (ImGui::Button("Undo")) ui->act_undo = 1u;
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(ui->can_redo == 0u || ui->is_playing != 0u);
        if (ImGui::Button("Redo")) ui->act_redo = 1u;
        ImGui::EndDisabled();

        // Centered 5 workspace tabs.
        const char* kTabNames[5] = { "Scene", "World", "Code", "Audio", "Ship" };
        const float tab_w = 70.0f;
        const float tabs_total_w = tab_w * 5.0f + 4.0f * 4.0f;
        const float min_tabs_x = ImGui::GetItemRectMax().x + 14.0f;
        const float ideal_tabs_x = (lay.win_w - tabs_total_w) * 0.5f;
        const float tabs_x = std::max(min_tabs_x, ideal_tabs_x);
        const float btn_y = (lay.header_h - ImGui::GetFrameHeight()) * 0.5f;

        if (tabs_x + tabs_total_w < lay.win_w - 230.0f) {
            ImGui::SetCursorPos(ImVec2(tabs_x, btn_y));
            for (int ti = 0; ti < 5; ++ti) {
                if (ti > 0) ImGui::SameLine(0.0f, 4.0f);
                const bool active = (static_cast<int>(g_workspace) == ti);
                if (active && g_font_bold) ImGui::PushFont(g_font_bold);
                ImGui::PushStyleColor(ImGuiCol_Button, active ? ImVec4(0.129f, 0.149f, 0.208f, 1.0f) : ImVec4(0, 0, 0, 0));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, StudioColors::kCard);
                ImGui::PushStyleColor(ImGuiCol_ButtonActive, StudioColors::kInput);
                ImGui::PushStyleColor(ImGuiCol_Text, active ? StudioColors::kText : StudioColors::kMuted);
                if (ImGui::Button(kTabNames[ti], ImVec2(tab_w, ImGui::GetFrameHeight()))) {
                    g_workspace = static_cast<StudioWorkspace>(ti);
                }
                if (active) {
                    const ImVec2 r0 = ImGui::GetItemRectMin();
                    const ImVec2 r1 = ImGui::GetItemRectMax();
                    dl->AddRectFilled(ImVec2(r0.x + 10.0f, lay.header_h - 3.0f),
                                      ImVec2(r1.x - 10.0f, lay.header_h),
                                      ImGui::ColorConvertFloat4ToU32(StudioColors::kCrimson), 2.0f);
                }
                ImGui::PopStyleColor(4);
                if (active && g_font_bold) ImGui::PopFont();
            }
        }

        // Right cluster: Play/Stop, Help (F1), panel toggles.
        float right_w = 186.0f;
        if (ui->is_playing != 0u) right_w = 278.0f;
        ImGui::SetCursorPos(ImVec2(std::max(14.0f, lay.win_w - right_w), btn_y));

        if (ui->is_playing != 0u) {
            if (AccentButton("Stop", StudioColors::kCrimson, StudioColors::kCrimsonHov, StudioColors::kCrimsonAct, ImVec2(62.0f, 0.0f))) {
                ui->act_toggle_play = 1u;
            }
            ImGui::SameLine();
            if (ImGui::Button(ui->is_paused != 0u ? "Resume" : "Pause", ImVec2(62.0f, 0.0f))) {
                ui->act_toggle_pause = 1u;
            }
            ImGui::SameLine();
            if (ImGui::Button("Step", ImVec2(48.0f, 0.0f))) {
                ui->act_step_frame = 1u;
            }
        } else {
            if (AccentButton("Play", StudioColors::kEmerald, StudioColors::kEmeraldHov, StudioColors::kEmerald, ImVec2(76.0f, 0.0f))) {
                ui->act_toggle_play = 1u;
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("?")) {
            const uint8_t next = (g_net_ui.show_quick_guide == 0u) ? 1u : 0u;
            g_net_ui.show_quick_guide = next;
            g_m6_ui_pending.dirty_show_quick_guide = true;
            g_m6_ui_pending.show_quick_guide = next;
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Quick Start Guide (F1)");
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, g_show_left_panel ? StudioColors::kHover : StudioColors::kCard);
        if (ImGui::Button("L")) g_show_left_panel = !g_show_left_panel;
        ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Toggle Left Panel");
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Button, g_show_right_panel ? StudioColors::kHover : StudioColors::kCard);
        if (ImGui::Button("R")) g_show_right_panel = !g_show_right_panel;
        ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Toggle Right Panel");
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

void DrawAddObjectMenuItems(EditorUiState* ui) {
    if (ImGui::MenuItem("Cube"))          ui->act_spawn_mesh = 1u;
    if (ImGui::MenuItem("Sphere"))        ui->act_spawn_mesh = 2u;
    if (ImGui::MenuItem("Floor / Plane")) ui->act_spawn_mesh = 3u;
    if (ImGui::MenuItem("Cylinder"))      ui->act_spawn_mesh = 4u;
    if (ImGui::MenuItem("Capsule"))       ui->act_spawn_mesh = 5u;
    if (ImGui::MenuItem("Torus"))         ui->act_spawn_mesh = 6u;
}

void DrawSceneLeft(const HierarchyItem* hierarchy, size_t hier_count, EditorUiState* ui) {
    if (g_font_bold) ImGui::PushFont(g_font_bold);
    ImGui::Text("Scene Outliner");
    if (g_font_bold) ImGui::PopFont();
    ImGui::SameLine();
    const float cnt_w = 56.0f;
    ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowWidth() - cnt_w - 14.0f));
    ImGui::TextColored(StudioColors::kMuted, "%u obj", ui->entity_count);

    ImGui::Spacing();
    ImGui::BeginDisabled(ui->is_playing != 0u);
    if (AccentButton("+ Add Object", StudioColors::kCrimson, StudioColors::kCrimsonHov, StudioColors::kCrimsonAct,
                     ImVec2(-1.0f, 0.0f))) {
        ImGui::OpenPopup("StudioAddObjectPopup");
    }
    if (ImGui::BeginPopup("StudioAddObjectPopup")) {
        DrawAddObjectMenuItems(ui);
        ImGui::EndPopup();
    }
    ImGui::EndDisabled();

    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##out_filter", "Filter objects...", g_outliner_filter, sizeof(g_outliner_filter));

    ImGui::Spacing();
    const float reserve_h = (ui->mode_2d != 0u) ? 186.0f : 44.0f;
    ImGui::BeginChild("##outliner_list", ImVec2(0.0f, -reserve_h), ImGuiChildFlags_None);
    if (hierarchy && hier_count > 0u) {
        size_t shown = 0u;
        for (size_t i = 0u; i < hier_count; ++i) {
            const HierarchyItem& item = hierarchy[i];
            char name_buf[33];
            CopyBoundedString(name_buf, sizeof(name_buf), item.name, sizeof(item.name));
            if (name_buf[0] == '\0') {
                std::snprintf(name_buf, sizeof(name_buf), "Object_%u", item.entity_id);
            }
            if (!ContainsCaseInsensitive(name_buf, g_outliner_filter)) continue;
            ++shown;

            const float indent = static_cast<float>(item.depth) * 14.0f;
            if (indent > 0.0f) ImGui::Indent(indent);
            ImGui::PushID(static_cast<int>(item.entity_id));
            const bool is_sel = (item.entity_id == ui->selected_entity_id);
            if (ImGui::Selectable(name_buf, is_sel, ImGuiSelectableFlags_None, ImVec2(0.0f, 24.0f))) {
                ui->selected_entity_id = item.entity_id;
            }
            for (const CollaboratorBadge& badge : g_collab_badges) {
                if (badge.active != 0u &&
                    badge.locked_entity_id != 0u &&
                    badge.locked_entity_id != kNoEntityId &&
                    badge.locked_entity_id == item.entity_id) {
                    char badge_name[25];
                    CopyBoundedString(badge_name, sizeof(badge_name), badge.name, sizeof(badge.name));
                    if (badge_name[0] == '\0') {
                        std::snprintf(badge_name, sizeof(badge_name), "Peer%u", badge.peer_id);
                    }
                    const float br = std::isfinite(badge.color_r) ? std::clamp(badge.color_r, 0.0f, 1.0f) : 0.4f;
                    const float bg = std::isfinite(badge.color_g) ? std::clamp(badge.color_g, 0.0f, 1.0f) : 0.8f;
                    const float bb = std::isfinite(badge.color_b) ? std::clamp(badge.color_b, 0.0f, 1.0f) : 1.0f;
                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(br, bg, bb, 1.0f), "[%s]", badge_name);
                }
            }
            ImGui::PopID();
            if (indent > 0.0f) ImGui::Unindent(indent);
        }
        if (shown == 0u) {
            ImGui::TextColored(StudioColors::kMuted, "No matching objects.");
        }
    } else {
        BeginCard("empty_card", "EMPTY SCENE", StudioColors::kSky);
        ImGui::TextWrapped("Start building with one click:");
        ImGui::Spacing();
        ImGui::BeginDisabled(ui->is_playing != 0u);
        const float bw = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
        if (ImGui::Button("+ Floor", ImVec2(bw, 0.0f))) ui->act_spawn_mesh = 3u;
        ImGui::SameLine();
        if (ImGui::Button("+ Cube", ImVec2(bw, 0.0f))) ui->act_spawn_mesh = 1u;
        if (ImGui::Button("+ Sphere", ImVec2(bw, 0.0f))) ui->act_spawn_mesh = 2u;
        ImGui::SameLine();
        if (ImGui::Button("+ Cylinder", ImVec2(bw, 0.0f))) ui->act_spawn_mesh = 4u;
        if (ImGui::Button("+ Capsule", ImVec2(bw, 0.0f))) ui->act_spawn_mesh = 5u;
        ImGui::SameLine();
        if (ImGui::Button("+ Torus", ImVec2(bw, 0.0f))) ui->act_spawn_mesh = 6u;
        ImGui::EndDisabled();
        EndCard();
    }
    ImGui::EndChild();

    // Quick entity action row at bottom of Outliner.
    ImGui::BeginDisabled(ui->is_playing != 0u || ui->selected_entity_id == kNoEntityId);
    const float act_w = (ImGui::GetContentRegionAvail().x - 16.0f) / 3.0f;
    if (ImGui::Button("Dup", ImVec2(act_w, 0.0f))) ui->act_duplicate = 1u;
    ImGui::SameLine();
    if (ImGui::Button("Del", ImVec2(act_w, 0.0f))) ui->act_delete = 1u;
    ImGui::SameLine();
    if (ImGui::Button("Root", ImVec2(act_w, 0.0f))) ui->act_reparent_root = 1u;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Unparent to scene root");
    ImGui::EndDisabled();

    // Show 2D Tilemap Brush controls seamlessly whenever 2D mode is enabled.
    if (ui->mode_2d != 0u) {
        ImGui::Spacing();
        BeginCard("tilemap_card", "2D TILEMAP BRUSH", StudioColors::kTeal);
        static const char* kBrushes[] = { "Erase (0)", "Turf Block", "Stone", "Brick", "Platform" };
        int brush = std::clamp(static_cast<int>(ui->tilemap_brush), 0, 4);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##tile_brush", &brush, kBrushes, 5)) {
            ui->tilemap_brush = static_cast<uint8_t>(brush);
        }
        ImGui::TextColored(StudioColors::kMuted, "Sprites: %u  |  Auto-tile 4-bit", ui->active_sprite_count);
        EndCard();
    }
}

void DrawWorldLeft() {
    if (g_font_bold) ImGui::PushFont(g_font_bold);
    ImGui::Text("Terrain & World");
    if (g_font_bold) ImGui::PopFont();
    ImGui::Spacing();

    BeginCard("terrain_card", "OPEN WORLD & SCULPT", StudioColors::kEmerald);
    if (g_has_world_ui) {
        bool wmode = (g_world_ui.world_mode != 0u);
        if (ImGui::Checkbox("Open-World Valley Mode", &wmode)) {
            g_world_ui.world_mode = wmode ? 1u : 0u;
            g_world_ui_pending.dirty_world_mode = true;
            g_world_ui_pending.world_mode = g_world_ui.world_mode;
        }
        ImGui::Separator();
        static const char* kTerrainBrushes[] = { "Raise", "Lower", "Smooth", "Flatten", "Splat" };
        int tbrush = std::clamp(static_cast<int>(g_world_ui.brush_mode), 0, 4);
        ImGui::TextColored(StudioColors::kMuted, "Sculpt Brush");
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##tbrush", &tbrush, kTerrainBrushes, 5)) {
            g_world_ui.brush_mode = static_cast<uint8_t>(tbrush);
            g_world_ui_pending.dirty_brush_mode = true;
            g_world_ui_pending.brush_mode = g_world_ui.brush_mode;
        }
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##brad", &g_world_ui.brush_radius, 0.5f, 12.0f, "Radius: %.1f m")) {
            g_world_ui_pending.dirty_brush_radius = true;
            g_world_ui_pending.brush_radius = g_world_ui.brush_radius;
        }
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderFloat("##wind", &g_world_ui.wind_strength, 0.0f, 3.0f, "Wind: %.2f")) {
            g_world_ui_pending.dirty_wind_strength = true;
            g_world_ui_pending.wind_strength = g_world_ui.wind_strength;
        }
        if (AccentButton("Run Hydraulic Erosion", StudioColors::kCrimson, StudioColors::kCrimsonHov, StudioColors::kCrimsonAct,
                         ImVec2(-1.0f, 0.0f))) {
            g_world_ui.act_erode = 1u;
            g_world_ui_pending.act_erode = 1u;
        }
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextColored(StudioColors::kMuted, "Terrain: %ux%u (%u iters)",
                           g_world_ui.terrain_res, g_world_ui.terrain_res, g_world_ui.erosion_iters);
        ImGui::TextColored(StudioColors::kMuted, "Voxels: %u tris | Foliage: %u",
                           g_world_ui.voxel_tris, g_world_ui.foliage_count);
        ImGui::TextColored(StudioColors::kMuted, "Cells: %u/%u | Spline: %u pts",
                           g_world_ui.loaded_cells, g_world_ui.total_cells, g_world_ui.spline_points);
    } else {
        ImGui::TextColored(StudioColors::kMuted, "World telemetry unavailable.");
    }
    EndCard();
}

void DrawCodeLeft(ScriptStudioState* script_ui) {
    if (g_font_bold) ImGui::PushFont(g_font_bold);
    ImGui::Text("Scripting & Logic");
    if (g_font_bold) ImGui::PopFont();
    ImGui::Spacing();

    BeginCard("bp_card", "BLUEPRINTS VM", StudioColors::kSky);
    if (script_ui) {
        ImGui::Text("Nodes: %u  |  Ops: %u", script_ui->bp_node_count, script_ui->bp_op_count);
        const uint32_t budget = std::max(script_ui->bp_step_budget, 1u);
        const float step_frac = std::clamp(
            static_cast<float>(script_ui->bp_last_steps) / static_cast<float>(budget), 0.0f, 1.0f);
        ImGui::TextColored(StudioColors::kMuted, "Steps: %u / %u", script_ui->bp_last_steps, script_ui->bp_step_budget);
        ImGui::ProgressBar(step_frac, ImVec2(-1.0f, 8.0f), "");
        if (ImGui::Button("Run Blueprint Tick", ImVec2(-1.0f, 0.0f))) {
            script_ui->act_bp_run = 1u;
        }
        bool hud = (script_ui->hud_overlay_mode != 0u);
        if (ImGui::Checkbox("Studio HUD Overlay", &hud)) {
            script_ui->hud_overlay_mode = hud
                ? ((g_has_world_ui && g_world_ui.world_mode != 0u) ? 2u : 1u)
                : 0u;
        }
    } else {
        ImGui::TextColored(StudioColors::kMuted, "Unavailable.");
    }
    EndCard();

    BeginCard("lua_card", "LUA 5.1 SCRIPTS", StudioColors::kPurple);
    if (script_ui) {
        ImGui::Text("Scripts: %u  |  Reloads: %u", script_ui->lua_script_count, script_ui->lua_reload_count);
        const bool clean = (script_ui->lua_error_count == 0u);
        ImGui::TextColored(clean ? StudioColors::kEmerald : StudioColors::kCrimson,
                           "Calls: %u  |  Errors: %u", script_ui->lua_last_steps, script_ui->lua_error_count);
        if (ImGui::Button("Reload Lua", ImVec2(-1.0f, 0.0f))) {
            script_ui->act_lua_reload = 1u;
        }
    } else {
        ImGui::TextColored(StudioColors::kMuted, "Unavailable.");
    }
    EndCard();

    BeginCard("plug_card", "PLUGINS & PHYSICS", StudioColors::kAmber);
    if (script_ui) {
        const bool loaded = (script_ui->plugin_loaded != 0u);
        ImGui::TextColored(loaded ? StudioColors::kEmerald : StudioColors::kMuted,
                           "%s (ABI v%u)", loaded ? "Loaded" : "Unloaded", script_ui->plugin_abi_version);
        ImGui::TextColored(StudioColors::kMuted, "Reloads: %u  |  Snap: %u B",
                           script_ui->plugin_reload_count, script_ui->plugin_snapshot_bytes);
        if (ImGui::Button("Reload Plugin", ImVec2(-1.0f, 0.0f))) {
            script_ui->act_plugin_reload = 1u;
        }
        ImGui::Separator();
        ImGui::TextColored(StudioColors::kMuted, "3D Bodies: %u | Contacts: %u",
                           script_ui->physics_body_count, script_ui->physics_contact_count);
        ImGui::TextColored(StudioColors::kMuted, "2D Bodies: %u", script_ui->physics_2d_body_count);
    } else {
        ImGui::TextColored(StudioColors::kMuted, "Unavailable.");
    }
    EndCard();
}

void DrawAudioLeft(AudioMixerState* audio_ui) {
    if (g_font_bold) ImGui::PushFont(g_font_bold);
    ImGui::Text("Audio Mixer");
    if (g_font_bold) ImGui::PopFont();
    ImGui::Spacing();

    BeginCard("aud_top", "ENVIRONMENT & METERS", StudioColors::kTeal);
    if (audio_ui) {
        static const char* kDspPresets[] = { "Studio Flat", "Cathedral Hall", "Radio Lo-Fi", "Underwater Muffled" };
        int dsp_idx = std::clamp(static_cast<int>(audio_ui->dsp_preset), 0, 3);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##dsp_preset", &dsp_idx, kDspPresets, 4)) {
            audio_ui->dsp_preset = static_cast<uint8_t>(dsp_idx);
        }
        if (AccentButton("Trigger Test SFX", StudioColors::kSky, StudioColors::kSky, StudioColors::kSky,
                         ImVec2(-1.0f, 0.0f))) {
            audio_ui->act_trigger_sfx = 1u;
        }
        ImGui::Spacing();
        ImGui::TextColored(StudioColors::kMuted, "Voices: %u  |  LUFS: %.1f  |  dBTP: %.1f",
                           audio_ui->active_voices,
                           static_cast<double>(std::isfinite(audio_ui->integrated_lufs) ? audio_ui->integrated_lufs : -99.9f),
                           static_cast<double>(std::isfinite(audio_ui->true_peak_dbtp) ? audio_ui->true_peak_dbtp : -99.9f));
    } else {
        ImGui::TextColored(StudioColors::kMuted, "Audio mixer unavailable.");
    }
    EndCard();

    if (audio_ui) {
        static const char* kBusLabels[4] = { "Master", "SFX", "Music", "UI" };
        for (int bi = 0; bi < 4; ++bi) {
            char cid[16];
            std::snprintf(cid, sizeof(cid), "bus_%d", bi);
            BeginCard(cid, nullptr, StudioColors::kTeal);
            ImGui::PushID(bi);
            const uint8_t bit = static_cast<uint8_t>(1u << bi);
            const bool muted = (audio_ui->bus_mute_mask & bit) != 0u;
            const bool solo = (audio_ui->bus_solo_mask & bit) != 0u;

            if (g_font_bold) ImGui::PushFont(g_font_bold);
            ImGui::Text("%s", kBusLabels[bi]);
            if (g_font_bold) ImGui::PopFont();
            ImGui::SameLine(ImGui::GetContentRegionAvail().x - 58.0f);
            ImGui::PushStyleColor(ImGuiCol_Button, muted ? StudioColors::kCrimson : StudioColors::kInput);
            if (ImGui::Button("M", ImVec2(26.0f, 0.0f))) audio_ui->bus_mute_mask = static_cast<uint8_t>(audio_ui->bus_mute_mask ^ bit);
            ImGui::PopStyleColor();
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, solo ? StudioColors::kAmber : StudioColors::kInput);
            if (ImGui::Button("S", ImVec2(26.0f, 0.0f))) audio_ui->bus_solo_mask = static_cast<uint8_t>(audio_ui->bus_solo_mask ^ bit);
            ImGui::PopStyleColor();

            ImGui::SetNextItemWidth(-1.0f);
            ImGui::SliderFloat("##gain", &audio_ui->bus_gain[bi], 0.0f, 2.0f, "Gain: %.2f");

            const float peak = std::isfinite(audio_ui->bus_peak[bi]) ? std::clamp(audio_ui->bus_peak[bi], 0.0f, 1.0f) : 0.0f;
            const float rms = std::isfinite(audio_ui->bus_rms[bi]) ? std::clamp(audio_ui->bus_rms[bi], 0.0f, peak) : 0.0f;
            ImVec4 mcol = StudioColors::kEmerald;
            if (peak >= 0.84f) mcol = StudioColors::kCrimson;
            else if (peak >= 0.58f) mcol = StudioColors::kAmber;
            char overlay[32];
            std::snprintf(overlay, sizeof(overlay), "PK %.0f%%  RMS %.0f%%",
                          static_cast<double>(peak * 100.0f), static_cast<double>(rms * 100.0f));
            ImGui::PushStyleColor(ImGuiCol_PlotHistogram, mcol);
            ImGui::ProgressBar(peak, ImVec2(-1.0f, 10.0f), overlay);
            ImGui::PopStyleColor();
            ImGui::PopID();
            EndCard();
        }
    }
}

void DrawShipLeft() {
    if (g_font_bold) ImGui::PushFont(g_font_bold);
    ImGui::Text("Export & Extensions");
    if (g_font_bold) ImGui::PopFont();
    ImGui::Spacing();

    BeginCard("export_card", "EXPORT & .BPAK", StudioColors::kAmber);
    if (g_has_export_ui) {
        char bundle_buf[49];
        CopyBoundedString(bundle_buf, sizeof(bundle_buf), g_export_ui.last_bundle_name, sizeof(g_export_ui.last_bundle_name));
        ImGui::TextColored(StudioColors::kMuted, "Bundle: %s", (bundle_buf[0] != '\0') ? bundle_buf : "(none)");

        static const char* kTargetItems[] = { "Windows x64 (DX12)", "Linux x64", "macOS arm64", "Wasm32 WebGPU" };
        int tgt_idx = std::clamp(static_cast<int>(g_export_ui.target_platform), 0, 3);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##tgt", &tgt_idx, kTargetItems, 4)) {
            g_export_ui.target_platform = static_cast<uint8_t>(tgt_idx);
            g_m5_ui_pending.dirty_target_platform = true;
            g_m5_ui_pending.target_platform = g_export_ui.target_platform;
        }
        static const char* kCodecItems[] = { "Store", "LZ4", "Zstd" };
        int codec_idx = std::clamp(static_cast<int>(g_export_ui.codec_mode), 0, 2);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::Combo("##codec", &codec_idx, kCodecItems, 3)) {
            g_export_ui.codec_mode = static_cast<uint8_t>(codec_idx);
            g_m5_ui_pending.dirty_codec_mode = true;
            g_m5_ui_pending.codec_mode = g_export_ui.codec_mode;
        }

        const double raw_kb = static_cast<double>(g_export_ui.pak_total_raw_bytes) / 1024.0;
        const double packed_kb = static_cast<double>(g_export_ui.pak_total_packed_bytes) / 1024.0;
        const double ratio_pct = std::isfinite(g_export_ui.compression_ratio)
            ? (static_cast<double>(g_export_ui.compression_ratio) * 100.0) : 100.0;
        ImGui::Text("%.1f -> %.1f KB (%.0f%%)", raw_kb, packed_kb, ratio_pct);
        const bool crc_ok = (g_export_ui.pak_crc_ok != 0u);
        DrawStatusPill(crc_ok ? "CRC32 OK" : "NOT VERIFIED",
                       crc_ok ? StudioColors::kEmerald : StudioColors::kAmber,
                       crc_ok ? ImVec4(0.133f, 0.773f, 0.545f, 0.16f) : ImVec4(0.961f, 0.651f, 0.137f, 0.16f));
        ImGui::SameLine();
        const bool mmap_on = (g_export_ui.pak_mmap_active != 0u);
        DrawStatusPill(mmap_on ? "MMAP_RO" : "COPY",
                       mmap_on ? StudioColors::kSky : StudioColors::kMuted,
                       ImVec4(0.231f, 0.620f, 1.0f, 0.14f));
        ImGui::Separator();
        auto badge_row = [](const char* label, uint8_t ready) {
            ImGui::TextColored(ready ? StudioColors::kEmerald : StudioColors::kMuted,
                               "%s  %s", ready ? "[OK]" : "[--]", label);
        };
        badge_row("Windows 11 DX12", g_export_ui.win_ir_ready);
        badge_row("Linux x64", g_export_ui.linux_ready);
        badge_row("macOS arm64", g_export_ui.mac_ir_ready);
        badge_row("Wasm32 WebGPU", g_export_ui.wasm_ir_ready);

        const float bw = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
        if (AccentButton("Export", StudioColors::kCrimson, StudioColors::kCrimsonHov, StudioColors::kCrimsonAct, ImVec2(bw, 0.0f))) {
            g_export_ui.act_run_export = 1u;
            g_m5_ui_pending.act_run_export = 1u;
        }
        ImGui::SameLine();
        if (ImGui::Button("Verify", ImVec2(bw, 0.0f))) {
            g_export_ui.act_verify_pak = 1u;
            g_m5_ui_pending.act_verify_pak = 1u;
        }
    } else {
        ImGui::TextColored(StudioColors::kMuted, "Export telemetry unavailable.");
    }
    EndCard();

    BeginCard("ext_card", "EXTENSIONS SDK", StudioColors::kPurple);
    if (g_has_hub_sdk_ui) {
        ImGui::TextColored(StudioColors::kMuted, "%u/%u enabled  |  %u gizmo lines",
                           g_hub_sdk_ui.ext_enabled, g_hub_sdk_ui.ext_total, g_hub_sdk_ui.ext_gizmo_lines);
        bool show_gizmos = (g_hub_sdk_ui.show_ext_gizmos != 0u);
        if (ImGui::Checkbox("Show SDK Gizmos", &show_gizmos)) {
            g_hub_sdk_ui.show_ext_gizmos = show_gizmos ? 1u : 0u;
            g_m7_ui_pending.dirty_show_ext_gizmos = true;
            g_m7_ui_pending.show_ext_gizmos = g_hub_sdk_ui.show_ext_gizmos;
        }
        if (ImGui::Button("Open Blood Hub", ImVec2(-1.0f, 0.0f))) OpenHubModal(0u);
        ImGui::Separator();
        for (size_t i = 0u; i < g_ext_infos.size(); ++i) {
            ExtensionInfo& ext = g_ext_infos[i];
            ImGui::PushID(static_cast<int>(i));
            bool ext_on = (ext.enabled != 0u);
            char title_buf[29];
            char id_buf[25];
            CopyBoundedString(title_buf, sizeof(title_buf), ext.title, sizeof(ext.title));
            CopyBoundedString(id_buf, sizeof(id_buf), ext.id, sizeof(ext.id));
            if (title_buf[0] == '\0') {
                std::snprintf(title_buf, sizeof(title_buf), "%s", (id_buf[0] != '\0') ? id_buf : "extension");
            }
            if (ImGui::Checkbox(title_buf, &ext_on)) {
                ext.enabled = ext_on ? 1u : 0u;
                if (ext.ext_index < 255u) {
                    g_m7_ui_pending.act_toggle_ext_idx = static_cast<uint8_t>(ext.ext_index);
                }
            }
            ImGui::SameLine();
            ImGui::TextColored(StudioColors::kMuted, "v%u.%u",
                               static_cast<unsigned>(ext.api_major), static_cast<unsigned>(ext.api_minor));
            ImGui::PopID();
        }
    } else {
        ImGui::TextColored(StudioColors::kMuted, "SDK unavailable.");
    }
    EndCard();
}

void DrawLeftSidebar(const StudioLayout& lay, const HierarchyItem* hierarchy, size_t hier_count,
                     EditorUiState* ui, AudioMixerState* audio_ui, ScriptStudioState* script_ui) {
    if (!g_show_left_panel || lay.left_w <= 0.0f) return;
    ImGui::SetNextWindowPos(ImVec2(0.0f, lay.header_h), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(lay.left_w, lay.win_h - lay.header_h - lay.bottom_h), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, StudioColors::kPanel);
    if (ImGui::Begin("##BloodLeft", nullptr, kShellFlags)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddLine(ImVec2(lay.left_w - 1.0f, lay.header_h),
                    ImVec2(lay.left_w - 1.0f, lay.win_h - lay.bottom_h),
                    ImGui::ColorConvertFloat4ToU32(StudioColors::kBorder), 1.0f);
        switch (g_workspace) {
            case StudioWorkspace::Scene: DrawSceneLeft(hierarchy, hier_count, ui); break;
            case StudioWorkspace::World: DrawWorldLeft(); break;
            case StudioWorkspace::Code:  DrawCodeLeft(script_ui); break;
            case StudioWorkspace::Audio: DrawAudioLeft(audio_ui); break;
            case StudioWorkspace::Ship:  DrawShipLeft(); break;
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
}

void DrawSceneRight(const HierarchyItem* hierarchy, size_t hier_count, EditorUiState* ui) {
    if (g_font_bold) ImGui::PushFont(g_font_bold);
    ImGui::Text("Inspector");
    if (g_font_bold) ImGui::PopFont();
    ImGui::Spacing();

    if (ui->is_playing != 0u) {
        BeginCard("pie_card", "PLAY-IN-EDITOR", StudioColors::kEmerald);
        ImGui::TextColored(StudioColors::kEmerald,
                           ui->is_paused != 0u ? "Simulation Paused" : "Simulation Running");
        ImGui::TextWrapped("Press Stop in the top bar to restore your scene.");
        EndCard();
        return;
    }

    if (ui->selected_entity_id == kNoEntityId) {
        char proj_buf[33];
        ActiveProjectDisplayName(proj_buf);
        BeginCard("overview_card", "SCENE OVERVIEW", StudioColors::kSky);
        if (g_font_bold) ImGui::PushFont(g_font_bold);
        ImGui::Text("%s", proj_buf);
        if (g_font_bold) ImGui::PopFont();
        ImGui::TextColored(StudioColors::kMuted, "Objects: %u  |  Lights: %u  |  Sprites: %u",
                           ui->entity_count, ui->active_light_count, ui->active_sprite_count);
        ImGui::Spacing();
        if (ImGui::Button("Switch Template / Hub", ImVec2(-1.0f, 0.0f))) OpenHubModal(1u);
        EndCard();

        BeginCard("look_card", "VIEWPORT QUALITY", StudioColors::kAmber);
        bool shadows = (ui->enable_shadows != 0u);
        bool ssao = (ui->enable_ssao != 0u);
        bool bloom = (ui->enable_bloom != 0u);
        if (ImGui::Checkbox("Shadows", &shadows)) ui->enable_shadows = shadows ? 1u : 0u;
        if (ImGui::Checkbox("Ambient Occlusion (SSAO)", &ssao)) ui->enable_ssao = ssao ? 1u : 0u;
        if (ImGui::Checkbox("HDR Bloom", &bloom)) ui->enable_bloom = bloom ? 1u : 0u;
        ImGui::Checkbox("Studio Ground Grid", &g_show_studio_grid);
        EndCard();

        BeginCard("help_card", "QUICK CONTROLS", StudioColors::kMuted);
        ImGui::TextColored(StudioColors::kMuted, "Right-Click + WASD   Fly camera");
        ImGui::TextColored(StudioColors::kMuted, "Q / W / E / R        Tool gizmos");
        ImGui::TextColored(StudioColors::kMuted, "N / Del              Add / Delete");
        ImGui::TextColored(StudioColors::kMuted, "Ctrl+Z / Ctrl+Y      Undo / Redo");
        ImGui::TextColored(StudioColors::kMuted, "F1                   Full Guide");
        EndCard();
        return;
    }

    // Resolve friendly entity name from Outliner hierarchy.
    char sel_name[33];
    sel_name[0] = '\0';
    if (hierarchy) {
        for (size_t i = 0u; i < hier_count; ++i) {
            if (hierarchy[i].entity_id == ui->selected_entity_id) {
                CopyBoundedString(sel_name, sizeof(sel_name), hierarchy[i].name, sizeof(hierarchy[i].name));
                break;
            }
        }
    }
    if (sel_name[0] == '\0') {
        std::snprintf(sel_name, sizeof(sel_name), "Object #%u", ui->selected_entity_id);
    }

    BeginCard("sel_head", "SELECTED OBJECT", StudioColors::kSky);
    if (g_font_bold) ImGui::PushFont(g_font_bold);
    ImGui::Text("%s", sel_name);
    if (g_font_bold) ImGui::PopFont();
    ImGui::SameLine();
    ImGui::TextColored(StudioColors::kMuted, "#%u", ui->selected_entity_id);
    const float bw = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
    if (ImGui::Button("Duplicate", ImVec2(bw, 0.0f))) ui->act_duplicate = 1u;
    ImGui::SameLine();
    if (AccentButton("Delete", ImVec4(0.35f, 0.14f, 0.18f, 1.0f), StudioColors::kCrimson, StudioColors::kCrimsonAct, ImVec2(bw, 0.0f))) {
        ui->act_delete = 1u;
    }
    EndCard();

    BeginCard("xform_card", "TRANSFORM", StudioColors::kCrimson);
    float pos[3] = { ui->sel_px, ui->sel_py, ui->sel_pz };
    float rot[3] = { ui->sel_rx, ui->sel_ry, ui->sel_rz };
    float scale[3] = { ui->sel_sx, ui->sel_sy, ui->sel_sz };
    if (DrawAxisTriplet("pos", "Position", pos, 0.05f, -10000.0f, 10000.0f)) {
        ui->sel_px = pos[0]; ui->sel_py = pos[1]; ui->sel_pz = pos[2];
        ui->sel_changed = 1u;
    }
    ImGui::Spacing();
    if (DrawAxisTriplet("rot", "Rotation (deg)", rot, 0.5f, -3600.0f, 3600.0f)) {
        ui->sel_rx = rot[0]; ui->sel_ry = rot[1]; ui->sel_rz = rot[2];
        ui->sel_changed = 1u;
    }
    ImGui::Spacing();
    if (DrawAxisTriplet("scl", "Scale", scale, 0.02f, 0.05f, 100.0f)) {
        ui->sel_sx = scale[0]; ui->sel_sy = scale[1]; ui->sel_sz = scale[2];
        ui->sel_changed = 1u;
    }
    EndCard();

    BeginCard("mat_card", "MATERIAL & SURFACE", StudioColors::kPurple);
    static const char* kPresets[] = {
        "Studio Terrazzo",
        "Honed Marble",
        "Brushed Brass",
        "Matte Ceramic",
        "Anodized Slate",
        "Emissive Beacon",
    };
    int preset_idx = std::clamp(static_cast<int>(ui->active_material_preset), 0, 5);
    ImGui::TextColored(StudioColors::kMuted, "Preset");
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::Combo("##mat_preset", &preset_idx, kPresets, 6)) {
        ui->active_material_preset = static_cast<uint8_t>(preset_idx);
    }
    ImGui::Spacing();
    float albedo[3] = { ui->sel_r, ui->sel_g, ui->sel_b };
    ImGui::TextColored(StudioColors::kMuted, "Color");
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::ColorEdit3("##albedo", albedo)) {
        ui->sel_r = albedo[0]; ui->sel_g = albedo[1]; ui->sel_b = albedo[2];
        ui->sel_changed = 1u;
    }
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##metal", &ui->sel_metallic, 0.0f, 1.0f, "Metallic: %.2f")) ui->sel_changed = 1u;
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##rough", &ui->sel_roughness, 0.04f, 1.0f, "Roughness: %.2f")) ui->sel_changed = 1u;
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::SliderFloat("##emiss", &ui->sel_emissive, 0.0f, 10.0f, "Glow: %.2f")) ui->sel_changed = 1u;
    EndCard();
}

void DrawWorldRight() {
    if (g_font_bold) ImGui::PushFont(g_font_bold);
    ImGui::Text("AI & Visual FX");
    if (g_font_bold) ImGui::PopFont();
    ImGui::Spacing();

    BeginCard("ai_card", "AI & NAVMESH", StudioColors::kSky);
    if (g_has_world_ui) {
        bool show_nav = (g_world_ui.show_navmesh != 0u);
        if (ImGui::Checkbox("Show NavMesh Overlay", &show_nav)) {
            g_world_ui.show_navmesh = show_nav ? 1u : 0u;
            g_world_ui_pending.dirty_show_navmesh = true;
            g_world_ui_pending.show_navmesh = g_world_ui.show_navmesh;
        }
        DrawStatusPill("FSM PROVED", StudioColors::kEmerald, ImVec4(0.133f, 0.773f, 0.545f, 0.16f));
        ImGui::TextColored(StudioColors::kMuted, "Walkable: %u cells | Path: %u pts",
                           g_world_ui.nav_walkable_cells, g_world_ui.nav_path_points);
        ImGui::TextColored(StudioColors::kMuted, "Crowd: %u agents | BT: %u ticks",
                           g_world_ui.crowd_agents, g_world_ui.ai_bt_ticks);
        if (ImGui::Button("Bake NavMesh", ImVec2(-1.0f, 0.0f))) {
            g_world_ui.act_bake_nav = 1u;
            g_world_ui_pending.act_bake_nav = 1u;
        }
    } else {
        ImGui::TextColored(StudioColors::kMuted, "Unavailable.");
    }
    EndCard();

    BeginCard("fx_card", "BLOOD FX PARTICLES", StudioColors::kAmber);
    if (g_has_world_ui) {
        bool show_pt = (g_world_ui.show_particles != 0u);
        if (ImGui::Checkbox("Show Particles", &show_pt)) {
            g_world_ui.show_particles = show_pt ? 1u : 0u;
            g_world_ui_pending.dirty_show_particles = true;
            g_world_ui_pending.show_particles = g_world_ui.show_particles;
        }
        ImGui::Text("Emitters: %u  |  Active: %u", g_world_ui.particle_emitters, g_world_ui.active_particles);
        ImGui::TextColored(StudioColors::kMuted, "GPU compute billboards (cs_5_0)");
    } else {
        ImGui::TextColored(StudioColors::kMuted, "Unavailable.");
    }
    EndCard();
}

void DrawCodeRight() {
    if (g_font_bold) ImGui::PushFont(g_font_bold);
    ImGui::Text("HUD & Controls");
    if (g_font_bold) ImGui::PopFont();
    ImGui::Spacing();

    BeginCard("hud_card", "GAME UI DESIGNER", StudioColors::kTeal);
    if (g_has_world_ui) {
        bool show_ui = (g_world_ui.show_game_ui != 0u);
        if (ImGui::Checkbox("Show Game HUD", &show_ui)) {
            g_world_ui.show_game_ui = show_ui ? 1u : 0u;
            g_world_ui_pending.dirty_show_game_ui = true;
            g_world_ui_pending.show_game_ui = g_world_ui.show_game_ui;
        }
        ImGui::Text("Retained Nodes: %u", g_world_ui.ui_node_count);
        ImGui::TextColored(StudioColors::kMuted, "Schema: .bui.json (v1)");
    } else {
        ImGui::TextColored(StudioColors::kMuted, "Unavailable.");
    }
    EndCard();

    BeginCard("inp_card", "INPUT MAP", StudioColors::kSky);
    if (g_has_world_ui) {
        ImGui::Text("Actions: %u", g_world_ui.input_action_count);
        const bool clean = (g_world_ui.input_conflict_count == 0u);
        DrawStatusPill(clean ? "0 CONFLICTS" : "CONFLICT",
                       clean ? StudioColors::kEmerald : StudioColors::kCrimson,
                       clean ? ImVec4(0.133f, 0.773f, 0.545f, 0.16f) : ImVec4(0.878f, 0.243f, 0.322f, 0.16f));
        if (ImGui::Button("Rebind Demo", ImVec2(-1.0f, 0.0f))) {
            g_world_ui.act_rebind_demo = 1u;
            g_world_ui_pending.act_rebind_demo = 1u;
        }
    } else {
        ImGui::TextColored(StudioColors::kMuted, "Unavailable.");
    }
    EndCard();
}

void DrawAudioRight(AudioMixerState* audio_ui) {
    if (g_font_bold) ImGui::PushFont(g_font_bold);
    ImGui::Text("Master DSP Rack");
    if (g_font_bold) ImGui::PopFont();
    ImGui::Spacing();

    BeginCard("dsp_card", "3-BAND EQ / LPF / REVERB", StudioColors::kTeal);
    if (audio_ui) {
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::SliderFloat("##eq_lo", &audio_ui->eq_low_db, -12.0f, 12.0f, "EQ Low: %.1f dB");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::SliderFloat("##eq_md", &audio_ui->eq_mid_db, -12.0f, 12.0f, "EQ Mid: %.1f dB");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::SliderFloat("##eq_hi", &audio_ui->eq_high_db, -12.0f, 12.0f, "EQ High: %.1f dB");
        ImGui::Separator();
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::SliderFloat("##lpf_f", &audio_ui->lpf_cutoff_hz, 120.0f, 20000.0f, "LPF: %.0f Hz");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::SliderFloat("##lpf_r", &audio_ui->lpf_resonance, 0.1f, 4.0f, "Resonance: %.2f");
        ImGui::Separator();
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::SliderFloat("##rev_w", &audio_ui->reverb_wet, 0.0f, 1.0f, "Reverb Wet: %.2f");
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::SliderFloat("##rev_d", &audio_ui->reverb_decay_s, 0.1f, 6.0f, "Decay: %.2f s");
    } else {
        ImGui::TextColored(StudioColors::kMuted, "Audio DSP unavailable.");
    }
    EndCard();
}

void DrawShipRight() {
    const float half_w = (ImGui::GetContentRegionAvail().x - 6.0f) * 0.5f;
    ImGui::PushStyleColor(ImGuiCol_Button, g_ship_right_tab == 0 ? StudioColors::kActive : StudioColors::kCard);
    if (ImGui::Button("Profiler", ImVec2(half_w, 0.0f))) g_ship_right_tab = 0;
    ImGui::PopStyleColor();
    ImGui::SameLine(0.0f, 6.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, g_ship_right_tab == 1 ? StudioColors::kActive : StudioColors::kCard);
    if (ImGui::Button("Co-Dev & Net", ImVec2(half_w, 0.0f))) g_ship_right_tab = 1;
    ImGui::PopStyleColor();
    ImGui::Spacing();

    if (g_ship_right_tab == 0) {
        BeginCard("prof_card", "120-FRAME PROFILER", StudioColors::kEmerald);
        if (g_has_prof_ui) {
            bool rec = (g_prof_ui.recording != 0u);
            if (ImGui::Checkbox("Recording", &rec)) {
                g_prof_ui.recording = rec ? 1u : 0u;
                g_m5_ui_pending.dirty_recording = true;
                g_m5_ui_pending.recording = g_prof_ui.recording;
            }
            ImGui::SameLine();
            const bool zero_ok = (g_prof_ui.zero_alloc_violations == 0u);
            DrawStatusPill(zero_ok ? "ZERO-ALLOC" : "ALLOC WARN",
                           zero_ok ? StudioColors::kEmerald : StudioColors::kAmber,
                           zero_ok ? ImVec4(0.133f, 0.773f, 0.545f, 0.16f) : ImVec4(0.961f, 0.651f, 0.137f, 0.16f));

            float fallback_hist[8] = {};
            const float* hist_ptr = fallback_hist;
            int hist_count = 8;
            if (!g_frame_history_ms.empty()) {
                hist_ptr = g_frame_history_ms.data();
                hist_count = static_cast<int>(std::min<size_t>(g_frame_history_ms.size(), kMaxFrameHistory));
            } else {
                for (int i = 0; i < 8; ++i) {
                    fallback_hist[i] = std::isfinite(g_prof_ui.history_ms[i]) ? std::max(0.0f, g_prof_ui.history_ms[i]) : 0.0f;
                }
            }
            float hist_max = 20.0f;
            for (int i = 0; i < hist_count; ++i) {
                if (std::isfinite(hist_ptr[i]) && hist_ptr[i] > hist_max) hist_max = hist_ptr[i];
            }
            ImGui::PlotHistogram("##frame_hist", hist_ptr, hist_count, 0, "Frame ms", 0.0f, hist_max, ImVec2(-1.0f, 64.0f));

            const float cpu_ms = std::isfinite(g_prof_ui.cpu_frame_us) ? (g_prof_ui.cpu_frame_us * 0.001f) : 0.0f;
            const float gpu_ms = std::isfinite(g_prof_ui.gpu_frame_us) ? (g_prof_ui.gpu_frame_us * 0.001f) : 0.0f;
            if (g_font_mono) ImGui::PushFont(g_font_mono);
            ImGui::Text("CPU %.2f ms  |  GPU %.2f ms", static_cast<double>(cpu_ms), static_cast<double>(gpu_ms));
            ImGui::Text("P50 %.2f | P95 %.2f | P99 %.2f",
                        static_cast<double>(std::isfinite(g_prof_ui.p50_frame_ms) ? g_prof_ui.p50_frame_ms : 0.0f),
                        static_cast<double>(std::isfinite(g_prof_ui.p95_frame_ms) ? g_prof_ui.p95_frame_ms : 0.0f),
                        static_cast<double>(std::isfinite(g_prof_ui.p99_frame_ms) ? g_prof_ui.p99_frame_ms : 0.0f));
            ImGui::Text("A:%llu  B:%llu  C:%llu",
                        static_cast<unsigned long long>(g_prof_ui.frame_heap_allocs),
                        static_cast<unsigned long long>(g_prof_ui.frame_heap_bytes),
                        static_cast<unsigned long long>(g_prof_ui.frame_buffer_copies));
            if (g_font_mono) ImGui::PopFont();
            ImGui::Separator();

            static const char* kSpanLabels[8] = { "PHYS", "AI", "FX", "AUD", "SCR", "EXT", "PBR", "POST" };
            static const ImVec4 kSpanColors[8] = {
                ImVec4(0.22f, 0.74f, 0.97f, 1.0f), ImVec4(0.34f, 0.88f, 0.77f, 1.0f),
                ImVec4(0.97f, 0.73f, 0.31f, 1.0f), ImVec4(0.58f, 0.83f, 0.53f, 1.0f),
                ImVec4(0.77f, 0.60f, 0.97f, 1.0f), ImVec4(0.97f, 0.57f, 0.70f, 1.0f),
                ImVec4(0.38f, 0.65f, 0.98f, 1.0f), ImVec4(0.98f, 0.57f, 0.24f, 1.0f),
            };
            float max_span_us = 1000.0f;
            for (int i = 0; i < 8; ++i) {
                if (std::isfinite(g_prof_ui.span_us[i]) && g_prof_ui.span_us[i] > max_span_us) max_span_us = g_prof_ui.span_us[i];
            }
            for (int i = 0; i < 8; ++i) {
                const float us = (std::isfinite(g_prof_ui.span_us[i]) && g_prof_ui.span_us[i] >= 0.0f) ? g_prof_ui.span_us[i] : 0.0f;
                char overlay[48];
                std::snprintf(overlay, sizeof(overlay), "%s  %.0f us  [%uA]", kSpanLabels[i], static_cast<double>(us), g_prof_ui.span_allocs[i]);
                ImGui::PushStyleColor(ImGuiCol_PlotHistogram, kSpanColors[i]);
                ImGui::ProgressBar(std::clamp(us / max_span_us, 0.0f, 1.0f), ImVec2(-1.0f, 14.0f), overlay);
                ImGui::PopStyleColor();
            }
            const float bw = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
            if (ImGui::Button("Export Trace", ImVec2(bw, 0.0f))) {
                g_prof_ui.act_export_trace = 1u;
                g_m5_ui_pending.act_export_trace = 1u;
            }
            ImGui::SameLine();
            if (ImGui::Button("Reset", ImVec2(bw, 0.0f))) {
                g_prof_ui.act_reset_stats = 1u;
                g_m5_ui_pending.act_reset_stats = 1u;
            }
        } else {
            ImGui::TextColored(StudioColors::kMuted, "Profiler unavailable.");
        }
        EndCard();
    } else {
        BeginCard("net_card", "MULTIPLAYER & CO-DEV", StudioColors::kSky);
        if (g_has_net_ui) {
            const bool proved = (g_net_ui.codev_proved != 0u);
            DrawStatusPill(proved ? "CRDT PROVED" : "SYNCING",
                           proved ? StudioColors::kEmerald : StudioColors::kAmber,
                           proved ? ImVec4(0.133f, 0.773f, 0.545f, 0.16f) : ImVec4(0.961f, 0.651f, 0.137f, 0.16f));
            ImGui::SameLine();
            ImGui::TextColored(StudioColors::kMuted, "%u peers | L:%llu",
                               g_net_ui.peer_count, static_cast<unsigned long long>(g_net_ui.lamport_clock));
            ImGui::Text("RTT %.1f ms | Loss %.1f%% | NAT: %s",
                        static_cast<double>(std::isfinite(g_net_ui.rtt_ms) ? std::max(0.0f, g_net_ui.rtt_ms) : 0.0f),
                        static_cast<double>(std::isfinite(g_net_ui.packet_loss_pct) ? std::clamp(g_net_ui.packet_loss_pct, 0.0f, 100.0f) : 0.0f),
                        (g_net_ui.relay_active != 0u) ? "RELAY" : "STUN");
            ImGui::TextColored(StudioColors::kMuted, "TX:%llu RX:%llu | Port:%u",
                               static_cast<unsigned long long>(g_net_ui.bnet_packets_sent),
                               static_cast<unsigned long long>(g_net_ui.bnet_packets_recv),
                               g_net_ui.stun_mapped_port);
            ImGui::TextColored(g_net_ui.wan_crypto_ok ? StudioColors::kEmerald : StudioColors::kAmber,
                               "ChaCha20+HMAC: %s | Replay-64: %s",
                               g_net_ui.wan_crypto_ok ? "OK" : "WARN",
                               g_net_ui.replay_window_ok ? "OK" : "ERR");
            ImGui::TextColored(StudioColors::kMuted, "Mispred:%u | Rewind:%.1fms | Ring:%uF",
                               g_net_ui.prediction_mispredicts,
                               static_cast<double>(std::isfinite(g_net_ui.lag_comp_rewind_ms) ? std::max(0.0f, g_net_ui.lag_comp_rewind_ms) : 0.0f),
                               g_net_ui.lag_comp_frames);
            ImGui::Separator();

            bool show_fr = (g_net_ui.show_frustums != 0u);
            bool show_pn = (g_net_ui.show_pins != 0u);
            bool mpie = (g_net_ui.multi_pie_active != 0u);
            if (ImGui::Checkbox("Frustums", &show_fr)) {
                g_net_ui.show_frustums = show_fr ? 1u : 0u;
                g_m6_ui_pending.dirty_show_frustums = true;
                g_m6_ui_pending.show_frustums = g_net_ui.show_frustums;
            }
            ImGui::SameLine();
            if (ImGui::Checkbox("3D Pins", &show_pn)) {
                g_net_ui.show_pins = show_pn ? 1u : 0u;
                g_m6_ui_pending.dirty_show_pins = true;
                g_m6_ui_pending.show_pins = g_net_ui.show_pins;
            }
            if (ImGui::Checkbox("Multi-Client PIE", &mpie)) {
                g_net_ui.multi_pie_active = mpie ? 1u : 0u;
                g_m6_ui_pending.dirty_multi_pie_active = true;
                g_m6_ui_pending.multi_pie_active = g_net_ui.multi_pie_active;
            }
            const float bw = (ImGui::GetContentRegionAvail().x - 8.0f) * 0.5f;
            if (ImGui::Button("Sim WAN", ImVec2(bw, 0.0f))) { g_net_ui.act_simulate_wan = 1u; g_m6_ui_pending.act_simulate_wan = 1u; }
            ImGui::SameLine();
            if (ImGui::Button("Drop Pin", ImVec2(bw, 0.0f))) { g_net_ui.act_spawn_pin = 1u; g_m6_ui_pending.act_spawn_pin = 1u; }
            if (ImGui::Button("Send Chat", ImVec2(-1.0f, 0.0f))) { g_net_ui.act_send_chat = 1u; g_m6_ui_pending.act_send_chat = 1u; }

            ImGui::Separator();
            for (size_t i = 0u; i < g_collab_badges.size(); ++i) {
                const CollaboratorBadge& b = g_collab_badges[i];
                if (b.active == 0u) continue;
                char peer_name[25];
                CopyBoundedString(peer_name, sizeof(peer_name), b.name, sizeof(b.name));
                if (peer_name[0] == '\0') std::snprintf(peer_name, sizeof(peer_name), "Peer_%u", b.peer_id);
                const ImVec4 pcol(std::isfinite(b.color_r) ? std::clamp(b.color_r, 0.0f, 1.0f) : 0.4f,
                                  std::isfinite(b.color_g) ? std::clamp(b.color_g, 0.0f, 1.0f) : 0.8f,
                                  std::isfinite(b.color_b) ? std::clamp(b.color_b, 0.0f, 1.0f) : 1.0f, 1.0f);
                ImGui::TextColored(pcol, "o %s", peer_name);
                if (b.locked_entity_id != 0u && b.locked_entity_id != kNoEntityId) {
                    ImGui::SameLine();
                    ImGui::TextColored(StudioColors::kMuted, "Lock #%u", b.locked_entity_id);
                }
            }
            char chat_buf[49];
            CopyBoundedString(chat_buf, sizeof(chat_buf), g_net_ui.last_chat_msg, sizeof(g_net_ui.last_chat_msg));
            if (chat_buf[0] != '\0') {
                ImGui::TextWrapped("Chat: %s", chat_buf);
            }
        } else {
            ImGui::TextColored(StudioColors::kMuted, "Network telemetry unavailable.");
        }
        EndCard();
    }
}

void DrawRightSidebar(const StudioLayout& lay, const HierarchyItem* hierarchy, size_t hier_count,
                      EditorUiState* ui, AudioMixerState* audio_ui) {
    if (!g_show_right_panel || lay.right_w <= 0.0f) return;
    ImGui::SetNextWindowPos(ImVec2(lay.win_w - lay.right_w, lay.header_h), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(lay.right_w, lay.win_h - lay.header_h - lay.bottom_h), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, StudioColors::kPanel);
    if (ImGui::Begin("##BloodRight", nullptr, kShellFlags)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float rx = lay.win_w - lay.right_w;
        dl->AddLine(ImVec2(rx, lay.header_h), ImVec2(rx, lay.win_h - lay.bottom_h),
                    ImGui::ColorConvertFloat4ToU32(StudioColors::kBorder), 1.0f);
        switch (g_workspace) {
            case StudioWorkspace::Scene: DrawSceneRight(hierarchy, hier_count, ui); break;
            case StudioWorkspace::World: DrawWorldRight(); break;
            case StudioWorkspace::Code:  DrawCodeRight(); break;
            case StudioWorkspace::Audio: DrawAudioRight(audio_ui); break;
            case StudioWorkspace::Ship:  DrawShipRight(); break;
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
}

void DrawViewportChrome(const StudioLayout& lay, size_t hier_count, EditorUiState* ui) {
    // Top-left floating glass pill: Gizmos + 3D/2D.
    ImGui::SetNextWindowPos(ImVec2(lay.vp_x + 12.0f, lay.vp_y + 12.0f), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, StudioColors::kGlassBg);
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 0.08f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 5.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f, 0.0f));
    if (ImGui::Begin("##VpToolsPill", nullptr, kShellFlags | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar)) {
        auto tool_btn = [&](const char* lbl, bool active, const ImVec4& col) -> bool {
            ImGui::PushStyleColor(ImGuiCol_Button, active ? col : ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_Text, active ? ImVec4(1, 1, 1, 1) : StudioColors::kMuted);
            const bool p = ImGui::Button(lbl);
            ImGui::PopStyleColor(2);
            return p;
        };
        if (tool_btn("Q", ui->gizmo_mode == 0u, StudioColors::kSky)) ui->gizmo_mode = 0u;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Select (Q)");
        ImGui::SameLine();
        if (tool_btn("W", ui->gizmo_mode == 1u, StudioColors::kSky)) ui->gizmo_mode = 1u;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Move (W)");
        ImGui::SameLine();
        if (tool_btn("E", ui->gizmo_mode == 2u, StudioColors::kSky)) ui->gizmo_mode = 2u;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rotate (E)");
        ImGui::SameLine();
        if (tool_btn("R", ui->gizmo_mode == 3u, StudioColors::kSky)) ui->gizmo_mode = 3u;
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Scale (R)");
        ImGui::SameLine();
        ImGui::TextColored(StudioColors::kBorder, "|");
        ImGui::SameLine();
        if (tool_btn("3D", ui->mode_2d == 0u, StudioColors::kCrimson)) ui->mode_2d = 0u;
        ImGui::SameLine();
        if (tool_btn("2D", ui->mode_2d != 0u, StudioColors::kTeal)) ui->mode_2d = 1u;
    }
    ImGui::End();
    ImGui::PopStyleVar(4);
    ImGui::PopStyleColor(2);

    // Top-right floating glass pill: Shading dropdown + View options popover.
    if (lay.vp_w >= 430.0f) {
        const float pill_w = 188.0f;
        ImGui::SetNextWindowPos(ImVec2(lay.vp_x + lay.vp_w - pill_w - 12.0f, lay.vp_y + 12.0f), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, StudioColors::kGlassBg);
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 1.0f, 1.0f, 0.08f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 5.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(5.0f, 0.0f));
        if (ImGui::Begin("##VpViewPill", nullptr, kShellFlags | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar)) {
            static const char* kShading[] = { "Lit", "Normals", "Wireframe", "Clusters" };
            int shade_idx = std::clamp(static_cast<int>(ui->shading_mode), 0, 3);
            ImGui::SetNextItemWidth(104.0f);
            if (ImGui::Combo("##vp_shade", &shade_idx, kShading, 4)) {
                ui->shading_mode = static_cast<uint8_t>(shade_idx);
            }
            ImGui::SameLine();
            if (ImGui::Button("View")) {
                ImGui::OpenPopup("VpViewPopup");
            }
            if (ImGui::BeginPopup("VpViewPopup")) {
                bool is_def = (ui->render_path == 1u);
                if (ImGui::RadioButton("Deferred PBR", is_def)) ui->render_path = 1u;
                if (ImGui::RadioButton("Forward+ Clustered", !is_def)) ui->render_path = 0u;
                ImGui::Separator();
                bool shadows = (ui->enable_shadows != 0u);
                bool ssao = (ui->enable_ssao != 0u);
                bool bloom = (ui->enable_bloom != 0u);
                if (ImGui::Checkbox("Shadows", &shadows)) ui->enable_shadows = shadows ? 1u : 0u;
                if (ImGui::Checkbox("SSAO", &ssao)) ui->enable_ssao = ssao ? 1u : 0u;
                if (ImGui::Checkbox("Bloom", &bloom)) ui->enable_bloom = bloom ? 1u : 0u;
                ImGui::Checkbox("Studio Grid", &g_show_studio_grid);
                if (g_has_world_ui) {
                    bool show_hud = (g_world_ui.show_game_ui != 0u);
                    if (ImGui::Checkbox("Game HUD", &show_hud)) {
                        g_world_ui.show_game_ui = show_hud ? 1u : 0u;
                        g_world_ui_pending.dirty_show_game_ui = true;
                        g_world_ui_pending.show_game_ui = g_world_ui.show_game_ui;
                    }
                    bool show_nav = (g_world_ui.show_navmesh != 0u);
                    if (ImGui::Checkbox("NavMesh", &show_nav)) {
                        g_world_ui.show_navmesh = show_nav ? 1u : 0u;
                        g_world_ui_pending.dirty_show_navmesh = true;
                        g_world_ui_pending.show_navmesh = g_world_ui.show_navmesh;
                    }
                }
                ImGui::EndPopup();
            }
        }
        ImGui::End();
        ImGui::PopStyleVar(4);
        ImGui::PopStyleColor(2);
    }

    // Subtle bottom-center empty scene hint directly on BackgroundDrawList.
    if (hier_count == 0u && ui->is_playing == 0u && ui->mode_2d == 0u && lay.vp_w > 340.0f) {
        ImDrawList* bg = ImGui::GetBackgroundDrawList();
        const char* hint = "Empty Scene   -   Press N to add a Cube   -   Right-Click + WASD to fly";
        const ImVec2 ts = ImGui::CalcTextSize(hint);
        const float cx = lay.vp_x + lay.vp_w * 0.5f;
        const float by = lay.vp_y + lay.vp_h - 28.0f;
        const ImVec2 p0(cx - ts.x * 0.5f - 14.0f, by - 6.0f);
        const ImVec2 p1(cx + ts.x * 0.5f + 14.0f, by + ts.y + 6.0f);
        bg->AddRectFilled(p0, p1, IM_COL32(14, 17, 24, 190), 12.0f);
        bg->AddRect(p0, p1, IM_COL32(255, 255, 255, 22), 12.0f);
        bg->AddText(ImVec2(cx - ts.x * 0.5f, by), IM_COL32(180, 190, 210, 235), hint);
    }
}

void DrawBottomDrawer(const StudioLayout& lay,
                      const AssetEntry* assets, size_t asset_count,
                      const ConsoleEntry* logs, size_t log_count,
                      EditorUiState* ui) {
    ImGui::SetNextWindowPos(ImVec2(0.0f, lay.win_h - lay.bottom_h), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(lay.win_w, lay.bottom_h), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, StudioColors::kPanel);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 5.0f));
    if (ImGui::Begin("##BloodBottom", nullptr, kShellFlags | ImGuiWindowFlags_NoScrollbar)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float top_y = lay.win_h - lay.bottom_h;
        dl->AddLine(ImVec2(0.0f, top_y), ImVec2(lay.win_w, top_y),
                    ImGui::ColorConvertFloat4ToU32(StudioColors::kBorder), 1.0f);

        int warn_err = 0;
        if (logs) {
            for (size_t i = 0u; i < log_count; ++i) {
                if (logs[i].level >= 1u) ++warn_err;
            }
        }

        auto tab_btn = [&](int id, const char* lbl) {
            const bool active = (g_bottom_tab == id);
            ImGui::PushStyleColor(ImGuiCol_Button, active ? StudioColors::kActive : ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_Text, active ? StudioColors::kText : StudioColors::kMuted);
            if (ImGui::Button(lbl, ImVec2(0.0f, 24.0f))) {
                g_bottom_tab = active ? -1 : id;
            }
            ImGui::PopStyleColor(2);
        };
        tab_btn(0, "Assets");
        ImGui::SameLine(0.0f, 6.0f);
        char con_lbl[40];
        std::snprintf(con_lbl, sizeof(con_lbl), "Console (%zu)", log_count);
        tab_btn(1, con_lbl);
        if (warn_err > 0) {
            const ImVec2 rm = ImGui::GetItemRectMax();
            dl->AddCircleFilled(ImVec2(rm.x - 4.0f, rm.y - 19.0f), 3.0f,
                                ImGui::ColorConvertFloat4ToU32(StudioColors::kAmber));
        }
        ImGui::SameLine(0.0f, 6.0f);
        tab_btn(2, "Timeline");

        // Right-aligned live monospace telemetry.
        char telem[128];
        std::snprintf(telem, sizeof(telem), "%.0f FPS  |  %.1f ms  |  %u OBJ  |  %u TRIS  |  %llu ALLOC/F",
                      static_cast<double>(ui->fps),
                      static_cast<double>(ui->frame_ms),
                      ui->entity_count,
                      ui->tri_count,
                      static_cast<unsigned long long>(ui->frame_heap_allocs));
        if (g_font_mono) ImGui::PushFont(g_font_mono);
        const ImVec2 tw = ImGui::CalcTextSize(telem);
        if (tw.x + 280.0f < lay.win_w) {
            ImGui::SameLine(std::max(260.0f, lay.win_w - tw.x - 16.0f));
            ImGui::SetCursorPosY(8.0f);
            ImGui::TextColored((ui->frame_heap_allocs == 0u) ? StudioColors::kEmerald : StudioColors::kAmber, "%s", telem);
        }
        if (g_font_mono) ImGui::PopFont();

        if (g_bottom_tab >= 0) {
            ImGui::Separator();
            ImGui::BeginChild("##drawer_body", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None);
            if (g_bottom_tab == 0) {
                if (assets && asset_count > 0u) {
                    const int cols = std::max(1, static_cast<int>(lay.win_w / 240.0f));
                    ImGui::Columns(cols, "asset_cols", false);
                    for (size_t i = 0u; i < asset_count; ++i) {
                        const AssetEntry& a = assets[i];
                        char label_buf[73];
                        CopyBoundedString(label_buf, sizeof(label_buf), a.label, sizeof(a.label));
                        ImVec4 bcol{};
                        const char* badge = AssetKindBadge(a.kind, bcol);
                        ImGui::TextColored(bcol, "[%s]", badge);
                        ImGui::SameLine();
                        ImGui::Text("%s", label_buf);
                        ImGui::NextColumn();
                    }
                    ImGui::Columns(1);
                } else {
                    ImGui::TextColored(StudioColors::kMuted, "No assets indexed yet.");
                }
            } else if (g_bottom_tab == 1) {
                if (g_font_mono) ImGui::PushFont(g_font_mono);
                if (logs && log_count > 0u) {
                    for (size_t i = 0u; i < log_count; ++i) {
                        const ConsoleEntry& entry = logs[i];
                        char text_buf[129];
                        CopyBoundedString(text_buf, sizeof(text_buf), entry.text, sizeof(entry.text));
                        ImVec4 col = StudioColors::kText;
                        const char* tag = "INFO";
                        if (entry.level == 1u) { col = StudioColors::kAmber; tag = "WARN"; }
                        else if (entry.level >= 2u) { col = StudioColors::kCrimson; tag = "ERR "; }
                        ImGui::TextColored(col, "[%s] %s", tag, text_buf);
                    }
                } else {
                    ImGui::TextColored(StudioColors::kMuted, "Console is clean.");
                }
                if (g_font_mono) ImGui::PopFont();
            } else if (g_bottom_tab == 2) {
                if (AccentButton(ui->seq_playing != 0u ? "Pause##seq" : "Play##seq",
                                 StudioColors::kCrimson, StudioColors::kCrimsonHov, StudioColors::kCrimsonAct, ImVec2(78.0f, 0.0f))) {
                    ui->act_toggle_seq = 1u;
                }
                ImGui::SameLine();
                const float max_dur = std::max(ui->seq_duration, 0.1f);
                ImGui::SetNextItemWidth(std::max(180.0f, lay.win_w - 280.0f));
                ImGui::SliderFloat("##seq_scrub", &ui->seq_time, 0.0f, max_dur, "%.2f s");
                ImGui::SameLine();
                ImGui::TextColored(StudioColors::kMuted, "/ %.2f s", static_cast<double>(max_dur));
                ImGui::Spacing();
                ImGui::ProgressBar(std::clamp(ui->seq_time / max_dur, 0.0f, 1.0f), ImVec2(-1.0f, 14.0f), "");
                ImGui::TextColored(StudioColors::kMuted, "Tracks:  Transform   |   Camera   |   Lighting   |   Audio Cues");
            }
            ImGui::EndChild();
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

void DrawDimBackdrop(const StudioLayout& lay) {
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    if (bg) {
        bg->AddRectFilled(ImVec2(0.0f, 0.0f), ImVec2(lay.win_w, lay.win_h), IM_COL32(6, 8, 13, 185));
    }
}

void DrawQuickGuideModal(const StudioLayout& lay) {
    if (g_net_ui.show_quick_guide == 0u) return;
    DrawDimBackdrop(lay);

    const float mw = std::min(740.0f, lay.win_w - 40.0f);
    const float mh = std::min(430.0f, lay.win_h - 40.0f);
    ImGui::SetNextWindowPos(ImVec2((lay.win_w - mw) * 0.5f, (lay.win_h - mh) * 0.5f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(mw, mh), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, StudioColors::kPanel);
    ImGui::PushStyleColor(ImGuiCol_Border, StudioColors::kBorder);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(22.0f, 18.0f));

    bool guide_open = true;
    if (ImGui::Begin("##QuickGuideModal", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) guide_open = false;

        if (g_font_title) ImGui::PushFont(g_font_title);
        ImGui::Text("Quick Start Guide");
        if (g_font_title) ImGui::PopFont();
        ImGui::SameLine(mw - 68.0f);
        if (ImGui::Button("Close")) guide_open = false;
        ImGui::TextColored(StudioColors::kMuted, "Press F1 or Esc anytime to toggle this guide.");
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Columns(2, "qg_cols", false);
        BeginCard("qg_nav", "MOVING AROUND", StudioColors::kSky);
        ImGui::BulletText("Right-Click + WASD: Fly camera");
        ImGui::BulletText("Mouse Wheel: Zoom forward/back");
        ImGui::BulletText("Left-Click: Select object");
        ImGui::BulletText("Q / W / E / R: Select / Move / Rotate / Scale");
        EndCard();

        BeginCard("qg_edit", "BUILDING YOUR SCENE", StudioColors::kCrimson);
        ImGui::BulletText("Click + Add Object (or press N)");
        ImGui::BulletText("Use X / Y / Z boxes in Inspector");
        ImGui::BulletText("Ctrl+Z / Ctrl+Y: Undo / Redo");
        ImGui::BulletText("Press Play to test live physics");
        EndCard();
        ImGui::NextColumn();

        BeginCard("qg_ws", "WORKSPACES (TOP BAR)", StudioColors::kEmerald);
        ImGui::BulletText("Scene: Outliner, Inspector, 3D/2D");
        ImGui::BulletText("World: Terrain sculpt, NavMesh, FX");
        ImGui::BulletText("Code: Blueprints, Lua, Plugins, HUD");
        ImGui::BulletText("Audio / Ship: DSP Mixer, Profiler, Export");
        EndCard();

        BeginCard("qg_start", "TEMPLATES & DOCS", StudioColors::kPurple);
        ImGui::BulletText("File -> New Blank Project for empty scene");
        ImGui::BulletText("File -> Browse Templates for 4 starter kits");
        ImGui::BulletText("Bottom bar toggles Assets, Console, Timeline");
        ImGui::BulletText("Offline docs: docs/index.html");
        EndCard();
        ImGui::Columns(1);
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);

    if (!guide_open) {
        g_net_ui.show_quick_guide = 0u;
        g_m6_ui_pending.dirty_show_quick_guide = true;
        g_m6_ui_pending.show_quick_guide = 0u;
    }
}

void DrawHubModal(const StudioLayout& lay) {
    if (g_hub_sdk_ui.show_hub_modal == 0u) return;
    DrawDimBackdrop(lay);

    const float mw = std::min(880.0f, lay.win_w - 40.0f);
    const float mh = std::min(560.0f, lay.win_h - 40.0f);
    ImGui::SetNextWindowPos(ImVec2((lay.win_w - mw) * 0.5f, (lay.win_h - mh) * 0.5f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(mw, mh), ImGuiCond_Always);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, StudioColors::kPanel);
    ImGui::PushStyleColor(ImGuiCol_Border, StudioColors::kBorder);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.0f, 20.0f));

    bool hub_open = true;
    if (ImGui::Begin("##BloodHubModal", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) hub_open = false;

        if (g_font_title) ImGui::PushFont(g_font_title);
        ImGui::Text("Blood Hub");
        if (g_font_title) ImGui::PopFont();
        ImGui::SameLine();
        DrawStatusPill("v1.0", StudioColors::kCrimson, ImVec4(0.878f, 0.243f, 0.322f, 0.16f));
        ImGui::SameLine(mw - 72.0f);
        if (ImGui::Button("Close")) hub_open = false;
        ImGui::TextColored(StudioColors::kMuted, "Choose a blank canvas or launch a ready-made starter template.");
        ImGui::Spacing();

        const char* kTabs[3] = { "Projects", "Templates", "Installs" };
        for (int t = 0; t < 3; ++t) {
            if (t > 0) ImGui::SameLine();
            const bool active = (g_hub_sdk_ui.hub_tab == static_cast<uint8_t>(t));
            ImGui::PushStyleColor(ImGuiCol_Button, active ? StudioColors::kCrimson : StudioColors::kCard);
            ImGui::PushStyleColor(ImGuiCol_Text, active ? ImVec4(1, 1, 1, 1) : StudioColors::kMuted);
            if (ImGui::Button(kTabs[t], ImVec2(110.0f, 30.0f))) {
                g_hub_sdk_ui.hub_tab = static_cast<uint8_t>(t);
                g_m7_ui_pending.dirty_hub_tab = true;
                g_m7_ui_pending.hub_tab = static_cast<uint8_t>(t);
            }
            ImGui::PopStyleColor(2);
        }
        ImGui::Separator();
        ImGui::Spacing();

        char proj_buf[33];
        char inst_buf[33];
        ActiveProjectDisplayName(proj_buf);
        CopyBoundedString(inst_buf, sizeof(inst_buf), g_hub_sdk_ui.install_summary, sizeof(g_hub_sdk_ui.install_summary));

        if (g_hub_sdk_ui.hub_tab == 0u) {
            BeginCard("hub_proj_hero", "START FRESH", StudioColors::kCrimson);
            if (g_font_bold) ImGui::PushFont(g_font_bold);
            ImGui::Text("Blank Project (Empty Scene)");
            if (g_font_bold) ImGui::PopFont();
            ImGui::TextColored(StudioColors::kMuted, "Zero preset objects, zero lights, zero HUD clutter — ready to build immediately.");
            ImGui::Spacing();
            if (AccentButton("Create Blank Project", StudioColors::kCrimson, StudioColors::kCrimsonHov, StudioColors::kCrimsonAct, ImVec2(190.0f, 32.0f))) {
                RequestLaunchKit(4u, 5u);
            }
            ImGui::SameLine();
            if (ImGui::Button("Browse Starter Kits", ImVec2(170.0f, 32.0f))) {
                g_hub_sdk_ui.hub_tab = 1u;
                g_m7_ui_pending.dirty_hub_tab = true;
                g_m7_ui_pending.hub_tab = 1u;
            }
            EndCard();

            BeginCard("hub_proj_info", "CURRENT SESSION", StudioColors::kSky);
            ImGui::Text("Active Project: %s", proj_buf);
            ImGui::TextColored(StudioColors::kMuted, "Projects: %u  |  Templates: %u  |  Extensions: %u/%u ON",
                               g_hub_sdk_ui.project_count,
                               (g_hub_sdk_ui.kit_count > 0u) ? g_hub_sdk_ui.kit_count : 5u,
                               g_hub_sdk_ui.ext_enabled,
                               g_hub_sdk_ui.ext_total);
            EndCard();
        } else if (g_hub_sdk_ui.hub_tab == 1u) {
            BeginCard("hub_blank_banner", "BLANK PROJECT", StudioColors::kText);
            ImGui::TextColored(StudioColors::kMuted, "Clean empty scene (0 objects, 0 lights, 0 preset HUD) - build from scratch.");
            ImGui::Spacing();
            if (AccentButton("Launch Blank", StudioColors::kCrimson, StudioColors::kCrimsonHov, StudioColors::kCrimsonAct, ImVec2(140.0f, 0.0f))) {
                RequestLaunchKit(4u, 5u);
            }
            ImGui::SameLine();
            if (ImGui::Button("Scaffold", ImVec2(110.0f, 0.0f))) {
                g_hub_sdk_ui.selected_kit = 4u;
                g_m7_ui_pending.dirty_selected_kit = true;
                g_m7_ui_pending.selected_kit = 4u;
                g_m7_ui_pending.act_scaffold_kit = 5u;
            }
            EndCard();

            struct KitCard { const char* name; const char* tag; const char* desc; ImVec4 col; };
            static const KitCard kKits[4] = {
                { "FPS Arena", "3D", "Cover arena, target orbs, crosshair HUD & InputMap.", StudioColors::kSky },
                { "Third-Person Action", "3D", "Hero character, follow camera, braziers & combo HUD.", StudioColors::kAmber },
                { "2D Platformer", "2D", "Tilemap2D, Light2D torches, coins & 2D physics.", StudioColors::kEmerald },
                { "Top-Down RPG", "3D", "Isometric shrines, AI/NavMesh, quest & minimap HUD.", StudioColors::kPurple },
            };
            ImGui::Columns(2, "hub_kits_grid", false);
            for (int k = 0; k < 4; ++k) {
                char cid[16];
                std::snprintf(cid, sizeof(cid), "kit_card_%d", k);
                BeginCard(cid, kKits[k].tag, kKits[k].col);
                ImGui::PushID(k);
                if (g_font_bold) ImGui::PushFont(g_font_bold);
                ImGui::TextColored(kKits[k].col, "%s", kKits[k].name);
                if (g_font_bold) ImGui::PopFont();
                ImGui::TextWrapped("%s", kKits[k].desc);
                ImGui::Spacing();
                if (AccentButton("Launch", kKits[k].col, kKits[k].col, kKits[k].col, ImVec2(96.0f, 0.0f))) {
                    RequestLaunchKit(static_cast<uint8_t>(k), static_cast<uint8_t>(k + 1));
                }
                ImGui::SameLine();
                if (ImGui::Button("Scaffold", ImVec2(96.0f, 0.0f))) {
                    g_hub_sdk_ui.selected_kit = static_cast<uint8_t>(k);
                    g_m7_ui_pending.dirty_selected_kit = true;
                    g_m7_ui_pending.selected_kit = static_cast<uint8_t>(k);
                    g_m7_ui_pending.act_scaffold_kit = static_cast<uint8_t>(k + 1);
                }
                ImGui::PopID();
                EndCard();
                if (k == 1) ImGui::NextColumn();
            }
            ImGui::Columns(1);
        } else {
            BeginCard("hub_inst_card", "TOOLCHAIN & DOCS", StudioColors::kEmerald);
            ImGui::Text("Installed Toolchains: %u", g_hub_sdk_ui.install_count);
            ImGui::Text("Summary: %s", (inst_buf[0] != '\0') ? inst_buf : "Blood 0.0.26 ready (DX12 + Linux + Wasm32)");
            ImGui::TextColored(StudioColors::kMuted, "Offline Documentation: docs/index.html");
            EndCard();
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);

    if (!hub_open) {
        g_hub_sdk_ui.show_hub_modal = 0u;
        g_m7_ui_pending.dirty_show_hub_modal = true;
        g_m7_ui_pending.show_hub_modal = 0u;
    }
}

void DrawEditorUi(const HierarchyItem* hierarchy, size_t hier_count,
                  const AssetEntry* assets, size_t asset_count,
                  const ConsoleEntry* logs, size_t log_count,
                  EditorUiState* ui,
                  AudioMixerState* audio_ui,
                  ScriptStudioState* script_ui,
                  const StudioLayout& lay) {
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    if (!g_workspace_auto_synced) {
        g_workspace_auto_synced = true;
        if (g_has_net_ui && g_net_ui.show_frustums != 0u && g_has_world_ui && g_world_ui.world_mode != 0u) {
            g_workspace = StudioWorkspace::Ship;
            g_ship_right_tab = 1;
        }
    }

    DrawGameUiQuadsImGui(lay);

    if (audio_ui) audio_ui->act_trigger_sfx = 0u;
    if (script_ui) {
        script_ui->act_bp_run = 0u;
        script_ui->act_lua_reload = 0u;
        script_ui->act_plugin_reload = 0u;
    }

    if (!ui) {
        ImGui::Render();
        return;
    }

    // Reset one-shot actions before collecting this frame's UI interactions.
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

    if (ImGui::IsKeyPressed(ImGuiKey_F1)) {
        const uint8_t next_show = (g_net_ui.show_quick_guide == 0u) ? 1u : 0u;
        g_net_ui.show_quick_guide = next_show;
        g_m6_ui_pending.dirty_show_quick_guide = true;
        g_m6_ui_pending.show_quick_guide = next_show;
    }

    DrawHeaderBar(lay, ui);
    DrawLeftSidebar(lay, hierarchy, hier_count, ui, audio_ui, script_ui);
    DrawRightSidebar(lay, hierarchy, hier_count, ui, audio_ui);
    DrawViewportChrome(lay, hier_count, ui);
    DrawBottomDrawer(lay, assets, asset_count, logs, log_count, ui);
    DrawQuickGuideModal(lay);
    DrawHubModal(lay);

    ImGui::Render();
}

} // namespace

extern "C" {

int32_t gfx_init(const char* title, int32_t width, int32_t height) {
    if (width <= 0 || height <= 0) return -1;

    // Dynamically enable Per-Monitor V2 DPI awareness on Windows 10/11 without extra link libs.
    if (HMODULE user32 = GetModuleHandleA("user32.dll")) {
        using SetDpiCtxFn = BOOL(WINAPI*)(void*);
        auto set_dpi = reinterpret_cast<SetDpiCtxFn>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        if (set_dpi) {
            set_dpi(reinterpret_cast<void*>(static_cast<intptr_t>(-4))); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        }
    }

    int32_t desired_w = width;
    int32_t desired_h = height;
    if (desired_w == 1280 && desired_h == 720) {
        desired_w = 1440;
        desired_h = 900;
    }

    RECT work_rc = { 0, 0, 1920, 1080 };
    SystemParametersInfoA(SPI_GETWORKAREA, 0u, &work_rc, 0u);
    const int32_t work_w = std::max<int32_t>(work_rc.right - work_rc.left - 48, 800);
    const int32_t work_h = std::max<int32_t>(work_rc.bottom - work_rc.top - 48, 600);
    desired_w = std::min(desired_w, work_w);
    desired_h = std::min(desired_h, work_h);

    g_should_close = false;
    g_minimized = false;
    g_needs_resize = false;
    g_has_mouse = false;
    g_scroll_accum = 0.0f;
    g_viewport_rmb_dragging = false;
    g_workspace_auto_synced = false;

    WNDCLASSA wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.lpszClassName = "BloodEngineWnd";
    RegisterClassA(&wc);

    RECT win_rc = { 0, 0, desired_w, desired_h };
    AdjustWindowRect(&win_rc, WS_OVERLAPPEDWINDOW, FALSE);
    const int32_t outer_w = win_rc.right - win_rc.left;
    const int32_t outer_h = win_rc.bottom - win_rc.top;
    const int32_t pos_x = work_rc.left + std::max<int32_t>(0, (work_rc.right - work_rc.left - outer_w) / 2);
    const int32_t pos_y = work_rc.top + std::max<int32_t>(0, (work_rc.bottom - work_rc.top - outer_h) / 2);

    g_hwnd = CreateWindowExA(
        0u, wc.lpszClassName, title ? title : "Blood Studio",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        pos_x, pos_y, outer_w, outer_h,
        nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_hwnd) return -1;

    // Dynamically enable Windows 11 native dark title bar via dwmapi.dll (zero extra .lib).
    if (HMODULE dwm = LoadLibraryA("dwmapi.dll")) {
        using DwmSetAttrFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        auto dwm_set = reinterpret_cast<DwmSetAttrFn>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
        if (dwm_set) {
            BOOL dark = TRUE;
            dwm_set(g_hwnd, 20u, &dark, sizeof(dark)); // DWMWA_USE_IMMERSIVE_DARK_MODE
        }
    }

    RECT client_rc = {};
    GetClientRect(g_hwnd, &client_rc);
    g_width = std::max<int32_t>(client_rc.right, 320);
    g_height = std::max<int32_t>(client_rc.bottom, 240);
    width = g_width;
    height = g_height;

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
    if (!CreateTextureResource(1u, 1u, true, white_px, g_default_white_tex)) {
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

        if (!CreateUploadBuffer(sizeof(ParticleInstance) * kMaxParticles, &fc.particle_buf)) return -15;
        fc.particle_buf->Map(0u, nullptr, reinterpret_cast<void**>(&fc.particle_mapped));

        if (!CreateUploadBuffer(sizeof(DebugLine3D) * kMaxDebugLines, &fc.line_buf)) return -16;
        fc.line_buf->Map(0u, nullptr, reinterpret_cast<void**>(&fc.line_mapped));

        if (!CreateUploadBuffer(sizeof(UiQuad2D) * kMaxUiQuads, &fc.ui_quad_buf)) return -17;
        fc.ui_quad_buf->Map(0u, nullptr, reinterpret_cast<void**>(&fc.ui_quad_mapped));
        fc.fence_value = 0u;
    }

    D3D12_HEAP_PROPERTIES uav_heap = {};
    uav_heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC uav_desc = {};
    uav_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    uav_desc.Width = static_cast<UINT64>(sizeof(ParticleInstance) * kMaxParticles);
    uav_desc.Height = 1u;
    uav_desc.DepthOrArraySize = 1u;
    uav_desc.MipLevels = 1u;
    uav_desc.SampleDesc.Count = 1u;
    uav_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    uav_desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    if (FAILED(g_device->CreateCommittedResource(
            &uav_heap, D3D12_HEAP_FLAG_NONE, &uav_desc,
            D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, nullptr,
            IID_PPV_ARGS(&g_particle_uav_buf)))) {
        return -18;
    }

    g_sprite_order.reserve(kMaxSprites);
    g_particles.reserve(kMaxParticles);
    g_debug_lines.reserve(kMaxDebugLines);
    g_frame_lines.reserve(kMaxDebugLines);
    g_ui_quads.reserve(kMaxUiQuads);
    g_particles.clear();
    g_debug_lines.clear();
    g_frame_lines.clear();
    g_ui_quads.clear();
    g_world_ui = WorldStudioState{};
    g_has_world_ui = false;
    g_world_ui_pending = PendingWorldUiEdits{};
    g_frame_history_ms.reserve(kMaxFrameHistory);
    g_frame_history_ms.clear();
    g_prof_ui = ProfilerState{};
    g_export_ui = ExportPakState{};
    g_has_prof_ui = false;
    g_has_export_ui = false;
    g_m5_ui_pending = PendingM5UiEdits{};
    g_collab_badges.reserve(kMaxCollabBadges);
    g_collab_badges.clear();
    g_net_ui = NetCoDevState{};
    g_has_net_ui = false;
    g_m6_ui_pending = PendingM6UiEdits{};
    g_ext_infos.reserve(kMaxExtensions);
    g_ext_infos.clear();
    g_hub_sdk_ui = HubSdkState{};
    g_has_hub_sdk_ui = false;
    g_m7_ui_pending = PendingM7UiEdits{};
    g_last_gpu_pbr_us = 0.0f;
    g_last_gpu_post_us = 0.0f;
    for (UINT i = 0u; i < kFramesInFlight; ++i) {
        g_frame_has_timestamps[i] = false;
    }

    g_timestamp_freq = 0u;
    if (g_queue) {
        uint64_t freq = 0u;
        if (SUCCEEDED(g_queue->GetTimestampFrequency(&freq)) && freq > 0u) {
            g_timestamp_freq = freq;
        }
    }
    D3D12_QUERY_HEAP_DESC qh_desc = {};
    qh_desc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    qh_desc.Count = kTotalTimestampQueries;
    qh_desc.NodeMask = 0u;
    if (SUCCEEDED(g_device->CreateQueryHeap(&qh_desc, IID_PPV_ARGS(&g_timestamp_heap)))) {
        D3D12_HEAP_PROPERTIES rb_heap = {};
        rb_heap.Type = D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC rb_desc = {};
        rb_desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rb_desc.Width = static_cast<UINT64>(kTotalTimestampQueries) * sizeof(uint64_t);
        rb_desc.Height = 1u;
        rb_desc.DepthOrArraySize = 1u;
        rb_desc.MipLevels = 1u;
        rb_desc.SampleDesc.Count = 1u;
        rb_desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(g_device->CreateCommittedResource(
                &rb_heap, D3D12_HEAP_FLAG_NONE, &rb_desc,
                D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                IID_PPV_ARGS(&g_timestamp_readback)))) {
            g_timestamp_heap->Release();
            g_timestamp_heap = nullptr;
        }
    }

    g_device->CreateCommandList(0u, D3D12_COMMAND_LIST_TYPE_DIRECT, g_frames[0].cmd_alloc, nullptr, IID_PPV_ARGS(&g_cmd));
    g_cmd->Close();

    g_device->CreateFence(0u, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_fence));
    g_fence_event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    g_next_fence_value = 0u;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    LoadStudioFonts();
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

    auto existing = g_textures.find(tex_id);
    if (existing != g_textures.end()) {
        CancelPendingUploadFor(existing->second.res);
        // Never overwrite an in-flight SRV descriptor slot in-place; retire both resource and slot.
        RetireTexture(existing->second.res, existing->second.srv_index);
        g_textures.erase(existing);
    }

    if (width == 0u && height == 0u && byte_len == 0u && !rgba) {
        return 0;
    }
    if (width == 0u || height == 0u || !rgba) {
        return -1;
    }

    const size_t w = static_cast<size_t>(width);
    const size_t h = static_cast<size_t>(height);
    if (w > std::numeric_limits<size_t>::max() / 4u / h || byte_len < w * h * 4u) {
        return -1;
    }

    GpuTexture tex = {};
    if (!CreateTextureResource(width, height, clamp_edge != 0u, rgba, tex)) {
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
    const int32_t client_w = (rc.right > 0) ? rc.right : g_width;
    const int32_t client_h = (rc.bottom > 0) ? rc.bottom : g_height;
    const StudioLayout lay = ComputeStudioLayout(client_w, client_h);
    const bool in_viewport =
        (client_pt.x >= static_cast<int32_t>(lay.vp_x)) &&
        (client_pt.x < static_cast<int32_t>(lay.vp_x + lay.vp_w)) &&
        (client_pt.y >= static_cast<int32_t>(lay.vp_y)) &&
        (client_pt.y < static_cast<int32_t>(lay.vp_y + lay.vp_h));
    const uint8_t rmb_down = key_down(VK_RBUTTON);
    if (rmb_down == 0u) {
        g_viewport_rmb_dragging = false;
    } else if (in_viewport && !io.WantCaptureMouse) {
        g_viewport_rmb_dragging = true;
    }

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
    out->mouse_rmb = rmb_down;
    out->mouse_mmb = key_down(VK_MBUTTON);
    out->ui_wants_mouse = g_viewport_rmb_dragging ? 0u : ((io.WantCaptureMouse || !in_viewport) ? 1u : 0u);
    out->ui_wants_keyboard = io.WantCaptureKeyboard ? 1u : 0u;
    out->pad0 = 0u;
    out->scroll_delta = g_scroll_accum;
    g_scroll_accum = 0.0f;
    out->mouse_dx = dx;
    out->mouse_dy = dy;
    out->mouse_x = client_pt.x;
    out->mouse_y = client_pt.y;
    out->viewport_w = std::max<int32_t>(static_cast<int32_t>(lay.vp_w), 120);
    out->viewport_h = std::max<int32_t>(static_cast<int32_t>(lay.vp_h), 120);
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
                      EditorUiState* ui,
                      AudioMixerState* audio_ui,
                      ScriptStudioState* script_ui) {
    if (!cam || !g_swapchain || !g_cmd || !g_queue) {
        if (audio_ui) audio_ui->act_trigger_sfx = 0u;
        if (script_ui) {
            script_ui->act_bp_run = 0u;
            script_ui->act_lua_reload = 0u;
            script_ui->act_plugin_reload = 0u;
        }
        return;
    }

    if (g_needs_resize && !g_minimized && g_pending_resize_w > 0u && g_pending_resize_h > 0u) {
        g_needs_resize = false;
        ResizeTargets(g_pending_resize_w, g_pending_resize_h);
    }
    if (g_minimized || g_width <= 0 || g_height <= 0 ||
        !g_depth_buf || !g_pick_buf || !g_gbuf_rt0 || !g_gbuf_rt1 || !g_gbuf_rt2) {
        return;
    }

    const UINT frame_idx = g_swapchain->GetCurrentBackBufferIndex();
    FrameContext& fc = g_frames[frame_idx];
    // Wait only on this frame slot's fence (3-frame-in-flight ring, zero per-frame WaitForGpuIdle stall).
    WaitForFenceValue(fc.fence_value);
    if (g_frame_has_timestamps[frame_idx] && g_timestamp_readback && g_timestamp_freq > 0u) {
        const UINT q_base = frame_idx * kQueriesPerFrame;
        const SIZE_T byte_off = static_cast<SIZE_T>(q_base) * sizeof(uint64_t);
        const D3D12_RANGE read_range = { byte_off, byte_off + 4u * sizeof(uint64_t) };
        uint8_t* mapped = nullptr;
        if (SUCCEEDED(g_timestamp_readback->Map(0u, &read_range, reinterpret_cast<void**>(&mapped))) && mapped) {
            uint64_t ts[4] = {};
            std::memcpy(ts, mapped + byte_off, sizeof(ts));
            const D3D12_RANGE empty_write = { 0u, 0u };
            g_timestamp_readback->Unmap(0u, &empty_write);
            const double inv_freq_us = 1000000.0 / static_cast<double>(g_timestamp_freq);
            if (ts[1] >= ts[0]) {
                g_last_gpu_pbr_us = static_cast<float>(static_cast<double>(ts[1] - ts[0]) * inv_freq_us);
            }
            if (ts[3] >= ts[2]) {
                g_last_gpu_post_us = static_cast<float>(static_cast<double>(ts[3] - ts[2]) * inv_freq_us);
            }
        }
        g_frame_has_timestamps[frame_idx] = false;
    }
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
    // cb_pad0 carries world_mode flag (1.0 = open-world daytime sky gradient, 0.0 = studio sky).
    cb.cb_pad0 = (g_has_world_ui && g_world_ui.world_mode != 0u) ? 1.0f : 0.0f;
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

    const bool is_2d = (cfg.flags & kPostFlagMode2D) != 0u;
    const StudioLayout ui_lay = ComputeStudioLayout(g_width, g_height);
    DrawEditorUi(hierarchy, hier_count, assets, asset_count, logs, log_count, ui, audio_ui, script_ui, ui_lay);
    const StudioLayout lay = ComputeStudioLayout(g_width, g_height);

    const size_t clamped_particles = (!g_particles.empty() && (!g_has_world_ui || g_world_ui.show_particles != 0u))
        ? std::min<size_t>(g_particles.size(), kMaxParticles) : 0u;
    BuildStudioFrameLines(is_2d);
    const size_t clamped_lines = std::min<size_t>(g_frame_lines.size(), kMaxDebugLines);
    const size_t clamped_ui_quads = std::min<size_t>(g_ui_quads.size(), kMaxUiQuads);
    if (clamped_particles > 0u && fc.particle_mapped) {
        std::memcpy(fc.particle_mapped, g_particles.data(), clamped_particles * sizeof(ParticleInstance));
    }
    if (clamped_lines > 0u && fc.line_mapped) {
        std::memcpy(fc.line_mapped, g_frame_lines.data(), clamped_lines * sizeof(DebugLine3D));
    }
    if (clamped_ui_quads > 0u && fc.ui_quad_mapped) {
        std::memcpy(fc.ui_quad_mapped, g_ui_quads.data(), clamped_ui_quads * sizeof(UiQuad2D));
    }

    const bool is_deferred = (!is_2d && cfg.render_path == 1u);
    ID3D12PipelineState* start_pso = is_2d
        ? g_pso_2d
        : (is_deferred
            ? ((cfg.shading_mode == 2u) ? g_pso_gbuf_wire : g_pso_gbuf)
            : ((cfg.shading_mode == 2u) ? g_pso_3d_wire : g_pso_3d));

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

    D3D12_CPU_DESCRIPTOR_HANDLE rtv_base = g_rtv_heap->GetCPUDescriptorHandleForHeapStart();
    D3D12_CPU_DESCRIPTOR_HANDLE color_rtv = rtv_base;
    color_rtv.ptr += static_cast<SIZE_T>(frame_idx) * g_rtv_size;
    D3D12_CPU_DESCRIPTOR_HANDLE pick_rtv = rtv_base;
    pick_rtv.ptr += static_cast<SIZE_T>(kPickRtvIndex) * g_rtv_size;
    D3D12_CPU_DESCRIPTOR_HANDLE dsv = g_dsv_heap->GetCPUDescriptorHandleForHeapStart();

    ID3D12DescriptorHeap* heaps[] = { g_srv_heap };
    g_cmd->SetDescriptorHeaps(1u, heaps);

    // Clear full swapchain backbuffer to obsidian shell color before scissoring to the center viewport.
    const float shell_clear[4] = { 0.051f, 0.059f, 0.078f, 1.0f };
    g_cmd->ClearRenderTargetView(color_rtv, shell_clear, 0u, nullptr);

    const LONG vp_l = std::clamp<LONG>(static_cast<LONG>(lay.vp_x), 0, g_width);
    const LONG vp_t = std::clamp<LONG>(static_cast<LONG>(lay.vp_y), 0, g_height);
    const LONG vp_r = std::clamp<LONG>(static_cast<LONG>(lay.vp_x + lay.vp_w), vp_l, g_width);
    const LONG vp_b = std::clamp<LONG>(static_cast<LONG>(lay.vp_y + lay.vp_h), vp_t, g_height);
    D3D12_VIEWPORT vp = {
        static_cast<float>(vp_l),
        static_cast<float>(vp_t),
        static_cast<float>(std::max<LONG>(vp_r - vp_l, 1)),
        static_cast<float>(std::max<LONG>(vp_b - vp_t, 1)),
        0.0f,
        1.0f,
    };
    D3D12_RECT scissor = { vp_l, vp_t, vp_r, vp_b };
    g_cmd->RSSetViewports(1u, &vp);
    g_cmd->RSSetScissorRects(1u, &scissor);

    const float clear_pick[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    g_cmd->ClearRenderTargetView(pick_rtv, clear_pick, 0u, nullptr);

    const UINT q_base = frame_idx * kQueriesPerFrame;
    if (g_timestamp_heap && g_timestamp_readback) {
        g_cmd->EndQuery(g_timestamp_heap, D3D12_QUERY_TYPE_TIMESTAMP, q_base + 0u);
    }

    if (is_2d) {
        const float fog_sum = cfg.fog_r + cfg.fog_g + cfg.fog_b;
        const float clear_2d[4] = {
            (fog_sum > 0.05f) ? std::clamp(cfg.fog_r, 0.0f, 1.0f) : 0.42f,
            (fog_sum > 0.05f) ? std::clamp(cfg.fog_g, 0.0f, 1.0f) : 0.70f,
            (fog_sum > 0.05f) ? std::clamp(cfg.fog_b, 0.0f, 1.0f) : 0.96f,
            1.0f,
        };
        g_cmd->ClearRenderTargetView(color_rtv, clear_2d, 1u, &scissor);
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
    } else if (is_deferred) {
        // Pass 1: 4-MRT G-Buffer geometry pass (RT0=Albedo+Metallic, RT1=Normal+Roughness, RT2=Pos+Emissive, RT3=PickID).
        D3D12_CPU_DESCRIPTOR_HANDLE gbuf0_rtv = rtv_base;
        gbuf0_rtv.ptr += static_cast<SIZE_T>(kGBuf0RtvIndex) * g_rtv_size;
        D3D12_CPU_DESCRIPTOR_HANDLE gbuf1_rtv = rtv_base;
        gbuf1_rtv.ptr += static_cast<SIZE_T>(kGBuf1RtvIndex) * g_rtv_size;
        D3D12_CPU_DESCRIPTOR_HANDLE gbuf2_rtv = rtv_base;
        gbuf2_rtv.ptr += static_cast<SIZE_T>(kGBuf2RtvIndex) * g_rtv_size;

        const float clear_zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        g_cmd->ClearRenderTargetView(gbuf0_rtv, clear_zero, 0u, nullptr);
        g_cmd->ClearRenderTargetView(gbuf1_rtv, clear_zero, 0u, nullptr);
        g_cmd->ClearRenderTargetView(gbuf2_rtv, clear_zero, 0u, nullptr);
        g_cmd->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 0.0f, 0u, 0u, nullptr);

        D3D12_CPU_DESCRIPTOR_HANDLE gbuf_rtvs[4] = { gbuf0_rtv, gbuf1_rtv, gbuf2_rtv, pick_rtv };
        g_cmd->OMSetRenderTargets(4u, gbuf_rtvs, FALSE, &dsv);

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

        auto make_bar = [](ID3D12Resource* res, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
            D3D12_RESOURCE_BARRIER b = {};
            b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b.Transition.pResource = res;
            b.Transition.StateBefore = before;
            b.Transition.StateAfter = after;
            b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            return b;
        };

        D3D12_RESOURCE_BARRIER to_srv[5] = {
            make_bar(g_gbuf_rt0, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
            make_bar(g_gbuf_rt1, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
            make_bar(g_gbuf_rt2, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
            make_bar(g_depth_buf, D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
            make_bar(g_pick_buf, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE),
        };
        g_cmd->ResourceBarrier(5u, to_srv);

        // Pass 2: Fullscreen Deferred Lighting + SSAO + ACES Filmic resolve into swapchain backbuffer.
        g_cmd->OMSetRenderTargets(1u, &color_rtv, FALSE, nullptr);
        g_cmd->SetPipelineState(g_pso_def_light);
        g_cmd->SetGraphicsRootSignature(g_root_sig_def_light);
        g_cmd->SetGraphicsRootConstantBufferView(0u, fc.cb_buf->GetGPUVirtualAddress());
        g_cmd->SetGraphicsRootShaderResourceView(1u, fc.light_buf->GetGPUVirtualAddress());
        g_cmd->SetGraphicsRootDescriptorTable(2u, SrvGpuHandle(kGBufSrvBase));
        g_cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        g_cmd->DrawInstanced(3u, 1u, 0u, 0u);

        D3D12_RESOURCE_BARRIER to_rt[5] = {
            make_bar(g_gbuf_rt0, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET),
            make_bar(g_gbuf_rt1, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET),
            make_bar(g_gbuf_rt2, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET),
            make_bar(g_depth_buf, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_DEPTH_WRITE),
            make_bar(g_pick_buf, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET),
        };
        g_cmd->ResourceBarrier(5u, to_rt);
    } else {
        // Single-pass Forward+ PBR path.
        const bool world_sky = (g_has_world_ui && g_world_ui.world_mode != 0u);
        const float clear_color[4] = {
            world_sky ? 0.36f : 0.05f,
            world_sky ? 0.62f : 0.06f,
            world_sky ? 0.88f : 0.09f,
            1.0f,
        };
        g_cmd->ClearRenderTargetView(color_rtv, clear_color, 1u, &scissor);
        g_cmd->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 0.0f, 0u, 0u, nullptr);

        if (world_sky && g_root_sig_fwd_sky && g_pso_fwd_sky) {
            g_cmd->OMSetRenderTargets(1u, &color_rtv, FALSE, nullptr);
            g_cmd->SetPipelineState(g_pso_fwd_sky);
            g_cmd->SetGraphicsRootSignature(g_root_sig_fwd_sky);
            g_cmd->SetGraphicsRootConstantBufferView(0u, fc.cb_buf->GetGPUVirtualAddress());
            g_cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            g_cmd->DrawInstanced(3u, 1u, 0u, 0u);
            g_cmd->SetPipelineState((cfg.shading_mode == 2u) ? g_pso_3d_wire : g_pso_3d);
        }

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

    if (g_timestamp_heap && g_timestamp_readback) {
        g_cmd->EndQuery(g_timestamp_heap, D3D12_QUERY_TYPE_TIMESTAMP, q_base + 1u);
        g_cmd->EndQuery(g_timestamp_heap, D3D12_QUERY_TYPE_TIMESTAMP, q_base + 2u);
    }

    // M4 GPU Compute particle simulation + reverse-Z 3D debug lines + additive particle billboards.
    if (!is_2d && (clamped_particles > 0u || clamped_lines > 0u)) {
        auto make_ov_bar = [](ID3D12Resource* res, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
            D3D12_RESOURCE_BARRIER b = {};
            b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b.Transition.pResource = res;
            b.Transition.StateBefore = before;
            b.Transition.StateAfter = after;
            b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            return b;
        };

        if (clamped_particles > 0u && g_particle_uav_buf && fc.particle_buf && g_root_sig_compute && g_pso_particle_cs) {
            D3D12_RESOURCE_BARRIER b_copy = make_ov_bar(
                g_particle_uav_buf, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
            g_cmd->ResourceBarrier(1u, &b_copy);
            g_cmd->CopyBufferRegion(
                g_particle_uav_buf, 0u, fc.particle_buf, 0u,
                static_cast<UINT64>(clamped_particles * sizeof(ParticleInstance)));
            D3D12_RESOURCE_BARRIER b_uav = make_ov_bar(
                g_particle_uav_buf, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            g_cmd->ResourceBarrier(1u, &b_uav);

            const uint32_t pt_count_u32 = static_cast<uint32_t>(clamped_particles);
            const float sim_dt = 0.016f;
            const float wind_x = g_has_world_ui ? (g_world_ui.wind_strength * 0.25f) : 0.1f;
            const float wind_z = 0.0f;
            uint32_t cs_consts[4] = {};
            cs_consts[0] = pt_count_u32;
            std::memcpy(&cs_consts[1], &sim_dt, sizeof(float));
            std::memcpy(&cs_consts[2], &wind_x, sizeof(float));
            std::memcpy(&cs_consts[3], &wind_z, sizeof(float));

            g_cmd->SetComputeRootSignature(g_root_sig_compute);
            g_cmd->SetPipelineState(g_pso_particle_cs);
            g_cmd->SetComputeRoot32BitConstants(0u, 4u, cs_consts, 0u);
            g_cmd->SetComputeRootUnorderedAccessView(1u, g_particle_uav_buf->GetGPUVirtualAddress());
            g_cmd->Dispatch((pt_count_u32 + 63u) / 64u, 1u, 1u);

            D3D12_RESOURCE_BARRIER uav_sync = {};
            uav_sync.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
            uav_sync.UAV.pResource = g_particle_uav_buf;
            g_cmd->ResourceBarrier(1u, &uav_sync);

            D3D12_RESOURCE_BARRIER b_srv = make_ov_bar(
                g_particle_uav_buf, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            g_cmd->ResourceBarrier(1u, &b_srv);
        }

        g_cmd->OMSetRenderTargets(1u, &color_rtv, FALSE, &dsv);

        if (clamped_lines > 0u && fc.line_buf && g_root_sig_lines && g_pso_3d_lines) {
            g_cmd->SetGraphicsRootSignature(g_root_sig_lines);
            g_cmd->SetPipelineState(g_pso_3d_lines);
            g_cmd->SetGraphicsRootConstantBufferView(0u, fc.cb_buf->GetGPUVirtualAddress());
            g_cmd->SetGraphicsRootShaderResourceView(1u, fc.line_buf->GetGPUVirtualAddress());
            g_cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_LINELIST);
            g_cmd->DrawInstanced(2u, static_cast<UINT>(clamped_lines), 0u, 0u);
        }

        if (clamped_particles > 0u && g_particle_uav_buf && g_root_sig_particles && g_pso_particles) {
            g_cmd->SetGraphicsRootSignature(g_root_sig_particles);
            g_cmd->SetPipelineState(g_pso_particles);
            g_cmd->SetGraphicsRootConstantBufferView(0u, fc.cb_buf->GetGPUVirtualAddress());
            g_cmd->SetGraphicsRootShaderResourceView(1u, g_particle_uav_buf->GetGPUVirtualAddress());
            g_cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            g_cmd->DrawInstanced(6u, static_cast<UINT>(clamped_particles), 0u, 0u);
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

    if (g_timestamp_heap && g_timestamp_readback) {
        g_cmd->EndQuery(g_timestamp_heap, D3D12_QUERY_TYPE_TIMESTAMP, q_base + 3u);
        g_cmd->ResolveQueryData(
            g_timestamp_heap,
            D3D12_QUERY_TYPE_TIMESTAMP,
            q_base,
            4u,
            g_timestamp_readback,
            static_cast<UINT64>(q_base) * sizeof(uint64_t));
        g_frame_has_timestamps[frame_idx] = true;
    }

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

void gfx_submit_world_overlays(const ParticleInstance* particles, size_t particle_count,
                               const DebugLine3D* lines, size_t line_count,
                               const UiQuad2D* ui_quads, size_t ui_quad_count,
                               WorldStudioState* world_ui) {
    g_particles.clear();
    if (particles && particle_count > 0u) {
        const size_t n = std::min<size_t>(particle_count, kMaxParticles);
        g_particles.assign(particles, particles + n);
    }
    g_debug_lines.clear();
    if (lines && line_count > 0u) {
        const size_t n = std::min<size_t>(line_count, kMaxDebugLines);
        g_debug_lines.assign(lines, lines + n);
    }
    g_ui_quads.clear();
    if (ui_quads && ui_quad_count > 0u) {
        const size_t n = std::min<size_t>(ui_quad_count, kMaxUiQuads);
        g_ui_quads.assign(ui_quads, ui_quads + n);
    }
    if (world_ui) {
        // Clear incoming one-shot flags first, then flush pending ImGui edits/actions from the
        // prior frame so apply_m4_ui() receives them after gfx_submit_frame() returns.
        world_ui->act_erode = 0u;
        world_ui->act_bake_nav = 0u;
        world_ui->act_rebind_demo = 0u;
        if (g_world_ui_pending.dirty_world_mode)     world_ui->world_mode = g_world_ui_pending.world_mode;
        if (g_world_ui_pending.dirty_show_navmesh)   world_ui->show_navmesh = g_world_ui_pending.show_navmesh;
        if (g_world_ui_pending.dirty_show_game_ui)   world_ui->show_game_ui = g_world_ui_pending.show_game_ui;
        if (g_world_ui_pending.dirty_show_particles) world_ui->show_particles = g_world_ui_pending.show_particles;
        if (g_world_ui_pending.dirty_brush_mode)     world_ui->brush_mode = g_world_ui_pending.brush_mode;
        if (g_world_ui_pending.dirty_brush_radius)   world_ui->brush_radius = g_world_ui_pending.brush_radius;
        if (g_world_ui_pending.dirty_wind_strength)  world_ui->wind_strength = g_world_ui_pending.wind_strength;
        if (g_world_ui_pending.act_erode != 0u)      world_ui->act_erode = 1u;
        if (g_world_ui_pending.act_bake_nav != 0u)   world_ui->act_bake_nav = 1u;
        if (g_world_ui_pending.act_rebind_demo != 0u) world_ui->act_rebind_demo = 1u;
        g_world_ui_pending = PendingWorldUiEdits{};
        g_world_ui = *world_ui;
        g_has_world_ui = true;
    } else {
        g_world_ui_pending = PendingWorldUiEdits{};
        g_world_ui = WorldStudioState{};
        g_has_world_ui = false;
    }
}

void gfx_submit_m5_state(const float* frame_history_ms, size_t history_count,
                         ProfilerState* prof_ui, ExportPakState* export_ui) {
    g_frame_history_ms.clear();
    if (frame_history_ms && history_count > 0u) {
        const size_t n = std::min<size_t>(history_count, kMaxFrameHistory);
        for (size_t i = 0u; i < n; ++i) {
            const float v = frame_history_ms[i];
            g_frame_history_ms.push_back((std::isfinite(v) && v >= 0.0f) ? v : 0.0f);
        }
    }

    if (prof_ui) {
        // Clear incoming one-shot flags first, then apply pending ImGui edits/actions
        // and write back real DX12 hardware GPU timestamp query pass timings.
        prof_ui->act_export_trace = 0u;
        prof_ui->act_reset_stats = 0u;
        if (g_m5_ui_pending.dirty_recording) {
            prof_ui->recording = g_m5_ui_pending.recording;
        }
        if (g_m5_ui_pending.act_export_trace != 0u) {
            prof_ui->act_export_trace = 1u;
        }
        if (g_m5_ui_pending.act_reset_stats != 0u) {
            prof_ui->act_reset_stats = 1u;
        }
        prof_ui->span_us[6] = g_last_gpu_pbr_us;
        prof_ui->span_us[7] = g_last_gpu_post_us;
        prof_ui->gpu_frame_us = g_last_gpu_pbr_us + g_last_gpu_post_us;
        g_m5_ui_pending.dirty_recording = false;
        g_m5_ui_pending.act_export_trace = 0u;
        g_m5_ui_pending.act_reset_stats = 0u;
        g_prof_ui = *prof_ui;
        g_has_prof_ui = true;
    } else {
        g_m5_ui_pending.dirty_recording = false;
        g_m5_ui_pending.act_export_trace = 0u;
        g_m5_ui_pending.act_reset_stats = 0u;
        g_prof_ui = ProfilerState{};
        g_has_prof_ui = false;
    }

    if (export_ui) {
        // Clear incoming one-shot flags first, then apply pending ImGui edits/actions.
        export_ui->act_run_export = 0u;
        export_ui->act_verify_pak = 0u;
        if (g_m5_ui_pending.dirty_target_platform) {
            export_ui->target_platform = g_m5_ui_pending.target_platform;
        }
        if (g_m5_ui_pending.dirty_codec_mode) {
            export_ui->codec_mode = g_m5_ui_pending.codec_mode;
        }
        if (g_m5_ui_pending.act_run_export != 0u) {
            export_ui->act_run_export = 1u;
        }
        if (g_m5_ui_pending.act_verify_pak != 0u) {
            export_ui->act_verify_pak = 1u;
        }
        g_m5_ui_pending.dirty_target_platform = false;
        g_m5_ui_pending.dirty_codec_mode = false;
        g_m5_ui_pending.act_run_export = 0u;
        g_m5_ui_pending.act_verify_pak = 0u;
        g_export_ui = *export_ui;
        g_has_export_ui = true;
    } else {
        g_m5_ui_pending.dirty_target_platform = false;
        g_m5_ui_pending.dirty_codec_mode = false;
        g_m5_ui_pending.act_run_export = 0u;
        g_m5_ui_pending.act_verify_pak = 0u;
        g_export_ui = ExportPakState{};
        g_has_export_ui = false;
    }
}

void gfx_submit_m6_state(const CollaboratorBadge* peers, size_t peer_count,
                         NetCoDevState* net_ui) {
    g_collab_badges.clear();
    if (peers && peer_count > 0u) {
        const size_t n = std::min<size_t>(peer_count, kMaxCollabBadges);
        g_collab_badges.assign(peers, peers + n);
    }

    if (net_ui) {
        // Clear incoming one-shot flags first, then apply pending ImGui edits/actions.
        net_ui->act_simulate_wan = 0u;
        net_ui->act_spawn_pin = 0u;
        net_ui->act_toggle_multi_pie = 0u;
        net_ui->act_send_chat = 0u;
        if (g_m6_ui_pending.dirty_show_frustums) {
            net_ui->show_frustums = g_m6_ui_pending.show_frustums;
        }
        if (g_m6_ui_pending.dirty_show_pins) {
            net_ui->show_pins = g_m6_ui_pending.show_pins;
        }
        if (g_m6_ui_pending.dirty_show_quick_guide) {
            net_ui->show_quick_guide = g_m6_ui_pending.show_quick_guide;
        }
        if (g_m6_ui_pending.dirty_multi_pie_active) {
            net_ui->multi_pie_active = g_m6_ui_pending.multi_pie_active;
        }
        if (g_m6_ui_pending.act_simulate_wan != 0u) {
            net_ui->act_simulate_wan = 1u;
        }
        if (g_m6_ui_pending.act_spawn_pin != 0u) {
            net_ui->act_spawn_pin = 1u;
        }
        if (g_m6_ui_pending.act_toggle_multi_pie != 0u) {
            net_ui->act_toggle_multi_pie = 1u;
        }
        if (g_m6_ui_pending.act_send_chat != 0u) {
            net_ui->act_send_chat = 1u;
        }
        g_m6_ui_pending = PendingM6UiEdits{};
        g_net_ui = *net_ui;
        g_has_net_ui = true;
    } else {
        g_m6_ui_pending = PendingM6UiEdits{};
        g_net_ui = NetCoDevState{};
        g_has_net_ui = false;
    }
}

void gfx_submit_m7_state(const ExtensionInfo* exts, size_t ext_count,
                         HubSdkState* hub_sdk_ui) {
    g_ext_infos.clear();
    if (exts && ext_count > 0u) {
        const size_t n = std::min<size_t>(ext_count, kMaxExtensions);
        g_ext_infos.assign(exts, exts + n);
    }

    if (hub_sdk_ui) {
        // Clear incoming one-shot flags first, then apply pending ImGui edits/actions.
        hub_sdk_ui->act_launch_kit = 0u;
        hub_sdk_ui->act_scaffold_kit = 0u;
        hub_sdk_ui->act_toggle_ext_idx = 255u;
        if (g_m7_ui_pending.dirty_show_hub_modal) {
            hub_sdk_ui->show_hub_modal = g_m7_ui_pending.show_hub_modal;
        }
        if (g_m7_ui_pending.dirty_show_ext_gizmos) {
            hub_sdk_ui->show_ext_gizmos = g_m7_ui_pending.show_ext_gizmos;
        }
        if (g_m7_ui_pending.dirty_hub_tab) {
            hub_sdk_ui->hub_tab = g_m7_ui_pending.hub_tab;
        }
        if (g_m7_ui_pending.dirty_selected_kit) {
            hub_sdk_ui->selected_kit = g_m7_ui_pending.selected_kit;
        }
        if (g_m7_ui_pending.act_launch_kit != 0u) {
            hub_sdk_ui->act_launch_kit = g_m7_ui_pending.act_launch_kit;
        }
        if (g_m7_ui_pending.act_scaffold_kit != 0u) {
            hub_sdk_ui->act_scaffold_kit = g_m7_ui_pending.act_scaffold_kit;
        }
        if (g_m7_ui_pending.act_toggle_ext_idx != 255u) {
            hub_sdk_ui->act_toggle_ext_idx = g_m7_ui_pending.act_toggle_ext_idx;
        }
        g_m7_ui_pending = PendingM7UiEdits{};
        g_hub_sdk_ui = *hub_sdk_ui;
        g_has_hub_sdk_ui = true;
    } else {
        g_m7_ui_pending = PendingM7UiEdits{};
        g_hub_sdk_ui = HubSdkState{};
        g_has_hub_sdk_ui = false;
    }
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
        if (fc.ui_quad_buf)  { fc.ui_quad_buf->Unmap(0u, nullptr);  fc.ui_quad_buf->Release();  fc.ui_quad_buf = nullptr;  fc.ui_quad_mapped = nullptr; }
        if (fc.line_buf)     { fc.line_buf->Unmap(0u, nullptr);     fc.line_buf->Release();     fc.line_buf = nullptr;     fc.line_mapped = nullptr; }
        if (fc.particle_buf) { fc.particle_buf->Unmap(0u, nullptr); fc.particle_buf->Release(); fc.particle_buf = nullptr; fc.particle_mapped = nullptr; }
        if (fc.light2d_buf)  { fc.light2d_buf->Unmap(0u, nullptr);  fc.light2d_buf->Release();  fc.light2d_buf = nullptr;  fc.light2d_mapped = nullptr; }
        if (fc.sprite_buf)   { fc.sprite_buf->Unmap(0u, nullptr);   fc.sprite_buf->Release();   fc.sprite_buf = nullptr;   fc.sprite_mapped = nullptr; }
        if (fc.light_buf)    { fc.light_buf->Unmap(0u, nullptr);    fc.light_buf->Release();    fc.light_buf = nullptr;    fc.light_mapped = nullptr; }
        if (fc.inst_buf)     { fc.inst_buf->Unmap(0u, nullptr);     fc.inst_buf->Release();     fc.inst_buf = nullptr;     fc.inst_mapped = nullptr; }
        if (fc.cb_buf)       { fc.cb_buf->Unmap(0u, nullptr);       fc.cb_buf->Release();       fc.cb_buf = nullptr;       fc.cb_mapped = nullptr; }
        if (fc.cmd_alloc)    { fc.cmd_alloc->Release(); fc.cmd_alloc = nullptr; }
    }

    ReleaseSizeDependentTargets();

    if (g_fence_event) { CloseHandle(g_fence_event); g_fence_event = nullptr; }
    if (g_pso_particles) { g_pso_particles->Release(); g_pso_particles = nullptr; }
    if (g_root_sig_particles) { g_root_sig_particles->Release(); g_root_sig_particles = nullptr; }
    if (g_pso_3d_lines) { g_pso_3d_lines->Release(); g_pso_3d_lines = nullptr; }
    if (g_root_sig_lines) { g_root_sig_lines->Release(); g_root_sig_lines = nullptr; }
    if (g_pso_particle_cs) { g_pso_particle_cs->Release(); g_pso_particle_cs = nullptr; }
    if (g_root_sig_compute) { g_root_sig_compute->Release(); g_root_sig_compute = nullptr; }
    if (g_particle_uav_buf) { g_particle_uav_buf->Release(); g_particle_uav_buf = nullptr; }
    if (g_pso_def_light) { g_pso_def_light->Release(); g_pso_def_light = nullptr; }
    if (g_root_sig_def_light) { g_root_sig_def_light->Release(); g_root_sig_def_light = nullptr; }
    if (g_pso_gbuf_wire) { g_pso_gbuf_wire->Release(); g_pso_gbuf_wire = nullptr; }
    if (g_pso_gbuf) { g_pso_gbuf->Release(); g_pso_gbuf = nullptr; }
    if (g_pso_2d_add) { g_pso_2d_add->Release(); g_pso_2d_add = nullptr; }
    if (g_pso_2d) { g_pso_2d->Release(); g_pso_2d = nullptr; }
    if (g_root_sig_2d) { g_root_sig_2d->Release(); g_root_sig_2d = nullptr; }
    if (g_pso_fwd_sky) { g_pso_fwd_sky->Release(); g_pso_fwd_sky = nullptr; }
    if (g_root_sig_fwd_sky) { g_root_sig_fwd_sky->Release(); g_root_sig_fwd_sky = nullptr; }
    if (g_pso_3d_wire) { g_pso_3d_wire->Release(); g_pso_3d_wire = nullptr; }
    if (g_pso_3d) { g_pso_3d->Release(); g_pso_3d = nullptr; }
    if (g_root_sig_3d) { g_root_sig_3d->Release(); g_root_sig_3d = nullptr; }
    if (g_timestamp_readback) { g_timestamp_readback->Release(); g_timestamp_readback = nullptr; }
    if (g_timestamp_heap) { g_timestamp_heap->Release(); g_timestamp_heap = nullptr; }
    g_timestamp_freq = 0u;
    for (UINT i = 0u; i < kFramesInFlight; ++i) {
        g_frame_has_timestamps[i] = false;
    }
    g_last_gpu_pbr_us = 0.0f;
    g_last_gpu_post_us = 0.0f;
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
    g_particles.clear();
    g_debug_lines.clear();
    g_frame_lines.clear();
    g_ui_quads.clear();
    g_world_ui = WorldStudioState{};
    g_has_world_ui = false;
    g_world_ui_pending = PendingWorldUiEdits{};
    g_frame_history_ms.clear();
    g_prof_ui = ProfilerState{};
    g_export_ui = ExportPakState{};
    g_has_prof_ui = false;
    g_has_export_ui = false;
    g_m5_ui_pending = PendingM5UiEdits{};
    g_collab_badges.clear();
    g_net_ui = NetCoDevState{};
    g_has_net_ui = false;
    g_m6_ui_pending = PendingM6UiEdits{};
    g_ext_infos.clear();
    g_hub_sdk_ui = HubSdkState{};
    g_has_hub_sdk_ui = false;
    g_m7_ui_pending = PendingM7UiEdits{};
    g_srv_free_list.clear();
}

int32_t audio_init(uint32_t sample_rate, uint32_t block_frames) {
    if (sample_rate < 8000u || sample_rate > 192000u || block_frames == 0u || block_frames > 16384u) {
        return -1;
    }

    audio_shutdown();

    {
        std::lock_guard<std::mutex> lock(g_audio_mutex);
        g_audio_capture_ring.assign(kAudioRingSamples, 0.0f);
        g_audio_cap_read_idx = 0u;
        g_audio_cap_write_idx = 0u;
        g_audio_cap_count = 0u;
        g_wasapi_ring.assign(kAudioRingSamples, 0.0f);
        g_wasapi_read_pos.store(0u, std::memory_order_relaxed);
        g_wasapi_write_pos.store(0u, std::memory_order_relaxed);
        g_wasapi_active.store(false, std::memory_order_relaxed);
        g_audio_stop_flag.store(false, std::memory_order_relaxed);
        g_audio_sample_rate = sample_rate;
        g_audio_block_frames = block_frames;
        g_audio_initialized = true;
        g_audio_thread = std::thread(WasapiRenderThreadMain, sample_rate, block_frames);
    }
    return 0;
}

int32_t audio_submit_pcm(const float* stereo_interleaved, size_t sample_count) {
    if (sample_count > 0u && !stereo_interleaved) return -1;
    if ((sample_count % 2u) != 0u) return -1;

    std::lock_guard<std::mutex> lock(g_audio_mutex);
    if (!g_audio_initialized || g_audio_capture_ring.size() != kAudioRingSamples) return -1;
    if (sample_count == 0u) return 0;

    size_t start_offset = 0u;
    size_t to_write = sample_count;
    if (to_write >= kAudioRingSamples) {
        start_offset = to_write - kAudioRingSamples;
        to_write = kAudioRingSamples;
        g_audio_cap_read_idx = 0u;
        g_audio_cap_write_idx = 0u;
        g_audio_cap_count = 0u;
    } else if (g_audio_cap_count + to_write > kAudioRingSamples) {
        const size_t drop = (g_audio_cap_count + to_write) - kAudioRingSamples;
        g_audio_cap_read_idx = (g_audio_cap_read_idx + drop) % kAudioRingSamples;
        g_audio_cap_count -= drop;
    }

    const bool push_wasapi = g_wasapi_active.load(std::memory_order_acquire) &&
                             (g_wasapi_ring.size() == kAudioRingSamples);
    const size_t w_pos = push_wasapi ? g_wasapi_write_pos.load(std::memory_order_relaxed) : 0u;
    const size_t r_pos = push_wasapi ? g_wasapi_read_pos.load(std::memory_order_acquire) : 0u;
    const size_t w_used = w_pos - r_pos;
    const size_t w_free = (push_wasapi && w_used < kAudioRingSamples) ? (kAudioRingSamples - w_used) : 0u;
    const size_t w_push = std::min(to_write, w_free) & ~static_cast<size_t>(1u);

    for (size_t i = 0u; i < to_write; ++i) {
        const float raw = stereo_interleaved[start_offset + i];
        const float clean = std::isfinite(raw) ? std::clamp(raw, -1.0f, 1.0f) : 0.0f;
        g_audio_capture_ring[g_audio_cap_write_idx] = clean;
        g_audio_cap_write_idx = (g_audio_cap_write_idx + 1u) % kAudioRingSamples;
        if (i < w_push) {
            g_wasapi_ring[(w_pos + i) & kAudioRingMask] = clean;
        }
    }
    g_audio_cap_count += to_write;
    if (push_wasapi && w_push > 0u) {
        g_wasapi_write_pos.store(w_pos + w_push, std::memory_order_release);
    }
    return 0;
}

int32_t audio_read_captured_pcm(float* out_stereo, size_t sample_count) {
    if (sample_count > 0u && !out_stereo) return -1;

    std::lock_guard<std::mutex> lock(g_audio_mutex);
    if (!g_audio_initialized || g_audio_capture_ring.size() != kAudioRingSamples) return -1;
    if (sample_count == 0u) return 0;

    const size_t max_i32 = static_cast<size_t>(std::numeric_limits<int32_t>::max());
    size_t to_read = std::min({sample_count, g_audio_cap_count, max_i32});
    to_read &= ~static_cast<size_t>(1u);

    for (size_t i = 0u; i < to_read; ++i) {
        out_stereo[i] = g_audio_capture_ring[g_audio_cap_read_idx];
        g_audio_cap_read_idx = (g_audio_cap_read_idx + 1u) % kAudioRingSamples;
    }
    g_audio_cap_count -= to_read;
    return static_cast<int32_t>(to_read);
}

void audio_shutdown(void) {
    g_audio_stop_flag.store(true, std::memory_order_release);
    std::thread join_target;
    {
        std::lock_guard<std::mutex> lock(g_audio_mutex);
        if (g_audio_thread.joinable()) {
            join_target = std::move(g_audio_thread);
        }
    }
    if (join_target.joinable()) {
        join_target.join();
    }

    std::lock_guard<std::mutex> lock(g_audio_mutex);
    std::vector<float>().swap(g_audio_capture_ring);
    std::vector<float>().swap(g_wasapi_ring);
    g_audio_cap_read_idx = 0u;
    g_audio_cap_write_idx = 0u;
    g_audio_cap_count = 0u;
    g_wasapi_read_pos.store(0u, std::memory_order_relaxed);
    g_wasapi_write_pos.store(0u, std::memory_order_relaxed);
    g_wasapi_active.store(false, std::memory_order_relaxed);
    g_audio_sample_rate = 0u;
    g_audio_block_frames = 0u;
    g_audio_initialized = false;
}

int32_t plugin_load(const char* path) {
    if (!path || path[0] == '\0') return -1;

    int32_t slot_idx = -1;
    {
        std::lock_guard<std::mutex> lock(g_plugin_mutex);
        for (int32_t i = 0; i < kMaxPluginSlots; ++i) {
            if (!g_plugin_slots[static_cast<size_t>(i)].active) {
                slot_idx = i;
                g_plugin_slots[static_cast<size_t>(i)].active = true;
                break;
            }
        }
    }
    if (slot_idx < 0) return -2;

    auto release_slot = [slot_idx]() {
        std::lock_guard<std::mutex> lock(g_plugin_mutex);
        g_plugin_slots[static_cast<size_t>(slot_idx)] = PluginSlot{};
    };

    HMODULE mod = LoadLibraryA(path);
    if (!mod) {
        release_slot();
        return -3;
    }

    PluginSlot loaded = {};
    loaded.active = true;
    loaded.module = mod;
    if (!LoadPluginSymbol(mod, "plugin_abi_version", loaded.fn_abi_version) ||
        !LoadPluginSymbol(mod, "plugin_init", loaded.fn_init) ||
        !LoadPluginSymbol(mod, "plugin_step", loaded.fn_step) ||
        !LoadPluginSymbol(mod, "plugin_snapshot_save", loaded.fn_snapshot_save) ||
        !LoadPluginSymbol(mod, "plugin_snapshot_load", loaded.fn_snapshot_load) ||
        !LoadPluginSymbol(mod, "plugin_shutdown", loaded.fn_shutdown)) {
        FreeLibrary(mod);
        release_slot();
        return -4;
    }

    if (loaded.fn_abi_version() != kExpectedPluginAbi) {
        FreeLibrary(mod);
        release_slot();
        return -5;
    }

    const uint64_t hot_handle = loaded.fn_init();
    if (hot_handle == 0u) {
        FreeLibrary(mod);
        release_slot();
        return -6;
    }
    loaded.hot_handle = hot_handle;

    {
        std::lock_guard<std::mutex> lock(g_plugin_mutex);
        g_plugin_slots[static_cast<size_t>(slot_idx)] = loaded;
    }
    return slot_idx;
}

int32_t plugin_step(int32_t handle, float dt, uint32_t entity_count, float* out_impulse_y) {
    if (handle < 0 || handle >= kMaxPluginSlots || !out_impulse_y) return -1;

    PluginStepFn fn = nullptr;
    uint64_t hot_handle = 0u;
    {
        std::lock_guard<std::mutex> lock(g_plugin_mutex);
        const PluginSlot& slot = g_plugin_slots[static_cast<size_t>(handle)];
        if (!slot.active || !slot.fn_step || slot.hot_handle == 0u) return -1;
        fn = slot.fn_step;
        hot_handle = slot.hot_handle;
    }
    return fn(hot_handle, dt, entity_count, out_impulse_y);
}

int32_t plugin_snapshot_save(int32_t handle, uint8_t* out_buf, size_t out_len, uint32_t* out_written) {
    if (handle < 0 || handle >= kMaxPluginSlots || !out_written || (out_len > 0u && !out_buf)) return -1;

    PluginSnapshotSaveFn fn = nullptr;
    uint64_t hot_handle = 0u;
    {
        std::lock_guard<std::mutex> lock(g_plugin_mutex);
        const PluginSlot& slot = g_plugin_slots[static_cast<size_t>(handle)];
        if (!slot.active || !slot.fn_snapshot_save || slot.hot_handle == 0u) return -1;
        fn = slot.fn_snapshot_save;
        hot_handle = slot.hot_handle;
    }
    return fn(hot_handle, out_buf, out_len, out_written);
}

int32_t plugin_snapshot_load(int32_t handle, const uint8_t* in_buf, size_t in_len) {
    if (handle < 0 || handle >= kMaxPluginSlots || (in_len > 0u && !in_buf)) return -1;

    PluginSnapshotLoadFn fn = nullptr;
    uint64_t hot_handle = 0u;
    {
        std::lock_guard<std::mutex> lock(g_plugin_mutex);
        const PluginSlot& slot = g_plugin_slots[static_cast<size_t>(handle)];
        if (!slot.active || !slot.fn_snapshot_load || slot.hot_handle == 0u) return -1;
        fn = slot.fn_snapshot_load;
        hot_handle = slot.hot_handle;
    }
    return fn(hot_handle, in_buf, in_len);
}

void plugin_unload(int32_t handle) {
    if (handle < 0 || handle >= kMaxPluginSlots) return;

    PluginSlot slot = {};
    {
        std::lock_guard<std::mutex> lock(g_plugin_mutex);
        PluginSlot& ref = g_plugin_slots[static_cast<size_t>(handle)];
        if (!ref.active) return;
        slot = ref;
        ref = PluginSlot{};
    }

    if (slot.fn_shutdown && slot.hot_handle != 0u) {
        (void)slot.fn_shutdown(slot.hot_handle);
    }
    if (slot.module) {
        FreeLibrary(slot.module);
    }
}

} // extern "C"
