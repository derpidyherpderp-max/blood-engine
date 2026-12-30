#include "blood_engine_abi.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <limits>
#include <mutex>
#include <unordered_map>
#include <vector>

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

namespace {

constexpr uint32_t kMaxInstances = 8192u;
constexpr uint32_t kMaxLights = 64u;
constexpr uint32_t kMaxSprites = 4096u;
constexpr uint32_t kMaxLights2D = 64u;
constexpr uint32_t kMaxParticles = 4096u;
constexpr uint32_t kMaxDebugLines = 4096u;
constexpr uint32_t kMaxUiQuads = 256u;
constexpr uint32_t kNoEntityId = 0xFFFFFFFFu;
constexpr float kPi = 3.14159265358979323846f;

constexpr uint32_t kPostFlagCsm = 1u;
constexpr uint32_t kPostFlagIbl = 2u;
constexpr uint32_t kPostFlagSsao = 4u;
constexpr uint32_t kPostFlagBloom = 8u;
constexpr uint32_t kPostFlagMode2D = 16u;

constexpr uint32_t kClusterX = 16u;
constexpr uint32_t kClusterY = 9u;
constexpr uint32_t kClusterZ = 24u;

struct Vec3 {
    float x;
    float y;
    float z;

    Vec3 operator+(const Vec3& o) const { return Vec3{x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return Vec3{x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return Vec3{x * s, y * s, z * s}; }
    Vec3 operator*(const Vec3& o) const { return Vec3{x * o.x, y * o.y, z * o.z}; }
    Vec3 operator/(float s) const { return Vec3{x / s, y / s, z / s}; }
};

inline float Dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 Cross(const Vec3& a, const Vec3& b) {
    return Vec3{
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

inline float LengthSq(const Vec3& v) {
    return Dot(v, v);
}

inline Vec3 Normalize(const Vec3& v, const Vec3& fallback = Vec3{0.0f, 1.0f, 0.0f}) {
    const float len_sq = LengthSq(v);
    if (len_sq <= 1e-12f) return fallback;
    const float inv_len = 1.0f / std::sqrt(len_sq);
    return Vec3{v.x * inv_len, v.y * inv_len, v.z * inv_len};
}

inline Vec3 Lerp(const Vec3& a, const Vec3& b, float t) {
    return Vec3{
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t,
    };
}

inline float Clamp01(float v) {
    return std::clamp(v, 0.0f, 1.0f);
}

inline float Smoothstep(float edge0, float edge1, float x) {
    const float denom = edge1 - edge0;
    if (std::fabs(denom) <= 1e-8f) return (x >= edge1) ? 1.0f : 0.0f;
    const float t = Clamp01((x - edge0) / denom);
    return t * t * (3.0f - 2.0f * t);
}

inline Vec3 Reflect(const Vec3& i, const Vec3& n) {
    const float d = 2.0f * Dot(n, i);
    return Vec3{i.x - n.x * d, i.y - n.y * d, i.z - n.z * d};
}

struct ClipVertex {
    float cx, cy, cz, cw;
    float wx, wy, wz;
    float nx, ny, nz;
    float u, v;
};

struct ScreenVertex {
    float sx, sy, ndc_z, inv_w;
    float wx_w, wy_w, wz_w;
    float nx_w, ny_w, nz_w;
    float u_w, v_w;
};

struct Mat3 {
    float m[9]; // column-major: col * 3 + row
};

struct GpuMesh {
    std::vector<MeshVertex> verts;
    std::vector<uint32_t> indices;
};

struct GpuTexture {
    uint32_t width = 0u;
    uint32_t height = 0u;
    bool clamp_edge = false;
    std::vector<uint8_t> rgba;
};

struct GBufferPixel {
    Vec3 albedo;
    float metallic;
    Vec3 world_n;
    float roughness;
    Vec3 world_pos;
    float emissive;
    float wire_alpha;
    uint32_t entity_id;
    uint8_t is_selected;
    uint8_t pad0;
    uint8_t pad1;
    uint8_t pad2;
};

struct MaterialParams {
    Vec3 albedo;
    float metallic;
    float roughness;
    float emissive;
    float uv_scale;
    uint32_t entity_id;
    uint32_t tex_id;
    bool is_selected;
    const GpuTexture* texture;
};

struct LightEnv {
    Vec3 eye;
    Vec3 sun_dir;
    Vec3 sun_color;
    float near_z;
    bool enable_ibl;
    bool enable_csm;
    const GpuLight* lights;
    size_t light_count;
};

int32_t g_width = 0;
int32_t g_height = 0;
int32_t g_bloom_w = 0;
int32_t g_bloom_h = 0;

std::vector<uint8_t> g_framebuffer;
std::vector<float> g_depth_buf;
std::vector<float> g_view_dist_buf;
std::vector<uint32_t> g_pick_buf;
std::vector<Vec3> g_hdr_buf;
std::vector<Vec3> g_bloom_a;
std::vector<Vec3> g_bloom_b;
std::vector<GBufferPixel> g_gbuf;
std::vector<uint8_t> g_gbuf_valid;
std::vector<size_t> g_sprite_order;

std::unordered_map<uint32_t, GpuMesh> g_meshes;
std::unordered_map<uint32_t, GpuTexture> g_textures;

std::vector<ParticleInstance> g_particles;
std::vector<DebugLine3D> g_debug_lines;
std::vector<UiQuad2D> g_ui_quads;
WorldStudioState g_world_ui = {};
bool g_has_world_ui = false;

constexpr size_t kMaxFrameHistory = 120u;
std::vector<float> g_frame_history_ms;
ProfilerState g_prof_ui = {};
ExportPakState g_export_ui = {};
bool g_has_prof_ui = false;
bool g_has_export_ui = false;
float g_last_gpu_pbr_us = 0.0f;
float g_last_gpu_post_us = 0.0f;

constexpr size_t kMaxCollabBadges = 16u;
std::vector<CollaboratorBadge> g_collab_badges;
NetCoDevState g_net_ui = {};
bool g_has_net_ui = false;

constexpr size_t kMaxExtensions = 16u;
std::vector<ExtensionInfo> g_ext_infos;
HubSdkState g_hub_sdk_ui = {};
bool g_has_hub_sdk_ui = false;

float SrgbToLinear(float c) {
    const float x = Clamp01(c);
    if (x <= 0.04045f) return x / 12.92f;
    return std::pow((x + 0.055f) / 1.055f, 2.4f);
}

uint8_t LinearToSrgbU8(float c) {
    const float clamped = Clamp01(c);
    const float srgb = (clamped <= 0.0031308f)
        ? (clamped * 12.92f)
        : (1.055f * std::pow(clamped, 1.0f / 2.4f) - 0.055f);
    return static_cast<uint8_t>(Clamp01(srgb) * 255.0f + 0.5f);
}

uint8_t FloatToU8(float c) {
    return static_cast<uint8_t>(Clamp01(c) * 255.0f + 0.5f);
}

Vec3 AcesFilmic(const Vec3& x) {
    auto tone = [](float v) -> float {
        const float c = std::max(v, 0.0f);
        const float num = c * (2.51f * c + 0.03f);
        const float den = c * (2.43f * c + 0.59f) + 0.14f;
        return Clamp01(num / std::max(den, 1e-6f));
    };
    return Vec3{tone(x.x), tone(x.y), tone(x.z)};
}

void SampleTextureBilinear(const GpuTexture& tex, float u, float v,
                           float& out_r, float& out_g, float& out_b, float& out_a) {
    const int32_t w = static_cast<int32_t>(tex.width);
    const int32_t h = static_cast<int32_t>(tex.height);
    if (w <= 0 || h <= 0 || tex.rgba.empty()) {
        out_r = 1.0f; out_g = 1.0f; out_b = 1.0f; out_a = 1.0f;
        return;
    }

    int32_t x0 = 0, x1 = 0, y0 = 0, y1 = 0;
    float tx = 0.0f, ty = 0.0f;

    if (tex.clamp_edge) {
        const float cu = Clamp01(u);
        const float cv = Clamp01(v);
        const float fx = cu * static_cast<float>(std::max(w - 1, 0));
        const float fy = cv * static_cast<float>(std::max(h - 1, 0));
        x0 = std::clamp(static_cast<int32_t>(std::floor(fx)), 0, w - 1);
        y0 = std::clamp(static_cast<int32_t>(std::floor(fy)), 0, h - 1);
        x1 = std::min(x0 + 1, w - 1);
        y1 = std::min(y0 + 1, h - 1);
        tx = fx - static_cast<float>(x0);
        ty = fy - static_cast<float>(y0);
    } else {
        const float ru = u - std::floor(u);
        const float rv = v - std::floor(v);
        const float fx = ru * static_cast<float>(w) - 0.5f;
        const float fy = rv * static_cast<float>(h) - 0.5f;
        const int32_t ix0 = static_cast<int32_t>(std::floor(fx));
        const int32_t iy0 = static_cast<int32_t>(std::floor(fy));
        tx = fx - static_cast<float>(ix0);
        ty = fy - static_cast<float>(iy0);
        x0 = ((ix0 % w) + w) % w;
        y0 = ((iy0 % h) + h) % h;
        x1 = (x0 + 1) % w;
        y1 = (y0 + 1) % h;
    }

    auto fetch = [&](int32_t px, int32_t py, int ch) -> float {
        const size_t base = (static_cast<size_t>(py) * static_cast<size_t>(w) + static_cast<size_t>(px)) * 4u;
        return static_cast<float>(tex.rgba[base + static_cast<size_t>(ch)]) * (1.0f / 255.0f);
    };

    const float w00 = (1.0f - tx) * (1.0f - ty);
    const float w10 = tx * (1.0f - ty);
    const float w01 = (1.0f - tx) * ty;
    const float w11 = tx * ty;

    out_r = fetch(x0, y0, 0) * w00 + fetch(x1, y0, 0) * w10 + fetch(x0, y1, 0) * w01 + fetch(x1, y1, 0) * w11;
    out_g = fetch(x0, y0, 1) * w00 + fetch(x1, y0, 1) * w10 + fetch(x0, y1, 1) * w01 + fetch(x1, y1, 1) * w11;
    out_b = fetch(x0, y0, 2) * w00 + fetch(x1, y0, 2) * w10 + fetch(x0, y1, 2) * w01 + fetch(x1, y1, 2) * w11;
    out_a = fetch(x0, y0, 3) * w00 + fetch(x1, y0, 3) * w10 + fetch(x0, y1, 3) * w01 + fetch(x1, y1, 3) * w11;
}

Vec3 TransformPoint(const RenderInstance& inst, float px, float py, float pz) {
    return Vec3{
        inst.model_c0[0] * px + inst.model_c1[0] * py + inst.model_c2[0] * pz + inst.model_c3[0],
        inst.model_c0[1] * px + inst.model_c1[1] * py + inst.model_c2[1] * pz + inst.model_c3[1],
        inst.model_c0[2] * px + inst.model_c1[2] * py + inst.model_c2[2] * pz + inst.model_c3[2],
    };
}

Mat3 ComputeNormalMatrix(const RenderInstance& inst) {
    const Vec3 c0{inst.model_c0[0], inst.model_c0[1], inst.model_c0[2]};
    const Vec3 c1{inst.model_c1[0], inst.model_c1[1], inst.model_c1[2]};
    const Vec3 c2{inst.model_c2[0], inst.model_c2[1], inst.model_c2[2]};
    // Cofactor matrix of upper 3x3 = det(M) * inverse-transpose(M).
    const Vec3 cof0 = Cross(c1, c2);
    const Vec3 cof1 = Cross(c2, c0);
    const Vec3 cof2 = Cross(c0, c1);
    const float det = Dot(c0, cof0);
    if (std::fabs(det) < 1e-9f) {
        return Mat3{{c0.x, c0.y, c0.z, c1.x, c1.y, c1.z, c2.x, c2.y, c2.z}};
    }
    const float sign = (det < 0.0f) ? -1.0f : 1.0f;
    return Mat3{{
        cof0.x * sign, cof0.y * sign, cof0.z * sign,
        cof1.x * sign, cof1.y * sign, cof1.z * sign,
        cof2.x * sign, cof2.y * sign, cof2.z * sign,
    }};
}

Vec3 TransformNormal(const Mat3& nm, float nx, float ny, float nz) {
    return Normalize(Vec3{
        nm.m[0] * nx + nm.m[3] * ny + nm.m[6] * nz,
        nm.m[1] * nx + nm.m[4] * ny + nm.m[7] * nz,
        nm.m[2] * nx + nm.m[5] * ny + nm.m[8] * nz,
    });
}

void MulColMajorMat4Vec4(const float m[16], float x, float y, float z, float w,
                         float& ox, float& oy, float& oz, float& ow) {
    ox = m[0] * x + m[4] * y + m[8]  * z + m[12] * w;
    oy = m[1] * x + m[5] * y + m[9]  * z + m[13] * w;
    oz = m[2] * x + m[6] * y + m[10] * z + m[14] * w;
    ow = m[3] * x + m[7] * y + m[11] * z + m[15] * w;
}

ClipVertex LerpClipVertex(const ClipVertex& a, const ClipVertex& b, float t) {
    return ClipVertex{
        a.cx + (b.cx - a.cx) * t,
        a.cy + (b.cy - a.cy) * t,
        a.cz + (b.cz - a.cz) * t,
        a.cw + (b.cw - a.cw) * t,
        a.wx + (b.wx - a.wx) * t,
        a.wy + (b.wy - a.wy) * t,
        a.wz + (b.wz - a.wz) * t,
        a.nx + (b.nx - a.nx) * t,
        a.ny + (b.ny - a.ny) * t,
        a.nz + (b.nz - a.nz) * t,
        a.u  + (b.u  - a.u)  * t,
        a.v  + (b.v  - a.v)  * t,
    };
}

// Clips polygon against [0, 1] DX12/WebGPU clip-space depth planes:
// mode 0: z >= 0 (far plane in reverse-Z)
// mode 1: w - z >= 0 (near plane in reverse-Z)
// mode 2: w >= 1e-4 (behind-camera guard)
int ClipPolygonPlane(const ClipVertex* in_verts, int in_count, ClipVertex* out_verts, int mode) {
    if (in_count == 0) return 0;
    auto eval_dist = [mode](const ClipVertex& v) -> float {
        if (mode == 0) return v.cz;
        if (mode == 1) return v.cw - v.cz;
        return v.cw - 1e-4f;
    };

    int out_count = 0;
    ClipVertex prev = in_verts[in_count - 1];
    float prev_dist = eval_dist(prev);

    for (int i = 0; i < in_count; ++i) {
        const ClipVertex curr = in_verts[i];
        const float curr_dist = eval_dist(curr);
        const bool prev_in = prev_dist >= 0.0f;
        const bool curr_in = curr_dist >= 0.0f;

        if (curr_in) {
            if (!prev_in && out_count < 12) {
                const float denom = prev_dist - curr_dist;
                const float t = (std::fabs(denom) > 1e-8f) ? (prev_dist / denom) : 0.0f;
                out_verts[out_count++] = LerpClipVertex(prev, curr, t);
            }
            if (out_count < 12) {
                out_verts[out_count++] = curr;
            }
        } else if (prev_in && out_count < 12) {
            const float denom = prev_dist - curr_dist;
            const float t = (std::fabs(denom) > 1e-8f) ? (prev_dist / denom) : 0.0f;
            out_verts[out_count++] = LerpClipVertex(prev, curr, t);
        }

        prev = curr;
        prev_dist = curr_dist;
    }
    return out_count;
}

float EdgeFunction(float ax, float ay, float bx, float by, float px, float py) {
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

void ClearBuffers3D(uint32_t shading_mode) {
    const bool world_sky = (g_has_world_ui && g_world_ui.world_mode != 0u);
    const Vec3 studio_zenith{0.020f, 0.026f, 0.046f};
    const Vec3 studio_horizon{0.078f, 0.098f, 0.148f};
    const Vec3 studio_nadir{0.026f, 0.030f, 0.046f};
    const Vec3 day_zenith{0.14f, 0.34f, 0.68f};
    const Vec3 day_azure{0.36f, 0.62f, 0.88f};
    const Vec3 day_horizon{0.76f, 0.85f, 0.94f};
    const Vec3 day_nadir{0.18f, 0.24f, 0.28f};

    const float inv_h = (g_height > 1) ? (1.0f / static_cast<float>(g_height - 1)) : 1.0f;
    for (int32_t y = 0; y < g_height; ++y) {
        const float v = static_cast<float>(y) * inv_h;
        Vec3 sky{};
        if (world_sky) {
            if (v < 0.32f) {
                const float t = std::pow(Clamp01(v / 0.32f), 0.85f);
                sky = Lerp(day_zenith, day_azure, t);
            } else if (v < 0.58f) {
                const float t = std::pow(Clamp01((v - 0.32f) / 0.26f), 1.15f);
                sky = Lerp(day_azure, day_horizon, t);
            } else {
                const float t = std::pow(Clamp01((v - 0.58f) / 0.42f), 0.80f);
                sky = Lerp(day_horizon, day_nadir, t);
            }
        } else {
            if (v < 0.62f) {
                const float t = std::pow(Clamp01(v / 0.62f), 1.35f);
                sky = Lerp(studio_zenith, studio_horizon, t);
            } else {
                const float t = std::pow(Clamp01((v - 0.62f) / 0.38f), 0.90f);
                sky = Lerp(studio_horizon, studio_nadir, t);
            }
        }
        const bool is_cluster_h = (shading_mode == 3u) &&
            (((y * static_cast<int32_t>(kClusterY)) % std::max(g_height, 1)) < static_cast<int32_t>(kClusterY));
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(g_width);
        for (int32_t x = 0; x < g_width; ++x) {
            Vec3 c = sky;
            if (shading_mode == 3u) {
                const bool is_cluster_v =
                    (((x * static_cast<int32_t>(kClusterX)) % std::max(g_width, 1)) < static_cast<int32_t>(kClusterX));
                if (is_cluster_h || is_cluster_v) {
                    c = Lerp(c, Vec3{0.18f, 0.24f, 0.36f}, 0.45f);
                }
            }
            g_hdr_buf[row + static_cast<size_t>(x)] = c;
        }
    }

    // Reverse-Z clears depth to 0.0 (far plane) and pick IDs to 0xFFFFFFFF (miss).
    std::fill(g_depth_buf.begin(), g_depth_buf.end(), 0.0f);
    std::fill(g_view_dist_buf.begin(), g_view_dist_buf.end(), 1e6f);
    std::fill(g_pick_buf.begin(), g_pick_buf.end(), kNoEntityId);
    std::fill(g_gbuf_valid.begin(), g_gbuf_valid.end(), static_cast<uint8_t>(0u));
}

void ClearBuffers2D(float fog_r, float fog_g, float fog_b) {
    Vec3 base_sky{fog_r, fog_g, fog_b};
    const float sum = fog_r + fog_g + fog_b;
    if (sum <= 0.05f || !std::isfinite(sum)) {
        base_sky = Vec3{0.42f, 0.70f, 0.96f};
    } else {
        base_sky = Vec3{Clamp01(fog_r), Clamp01(fog_g), Clamp01(fog_b)};
    }
    const Vec3 top_sky{
        Clamp01(base_sky.x * 0.78f),
        Clamp01(base_sky.y * 0.88f),
        Clamp01(base_sky.z * 1.02f),
    };
    const Vec3 bot_sky = Lerp(base_sky, Vec3{0.82f, 0.93f, 1.00f}, 0.38f);
    const float inv_h = (g_height > 1) ? (1.0f / static_cast<float>(g_height - 1)) : 1.0f;

    for (int32_t y = 0; y < g_height; ++y) {
        const float t = static_cast<float>(y) * inv_h;
        const Vec3 sky = Lerp(top_sky, bot_sky, std::pow(t, 0.95f));
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(g_width);
        for (int32_t x = 0; x < g_width; ++x) {
            g_hdr_buf[row + static_cast<size_t>(x)] = sky;
        }
    }

    std::fill(g_depth_buf.begin(), g_depth_buf.end(), 0.0f);
    std::fill(g_view_dist_buf.begin(), g_view_dist_buf.end(), 1e6f);
    std::fill(g_pick_buf.begin(), g_pick_buf.end(), kNoEntityId);
}

Vec3 FresnelSchlick(float cos_theta, const Vec3& f0) {
    const float om = Clamp01(1.0f - cos_theta);
    const float om2 = om * om;
    const float f = om2 * om2 * om;
    return Vec3{
        f0.x + (1.0f - f0.x) * f,
        f0.y + (1.0f - f0.y) * f,
        f0.z + (1.0f - f0.z) * f,
    };
}

Vec3 FresnelSchlickRoughness(float cos_theta, const Vec3& f0, float roughness) {
    const float om = Clamp01(1.0f - cos_theta);
    const float om2 = om * om;
    const float f = om2 * om2 * om;
    const float inv_r = 1.0f - roughness;
    return Vec3{
        f0.x + (std::max(inv_r, f0.x) - f0.x) * f,
        f0.y + (std::max(inv_r, f0.y) - f0.y) * f,
        f0.z + (std::max(inv_r, f0.z) - f0.z) * f,
    };
}

float DistributionGgx(float ndoth, float roughness) {
    const float a = roughness * roughness;
    const float a2 = a * a;
    const float denom = ndoth * ndoth * (a2 - 1.0f) + 1.0f;
    return a2 / std::max(kPi * denom * denom, 1e-6f);
}

float GeometrySchlickGgx(float ndotx, float roughness) {
    const float r = roughness + 1.0f;
    const float k = (r * r) * 0.125f;
    return ndotx / std::max(ndotx * (1.0f - k) + k, 1e-6f);
}

Vec3 EvalDirectLight(const Vec3& n, const Vec3& v, const Vec3& l, const Vec3& light_col,
                     const Vec3& albedo, float metallic, float roughness, const Vec3& f0) {
    const float ndotl = std::max(Dot(n, l), 0.0f);
    if (ndotl <= 0.0f) return Vec3{0.0f, 0.0f, 0.0f};
    const float ndotv = std::max(Dot(n, v), 1e-4f);
    const Vec3 h = Normalize(v + l, n);
    const float ndoth = std::max(Dot(n, h), 0.0f);
    const float vdoth = std::max(Dot(v, h), 0.0f);

    const float ndf = DistributionGgx(ndoth, roughness);
    const float g = GeometrySchlickGgx(ndotv, roughness) * GeometrySchlickGgx(ndotl, roughness);
    const Vec3 f = FresnelSchlick(vdoth, f0);

    const float spec_denom = std::max(4.0f * ndotv * ndotl, 1e-4f);
    const Vec3 specular = f * ((ndf * g) / spec_denom);
    const Vec3 kd = Vec3{
        (1.0f - f.x) * (1.0f - metallic),
        (1.0f - f.y) * (1.0f - metallic),
        (1.0f - f.z) * (1.0f - metallic),
    };
    const Vec3 diffuse = (kd * albedo) * (1.0f / kPi);
    return (diffuse + specular) * light_col * ndotl;
}

Vec3 EvalStudioEnv(const Vec3& r, float roughness) {
    const float sky_t = Clamp01(r.y * 0.5f + 0.5f);
    const Vec3 ground_col{0.055f, 0.062f, 0.088f};
    const Vec3 horizon_col{0.26f, 0.31f, 0.42f};
    const Vec3 zenith_col{0.18f, 0.25f, 0.44f};
    Vec3 env = (r.y >= 0.0f)
        ? Lerp(horizon_col, zenith_col, Clamp01(r.y))
        : Lerp(horizon_col, ground_col, Clamp01(-r.y * 1.4f));

    const Vec3 box1_dir = Normalize(Vec3{0.42f, 0.84f, 0.34f});
    const Vec3 box2_dir = Normalize(Vec3{-0.70f, 0.45f, -0.55f});
    const float gloss = Clamp01(1.0f - roughness);
    const float exp1 = 4.0f + gloss * gloss * 48.0f;
    const float exp2 = 3.0f + gloss * gloss * 28.0f;
    const float b1 = std::pow(std::max(Dot(r, box1_dir), 0.0f), exp1);
    const float b2 = std::pow(std::max(Dot(r, box2_dir), 0.0f), exp2);
    env = env + Vec3{1.85f, 1.75f, 1.55f} * (b1 * (0.25f + 0.85f * gloss));
    env = env + Vec3{0.62f, 0.82f, 1.25f} * (b2 * (0.20f + 0.65f * gloss));

    const Vec3 blurry_avg = Lerp(ground_col, Vec3{0.28f, 0.34f, 0.48f}, sky_t);
    return Lerp(env, blurry_avg, roughness * roughness * 0.85f);
}

Vec3 ClusterHeatColor(uint32_t count) {
    // Vivid pastel heat palette for crisp 16x9x24 cluster visualization.
    static const std::array<Vec3, 7> kPalette = {{
        Vec3{0.18f, 0.28f, 0.56f}, // 0 lights: slate indigo
        Vec3{0.22f, 0.62f, 0.86f}, // 1 light: sky cyan
        Vec3{0.28f, 0.82f, 0.62f}, // 2 lights: mint emerald
        Vec3{0.76f, 0.90f, 0.36f}, // 3 lights: pastel lime
        Vec3{0.98f, 0.78f, 0.30f}, // 4 lights: warm amber
        Vec3{0.98f, 0.46f, 0.34f}, // 5 lights: coral
        Vec3{0.92f, 0.30f, 0.74f}, // 6+ lights: bright magenta
    }};
    const size_t idx = std::min<size_t>(count, kPalette.size() - 1u);
    return kPalette[idx];
}

Vec3 ShadePbrLinear(const Vec3& world_pos, const Vec3& world_n, const Vec3& albedo,
                    float metallic_in, float roughness_in, float emissive,
                    bool is_selected, const LightEnv& env,
                    uint32_t shading_mode, int32_t px, int32_t py, float wire_alpha) {
    const Vec3 v = Normalize(env.eye - world_pos, Vec3{0.0f, 0.0f, 1.0f});
    Vec3 n = Normalize(world_n);
    if (Dot(n, v) < 0.0f) {
        n = n * -1.0f;
    }

    if (shading_mode == 1u) {
        // Normals view: map world-space [-1, 1] -> [0, 1].
        return Vec3{n.x * 0.5f + 0.5f, n.y * 0.5f + 0.5f, n.z * 0.5f + 0.5f};
    }

    if (shading_mode == 2u) {
        // Wireframe view: dark-slate shaded fill + crisp edge highlight.
        const float ndl = std::max(Dot(n, env.sun_dir), 0.15f);
        const Vec3 base = albedo * (0.14f + 0.16f * ndl);
        const Vec3 edge_col = is_selected ? Vec3{1.0f, 0.78f, 0.22f} : Vec3{0.24f, 0.90f, 1.0f};
        return Lerp(base, edge_col, Clamp01(wire_alpha));
    }

    if (shading_mode == 3u) {
        // 16x9x24 tile/depth cluster heat visualization modulated by nearby light count.
        const uint32_t tile_x = std::min<uint32_t>(
            static_cast<uint32_t>(std::max(px, 0) * static_cast<int32_t>(kClusterX) / std::max(g_width, 1)),
            kClusterX - 1u);
        const uint32_t tile_y = std::min<uint32_t>(
            static_cast<uint32_t>(std::max(py, 0) * static_cast<int32_t>(kClusterY) / std::max(g_height, 1)),
            kClusterY - 1u);
        const float dist = std::max(std::sqrt(LengthSq(world_pos - env.eye)), 0.05f);
        const float near_z = std::max(env.near_z, 0.05f);
        const float far_z = 60.0f;
        const float log_t = Clamp01(std::log(std::max(dist / near_z, 1.0f)) / std::log(far_z / near_z));
        const uint32_t slice_z = std::min<uint32_t>(static_cast<uint32_t>(log_t * static_cast<float>(kClusterZ)), kClusterZ - 1u);

        uint32_t local_lights = 0u;
        if (env.lights) {
            const size_t n_lights = std::min<size_t>(env.light_count, kMaxLights);
            for (size_t i = 0; i < n_lights; ++i) {
                const GpuLight& gl = env.lights[i];
                if (gl.intensity <= 0.0f) continue;
                if (gl.kind == 0u) {
                    local_lights++;
                } else {
                    const Vec3 lp{gl.px, gl.py, gl.pz};
                    const float ldist = std::sqrt(LengthSq(lp - world_pos));
                    if (ldist <= std::max(gl.range, 0.1f) * 1.15f) {
                        local_lights++;
                    }
                }
            }
        }

        const Vec3 heat = ClusterHeatColor(local_lights);
        const float checker = (((tile_x + tile_y + slice_z) & 1u) != 0u) ? 1.06f : 0.88f;
        const float depth_tint = 0.72f + 0.36f * (1.0f - static_cast<float>(slice_z) / static_cast<float>(kClusterZ));
        const float ndl = 0.55f + 0.45f * std::max(Dot(n, env.sun_dir), 0.0f);
        Vec3 c = heat * (checker * depth_tint * ndl);

        // Crisp 16x9 tile border lines so clusters read unmistakably.
        const int32_t next_tx = (std::max(px, 0) + 1) * static_cast<int32_t>(kClusterX) / std::max(g_width, 1);
        const int32_t next_ty = (std::max(py, 0) + 1) * static_cast<int32_t>(kClusterY) / std::max(g_height, 1);
        if (static_cast<uint32_t>(next_tx) != tile_x || static_cast<uint32_t>(next_ty) != tile_y) {
            c = Lerp(c, Vec3{0.96f, 0.98f, 1.0f}, 0.55f);
        }
        if (is_selected) {
            const float ndotv = std::max(Dot(n, v), 1e-4f);
            const float rim = std::pow(Clamp01(1.0f - ndotv), 2.2f);
            c = c + Vec3{1.0f, 0.72f, 0.16f} * (rim * 0.65f);
        }
        return c;
    }

    // Lit Cook-Torrance GGX multi-light PBR (returns linear HDR).
    const float roughness = std::clamp(roughness_in, 0.045f, 1.0f);
    const float metallic = Clamp01(metallic_in);
    const Vec3 f0 = Lerp(Vec3{0.04f, 0.04f, 0.04f}, albedo, metallic);

    Vec3 color = EvalDirectLight(n, v, env.sun_dir, env.sun_color, albedo, metallic, roughness, f0);

    // Subtle cool studio fill light so shadowed curvature stays readable.
    const Vec3 fill_dir = Normalize(Vec3{-0.65f, 0.38f, -0.58f});
    const Vec3 fill_col = Vec3{0.34f, 0.46f, 0.74f};
    color = color + EvalDirectLight(n, v, fill_dir, fill_col, albedo, metallic, roughness, f0);

    // Dynamic GpuLight[] loop (up to 64 lights: 0=Dir, 1=Point, 2=Spot).
    if (env.lights) {
        const size_t n_lights = std::min<size_t>(env.light_count, kMaxLights);
        for (size_t i = 0; i < n_lights; ++i) {
            const GpuLight& gl = env.lights[i];
            if (gl.intensity <= 0.0f) continue;
            const Vec3 lcol = Vec3{std::max(gl.r, 0.0f), std::max(gl.g, 0.0f), std::max(gl.b, 0.0f)} * gl.intensity;

            if (gl.kind == 0u) {
                const Vec3 ldir = Normalize(Vec3{gl.dx, gl.dy, gl.dz}, Vec3{0.0f, 1.0f, 0.0f});
                color = color + EvalDirectLight(n, v, ldir, lcol, albedo, metallic, roughness, f0);
            } else if (gl.kind == 1u) {
                const Vec3 to_l = Vec3{gl.px, gl.py, gl.pz} - world_pos;
                const float dist_sq = LengthSq(to_l);
                const float range = std::max(gl.range, 0.05f);
                if (dist_sq >= range * range) continue;
                const float dist = std::sqrt(dist_sq);
                const float ratio = dist / range;
                const float r2 = ratio * ratio;
                const float win = Clamp01(1.0f - r2 * r2);
                const float att = (win * win) / (1.0f + dist_sq * 0.35f);
                const Vec3 ldir = (dist > 1e-5f) ? (to_l / dist) : Vec3{0.0f, 1.0f, 0.0f};
                color = color + EvalDirectLight(n, v, ldir, lcol * att, albedo, metallic, roughness, f0);
            } else if (gl.kind == 2u) {
                const Vec3 to_l = Vec3{gl.px, gl.py, gl.pz} - world_pos;
                const float dist_sq = LengthSq(to_l);
                const float range = std::max(gl.range, 0.05f);
                if (dist_sq >= range * range) continue;
                const float dist = std::sqrt(dist_sq);
                const Vec3 ldir = (dist > 1e-5f) ? (to_l / dist) : Vec3{0.0f, 1.0f, 0.0f};
                const Vec3 spot_fwd = Normalize(Vec3{gl.dx, gl.dy, gl.dz}, Vec3{0.0f, -1.0f, 0.0f});
                const float cos_angle = Dot(ldir * -1.0f, spot_fwd);
                const float cone = Smoothstep(0.65f, 0.90f, cos_angle);
                if (cone <= 0.0f) continue;
                const float ratio = dist / range;
                const float r2 = ratio * ratio;
                const float win = Clamp01(1.0f - r2 * r2);
                const float att = (win * win * cone) / (1.0f + dist_sq * 0.30f);
                color = color + EvalDirectLight(n, v, ldir, lcol * att, albedo, metallic, roughness, f0);
            }
        }
    }

    // Hemisphere diffuse + studio environment specular reflection.
    const float ndotv = std::max(Dot(n, v), 1e-4f);
    if (env.enable_ibl) {
        const float hemi = n.y * 0.5f + 0.5f;
        const Vec3 hemi_col = Lerp(Vec3{0.05f, 0.055f, 0.075f}, Vec3{0.22f, 0.28f, 0.42f}, hemi);
        const Vec3 f_env = FresnelSchlickRoughness(ndotv, f0, roughness);
        const Vec3 kd_env{
            (1.0f - f_env.x) * (1.0f - metallic),
            (1.0f - f_env.y) * (1.0f - metallic),
            (1.0f - f_env.z) * (1.0f - metallic),
        };
        const Vec3 refl = Reflect(v * -1.0f, n);
        const Vec3 env_spec = EvalStudioEnv(refl, roughness) * f_env * (1.0f - roughness * 0.35f);
        color = color + (kd_env * albedo * hemi_col) * 0.85f + env_spec;
    } else {
        color = color + albedo * 0.08f;
    }

    // Emissive contribution (triggers HDR bloom when bright).
    if (emissive > 0.0f) {
        color = color + albedo * emissive;
    }

    // Selection highlight rim + warm subtle tint.
    if (is_selected) {
        const float rim = std::pow(Clamp01(1.0f - ndotv), 2.2f);
        const Vec3 sel_tint{1.0f, 0.72f, 0.16f};
        color = Lerp(color, color + sel_tint * 0.22f, 0.35f) + sel_tint * (rim * 1.10f);
    }

    return color;
}

void RasterizeTriangle3D(const ScreenVertex& v0_in, const ScreenVertex& v1_in, const ScreenVertex& v2_in,
                         const MaterialParams& mat, const LightEnv& env,
                         bool deferred, uint32_t shading_mode) {
    ScreenVertex v0 = v0_in;
    ScreenVertex v1 = v1_in;
    ScreenVertex v2 = v2_in;

    float area = EdgeFunction(v0.sx, v0.sy, v1.sx, v1.sy, v2.sx, v2.sy);
    if (std::fabs(area) < 1e-6f) return;

    // Double-sided rasterization matching D3D12_CULL_MODE_NONE.
    if (area < 0.0f) {
        std::swap(v1, v2);
        area = -area;
    }
    const float inv_area = 1.0f / area;

    const float len0 = std::max(std::hypot(v2.sx - v1.sx, v2.sy - v1.sy), 1e-4f);
    const float len1 = std::max(std::hypot(v0.sx - v2.sx, v0.sy - v2.sy), 1e-4f);
    const float len2 = std::max(std::hypot(v1.sx - v0.sx, v1.sy - v0.sy), 1e-4f);
    const bool want_wire = (shading_mode == 2u);

    const int min_x = std::max(0, static_cast<int>(std::floor(std::min({v0.sx, v1.sx, v2.sx}))));
    const int max_x = std::min(g_width - 1, static_cast<int>(std::ceil(std::max({v0.sx, v1.sx, v2.sx}))));
    const int min_y = std::max(0, static_cast<int>(std::floor(std::min({v0.sy, v1.sy, v2.sy}))));
    const int max_y = std::min(g_height - 1, static_cast<int>(std::ceil(std::max({v0.sy, v1.sy, v2.sy}))));

    for (int py = min_y; py <= max_y; ++py) {
        const float sample_y = static_cast<float>(py) + 0.5f;
        const size_t row_off = static_cast<size_t>(py) * static_cast<size_t>(g_width);

        for (int px = min_x; px <= max_x; ++px) {
            const float sample_x = static_cast<float>(px) + 0.5f;
            const float w0 = EdgeFunction(v1.sx, v1.sy, v2.sx, v2.sy, sample_x, sample_y);
            const float w1 = EdgeFunction(v2.sx, v2.sy, v0.sx, v0.sy, sample_x, sample_y);
            const float w2 = EdgeFunction(v0.sx, v0.sy, v1.sx, v1.sy, sample_x, sample_y);
            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;

            const float b0 = w0 * inv_area;
            const float b1 = w1 * inv_area;
            const float b2 = w2 * inv_area;
            const float z = b0 * v0.ndc_z + b1 * v1.ndc_z + b2 * v2.ndc_z;
            if (z < 0.0f || z > 1.0f) continue;

            const size_t idx = row_off + static_cast<size_t>(px);
            // Reverse-Z depth test: GREATER_EQUAL.
            if (z >= g_depth_buf[idx]) {
                const float interp_inv_w = b0 * v0.inv_w + b1 * v1.inv_w + b2 * v2.inv_w;
                if (interp_inv_w <= 1e-8f) continue;
                const float w = 1.0f / interp_inv_w;

                const Vec3 world_pos{
                    (b0 * v0.wx_w + b1 * v1.wx_w + b2 * v2.wx_w) * w,
                    (b0 * v0.wy_w + b1 * v1.wy_w + b2 * v2.wy_w) * w,
                    (b0 * v0.wz_w + b1 * v1.wz_w + b2 * v2.wz_w) * w,
                };
                const Vec3 world_n{
                    (b0 * v0.nx_w + b1 * v1.nx_w + b2 * v2.nx_w) * w,
                    (b0 * v0.ny_w + b1 * v1.ny_w + b2 * v2.ny_w) * w,
                    (b0 * v0.nz_w + b1 * v1.nz_w + b2 * v2.nz_w) * w,
                };

                Vec3 albedo = mat.albedo;
                if (mat.texture != nullptr) {
                    const float u = (b0 * v0.u_w + b1 * v1.u_w + b2 * v2.u_w) * w;
                    const float v = (b0 * v0.v_w + b1 * v1.v_w + b2 * v2.v_w) * w;
                    const float uv_s = (mat.uv_scale > 0.0f) ? mat.uv_scale : 1.0f;
                    float tr = 1.0f, tg = 1.0f, tb = 1.0f, ta = 1.0f;
                    SampleTextureBilinear(*mat.texture, u * uv_s, v * uv_s, tr, tg, tb, ta);
                    albedo = Vec3{
                        albedo.x * SrgbToLinear(tr),
                        albedo.y * SrgbToLinear(tg),
                        albedo.z * SrgbToLinear(tb),
                    };
                }

                float wire_alpha = 0.0f;
                if (want_wire) {
                    const float d_px = std::min({w0 / len0, w1 / len1, w2 / len2});
                    wire_alpha = 1.0f - Smoothstep(0.45f, 1.50f, d_px);
                }

                g_depth_buf[idx] = z;
                g_view_dist_buf[idx] = std::sqrt(LengthSq(world_pos - env.eye));
                g_pick_buf[idx] = mat.entity_id;

                if (deferred) {
                    g_gbuf_valid[idx] = 1u;
                    g_gbuf[idx] = GBufferPixel{
                        albedo,
                        mat.metallic,
                        world_n,
                        mat.roughness,
                        world_pos,
                        mat.emissive,
                        wire_alpha,
                        mat.entity_id,
                        mat.is_selected ? static_cast<uint8_t>(1u) : static_cast<uint8_t>(0u),
                        0u, 0u, 0u,
                    };
                } else {
                    g_hdr_buf[idx] = ShadePbrLinear(
                        world_pos, world_n, albedo, mat.metallic, mat.roughness,
                        mat.emissive, mat.is_selected, env, shading_mode, px, py, wire_alpha);
                }
            }
        }
    }
}

void ResolveDeferredGBuffer(const LightEnv& env, uint32_t shading_mode) {
    for (int32_t py = 0; py < g_height; ++py) {
        const size_t row = static_cast<size_t>(py) * static_cast<size_t>(g_width);
        for (int32_t px = 0; px < g_width; ++px) {
            const size_t idx = row + static_cast<size_t>(px);
            if (g_gbuf_valid[idx] == 0u) continue;
            const GBufferPixel& gb = g_gbuf[idx];
            g_hdr_buf[idx] = ShadePbrLinear(
                gb.world_pos, gb.world_n, gb.albedo, gb.metallic, gb.roughness,
                gb.emissive, gb.is_selected != 0u, env, shading_mode, px, py, gb.wire_alpha);
        }
    }
}

void ApplySsaoPass(float ssao_radius, float ssao_strength) {
    const float radius = std::clamp(ssao_radius, 0.05f, 4.0f);
    const float strength = std::clamp(ssao_strength, 0.0f, 3.0f);
    if (strength <= 0.001f) return;

    static const std::array<std::array<int32_t, 2>, 8> kOffsets = {{
        {{1, 0}}, {{-1, 0}}, {{0, 1}}, {{0, -1}},
        {{1, 1}}, {{-1, 1}}, {{1, -1}}, {{-1, -1}},
    }};

    const float max_delta = radius * 2.4f;
    const float min_delta = 0.035f;

    for (int32_t y = 0; y < g_height; ++y) {
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(g_width);
        for (int32_t x = 0; x < g_width; ++x) {
            const size_t idx = row + static_cast<size_t>(x);
            if (g_depth_buf[idx] <= 0.0f) continue;

            const float dc = g_view_dist_buf[idx];
            const int32_t step = std::clamp(
                static_cast<int32_t>(std::round(radius * 18.0f / std::max(dc * 0.30f, 1.0f))), 2, 10);

            float occ = 0.0f;
            for (const auto& off : kOffsets) {
                const int32_t sx = std::clamp(x + off[0] * step, 0, g_width - 1);
                const int32_t sy = std::clamp(y + off[1] * step, 0, g_height - 1);
                const size_t sidx = static_cast<size_t>(sy) * static_cast<size_t>(g_width) + static_cast<size_t>(sx);
                if (g_depth_buf[sidx] <= 0.0f) continue;
                const float ds = g_view_dist_buf[sidx];
                const float delta = dc - ds;
                if (delta > min_delta && delta < max_delta) {
                    const float w = 1.0f - (delta / max_delta);
                    occ += w * w;
                }
            }
            const float ao = std::clamp(1.0f - (occ * (1.0f / 8.0f)) * strength * 1.15f, 0.32f, 1.0f);
            g_hdr_buf[idx] = g_hdr_buf[idx] * ao;
        }
    }
}

void ApplyBloomPass(float threshold, float intensity) {
    const float inten = std::clamp(intensity, 0.0f, 4.0f);
    if (inten <= 0.001f || g_bloom_w <= 0 || g_bloom_h <= 0) return;
    const float thresh = std::max(threshold, 0.05f);

    // 1. Half-resolution bright-pass downsample.
    for (int32_t by = 0; by < g_bloom_h; ++by) {
        const int32_t sy0 = std::min(by * 2, g_height - 1);
        const int32_t sy1 = std::min(sy0 + 1, g_height - 1);
        for (int32_t bx = 0; bx < g_bloom_w; ++bx) {
            const int32_t sx0 = std::min(bx * 2, g_width - 1);
            const int32_t sx1 = std::min(sx0 + 1, g_width - 1);
            const Vec3 c = (
                g_hdr_buf[static_cast<size_t>(sy0) * static_cast<size_t>(g_width) + static_cast<size_t>(sx0)] +
                g_hdr_buf[static_cast<size_t>(sy0) * static_cast<size_t>(g_width) + static_cast<size_t>(sx1)] +
                g_hdr_buf[static_cast<size_t>(sy1) * static_cast<size_t>(g_width) + static_cast<size_t>(sx0)] +
                g_hdr_buf[static_cast<size_t>(sy1) * static_cast<size_t>(g_width) + static_cast<size_t>(sx1)]
            ) * 0.25f;
            const float lum = c.x * 0.2126f + c.y * 0.7152f + c.z * 0.0722f;
            const float soft = std::max(lum - thresh, 0.0f);
            const float scale = (lum > 1e-4f) ? std::min(soft / lum, 3.5f) : 0.0f;
            g_bloom_a[static_cast<size_t>(by) * static_cast<size_t>(g_bloom_w) + static_cast<size_t>(bx)] = c * scale;
        }
    }

    // 2. Two separable Gaussian-like blur passes.
    static const std::array<float, 5> kWeights = {{0.2270f, 0.1946f, 0.1216f, 0.0540f, 0.0162f}};
    for (int pass = 0; pass < 2; ++pass) {
        // Horizontal: A -> B.
        for (int32_t by = 0; by < g_bloom_h; ++by) {
            const size_t row = static_cast<size_t>(by) * static_cast<size_t>(g_bloom_w);
            for (int32_t bx = 0; bx < g_bloom_w; ++bx) {
                Vec3 sum = g_bloom_a[row + static_cast<size_t>(bx)] * kWeights[0];
                for (int32_t k = 1; k < 5; ++k) {
                    const int32_t x_l = std::max(bx - k, 0);
                    const int32_t x_r = std::min(bx + k, g_bloom_w - 1);
                    sum = sum + (g_bloom_a[row + static_cast<size_t>(x_l)] +
                                 g_bloom_a[row + static_cast<size_t>(x_r)]) * kWeights[static_cast<size_t>(k)];
                }
                g_bloom_b[row + static_cast<size_t>(bx)] = sum;
            }
        }
        // Vertical: B -> A.
        for (int32_t by = 0; by < g_bloom_h; ++by) {
            const size_t row = static_cast<size_t>(by) * static_cast<size_t>(g_bloom_w);
            for (int32_t bx = 0; bx < g_bloom_w; ++bx) {
                Vec3 sum = g_bloom_b[row + static_cast<size_t>(bx)] * kWeights[0];
                for (int32_t k = 1; k < 5; ++k) {
                    const int32_t y_u = std::max(by - k, 0);
                    const int32_t y_d = std::min(by + k, g_bloom_h - 1);
                    sum = sum + (g_bloom_b[static_cast<size_t>(y_u) * static_cast<size_t>(g_bloom_w) + static_cast<size_t>(bx)] +
                                 g_bloom_b[static_cast<size_t>(y_d) * static_cast<size_t>(g_bloom_w) + static_cast<size_t>(bx)]) *
                                    kWeights[static_cast<size_t>(k)];
                }
                g_bloom_a[row + static_cast<size_t>(bx)] = sum;
            }
        }
    }

    // 3. Bilinear additive composite into HDR buffer.
    for (int32_t y = 0; y < g_height; ++y) {
        const float fy = (static_cast<float>(y) + 0.5f) * 0.5f - 0.5f;
        const int32_t by0 = std::clamp(static_cast<int32_t>(std::floor(fy)), 0, g_bloom_h - 1);
        const int32_t by1 = std::min(by0 + 1, g_bloom_h - 1);
        const float ty = Clamp01(fy - static_cast<float>(by0));
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(g_width);

        for (int32_t x = 0; x < g_width; ++x) {
            const float fx = (static_cast<float>(x) + 0.5f) * 0.5f - 0.5f;
            const int32_t bx0 = std::clamp(static_cast<int32_t>(std::floor(fx)), 0, g_bloom_w - 1);
            const int32_t bx1 = std::min(bx0 + 1, g_bloom_w - 1);
            const float tx = Clamp01(fx - static_cast<float>(bx0));

            const Vec3 c00 = g_bloom_a[static_cast<size_t>(by0) * static_cast<size_t>(g_bloom_w) + static_cast<size_t>(bx0)];
            const Vec3 c10 = g_bloom_a[static_cast<size_t>(by0) * static_cast<size_t>(g_bloom_w) + static_cast<size_t>(bx1)];
            const Vec3 c01 = g_bloom_a[static_cast<size_t>(by1) * static_cast<size_t>(g_bloom_w) + static_cast<size_t>(bx0)];
            const Vec3 c11 = g_bloom_a[static_cast<size_t>(by1) * static_cast<size_t>(g_bloom_w) + static_cast<size_t>(bx1)];
            const Vec3 b = Lerp(Lerp(c00, c10, tx), Lerp(c01, c11, tx), ty);

            const size_t idx = row + static_cast<size_t>(x);
            g_hdr_buf[idx] = g_hdr_buf[idx] + b * inten;
        }
    }
}

void Finalize3DFramebuffer(const PostProcessConfig& post) {
    const float exposure = std::clamp(post.exposure, 0.05f, 16.0f);
    const float fog_density = std::clamp(post.fog_density, 0.0f, 2.0f);
    const Vec3 fog_col{
        std::clamp(post.fog_r, 0.0f, 10.0f),
        std::clamp(post.fog_g, 0.0f, 10.0f),
        std::clamp(post.fog_b, 0.0f, 10.0f),
    };
    const bool is_lit = (post.shading_mode == 0u);
    const bool is_normals = (post.shading_mode == 1u);

    const size_t total = static_cast<size_t>(g_width) * static_cast<size_t>(g_height);
    for (size_t i = 0; i < total; ++i) {
        Vec3 c = g_hdr_buf[i];
        const size_t base = i * 4u;

        if (is_normals) {
            if (g_depth_buf[i] > 0.0f) {
                g_framebuffer[base + 0] = FloatToU8(c.x);
                g_framebuffer[base + 1] = FloatToU8(c.y);
                g_framebuffer[base + 2] = FloatToU8(c.z);
            } else {
                g_framebuffer[base + 0] = LinearToSrgbU8(c.x);
                g_framebuffer[base + 1] = LinearToSrgbU8(c.y);
                g_framebuffer[base + 2] = LinearToSrgbU8(c.z);
            }
            g_framebuffer[base + 3] = 255u;
            continue;
        }

        if (is_lit) {
            if (fog_density > 0.0f && g_depth_buf[i] > 0.0f) {
                const float fog_t = std::clamp(1.0f - std::exp(-fog_density * g_view_dist_buf[i]), 0.0f, 0.85f);
                c = Lerp(c, fog_col, fog_t);
            }
            const Vec3 mapped = AcesFilmic(c * exposure);
            g_framebuffer[base + 0] = LinearToSrgbU8(mapped.x);
            g_framebuffer[base + 1] = LinearToSrgbU8(mapped.y);
            g_framebuffer[base + 2] = LinearToSrgbU8(mapped.z);
        } else {
            // Wireframe & Clusters keep vivid, readable pastel colors.
            g_framebuffer[base + 0] = LinearToSrgbU8(Clamp01(c.x));
            g_framebuffer[base + 1] = LinearToSrgbU8(Clamp01(c.y));
            g_framebuffer[base + 2] = LinearToSrgbU8(Clamp01(c.z));
        }
        g_framebuffer[base + 3] = 255u;
    }
}

bool ClipClipSpaceAxis(float& ax, float& ay, float& az, float& aw,
                       float& bx, float& by, float& bz, float& bw,
                       float da, float db) {
    if (da < 0.0f && db < 0.0f) return false;
    if (da >= 0.0f && db >= 0.0f) return true;
    const float denom = da - db;
    const float t = (std::fabs(denom) > 1e-8f) ? (da / denom) : 0.0f;
    const float ix = ax + (bx - ax) * t;
    const float iy = ay + (by - ay) * t;
    const float iz = az + (bz - az) * t;
    const float iw = aw + (bw - aw) * t;
    if (da < 0.0f) {
        ax = ix; ay = iy; az = iz; aw = iw;
    } else {
        bx = ix; by = iy; bz = iz; bw = iw;
    }
    return true;
}

bool ClipSegmentRevZ(float& c0x, float& c0y, float& c0z, float& c0w,
                     float& c1x, float& c1y, float& c1z, float& c1w) {
    if (!ClipClipSpaceAxis(c0x, c0y, c0z, c0w, c1x, c1y, c1z, c1w, c0w - 1e-4f, c1w - 1e-4f)) return false;
    if (!ClipClipSpaceAxis(c0x, c0y, c0z, c0w, c1x, c1y, c1z, c1w, c0z, c1z)) return false;
    if (!ClipClipSpaceAxis(c0x, c0y, c0z, c0w, c1x, c1y, c1z, c1w, c0w - c0z, c1w - c1z)) return false;
    return c0w > 1e-6f && c1w > 1e-6f;
}

bool ClipLineScreen2D(float& x0, float& y0, float& z0,
                      float& x1, float& y1, float& z1,
                      float xmin, float ymin, float xmax, float ymax) {
    float t0 = 0.0f;
    float t1 = 1.0f;
    const float dx = x1 - x0;
    const float dy = y1 - y0;

    auto clip_test = [&](float p, float q) -> bool {
        if (std::fabs(p) < 1e-8f) return q >= 0.0f;
        const float r = q / p;
        if (p < 0.0f) {
            if (r > t1) return false;
            if (r > t0) t0 = r;
        } else {
            if (r < t0) return false;
            if (r < t1) t1 = r;
        }
        return true;
    };

    if (!clip_test(-dx, x0 - xmin)) return false;
    if (!clip_test( dx, xmax - x0)) return false;
    if (!clip_test(-dy, y0 - ymin)) return false;
    if (!clip_test( dy, ymax - y0)) return false;

    const float nx0 = x0 + dx * t0;
    const float ny0 = y0 + dy * t0;
    const float nz0 = z0 + (z1 - z0) * t0;
    const float nx1 = x0 + dx * t1;
    const float ny1 = y0 + dy * t1;
    const float nz1 = z0 + (z1 - z0) * t1;
    x0 = nx0; y0 = ny0; z0 = nz0;
    x1 = nx1; y1 = ny1; z1 = nz1;
    return true;
}

void DrawGridSegment(const float view_proj[16], const Vec3& a, const Vec3& b,
                     const Vec3& eye, uint8_t cr, uint8_t cg, uint8_t cb, float base_alpha) {
    constexpr int kSteps = 16;
    const float fw = static_cast<float>(g_width);
    const float fh = static_cast<float>(g_height);

    for (int s = 0; s < kSteps; ++s) {
        const float t0 = static_cast<float>(s) / static_cast<float>(kSteps);
        const float t1 = static_cast<float>(s + 1) / static_cast<float>(kSteps);
        const Vec3 p0 = Lerp(a, b, t0);
        const Vec3 p1 = Lerp(a, b, t1);

        float c0x = 0.0f, c0y = 0.0f, c0z = 0.0f, c0w = 0.0f;
        float c1x = 0.0f, c1y = 0.0f, c1z = 0.0f, c1w = 0.0f;
        MulColMajorMat4Vec4(view_proj, p0.x, p0.y, p0.z, 1.0f, c0x, c0y, c0z, c0w);
        MulColMajorMat4Vec4(view_proj, p1.x, p1.y, p1.z, 1.0f, c1x, c1y, c1z, c1w);

        if (!ClipSegmentRevZ(c0x, c0y, c0z, c0w, c1x, c1y, c1z, c1w)) continue;

        const float iw0 = 1.0f / c0w;
        const float iw1 = 1.0f / c1w;
        const float x0 = ((c0x * iw0) * 0.5f + 0.5f) * fw;
        const float y0 = (0.5f - (c0y * iw0) * 0.5f) * fh;
        const float z0 = c0z * iw0;
        const float x1 = ((c1x * iw1) * 0.5f + 0.5f) * fw;
        const float y1 = (0.5f - (c1y * iw1) * 0.5f) * fh;
        const float z1 = c1z * iw1;

        const float mid_dist = std::sqrt(LengthSq(Lerp(p0, p1, 0.5f) - eye));
        const float fade = Clamp01(1.0f - (mid_dist - 10.0f) / 18.0f);
        const float alpha = base_alpha * fade;
        if (alpha <= 0.01f) continue;

        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const int steps = std::max(1, static_cast<int>(std::ceil(std::max(std::fabs(dx), std::fabs(dy)))));
        if (steps > 4096) continue;

        const float inv_steps = 1.0f / static_cast<float>(steps);
        for (int k = 0; k <= steps; ++k) {
            const float u = static_cast<float>(k) * inv_steps;
            const int px = static_cast<int>(std::floor(x0 + dx * u));
            const int py = static_cast<int>(std::floor(y0 + dy * u));
            if (px < 0 || px >= g_width || py < 0 || py >= g_height) continue;

            const float z = z0 + (z1 - z0) * u;
            const size_t idx = static_cast<size_t>(py) * static_cast<size_t>(g_width) + static_cast<size_t>(px);
            if (z >= g_depth_buf[idx]) {
                const size_t base = idx * 4u;
                const float inv_a = 1.0f - alpha;
                g_framebuffer[base + 0] = static_cast<uint8_t>(std::clamp(g_framebuffer[base + 0] * inv_a + cr * alpha, 0.0f, 255.0f));
                g_framebuffer[base + 1] = static_cast<uint8_t>(std::clamp(g_framebuffer[base + 1] * inv_a + cg * alpha, 0.0f, 255.0f));
                g_framebuffer[base + 2] = static_cast<uint8_t>(std::clamp(g_framebuffer[base + 2] * inv_a + cb * alpha, 0.0f, 255.0f));
            }
        }
    }
}

void DrawFloorGrid(const CameraFrame& cam, float alpha_scale) {
    constexpr float kExtent = 16.0f;
    constexpr float kGridY = 0.004f;
    const Vec3 eye{cam.eye_x, cam.eye_y, cam.eye_z};

    for (int i = -16; i <= 16; ++i) {
        const float f = static_cast<float>(i);
        const bool is_origin = (i == 0);
        const bool is_major = (i % 4 == 0);

        if (is_origin) {
            DrawGridSegment(cam.view_proj, Vec3{-kExtent, kGridY, 0.0f}, Vec3{kExtent, kGridY, 0.0f},
                            eye, 232u, 72u, 82u, 0.85f * alpha_scale);
            DrawGridSegment(cam.view_proj, Vec3{0.0f, kGridY, -kExtent}, Vec3{0.0f, kGridY, kExtent},
                            eye, 72u, 132u, 240u, 0.85f * alpha_scale);
        } else {
            const uint8_t cr = is_major ? 96u : 68u;
            const uint8_t cg = is_major ? 108u : 78u;
            const uint8_t cb = is_major ? 132u : 98u;
            const float alpha = (is_major ? 0.50f : 0.28f) * alpha_scale;
            DrawGridSegment(cam.view_proj, Vec3{-kExtent, kGridY, f}, Vec3{kExtent, kGridY, f},
                            eye, cr, cg, cb, alpha);
            DrawGridSegment(cam.view_proj, Vec3{f, kGridY, -kExtent}, Vec3{f, kGridY, kExtent},
                            eye, cr, cg, cb, alpha);
        }
    }
}

void DrawDebugLines3D(const CameraFrame& cam) {
    if (g_debug_lines.empty() || g_width <= 0 || g_height <= 0) return;

    const float fw = static_cast<float>(g_width);
    const float fh = static_cast<float>(g_height);

    for (const DebugLine3D& line : g_debug_lines) {
        if (!std::isfinite(line.x0) || !std::isfinite(line.y0) || !std::isfinite(line.z0) ||
            !std::isfinite(line.x1) || !std::isfinite(line.y1) || !std::isfinite(line.z1) ||
            !std::isfinite(line.a) || line.a <= 0.002f) {
            continue;
        }

        float c0x = 0.0f, c0y = 0.0f, c0z = 0.0f, c0w = 0.0f;
        float c1x = 0.0f, c1y = 0.0f, c1z = 0.0f, c1w = 0.0f;
        MulColMajorMat4Vec4(cam.view_proj, line.x0, line.y0, line.z0, 1.0f, c0x, c0y, c0z, c0w);
        MulColMajorMat4Vec4(cam.view_proj, line.x1, line.y1, line.z1, 1.0f, c1x, c1y, c1z, c1w);

        if (!ClipSegmentRevZ(c0x, c0y, c0z, c0w, c1x, c1y, c1z, c1w)) continue;

        const float iw0 = 1.0f / c0w;
        const float iw1 = 1.0f / c1w;
        float x0 = ((c0x * iw0) * 0.5f + 0.5f) * fw;
        float y0 = (0.5f - (c0y * iw0) * 0.5f) * fh;
        float z0 = c0z * iw0;
        float x1 = ((c1x * iw1) * 0.5f + 0.5f) * fw;
        float y1 = (0.5f - (c1y * iw1) * 0.5f) * fh;
        float z1 = c1z * iw1;

        if (!ClipLineScreen2D(x0, y0, z0, x1, y1, z1, -4.0f, -4.0f, fw + 4.0f, fh + 4.0f)) {
            continue;
        }

        const bool is_path = (line.flags == 1u);
        const float raw_w = std::isfinite(line.width) ? line.width : 1.0f;
        const float width_px = std::clamp(is_path ? std::max(raw_w, 2.5f) : raw_w, 1.0f, 3.5f);
        const float half_w = width_px * 0.5f;
        const float depth_bias = is_path ? 0.0018f : 0.0012f;
        const float base_a = Clamp01(line.a);
        const float cr = Clamp01(std::isfinite(line.r) ? line.r : 1.0f) * 255.0f;
        const float cg = Clamp01(std::isfinite(line.g) ? line.g : 1.0f) * 255.0f;
        const float cb = Clamp01(std::isfinite(line.b) ? line.b : 1.0f) * 255.0f;

        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const float len_sq = dx * dx + dy * dy;
        const int32_t pad = static_cast<int32_t>(std::ceil(half_w + 1.0f));

        auto plot_aa = [&](int32_t px, int32_t py) {
            if (px < 0 || px >= g_width || py < 0 || py >= g_height) return;
            const float sx = static_cast<float>(px) + 0.5f;
            const float sy = static_cast<float>(py) + 0.5f;
            float t = 0.0f;
            if (len_sq > 1e-6f) {
                t = Clamp01(((sx - x0) * dx + (sy - y0) * dy) / len_sq);
            }
            const float proj_x = x0 + dx * t;
            const float proj_y = y0 + dy * t;
            const float dist = std::hypot(sx - proj_x, sy - proj_y);
            const float cov = Clamp01((half_w + 0.5f) - dist);
            if (cov <= 0.01f) return;

            const float z = z0 + (z1 - z0) * t;
            const size_t idx = static_cast<size_t>(py) * static_cast<size_t>(g_width) + static_cast<size_t>(px);
            if (z + depth_bias >= g_depth_buf[idx]) {
                const float alpha = base_a * cov;
                const float inv_a = 1.0f - alpha;
                const size_t base = idx * 4u;
                g_framebuffer[base + 0] = static_cast<uint8_t>(std::clamp(g_framebuffer[base + 0] * inv_a + cr * alpha, 0.0f, 255.0f));
                g_framebuffer[base + 1] = static_cast<uint8_t>(std::clamp(g_framebuffer[base + 1] * inv_a + cg * alpha, 0.0f, 255.0f));
                g_framebuffer[base + 2] = static_cast<uint8_t>(std::clamp(g_framebuffer[base + 2] * inv_a + cb * alpha, 0.0f, 255.0f));
            }
        };

        if (std::fabs(dx) >= std::fabs(dy)) {
            const int32_t min_x = std::max<int32_t>(0, static_cast<int32_t>(std::floor(std::min(x0, x1))) - pad);
            const int32_t max_x = std::min<int32_t>(g_width - 1, static_cast<int32_t>(std::ceil(std::max(x0, x1))) + pad);
            for (int32_t px = min_x; px <= max_x; ++px) {
                const float t = (std::fabs(dx) > 1e-5f) ? Clamp01(((static_cast<float>(px) + 0.5f) - x0) / dx) : 0.0f;
                const int32_t cy = static_cast<int32_t>(std::round(y0 + dy * t));
                for (int32_t py = cy - pad; py <= cy + pad; ++py) {
                    plot_aa(px, py);
                }
            }
        } else {
            const int32_t min_y = std::max<int32_t>(0, static_cast<int32_t>(std::floor(std::min(y0, y1))) - pad);
            const int32_t max_y = std::min<int32_t>(g_height - 1, static_cast<int32_t>(std::ceil(std::max(y0, y1))) + pad);
            for (int32_t py = min_y; py <= max_y; ++py) {
                const float t = (std::fabs(dy) > 1e-5f) ? Clamp01(((static_cast<float>(py) + 0.5f) - y0) / dy) : 0.0f;
                const int32_t cx = static_cast<int32_t>(std::round(x0 + dx * t));
                for (int32_t px = cx - pad; px <= cx + pad; ++px) {
                    plot_aa(px, py);
                }
            }
        }
    }
}

void DrawParticles3D(const CameraFrame& cam) {
    if (g_particles.empty() || g_width <= 0 || g_height <= 0) return;
    if (g_has_world_ui && g_world_ui.show_particles == 0u) return;

    const float fw = static_cast<float>(g_width);
    const float fh = static_cast<float>(g_height);
    float proj_y_scale = std::hypot(cam.view_proj[1], cam.view_proj[5], cam.view_proj[9]);
    if (!std::isfinite(proj_y_scale) || proj_y_scale <= 1e-4f) {
        proj_y_scale = 1.8f;
    }

    for (const ParticleInstance& p : g_particles) {
        if (!std::isfinite(p.px) || !std::isfinite(p.py) || !std::isfinite(p.pz) ||
            !std::isfinite(p.size) || !std::isfinite(p.a) || p.size <= 0.0f || p.a <= 0.002f) {
            continue;
        }

        float cx = 0.0f, cy = 0.0f, cz = 0.0f, cw = 0.0f;
        MulColMajorMat4Vec4(cam.view_proj, p.px, p.py, p.pz, 1.0f, cx, cy, cz, cw);
        if (cw <= 1e-4f) continue;

        const float inv_w = 1.0f / cw;
        const float ndc_z = cz * inv_w;
        if (ndc_z < 0.0f || ndc_z > 1.0f) continue;

        const float sx = ((cx * inv_w) * 0.5f + 0.5f) * fw;
        const float sy = (0.5f - (cy * inv_w) * 0.5f) * fh;

        const float world_rad_px = (p.size * 0.5f * fh * proj_y_scale) * inv_w;
        const float rad = std::clamp(world_rad_px * 1.45f, 2.5f, 32.0f);
        const float inv_rad = 1.0f / rad;

        const int32_t min_x = std::max<int32_t>(0, static_cast<int32_t>(std::floor(sx - rad)));
        const int32_t max_x = std::min<int32_t>(g_width - 1, static_cast<int32_t>(std::ceil(sx + rad)));
        const int32_t min_y = std::max<int32_t>(0, static_cast<int32_t>(std::floor(sy - rad)));
        const int32_t max_y = std::min<int32_t>(g_height - 1, static_cast<int32_t>(std::ceil(sy + rad)));
        if (min_x > max_x || min_y > max_y) continue;

        const float pa = Clamp01(p.a);
        const float pr = Clamp01(std::isfinite(p.r) ? p.r : 1.0f) * 255.0f;
        const float pg = Clamp01(std::isfinite(p.g) ? p.g : 0.85f) * 255.0f;
        const float pb = Clamp01(std::isfinite(p.b) ? p.b : 0.45f) * 255.0f;
        const float test_z = ndc_z + 0.0008f;

        for (int32_t py = min_y; py <= max_y; ++py) {
            const float dy = ((static_cast<float>(py) + 0.5f) - sy) * inv_rad;
            const float dy2 = dy * dy;
            const size_t row = static_cast<size_t>(py) * static_cast<size_t>(g_width);

            for (int32_t px = min_x; px <= max_x; ++px) {
                const float dx = ((static_cast<float>(px) + 0.5f) - sx) * inv_rad;
                const float r2 = dx * dx + dy2;
                if (r2 >= 1.0f) continue;

                const size_t idx = row + static_cast<size_t>(px);
                if (test_z < g_depth_buf[idx]) continue;

                const float rim = 1.0f - r2;
                const float glow = (rim * rim * 0.82f + std::exp(-r2 * 9.5f) * 0.65f) * pa;
                const float core = std::exp(-r2 * 16.0f) * pa * 0.35f * 255.0f;
                const size_t base = idx * 4u;

                g_framebuffer[base + 0] = static_cast<uint8_t>(std::min(g_framebuffer[base + 0] + pr * glow + core, 255.0f));
                g_framebuffer[base + 1] = static_cast<uint8_t>(std::min(g_framebuffer[base + 1] + pg * glow + core * 0.92f, 255.0f));
                g_framebuffer[base + 2] = static_cast<uint8_t>(std::min(g_framebuffer[base + 2] + pb * glow + core * 0.70f, 255.0f));
            }
        }
    }
}

Vec3 EvalLights2D(float wx, float wy, const Light2DInstance* lights2d, size_t light2d_count) {
    if (!lights2d || light2d_count == 0u) {
        return Vec3{1.0f, 1.0f, 1.0f};
    }

    Vec3 amb{0.0f, 0.0f, 0.0f};
    bool has_ambient = false;
    Vec3 direct{0.0f, 0.0f, 0.0f};
    const size_t n = std::min<size_t>(light2d_count, kMaxLights2D);

    for (size_t i = 0; i < n; ++i) {
        const Light2DInstance& l = lights2d[i];
        if (l.intensity <= 0.0f) continue;
        const Vec3 lcol{std::max(l.r, 0.0f), std::max(l.g, 0.0f), std::max(l.b, 0.0f)};

        if (l.kind == 1u) {
            amb = amb + lcol * l.intensity;
            has_ambient = true;
        } else {
            const float dx = wx - l.x;
            const float dy = wy - l.y;
            const float radius = std::max(l.radius, 1e-4f);
            const float dist = std::sqrt(dx * dx + dy * dy);
            if (dist >= radius) continue;

            const float norm_d = Clamp01(1.0f - dist / radius);
            const float edge_fade = Smoothstep(0.0f, 0.22f, norm_d);
            const float falloff_exp = std::clamp(l.falloff, 0.5f, 4.0f);
            float att = std::pow(norm_d, falloff_exp) * edge_fade;

            if (l.kind == 2u && dist > 1e-4f) {
                // Soft downward spot cone for 2D lantern spotlights.
                const float dir_y = -dy / dist;
                att *= Smoothstep(0.0f, 0.65f, dir_y);
            }
            direct = direct + lcol * (l.intensity * att * 0.65f);
        }
    }

    if (!has_ambient) {
        amb = Vec3{0.24f, 0.24f, 0.28f};
    }
    const Vec3 sum = amb + direct;
    // Soft shoulder clamp so overlapping bright torches stay warm without flat white clipping.
    auto shoulder = [](float v) -> float {
        const float c = std::max(v, 0.0f);
        return (c <= 1.0f) ? c : (1.0f + 0.35f * (1.0f - std::exp(-(c - 1.0f) * 2.0f)));
    };
    return Vec3{shoulder(sum.x), shoulder(sum.y), shoulder(sum.z)};
}

void Render2DScene(const CameraFrame& cam, const PostProcessConfig& post,
                   const Sprite2DInstance* sprites, size_t sprite_count,
                   const Light2DInstance* lights2d, size_t light2d_count) {
    ClearBuffers2D(post.fog_r, post.fog_g, post.fog_b);

    const float fw = static_cast<float>(g_width);
    const float fh = static_cast<float>(g_height);

    if (sprites && sprite_count > 0u) {
        const size_t clamped = std::min<size_t>(sprite_count, kMaxSprites);
        g_sprite_order.clear();
        for (size_t i = 0; i < clamped; ++i) {
            g_sprite_order.push_back(i);
        }
        std::stable_sort(g_sprite_order.begin(), g_sprite_order.end(),
                         [sprites](size_t a, size_t b) {
                             return sprites[a].z_order < sprites[b].z_order;
                         });

        for (size_t si : g_sprite_order) {
            const Sprite2DInstance& s = sprites[si];
            if (s.w <= 0.0f || s.h <= 0.0f || s.a <= 0.001f) continue;

            float cx0 = 0.0f, cy0 = 0.0f, cz0 = 0.0f, cw0 = 0.0f;
            float cx1 = 0.0f, cy1 = 0.0f, cz1 = 0.0f, cw1 = 0.0f;
            MulColMajorMat4Vec4(cam.view_proj, s.x, s.y, 0.0f, 1.0f, cx0, cy0, cz0, cw0);
            MulColMajorMat4Vec4(cam.view_proj, s.x + s.w, s.y + s.h, 0.0f, 1.0f, cx1, cy1, cz1, cw1);
            if (std::fabs(cw0) <= 1e-6f || std::fabs(cw1) <= 1e-6f) continue;

            const float sx0 = ((cx0 / cw0) * 0.5f + 0.5f) * fw;
            const float sy0 = (0.5f - (cy0 / cw0) * 0.5f) * fh;
            const float sx1 = ((cx1 / cw1) * 0.5f + 0.5f) * fw;
            const float sy1 = (0.5f - (cy1 / cw1) * 0.5f) * fh;

            const float left = std::min(sx0, sx1);
            const float right = std::max(sx0, sx1);
            const float top = std::min(sy0, sy1);
            const float bottom = std::max(sy0, sy1);
            const float span_x = std::max(right - left, 1e-5f);
            const float span_y = std::max(bottom - top, 1e-5f);

            const int32_t min_x = std::max(0, static_cast<int32_t>(std::floor(left)));
            const int32_t max_x = std::min(g_width - 1, static_cast<int32_t>(std::ceil(right)));
            const int32_t min_y = std::max(0, static_cast<int32_t>(std::floor(top)));
            const int32_t max_y = std::min(g_height - 1, static_cast<int32_t>(std::ceil(bottom)));
            if (min_x > max_x || min_y > max_y) continue;

            const GpuTexture* tex = nullptr;
            if (s.tex_id != 0u) {
                const auto it = g_textures.find(s.tex_id);
                if (it != g_textures.end()) tex = &it->second;
            }

            const bool is_beveled_tile = (s.tile_mask != 0u) || ((s.flags & 1u) != 0u);
            const bool is_glow_sprite = (s.tex_id == 13u);
            const bool is_cloud_sprite = (s.tex_id == 11u);
            const bool flip_x = (sx1 < sx0);
            const bool flip_y = (sy0 < sy1); // Normal +Y up has sy1 (y+h) < sy0 (y), so top is v0.

            for (int32_t py = min_y; py <= max_y; ++py) {
                const float fy = Clamp01((static_cast<float>(py) + 0.5f - top) / span_y);
                const float ty = flip_y ? (1.0f - fy) : fy; // 0=top (y+h), 1=bottom (y)
                const float wy = s.y + (1.0f - ty) * s.h;
                const size_t row = static_cast<size_t>(py) * static_cast<size_t>(g_width);

                for (int32_t px = min_x; px <= max_x; ++px) {
                    const float fx = Clamp01((static_cast<float>(px) + 0.5f - left) / span_x);
                    const float tx = flip_x ? (1.0f - fx) : fx; // 0=left (x), 1=right (x+w)
                    const float wx = s.x + tx * s.w;

                    float sr = s.r;
                    float sg = s.g;
                    float sb = s.b;
                    float sa = s.a;

                    if (tex != nullptr) {
                        const float u = s.u0 + (s.u1 - s.u0) * tx;
                        const float v = s.v0 + (s.v1 - s.v0) * ty;
                        float tr = 1.0f, tg = 1.0f, tb = 1.0f, ta = 1.0f;
                        SampleTextureBilinear(*tex, u, v, tr, tg, tb, ta);
                        sr *= tr;
                        sg *= tg;
                        sb *= tb;
                        sa *= ta;
                    }

                    if (sa <= 0.002f) continue;

                    // Auto-tiled beveled Tilemap2D shading (4-bit NESW +Y up: 1=N, 2=E, 4=S, 8=W).
                    if (is_beveled_tile) {
                        const bool has_n = (s.tile_mask & 1u) != 0u;
                        const bool has_e = (s.tile_mask & 2u) != 0u;
                        const bool has_s = (s.tile_mask & 4u) != 0u;
                        const bool has_w = (s.tile_mask & 8u) != 0u;
                        const float bevel = 0.14f;
                        const float seam = 0.035f;

                        // Subtle inner tile seam lines between neighboring tiles.
                        if ((has_n && ty < seam) || (has_s && ty > 1.0f - seam) ||
                            (has_w && tx < seam) || (has_e && tx > 1.0f - seam)) {
                            sr *= 0.84f; sg *= 0.84f; sb *= 0.86f;
                        }
                        // Exposed top edge: lit highlight bevel (+ crisp turf rim if untextured).
                        if (!has_n && ty < bevel) {
                            const float k = 1.0f - ty / bevel;
                            sr = Clamp01(sr + 0.18f * k);
                            sg = Clamp01(sg + 0.22f * k);
                            sb = Clamp01(sb + 0.16f * k);
                        }
                        // Exposed left edge: subtle lit bevel.
                        if (!has_w && tx < bevel) {
                            const float k = 1.0f - tx / bevel;
                            sr = Clamp01(sr + 0.11f * k);
                            sg = Clamp01(sg + 0.12f * k);
                            sb = Clamp01(sb + 0.14f * k);
                        }
                        // Exposed bottom edge: shaded bevel.
                        if (!has_s && ty > 1.0f - bevel) {
                            const float k = (ty - (1.0f - bevel)) / bevel;
                            const float m = 1.0f - 0.36f * k;
                            sr *= m; sg *= m; sb *= m;
                        }
                        // Exposed right edge: shaded bevel.
                        if (!has_e && tx > 1.0f - bevel) {
                            const float k = (tx - (1.0f - bevel)) / bevel;
                            const float m = 1.0f - 0.28f * k;
                            sr *= m; sg *= m; sb *= m;
                        }
                    }

                    // Dynamic Light2D evaluation (do not dim glow halos or wash clouds grey).
                    Vec3 lit{sr, sg, sb};
                    if (is_glow_sprite) {
                        lit = Vec3{sr * 1.15f, sg * 1.10f, sb * 1.02f};
                    } else if (is_cloud_sprite) {
                        lit = Vec3{sr, sg, sb};
                    } else if (lights2d && light2d_count > 0u) {
                        const Vec3 lm = EvalLights2D(wx, wy, lights2d, light2d_count);
                        lit = Vec3{sr * lm.x, sg * lm.y, sb * lm.z};
                    }

                    const size_t idx = row + static_cast<size_t>(px);
                    const Vec3 dst = g_hdr_buf[idx];
                    const float a = Clamp01(sa);
                    if (is_glow_sprite) {
                        // Soft additive glow for torch halos so edges dissolve cleanly with zero clipping.
                        g_hdr_buf[idx] = Vec3{
                            Clamp01(dst.x + lit.x * a * 0.85f),
                            Clamp01(dst.y + lit.y * a * 0.85f),
                            Clamp01(dst.z + lit.z * a * 0.85f),
                        };
                    } else {
                        const float inv_a = 1.0f - a;
                        g_hdr_buf[idx] = Vec3{
                            Clamp01(dst.x * inv_a + lit.x * a),
                            Clamp01(dst.y * inv_a + lit.y * a),
                            Clamp01(dst.z * inv_a + lit.z * a),
                        };
                    }
                }
            }
        }
    }

    const size_t total = static_cast<size_t>(g_width) * static_cast<size_t>(g_height);
    for (size_t i = 0; i < total; ++i) {
        const Vec3 c = g_hdr_buf[i];
        const size_t base = i * 4u;
        g_framebuffer[base + 0] = FloatToU8(c.x);
        g_framebuffer[base + 1] = FloatToU8(c.y);
        g_framebuffer[base + 2] = FloatToU8(c.z);
        g_framebuffer[base + 3] = 255u;
    }
}

// Compact 5x7 uppercase bitmap font (row-major bits, bit 4 is leftmost pixel).
struct Glyph5x7 {
    char ch;
    uint8_t rows[7];
};

const std::array<Glyph5x7, 56> kFont = {{
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'J', {0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}},
    {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E}},
    {'6', {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E}},
    {'|', {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
    {':', {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}},
    {'/', {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10}},
    {'(', {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}},
    {')', {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}},
    {'_', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F}},
    {'+', {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}},
    {',', {0x00, 0x00, 0x00, 0x00, 0x04, 0x04, 0x08}},
    {'=', {0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00}},
    {'?', {0x0E, 0x11, 0x01, 0x06, 0x04, 0x00, 0x04}},
    {'%', {0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13}},
    {'#', {0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A}},
    {'[', {0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E}},
    {']', {0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E}},
    {'*', {0x00, 0x0A, 0x04, 0x1F, 0x04, 0x0A, 0x00}},
    {'&', {0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D}},
    {'>', {0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10}},
}};

const uint8_t* LookupGlyph(char c) {
    if (c >= 'a' && c <= 'z') {
        c = static_cast<char>(c - 'a' + 'A');
    }
    for (const auto& g : kFont) {
        if (g.ch == c) return g.rows;
    }
    return kFont[0].rows;
}

void CopyBoundedLabel(char* dst, size_t dst_cap, const uint8_t* src, size_t src_len) {
    if (!dst || dst_cap == 0u) return;
    size_t i = 0u;
    const size_t max_copy = std::min(dst_cap - 1u, src_len);
    for (; i < max_copy && src[i] != 0u; ++i) {
        dst[i] = static_cast<char>(src[i]);
    }
    dst[i] = '\0';
}

void BlendRect(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
               uint8_t r, uint8_t g, uint8_t b, float alpha) {
    const int32_t cx0 = std::max<int32_t>(0, x0);
    const int32_t cy0 = std::max<int32_t>(0, y0);
    const int32_t cx1 = std::min<int32_t>(g_width, x1);
    const int32_t cy1 = std::min<int32_t>(g_height, y1);
    const float inv_a = 1.0f - alpha;
    for (int32_t y = cy0; y < cy1; ++y) {
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(g_width) * 4u;
        for (int32_t x = cx0; x < cx1; ++x) {
            const size_t base = row + static_cast<size_t>(x) * 4u;
            g_framebuffer[base + 0] = static_cast<uint8_t>(g_framebuffer[base + 0] * inv_a + r * alpha);
            g_framebuffer[base + 1] = static_cast<uint8_t>(g_framebuffer[base + 1] * inv_a + g * alpha);
            g_framebuffer[base + 2] = static_cast<uint8_t>(g_framebuffer[base + 2] * inv_a + b * alpha);
            g_framebuffer[base + 3] = 255u;
        }
    }
}

void DrawText(int32_t x, int32_t y, const char* text, int32_t scale,
              uint8_t r, uint8_t g, uint8_t b) {
    if (!text || scale <= 0) return;
    int32_t cur_x = x;
    const int32_t advance = 6 * scale;
    for (const char* p = text; *p != '\0'; ++p) {
        if (cur_x + 5 * scale >= g_width) break;
        const uint8_t* rows = LookupGlyph(*p);
        for (int row = 0; row < 7; ++row) {
            const uint8_t bits = rows[row];
            for (int col = 0; col < 5; ++col) {
                if ((bits & (1u << (4 - col))) != 0u) {
                    const int32_t px0 = cur_x + col * scale;
                    const int32_t py0 = y + row * scale;
                    for (int32_t sy = 0; sy < scale; ++sy) {
                        const int32_t py = py0 + sy;
                        if (py < 0 || py >= g_height) continue;
                        const size_t roff = static_cast<size_t>(py) * static_cast<size_t>(g_width) * 4u;
                        for (int32_t sx = 0; sx < scale; ++sx) {
                            const int32_t px = px0 + sx;
                            if (px < 0 || px >= g_width) continue;
                            const size_t base = roff + static_cast<size_t>(px) * 4u;
                            g_framebuffer[base + 0] = r;
                            g_framebuffer[base + 1] = g;
                            g_framebuffer[base + 2] = b;
                            g_framebuffer[base + 3] = 255u;
                        }
                    }
                }
            }
        }
        cur_x += advance;
    }
}

void DrawRectBorder(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                    uint8_t r, uint8_t g, uint8_t b, float alpha);

void DrawStarterKitTopPill(int32_t top_h, int32_t scale, int32_t left_end_x, int32_t right_x) {
    if (!g_has_hub_sdk_ui) return;
    const uint8_t kit = g_hub_sdk_ui.active_starter_kit;
    if (kit < 1u || kit > 5u) return;

    const char* label = "";
    uint8_t br = 16u, bg = 48u, bb = 66u;
    uint8_t er = 56u, eg = 189u, eb = 248u;
    uint8_t tr = 124u, tg = 228u, tb = 255u;
    switch (kit) {
        case 1u:
            label = "FPS ARENA KIT";
            br = 14u; bg = 48u; bb = 66u;
            er = 56u; eg = 189u; eb = 248u;
            tr = 124u; tg = 228u; tb = 255u;
            break;
        case 2u:
            label = "THIRD-PERSON KIT";
            br = 64u; bg = 44u; bb = 16u;
            er = 248u; eg = 186u; eb = 78u;
            tr = 255u; tg = 214u; tb = 128u;
            break;
        case 3u:
            label = "2D PLATFORMER KIT";
            br = 16u; bg = 56u; bb = 40u;
            er = 64u; eg = 214u; eb = 146u;
            tr = 128u; tg = 244u; tb = 190u;
            break;
        case 4u:
            label = "TOP-DOWN RPG KIT";
            br = 48u; bg = 32u; bb = 72u;
            er = 196u; eg = 152u; eb = 248u;
            tr = 222u; tg = 194u; tb = 255u;
            break;
        case 5u:
            label = "BLANK PROJECT";
            br = 30u; bg = 38u; bb = 52u;
            er = 148u; eg = 163u; eb = 184u;
            tr = 232u; tg = 238u; tb = 250u;
            break;
        default:
            return;
    }

    const int32_t min_x = left_end_x + 10;
    const int32_t max_x = right_x - 10;
    if (max_x <= min_x) return;

    int32_t pill_scale = scale;
    int32_t pad_x = (pill_scale == 2) ? 10 : 6;
    int32_t text_w = static_cast<int32_t>(std::strlen(label)) * 6 * pill_scale;
    int32_t pill_w = text_w + pad_x * 2;
    if (pill_w > max_x - min_x && pill_scale > 1) {
        pill_scale = 1;
        pad_x = 6;
        text_w = static_cast<int32_t>(std::strlen(label)) * 6;
        pill_w = text_w + pad_x * 2;
    }
    if (pill_w > max_x - min_x) return;

    int32_t px0 = (g_width - pill_w) / 2;
    if (px0 < min_x) px0 = min_x;
    if (px0 + pill_w > max_x) px0 = max_x - pill_w;
    const int32_t px1 = px0 + pill_w;
    const int32_t py_pad = (pill_scale == 2) ? 3 : 2;
    const int32_t text_y = (top_h - 7 * pill_scale) / 2;
    const int32_t py0 = std::max(1, text_y - py_pad);
    const int32_t py1 = std::min(top_h - 1, text_y + 7 * pill_scale + py_pad);

    BlendRect(px0, py0, px1, py1, br, bg, bb, 0.96f);
    DrawRectBorder(px0, py0, px1, py1, er, eg, eb, 0.98f);
    DrawText(px0 + pad_x, text_y, label, pill_scale, tr, tg, tb);
}

void DrawStudioChrome3D(uint32_t entity_count, uint32_t light_count, uint32_t draw_calls,
                        uint32_t tri_count, uint64_t frame_heap_allocs, uint32_t render_path,
                        uint32_t shading_mode, uint8_t gizmo_mode, uint8_t is_playing,
                        uint8_t is_paused, float fps, float frame_ms) {
    if (g_width < 320 || g_height < 120) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;
    const int32_t text_pad_x = (scale == 2) ? 14 : 6;
    const int32_t top_text_y = (top_h - 7 * scale) / 2;
    const int32_t bot_text_y = g_height - bot_h + (bot_h - 7 * scale) / 2;

    BlendRect(0, 0, g_width, top_h, 13u, 17u, 26u, 0.90f);
    BlendRect(0, top_h, g_width, top_h + 1, 52u, 66u, 90u, 0.95f);
    BlendRect(0, g_height - bot_h, g_width, g_height, 13u, 17u, 26u, 0.90f);
    BlendRect(0, g_height - bot_h - 1, g_width, g_height - bot_h, 52u, 66u, 90u, 0.95f);
    BlendRect(0, top_h, 1, g_height - bot_h, 40u, 52u, 72u, 0.85f);
    BlendRect(g_width - 1, top_h, g_width, g_height - bot_h, 40u, 52u, 72u, 0.85f);

    const char* path_label = (g_has_world_ui && g_world_ui.world_mode != 0u)
        ? "WORLD"
        : ((render_path == 1u) ? "DEF" : "FWD+");
    const char* shade_label = "LIT";
    if (shading_mode == 1u) shade_label = "NORM";
    else if (shading_mode == 2u) shade_label = "WIRE";
    else if (shading_mode == 3u) shade_label = "CLUST";

    char left_buf[96];
    std::snprintf(left_buf, sizeof(left_buf), "BLOOD STUDIO V1.0 | M7 | %s | %s", path_label, shade_label);
    const int32_t left_text_x = text_pad_x + (scale == 2 ? 14 : 7);
    const int32_t left_end_x = left_text_x + static_cast<int32_t>(std::strlen(left_buf)) * 6 * scale;
    BlendRect(text_pad_x, top_text_y, text_pad_x + (scale == 2 ? 6 : 3), top_text_y + 7 * scale,
              214u, 56u, 82u, 1.0f);
    DrawText(left_text_x, top_text_y, left_buf, scale, 224u, 232u, 245u);

    const char* mode_label = "SELECT";
    if (gizmo_mode == 1u) mode_label = "MOVE";
    else if (gizmo_mode == 2u) mode_label = "ROTATE";
    else if (gizmo_mode == 3u) mode_label = "SCALE";

    char right_buf[64];
    if (is_playing != 0u) {
        std::snprintf(right_buf, sizeof(right_buf), "%s | %llu ALLOC/F",
                      (is_paused != 0u) ? "PIE PAUSE" : "PIE LIVE",
                      static_cast<unsigned long long>(frame_heap_allocs));
    } else {
        std::snprintf(right_buf, sizeof(right_buf), "%s | %llu ALLOC/F",
                      mode_label,
                      static_cast<unsigned long long>(frame_heap_allocs));
    }
    const int32_t right_px = static_cast<int32_t>(std::strlen(right_buf)) * 6 * scale;
    const int32_t right_x = std::max(text_pad_x, g_width - text_pad_x - right_px);
    const bool zero_alloc = (frame_heap_allocs == 0u);
    DrawText(right_x, top_text_y, right_buf, scale,
             zero_alloc ? 64u : 245u,
             zero_alloc ? 214u : 178u,
             zero_alloc ? 146u : 56u);

    DrawStarterKitTopPill(top_h, scale, left_end_x, right_x);

    char status_buf[160];
    if (fps > 0.0f) {
        std::snprintf(status_buf, sizeof(status_buf),
                      "%u ENT | %u LGT | %u DC | %u TRIS | %llu ALLOC/F | %.1f FPS (%.2f MS)",
                      entity_count, light_count, draw_calls, tri_count,
                      static_cast<unsigned long long>(frame_heap_allocs),
                      static_cast<double>(fps),
                      static_cast<double>(frame_ms));
    } else {
        std::snprintf(status_buf, sizeof(status_buf),
                      "%u ENT | %u LGT | %u DC | %u TRIS | %llu ALLOC/F",
                      entity_count, light_count, draw_calls, tri_count,
                      static_cast<unsigned long long>(frame_heap_allocs));
    }
    DrawText(text_pad_x, bot_text_y, status_buf, scale, 168u, 182u, 206u);
}

void DrawStudioChrome2D(uint32_t sprite_count, uint32_t light2d_count,
                        uint64_t frame_heap_allocs, float fps, float frame_ms) {
    if (g_width < 320 || g_height < 120) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;
    const int32_t text_pad_x = (scale == 2) ? 14 : 6;
    const int32_t top_text_y = (top_h - 7 * scale) / 2;
    const int32_t bot_text_y = g_height - bot_h + (bot_h - 7 * scale) / 2;

    BlendRect(0, 0, g_width, top_h, 13u, 17u, 26u, 0.90f);
    BlendRect(0, top_h, g_width, top_h + 1, 52u, 66u, 90u, 0.95f);
    BlendRect(0, g_height - bot_h, g_width, g_height, 13u, 17u, 26u, 0.90f);
    BlendRect(0, g_height - bot_h - 1, g_width, g_height - bot_h, 52u, 66u, 90u, 0.95f);
    BlendRect(0, top_h, 1, g_height - bot_h, 40u, 52u, 72u, 0.85f);
    BlendRect(g_width - 1, top_h, g_width, g_height - bot_h, 40u, 52u, 72u, 0.85f);

    const char* left_txt = "BLOOD STUDIO V1.0 | M7 | 2D MODE";
    const int32_t left_text_x = text_pad_x + (scale == 2 ? 14 : 7);
    const int32_t left_end_x = left_text_x + static_cast<int32_t>(std::strlen(left_txt)) * 6 * scale;
    BlendRect(text_pad_x, top_text_y, text_pad_x + (scale == 2 ? 6 : 3), top_text_y + 7 * scale,
              56u, 189u, 248u, 1.0f);
    DrawText(left_text_x, top_text_y, left_txt, scale, 224u, 232u, 245u);

    char right_buf[48];
    std::snprintf(right_buf, sizeof(right_buf), "%llu ALLOC/F",
                  static_cast<unsigned long long>(frame_heap_allocs));
    const int32_t right_px = static_cast<int32_t>(std::strlen(right_buf)) * 6 * scale;
    const int32_t right_x = std::max(text_pad_x, g_width - text_pad_x - right_px);
    const bool zero_alloc = (frame_heap_allocs == 0u);
    DrawText(right_x, top_text_y, right_buf, scale,
             zero_alloc ? 64u : 245u,
             zero_alloc ? 214u : 178u,
             zero_alloc ? 146u : 56u);

    DrawStarterKitTopPill(top_h, scale, left_end_x, right_x);

    char status_buf[128];
    if (fps > 0.0f) {
        std::snprintf(status_buf, sizeof(status_buf),
                      "%u SPRITES | %u L2D | %llu ALLOC/F | %.1f FPS (%.2f MS)",
                      sprite_count, light2d_count,
                      static_cast<unsigned long long>(frame_heap_allocs),
                      static_cast<double>(fps),
                      static_cast<double>(frame_ms));
    } else {
        std::snprintf(status_buf, sizeof(status_buf),
                      "%u SPRITES | %u L2D | %llu ALLOC/F",
                      sprite_count, light2d_count,
                      static_cast<unsigned long long>(frame_heap_allocs));
    }
    DrawText(text_pad_x, bot_text_y, status_buf, scale, 168u, 182u, 206u);
}

void DrawRectBorder(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                    uint8_t r, uint8_t g, uint8_t b, float alpha) {
    BlendRect(x0, y0, x1, y0 + 1, r, g, b, alpha);
    BlendRect(x0, y1 - 1, x1, y1, r, g, b, alpha);
    BlendRect(x0, y0 + 1, x0 + 1, y1 - 1, r, g, b, alpha);
    BlendRect(x1 - 1, y0 + 1, x1, y1 - 1, r, g, b, alpha);
}

void DrawMeterBar(int32_t x0, int32_t y0, int32_t w, int32_t h, float peak_in, float rms_in) {
    if (w <= 4 || h <= 2) return;
    const float peak = std::isfinite(peak_in) ? std::clamp(peak_in, 0.0f, 1.0f) : 0.0f;
    const float rms = std::isfinite(rms_in) ? std::clamp(rms_in, 0.0f, peak) : 0.0f;
    const int32_t inner_x = x0 + 1;
    const int32_t inner_y = y0 + 1;
    const int32_t inner_w = w - 2;
    const int32_t inner_h = h - 2;
    BlendRect(x0, y0, x0 + w, y0 + h, 20u, 26u, 38u, 0.96f);
    DrawRectBorder(x0, y0, x0 + w, y0 + h, 52u, 66u, 90u, 0.85f);

    const int32_t peak_px = static_cast<int32_t>(std::round(peak * static_cast<float>(inner_w)));
    const int32_t rms_px = static_cast<int32_t>(std::round(rms * static_cast<float>(inner_w)));

    for (int32_t dx = 0; dx < peak_px; ++dx) {
        const float t = (inner_w > 1) ? (static_cast<float>(dx) / static_cast<float>(inner_w - 1)) : 0.0f;
        uint8_t cr = 46u, cg = 214u, cb = 132u;
        if (t >= 0.84f) {
            cr = 238u; cg = 72u; cb = 86u;
        } else if (t >= 0.58f) {
            cr = 246u; cg = 186u; cb = 48u;
        }
        const float alpha = (dx < rms_px) ? 0.96f : 0.45f;
        BlendRect(inner_x + dx, inner_y, inner_x + dx + 1, inner_y + inner_h, cr, cg, cb, alpha);
    }

    if (peak_px > 1) {
        const int32_t marker_x = inner_x + std::min(peak_px - 1, inner_w - 2);
        BlendRect(marker_x, inner_y, marker_x + 2, inner_y + inner_h, 240u, 245u, 255u, 0.90f);
    }
}

void DrawM3TelemetryOverlay(const AudioMixerState& audio, const ScriptStudioState& script) {
    if (g_width < 420 || g_height < 260) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;

    const int32_t x1 = g_width - 12;
    const int32_t x0 = std::max(12, g_width - 320);
    const int32_t card_w = x1 - x0;
    const int32_t y0 = top_h + 10;
    const int32_t y1_limit = g_height - bot_h - 10;
    const int32_t desired_h = 380;
    const int32_t y1 = std::min(y0 + desired_h, y1_limit);
    if (y1 - y0 < 120 || card_w < 180) return;

    // Dark-slate translucent card background + crisp 1px border.
    BlendRect(x0, y0, x1, y1, 13u, 18u, 28u, 0.88f);
    DrawRectBorder(x0, y0, x1, y1, 66u, 88u, 124u, 0.94f);

    // Header band.
    BlendRect(x0 + 1, y0 + 1, x1 - 1, y0 + 25, 22u, 31u, 48u, 0.96f);
    BlendRect(x0 + 1, y0 + 1, x0 + 5, y0 + 25, 56u, 189u, 248u, 1.0f);
    DrawText(x0 + 12, y0 + 9, "M3 STUDIO TELEMETRY", 1, 232u, 238u, 250u);
    DrawText(x1 - 58, y0 + 9, "DSP RACK", 1, 118u, 214u, 248u);
    BlendRect(x0 + 1, y0 + 25, x1 - 1, y0 + 26, 54u, 72u, 102u, 0.90f);

    const int32_t lx = x0 + 12;
    const int32_t rx = x1 - 12;
    int32_t cy = y0 + 34;
    char buf[96];

    auto draw_divider = [&]() {
        if (cy + 4 < y1) {
            BlendRect(lx, cy, rx, cy + 1, 46u, 60u, 84u, 0.85f);
            cy += 8;
        }
    };

    auto preset_name = [](uint8_t preset) -> const char* {
        switch (preset) {
            case 1u: return "HALL";
            case 2u: return "LOFI";
            case 3u: return "UWTR";
            default: return "FLAT";
        }
    };

    // 1. AUDIO MIXER + DSP RACK
    DrawText(lx, cy, "AUDIO MIXER", 1, 96u, 214u, 248u);
    const char* pstr = preset_name(audio.dsp_preset);
    BlendRect(rx - 40, cy - 2, rx, cy + 9, 24u, 52u, 74u, 0.95f);
    DrawRectBorder(rx - 40, cy - 2, rx, cy + 9, 64u, 152u, 198u, 0.90f);
    DrawText(rx - 32, cy, pstr, 1, 176u, 236u, 255u);
    cy += 15;

    const float lufs = std::isfinite(audio.integrated_lufs) ? audio.integrated_lufs : -99.9f;
    const float dbtp = std::isfinite(audio.true_peak_dbtp) ? audio.true_peak_dbtp : -99.9f;
    std::snprintf(buf, sizeof(buf), "VOICES:%-2u   LUFS:%5.1f  DBTP:%5.1f",
                  audio.active_voices, static_cast<double>(lufs), static_cast<double>(dbtp));
    DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
    cy += 15;

    static const char* kBusNames[4] = { "MST", "SFX", "MUS", "UI " };
    const int32_t bar_x = lx + 44;
    const int32_t bar_w = std::max(80, rx - bar_x - 42);
    for (uint32_t bi = 0u; bi < 4u && cy + 12 < y1; ++bi) {
        const bool muted = ((audio.bus_mute_mask & (1u << bi)) != 0u);
        const bool solo = ((audio.bus_solo_mask & (1u << bi)) != 0u);
        const float pk = std::isfinite(audio.bus_peak[bi]) ? std::clamp(audio.bus_peak[bi], 0.0f, 1.0f) : 0.0f;
        const float rm = std::isfinite(audio.bus_rms[bi]) ? std::clamp(audio.bus_rms[bi], 0.0f, pk) : 0.0f;

        DrawText(lx, cy + 1, kBusNames[bi], 1, muted ? 128u : 210u, muted ? 136u : 220u, muted ? 152u : 238u);
        if (muted) {
            DrawText(lx + 24, cy + 1, "M", 1, 240u, 92u, 98u);
        } else if (solo) {
            DrawText(lx + 24, cy + 1, "S", 1, 248u, 198u, 64u);
        }
        DrawMeterBar(bar_x, cy, bar_w, 10, pk, rm);
        std::snprintf(buf, sizeof(buf), "%3.0f%%", static_cast<double>(pk * 100.0f));
        DrawText(bar_x + bar_w + 8, cy + 1, buf, 1, 178u, 192u, 214u);
        cy += 15;
    }

    cy += 3;
    const float eq_l = std::isfinite(audio.eq_low_db) ? audio.eq_low_db : 0.0f;
    const float eq_m = std::isfinite(audio.eq_mid_db) ? audio.eq_mid_db : 0.0f;
    const float eq_h = std::isfinite(audio.eq_high_db) ? audio.eq_high_db : 0.0f;
    std::snprintf(buf, sizeof(buf), "EQ  L:%+4.1f  M:%+4.1f  H:%+4.1f DB",
                  static_cast<double>(eq_l), static_cast<double>(eq_m), static_cast<double>(eq_h));
    DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
    cy += 14;

    const float lpf_hz = std::isfinite(audio.lpf_cutoff_hz) ? audio.lpf_cutoff_hz : 20000.0f;
    const float rev_pct = std::isfinite(audio.reverb_wet) ? (std::clamp(audio.reverb_wet, 0.0f, 1.0f) * 100.0f) : 0.0f;
    std::snprintf(buf, sizeof(buf), "LPF:%5.0f HZ   REV:%3.0f%%   CAP:%u",
                  static_cast<double>(lpf_hz), static_cast<double>(rev_pct), audio.captured_frames);
    DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
    cy += 14;
    draw_divider();

    // 2. BLUEPRINTS
    if (cy + 42 < y1) {
        DrawText(lx, cy, "BLUEPRINTS", 1, 148u, 212u, 134u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "NODES:%-4u  OPS:%-4u",
                      script.bp_node_count, script.bp_op_count);
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "STEPS:%-5u / %-5u BUDGET",
                      script.bp_last_steps, script.bp_step_budget);
        DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
        cy += 14;
        const float bp_ratio = (script.bp_step_budget > 0u)
            ? std::clamp(static_cast<float>(script.bp_last_steps) / static_cast<float>(script.bp_step_budget), 0.0f, 1.0f)
            : 0.0f;
        DrawMeterBar(lx, cy, rx - lx, 8, bp_ratio, bp_ratio);
        cy += 14;
        draw_divider();
    }

    // 3. LUA 5.1
    if (cy + 40 < y1) {
        DrawText(lx, cy, "LUA 5.1", 1, 196u, 152u, 248u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "SCRIPTS:%-3u  CALLS:%u",
                      script.lua_script_count, script.lua_last_steps);
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "RELOADS:%-3u  ERRS:%u",
                      script.lua_reload_count, script.lua_error_count);
        const bool lua_ok = (script.lua_error_count == 0u);
        DrawText(lx, cy, buf, 1, lua_ok ? 98u : 244u, lua_ok ? 222u : 92u, lua_ok ? 156u : 98u);
        cy += 14;
        draw_divider();
    }

    // 4. PLUGIN
    if (cy + 40 < y1) {
        DrawText(lx, cy, "PLUGIN", 1, 248u, 186u, 78u);
        char abi_buf[24];
        std::snprintf(abi_buf, sizeof(abi_buf), "ABI V%u", script.plugin_abi_version);
        DrawText(rx - static_cast<int32_t>(std::strlen(abi_buf)) * 6, cy, abi_buf, 1, 248u, 208u, 124u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "LOADED:%-3s   RELOADS:%u",
                      (script.plugin_loaded != 0u) ? "YES" : "NO",
                      script.plugin_reload_count);
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "SNAP:%u BYTES", script.plugin_snapshot_bytes);
        DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
        cy += 14;
        draw_divider();
    }

    // 5. PHYSICS
    if (cy + 34 < y1) {
        DrawText(lx, cy, "PHYSICS", 1, 86u, 224u, 196u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "3D BODIES:%-3u  CONTACTS:%u",
                      script.physics_body_count, script.physics_contact_count);
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "2D BODIES:%-3u", script.physics_2d_body_count);
        DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
    }
}

void DrawRectBorderThick(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t thickness,
                         uint8_t r, uint8_t g, uint8_t b, float alpha) {
    const int32_t t = std::clamp(thickness, 1, 4);
    for (int32_t i = 0; i < t; ++i) {
        if (x0 + i >= x1 - i || y0 + i >= y1 - i) break;
        DrawRectBorder(x0 + i, y0 + i, x1 - i, y1 - i, r, g, b, alpha);
    }
}

void DrawGameUiQuads() {
    if (g_ui_quads.empty() || g_width <= 0 || g_height <= 0) return;
    if (g_has_world_ui && g_world_ui.show_game_ui == 0u) return;

    for (const UiQuad2D& q : g_ui_quads) {
        if (!std::isfinite(q.x) || !std::isfinite(q.y) || !std::isfinite(q.w) || !std::isfinite(q.h) ||
            q.w <= 0.0f || q.h <= 0.0f || !std::isfinite(q.a) || q.a <= 0.002f) {
            continue;
        }
        const int32_t x0 = static_cast<int32_t>(std::floor(q.x));
        const int32_t y0 = static_cast<int32_t>(std::floor(q.y));
        const int32_t x1 = static_cast<int32_t>(std::ceil(q.x + q.w));
        const int32_t y1 = static_cast<int32_t>(std::ceil(q.y + q.h));
        if (x1 <= x0 || y1 <= y0) continue;

        const uint8_t cr = FloatToU8(std::isfinite(q.r) ? q.r : 0.1f);
        const uint8_t cg = FloatToU8(std::isfinite(q.g) ? q.g : 0.1f);
        const uint8_t cb = FloatToU8(std::isfinite(q.b) ? q.b : 0.15f);
        const float ca = Clamp01(q.a);
        const int32_t bpx = (std::isfinite(q.border_px) && q.border_px >= 0.5f)
            ? std::clamp(static_cast<int32_t>(std::round(q.border_px)), 1, 4)
            : 0;
        const uint8_t br = static_cast<uint8_t>(std::min(static_cast<int>(cr) + 52, 255));
        const uint8_t bg = static_cast<uint8_t>(std::min(static_cast<int>(cg) + 66, 255));
        const uint8_t bb = static_cast<uint8_t>(std::min(static_cast<int>(cb) + 88, 255));

        char lbl[25];
        CopyBoundedLabel(lbl, sizeof(lbl), q.label, sizeof(q.label));
        const int32_t h = y1 - y0;
        const int32_t ty = y0 + ((h >= 7) ? ((h - 7) / 2) : 0);

        if (q.kind == 0u) {
            BlendRect(x0, y0, x1, y1, cr, cg, cb, ca);
            if (bpx > 0) {
                DrawRectBorderThick(x0, y0, x1, y1, bpx, br, bg, bb, std::max(ca, 0.90f));
            }
            if (lbl[0] != '\0') {
                DrawText(x0 + 8, y0 + 6, lbl, 1, 224u, 234u, 248u);
            }
        } else if (q.kind == 1u) {
            BlendRect(x0, y0, x1, y1, 18u, 24u, 36u, 0.85f);
            BlendRect(x0, y0, x1, y1, cr, cg, cb, ca);
            if (h >= 6) {
                BlendRect(x0, y0, x1, y0 + 2, 255u, 255u, 255u, ca * 0.22f);
            }
            if (lbl[0] != '\0') {
                DrawText(x0 + 7, ty + 1, lbl, 1, 10u, 14u, 22u);
                DrawText(x0 + 6, ty, lbl, 1, 244u, 248u, 255u);
            }
        } else if (q.kind == 2u) {
            BlendRect(x0, y0, x1, y1, cr, cg, cb, ca);
            BlendRect(x0, y0, std::min(x0 + 3, x1), y1, br, bg, bb, std::max(ca, 0.95f));
            DrawRectBorderThick(x0, y0, x1, y1, std::max(bpx, 1), br, bg, bb, std::max(ca, 0.92f));
            if (lbl[0] != '\0') {
                DrawText(x0 + 10, ty + 1, lbl, 1, 10u, 14u, 22u);
                DrawText(x0 + 9, ty, lbl, 1, 236u, 244u, 255u);
            }
        } else if (q.kind == 3u && lbl[0] != '\0') {
            DrawText(x0 + 1, ty + 1, lbl, 1, 10u, 14u, 22u);
            DrawText(x0, ty, lbl, 1, cr, cg, cb);
        }
    }
}

void DrawM4WorldOverlay(const WorldStudioState& w) {
    if (g_width < 420 || g_height < 260) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;

    const int32_t x1 = g_width - 12;
    const int32_t x0 = std::max(12, g_width - 316);
    const int32_t card_w = x1 - x0;
    const int32_t y0 = top_h + 10;
    const int32_t y1_limit = g_height - bot_h - 10;
    const int32_t desired_h = 342;
    const int32_t y1 = std::min(y0 + desired_h, y1_limit);
    if (y1 - y0 < 120 || card_w < 180) return;

    // Dark-slate translucent card background + crisp 1px border.
    BlendRect(x0, y0, x1, y1, 13u, 18u, 28u, 0.88f);
    DrawRectBorder(x0, y0, x1, y1, 66u, 88u, 124u, 0.94f);

    // Header band.
    BlendRect(x0 + 1, y0 + 1, x1 - 1, y0 + 25, 22u, 31u, 48u, 0.96f);
    BlendRect(x0 + 1, y0 + 1, x0 + 5, y0 + 25, 56u, 189u, 248u, 1.0f);
    DrawText(x0 + 12, y0 + 9, "M4 OPEN-WORLD & AI", 1, 232u, 238u, 250u);
    DrawText(x1 - 42, y0 + 9, "WORLD", 1, 118u, 214u, 248u);
    BlendRect(x0 + 1, y0 + 25, x1 - 1, y0 + 26, 54u, 72u, 102u, 0.90f);

    const int32_t lx = x0 + 12;
    const int32_t rx = x1 - 12;
    int32_t cy = y0 + 34;
    char buf[96];

    auto draw_divider = [&]() {
        if (cy + 4 < y1) {
            BlendRect(lx, cy, rx, cy + 1, 46u, 60u, 84u, 0.85f);
            cy += 8;
        }
    };

    // 1. TERRAIN & WORLD
    DrawText(lx, cy, "TERRAIN & WORLD", 1, 96u, 214u, 248u);
    cy += 14;
    std::snprintf(buf, sizeof(buf), "RES:%uX%u  ERODE:%u",
                  w.terrain_res, w.terrain_res, w.erosion_iters);
    DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
    cy += 14;
    std::snprintf(buf, sizeof(buf), "VOXEL TRIS:%u  FOLIAGE:%u",
                  w.voxel_tris, w.foliage_count);
    DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
    cy += 14;
    std::snprintf(buf, sizeof(buf), "CELLS:%u/%u  SPLINE:%u",
                  w.loaded_cells, w.total_cells, w.spline_points);
    DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
    cy += 14;
    draw_divider();

    // 2. BLOOD FX
    if (cy + 42 < y1) {
        DrawText(lx, cy, "BLOOD FX", 1, 248u, 186u, 78u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "EMITTERS:%u  PARTICLES:%u",
                      w.particle_emitters, w.active_particles);
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "SIMD/CS  ACTIVE:%s",
                      (w.show_particles != 0u) ? "ON" : "OFF");
        DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
        cy += 14;
        draw_divider();
    }

    // 3. AI & NAVMESH
    if (cy + 56 < y1) {
        DrawText(lx, cy, "AI & NAVMESH", 1, 86u, 224u, 196u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "WALKABLE:%u  PATH PTS:%u",
                      w.nav_walkable_cells, w.nav_path_points);
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "CROWD:%u  BT TICKS:%u",
                      w.crowd_agents, w.ai_bt_ticks);
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "FSM:PROVED  NAV:%s",
                      (w.show_navmesh != 0u) ? "ON" : "OFF");
        DrawText(lx, cy, buf, 1, 148u, 212u, 134u);
        cy += 14;
        draw_divider();
    }

    // 4. RETAINED UI
    if (cy + 42 < y1) {
        DrawText(lx, cy, "RETAINED UI", 1, 196u, 152u, 248u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "NODES:%u  FMT:BUI.JSON", w.ui_node_count);
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "GAME HUD:%s",
                      (w.show_game_ui != 0u) ? "ON" : "OFF");
        DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
        cy += 14;
        draw_divider();
    }

    // 5. INPUT MAP
    if (cy + 34 < y1) {
        const bool clean = (w.input_conflict_count == 0u);
        DrawText(lx, cy, "INPUT MAP", 1, 96u, 214u, 248u);
        cy += 14;
        std::snprintf(buf, sizeof(buf), "ACTIONS:%u  CONFLICTS:%u",
                      w.input_action_count, w.input_conflict_count);
        DrawText(lx, cy, buf, 1, clean ? 98u : 244u, clean ? 222u : 92u, clean ? 156u : 98u);
        cy += 14;
        const float wind = std::isfinite(w.wind_strength) ? w.wind_strength : 0.0f;
        const float br = std::isfinite(w.brush_radius) ? w.brush_radius : 1.0f;
        std::snprintf(buf, sizeof(buf), "BRUSH:%u R=%.1f  WIND:%.2f",
                      static_cast<unsigned>(w.brush_mode),
                      static_cast<double>(br),
                      static_cast<double>(wind));
        DrawText(lx, cy, buf, 1, 168u, 182u, 206u);
    }
}

void DrawM5ProfilerOverlay(const ProfilerState& p, const std::vector<float>& history) {
    if (g_width < 420 || g_height < 260) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;

    const int32_t x1 = g_width - 12;
    const int32_t x0 = std::max(12, g_width - 396);
    const int32_t card_w = x1 - x0;
    const int32_t y0 = top_h + 10;
    const int32_t y1_limit = g_height - bot_h - 10;
    const int32_t desired_h = 316;
    const int32_t y1 = std::min(y0 + desired_h, y1_limit);
    if (y1 - y0 < 140 || card_w < 240) return;

    // Dark-slate translucent card background + crisp 1px border.
    BlendRect(x0, y0, x1, y1, 13u, 18u, 28u, 0.90f);
    DrawRectBorder(x0, y0, x1, y1, 66u, 88u, 124u, 0.95f);

    // Header band with ZERO-ALLOC / VIOL status badge.
    BlendRect(x0 + 1, y0 + 1, x1 - 1, y0 + 25, 22u, 31u, 48u, 0.96f);
    BlendRect(x0 + 1, y0 + 1, x0 + 5, y0 + 25, 56u, 189u, 248u, 1.0f);
    DrawText(x0 + 12, y0 + 9, "M5 FLAMEGRAPH PROFILER", 1, 232u, 238u, 250u);

    const bool zero_ok = (p.zero_alloc_violations == 0u);
    char badge_buf[24];
    if (zero_ok) {
        std::snprintf(badge_buf, sizeof(badge_buf), "ZERO-ALLOC OK");
    } else if (p.zero_alloc_violations <= 999999u) {
        std::snprintf(badge_buf, sizeof(badge_buf), "VIOL:%llu",
                      static_cast<unsigned long long>(p.zero_alloc_violations));
    } else {
        std::snprintf(badge_buf, sizeof(badge_buf), "VIOL:999K+");
    }
    const int32_t badge_w = static_cast<int32_t>(std::strlen(badge_buf)) * 6 + 12;
    const int32_t badge_x1 = x1 - 8;
    const int32_t badge_x0 = badge_x1 - badge_w;
    if (badge_x0 > x0 + 150) {
        BlendRect(badge_x0, y0 + 6, badge_x1, y0 + 19,
                  zero_ok ? 18u : 68u, zero_ok ? 60u : 46u, zero_ok ? 44u : 16u, 0.95f);
        DrawRectBorder(badge_x0, y0 + 6, badge_x1, y0 + 19,
                       zero_ok ? 64u : 248u, zero_ok ? 214u : 186u, zero_ok ? 146u : 78u, 0.95f);
        DrawText(badge_x0 + 6, y0 + 9, badge_buf, 1,
                 zero_ok ? 116u : 255u, zero_ok ? 242u : 210u, zero_ok ? 184u : 112u);
    }
    BlendRect(x0 + 1, y0 + 25, x1 - 1, y0 + 26, 54u, 72u, 102u, 0.90f);

    const int32_t lx = x0 + 12;
    const int32_t rx = x1 - 12;
    const int32_t inner_w = rx - lx;
    int32_t cy = y0 + 34;
    char buf[96];

    auto draw_divider = [&]() {
        if (cy + 4 < y1) {
            BlendRect(lx, cy, rx, cy + 1, 46u, 60u, 84u, 0.85f);
            cy += 8;
        }
    };

    // 1. 120-frame vertical sparkline bar chart with cyan 16.67 MS 60 FPS target line.
    const float cpu_ms = std::isfinite(p.cpu_frame_us) ? std::max(0.0f, p.cpu_frame_us * 0.001f) : 0.0f;
    const float gpu_ms = std::isfinite(p.gpu_frame_us) ? std::max(0.0f, p.gpu_frame_us * 0.001f) : 0.0f;
    DrawText(lx, cy, "FRAME HISTORY (120F)", 1, 96u, 214u, 248u);
    std::snprintf(buf, sizeof(buf), "CPU:%5.2f  GPU:%5.2f MS",
                  static_cast<double>(cpu_ms), static_cast<double>(gpu_ms));
    const int32_t cg_w = static_cast<int32_t>(std::strlen(buf)) * 6;
    if (rx - cg_w > lx + 126) {
        DrawText(rx - cg_w, cy, buf, 1, 178u, 196u, 222u);
    }
    cy += 13;

    const int32_t chart_h = 64;
    if (cy + chart_h + 10 < y1) {
        const int32_t chart_x = lx;
        const int32_t chart_y = cy;
        const int32_t chart_w = inner_w;
        BlendRect(chart_x, chart_y, chart_x + chart_w, chart_y + chart_h, 8u, 12u, 20u, 0.92f);
        DrawRectBorder(chart_x, chart_y, chart_x + chart_w, chart_y + chart_h, 48u, 64u, 90u, 0.92f);

        float fallback_hist[8] = {};
        const float* samples = nullptr;
        size_t n_samples = 0u;
        size_t slot_count = kMaxFrameHistory;
        if (!history.empty()) {
            samples = history.data();
            n_samples = std::min<size_t>(history.size(), kMaxFrameHistory);
            slot_count = kMaxFrameHistory;
        } else {
            for (size_t i = 0u; i < 8u; ++i) {
                fallback_hist[i] = p.history_ms[i];
            }
            samples = fallback_hist;
            n_samples = 8u;
            slot_count = 8u;
        }

        float peak_ms = 0.0f;
        for (size_t i = 0u; i < n_samples; ++i) {
            if (std::isfinite(samples[i]) && samples[i] > peak_ms) {
                peak_ms = samples[i];
            }
        }
        const bool zoomed_sub4 = (peak_ms < 4.0f);
        const float max_ms = zoomed_sub4
            ? std::max(peak_ms * 1.35f, 1.0f)
            : std::max(20.0f, peak_ms);

        const int32_t plot_w = chart_w - 2;
        const int32_t plot_h = chart_h - 4;
        const int32_t plot_bot = chart_y + chart_h - 1;
        const size_t offset = (slot_count > n_samples) ? (slot_count - n_samples) : 0u;
        for (size_t i = 0u; i < n_samples; ++i) {
            const float raw_ms = samples[i];
            const float ms = (std::isfinite(raw_ms) && raw_ms > 0.0f) ? raw_ms : 0.0f;
            if (ms <= 0.0f) continue;

            const size_t slot = offset + i;
            int32_t bx0 = chart_x + 1 + static_cast<int32_t>((slot * static_cast<size_t>(plot_w)) / slot_count);
            int32_t bx1 = chart_x + 1 + static_cast<int32_t>(((slot + 1u) * static_cast<size_t>(plot_w)) / slot_count);
            if (bx1 <= bx0) bx1 = bx0 + 1;
            if (bx1 - bx0 >= 3) bx1 -= 1;

            const float frac = std::clamp(ms / max_ms, 0.0f, 1.0f);
            const int32_t bar_h = std::max(1, static_cast<int32_t>(frac * static_cast<float>(plot_h)));

            uint8_t br = 52u, bg = 211u, bb = 153u;
            if (ms > 25.0f) {
                br = 240u; bg = 92u; bb = 98u;
            } else if (ms > 16.67f) {
                br = 248u; bg = 186u; bb = 78u;
            }
            BlendRect(bx0, plot_bot - bar_h, bx1, plot_bot, br, bg, bb, 0.90f);
        }

        if (zoomed_sub4) {
            char scale_buf[40];
            std::snprintf(scale_buf, sizeof(scale_buf), "%.1fMS PEAK | 16.67 BUDGET",
                          static_cast<double>(max_ms));
            const int32_t sl_w = static_cast<int32_t>(std::strlen(scale_buf)) * 6;
            const int32_t sl_x = chart_x + chart_w - sl_w - 4;
            const int32_t sl_y = chart_y + 3;
            if (sl_x > chart_x + 2) {
                BlendRect(sl_x - 2, sl_y - 1, chart_x + chart_w - 2, sl_y + 8, 8u, 12u, 20u, 0.85f);
                DrawText(sl_x, sl_y, scale_buf, 1, 116u, 242u, 184u);
            }
        } else {
            // Horizontal cyan 16.67 MS 60 FPS target line.
            const float target_frac = std::clamp(16.67f / max_ms, 0.0f, 1.0f);
            const int32_t ty = chart_y + chart_h - 2 - static_cast<int32_t>(target_frac * static_cast<float>(plot_h));
            for (int32_t dx = 1; dx < chart_w - 1; dx += 6) {
                const int32_t seg_end = std::min(chart_x + chart_w - 1, chart_x + dx + 4);
                BlendRect(chart_x + dx, ty, seg_end, ty + 1, 56u, 189u, 248u, 0.95f);
            }
            const int32_t lbl_y = (ty - 9 >= chart_y + 2) ? (ty - 9) : (ty + 2);
            const int32_t lbl_x = chart_x + chart_w - 53;
            BlendRect(lbl_x - 2, lbl_y - 1, chart_x + chart_w - 2, lbl_y + 8, 8u, 12u, 20u, 0.85f);
            DrawText(lbl_x, lbl_y, "16.67 MS", 1, 96u, 214u, 248u);
        }

        cy += chart_h + 8;
        draw_divider();
    }

    // 2. 8 color-coded horizontal Flamegraph span bars.
    static const char* kSpanNames[8] = { "PHYS", "AI", "FX", "AUD", "SCR", "EXT", "PBR", "POST" };
    static const uint8_t kSpanCol[8][3] = {
        {  56u, 189u, 248u }, // PHYS (cyan)
        {  86u, 224u, 196u }, // AI   (teal)
        { 248u, 186u,  78u }, // FX   (amber)
        { 148u, 212u, 134u }, // AUD  (lime)
        { 196u, 152u, 248u }, // SCR  (violet)
        { 248u, 146u, 178u }, // EXT  (rose)
        {  96u, 165u, 250u }, // PBR  (blue)
        { 251u, 146u,  60u }, // POST (orange)
    };

    float max_span_us = 1000.0f;
    for (int i = 0; i < 8; ++i) {
        if (std::isfinite(p.span_us[i]) && p.span_us[i] > max_span_us) {
            max_span_us = p.span_us[i];
        }
    }

    const int32_t bar_x = lx + 34;
    const int32_t badge_col_w = 34;
    const int32_t read_col_w = 56;
    const int32_t bar_w = std::max(60, rx - bar_x - read_col_w - badge_col_w - 8);
    const int32_t read_x = bar_x + bar_w + 6;
    const int32_t ab_x0 = rx - badge_col_w;

    for (int i = 0; i < 8 && cy + 16 < y1; ++i) {
        const float us = (std::isfinite(p.span_us[i]) && p.span_us[i] >= 0.0f) ? p.span_us[i] : 0.0f;
        const float frac = std::clamp(us / max_span_us, 0.0f, 1.0f);
        const int32_t fill_w = (us > 0.0f) ? std::max(2, static_cast<int32_t>(frac * static_cast<float>(bar_w))) : 0;

        DrawText(lx, cy + 3, kSpanNames[i], 1, kSpanCol[i][0], kSpanCol[i][1], kSpanCol[i][2]);
        BlendRect(bar_x, cy + 1, bar_x + bar_w, cy + 12, 20u, 27u, 40u, 0.94f);
        DrawRectBorder(bar_x, cy + 1, bar_x + bar_w, cy + 12, 46u, 58u, 80u, 0.85f);
        if (fill_w > 0) {
            BlendRect(bar_x + 1, cy + 2, std::min(bar_x + bar_w - 1, bar_x + 1 + fill_w), cy + 11,
                      kSpanCol[i][0], kSpanCol[i][1], kSpanCol[i][2], 0.92f);
        }

        if (us >= 10000.0f) {
            std::snprintf(buf, sizeof(buf), "%5.1fMS", static_cast<double>(us * 0.001f));
        } else {
            std::snprintf(buf, sizeof(buf), "%5.0fUS", static_cast<double>(us));
        }
        DrawText(read_x, cy + 3, buf, 1, 196u, 208u, 228u);

        const uint32_t allocs = p.span_allocs[i];
        const bool span_ok = (allocs == 0u);
        char abuf[16];
        if (span_ok) {
            std::snprintf(abuf, sizeof(abuf), "0A");
        } else if (allocs <= 99u) {
            std::snprintf(abuf, sizeof(abuf), "%uA", allocs);
        } else {
            std::snprintf(abuf, sizeof(abuf), "99+A");
        }
        BlendRect(ab_x0, cy + 1, rx, cy + 12,
                  span_ok ? 18u : 68u, span_ok ? 54u : 46u, span_ok ? 40u : 16u, 0.95f);
        DrawRectBorder(ab_x0, cy + 1, rx, cy + 12,
                       span_ok ? 64u : 248u, span_ok ? 214u : 186u, span_ok ? 146u : 78u, 0.92f);
        const int32_t ab_tw = static_cast<int32_t>(std::strlen(abuf)) * 6;
        DrawText(ab_x0 + (badge_col_w - ab_tw) / 2, cy + 3, abuf, 1,
                 span_ok ? 116u : 255u, span_ok ? 242u : 210u, span_ok ? 184u : 112u);

        cy += 17;
    }

    cy += 3;
    draw_divider();

    // 3. Footer telemetry: P50 / P95 / P99 MS + ALLOC/F | BYTES/F | COPIES/F.
    if (cy + 26 < y1) {
        const float p50 = std::isfinite(p.p50_frame_ms) ? p.p50_frame_ms : 0.0f;
        const float p95 = std::isfinite(p.p95_frame_ms) ? p.p95_frame_ms : 0.0f;
        const float p99 = std::isfinite(p.p99_frame_ms) ? p.p99_frame_ms : 0.0f;
        std::snprintf(buf, sizeof(buf), "P50:%5.2f  P95:%5.2f  P99:%5.2f MS",
                      static_cast<double>(p50), static_cast<double>(p95), static_cast<double>(p99));
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 14;

        const bool all_zero = (p.frame_heap_allocs == 0u) &&
                              (p.frame_heap_bytes == 0u) &&
                              (p.frame_buffer_copies == 0u);
        std::snprintf(buf, sizeof(buf), "ALLOC/F:%llu | BYTES/F:%llu | COPIES/F:%llu",
                      static_cast<unsigned long long>(p.frame_heap_allocs),
                      static_cast<unsigned long long>(p.frame_heap_bytes),
                      static_cast<unsigned long long>(p.frame_buffer_copies));
        if (static_cast<int32_t>(std::strlen(buf)) * 6 > inner_w) {
            std::snprintf(buf, sizeof(buf), "A:%llu | B:%llu | C:%llu",
                          static_cast<unsigned long long>(p.frame_heap_allocs),
                          static_cast<unsigned long long>(p.frame_heap_bytes),
                          static_cast<unsigned long long>(p.frame_buffer_copies));
        }
        DrawText(lx, cy, buf, 1,
                 all_zero ? 64u : 248u,
                 all_zero ? 214u : 186u,
                 all_zero ? 146u : 78u);
    }
}

void DrawM5ExportPakOverlay(const ExportPakState& e) {
    if (g_width < 420 || g_height < 260) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;

    const int32_t x1 = g_width - 12;
    const int32_t x0 = std::max(12, g_width - 364);
    const int32_t card_w = x1 - x0;
    const int32_t y0 = top_h + 10;
    const int32_t y1_limit = g_height - bot_h - 10;
    const int32_t desired_h = 202;
    const int32_t y1 = std::min(y0 + desired_h, y1_limit);
    if (y1 - y0 < 120 || card_w < 220) return;

    // Dark-slate translucent card background + crisp 1px border.
    BlendRect(x0, y0, x1, y1, 13u, 18u, 28u, 0.90f);
    DrawRectBorder(x0, y0, x1, y1, 66u, 88u, 124u, 0.95f);

    // Header band with CRC32 badge.
    BlendRect(x0 + 1, y0 + 1, x1 - 1, y0 + 25, 22u, 31u, 48u, 0.96f);
    BlendRect(x0 + 1, y0 + 1, x0 + 5, y0 + 25, 196u, 152u, 248u, 1.0f);
    DrawText(x0 + 12, y0 + 9, "EXPORT & .BPAK", 1, 232u, 238u, 250u);

    const bool crc_ok = (e.pak_crc_ok != 0u);
    const char* crc_lbl = crc_ok ? "CRC32:OK" : "CRC32:ERR";
    const int32_t badge_w = static_cast<int32_t>(std::strlen(crc_lbl)) * 6 + 12;
    const int32_t badge_x1 = x1 - 8;
    const int32_t badge_x0 = badge_x1 - badge_w;
    if (badge_x0 > x0 + 104) {
        BlendRect(badge_x0, y0 + 6, badge_x1, y0 + 19,
                  crc_ok ? 18u : 68u, crc_ok ? 60u : 22u, crc_ok ? 44u : 26u, 0.95f);
        DrawRectBorder(badge_x0, y0 + 6, badge_x1, y0 + 19,
                       crc_ok ? 64u : 244u, crc_ok ? 214u : 92u, crc_ok ? 146u : 98u, 0.95f);
        DrawText(badge_x0 + 6, y0 + 9, crc_lbl, 1,
                 crc_ok ? 116u : 255u, crc_ok ? 242u : 156u, crc_ok ? 184u : 162u);
    }
    BlendRect(x0 + 1, y0 + 25, x1 - 1, y0 + 26, 54u, 72u, 102u, 0.90f);

    const int32_t lx = x0 + 12;
    const int32_t rx = x1 - 12;
    const int32_t inner_w = rx - lx;
    int32_t cy = y0 + 34;
    char buf[128];

    auto draw_divider = [&]() {
        if (cy + 4 < y1) {
            BlendRect(lx, cy, rx, cy + 1, 46u, 60u, 84u, 0.85f);
            cy += 8;
        }
    };

    auto codec_name = [](uint8_t mode) -> const char* {
        switch (mode) {
            case 0u: return "STORE";
            case 1u: return "LZ4";
            case 2u: return "ZSTD";
            default: return "UNK";
        }
    };

    char bundle_name[49];
    CopyBoundedLabel(bundle_name, sizeof(bundle_name), e.last_bundle_name, sizeof(e.last_bundle_name));
    if (bundle_name[0] == '\0') {
        std::snprintf(bundle_name, sizeof(bundle_name), "NONE");
    }
    const int32_t max_name_chars = std::max(8, (inner_w / 6) - 7);
    if (static_cast<int32_t>(std::strlen(bundle_name)) > max_name_chars) {
        bundle_name[max_name_chars] = '\0';
    }
    std::snprintf(buf, sizeof(buf), "BUNDLE:%s", bundle_name);
    DrawText(lx, cy, buf, 1, 224u, 232u, 245u);
    cy += 15;

    std::snprintf(buf, sizeof(buf), "CODEC:%-5s  ENTRIES:%-4u  EXP:%u",
                  codec_name(e.codec_mode), e.pak_entry_count, e.export_count);
    DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
    cy += 15;

    const double raw_kb = static_cast<double>(e.pak_total_raw_bytes) / 1024.0;
    const double packed_kb = static_cast<double>(e.pak_total_packed_bytes) / 1024.0;
    const double ratio_pct = std::isfinite(e.compression_ratio)
        ? (static_cast<double>(e.compression_ratio) * 100.0)
        : 100.0;
    std::snprintf(buf, sizeof(buf), "%.1fKB -> %.1fKB (%.1f%%)", raw_kb, packed_kb, ratio_pct);
    DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
    cy += 15;

    const float export_ms = std::isfinite(e.last_export_ms) ? e.last_export_ms : 0.0f;
    std::snprintf(buf, sizeof(buf), "TIME:%.2f MS", static_cast<double>(export_ms));
    DrawText(lx, cy, buf, 1, 168u, 182u, 206u);

    const bool mmap_on = (e.pak_mmap_active != 0u);
    const char* mm_lbl = mmap_on ? "MMAP_RO:ZERO-COPY" : "BUFFER:COPY";
    const int32_t mm_w = static_cast<int32_t>(std::strlen(mm_lbl)) * 6 + 10;
    const int32_t mm_x0 = rx - mm_w;
    if (mm_x0 > lx + 86) {
        BlendRect(mm_x0, cy - 2, rx, cy + 9,
                  mmap_on ? 16u : 34u, mmap_on ? 54u : 40u, mmap_on ? 68u : 52u, 0.95f);
        DrawRectBorder(mm_x0, cy - 2, rx, cy + 9,
                       mmap_on ? 56u : 92u, mmap_on ? 189u : 104u, mmap_on ? 248u : 124u, 0.92f);
        DrawText(mm_x0 + 5, cy, mm_lbl, 1,
                 mmap_on ? 124u : 168u, mmap_on ? 228u : 178u, mmap_on ? 255u : 196u);
    }
    cy += 15;
    draw_divider();

    // 4 platform target rows.
    if (cy + 14 < y1) {
        DrawText(lx, cy, "EXPORT TARGETS", 1, 196u, 152u, 248u);
        cy += 14;
    }

    static const char* kTargetLabels[4] = {
        "WIN11 X64 DX12",
        "LINUX X64",
        "MACOS ARM64",
        "WASM32 WEBGPU",
    };
    const uint8_t ready_flags[4] = {
        e.win_ir_ready,
        e.linux_ready,
        e.mac_ir_ready,
        e.wasm_ir_ready,
    };

    for (int i = 0; i < 4 && cy + 16 < y1; ++i) {
        const bool is_sel = (static_cast<int>(e.target_platform) == i);
        const bool ready = (ready_flags[i] != 0u);
        if (is_sel) {
            BlendRect(lx - 2, cy - 1, rx + 2, cy + 12, 24u, 44u, 66u, 0.85f);
            DrawText(lx, cy + 2, ">", 1, 56u, 189u, 248u);
        }
        DrawText(lx + 10, cy + 2, kTargetLabels[i], 1,
                 is_sel ? 236u : 192u, is_sel ? 244u : 204u, is_sel ? 255u : 224u);

        const char* st_lbl = ready ? "READY" : "PENDING";
        const int32_t st_w = static_cast<int32_t>(std::strlen(st_lbl)) * 6 + 10;
        const int32_t st_x0 = rx - st_w;
        BlendRect(st_x0, cy, rx, cy + 11,
                  ready ? 18u : 38u, ready ? 58u : 42u, ready ? 42u : 54u, 0.95f);
        DrawRectBorder(st_x0, cy, rx, cy + 11,
                       ready ? 64u : 88u, ready ? 214u : 98u, ready ? 146u : 116u, 0.92f);
        DrawText(st_x0 + 5, cy + 2, st_lbl, 1,
                 ready ? 116u : 164u, ready ? 242u : 174u, ready ? 184u : 192u);
        cy += 17;
    }
}

void DrawM6NetCoDevOverlay(const NetCoDevState& n, const std::vector<CollaboratorBadge>& badges) {
    if (g_width < 420 || g_height < 260) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;

    const int32_t x1 = g_width - 12;
    const int32_t x0 = std::max(12, g_width - 396);
    const int32_t card_w = x1 - x0;
    const int32_t y0 = top_h + 10;
    const int32_t y1_limit = g_height - bot_h - 10;
    const int32_t desired_h = 318;
    const int32_t y1 = std::min(y0 + desired_h, y1_limit);
    if (y1 - y0 < 150 || card_w < 240) return;

    // Dark-slate translucent card background + crisp 1px border.
    BlendRect(x0, y0, x1, y1, 13u, 18u, 28u, 0.90f);
    DrawRectBorder(x0, y0, x1, y1, 66u, 88u, 124u, 0.95f);

    // Header band with CRDT PROVED badge.
    BlendRect(x0 + 1, y0 + 1, x1 - 1, y0 + 25, 22u, 31u, 48u, 0.96f);
    BlendRect(x0 + 1, y0 + 1, x0 + 5, y0 + 25, 56u, 189u, 248u, 1.0f);
    DrawText(x0 + 12, y0 + 9, "M6 NET & CO-DEV LAB", 1, 232u, 238u, 250u);

    const bool proved = (n.codev_proved != 0u);
    const char* badge_lbl = proved ? "CRDT PROVED" : "SYNCING";
    const int32_t badge_w = static_cast<int32_t>(std::strlen(badge_lbl)) * 6 + 12;
    const int32_t badge_x1 = x1 - 8;
    const int32_t badge_x0 = badge_x1 - badge_w;
    if (badge_x0 > x0 + 132) {
        BlendRect(badge_x0, y0 + 6, badge_x1, y0 + 19,
                  proved ? 18u : 68u, proved ? 60u : 46u, proved ? 44u : 16u, 0.95f);
        DrawRectBorder(badge_x0, y0 + 6, badge_x1, y0 + 19,
                       proved ? 64u : 248u, proved ? 214u : 186u, proved ? 146u : 78u, 0.95f);
        DrawText(badge_x0 + 6, y0 + 9, badge_lbl, 1,
                 proved ? 116u : 255u, proved ? 242u : 210u, proved ? 184u : 112u);
    }
    BlendRect(x0 + 1, y0 + 25, x1 - 1, y0 + 26, 54u, 72u, 102u, 0.90f);

    const int32_t lx = x0 + 12;
    const int32_t rx = x1 - 12;
    const int32_t inner_w = rx - lx;
    const int32_t max_chars = std::max(16, inner_w / 6);
    int32_t cy = y0 + 34;
    char buf[128];

    auto draw_divider = [&]() {
        if (cy + 4 < y1) {
            BlendRect(lx, cy, rx, cy + 1, 46u, 60u, 84u, 0.85f);
            cy += 8;
        }
    };

    auto draw_pill = [&](const char* lbl, int32_t py, bool good, bool cyan_accent) {
        const int32_t pw = static_cast<int32_t>(std::strlen(lbl)) * 6 + 10;
        const int32_t px0 = rx - pw;
        if (px0 <= lx + 120) return;
        const uint8_t br = good ? (cyan_accent ? 16u : 18u) : 68u;
        const uint8_t bg = good ? (cyan_accent ? 54u : 58u) : 46u;
        const uint8_t bb = good ? (cyan_accent ? 68u : 42u) : 16u;
        const uint8_t er = good ? (cyan_accent ? 56u : 64u) : 248u;
        const uint8_t eg = good ? (cyan_accent ? 189u : 214u) : 186u;
        const uint8_t eb = good ? (cyan_accent ? 248u : 146u) : 78u;
        const uint8_t tr = good ? (cyan_accent ? 124u : 116u) : 255u;
        const uint8_t tg = good ? (cyan_accent ? 228u : 242u) : 210u;
        const uint8_t tb = good ? (cyan_accent ? 255u : 184u) : 112u;
        BlendRect(px0, py - 2, rx, py + 9, br, bg, bb, 0.95f);
        DrawRectBorder(px0, py - 2, rx, py + 9, er, eg, eb, 0.92f);
        DrawText(px0 + 5, py, lbl, 1, tr, tg, tb);
    };

    // Section 1: BNET TRANSPORT
    if (cy + 52 < y1) {
        DrawText(lx, cy, "BNET TRANSPORT", 1, 96u, 214u, 248u);
        cy += 12;

        const float rtt = std::isfinite(n.rtt_ms) ? std::max(0.0f, n.rtt_ms) : 0.0f;
        const float rto = std::isfinite(n.rto_ms) ? std::max(0.0f, n.rto_ms) : 0.0f;
        const float loss = std::isfinite(n.packet_loss_pct) ? std::clamp(n.packet_loss_pct, 0.0f, 100.0f) : 0.0f;
        std::snprintf(buf, sizeof(buf), "RTT:%5.1fMS  RTO:%5.1fMS  LOSS:%4.1f%%",
                      static_cast<double>(rtt), static_cast<double>(rto), static_cast<double>(loss));
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 13;

        std::snprintf(buf, sizeof(buf), "TX:%llu  RX:%llu  DELTA:%uB",
                      static_cast<unsigned long long>(n.bnet_packets_sent),
                      static_cast<unsigned long long>(n.bnet_packets_recv),
                      n.delta_bytes_last);
        if (static_cast<int32_t>(std::strlen(buf)) > max_chars) {
            buf[max_chars] = '\0';
        }
        DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
        cy += 13;

        const bool is_relay = (n.relay_active != 0u);
        const char* nat_lbl = is_relay ? "RELAY" : "STUN";
        std::snprintf(buf, sizeof(buf), "NAT: %s  PORT:%u", nat_lbl, n.stun_mapped_port);
        DrawText(lx, cy, buf, 1, 168u, 182u, 206u);
        draw_pill(is_relay ? "RELAY ON" : "STUN OK", cy, !is_relay, true);
        cy += 13;
        draw_divider();
    }

    // Section 2: WAN SECURITY
    if (cy + 30 < y1) {
        DrawText(lx, cy, "WAN SECURITY", 1, 196u, 152u, 248u);
        cy += 12;

        const bool crypto_ok = (n.wan_crypto_ok != 0u);
        const bool replay_ok = (n.replay_window_ok != 0u);
        DrawText(lx, cy, crypto_ok ? "SHA256+HMAC+CHACHA20: OK" : "SHA256+HMAC+CHACHA20: WARN", 1,
                 crypto_ok ? 64u : 248u, crypto_ok ? 214u : 186u, crypto_ok ? 146u : 78u);
        draw_pill(replay_ok ? "REPLAY-64: OK" : "REPLAY-64: ERR", cy, replay_ok, false);
        cy += 14;
        draw_divider();
    }

    // Section 3: PREDICT & LAG COMP
    if (cy + 40 < y1) {
        DrawText(lx, cy, "PREDICT & LAG COMP", 1, 86u, 224u, 196u);
        cy += 12;

        const float rewind_ms = std::isfinite(n.lag_comp_rewind_ms) ? std::max(0.0f, n.lag_comp_rewind_ms) : 0.0f;
        std::snprintf(buf, sizeof(buf), "MISPREDICT:%-4u  REWIND:%4.1fMS  %uF RING",
                      n.prediction_mispredicts, static_cast<double>(rewind_ms), n.lag_comp_frames);
        if (static_cast<int32_t>(std::strlen(buf)) > max_chars) {
            buf[max_chars] = '\0';
        }
        DrawText(lx, cy, buf, 1, 196u, 208u, 228u);
        cy += 13;

        std::snprintf(buf, sizeof(buf), "MULTI-PIE: %u CLIENTS", n.multi_pie_clients);
        DrawText(lx, cy, buf, 1, 178u, 196u, 222u);
        const bool mpie_on = (n.multi_pie_active != 0u);
        draw_pill(mpie_on ? "ON" : "OFF", cy, mpie_on, true);
        cy += 13;
        draw_divider();
    }

    // Section 4: CO-DEV COLLABORATORS
    if (cy + 36 < y1) {
        DrawText(lx, cy, "CO-DEV COLLABORATORS", 1, 248u, 186u, 78u);
        std::snprintf(buf, sizeof(buf), "PEERS:%u", n.peer_count);
        const int32_t pw = static_cast<int32_t>(std::strlen(buf)) * 6;
        if (rx - pw > lx + 132) {
            DrawText(rx - pw, cy, buf, 1, 178u, 196u, 222u);
        }
        cy += 12;

        std::snprintf(buf, sizeof(buf), "LAMPORT:%llu  LOCKS:%u  3D PINS:%u",
                      static_cast<unsigned long long>(n.lamport_clock),
                      n.active_soft_locks,
                      n.pin_count);
        if (static_cast<int32_t>(std::strlen(buf)) > max_chars) {
            buf[max_chars] = '\0';
        }
        DrawText(lx, cy, buf, 1, 168u, 182u, 206u);
        cy += 13;

        int32_t shown = 0;
        const int32_t max_peer_rows = 4;
        const int32_t chat_reserve = 38;
        for (size_t i = 0u; i < badges.size() && shown < max_peer_rows && cy + 14 + chat_reserve < y1; ++i) {
            const CollaboratorBadge& b = badges[i];
            if (b.active == 0u) continue;
            const uint8_t pr = FloatToU8(std::isfinite(b.color_r) ? Clamp01(b.color_r) : 0.4f);
            const uint8_t pg = FloatToU8(std::isfinite(b.color_g) ? Clamp01(b.color_g) : 0.8f);
            const uint8_t pb = FloatToU8(std::isfinite(b.color_b) ? Clamp01(b.color_b) : 1.0f);
            BlendRect(lx, cy, lx + 8, cy + 8, pr, pg, pb, 1.0f);
            DrawRectBorder(lx, cy, lx + 8, cy + 8, 224u, 232u, 245u, 0.70f);

            char peer_name[25];
            CopyBoundedLabel(peer_name, sizeof(peer_name), b.name, sizeof(b.name));
            if (peer_name[0] == '\0') {
                std::snprintf(peer_name, sizeof(peer_name), "PEER_%u", b.peer_id);
            }
            if (std::strlen(peer_name) > 20u) {
                peer_name[20] = '\0';
            }
            DrawText(lx + 13, cy + 1, peer_name, 1, 224u, 232u, 245u);

            const bool locked = (b.locked_entity_id != 0u && b.locked_entity_id != kNoEntityId);
            if (locked) {
                std::snprintf(buf, sizeof(buf), "LOCK:#%u", b.locked_entity_id);
            } else {
                std::snprintf(buf, sizeof(buf), "FREE");
            }
            const int32_t lw = static_cast<int32_t>(std::strlen(buf)) * 6;
            DrawText(rx - lw, cy + 1, buf, 1,
                     locked ? 248u : 132u, locked ? 186u : 148u, locked ? 78u : 172u);
            cy += 13;
            shown++;
        }
        if (shown == 0 && cy + 14 + chat_reserve < y1) {
            DrawText(lx, cy + 1, "(NO ACTIVE COLLABORATORS)", 1, 132u, 148u, 172u);
            cy += 13;
        }
        cy += 2;
        draw_divider();
    }

    // Section 5: TEAM CHAT
    if (cy + 24 < y1) {
        DrawText(lx, cy, "TEAM CHAT", 1, 248u, 146u, 178u);
        std::snprintf(buf, sizeof(buf), "MSGS:%u", n.chat_count);
        const int32_t mw = static_cast<int32_t>(std::strlen(buf)) * 6;
        if (rx - mw > lx + 80) {
            DrawText(rx - mw, cy, buf, 1, 168u, 182u, 206u);
        }
        cy += 12;

        char chat_buf[49];
        CopyBoundedLabel(chat_buf, sizeof(chat_buf), n.last_chat_msg, sizeof(n.last_chat_msg));
        if (chat_buf[0] == '\0') {
            std::snprintf(chat_buf, sizeof(chat_buf), "(NO MESSAGES)");
        }
        if (static_cast<int32_t>(std::strlen(chat_buf)) > max_chars) {
            chat_buf[max_chars] = '\0';
        }
        BlendRect(lx - 2, cy - 2, rx + 2, cy + 10, 8u, 12u, 20u, 0.85f);
        DrawRectBorder(lx - 2, cy - 2, rx + 2, cy + 10, 48u, 64u, 90u, 0.85f);
        DrawText(lx + 2, cy + 1, chat_buf, 1, 224u, 232u, 245u);
    }
}

void DrawM6QuickGuideOverlay() {
    if (g_width < 420 || g_height < 260) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;

    // Subtle translucent backdrop inside the studio viewport chrome.
    BlendRect(0, top_h + 1, g_width, g_height - bot_h - 1, 6u, 10u, 16u, 0.56f);

    const int32_t avail_w = g_width - 24;
    const int32_t avail_h = g_height - top_h - bot_h - 20;
    const int32_t card_w = std::min<int32_t>(760, avail_w);
    const int32_t card_h = std::min<int32_t>(440, avail_h);
    if (card_w < 380 || card_h < 220) return;

    const int32_t x0 = (g_width - card_w) / 2;
    const int32_t y0 = top_h + 10 + (avail_h - card_h) / 2;
    const int32_t x1 = x0 + card_w;
    const int32_t y1 = y0 + card_h;

    // Modal card background + outer border + cyan top accent stripe.
    BlendRect(x0, y0, x1, y1, 13u, 18u, 28u, 0.95f);
    DrawRectBorder(x0, y0, x1, y1, 68u, 94u, 132u, 0.98f);
    BlendRect(x0 + 1, y0 + 1, x1 - 1, y0 + 4, 56u, 189u, 248u, 1.0f);

    // Header band.
    BlendRect(x0 + 1, y0 + 4, x1 - 1, y0 + 31, 22u, 31u, 48u, 0.98f);
    BlendRect(x0 + 1, y0 + 31, x1 - 1, y0 + 32, 54u, 72u, 102u, 0.95f);
    DrawText(x0 + 16, y0 + 14, "F1 QUICK START GUIDE - BLOOD ENGINE STUDIO", 1, 232u, 238u, 250u);

    const char* ver_lbl = "V0.0.26 | ESC/F1 CLOSE";
    const int32_t vb_w = static_cast<int32_t>(std::strlen(ver_lbl)) * 6 + 14;
    const int32_t vb_x1 = x1 - 12;
    const int32_t vb_x0 = vb_x1 - vb_w;
    if (vb_x0 > x0 + 276) {
        BlendRect(vb_x0, y0 + 10, vb_x1, y0 + 25, 16u, 54u, 68u, 0.95f);
        DrawRectBorder(vb_x0, y0 + 10, vb_x1, y0 + 25, 56u, 189u, 248u, 0.95f);
        DrawText(vb_x0 + 7, y0 + 14, ver_lbl, 1, 124u, 228u, 255u);
    }

    struct GuideCard {
        const char* title;
        const char* line1;
        const char* line2;
        const char* line3;
        uint8_t r;
        uint8_t g;
        uint8_t b;
    };

    static const GuideCard kCols[2][3] = {
        {
            {
                "VIEWPORT & GIZMOS",
                "- RMB+WASD FLY CAMERA",
                "- Q/W/E/R TRANSFORM GIZMOS",
                "- F FOCUS   LMB ENTITY PICK",
                56u, 189u, 248u,
            },
            {
                "PLAY-IN-EDITOR & PHYSICS",
                "- CTRL+P PIE   MULTI-PIE",
                "- 0-ALLOC SOA + SIMD CORE",
                "- BVH / GJK-EPA / PGS SOLVER",
                64u, 214u, 146u,
            },
            {
                "WORLD, AI & RETAINED UI",
                "- 1-4 TERRAIN SCULPT BRUSHES",
                "- NAVMESH A* + FUNNEL PATH",
                "- FSM PROVED (VERIFY)",
                86u, 224u, 196u,
            },
        },
        {
            {
                "AUDIO DSP & SCRIPTING",
                "- 4-BUS DSP RACK + LUFS",
                "- BLUEPRINTS BYTECODE VM",
                "- LUA 5.1 + HOT DYLIB",
                248u, 186u, 78u,
            },
            {
                "PROFILER & .BPAK EXPORT",
                "- 120F CPU/GPU FLAMEGRAPH",
                "- 0 ALLOC/F PROOF HUD",
                "- WIN / LIN / MAC / WASM32",
                196u, 152u, 248u,
            },
            {
                "MULTIPLAYER & LIVE CO-DEV",
                "- BNET + CHACHA20 / HMAC",
                "- STUN + NAT + RELAY",
                "- LWW CRDT + SOFT LOCKS",
                248u, 146u, 178u,
            },
        },
    };

    const int32_t pad_x = 16;
    const int32_t col_gap = 14;
    const int32_t row_gap = 12;
    const int32_t footer_h = 28;
    const int32_t gy0 = y0 + 44;
    const int32_t gy1 = y1 - footer_h - 10;
    const int32_t col_w = (card_w - pad_x * 2 - col_gap) / 2;
    const int32_t sub_h = (gy1 - gy0 - row_gap * 2) / 3;

    if (col_w >= 160 && sub_h >= 62) {
        for (int col = 0; col < 2; ++col) {
            const int32_t cx0 = x0 + pad_x + col * (col_w + col_gap);
            const int32_t cx1 = cx0 + col_w;
            for (int row = 0; row < 3; ++row) {
                const GuideCard& c = kCols[col][row];
                const int32_t ry0 = gy0 + row * (sub_h + row_gap);
                const int32_t ry1 = ry0 + sub_h;

                BlendRect(cx0, ry0, cx1, ry1, 18u, 25u, 38u, 0.96f);
                DrawRectBorder(cx0, ry0, cx1, ry1, 48u, 66u, 96u, 0.94f);
                BlendRect(cx0 + 1, ry0 + 1, cx0 + 4, ry1 - 1, c.r, c.g, c.b, 1.0f);
                BlendRect(cx0 + 4, ry0 + 1, cx1 - 1, ry0 + 23, 24u, 34u, 52u, 0.96f);
                BlendRect(cx0 + 4, ry0 + 23, cx1 - 1, ry0 + 24, 44u, 60u, 86u, 0.90f);
                DrawText(cx0 + 12, ry0 + 8, c.title, 1, c.r, c.g, c.b);

                const int32_t body_h = ry1 - (ry0 + 24);
                const int32_t step_y = std::max(13, std::min(22, (body_h - 14) / 3));
                const int32_t start_y = ry0 + 24 + std::max(6, (body_h - (step_y * 2 + 7)) / 2);
                DrawText(cx0 + 12, start_y, c.line1, 1, 214u, 224u, 240u);
                DrawText(cx0 + 12, start_y + step_y, c.line2, 1, 192u, 206u, 226u);
                DrawText(cx0 + 12, start_y + step_y * 2, c.line3, 1, 174u, 190u, 214u);
            }
        }
    }

    // Footer bar listing CLI flags.
    const int32_t fy0 = y1 - footer_h;
    BlendRect(x0 + 1, fy0, x1 - 1, y1 - 1, 18u, 25u, 38u, 0.98f);
    BlendRect(x0 + 1, fy0, x1 - 1, fy0 + 1, 54u, 72u, 102u, 0.95f);
    const char* footer_full = "CLI: --NET-OVERLAY --QUICK-GUIDE --PROFILER-OVERLAY --EXPORT-OVERLAY --WORLD-QA --NET-QA";
    const char* footer_short = "--NET-OVERLAY --QUICK-GUIDE --PROFILER-OVERLAY --WORLD-QA --NET-QA";
    const int32_t full_w = static_cast<int32_t>(std::strlen(footer_full)) * 6;
    const char* footer_txt = (full_w + 24 <= card_w) ? footer_full : footer_short;
    const int32_t ft_w = static_cast<int32_t>(std::strlen(footer_txt)) * 6;
    DrawText(x0 + std::max(10, (card_w - ft_w) / 2), fy0 + 11, footer_txt, 1, 148u, 184u, 218u);
}

void DrawTextClipped(int32_t x, int32_t y, const char* text, int32_t max_chars,
                     int32_t scale, uint8_t r, uint8_t g, uint8_t b) {
    if (!text || max_chars <= 0 || scale <= 0) return;
    char clipped[128];
    const size_t limit = std::min<size_t>(static_cast<size_t>(max_chars), sizeof(clipped) - 1u);
    size_t i = 0u;
    for (; i < limit && text[i] != '\0'; ++i) {
        clipped[i] = text[i];
    }
    clipped[i] = '\0';
    DrawText(x, y, clipped, scale, r, g, b);
}

void DrawM7BloodHubOverlay(const HubSdkState& h, const std::vector<ExtensionInfo>& exts) {
    (void)exts;
    if (g_width < 420 || g_height < 260) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;

    // Dimmed backdrop inside the studio viewport chrome.
    BlendRect(0, top_h + 1, g_width, g_height - bot_h - 1, 6u, 10u, 16u, 0.68f);

    const int32_t avail_w = g_width - 24;
    const int32_t avail_h = g_height - top_h - bot_h - 20;
    const int32_t card_w = std::min<int32_t>(1140, avail_w);
    const int32_t card_h = std::min<int32_t>(610, avail_h);
    if (card_w < 380 || card_h < 220) return;

    const int32_t x0 = (g_width - card_w) / 2;
    const int32_t y0 = top_h + 10 + (avail_h - card_h) / 2;
    const int32_t x1 = x0 + card_w;
    const int32_t y1 = y0 + card_h;

    // Dark-slate launcher surface + crisp border.
    BlendRect(x0, y0, x1, y1, 13u, 18u, 28u, 0.96f);
    DrawRectBorder(x0, y0, x1, y1, 68u, 94u, 132u, 0.98f);

    // Crimson-to-cyan top accent stripe (32 horizontal segments).
    constexpr int32_t kStripeSegs = 32;
    const int32_t stripe_w = (x1 - 1) - (x0 + 1);
    for (int32_t s = 0; s < kStripeSegs; ++s) {
        const int32_t sx0 = x0 + 1 + (stripe_w * s) / kStripeSegs;
        const int32_t sx1 = x0 + 1 + (stripe_w * (s + 1)) / kStripeSegs;
        const float t = static_cast<float>(s) / static_cast<float>(kStripeSegs - 1);
        const uint8_t cr = static_cast<uint8_t>(214.0f + (56.0f - 214.0f) * t + 0.5f);
        const uint8_t cg = static_cast<uint8_t>(56.0f + (189.0f - 56.0f) * t + 0.5f);
        const uint8_t cb = static_cast<uint8_t>(82.0f + (248.0f - 82.0f) * t + 0.5f);
        BlendRect(sx0, y0 + 1, sx1, y0 + 5, cr, cg, cb, 1.0f);
    }

    // Header band.
    const int32_t header_y0 = y0 + 5;
    const int32_t header_h = 38;
    const int32_t header_y1 = header_y0 + header_h;
    BlendRect(x0 + 1, header_y0, x1 - 1, header_y1, 20u, 28u, 44u, 0.98f);
    BlendRect(x0 + 1, header_y1, x1 - 1, header_y1 + 1, 54u, 72u, 102u, 0.95f);

    const char* title_txt = "BLOOD HUB V1.0 - PROJECT LAUNCHER & STARTER KITS";
    const int32_t title_scale = (card_w >= 920) ? 2 : 1;
    const int32_t title_x = x0 + 18;
    const int32_t title_y = header_y0 + (header_h - 7 * title_scale) / 2;
    const int32_t title_end_x = title_x + static_cast<int32_t>(std::strlen(title_txt)) * 6 * title_scale;
    const int32_t title_max_chars = std::max(16, (card_w - 36) / (6 * title_scale));
    DrawTextClipped(title_x, title_y, title_txt, title_max_chars, title_scale, 232u, 238u, 250u);

    const char* ver_pill = "BLOOD 0.0.26 | 25 PKGS | 0 ALLOC/F";
    const int32_t vp_w = static_cast<int32_t>(std::strlen(ver_pill)) * 6 + 16;
    const int32_t vp_x1 = x1 - 14;
    const int32_t vp_x0 = vp_x1 - vp_w;
    if (vp_x0 > title_end_x + 16) {
        const int32_t vp_y0 = header_y0 + (header_h - 17) / 2;
        BlendRect(vp_x0, vp_y0, vp_x1, vp_y0 + 17, 16u, 48u, 66u, 0.96f);
        DrawRectBorder(vp_x0, vp_y0, vp_x1, vp_y0 + 17, 56u, 189u, 248u, 0.96f);
        DrawText(vp_x0 + 8, vp_y0 + 5, ver_pill, 1, 124u, 228u, 255u);
    }

    // Footer status bar inside modal.
    const int32_t footer_h = 30;
    const int32_t fy0 = y1 - footer_h;
    BlendRect(x0 + 1, fy0, x1 - 1, y1 - 1, 18u, 25u, 38u, 0.98f);
    BlendRect(x0 + 1, fy0, x1 - 1, fy0 + 1, 54u, 72u, 102u, 0.95f);

    // Left sidebar.
    const int32_t side_w = (card_w >= 760) ? 210 : 156;
    const int32_t sx0 = x0 + 1;
    const int32_t sx1 = x0 + side_w;
    const int32_t sy0 = header_y1 + 1;
    const int32_t sy1 = fy0;
    BlendRect(sx0, sy0, sx1, sy1, 16u, 22u, 34u, 0.98f);
    BlendRect(sx1, sy0, sx1 + 1, sy1, 48u, 66u, 94u, 0.95f);

    // Match hub_tab ABI values from types.blood: 0=PROJECTS, 1=STARTER KITS, 2=INSTALLS, 3=EXTENSIONS.
    static const char* kHubTabs[4] = {
        "PROJECTS",
        "STARTER KITS",
        "INSTALLS",
        "EXTENSIONS",
    };
    int32_t scy = sy0 + 14;
    for (int t = 0; t < 4 && scy + 30 < sy1; ++t) {
        const bool is_active_tab = (h.hub_tab == static_cast<uint8_t>(t));
        const int32_t tx0 = sx0 + 10;
        const int32_t tx1 = sx1 - 10;
        if (is_active_tab) {
            BlendRect(tx0, scy, tx1, scy + 28, 22u, 46u, 70u, 0.98f);
            DrawRectBorder(tx0, scy, tx1, scy + 28, 56u, 189u, 248u, 0.88f);
            BlendRect(tx0, scy, tx0 + 3, scy + 28, 56u, 189u, 248u, 1.0f);
            DrawText(tx0 + 12, scy + 11, kHubTabs[t], 1, 232u, 242u, 255u);
        } else {
            BlendRect(tx0, scy, tx1, scy + 28, 20u, 27u, 42u, 0.72f);
            DrawRectBorder(tx0, scy, tx1, scy + 28, 40u, 54u, 78u, 0.68f);
            DrawText(tx0 + 12, scy + 11, kHubTabs[t], 1, 156u, 174u, 200u);
        }
        scy += 34;
    }

    const int32_t slx = sx0 + 12;
    const int32_t srx = sx1 - 12;
    const int32_t side_max_chars = std::max(12, (srx - slx) / 6);
    char sbuf[96];

    if (scy + 8 < sy1) {
        scy += 4;
        BlendRect(slx, scy, srx, scy + 1, 46u, 60u, 84u, 0.85f);
        scy += 12;
    }

    const uint32_t disp_kits = (h.kit_count > 0u) ? h.kit_count : 5u;
    if (scy + 14 < sy1) {
        std::snprintf(sbuf, sizeof(sbuf), "PROJECTS: %u", h.project_count);
        DrawTextClipped(slx, scy, sbuf, side_max_chars, 1, 196u, 210u, 232u);
        scy += 16;
    }
    if (scy + 14 < sy1) {
        std::snprintf(sbuf, sizeof(sbuf), "KITS: %u", disp_kits);
        DrawTextClipped(slx, scy, sbuf, side_max_chars, 1, 124u, 228u, 255u);
        scy += 16;
    }
    if (scy + 14 < sy1) {
        std::snprintf(sbuf, sizeof(sbuf), "EXTS: %u/%u", h.ext_enabled, h.ext_total);
        DrawTextClipped(slx, scy, sbuf, side_max_chars, 1,
                        (h.ext_enabled > 0u) ? 116u : 174u,
                        (h.ext_enabled > 0u) ? 242u : 188u,
                        (h.ext_enabled > 0u) ? 184u : 210u);
        scy += 16;
    }
    if (scy + 14 < sy1) {
        std::snprintf(sbuf, sizeof(sbuf), "INSTALLS: %u", h.install_count);
        DrawTextClipped(slx, scy, sbuf, side_max_chars, 1, 168u, 184u, 208u);
        scy += 18;
    }

    auto draw_wrapped = [&](const char* txt, int32_t max_lines, uint8_t r, uint8_t g, uint8_t b) {
        size_t pos = 0u;
        const size_t len = std::strlen(txt);
        const size_t step = static_cast<size_t>(side_max_chars);
        for (int32_t line = 0; line < max_lines && pos < len && scy + 12 < sy1; ++line) {
            DrawTextClipped(slx, scy, txt + pos, side_max_chars, 1, r, g, b);
            pos += step;
            scy += 12;
        }
    };

    if (scy + 28 < sy1) {
        BlendRect(slx, scy, srx, scy + 1, 46u, 60u, 84u, 0.85f);
        scy += 12;
        DrawText(slx, scy, "INSTALL:", 1, 96u, 214u, 248u);
        scy += 13;
        char inst_buf[33];
        CopyBoundedLabel(inst_buf, sizeof(inst_buf), h.install_summary, sizeof(h.install_summary));
        if (inst_buf[0] == '\0') {
            std::snprintf(inst_buf, sizeof(inst_buf), "BLOOD 0.0.26 READY");
        }
        draw_wrapped(inst_buf, 2, 188u, 202u, 224u);
    }

    char status_buf[33];
    CopyBoundedLabel(status_buf, sizeof(status_buf), h.last_status_msg, sizeof(h.last_status_msg));
    if (status_buf[0] != '\0' && scy + 34 < sy1) {
        scy += 6;
        BlendRect(slx, scy, srx, scy + 1, 46u, 60u, 84u, 0.85f);
        scy += 12;
        DrawText(slx, scy, "STATUS:", 1, 116u, 242u, 184u);
        scy += 13;
        draw_wrapped(status_buf, 2, 174u, 192u, 216u);
    }

    // Main right area: heading row + 2x2 grid of 4 Starter Kit cards.
    const int32_t mx0 = sx1 + 18;
    const int32_t mx1 = x1 - 18;
    const int32_t main_w = mx1 - mx0;

    static const char* kActiveKitNames[6] = {
        "NONE",
        "FPS ARENA",
        "THIRD-PERSON",
        "2D PLATFORMER",
        "TOP-DOWN RPG",
        "BLANK PROJECT",
    };
    const uint8_t active_idx = (h.active_starter_kit <= 5u) ? h.active_starter_kit : 0u;
    DrawText(mx0, sy0 + 14, "TEMPLATES (5 READY)", 1, 148u, 184u, 218u);
    char active_buf[48];
    std::snprintf(active_buf, sizeof(active_buf), "ACTIVE: %s", kActiveKitNames[active_idx]);
    const int32_t ab_w = static_cast<int32_t>(std::strlen(active_buf)) * 6;
    if (mx1 - ab_w > mx0 + 160) {
        DrawText(mx1 - ab_w, sy0 + 14, active_buf, 1,
                 (active_idx > 0u) ? 116u : 148u,
                 (active_idx > 0u) ? 242u : 168u,
                 (active_idx > 0u) ? 184u : 194u);
    }

    // Blank Project full-width quick-start banner above the 2x2 genre Starter Kits grid.
    const int32_t blank_y0 = sy0 + 30;
    const int32_t blank_h = 44;
    const int32_t blank_y1 = blank_y0 + blank_h;
    const bool show_blank_banner = (fy0 - blank_y1 > 210);
    if (show_blank_banner) {
        const bool blank_active = (h.active_starter_kit == 5u);
        const bool blank_selected = (h.selected_kit == 4u);
        BlendRect(mx0, blank_y0, mx1, blank_y1,
                  blank_active ? 26u : (blank_selected ? 24u : 20u),
                  blank_active ? 36u : (blank_selected ? 33u : 28u),
                  blank_active ? 50u : (blank_selected ? 46u : 40u),
                  0.97f);
        DrawRectBorder(mx0, blank_y0, mx1, blank_y1,
                       blank_active ? 200u : (blank_selected ? 148u : 84u),
                       blank_active ? 214u : (blank_selected ? 163u : 102u),
                       blank_active ? 236u : (blank_selected ? 184u : 128u),
                       0.96f);
        BlendRect(mx0 + 1, blank_y0 + 1, mx1 - 1, blank_y0 + 3, 184u, 200u, 224u, 1.0f);
        BlendRect(mx0 + 1, blank_y0 + 3, mx0 + 5, blank_y1 - 1, 184u, 200u, 224u, 1.0f);

        const int32_t bl_tx = mx0 + 14;
        DrawText(bl_tx, blank_y0 + 10, "BLANK PROJECT", 1, 232u, 238u, 250u);
        const int32_t emp_x0 = bl_tx + 86;
        const int32_t emp_x1 = emp_x0 + 52;
        BlendRect(emp_x0, blank_y0 + 7, emp_x1, blank_y0 + 21, 34u, 42u, 58u, 0.96f);
        DrawRectBorder(emp_x0, blank_y0 + 7, emp_x1, blank_y0 + 21, 148u, 163u, 184u, 0.95f);
        DrawText(emp_x0 + 5, blank_y0 + 10, "[EMPTY]", 1, 214u, 224u, 240u);
        if (blank_active) {
            const int32_t ax0 = emp_x1 + 8;
            const int32_t ax1 = ax0 + 48;
            BlendRect(ax0, blank_y0 + 7, ax1, blank_y0 + 21, 18u, 58u, 42u, 0.96f);
            DrawRectBorder(ax0, blank_y0 + 7, ax1, blank_y0 + 21, 64u, 214u, 146u, 0.95f);
            DrawText(ax0 + 6, blank_y0 + 10, "ACTIVE", 1, 116u, 242u, 184u);
        }

        const char* sc_lbl = "[SCAFFOLD]";
        const int32_t sc_w = static_cast<int32_t>(std::strlen(sc_lbl)) * 6 + 16;
        const int32_t sc_x1 = mx1 - 12;
        const int32_t sc_x0 = sc_x1 - sc_w;
        const char* ln_lbl = "[LAUNCH]";
        const int32_t ln_w = static_cast<int32_t>(std::strlen(ln_lbl)) * 6 + 16;
        const int32_t ln_x1 = sc_x0 - 8;
        const int32_t ln_x0 = ln_x1 - ln_w;
        const int32_t btn_y0 = blank_y0 + 11;
        const int32_t btn_y1 = blank_y1 - 11;
        BlendRect(ln_x0, btn_y0, ln_x1, btn_y1, 36u, 48u, 66u, 0.98f);
        DrawRectBorder(ln_x0, btn_y0, ln_x1, btn_y1, 168u, 184u, 208u, 0.96f);
        DrawText(ln_x0 + 8, btn_y0 + 8, ln_lbl, 1, 240u, 246u, 255u);
        BlendRect(sc_x0, btn_y0, sc_x1, btn_y1, 24u, 34u, 52u, 0.96f);
        DrawRectBorder(sc_x0, btn_y0, sc_x1, btn_y1, 84u, 108u, 142u, 0.94f);
        DrawText(sc_x0 + 8, btn_y0 + 8, sc_lbl, 1, 204u, 218u, 238u);

        const int32_t desc_max = std::max(14, (ln_x0 - bl_tx - 12) / 6);
        DrawTextClipped(bl_tx, blank_y0 + 26,
                        "CLEAN EMPTY SCENE (0 ENTITIES, 0 PRESET HUD) - BUILD FROM SCRATCH",
                        desc_max, 1, 168u, 184u, 208u);
    }

    struct StarterKitSpec {
        const char* title;
        const char* genre;
        const char* line1;
        const char* line2;
        const char* line3;
        uint8_t r;
        uint8_t g;
        uint8_t b;
        uint8_t bg_r;
        uint8_t bg_g;
        uint8_t bg_b;
    };

    static const StarterKitSpec kKits[4] = {
        {
            "FPS ARENA", "[3D]",
            "COVER ARENA | CROSSHAIR HUD",
            "LUA + BLUEPRINTS + INPUTMAP",
            "ZERO-ALLOC SOA + BNET READY",
            56u, 189u, 248u, 14u, 44u, 62u,
        },
        {
            "THIRD-PERSON ACTION", "[3D]",
            "HERO BIPED | FOLLOW CAMERA",
            "COMBO + STAMINA + OBJECTIVE HUD",
            "KINEMATIC + HITSTOP + HUD",
            248u, 186u, 78u, 58u, 40u, 14u,
        },
        {
            "2D PLATFORMER", "[2D]",
            "TILEMAP2D | LIGHT2D TORCHES",
            "COINS + LIVES + 2D PHYSICS",
            "60HZ FIXED STEP + PARALLAX",
            64u, 214u, 146u, 14u, 50u, 36u,
        },
        {
            "TOP-DOWN RPG", "[3D]",
            "ARCANE SHRINES | ISOMETRIC",
            "HP/MP/XP + QUEST + MINIMAP",
            "NAVMESH A* + FSM PROVED",
            196u, 152u, 248u, 44u, 30u, 68u,
        },
    };

    const int32_t gy0 = show_blank_banner ? (blank_y1 + 12) : (sy0 + 36);
    const int32_t gy1 = fy0 - 16;
    const int32_t gap_x = 16;
    const int32_t gap_y = 16;
    const int32_t kw = (main_w - gap_x) / 2;
    const int32_t kh = (gy1 - gy0 - gap_y) / 2;

    if (kw >= 140 && kh >= 96) {
        for (int k = 0; k < 4; ++k) {
            const StarterKitSpec& kit = kKits[k];
            const int col = k % 2;
            const int row = k / 2;
            const int32_t kx0 = mx0 + col * (kw + gap_x);
            const int32_t ky0 = gy0 + row * (kh + gap_y);
            const int32_t kx1 = kx0 + kw;
            const int32_t ky1 = ky0 + kh;

            const bool is_active = (h.active_starter_kit == static_cast<uint8_t>(k + 1));
            const bool is_selected = (h.selected_kit == static_cast<uint8_t>(k));

            // Card base, border, left & top color accent bars.
            const uint8_t card_br = is_active ? 22u : (is_selected ? 21u : 18u);
            const uint8_t card_bg = is_active ? 32u : (is_selected ? 29u : 25u);
            const uint8_t card_bb = is_active ? 48u : (is_selected ? 44u : 38u);
            BlendRect(kx0, ky0, kx1, ky1, card_br, card_bg, card_bb, 0.96f);
            DrawRectBorder(kx0, ky0, kx1, ky1,
                           is_active ? kit.r : (is_selected ? 96u : 52u),
                           is_active ? kit.g : (is_selected ? 124u : 70u),
                           is_active ? kit.b : (is_selected ? 168u : 100u),
                           0.96f);
            BlendRect(kx0 + 1, ky0 + 1, kx1 - 1, ky0 + 4, kit.r, kit.g, kit.b, 1.0f);
            BlendRect(kx0 + 1, ky0 + 4, kx0 + 5, ky1 - 1, kit.r, kit.g, kit.b, 1.0f);

            // Card header.
            const int32_t ch_h = (kh >= 180) ? 36 : 24;
            BlendRect(kx0 + 5, ky0 + 4, kx1 - 1, ky0 + 4 + ch_h, 24u, 33u, 50u, 0.96f);
            BlendRect(kx0 + 5, ky0 + 4 + ch_h, kx1 - 1, ky0 + 5 + ch_h, 46u, 62u, 88u, 0.90f);

            const int32_t g_w = static_cast<int32_t>(std::strlen(kit.genre)) * 6 + 12;
            const int32_t gx1 = kx1 - 10;
            const int32_t gx0 = gx1 - g_w;
            const int32_t gy_top = ky0 + 4 + (ch_h - 15) / 2;
            BlendRect(gx0, gy_top, gx1, gy_top + 15, kit.bg_r, kit.bg_g, kit.bg_b, 0.96f);
            DrawRectBorder(gx0, gy_top, gx1, gy_top + 15, kit.r, kit.g, kit.b, 0.95f);
            DrawText(gx0 + 6, gy_top + 4, kit.genre, 1, kit.r, kit.g, kit.b);

            int32_t title_right_lim = gx0 - 8;
            if (is_active && gx0 - 54 > kx0 + 120) {
                const char* act_lbl = "ACTIVE";
                const int32_t aw = static_cast<int32_t>(std::strlen(act_lbl)) * 6 + 12;
                const int32_t ax1 = gx0 - 6;
                const int32_t ax0 = ax1 - aw;
                BlendRect(ax0, gy_top, ax1, gy_top + 15, 18u, 58u, 42u, 0.96f);
                DrawRectBorder(ax0, gy_top, ax1, gy_top + 15, 64u, 214u, 146u, 0.95f);
                DrawText(ax0 + 6, gy_top + 4, act_lbl, 1, 116u, 242u, 184u);
                title_right_lim = ax0 - 8;
            }

            const int32_t kt_scale = (kw >= 380 && kh >= 180) ? 2 : 1;
            const int32_t kt_max_chars = std::max(8, (title_right_lim - (kx0 + 16)) / (6 * kt_scale));
            const int32_t kt_y = ky0 + 4 + (ch_h - 7 * kt_scale) / 2;
            DrawTextClipped(kx0 + 16, kt_y, kit.title, kt_max_chars, kt_scale, kit.r, kit.g, kit.b);

            // Body feature panel + optional genre wireframe thumbnail.
            const int32_t py0 = ky0 + 12 + ch_h;
            const int32_t py1 = ky1 - 42;
            if (py1 - py0 >= 40) {
                const int32_t px0 = kx0 + 14;
                const int32_t px1 = kx1 - 12;
                BlendRect(px0, py0, px1, py1, 12u, 17u, 26u, 0.90f);
                DrawRectBorder(px0, py0, px1, py1, 38u, 52u, 76u, 0.85f);

                const bool show_icon = (kw >= 360 && py1 - py0 >= 76);
                const int32_t text_right = show_icon ? (px1 - 96) : (px1 - 10);
                const int32_t body_max_chars = std::max(10, (text_right - (px0 + 12)) / 6);
                const int32_t body_h = py1 - py0;
                const int32_t line_step = std::max(12, std::min(24, (body_h - 14) / 3));
                const int32_t ly0 = py0 + std::max(7, (body_h - (line_step * 2 + 7)) / 2);

                DrawTextClipped(px0 + 12, ly0, kit.line1, body_max_chars, 1, 220u, 230u, 246u);
                DrawTextClipped(px0 + 12, ly0 + line_step, kit.line2, body_max_chars, 1, 178u, 196u, 222u);
                if (body_h >= 54) {
                    DrawTextClipped(px0 + 12, ly0 + line_step * 2, kit.line3, body_max_chars, 1, 128u, 150u, 180u);
                }

                if (show_icon) {
                    const int32_t ix1 = px1 - 12;
                    const int32_t ix0 = ix1 - 74;
                    const int32_t ic_y = (py0 + py1) / 2;
                    const int32_t iy0 = ic_y - 26;
                    const int32_t iy1 = ic_y + 26;
                    BlendRect(ix0, iy0, ix1, iy1, kit.bg_r, kit.bg_g, kit.bg_b, 0.48f);
                    DrawRectBorder(ix0, iy0, ix1, iy1, kit.r, kit.g, kit.b, 0.65f);
                    const int32_t icx = (ix0 + ix1) / 2;
                    if (k == 0) {
                        // FPS crosshair reticle + arena cover bars.
                        BlendRect(ix0 + 8, iy1 - 14, ix0 + 22, iy1 - 6, kit.r, kit.g, kit.b, 0.55f);
                        BlendRect(ix1 - 22, iy1 - 14, ix1 - 8, iy1 - 6, kit.r, kit.g, kit.b, 0.55f);
                        BlendRect(icx - 10, ic_y - 1, icx - 3, ic_y + 1, kit.r, kit.g, kit.b, 0.95f);
                        BlendRect(icx + 3, ic_y - 1, icx + 10, ic_y + 1, kit.r, kit.g, kit.b, 0.95f);
                        BlendRect(icx - 1, ic_y - 10, icx + 1, ic_y - 3, kit.r, kit.g, kit.b, 0.95f);
                        BlendRect(icx - 1, ic_y + 3, icx + 1, ic_y + 10, kit.r, kit.g, kit.b, 0.95f);
                        BlendRect(icx - 1, ic_y - 1, icx + 1, ic_y + 1, 255u, 255u, 255u, 1.0f);
                    } else if (k == 1) {
                        // Third-person hero silhouette + stamina bar + follow camera frame.
                        BlendRect(icx - 4, iy0 + 10, icx + 4, iy0 + 18, kit.r, kit.g, kit.b, 0.90f);
                        BlendRect(icx - 6, iy0 + 19, icx + 6, iy0 + 34, kit.r, kit.g, kit.b, 0.72f);
                        DrawRectBorder(ix0 + 8, iy0 + 8, ix1 - 8, iy1 - 14, kit.r, kit.g, kit.b, 0.55f);
                        BlendRect(ix0 + 12, iy1 - 10, ix1 - 22, iy1 - 6, kit.r, kit.g, kit.b, 0.90f);
                    } else if (k == 2) {
                        // 2D Platformer steps + coin + torch.
                        BlendRect(ix0 + 8, iy1 - 14, ix0 + 30, iy1 - 8, kit.r, kit.g, kit.b, 0.80f);
                        BlendRect(ix0 + 28, iy1 - 24, ix0 + 52, iy1 - 18, kit.r, kit.g, kit.b, 0.85f);
                        BlendRect(ix0 + 48, iy1 - 32, ix1 - 8, iy1 - 26, kit.r, kit.g, kit.b, 0.90f);
                        BlendRect(ix0 + 36, iy1 - 34, ix0 + 42, iy1 - 28, 248u, 210u, 78u, 1.0f);
                        BlendRect(ix0 + 14, iy1 - 26, ix0 + 18, iy1 - 18, 255u, 152u, 64u, 0.95f);
                    } else {
                        // Top-down RPG stepped arcane shrine + minimap corner bars.
                        BlendRect(icx - 16, ic_y - 4, icx + 16, ic_y + 4, kit.r, kit.g, kit.b, 0.45f);
                        BlendRect(icx - 11, ic_y - 9, icx + 11, ic_y + 9, kit.r, kit.g, kit.b, 0.65f);
                        BlendRect(icx - 5, ic_y - 14, icx + 5, ic_y + 14, kit.r, kit.g, kit.b, 0.92f);
                        DrawRectBorder(ix1 - 18, iy0 + 6, ix1 - 6, iy0 + 18, kit.r, kit.g, kit.b, 0.85f);
                    }
                }
            }

            // Bottom action chips: [LAUNCH] [SCAFFOLD].
            const int32_t by0 = ky1 - 33;
            const int32_t by1 = ky1 - 11;
            const char* launch_lbl = "[LAUNCH]";
            const int32_t lw = static_cast<int32_t>(std::strlen(launch_lbl)) * 6 + 16;
            const int32_t lx0 = kx0 + 14;
            const int32_t lx1 = lx0 + lw;
            BlendRect(lx0, by0, lx1, by1, kit.bg_r, kit.bg_g, kit.bg_b, 0.98f);
            DrawRectBorder(lx0, by0, lx1, by1, kit.r, kit.g, kit.b, 0.98f);
            DrawText(lx0 + 8, by0 + 8, launch_lbl, 1, 240u, 246u, 255u);

            const char* scaf_lbl = "[SCAFFOLD]";
            const int32_t scw = static_cast<int32_t>(std::strlen(scaf_lbl)) * 6 + 16;
            const int32_t scx0 = lx1 + 10;
            const int32_t scx1 = scx0 + scw;
            if (scx1 < kx1 - 10) {
                BlendRect(scx0, by0, scx1, by1, 24u, 34u, 52u, 0.96f);
                DrawRectBorder(scx0, by0, scx1, by1, 84u, 108u, 142u, 0.94f);
                DrawText(scx0 + 8, by0 + 8, scaf_lbl, 1, 204u, 218u, 238u);
            }

            if (is_active || is_selected) {
                const char* hint = is_active ? "LOADED" : "SELECTED";
                const int32_t hw = static_cast<int32_t>(std::strlen(hint)) * 6;
                if (kx1 - 12 - hw > scx1 + 12) {
                    DrawText(kx1 - 12 - hw, by0 + 8, hint, 1,
                             is_active ? kit.r : 176u,
                             is_active ? kit.g : 196u,
                             is_active ? kit.b : 224u);
                }
            }
        }
    }

    // Populate modal footer text cleanly without overlap.
    char proj_name[33];
    CopyBoundedLabel(proj_name, sizeof(proj_name), h.active_project_name, sizeof(h.active_project_name));
    if (proj_name[0] == '\0') {
        std::snprintf(proj_name, sizeof(proj_name), "UNTITLED");
    }
    char proj_line[64];
    std::snprintf(proj_line, sizeof(proj_line), "PROJECT: %s", proj_name);
    const int32_t f_text_y = fy0 + 11;
    const int32_t f_lx = x0 + 16;
    const int32_t proj_max_chars = std::max(12, std::min(44, (card_w - 320) / 6));
    DrawTextClipped(f_lx, f_text_y, proj_line, proj_max_chars, 1, 214u, 224u, 240u);
    const int32_t proj_end_x = f_lx + static_cast<int32_t>(std::min<size_t>(std::strlen(proj_line), static_cast<size_t>(proj_max_chars))) * 6;

    const char* docs_txt = "DOCS: DOCS/INDEX.HTML (OFFLINE)";
    const int32_t docs_w = static_cast<int32_t>(std::strlen(docs_txt)) * 6;
    const int32_t docs_x0 = x1 - 16 - docs_w;
    if (docs_x0 > proj_end_x + 16) {
        DrawText(docs_x0, f_text_y, docs_txt, 1, 148u, 184u, 218u);
    }

    char ext_foot[32];
    std::snprintf(ext_foot, sizeof(ext_foot), "EXTS: %u/%u ON", h.ext_enabled, h.ext_total);
    const int32_t ef_w = static_cast<int32_t>(std::strlen(ext_foot)) * 6;
    const int32_t ef_x0 = (proj_end_x + docs_x0 - ef_w) / 2;
    if (ef_x0 > proj_end_x + 16 && ef_x0 + ef_w + 16 < docs_x0) {
        DrawText(ef_x0, f_text_y, ext_foot, 1,
                 (h.ext_enabled > 0u) ? 116u : 168u,
                 (h.ext_enabled > 0u) ? 242u : 182u,
                 (h.ext_enabled > 0u) ? 184u : 206u);
    }
}

void DrawM7ExtensionsOverlay(const HubSdkState& h, const std::vector<ExtensionInfo>& exts) {
    if (g_width < 420 || g_height < 260) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;

    const int32_t x1 = g_width - 12;
    const int32_t x0 = std::max(12, g_width - 396);
    const int32_t card_w = x1 - x0;
    const int32_t y0 = top_h + 10;
    const int32_t y1_limit = g_height - bot_h - 10;
    const int32_t desired_h = 352;
    const int32_t y1 = std::min(y0 + desired_h, y1_limit);
    if (y1 - y0 < 140 || card_w < 240) return;

    // Translucent dark-slate card + border.
    BlendRect(x0, y0, x1, y1, 13u, 18u, 28u, 0.91f);
    DrawRectBorder(x0, y0, x1, y1, 66u, 88u, 124u, 0.96f);

    // Header band with green BEXT.JSON V1.0 badge.
    BlendRect(x0 + 1, y0 + 1, x1 - 1, y0 + 25, 22u, 31u, 48u, 0.97f);
    BlendRect(x0 + 1, y0 + 1, x0 + 5, y0 + 25, 64u, 214u, 146u, 1.0f);
    DrawText(x0 + 12, y0 + 9, "M7 EXTENSIONS SDK", 1, 232u, 238u, 250u);

    const char* badge_lbl = "BEXT.JSON V1.0";
    const int32_t badge_w = static_cast<int32_t>(std::strlen(badge_lbl)) * 6 + 12;
    const int32_t badge_x1 = x1 - 8;
    const int32_t badge_x0 = badge_x1 - badge_w;
    if (badge_x0 > x0 + 122) {
        BlendRect(badge_x0, y0 + 6, badge_x1, y0 + 19, 18u, 60u, 44u, 0.96f);
        DrawRectBorder(badge_x0, y0 + 6, badge_x1, y0 + 19, 64u, 214u, 146u, 0.96f);
        DrawText(badge_x0 + 6, y0 + 9, badge_lbl, 1, 116u, 242u, 184u);
    }
    BlendRect(x0 + 1, y0 + 25, x1 - 1, y0 + 26, 54u, 72u, 102u, 0.92f);

    const int32_t lx = x0 + 12;
    const int32_t rx = x1 - 12;
    const int32_t inner_w = rx - lx;
    int32_t cy = y0 + 34;
    char buf[128];

    // Summary row.
    std::snprintf(buf, sizeof(buf), "LOADED:%u  ENABLED:%u  GIZMOS:%u",
                  h.ext_total, h.ext_enabled, h.ext_gizmo_lines);
    const int32_t sum_max = std::max(16, (inner_w - 72) / 6);
    DrawTextClipped(lx, cy, buf, sum_max, 1, 196u, 210u, 232u);

    const bool gizmos_on = (h.show_ext_gizmos != 0u);
    const char* g_lbl = gizmos_on ? "GIZMOS ON" : "GIZMOS OFF";
    const int32_t gw = static_cast<int32_t>(std::strlen(g_lbl)) * 6 + 10;
    const int32_t gx0 = rx - gw;
    if (gx0 > lx + 198) {
        BlendRect(gx0, cy - 2, rx, cy + 9,
                  gizmos_on ? 16u : 34u, gizmos_on ? 54u : 42u, gizmos_on ? 68u : 56u, 0.95f);
        DrawRectBorder(gx0, cy - 2, rx, cy + 9,
                       gizmos_on ? 56u : 92u, gizmos_on ? 189u : 108u, gizmos_on ? 248u : 132u, 0.92f);
        DrawText(gx0 + 5, cy, g_lbl, 1,
                 gizmos_on ? 124u : 168u, gizmos_on ? 228u : 182u, gizmos_on ? 255u : 204u);
    }

    cy += 14;
    BlendRect(lx, cy, rx, cy + 1, 46u, 60u, 84u, 0.85f);
    cy += 8;

    // Extension rows (up to 6 neatly spaced rows).
    const int32_t footer_reserve = 34;
    if (exts.empty()) {
        if (cy + 14 + footer_reserve < y1) {
            DrawTextClipped(lx, cy + 6, "(NO .BEXT.JSON EXTENSIONS LOADED)", inner_w / 6, 1, 148u, 168u, 194u);
        }
    } else {
        const size_t max_rows = std::min<size_t>(exts.size(), 6u);
        for (size_t i = 0u; i < max_rows && cy + 38 + footer_reserve <= y1; ++i) {
            const ExtensionInfo& ext = exts[i];
            const bool is_on = (ext.enabled != 0u);

            BlendRect(lx - 2, cy, rx + 2, cy + 36, 19u, 27u, 42u, 0.88f);
            DrawRectBorder(lx - 2, cy, rx + 2, cy + 36, 46u, 62u, 88u, 0.82f);

            // ON / OFF status pill.
            const char* on_lbl = is_on ? "ON" : "OFF";
            const int32_t pw = static_cast<int32_t>(std::strlen(on_lbl)) * 6 + 10;
            const int32_t px0 = lx + 2;
            const int32_t px1 = px0 + pw;
            BlendRect(px0, cy + 5, px1, cy + 16,
                      is_on ? 18u : 38u, is_on ? 60u : 46u, is_on ? 44u : 60u, 0.96f);
            DrawRectBorder(px0, cy + 5, px1, cy + 16,
                           is_on ? 64u : 104u, is_on ? 214u : 120u, is_on ? 146u : 146u, 0.94f);
            DrawText(px0 + 5, cy + 7, on_lbl, 1,
                     is_on ? 116u : 172u, is_on ? 242u : 184u, is_on ? 184u : 206u);

            // Right capability chips packed right-to-left: IMPORT, GIZMO, PANEL.
            int32_t chip_rx = rx - 2;
            auto draw_cap_chip = [&](const char* lbl, uint8_t br, uint8_t bg, uint8_t bb,
                                     uint8_t er, uint8_t eg, uint8_t eb,
                                     uint8_t tr, uint8_t tg, uint8_t tb) {
                const int32_t cw = static_cast<int32_t>(std::strlen(lbl)) * 6 + 8;
                const int32_t cx0 = chip_rx - cw;
                if (cx0 <= px1 + 60) return;
                BlendRect(cx0, cy + 5, chip_rx, cy + 16, br, bg, bb, 0.95f);
                DrawRectBorder(cx0, cy + 5, chip_rx, cy + 16, er, eg, eb, 0.90f);
                DrawText(cx0 + 4, cy + 7, lbl, 1, tr, tg, tb);
                chip_rx = cx0 - 4;
            };
            if (ext.has_importer != 0u) {
                draw_cap_chip("IMPORT", 48u, 32u, 72u, 196u, 152u, 248u, 222u, 194u, 255u);
            }
            if (ext.has_gizmo != 0u) {
                draw_cap_chip("GIZMO", 64u, 44u, 16u, 248u, 186u, 78u, 255u, 214u, 128u);
            }
            if (ext.has_panel != 0u) {
                draw_cap_chip("PANEL", 16u, 48u, 66u, 56u, 189u, 248u, 124u, 228u, 255u);
            }

            char title_buf[29];
            char id_buf[25];
            CopyBoundedLabel(title_buf, sizeof(title_buf), ext.title, sizeof(ext.title));
            CopyBoundedLabel(id_buf, sizeof(id_buf), ext.id, sizeof(ext.id));
            if (title_buf[0] == '\0') {
                std::snprintf(title_buf, sizeof(title_buf), "%s",
                              (id_buf[0] != '\0') ? id_buf : "EXTENSION");
            }
            const int32_t title_x = px1 + 8;
            const int32_t title_max = std::max(8, (chip_rx - title_x - 4) / 6);
            DrawTextClipped(title_x, cy + 7, title_buf, title_max, 1, 228u, 236u, 248u);

            // Second line: bounded id on left, API semver check on right.
            std::snprintf(buf, sizeof(buf), "API V%u.%u SEMVER OK",
                          static_cast<unsigned>(ext.api_major),
                          static_cast<unsigned>(ext.api_minor));
            const int32_t api_w = static_cast<int32_t>(std::strlen(buf)) * 6;
            const int32_t api_x = rx - 2 - api_w;
            if (api_x > lx + 80) {
                DrawText(api_x, cy + 22, buf, 1, 86u, 224u, 196u);
            }
            const int32_t id_max = std::max(8, (api_x - (lx + 2) - 8) / 6);
            DrawTextClipped(lx + 2, cy + 22, (id_buf[0] != '\0') ? id_buf : "UNKNOWN.ID",
                            id_max, 1, 148u, 168u, 196u);

            cy += 42;
        }
    }

    // Bottom divider + STATUS line.
    const int32_t div_y = y1 - 30;
    BlendRect(lx, div_y, rx, div_y + 1, 46u, 60u, 84u, 0.88f);
    DrawText(lx, y1 - 19, "STATUS:", 1, 248u, 186u, 78u);
    char status_buf[33];
    CopyBoundedLabel(status_buf, sizeof(status_buf), h.last_status_msg, sizeof(h.last_status_msg));
    if (status_buf[0] == '\0') {
        std::snprintf(status_buf, sizeof(status_buf), "EXTENSIONS READY");
    }
    const int32_t st_x = lx + 48;
    const int32_t st_max = std::max(8, (rx - st_x) / 6);
    DrawTextClipped(st_x, y1 - 19, status_buf, st_max, 1, 216u, 228u, 246u);
}

// Deterministic 48 kHz stereo PCM capture ring buffer (131072 floats = 65536 stereo frames).
constexpr size_t kAudioRingSamples = 131072u;
std::mutex g_audio_mutex;
std::vector<float> g_audio_ring;
size_t g_audio_read_idx = 0u;
size_t g_audio_write_idx = 0u;
size_t g_audio_count = 0u;
uint32_t g_audio_sample_rate = 0u;
uint32_t g_audio_block_frames = 0u;
bool g_audio_initialized = false;

// Dynamic plugin loader (POSIX dlopen/dlsym/dlclose, 16 slots, ABI version 3).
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
    void* dl_handle = nullptr;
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
bool LoadSymbol(void* dl_handle, const char* name, FnPtr& out_fn) {
    static_assert(sizeof(FnPtr) == sizeof(void*), "Function pointer size mismatch");
    dlerror();
    void* sym = dlsym(dl_handle, name);
    if (sym == nullptr || dlerror() != nullptr) return false;
    std::memcpy(&out_fn, &sym, sizeof(out_fn));
    return out_fn != nullptr;
}

} // namespace

extern "C" {

int32_t gfx_init(const char* title, int32_t width, int32_t height) {
    (void)title;
    if (width <= 0 || height <= 0) return -1;

    const size_t w = static_cast<size_t>(width);
    const size_t h = static_cast<size_t>(height);
    if (w > std::numeric_limits<size_t>::max() / 4u / h) return -1;

    g_width = width;
    g_height = height;
    g_bloom_w = (width + 1) / 2;
    g_bloom_h = (height + 1) / 2;

    const size_t pixels = w * h;
    const size_t bloom_pixels = static_cast<size_t>(g_bloom_w) * static_cast<size_t>(g_bloom_h);

    g_framebuffer.resize(pixels * 4u);
    g_depth_buf.resize(pixels);
    g_view_dist_buf.resize(pixels);
    g_pick_buf.resize(pixels);
    g_hdr_buf.resize(pixels);
    g_bloom_a.resize(bloom_pixels);
    g_bloom_b.resize(bloom_pixels);
    g_gbuf.resize(pixels);
    g_gbuf_valid.resize(pixels);
    g_sprite_order.reserve(kMaxSprites);
    g_particles.reserve(kMaxParticles);
    g_debug_lines.reserve(kMaxDebugLines);
    g_ui_quads.reserve(kMaxUiQuads);
    g_particles.clear();
    g_debug_lines.clear();
    g_ui_quads.clear();
    g_world_ui = WorldStudioState{};
    g_has_world_ui = false;
    g_frame_history_ms.reserve(kMaxFrameHistory);
    g_frame_history_ms.clear();
    g_prof_ui = ProfilerState{};
    g_export_ui = ExportPakState{};
    g_has_prof_ui = false;
    g_has_export_ui = false;
    g_collab_badges.reserve(kMaxCollabBadges);
    g_collab_badges.clear();
    g_net_ui = NetCoDevState{};
    g_has_net_ui = false;
    g_ext_infos.reserve(kMaxExtensions);
    g_ext_infos.clear();
    g_hub_sdk_ui = HubSdkState{};
    g_has_hub_sdk_ui = false;
    g_last_gpu_pbr_us = 0.0f;
    g_last_gpu_post_us = 0.0f;

    g_meshes.clear();
    g_textures.clear();

    ClearBuffers3D(0u);
    PostProcessConfig def{};
    def.exposure = 1.0f;
    Finalize3DFramebuffer(def);
    return 0;
}

int32_t gfx_upload_mesh(uint32_t mesh_id, const MeshVertex* verts, size_t vcount,
                        const uint32_t* indices, size_t icount) {
    if ((!verts && vcount > 0u) || (!indices && icount > 0u)) return -1;
    if (icount % 3u != 0u) return -2;
    for (size_t i = 0; i < icount; ++i) {
        if (indices[i] >= vcount) return -3;
    }

    if (vcount == 0u || icount == 0u) {
        g_meshes.erase(mesh_id);
        return 0;
    }

    GpuMesh mesh;
    mesh.verts.assign(verts, verts + vcount);
    mesh.indices.assign(indices, indices + icount);
    g_meshes[mesh_id] = std::move(mesh);
    return 0;
}

int32_t gfx_upload_texture(uint32_t tex_id, uint32_t width, uint32_t height,
                           uint32_t clamp_edge, const uint8_t* rgba, size_t byte_len) {
    if (width == 0u && height == 0u && byte_len == 0u && !rgba) {
        g_textures.erase(tex_id);
        return 0;
    }
    if (width == 0u || height == 0u || !rgba) return -1;

    const size_t w = static_cast<size_t>(width);
    const size_t h = static_cast<size_t>(height);
    if (w > std::numeric_limits<size_t>::max() / 4u / h) return -1;
    const size_t required = w * h * 4u;
    if (byte_len < required) return -1;

    GpuTexture tex;
    tex.width = width;
    tex.height = height;
    tex.clamp_edge = (clamp_edge != 0u);
    tex.rgba.assign(rgba, rgba + required);
    g_textures[tex_id] = std::move(tex);
    return 0;
}

void gfx_poll_input(InputSnapshot* out) {
    if (!out) return;
    std::memset(out, 0, sizeof(InputSnapshot));
    out->viewport_w = g_width;
    out->viewport_h = g_height;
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
    (void)hierarchy;
    (void)hier_count;
    (void)assets;
    (void)asset_count;
    (void)logs;
    (void)log_count;

    uint32_t selected_id = kNoEntityId;
    uint32_t ui_entity_count = 0u;
    uint64_t frame_heap_allocs = 0u;
    uint8_t gizmo_mode = 0u;
    uint8_t is_playing = 0u;
    uint8_t is_paused = 0u;
    float fps = 0.0f;
    float frame_ms = 0.0f;

    if (ui) {
        selected_id = ui->selected_entity_id;
        ui_entity_count = ui->entity_count;
        frame_heap_allocs = ui->frame_heap_allocs;
        gizmo_mode = ui->gizmo_mode;
        is_playing = ui->is_playing;
        is_paused = ui->is_paused;
        fps = ui->fps;
        frame_ms = ui->frame_ms;

        // Reset all one-shot action flags on *ui.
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
    }

    AudioMixerState audio_copy{};
    if (audio_ui) {
        audio_copy = *audio_ui;
        audio_ui->act_trigger_sfx = 0u;
    }

    ScriptStudioState script_copy{};
    uint8_t hud_overlay_mode = 0u;
    if (script_ui) {
        script_copy = *script_ui;
        hud_overlay_mode = script_ui->hud_overlay_mode;
        script_ui->act_bp_run = 0u;
        script_ui->act_lua_reload = 0u;
        script_ui->act_plugin_reload = 0u;
    }

    if (!cam || g_width <= 0 || g_height <= 0 || g_framebuffer.empty()) return;

    PostProcessConfig cfg{};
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

    // 2D Mode.
    if ((cfg.flags & kPostFlagMode2D) != 0u) {
        const auto t_pbr0 = std::chrono::steady_clock::now();
        Render2DScene(*cam, cfg, sprites, sprite_count, lights2d, light2d_count);
        const auto t_pbr1 = std::chrono::steady_clock::now();
        DrawGameUiQuads();
        const auto t_post1 = std::chrono::steady_clock::now();
        g_last_gpu_pbr_us = std::chrono::duration<float, std::micro>(t_pbr1 - t_pbr0).count();
        g_last_gpu_post_us = std::chrono::duration<float, std::micro>(t_post1 - t_pbr1).count();
        const uint32_t disp_sprites = static_cast<uint32_t>(std::min<size_t>(sprite_count, kMaxSprites));
        const uint32_t disp_l2d = static_cast<uint32_t>(std::min<size_t>(light2d_count, kMaxLights2D));
        DrawStudioChrome2D(disp_sprites, disp_l2d, frame_heap_allocs, fps, frame_ms);
        if (hud_overlay_mode == 1u) {
            DrawM3TelemetryOverlay(audio_copy, script_copy);
        } else if (hud_overlay_mode == 2u && g_has_world_ui) {
            DrawM4WorldOverlay(g_world_ui);
        } else if (hud_overlay_mode == 3u && g_has_prof_ui) {
            DrawM5ProfilerOverlay(g_prof_ui, g_frame_history_ms);
        } else if (hud_overlay_mode == 4u && g_has_export_ui) {
            DrawM5ExportPakOverlay(g_export_ui);
        } else if (hud_overlay_mode == 5u && g_has_net_ui) {
            DrawM6NetCoDevOverlay(g_net_ui, g_collab_badges);
        } else if (hud_overlay_mode == 6u) {
            DrawM6QuickGuideOverlay();
        } else if (hud_overlay_mode == 7u && g_has_hub_sdk_ui) {
            DrawM7BloodHubOverlay(g_hub_sdk_ui, g_ext_infos);
        } else if (hud_overlay_mode == 8u && g_has_hub_sdk_ui) {
            DrawM7ExtensionsOverlay(g_hub_sdk_ui, g_ext_infos);
        }
        return;
    }

    // 3D Mode (Forward+ or Deferred PBR).
    const bool deferred = (cfg.render_path == 1u);
    const uint32_t shading_mode = (cfg.shading_mode <= 3u) ? cfg.shading_mode : 0u;
    const auto t_pbr0 = std::chrono::steady_clock::now();
    ClearBuffers3D(shading_mode);

    const float fw = static_cast<float>(g_width);
    const float fh = static_cast<float>(g_height);
    const Vec3 sun_dir = Normalize(Vec3{cam->sun_dx, cam->sun_dy, cam->sun_dz},
                                   Normalize(Vec3{0.52f, 0.80f, 0.42f}));
    const float sun_int = std::max(cam->sun_intensity, 0.0f);
    const size_t clamped_lights = lights ? std::min<size_t>(light_count, kMaxLights) : 0u;

    const LightEnv env{
        Vec3{cam->eye_x, cam->eye_y, cam->eye_z},
        sun_dir,
        Vec3{1.00f, 0.96f, 0.89f} * sun_int,
        cam->near_z,
        (cfg.flags & kPostFlagIbl) != 0u,
        (cfg.flags & kPostFlagCsm) != 0u,
        lights,
        clamped_lights,
    };

    uint32_t draw_calls = 0u;
    uint32_t tri_count = 0u;

    if (instances && inst_count > 0u) {
        const size_t clamped_count = std::min<size_t>(inst_count, kMaxInstances);
        for (size_t inst_i = 0; inst_i < clamped_count; ++inst_i) {
            const RenderInstance& inst = instances[inst_i];
            const auto it = g_meshes.find(inst.mesh_id);
            if (it == g_meshes.end()) continue;
            const GpuMesh& mesh = it->second;
            if (mesh.indices.size() < 3u) continue;

            const GpuTexture* tex = nullptr;
            if (inst.tex_id != 0u) {
                const auto tit = g_textures.find(inst.tex_id);
                if (tit != g_textures.end()) tex = &tit->second;
            }

            const float uv_s = (inst.uv_scale > 0.0f && std::isfinite(inst.uv_scale)) ? inst.uv_scale : 1.0f;
            const Mat3 normal_mat = ComputeNormalMatrix(inst);
            const MaterialParams mat{
                Vec3{Clamp01(inst.r), Clamp01(inst.g), Clamp01(inst.b)},
                inst.metallic,
                inst.roughness,
                inst.emissive,
                uv_s,
                inst.entity_id,
                inst.tex_id,
                (inst.entity_id != kNoEntityId) && (inst.entity_id == selected_id),
                tex,
            };

            draw_calls++;
            tri_count += static_cast<uint32_t>(mesh.indices.size() / 3u);

            for (size_t ti = 0; ti + 2u < mesh.indices.size(); ti += 3u) {
                ClipVertex tri_in[3];
                for (int k = 0; k < 3; ++k) {
                    const MeshVertex& v = mesh.verts[mesh.indices[ti + static_cast<size_t>(k)]];
                    const Vec3 wp = TransformPoint(inst, v.px, v.py, v.pz);
                    const Vec3 wn = TransformNormal(normal_mat, v.nx, v.ny, v.nz);
                    float cx = 0.0f, cy = 0.0f, cz = 0.0f, cw = 0.0f;
                    MulColMajorMat4Vec4(cam->view_proj, wp.x, wp.y, wp.z, 1.0f, cx, cy, cz, cw);
                    tri_in[k] = ClipVertex{cx, cy, cz, cw, wp.x, wp.y, wp.z, wn.x, wn.y, wn.z, v.u, v.v};
                }

                ClipVertex buf_a[12];
                ClipVertex buf_b[12];
                const int n0 = ClipPolygonPlane(tri_in, 3, buf_a, 2); // w >= eps
                if (n0 < 3) continue;
                const int n1 = ClipPolygonPlane(buf_a, n0, buf_b, 0);  // z >= 0 (far in rev-Z)
                if (n1 < 3) continue;
                const int n2 = ClipPolygonPlane(buf_b, n1, buf_a, 1);  // w - z >= 0 (near in rev-Z)
                if (n2 < 3) continue;

                ScreenVertex sv[12];
                bool valid = true;
                for (int v = 0; v < n2; ++v) {
                    const ClipVertex& cv = buf_a[v];
                    if (cv.cw <= 1e-6f) {
                        valid = false;
                        break;
                    }
                    const float inv_w = 1.0f / cv.cw;
                    const float ndc_x = cv.cx * inv_w;
                    const float ndc_y = cv.cy * inv_w;
                    const float ndc_z = cv.cz * inv_w;
                    sv[v] = ScreenVertex{
                        (ndc_x * 0.5f + 0.5f) * fw,
                        (0.5f - ndc_y * 0.5f) * fh,
                        ndc_z,
                        inv_w,
                        cv.wx * inv_w,
                        cv.wy * inv_w,
                        cv.wz * inv_w,
                        cv.nx * inv_w,
                        cv.ny * inv_w,
                        cv.nz * inv_w,
                        cv.u * inv_w,
                        cv.v * inv_w,
                    };
                }
                if (!valid) continue;

                for (int v = 1; v + 1 < n2; ++v) {
                    RasterizeTriangle3D(sv[0], sv[v], sv[v + 1], mat, env, deferred, shading_mode);
                }
            }
        }
    }

    if (deferred) {
        ResolveDeferredGBuffer(env, shading_mode);
    }
    const auto t_pbr1 = std::chrono::steady_clock::now();

    if (shading_mode == 0u) {
        if ((cfg.flags & kPostFlagSsao) != 0u) {
            ApplySsaoPass(cfg.ssao_radius, cfg.ssao_strength);
        }
        if ((cfg.flags & kPostFlagBloom) != 0u) {
            ApplyBloomPass(cfg.bloom_threshold, cfg.bloom_intensity);
        }
    }

    Finalize3DFramebuffer(cfg);
    if (!(g_has_world_ui && g_world_ui.world_mode != 0u)) {
        DrawFloorGrid(*cam, (shading_mode == 1u) ? 0.35f : 1.0f);
    }
    DrawDebugLines3D(*cam);
    DrawParticles3D(*cam);
    DrawGameUiQuads();
    const auto t_post1 = std::chrono::steady_clock::now();
    g_last_gpu_pbr_us = std::chrono::duration<float, std::micro>(t_pbr1 - t_pbr0).count();
    g_last_gpu_post_us = std::chrono::duration<float, std::micro>(t_post1 - t_pbr1).count();

    const uint32_t display_entities = (ui_entity_count > 0u)
        ? ui_entity_count
        : static_cast<uint32_t>(std::min<size_t>(inst_count, kMaxInstances));
    DrawStudioChrome3D(display_entities, static_cast<uint32_t>(clamped_lights), draw_calls, tri_count,
                       frame_heap_allocs, deferred ? 1u : 0u, shading_mode,
                       gizmo_mode, is_playing, is_paused, fps, frame_ms);
    if (hud_overlay_mode == 1u) {
        DrawM3TelemetryOverlay(audio_copy, script_copy);
    } else if (hud_overlay_mode == 2u && g_has_world_ui) {
        DrawM4WorldOverlay(g_world_ui);
    } else if (hud_overlay_mode == 3u && g_has_prof_ui) {
        DrawM5ProfilerOverlay(g_prof_ui, g_frame_history_ms);
    } else if (hud_overlay_mode == 4u && g_has_export_ui) {
        DrawM5ExportPakOverlay(g_export_ui);
    } else if (hud_overlay_mode == 5u && g_has_net_ui) {
        DrawM6NetCoDevOverlay(g_net_ui, g_collab_badges);
    } else if (hud_overlay_mode == 6u) {
        DrawM6QuickGuideOverlay();
    } else if (hud_overlay_mode == 7u && g_has_hub_sdk_ui) {
        DrawM7BloodHubOverlay(g_hub_sdk_ui, g_ext_infos);
    } else if (hud_overlay_mode == 8u && g_has_hub_sdk_ui) {
        DrawM7ExtensionsOverlay(g_hub_sdk_ui, g_ext_infos);
    }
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
        g_world_ui = *world_ui;
        g_has_world_ui = true;
        world_ui->act_erode = 0u;
        world_ui->act_bake_nav = 0u;
        world_ui->act_rebind_demo = 0u;
    } else {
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
        prof_ui->act_export_trace = 0u;
        prof_ui->act_reset_stats = 0u;
        prof_ui->span_us[6] = g_last_gpu_pbr_us;
        prof_ui->span_us[7] = g_last_gpu_post_us;
        prof_ui->gpu_frame_us = g_last_gpu_pbr_us + g_last_gpu_post_us;
        g_prof_ui = *prof_ui;
        g_has_prof_ui = true;
    } else {
        g_prof_ui = ProfilerState{};
        g_has_prof_ui = false;
    }

    if (export_ui) {
        export_ui->act_run_export = 0u;
        export_ui->act_verify_pak = 0u;
        g_export_ui = *export_ui;
        g_has_export_ui = true;
    } else {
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
        net_ui->act_simulate_wan = 0u;
        net_ui->act_spawn_pin = 0u;
        net_ui->act_toggle_multi_pie = 0u;
        net_ui->act_send_chat = 0u;
        g_net_ui = *net_ui;
        g_has_net_ui = true;
    } else {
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
        hub_sdk_ui->act_launch_kit = 0u;
        hub_sdk_ui->act_scaffold_kit = 0u;
        hub_sdk_ui->act_toggle_ext_idx = 255u;
        g_hub_sdk_ui = *hub_sdk_ui;
        g_has_hub_sdk_ui = true;
    } else {
        g_hub_sdk_ui = HubSdkState{};
        g_has_hub_sdk_ui = false;
    }
}

uint32_t gfx_pick_entity(int32_t mouse_x, int32_t mouse_y) {
    if (mouse_x < 0 || mouse_x >= g_width || mouse_y < 0 || mouse_y >= g_height) {
        return kNoEntityId;
    }
    if (g_pick_buf.empty()) return kNoEntityId;
    const size_t idx = static_cast<size_t>(mouse_y) * static_cast<size_t>(g_width) + static_cast<size_t>(mouse_x);
    return g_pick_buf[idx];
}

int32_t gfx_readback_rgba(uint8_t* out_rgba, size_t out_len, int32_t width, int32_t height) {
    if (!out_rgba || width <= 0 || height <= 0) return -1;
    if (width != g_width || height != g_height || g_framebuffer.empty()) return -1;

    const size_t w = static_cast<size_t>(width);
    const size_t h = static_cast<size_t>(height);
    if (w > std::numeric_limits<size_t>::max() / 4u / h) return -1;

    const size_t expected = w * h * 4u;
    if (out_len < expected || expected != g_framebuffer.size()) return -1;

    std::memcpy(out_rgba, g_framebuffer.data(), expected);
    return 0;
}

void gfx_shutdown(void) {
    std::vector<uint8_t>().swap(g_framebuffer);
    std::vector<float>().swap(g_depth_buf);
    std::vector<float>().swap(g_view_dist_buf);
    std::vector<uint32_t>().swap(g_pick_buf);
    std::vector<Vec3>().swap(g_hdr_buf);
    std::vector<Vec3>().swap(g_bloom_a);
    std::vector<Vec3>().swap(g_bloom_b);
    std::vector<GBufferPixel>().swap(g_gbuf);
    std::vector<uint8_t>().swap(g_gbuf_valid);
    std::vector<size_t>().swap(g_sprite_order);
    std::vector<ParticleInstance>().swap(g_particles);
    std::vector<DebugLine3D>().swap(g_debug_lines);
    std::vector<UiQuad2D>().swap(g_ui_quads);
    g_world_ui = WorldStudioState{};
    g_has_world_ui = false;
    std::vector<float>().swap(g_frame_history_ms);
    g_prof_ui = ProfilerState{};
    g_export_ui = ExportPakState{};
    g_has_prof_ui = false;
    g_has_export_ui = false;
    std::vector<CollaboratorBadge>().swap(g_collab_badges);
    g_net_ui = NetCoDevState{};
    g_has_net_ui = false;
    std::vector<ExtensionInfo>().swap(g_ext_infos);
    g_hub_sdk_ui = HubSdkState{};
    g_has_hub_sdk_ui = false;
    g_last_gpu_pbr_us = 0.0f;
    g_last_gpu_post_us = 0.0f;
    g_meshes.clear();
    g_textures.clear();
    g_width = 0;
    g_height = 0;
    g_bloom_w = 0;
    g_bloom_h = 0;
}

int32_t audio_init(uint32_t sample_rate, uint32_t block_frames) {
    if (sample_rate < 8000u || sample_rate > 192000u || block_frames == 0u || block_frames > 16384u) {
        return -1;
    }
    std::lock_guard<std::mutex> lock(g_audio_mutex);
    g_audio_ring.assign(kAudioRingSamples, 0.0f);
    g_audio_read_idx = 0u;
    g_audio_write_idx = 0u;
    g_audio_count = 0u;
    g_audio_sample_rate = sample_rate;
    g_audio_block_frames = block_frames;
    g_audio_initialized = true;
    return 0;
}

int32_t audio_submit_pcm(const float* stereo_interleaved, size_t sample_count) {
    if (sample_count > 0u && !stereo_interleaved) return -1;
    if ((sample_count % 2u) != 0u) return -1;

    std::lock_guard<std::mutex> lock(g_audio_mutex);
    if (!g_audio_initialized || g_audio_ring.size() != kAudioRingSamples) return -1;
    if (sample_count == 0u) return 0;

    size_t start_offset = 0u;
    size_t to_write = sample_count;
    if (to_write >= kAudioRingSamples) {
        // Keep the latest full ring capacity on stereo-frame boundaries.
        start_offset = to_write - kAudioRingSamples;
        to_write = kAudioRingSamples;
        g_audio_read_idx = 0u;
        g_audio_write_idx = 0u;
        g_audio_count = 0u;
    } else if (g_audio_count + to_write > kAudioRingSamples) {
        const size_t drop = (g_audio_count + to_write) - kAudioRingSamples;
        g_audio_read_idx = (g_audio_read_idx + drop) % kAudioRingSamples;
        g_audio_count -= drop;
    }

    for (size_t i = 0u; i < to_write; ++i) {
        const float raw = stereo_interleaved[start_offset + i];
        const float clean = std::isfinite(raw) ? std::clamp(raw, -1.0f, 1.0f) : 0.0f;
        g_audio_ring[g_audio_write_idx] = clean;
        g_audio_write_idx = (g_audio_write_idx + 1u) % kAudioRingSamples;
    }
    g_audio_count += to_write;
    return 0;
}

int32_t audio_read_captured_pcm(float* out_stereo, size_t sample_count) {
    if (sample_count > 0u && !out_stereo) return -1;

    std::lock_guard<std::mutex> lock(g_audio_mutex);
    if (!g_audio_initialized || g_audio_ring.size() != kAudioRingSamples) return -1;
    if (sample_count == 0u) return 0;

    const size_t max_i32 = static_cast<size_t>(std::numeric_limits<int32_t>::max());
    size_t to_read = std::min({sample_count, g_audio_count, max_i32});
    to_read &= ~static_cast<size_t>(1u); // preserve L/R stereo alignment

    for (size_t i = 0u; i < to_read; ++i) {
        out_stereo[i] = g_audio_ring[g_audio_read_idx];
        g_audio_read_idx = (g_audio_read_idx + 1u) % kAudioRingSamples;
    }
    g_audio_count -= to_read;
    return static_cast<int32_t>(to_read);
}

void audio_shutdown(void) {
    std::lock_guard<std::mutex> lock(g_audio_mutex);
    std::vector<float>().swap(g_audio_ring);
    g_audio_read_idx = 0u;
    g_audio_write_idx = 0u;
    g_audio_count = 0u;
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

    void* dl = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!dl) {
        release_slot();
        return -3;
    }

    PluginSlot loaded{};
    loaded.active = true;
    loaded.dl_handle = dl;
    if (!LoadSymbol(dl, "plugin_abi_version", loaded.fn_abi_version) ||
        !LoadSymbol(dl, "plugin_init", loaded.fn_init) ||
        !LoadSymbol(dl, "plugin_step", loaded.fn_step) ||
        !LoadSymbol(dl, "plugin_snapshot_save", loaded.fn_snapshot_save) ||
        !LoadSymbol(dl, "plugin_snapshot_load", loaded.fn_snapshot_load) ||
        !LoadSymbol(dl, "plugin_shutdown", loaded.fn_shutdown)) {
        dlclose(dl);
        release_slot();
        return -4;
    }

    if (loaded.fn_abi_version() != kExpectedPluginAbi) {
        dlclose(dl);
        release_slot();
        return -5;
    }

    const uint64_t hot_handle = loaded.fn_init();
    if (hot_handle == 0u) {
        dlclose(dl);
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

    PluginSlot slot{};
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
    if (slot.dl_handle) {
        dlclose(slot.dl_handle);
    }
}

} // extern "C"
