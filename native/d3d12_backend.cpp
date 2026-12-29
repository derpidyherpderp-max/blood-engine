#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <vector>

#include "blood_engine_abi.h"

#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_win32.h"
#include "imgui/backends/imgui_impl_dx12.h"

// Sanity checks complementing the generated assertions in blood_engine_abi.h.
static_assert(sizeof(RenderInstance) == 36, "RenderInstance must be 36 bytes");
static_assert(sizeof(CameraState) == 20, "CameraState must be 20 bytes");
static_assert(sizeof(NodeData) == 48, "NodeData must be 48 bytes");
static_assert(sizeof(InputSnapshot) == 48, "InputSnapshot must be 48 bytes");
static_assert(sizeof(EditorUiState) == 52, "EditorUiState must be 52 bytes");

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static constexpr uint32_t MAX_INSTANCES = 4096;

struct Vertex {
    float px, py, pz;
    float nx, ny, nz;
};

static const char* kShaderSrc = R"(
cbuffer FrameCB : register(b0) {
    row_major float4x4 viewProj;
};

struct VSIn {
    float3 pos   : POSITION;
    float3 norm  : NORMAL;
    float3 iPos  : INST_POS;
    float3 iScale: INST_SCALE;
    float3 iColor: INST_COLOR;
};

struct PSIn {
    float4 pos   : SV_POSITION;
    float3 norm  : NORMAL;
    float3 color : COLOR;
};

PSIn VSMain(VSIn v) {
    PSIn o;
    float3 worldPos = v.pos * v.iScale + v.iPos;
    o.pos   = mul(float4(worldPos, 1.0), viewProj);
    o.norm  = v.norm;
    o.color = v.iColor;
    return o;
}

float4 PSMain(PSIn p) : SV_TARGET {
    float3 lightDir = normalize(float3(0.45, 0.85, -0.35));
    float ndl = max(dot(normalize(p.norm), lightDir), 0.0);
    float shade = 0.28 + 0.72 * ndl;
    return float4(p.color * shade, 1.0);
}
)";

static const Vertex kCubeVerts[36] = {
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

static HWND g_hwnd = nullptr;
static int32_t g_width = 1280, g_height = 720;
static bool g_should_close = false;
static POINT g_last_mouse = {};
static bool g_has_mouse = false;
static char g_status_msg[64] = "Ready";
static std::vector<NodeData> g_loaded_nodes;

static ID3D12Device* g_device = nullptr;
static ID3D12CommandQueue* g_queue = nullptr;
static IDXGISwapChain3* g_swapchain = nullptr;
static ID3D12DescriptorHeap* g_rtv_heap = nullptr;
static ID3D12DescriptorHeap* g_dsv_heap = nullptr;
static ID3D12DescriptorHeap* g_srv_heap = nullptr;
static UINT g_srv_size = 0;
static uint32_t g_srv_next = 0;

static ID3D12Resource* g_backbuffers[2] = {};
static ID3D12Resource* g_depth_buf = nullptr;
static ID3D12CommandAllocator* g_alloc = nullptr;
static ID3D12GraphicsCommandList* g_cmd = nullptr;
static ID3D12Fence* g_fence = nullptr;
static HANDLE g_fence_event = nullptr;
static uint64_t g_fence_val = 0;
static UINT g_rtv_size = 0;

static ID3D12RootSignature* g_root_sig = nullptr;
static ID3D12PipelineState* g_pso = nullptr;
static ID3D12Resource* g_vb = nullptr;
static ID3D12Resource* g_inst_buf = nullptr;
static RenderInstance* g_inst_mapped = nullptr;
static D3D12_VERTEX_BUFFER_VIEW g_vb_view = {};
static D3D12_VERTEX_BUFFER_VIEW g_inst_view = {};

static void SrvAlloc(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* out_cpu, D3D12_GPU_DESCRIPTOR_HANDLE* out_gpu) {
    uint32_t idx = g_srv_next++;
    out_cpu->ptr = g_srv_heap->GetCPUDescriptorHandleForHeapStart().ptr + (size_t)idx * g_srv_size;
    out_gpu->ptr = g_srv_heap->GetGPUDescriptorHandleForHeapStart().ptr + (size_t)idx * g_srv_size;
}

static void SrvFree(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE, D3D12_GPU_DESCRIPTOR_HANDLE) {
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp))
        return true;
    if (msg == WM_CLOSE || msg == WM_DESTROY) {
        g_should_close = true;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static void WaitForGpu() {
    g_fence_val++;
    g_queue->Signal(g_fence, g_fence_val);
    if (g_fence->GetCompletedValue() < g_fence_val) {
        g_fence->SetEventOnCompletion(g_fence_val, g_fence_event);
        WaitForSingleObject(g_fence_event, INFINITE);
    }
}

static void BuildViewProj(const CameraState& cam, float aspect, float out[16]) {
    float cp = cosf(cam.pitch), sp = sinf(cam.pitch);
    float cy = cosf(cam.yaw),   sy = sinf(cam.yaw);
    float fx = cp * sy, fy = sp, fz = cp * cy;

    float rx = fz, ry = 0.0f, rz = -fx;
    float rlen = sqrtf(rx * rx + rz * rz);
    if (rlen > 1e-5f) { rx /= rlen; rz /= rlen; }

    float ux = fy * rz - fz * ry;
    float uy = fz * rx - fx * rz;
    float uz = fx * ry - fy * rx;

    float view[16] = {
        rx, ux, fx, 0.0f,
        ry, uy, fy, 0.0f,
        rz, uz, fz, 0.0f,
        -(rx*cam.x + ry*cam.y + rz*cam.z),
        -(ux*cam.x + uy*cam.y + uz*cam.z),
        -(fx*cam.x + fy*cam.y + fz*cam.z),
        1.0f
    };

    float fov = 60.0f * (3.14159265f / 180.0f);
    float ys = 1.0f / tanf(fov * 0.5f);
    float xs = ys / aspect;
    float zn = 0.1f, zf = 200.0f;
    float proj[16] = {
        xs, 0,  0,                   0,
        0,  ys, 0,                   0,
        0,  0,  zf / (zf - zn),      1.0f,
        0,  0, -zn * zf / (zf - zn), 0
    };

    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            float sum = 0.0f;
            for (int k = 0; k < 4; k++) sum += view[r * 4 + k] * proj[k * 4 + c];
            out[r * 4 + c] = sum;
        }
    }
}

static void DrawEditorUi(EditorUiState* ui) {
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

    ui->sel_changed     = 0;
    ui->act_spawn       = 0;
    ui->act_duplicate   = 0;
    ui->act_delete      = 0;
    ui->act_toggle_play = 0;
    ui->act_save        = 0;
    ui->act_load        = 0;

    // 1. Toolbar & Controls Panel
    ImGui::Begin("Toolbar & Controls");

    if (ui->is_playing) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.18f, 0.22f, 1.0f));
        if (ImGui::Button("Stop (PIE)")) ui->act_toggle_play = 1;
        ImGui::PopStyleColor();
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.62f, 0.30f, 1.0f));
        if (ImGui::Button("Play (PIE)")) ui->act_toggle_play = 1;
        ImGui::PopStyleColor();
    }
    ImGui::SameLine();
    if (ImGui::Button("Save Scene")) ui->act_save = 1;
    ImGui::SameLine();
    if (ImGui::Button("Load Scene")) ui->act_load = 1;

    ImGui::TextDisabled("Status: %s", ui->is_playing ? "PLAYING (Live Sim)" : g_status_msg);
    ImGui::Separator();

    ImGui::BeginDisabled(ui->is_playing != 0);
    if (ImGui::Button("Spawn Box (N)")) ui->act_spawn = 1;
    ImGui::SameLine();
    if (ImGui::Button("Duplicate (C)")) ui->act_duplicate = 1;
    ImGui::SameLine();
    if (ImGui::Button("Delete (Del)"))  ui->act_delete = 1;
    ImGui::EndDisabled();

    ImGui::Separator();
    ImGui::Text("Camera:");
    ImGui::BulletText("WASD + Q/E : Fly");
    ImGui::BulletText("Right-Click + Drag : Look");
    ImGui::Text("Selection & Transform:");
    ImGui::BulletText("Left-Click : Select Object");
    ImGui::BulletText("Arrow Keys / R,F : Move");
    ImGui::BulletText("Z / X (or - / =) : Scale");
    ImGui::End();

    // 2. Scene Hierarchy Panel
    ImGui::Begin("Scene Hierarchy");
    ImGui::Text("Nodes: %d", ui->node_count);
    ImGui::Separator();
    ImGui::BeginDisabled(ui->is_playing != 0);
    for (int i = 1; i < ui->node_count; i++) {
        char label[64];
        snprintf(label, sizeof(label), "Node #%d", i);
        bool is_sel = (ui->selected_id == i);
        if (ImGui::Selectable(label, is_sel)) {
            ui->selected_id = i;
        }
    }
    ImGui::EndDisabled();
    ImGui::End();

    // 3. Inspector Panel
    ImGui::Begin("Inspector");
    if (ui->is_playing) {
        ImGui::TextColored(ImVec4(0.35f, 0.90f, 0.45f, 1.0f), "Play-In-Editor Active");
        ImGui::TextDisabled("Click Stop (PIE) to return to editing.");
    } else if (ui->selected_id >= 0) {
        ImGui::Text("Selected: Node #%d", ui->selected_id);
        ImGui::Separator();

        float pos[3]   = { ui->sel_x,  ui->sel_y,  ui->sel_z  };
        float scale[3] = { ui->sel_sx, ui->sel_sy, ui->sel_sz };
        float color[3] = { ui->sel_r,  ui->sel_g,  ui->sel_b  };

        if (ImGui::DragFloat3("Position", pos, 0.1f)) {
            ui->sel_x = pos[0]; ui->sel_y = pos[1]; ui->sel_z = pos[2];
            ui->sel_changed = 1;
        }
        if (ImGui::DragFloat3("Scale", scale, 0.05f, 0.1f, 50.0f)) {
            ui->sel_sx = scale[0]; ui->sel_sy = scale[1]; ui->sel_sz = scale[2];
            ui->sel_changed = 1;
        }
        if (ImGui::ColorEdit3("Color", color)) {
            ui->sel_r = color[0]; ui->sel_g = color[1]; ui->sel_b = color[2];
            ui->sel_changed = 1;
        }
    } else {
        ImGui::TextDisabled("Click any object in the 3D viewport\nor Scene Hierarchy to inspect it.");
    }
    ImGui::End();

    ImGui::Render();
}

extern "C" {

int32_t gfx_save_scene(const NodeData* nodes, size_t count) {
    if (!nodes && count > 0) {
        snprintf(g_status_msg, sizeof(g_status_msg), "Save failed!");
        return -1;
    }
    FILE* f = fopen("scene.dat", "wb");
    if (!f) {
        snprintf(g_status_msg, sizeof(g_status_msg), "Save failed!");
        return -1;
    }
    uint32_t n = (count > MAX_INSTANCES) ? MAX_INSTANCES : (uint32_t)count;
    fwrite(&n, sizeof(uint32_t), 1, f);
    if (n > 0) fwrite(nodes, sizeof(NodeData), n, f);
    fclose(f);
    snprintf(g_status_msg, sizeof(g_status_msg), "Saved %u nodes to scene.dat", n);
    return 0;
}

int32_t gfx_load_scene_begin(void) {
    FILE* f = fopen("scene.dat", "rb");
    if (!f) {
        snprintf(g_status_msg, sizeof(g_status_msg), "No scene.dat found");
        return -1;
    }
    uint32_t n = 0;
    if (fread(&n, sizeof(uint32_t), 1, f) != 1 || n > MAX_INSTANCES) {
        fclose(f);
        snprintf(g_status_msg, sizeof(g_status_msg), "Invalid scene.dat");
        return -1;
    }
    g_loaded_nodes.resize(n);
    if (n > 0 && fread(g_loaded_nodes.data(), sizeof(NodeData), n, f) != n) {
        fclose(f);
        g_loaded_nodes.clear();
        snprintf(g_status_msg, sizeof(g_status_msg), "Read error");
        return -1;
    }
    fclose(f);
    snprintf(g_status_msg, sizeof(g_status_msg), "Loaded %u nodes from scene.dat", n);
    return (int32_t)n;
}

void gfx_load_scene_get(int32_t index, NodeData* out) {
    if (out && index >= 0 && (size_t)index < g_loaded_nodes.size()) {
        *out = g_loaded_nodes[(size_t)index];
    }
}

int32_t gfx_readback_rgba(uint8_t* out_rgba, size_t out_len, int32_t width, int32_t height) {
    // M0 stub: GPU readback staging buffer is scheduled for Milestone 1.
    (void)out_rgba;
    (void)out_len;
    (void)width;
    (void)height;
    return -1;
}

int32_t gfx_init(const char* title, int32_t width, int32_t height) {
    if (width <= 0 || height <= 0) return -1;
    g_width = width;
    g_height = height;

    WNDCLASSA wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "BloodEngineWnd";
    RegisterClassA(&wc);

    g_hwnd = CreateWindowExA(
        0, wc.lpszClassName, title, WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, width, height,
        nullptr, nullptr, wc.hInstance, nullptr
    );
    if (!g_hwnd) return -1;

    IDXGIFactory4* factory = nullptr;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return -2;
    if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&g_device)))) return -3;

    D3D12_COMMAND_QUEUE_DESC qd = {};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (FAILED(g_device->CreateCommandQueue(&qd, IID_PPV_ARGS(&g_queue)))) return -4;

    DXGI_SWAP_CHAIN_DESC1 scd = {};
    scd.BufferCount = 2;
    scd.Width = (UINT)width;
    scd.Height = (UINT)height;
    scd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.SampleDesc.Count = 1;

    IDXGISwapChain1* sc1 = nullptr;
    if (FAILED(factory->CreateSwapChainForHwnd(g_queue, g_hwnd, &scd, nullptr, nullptr, &sc1))) return -5;
    sc1->QueryInterface(IID_PPV_ARGS(&g_swapchain));
    sc1->Release();
    factory->Release();

    D3D12_DESCRIPTOR_HEAP_DESC rtvd = {};
    rtvd.NumDescriptors = 2;
    rtvd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    g_device->CreateDescriptorHeap(&rtvd, IID_PPV_ARGS(&g_rtv_heap));
    g_rtv_size = g_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_rtv_heap->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < 2; i++) {
        g_swapchain->GetBuffer(i, IID_PPV_ARGS(&g_backbuffers[i]));
        g_device->CreateRenderTargetView(g_backbuffers[i], nullptr, rtv);
        rtv.ptr += g_rtv_size;
    }

    D3D12_DESCRIPTOR_HEAP_DESC dsvd = {};
    dsvd.NumDescriptors = 1;
    dsvd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    g_device->CreateDescriptorHeap(&dsvd, IID_PPV_ARGS(&g_dsv_heap));

    D3D12_HEAP_PROPERTIES defaultHeap = {};
    defaultHeap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC depthDesc = {};
    depthDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    depthDesc.Width = (UINT64)width;
    depthDesc.Height = (UINT)height;
    depthDesc.DepthOrArraySize = 1;
    depthDesc.MipLevels = 1;
    depthDesc.Format = DXGI_FORMAT_D32_FLOAT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    D3D12_CLEAR_VALUE depthClear = {};
    depthClear.Format = DXGI_FORMAT_D32_FLOAT;
    depthClear.DepthStencil.Depth = 1.0f;
    g_device->CreateCommittedResource(&defaultHeap, D3D12_HEAP_FLAG_NONE, &depthDesc,
        D3D12_RESOURCE_STATE_DEPTH_WRITE, &depthClear, IID_PPV_ARGS(&g_depth_buf));
    g_device->CreateDepthStencilView(g_depth_buf, nullptr, g_dsv_heap->GetCPUDescriptorHandleForHeapStart());

    D3D12_DESCRIPTOR_HEAP_DESC srvd = {};
    srvd.NumDescriptors = 64;
    srvd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srvd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    g_device->CreateDescriptorHeap(&srvd, IID_PPV_ARGS(&g_srv_heap));
    g_srv_size = g_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    D3D12_ROOT_PARAMETER rp = {};
    rp.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    rp.Constants.ShaderRegister = 0;
    rp.Constants.Num32BitValues = 16;
    rp.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    D3D12_ROOT_SIGNATURE_DESC rsd = {};
    rsd.NumParameters = 1;
    rsd.pParameters = &rp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ID3DBlob* sigBlob = nullptr;
    ID3DBlob* errBlob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sigBlob, &errBlob))) return -6;
    g_device->CreateRootSignature(0, sigBlob->GetBufferPointer(), sigBlob->GetBufferSize(), IID_PPV_ARGS(&g_root_sig));
    sigBlob->Release();

    ID3DBlob* vsBlob = nullptr;
    ID3DBlob* psBlob = nullptr;
    if (FAILED(D3DCompile(kShaderSrc, strlen(kShaderSrc), nullptr, nullptr, nullptr, "VSMain", "vs_5_0", 0, 0, &vsBlob, &errBlob))) return -7;
    if (FAILED(D3DCompile(kShaderSrc, strlen(kShaderSrc), nullptr, nullptr, nullptr, "PSMain", "ps_5_0", 0, 0, &psBlob, &errBlob))) return -8;

    D3D12_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,   0 },
        { "NORMAL",     0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,   0 },
        { "INST_POS",   0, DXGI_FORMAT_R32G32B32_FLOAT, 1,  0, D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
        { "INST_SCALE", 0, DXGI_FORMAT_R32G32B32_FLOAT, 1, 12, D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
        { "INST_COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 1, 24, D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 },
    };

    D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc = {};
    psoDesc.pRootSignature = g_root_sig;
    psoDesc.VS = { vsBlob->GetBufferPointer(), vsBlob->GetBufferSize() };
    psoDesc.PS = { psBlob->GetBufferPointer(), psBlob->GetBufferSize() };
    psoDesc.InputLayout = { layout, 5 };
    psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    psoDesc.NumRenderTargets = 1;
    psoDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    psoDesc.SampleDesc.Count = 1;
    psoDesc.SampleMask = UINT_MAX;
    psoDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    psoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    psoDesc.RasterizerState.DepthClipEnable = TRUE;
    psoDesc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    psoDesc.DepthStencilState.DepthEnable = TRUE;
    psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    psoDesc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;

    if (FAILED(g_device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&g_pso)))) return -9;
    vsBlob->Release();
    psBlob->Release();

    D3D12_HEAP_PROPERTIES uploadHeap = {};
    uploadHeap.Type = D3D12_HEAP_TYPE_UPLOAD;
    auto createUploadBuf = [&](size_t bytes, ID3D12Resource** res) {
        D3D12_RESOURCE_DESC bd = {};
        bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bd.Width = bytes;
        bd.Height = 1;
        bd.DepthOrArraySize = 1;
        bd.MipLevels = 1;
        bd.SampleDesc.Count = 1;
        bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        g_device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &bd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(res));
    };

    createUploadBuf(sizeof(kCubeVerts), &g_vb);
    void* vbMapped = nullptr;
    g_vb->Map(0, nullptr, &vbMapped);
    memcpy(vbMapped, kCubeVerts, sizeof(kCubeVerts));
    g_vb->Unmap(0, nullptr);
    g_vb_view = { g_vb->GetGPUVirtualAddress(), sizeof(kCubeVerts), sizeof(Vertex) };

    createUploadBuf(sizeof(RenderInstance) * MAX_INSTANCES, &g_inst_buf);
    g_inst_buf->Map(0, nullptr, reinterpret_cast<void**>(&g_inst_mapped));
    g_inst_view = { g_inst_buf->GetGPUVirtualAddress(), sizeof(RenderInstance) * MAX_INSTANCES, sizeof(RenderInstance) };

    g_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_alloc));
    g_device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_alloc, nullptr, IID_PPV_ARGS(&g_cmd));
    g_cmd->Close();

    g_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_fence));
    g_fence_event = CreateEventA(nullptr, FALSE, FALSE, nullptr);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();

    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX12_InitInfo init_info = {};
    init_info.Device = g_device;
    init_info.CommandQueue = g_queue;
    init_info.NumFramesInFlight = 2;
    init_info.RTVFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    init_info.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    init_info.SrvDescriptorHeap = g_srv_heap;
    init_info.SrvDescriptorAllocFn = SrvAlloc;
    init_info.SrvDescriptorFreeFn = SrvFree;
    ImGui_ImplDX12_Init(&init_info);

    return 0;
}

void gfx_poll_input(InputSnapshot* out) {
    if (!out) return;
    MSG msg = {};
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    POINT pt = {};
    GetCursorPos(&pt);
    int32_t dx = 0, dy = 0;
    if (g_has_mouse) {
        dx = pt.x - g_last_mouse.x;
        dy = pt.y - g_last_mouse.y;
    }
    g_last_mouse = pt;
    g_has_mouse = true;

    POINT clientPt = pt;
    ScreenToClient(g_hwnd, &clientPt);
    RECT rc = {};
    GetClientRect(g_hwnd, &rc);

    auto keyDown = [](int vk) -> bool {
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    };

    ImGuiIO& io = ImGui::GetIO();

    out->should_close      = g_should_close ? 1 : 0;
    out->key_esc           = keyDown(VK_ESCAPE)  ? 1 : 0;
    out->key_w             = keyDown('W')        ? 1 : 0;
    out->key_a             = keyDown('A')        ? 1 : 0;
    out->key_s             = keyDown('S')        ? 1 : 0;
    out->key_d             = keyDown('D')        ? 1 : 0;
    out->key_q             = keyDown('Q')        ? 1 : 0;
    out->key_e             = keyDown('E')        ? 1 : 0;
    out->mouse_rmb         = keyDown(VK_RBUTTON) ? 1 : 0;
    out->mouse_lmb         = keyDown(VK_LBUTTON) ? 1 : 0;
    out->key_up            = keyDown(VK_UP)      ? 1 : 0;
    out->key_down          = keyDown(VK_DOWN)    ? 1 : 0;
    out->key_left          = keyDown(VK_LEFT)    ? 1 : 0;
    out->key_right         = keyDown(VK_RIGHT)   ? 1 : 0;
    out->key_r             = keyDown('R')        ? 1 : 0;
    out->key_f             = keyDown('F')        ? 1 : 0;
    out->key_minus         = (keyDown(VK_OEM_MINUS) || keyDown(VK_SUBTRACT) || keyDown('Z')) ? 1 : 0;
    out->key_plus          = (keyDown(VK_OEM_PLUS)  || keyDown(VK_ADD)      || keyDown('X')) ? 1 : 0;
    out->key_n             = keyDown('N')        ? 1 : 0;
    out->key_c             = keyDown('C')        ? 1 : 0;
    out->key_del           = keyDown(VK_DELETE)  ? 1 : 0;
    out->ui_wants_mouse    = io.WantCaptureMouse    ? 1 : 0;
    out->ui_wants_keyboard = io.WantCaptureKeyboard ? 1 : 0;
    out->pad0              = 0;
    out->mouse_dx          = dx;
    out->mouse_dy          = dy;
    out->mouse_x           = clientPt.x;
    out->mouse_y           = clientPt.y;
    out->viewport_w        = (rc.right > 0)  ? rc.right  : g_width;
    out->viewport_h        = (rc.bottom > 0) ? rc.bottom : g_height;
}

void gfx_submit_frame(const CameraState* cam, const RenderInstance* instances, size_t count, EditorUiState* ui) {
    if (!cam || !ui) return;
    if (count > MAX_INSTANCES) count = MAX_INSTANCES;
    if (count > 0 && instances) memcpy(g_inst_mapped, instances, count * sizeof(RenderInstance));

    DrawEditorUi(ui);

    float aspect = (g_height > 0) ? ((float)g_width / (float)g_height) : 1.0f;
    float viewProj[16];
    BuildViewProj(*cam, aspect, viewProj);

    UINT idx = g_swapchain->GetCurrentBackBufferIndex();
    g_alloc->Reset();
    g_cmd->Reset(g_alloc, g_pso);

    D3D12_RESOURCE_BARRIER barrier = {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = g_backbuffers[idx];
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    g_cmd->ResourceBarrier(1, &barrier);

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_rtv_heap->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += (size_t)idx * g_rtv_size;
    D3D12_CPU_DESCRIPTOR_HANDLE dsv = g_dsv_heap->GetCPUDescriptorHandleForHeapStart();

    float clear_color[4] = { 0.05f, 0.04f, 0.08f, 1.0f };
    g_cmd->ClearRenderTargetView(rtv, clear_color, 0, nullptr);
    g_cmd->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
    g_cmd->OMSetRenderTargets(1, &rtv, FALSE, &dsv);

    D3D12_VIEWPORT vp = { 0.0f, 0.0f, (float)g_width, (float)g_height, 0.0f, 1.0f };
    D3D12_RECT scissor = { 0, 0, g_width, g_height };
    g_cmd->RSSetViewports(1, &vp);
    g_cmd->RSSetScissorRects(1, &scissor);

    g_cmd->SetGraphicsRootSignature(g_root_sig);
    g_cmd->SetGraphicsRoot32BitConstants(0, 16, viewProj, 0);
    g_cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    D3D12_VERTEX_BUFFER_VIEW views[2] = { g_vb_view, g_inst_view };
    g_cmd->IASetVertexBuffers(0, 2, views);
    if (count > 0 && instances) {
        g_cmd->DrawInstanced(36, (UINT)count, 0, 0);
    }

    ID3D12DescriptorHeap* heaps[] = { g_srv_heap };
    g_cmd->SetDescriptorHeaps(1, heaps);
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), g_cmd);

    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    g_cmd->ResourceBarrier(1, &barrier);

    g_cmd->Close();
    ID3D12CommandList* lists[] = { g_cmd };
    g_queue->ExecuteCommandLists(1, lists);
    g_swapchain->Present(1, 0);
    WaitForGpu();
}

void gfx_shutdown(void) {
    WaitForGpu();
    ImGui_ImplDX12_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CloseHandle(g_fence_event);
    g_inst_buf->Unmap(0, nullptr);
    g_inst_buf->Release();
    g_vb->Release();
    g_pso->Release();
    g_root_sig->Release();
    g_srv_heap->Release();
    g_depth_buf->Release();
    g_dsv_heap->Release();
    g_fence->Release();
    g_cmd->Release();
    g_alloc->Release();
    g_backbuffers[0]->Release();
    g_backbuffers[1]->Release();
    g_rtv_heap->Release();
    g_swapchain->Release();
    g_queue->Release();
    g_device->Release();
    DestroyWindow(g_hwnd);
}

} // extern "C"
