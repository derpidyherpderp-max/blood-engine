#include "blood_engine_abi.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

static_assert(sizeof(RenderInstance) == 36, "RenderInstance must be 36 bytes");
static_assert(sizeof(CameraState) == 20, "CameraState must be 20 bytes");
static_assert(sizeof(NodeData) == 48, "NodeData must be 48 bytes");
static_assert(sizeof(InputSnapshot) == 48, "InputSnapshot must be 48 bytes");
static_assert(sizeof(EditorUiState) == 52, "EditorUiState must be 52 bytes");

namespace {

constexpr uint32_t MAX_INSTANCES = 4096;

// Matches d3d12_backend.cpp clear color {0.05f, 0.04f, 0.08f, 1.0f} -> RGBA8.
constexpr uint8_t kClearR = 13;
constexpr uint8_t kClearG = 10;
constexpr uint8_t kClearB = 20;
constexpr uint8_t kClearA = 255;

struct Vertex {
    float px, py, pz;
    float nx, ny, nz;
};

struct Vec4 {
    float x, y, z, w;
};

struct ScreenVert {
    float sx, sy, ndc_z;
};

// Exact 36-vertex cube table matching native/d3d12_backend.cpp.
const Vertex kCubeVerts[36] = {
    {-0.5f,-0.5f, 0.5f, 0,0, 1}, { 0.5f,-0.5f, 0.5f, 0,0, 1}, { 0.5f, 0.5f, 0.5f, 0,0, 1},
    {-0.5f,-0.5f, 0.5f, 0,0, 1}, { 0.5f, 0.5f, 0.5f, 0,0, 1}, {-0.5f, 0.5f, 0.5f, 0,0, 1},
    { 0.5f,-0.5f,-0.5f, 0,0,-1}, {-0.5f,-0.5f,-0.5f, 0,0,-1}, {-0.5f, 0.5f,-0.5f, 0,0,-1},
    { 0.5f,-0.5f,-0.5f, 0,0,-1}, {-0.5f, 0.5f,-0.5f, 0,0,-1}, { 0.5f, 0.5f,-0.5f, 0,0,-1},
    { 0.5f,-0.5f, 0.5f, 1,0, 0}, { 0.5f,-0.5f,-0.5f, 1,0, 0}, { 0.5f, 0.5f,-0.5f, 1,0, 0},
    { 0.5f,-0.5f, 0.5f, 1,0, 0}, { 0.5f, 0.5f,-0.5f, 1,0, 0}, { 0.5f, 0.5f, 0.5f, 1,0, 0},
    {-0.5f,-0.5f,-0.5f,-1,0, 0}, {-0.5f,-0.5f, 0.5f,-1,0, 0}, {-0.5f, 0.5f, 0.5f,-1,0, 0},
    {-0.5f,-0.5f,-0.5f,-1,0, 0}, {-0.5f, 0.5f, 0.5f,-1,0, 0}, {-0.5f, 0.5f,-0.5f,-1,0, 0},
    {-0.5f, 0.5f, 0.5f, 0,1, 0}, { 0.5f, 0.5f, 0.5f, 0,1, 0}, { 0.5f, 0.5f,-0.5f, 0,1, 0},
    {-0.5f, 0.5f, 0.5f, 0,1, 0}, { 0.5f, 0.5f,-0.5f, 0,1, 0}, {-0.5f, 0.5f,-0.5f, 0,1, 0},
    {-0.5f,-0.5f,-0.5f, 0,-1,0}, { 0.5f,-0.5f,-0.5f, 0,-1,0}, { 0.5f,-0.5f, 0.5f, 0,-1,0},
    {-0.5f,-0.5f,-0.5f, 0,-1,0}, { 0.5f,-0.5f, 0.5f, 0,-1,0}, {-0.5f,-0.5f, 0.5f, 0,-1,0},
};

int32_t g_width = 0;
int32_t g_height = 0;
std::vector<uint8_t> g_framebuffer;
std::vector<float> g_depth_buf;
std::vector<NodeData> g_loaded_nodes;

// Exact left-handed Y-up +Z forward view-projection matrix matching d3d12_backend.cpp.
void BuildViewProj(const CameraState& cam, float aspect, float out[16]) {
    const float cp = std::cos(cam.pitch);
    const float sp = std::sin(cam.pitch);
    const float cy = std::cos(cam.yaw);
    const float sy = std::sin(cam.yaw);
    const float fx = cp * sy;
    const float fy = sp;
    const float fz = cp * cy;

    float rx = fz;
    const float ry = 0.0f;
    float rz = -fx;
    const float rlen = std::sqrt(rx * rx + rz * rz);
    if (rlen > 1e-5f) {
        rx /= rlen;
        rz /= rlen;
    }

    const float ux = fy * rz - fz * ry;
    const float uy = fz * rx - fx * rz;
    const float uz = fx * ry - fy * rx;

    const float view[16] = {
        rx, ux, fx, 0.0f,
        ry, uy, fy, 0.0f,
        rz, uz, fz, 0.0f,
        -(rx * cam.x + ry * cam.y + rz * cam.z),
        -(ux * cam.x + uy * cam.y + uz * cam.z),
        -(fx * cam.x + fy * cam.y + fz * cam.z),
        1.0f
    };

    const float fov = 60.0f * (3.14159265f / 180.0f);
    const float ys = 1.0f / std::tan(fov * 0.5f);
    const float xs = ys / aspect;
    const float zn = 0.1f;
    const float zf = 200.0f;
    const float proj[16] = {
        xs,   0.0f, 0.0f,                   0.0f,
        0.0f, ys,   0.0f,                   0.0f,
        0.0f, 0.0f, zf / (zf - zn),         1.0f,
        0.0f, 0.0f, -zn * zf / (zf - zn),   0.0f
    };

    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += view[r * 4 + k] * proj[k * 4 + c];
            }
            out[r * 4 + c] = sum;
        }
    }
}

Vec4 MulRowVec4Mat4(float wx, float wy, float wz, const float m[16]) {
    return Vec4{
        wx * m[0] + wy * m[4] + wz * m[8]  + m[12],
        wx * m[1] + wy * m[5] + wz * m[9]  + m[13],
        wx * m[2] + wy * m[6] + wz * m[10] + m[14],
        wx * m[3] + wy * m[7] + wz * m[11] + m[15]
    };
}

Vec4 LerpVec4(const Vec4& a, const Vec4& b, float t) {
    return Vec4{
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t,
        a.w + (b.w - a.w) * t
    };
}

int ClipPolygonPlane(const Vec4* in_verts, int in_count, Vec4* out_verts, bool clip_far) {
    if (in_count == 0) return 0;
    int out_count = 0;
    Vec4 prev = in_verts[in_count - 1];
    // Near plane: z >= 0; far plane: w - z >= 0.
    float prev_dist = clip_far ? (prev.w - prev.z) : prev.z;

    for (int i = 0; i < in_count; ++i) {
        const Vec4 curr = in_verts[i];
        const float curr_dist = clip_far ? (curr.w - curr.z) : curr.z;
        const bool prev_in = prev_dist >= 0.0f;
        const bool curr_in = curr_dist >= 0.0f;

        if (curr_in) {
            if (!prev_in) {
                const float denom = prev_dist - curr_dist;
                const float t = (std::fabs(denom) > 1e-8f) ? (prev_dist / denom) : 0.0f;
                out_verts[out_count++] = LerpVec4(prev, curr, t);
            }
            out_verts[out_count++] = curr;
        } else if (prev_in) {
            const float denom = prev_dist - curr_dist;
            const float t = (std::fabs(denom) > 1e-8f) ? (prev_dist / denom) : 0.0f;
            out_verts[out_count++] = LerpVec4(prev, curr, t);
        }

        prev = curr;
        prev_dist = curr_dist;
    }
    return out_count;
}

uint8_t FloatToU8(float v) {
    const float clamped = std::clamp(v, 0.0f, 1.0f);
    return static_cast<uint8_t>(clamped * 255.0f + 0.5f);
}

float EdgeFunction(float ax, float ay, float bx, float by, float px, float py) {
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

void ClearBuffers() {
    const size_t pixel_count = static_cast<size_t>(g_width) * static_cast<size_t>(g_height);
    for (size_t i = 0; i < pixel_count; ++i) {
        const size_t base = i * 4u;
        g_framebuffer[base + 0] = kClearR;
        g_framebuffer[base + 1] = kClearG;
        g_framebuffer[base + 2] = kClearB;
        g_framebuffer[base + 3] = kClearA;
    }
    std::fill(g_depth_buf.begin(), g_depth_buf.end(), 1.0f);
}

void RasterizeTriangle(const ScreenVert& v0_in, const ScreenVert& v1_in, const ScreenVert& v2_in,
                       uint8_t cr, uint8_t cg, uint8_t cb) {
    ScreenVert v0 = v0_in;
    ScreenVert v1 = v1_in;
    ScreenVert v2 = v2_in;

    float area = EdgeFunction(v0.sx, v0.sy, v1.sx, v1.sy, v2.sx, v2.sy);
    if (std::fabs(area) < 1e-6f) return;

    // Double-sided rasterization matching D3D12_CULL_MODE_NONE.
    if (area < 0.0f) {
        std::swap(v1, v2);
        area = -area;
    }
    const float inv_area = 1.0f / area;

    const float min_xf = std::min({v0.sx, v1.sx, v2.sx});
    const float max_xf = std::max({v0.sx, v1.sx, v2.sx});
    const float min_yf = std::min({v0.sy, v1.sy, v2.sy});
    const float max_yf = std::max({v0.sy, v1.sy, v2.sy});

    const int min_x = std::max(0, static_cast<int>(std::floor(min_xf)));
    const int max_x = std::min(g_width - 1, static_cast<int>(std::ceil(max_xf)));
    const int min_y = std::max(0, static_cast<int>(std::floor(min_yf)));
    const int max_y = std::min(g_height - 1, static_cast<int>(std::ceil(max_yf)));

    for (int py = min_y; py <= max_y; ++py) {
        const float sample_y = static_cast<float>(py) + 0.5f;
        const size_t row_off = static_cast<size_t>(py) * static_cast<size_t>(g_width);

        for (int px = min_x; px <= max_x; ++px) {
            const float sample_x = static_cast<float>(px) + 0.5f;

            const float w0 = EdgeFunction(v1.sx, v1.sy, v2.sx, v2.sy, sample_x, sample_y);
            const float w1 = EdgeFunction(v2.sx, v2.sy, v0.sx, v0.sy, sample_x, sample_y);
            const float w2 = EdgeFunction(v0.sx, v0.sy, v1.sx, v1.sy, sample_x, sample_y);

            if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;

            // D3D12 perspective depth ndc_z = a + b*(1/w) is exact under screen-space barycentrics.
            const float b0 = w0 * inv_area;
            const float b1 = w1 * inv_area;
            const float b2 = w2 * inv_area;
            const float z = b0 * v0.ndc_z + b1 * v1.ndc_z + b2 * v2.ndc_z;

            if (z < 0.0f || z > 1.0f) continue;

            const size_t idx = row_off + static_cast<size_t>(px);
            if (z < g_depth_buf[idx]) {
                g_depth_buf[idx] = z;
                const size_t base = idx * 4u;
                g_framebuffer[base + 0] = cr;
                g_framebuffer[base + 1] = cg;
                g_framebuffer[base + 2] = cb;
                g_framebuffer[base + 3] = 255;
            }
        }
    }
}

void ComputeLightDir(float& lx, float& ly, float& lz) {
    const float raw_x = 0.45f;
    const float raw_y = 0.85f;
    const float raw_z = -0.35f;
    const float len = std::sqrt(raw_x * raw_x + raw_y * raw_y + raw_z * raw_z);
    lx = raw_x / len;
    ly = raw_y / len;
    lz = raw_z / len;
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
    ClearBuffers();
    return 0;
}

void gfx_poll_input(InputSnapshot* out) {
    if (!out) return;
    std::memset(out, 0, sizeof(InputSnapshot));
    out->viewport_w = g_width;
    out->viewport_h = g_height;
}

void gfx_submit_frame(const CameraState* cam, const RenderInstance* instances, size_t count, EditorUiState* ui) {
    if (ui) {
        ui->sel_changed     = 0;
        ui->act_spawn       = 0;
        ui->act_duplicate   = 0;
        ui->act_delete      = 0;
        ui->act_toggle_play = 0;
        ui->act_save        = 0;
        ui->act_load        = 0;
    }

    if (!cam || g_width <= 0 || g_height <= 0 || g_framebuffer.empty()) return;

    ClearBuffers();

    if (count == 0 || !instances) return;
    if (count > MAX_INSTANCES) count = MAX_INSTANCES;

    const float fw = static_cast<float>(g_width);
    const float fh = static_cast<float>(g_height);
    const float aspect = fw / fh;
    float view_proj[16];
    BuildViewProj(*cam, aspect, view_proj);

    float lx = 0.0f;
    float ly = 0.0f;
    float lz = 0.0f;
    ComputeLightDir(lx, ly, lz);

    for (size_t inst_i = 0; inst_i < count; ++inst_i) {
        const RenderInstance& inst = instances[inst_i];

        for (int tri = 0; tri < 12; ++tri) {
            const Vertex& a = kCubeVerts[tri * 3 + 0];
            const Vertex& b = kCubeVerts[tri * 3 + 1];
            const Vertex& c = kCubeVerts[tri * 3 + 2];

            // Flat face normal matches kCubeVerts (normalized unit axis).
            const float nlen = std::sqrt(a.nx * a.nx + a.ny * a.ny + a.nz * a.nz);
            const float nx = (nlen > 1e-6f) ? (a.nx / nlen) : 0.0f;
            const float ny = (nlen > 1e-6f) ? (a.ny / nlen) : 1.0f;
            const float nz = (nlen > 1e-6f) ? (a.nz / nlen) : 0.0f;
            const float ndl = std::max(nx * lx + ny * ly + nz * lz, 0.0f);
            const float shade = 0.28f + 0.72f * ndl;

            const uint8_t cr = FloatToU8(inst.r * shade);
            const uint8_t cg = FloatToU8(inst.g * shade);
            const uint8_t cb = FloatToU8(inst.b * shade);

            const Vec4 clip_in[3] = {
                MulRowVec4Mat4(a.px * inst.sx + inst.x, a.py * inst.sy + inst.y, a.pz * inst.sz + inst.z, view_proj),
                MulRowVec4Mat4(b.px * inst.sx + inst.x, b.py * inst.sy + inst.y, b.pz * inst.sz + inst.z, view_proj),
                MulRowVec4Mat4(c.px * inst.sx + inst.x, c.py * inst.sy + inst.y, c.pz * inst.sz + inst.z, view_proj),
            };

            Vec4 near_clipped[8];
            const int near_count = ClipPolygonPlane(clip_in, 3, near_clipped, false);
            if (near_count < 3) continue;

            Vec4 clipped[8];
            const int clipped_count = ClipPolygonPlane(near_clipped, near_count, clipped, true);
            if (clipped_count < 3) continue;

            ScreenVert screen_verts[8];
            bool valid = true;
            for (int v = 0; v < clipped_count; ++v) {
                if (clipped[v].w <= 1e-6f) {
                    valid = false;
                    break;
                }
                const float inv_w = 1.0f / clipped[v].w;
                const float ndc_x = clipped[v].x * inv_w;
                const float ndc_y = clipped[v].y * inv_w;
                const float ndc_z = clipped[v].z * inv_w;
                screen_verts[v] = ScreenVert{
                    (ndc_x * 0.5f + 0.5f) * fw,
                    (0.5f - ndc_y * 0.5f) * fh,
                    ndc_z
                };
            }
            if (!valid) continue;

            for (int v = 1; v + 1 < clipped_count; ++v) {
                RasterizeTriangle(screen_verts[0], screen_verts[v], screen_verts[v + 1], cr, cg, cb);
            }
        }
    }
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

int32_t gfx_save_scene(const NodeData* nodes, size_t count) {
    if (!nodes && count > 0) return -1;
    FILE* f = std::fopen("scene.dat", "wb");
    if (!f) return -1;

    const uint32_t n = (count > MAX_INSTANCES) ? MAX_INSTANCES : static_cast<uint32_t>(count);
    const bool ok_count = (std::fwrite(&n, sizeof(uint32_t), 1, f) == 1);
    const bool ok_data = (n == 0) || (std::fwrite(nodes, sizeof(NodeData), n, f) == n);
    std::fclose(f);
    return (ok_count && ok_data) ? 0 : -1;
}

int32_t gfx_load_scene_begin(void) {
    FILE* f = std::fopen("scene.dat", "rb");
    if (!f) return -1;

    uint32_t n = 0;
    if (std::fread(&n, sizeof(uint32_t), 1, f) != 1 || n > MAX_INSTANCES) {
        std::fclose(f);
        return -1;
    }

    g_loaded_nodes.resize(n);
    if (n > 0 && std::fread(g_loaded_nodes.data(), sizeof(NodeData), n, f) != n) {
        std::fclose(f);
        g_loaded_nodes.clear();
        return -1;
    }

    std::fclose(f);
    return static_cast<int32_t>(n);
}

void gfx_load_scene_get(int32_t index, NodeData* out) {
    if (out && index >= 0 && static_cast<size_t>(index) < g_loaded_nodes.size()) {
        *out = g_loaded_nodes[static_cast<size_t>(index)];
    }
}

void gfx_shutdown(void) {
    std::vector<uint8_t>().swap(g_framebuffer);
    std::vector<float>().swap(g_depth_buf);
    std::vector<NodeData>().swap(g_loaded_nodes);
    g_width = 0;
    g_height = 0;
}

} // extern "C"
