#include "blood_engine_abi.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <unordered_map>
#include <vector>

// Complementary ABI sanity checks referencing blood_engine_abi.h directly.
static_assert(sizeof(MeshVertex) == 32 && alignof(MeshVertex) == 4, "MeshVertex ABI mismatch");
static_assert(sizeof(RenderInstance) == 96 && alignof(RenderInstance) == 4, "RenderInstance ABI mismatch");
static_assert(sizeof(CameraFrame) == 160 && alignof(CameraFrame) == 4, "CameraFrame ABI mismatch");
static_assert(sizeof(InputSnapshot) == 60 && alignof(InputSnapshot) == 4, "InputSnapshot ABI mismatch");
static_assert(sizeof(EditorUiState) == 112 && alignof(EditorUiState) == 8, "EditorUiState ABI mismatch");
static_assert(sizeof(HierarchyItem) == 48 && alignof(HierarchyItem) == 4, "HierarchyItem ABI mismatch");
static_assert(sizeof(AssetEntry) == 80 && alignof(AssetEntry) == 4, "AssetEntry ABI mismatch");
static_assert(sizeof(ConsoleEntry) == 132 && alignof(ConsoleEntry) == 1, "ConsoleEntry ABI mismatch");

namespace {

constexpr uint32_t kMaxInstances = 8192u;
constexpr uint32_t kNoEntityId = 0xFFFFFFFFu;
constexpr float kPi = 3.14159265358979323846f;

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

struct MaterialParams {
    Vec3 albedo;
    float metallic;
    float roughness;
    float emissive;
    uint32_t entity_id;
    bool is_selected;
};

struct LightParams {
    Vec3 eye;
    Vec3 sun_dir;
    Vec3 sun_color;
};

int32_t g_width = 0;
int32_t g_height = 0;
std::vector<uint8_t> g_framebuffer;
std::vector<float> g_depth_buf;
std::vector<uint32_t> g_pick_buf;
std::unordered_map<uint32_t, GpuMesh> g_meshes;

uint8_t LinearToSrgbU8(float c) {
    const float clamped = Clamp01(c);
    const float srgb = (clamped <= 0.0031308f)
        ? (clamped * 12.92f)
        : (1.055f * std::pow(clamped, 1.0f / 2.4f) - 0.055f);
    return static_cast<uint8_t>(Clamp01(srgb) * 255.0f + 0.5f);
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
    // Works for rotations and positive non-uniform scales; normalize handles det scale.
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
// mode 0: z >= 0 (far plane in reverse-Z, near plane in forward-Z)
// mode 1: w - z >= 0 (near plane in reverse-Z, far plane in forward-Z)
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

void ClearBuffers() {
    const Vec3 zenith{0.022f, 0.028f, 0.048f};
    const Vec3 horizon{0.088f, 0.108f, 0.158f};
    const Vec3 nadir{0.030f, 0.034f, 0.050f};

    const float inv_h = (g_height > 1) ? (1.0f / static_cast<float>(g_height - 1)) : 1.0f;
    for (int32_t y = 0; y < g_height; ++y) {
        const float v = static_cast<float>(y) * inv_h;
        Vec3 sky{};
        if (v < 0.62f) {
            const float t = std::pow(Clamp01(v / 0.62f), 1.35f);
            sky = Lerp(zenith, horizon, t);
        } else {
            const float t = std::pow(Clamp01((v - 0.62f) / 0.38f), 0.90f);
            sky = Lerp(horizon, nadir, t);
        }
        const uint8_t r = LinearToSrgbU8(sky.x);
        const uint8_t g = LinearToSrgbU8(sky.y);
        const uint8_t b = LinearToSrgbU8(sky.z);
        const size_t row = static_cast<size_t>(y) * static_cast<size_t>(g_width) * 4u;
        for (int32_t x = 0; x < g_width; ++x) {
            const size_t base = row + static_cast<size_t>(x) * 4u;
            g_framebuffer[base + 0] = r;
            g_framebuffer[base + 1] = g;
            g_framebuffer[base + 2] = b;
            g_framebuffer[base + 3] = 255u;
        }
    }

    // Reverse-Z clears depth to 0.0 (far plane) and pick IDs to 0xFFFFFFFF (miss).
    std::fill(g_depth_buf.begin(), g_depth_buf.end(), 0.0f);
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

    // Soft overhead studio softbox + opposite rim panel for convincing metallic highlights.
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

Vec3 ShadePbr(const Vec3& world_pos, const Vec3& world_n, const MaterialParams& mat, const LightParams& light) {
    const Vec3 v = Normalize(light.eye - world_pos, Vec3{0.0f, 0.0f, 1.0f});
    Vec3 n = Normalize(world_n);
    if (Dot(n, v) < 0.0f) {
        n = n * -1.0f;
    }

    const float roughness = std::clamp(mat.roughness, 0.045f, 1.0f);
    const float metallic = Clamp01(mat.metallic);
    const Vec3 f0 = Lerp(Vec3{0.04f, 0.04f, 0.04f}, mat.albedo, metallic);

    Vec3 color = EvalDirectLight(n, v, light.sun_dir, light.sun_color, mat.albedo, metallic, roughness, f0);

    // Cool opposite studio fill light so shadowed curvature reads cleanly.
    const Vec3 fill_dir = Normalize(Vec3{-0.65f, 0.38f, -0.58f});
    const Vec3 fill_col = Vec3{0.42f, 0.56f, 0.88f};
    color = color + EvalDirectLight(n, v, fill_dir, fill_col, mat.albedo, metallic, roughness, f0);

    // Hemisphere diffuse + studio environment specular reflection.
    const float hemi = n.y * 0.5f + 0.5f;
    const Vec3 hemi_col = Lerp(Vec3{0.05f, 0.055f, 0.075f}, Vec3{0.22f, 0.28f, 0.42f}, hemi);
    const float ndotv = std::max(Dot(n, v), 1e-4f);
    const Vec3 f_env = FresnelSchlickRoughness(ndotv, f0, roughness);
    const Vec3 kd_env{
        (1.0f - f_env.x) * (1.0f - metallic),
        (1.0f - f_env.y) * (1.0f - metallic),
        (1.0f - f_env.z) * (1.0f - metallic),
    };
    const Vec3 refl = Reflect(v * -1.0f, n);
    const Vec3 env_spec = EvalStudioEnv(refl, roughness) * f_env * (1.0f - roughness * 0.35f);
    color = color + (kd_env * mat.albedo * hemi_col) * 0.85f + env_spec;

    // Emissive contribution.
    if (mat.emissive > 0.0f) {
        color = color + mat.albedo * mat.emissive;
    }

    // Selection highlight rim + warm subtle tint.
    if (mat.is_selected) {
        const float rim = std::pow(Clamp01(1.0f - ndotv), 2.2f);
        const Vec3 sel_tint{1.0f, 0.72f, 0.16f};
        color = Lerp(color, color + sel_tint * 0.25f, 0.45f) + sel_tint * (rim * 1.15f);
    }

    return AcesFilmic(color);
}

void RasterizeTriangle(const ScreenVertex& v0_in, const ScreenVertex& v1_in, const ScreenVertex& v2_in,
                       const MaterialParams& mat, const LightParams& light) {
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

                const Vec3 shaded = ShadePbr(world_pos, world_n, mat, light);
                g_depth_buf[idx] = z;
                g_pick_buf[idx] = mat.entity_id;

                const size_t base = idx * 4u;
                g_framebuffer[base + 0] = LinearToSrgbU8(shaded.x);
                g_framebuffer[base + 1] = LinearToSrgbU8(shaded.y);
                g_framebuffer[base + 2] = LinearToSrgbU8(shaded.z);
                g_framebuffer[base + 3] = 255u;
            }
        }
    }
}

void DrawGridSegment(const float view_proj[16], const Vec3& a, const Vec3& b,
                     const Vec3& eye, uint8_t cr, uint8_t cg, uint8_t cb, float base_alpha) {
    // Subdivide lines so distance fade is smooth and clipping is accurate.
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

        // Clip segment against w >= 1e-4, z >= 0, w - z >= 0.
        auto clip_seg = [](float& ax, float& ay, float& az, float& aw,
                           float& bx, float& by, float& bz, float& bw,
                           float da, float db) -> bool {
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
        };

        if (!clip_seg(c0x, c0y, c0z, c0w, c1x, c1y, c1z, c1w, c0w - 1e-4f, c1w - 1e-4f)) continue;
        if (!clip_seg(c0x, c0y, c0z, c0w, c1x, c1y, c1z, c1w, c0z, c1z)) continue;
        if (!clip_seg(c0x, c0y, c0z, c0w, c1x, c1y, c1z, c1w, c0w - c0z, c1w - c1z)) continue;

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
            // Slight depth lift on y=0.004 avoids z-fighting with ground plane while staying behind objects.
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

void DrawFloorGrid(const CameraFrame& cam) {
    constexpr float kExtent = 16.0f;
    constexpr float kGridY = 0.004f;
    const Vec3 eye{cam.eye_x, cam.eye_y, cam.eye_z};

    for (int i = -16; i <= 16; ++i) {
        const float f = static_cast<float>(i);
        const bool is_origin = (i == 0);
        const bool is_major = (i % 4 == 0);

        if (is_origin) {
            // Red X axis (z = 0) and Blue Z axis (x = 0).
            DrawGridSegment(cam.view_proj, Vec3{-kExtent, kGridY, 0.0f}, Vec3{kExtent, kGridY, 0.0f},
                            eye, 232u, 72u, 82u, 0.85f);
            DrawGridSegment(cam.view_proj, Vec3{0.0f, kGridY, -kExtent}, Vec3{0.0f, kGridY, kExtent},
                            eye, 72u, 132u, 240u, 0.85f);
        } else {
            const uint8_t cr = is_major ? 96u : 68u;
            const uint8_t cg = is_major ? 108u : 78u;
            const uint8_t cb = is_major ? 132u : 98u;
            const float alpha = is_major ? 0.50f : 0.28f;
            DrawGridSegment(cam.view_proj, Vec3{-kExtent, kGridY, f}, Vec3{kExtent, kGridY, f},
                            eye, cr, cg, cb, alpha);
            DrawGridSegment(cam.view_proj, Vec3{f, kGridY, -kExtent}, Vec3{f, kGridY, kExtent},
                            eye, cr, cg, cb, alpha);
        }
    }
}

// Compact 5x7 uppercase bitmap font (row-major bits, bit 4 is leftmost pixel).
struct Glyph5x7 {
    char ch;
    uint8_t rows[7];
};

const std::array<Glyph5x7, 49> kFont = {{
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

void DrawStudioChrome(uint32_t entity_count, uint32_t draw_calls, uint32_t tri_count,
                      uint64_t frame_heap_allocs, uint8_t gizmo_mode, uint8_t is_playing,
                      uint8_t is_paused, float fps, float frame_ms) {
    // Skip chrome on tiny synthetic unit-test framebuffers.
    if (g_width < 320 || g_height < 120) return;

    const int32_t scale = (g_width >= 960 && g_height >= 480) ? 2 : 1;
    const int32_t top_h = (scale == 2) ? 28 : 16;
    const int32_t bot_h = (scale == 2) ? 24 : 15;
    const int32_t text_pad_x = (scale == 2) ? 14 : 6;
    const int32_t top_text_y = (top_h - 7 * scale) / 2;
    const int32_t bot_text_y = g_height - bot_h + (bot_h - 7 * scale) / 2;

    // Outer 1px bezel & subtle top/bottom dark-slate bars keeping viewport open.
    BlendRect(0, 0, g_width, top_h, 13u, 17u, 26u, 0.90f);
    BlendRect(0, top_h, g_width, top_h + 1, 52u, 66u, 90u, 0.95f);

    BlendRect(0, g_height - bot_h, g_width, g_height, 13u, 17u, 26u, 0.90f);
    BlendRect(0, g_height - bot_h - 1, g_width, g_height - bot_h, 52u, 66u, 90u, 0.95f);

    BlendRect(0, top_h, 1, g_height - bot_h, 40u, 52u, 72u, 0.85f);
    BlendRect(g_width - 1, top_h, g_width, g_height - bot_h, 40u, 52u, 72u, 0.85f);

    // Subtle crimson accent pill on left of title.
    BlendRect(text_pad_x, top_text_y, text_pad_x + (scale == 2 ? 6 : 3), top_text_y + 7 * scale,
              214u, 56u, 82u, 1.0f);
    DrawText(text_pad_x + (scale == 2 ? 14 : 7), top_text_y,
             "BLOOD STUDIO v0.1 | M1 | REVERSE-Z PBR", scale, 224u, 232u, 245u);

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
        std::snprintf(right_buf, sizeof(right_buf), "GIZMO:%s | %llu ALLOC/F",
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

    char status_buf[128];
    if (fps > 0.0f) {
        std::snprintf(status_buf, sizeof(status_buf),
                      "%u ENTITIES | %u DC | %u TRIS | %llu ALLOC/F | %.1f FPS (%.2f MS)",
                      entity_count, draw_calls, tri_count,
                      static_cast<unsigned long long>(frame_heap_allocs),
                      static_cast<double>(fps),
                      static_cast<double>(frame_ms));
    } else {
        std::snprintf(status_buf, sizeof(status_buf),
                      "%u ENTITIES | %u DC | %u TRIS | %llu ALLOC/F",
                      entity_count, draw_calls, tri_count,
                      static_cast<unsigned long long>(frame_heap_allocs));
    }
    DrawText(text_pad_x, bot_text_y, status_buf, scale, 168u, 182u, 206u);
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
    g_framebuffer.resize(w * h * 4u);
    g_depth_buf.resize(w * h);
    g_pick_buf.resize(w * h);
    g_meshes.clear();
    ClearBuffers();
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

void gfx_poll_input(InputSnapshot* out) {
    if (!out) return;
    std::memset(out, 0, sizeof(InputSnapshot));
    out->viewport_w = g_width;
    out->viewport_h = g_height;
    out->hovered_entity_id = kNoEntityId;
}

void gfx_submit_frame(const CameraFrame* cam, const RenderInstance* instances, size_t inst_count,
                      const HierarchyItem* hierarchy, size_t hier_count,
                      const AssetEntry* assets, size_t asset_count,
                      const ConsoleEntry* logs, size_t log_count,
                      EditorUiState* ui) {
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
    }

    if (!cam || g_width <= 0 || g_height <= 0 || g_framebuffer.empty()) return;

    ClearBuffers();

    const float fw = static_cast<float>(g_width);
    const float fh = static_cast<float>(g_height);
    const Vec3 sun_dir = Normalize(Vec3{cam->sun_dx, cam->sun_dy, cam->sun_dz},
                                   Normalize(Vec3{0.52f, 0.80f, 0.42f}));
    const float sun_int = std::max(cam->sun_intensity, 0.0f);
    const LightParams light{
        Vec3{cam->eye_x, cam->eye_y, cam->eye_z},
        sun_dir,
        Vec3{1.00f, 0.96f, 0.89f} * sun_int,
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

            const Mat3 normal_mat = ComputeNormalMatrix(inst);
            const MaterialParams mat{
                Vec3{Clamp01(inst.r), Clamp01(inst.g), Clamp01(inst.b)},
                inst.metallic,
                inst.roughness,
                inst.emissive,
                inst.entity_id,
                (inst.entity_id != kNoEntityId) && (inst.entity_id == selected_id),
            };

            draw_calls++;
            const size_t mesh_tris = mesh.indices.size() / 3u;
            tri_count += static_cast<uint32_t>(mesh_tris);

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
                    RasterizeTriangle(sv[0], sv[v], sv[v + 1], mat, light);
                }
            }
        }
    }

    DrawFloorGrid(*cam);

    const uint32_t display_entities = (ui_entity_count > 0u)
        ? ui_entity_count
        : static_cast<uint32_t>(std::min<size_t>(inst_count, kMaxInstances));
    DrawStudioChrome(display_entities, draw_calls, tri_count, frame_heap_allocs,
                     gizmo_mode, is_playing, is_paused, fps, frame_ms);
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
    std::vector<uint32_t>().swap(g_pick_buf);
    g_meshes.clear();
    g_width = 0;
    g_height = 0;
}

} // extern "C"
