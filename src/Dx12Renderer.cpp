#include "Dx12Renderer.h"
#include <d3dcompiler.h>
#include <cstring>
#include <cmath>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxguid.lib")

static void throwIf(HRESULT hr)
{
    if (FAILED(hr))
        throw hr;
}

static const char kShader[] = R"(
struct VSIn {
    float2 pos : POSITION;
    float4 col : COLOR;
    float2 uv  : TEXCOORD;
};
struct VSOut {
    float4 pos : SV_POSITION;
    float4 col : COLOR;
    float2 uv  : TEXCOORD;
};
VSOut VSMain(VSIn i) {
    VSOut o;
    o.pos = float4(i.pos, 0, 1);
    o.col = i.col;
    o.uv  = i.uv;
    return o;
}
float4 PSColor(VSOut i) : SV_TARGET { return i.col; }
Texture2D tex0 : register(t0);
SamplerState samp0 : register(s0);
float4 PSTex(VSOut i) : SV_TARGET { return tex0.Sample(samp0, i.uv) * i.col; }
)";

bool Dx12Renderer::init(HWND hwnd)
{
    hwnd_ = hwnd;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    width_ = rc.right - rc.left;
    height_ = rc.bottom - rc.top;
    if (width_ < 8) width_ = 8;
    if (height_ < 8) height_ = 8;
    try {
        if (!createDevice()) return false;
        if (!createSwapchain()) return false;
        if (!createPipelines()) return false;
        createFrameRes();
        ready_ = true;
        return true;
    } catch (...) {
        ready_ = false;
        return false;
    }
}

bool Dx12Renderer::createDevice()
{
    UINT flags = 0;
    ComPtr<IDXGIFactory6> factory;
    throwIf(CreateDXGIFactory2(flags, IID_PPV_ARGS(&factory)));
    ComPtr<IDXGIAdapter1> adapter;
    HRESULT hr = factory->EnumAdapterByGpuPreference(
        0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter));
    if (FAILED(hr))
        throwIf(factory->EnumAdapters1(0, &adapter));
    hr = D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device_));
    if (FAILED(hr))
        throwIf(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device_)));
    D3D12_COMMAND_QUEUE_DESC qd{};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    throwIf(device_->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue_)));
    return true;
}

bool Dx12Renderer::createSwapchain()
{
    ComPtr<IDXGIFactory6> factory;
    throwIf(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)));
    BOOL allowTear = FALSE;
    factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowTear, sizeof(allowTear));
    tearing_ = allowTear != FALSE;
    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = (UINT)width_;
    sd.Height = (UINT)height_;
    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = kFrames;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.Flags = tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
    ComPtr<IDXGISwapChain1> sc1;
    throwIf(factory->CreateSwapChainForHwnd(queue_.Get(), hwnd_, &sd, nullptr, nullptr, &sc1));
    factory->MakeWindowAssociation(hwnd_, DXGI_MWA_NO_ALT_ENTER);
    throwIf(sc1.As(&swap_));
    frame_ = swap_->GetCurrentBackBufferIndex();
    return true;
}

bool Dx12Renderer::createPipelines()
{
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 1;
    range.BaseShaderRegister = 0;
    D3D12_ROOT_PARAMETER rp[1]{};
    rp[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    rp[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    rp[0].DescriptorTable.NumDescriptorRanges = 1;
    rp[0].DescriptorTable.pDescriptorRanges = &range;
    D3D12_STATIC_SAMPLER_DESC samp{};
    samp.Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    samp.AddressU = samp.AddressV = samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 1;
    rsd.pParameters = rp;
    rsd.NumStaticSamplers = 1;
    rsd.pStaticSamplers = &samp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    ComPtr<ID3DBlob> sig, err;
    throwIf(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err));
    throwIf(device_->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&root_)));
    ComPtr<ID3DBlob> vs, psC, psT;
    UINT sflags = D3DCOMPILE_OPTIMIZATION_LEVEL3;
    throwIf(D3DCompile(kShader, sizeof(kShader) - 1, "gpu", nullptr, nullptr, "VSMain", "vs_5_1", sflags, 0, &vs, &err));
    throwIf(D3DCompile(kShader, sizeof(kShader) - 1, "gpu", nullptr, nullptr, "PSColor", "ps_5_1", sflags, 0, &psC, &err));
    throwIf(D3DCompile(kShader, sizeof(kShader) - 1, "gpu", nullptr, nullptr, "PSTex", "ps_5_1", sflags, 0, &psT, &err));
    D3D12_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 0,  D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 8,  D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    };
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
    pd.pRootSignature = root_.Get();
    pd.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
    pd.PS = { psC->GetBufferPointer(), psC->GetBufferSize() };
    pd.BlendState.RenderTarget[0].RenderTargetWriteMask = 0x0F;
    pd.BlendState.RenderTarget[0].BlendEnable = TRUE;
    pd.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
    pd.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    pd.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
    pd.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
    pd.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    pd.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
    pd.SampleMask = UINT_MAX;
    pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pd.DepthStencilState.DepthEnable = FALSE;
    pd.InputLayout = { layout, 3 };
    pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pd.NumRenderTargets = 1;
    pd.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pd.SampleDesc.Count = 1;
    throwIf(device_->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&psoColor_)));
    pd.PS = { psT->GetBufferPointer(), psT->GetBufferSize() };
    throwIf(device_->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&psoTex_)));
    return true;
}

void Dx12Renderer::createFrameRes()
{
    rtvStride_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    srvStride_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    D3D12_DESCRIPTOR_HEAP_DESC rtvD{};
    rtvD.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtvD.NumDescriptors = kFrames;
    throwIf(device_->CreateDescriptorHeap(&rtvD, IID_PPV_ARGS(&rtvHeap_)));
    D3D12_DESCRIPTOR_HEAP_DESC srvD{};
    srvD.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srvD.NumDescriptors = kSrvCount;
    srvD.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    throwIf(device_->CreateDescriptorHeap(&srvD, IID_PPV_ARGS(&srvHeap_)));
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
    for (int i = 0; i < kFrames; ++i) {
        throwIf(swap_->GetBuffer((UINT)i, IID_PPV_ARGS(&backbuf_[i])));
        device_->CreateRenderTargetView(backbuf_[i].Get(), nullptr, rtv);
        rtv.ptr += rtvStride_;
        bbState_[i] = D3D12_RESOURCE_STATE_COMMON;
        throwIf(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&alloc_[i])));
    }
    throwIf(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, alloc_[0].Get(), nullptr, IID_PPV_ARGS(&list_)));
    list_->Close();
    throwIf(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_)));
    fenceEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    vbCap_ = 48ull * 1024ull * 1024ull;
    D3D12_HEAP_PROPERTIES hp = { D3D12_HEAP_TYPE_UPLOAD };
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = vbCap_;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    throwIf(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&vb_)));
    throwIf(vb_->Map(0, nullptr, (void**)&vbMap_));
    uploadCap_ = 16ull * 1024ull * 1024ull;
    rd.Width = uploadCap_;
    throwIf(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&upload_)));
    throwIf(upload_->Map(0, nullptr, (void**)&uploadMap_));
}

void Dx12Renderer::waitIdle()
{
    if (!queue_ || !fence_) return;
    ++fenceCursor_;
    queue_->Signal(fence_.Get(), fenceCursor_);
    if (fence_->GetCompletedValue() < fenceCursor_) {
        fence_->SetEventOnCompletion(fenceCursor_, fenceEvent_);
        WaitForSingleObject(fenceEvent_, INFINITE);
    }
}

void Dx12Renderer::waitFrame()
{
    const UINT64 goal = fenceVal_[frame_];
    if (fence_->GetCompletedValue() < goal) {
        fence_->SetEventOnCompletion(goal, fenceEvent_);
        WaitForSingleObject(fenceEvent_, INFINITE);
    }
}

void Dx12Renderer::resize(int w, int h)
{
    if (!ready_ || w < 8 || h < 8) return;
    if (w == width_ && h == height_) return;
    waitIdle();
    for (int i = 0; i < kFrames; ++i)
        backbuf_[i].Reset();
    DXGI_SWAP_CHAIN_DESC1 sd{};
    swap_->GetDesc1(&sd);
    throwIf(swap_->ResizeBuffers(kFrames, (UINT)w, (UINT)h, DXGI_FORMAT_R8G8B8A8_UNORM, sd.Flags));
    width_ = w;
    height_ = h;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
    for (int i = 0; i < kFrames; ++i) {
        throwIf(swap_->GetBuffer((UINT)i, IID_PPV_ARGS(&backbuf_[i])));
        device_->CreateRenderTargetView(backbuf_[i].Get(), nullptr, rtv);
        rtv.ptr += rtvStride_;
        bbState_[i] = D3D12_RESOURCE_STATE_COMMON;
    }
    frame_ = swap_->GetCurrentBackBufferIndex();
    firstPresent_ = true;
}

void Dx12Renderer::beginFrame(int w, int h)
{
    if (w != width_ || h != height_)
        resize(w, h);
    waitFrame();
    alloc_[frame_]->Reset();
    list_->Reset(alloc_[frame_].Get(), psoColor_.Get());
    vbUsed_ = 0;
    uploadUsed_ = 0;
    nextSrv_ = 0;
    vp_ = { 0, 0, (float)width_, (float)height_, 0, 1 };
    sc_ = { 0, 0, width_, height_ };
    list_->RSSetViewports(1, &vp_);
    list_->RSSetScissorRects(1, &sc_);
    D3D12_RESOURCE_STATES before = bbState_[frame_];
    if (before != D3D12_RESOURCE_STATE_RENDER_TARGET) {
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = backbuf_[frame_].Get();
        b.Transition.StateBefore = before;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        list_->ResourceBarrier(1, &b);
    }
    bbState_[frame_] = D3D12_RESOURCE_STATE_RENDER_TARGET;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += (SIZE_T)frame_ * rtvStride_;
    list_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    ID3D12DescriptorHeap* heaps[] = { srvHeap_.Get() };
    list_->SetDescriptorHeaps(1, heaps);
    list_->SetGraphicsRootSignature(root_.Get());
}

void Dx12Renderer::clear(float r, float g, float b)
{
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHeap_->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += (SIZE_T)frame_ * rtvStride_;
    const float c[4] = { r, g, b, 1.f };
    list_->ClearRenderTargetView(rtv, c, 0, nullptr);
}

GpuVert* Dx12Renderer::allocVerts(int n, UINT64& vbOff)
{
    const UINT64 bytes = (UINT64)n * sizeof(GpuVert);
    if (vbUsed_ + bytes > vbCap_) return nullptr;
    vbOff = vbUsed_;
    GpuVert* p = (GpuVert*)(vbMap_ + vbUsed_);
    vbUsed_ += bytes;
    return p;
}

static void toNdc(int W, int H, float x, float y, float& nx, float& ny)
{
    nx = (x / (float)W) * 2.f - 1.f;
    ny = 1.f - (y / (float)H) * 2.f;
}

void Dx12Renderer::addFilledRect(float x, float y, float w, float h, float r, float g, float b, float a)
{
    UINT64 off = 0;
    GpuVert* v = allocVerts(6, off);
    if (!v) return;
    float x0, y0, x1, y1;
    toNdc(width_, height_, x, y, x0, y0);
    toNdc(width_, height_, x + w, y + h, x1, y1);
    GpuVert q[6] = {
        {x0,y0,r,g,b,a,0,0},{x1,y0,r,g,b,a,1,0},{x0,y1,r,g,b,a,0,1},
        {x0,y1,r,g,b,a,0,1},{x1,y0,r,g,b,a,1,0},{x1,y1,r,g,b,a,1,1}
    };
    memcpy(v, q, sizeof(q));
    drawBatch(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST, (UINT)(off / sizeof(GpuVert)), 6, false, -1);
}

void Dx12Renderer::addLineStrip(const GpuVert* src, int n)
{
    if (n < 2) return;
    const float px = 1.2f;
    UINT64 off = 0;
    GpuVert* v = allocVerts((n - 1) * 6, off);
    if (!v) return;
    int out = 0;
    for (int i = 0; i < n - 1; ++i) {
        float x0, y0, x1, y1;
        toNdc(width_, height_, src[i].x, src[i].y, x0, y0);
        toNdc(width_, height_, src[i + 1].x, src[i + 1].y, x1, y1);
        float dx = x1 - x0, dy = y1 - y0;
        float len = std::sqrt(dx * dx + dy * dy) + 1e-8f;
        float nx = (-dy / len) * (px / (float)width_) * 2.f;
        float ny = (dx / len) * (px / (float)height_) * 2.f;
        const float r = src[i].r, g = src[i].g, b = src[i].b, a = src[i].a;
        v[out++] = { x0 + nx, y0 + ny, r, g, b, a, 0, 0 };
        v[out++] = { x0 - nx, y0 - ny, r, g, b, a, 0, 0 };
        v[out++] = { x1 + nx, y1 + ny, r, g, b, a, 0, 0 };
        v[out++] = { x1 + nx, y1 + ny, r, g, b, a, 0, 0 };
        v[out++] = { x0 - nx, y0 - ny, r, g, b, a, 0, 0 };
        v[out++] = { x1 - nx, y1 - ny, r, g, b, a, 0, 0 };
    }
    drawBatch(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST, (UINT)(off / sizeof(GpuVert)), (UINT)out, false, -1);
}

void Dx12Renderer::addTriangles(const GpuVert* src, int n)
{
    if (n < 3) return;
    UINT64 off = 0;
    GpuVert* v = allocVerts(n, off);
    if (!v) return;
    for (int i = 0; i < n; ++i) {
        float nx, ny;
        toNdc(width_, height_, src[i].x, src[i].y, nx, ny);
        v[i] = src[i];
        v[i].x = nx;
        v[i].y = ny;
    }
    drawBatch(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST, (UINT)(off / sizeof(GpuVert)), (UINT)n, false, -1);
}

void Dx12Renderer::addTexturedQuad(float x, float y, float w, float h,
                                  const unsigned char* bgra, int tw, int th)
{
    if (!bgra || tw <= 0 || th <= 0 || nextSrv_ >= (int)kSrvPerFrame) return;
    const int slot = nextSrv_++;
    TexSlot& ts = tex_[frame_][slot];
    const UINT rowPitch = (UINT)((tw * 4 + 255) & ~255);
    const UINT64 bytes = (UINT64)rowPitch * (UINT)th;
    if (uploadUsed_ + bytes > uploadCap_) return;

    const bool needCreate = !ts.res || ts.w != tw || ts.h != th;
    if (needCreate) {
        ts.res.Reset();
        D3D12_HEAP_PROPERTIES defHp = { D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC td{};
        td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        td.Width = (UINT64)tw;
        td.Height = (UINT)th;
        td.DepthOrArraySize = 1;
        td.MipLevels = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1;
        if (FAILED(device_->CreateCommittedResource(&defHp, D3D12_HEAP_FLAG_NONE, &td,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&ts.res))))
            return;
        ts.w = tw;
        ts.h = th;
    } else {
        D3D12_RESOURCE_BARRIER toCopy{};
        toCopy.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        toCopy.Transition.pResource = ts.res.Get();
        toCopy.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        toCopy.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
        toCopy.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        list_->ResourceBarrier(1, &toCopy);
    }

    UINT8* dst = uploadMap_ + uploadUsed_;
    for (int row = 0; row < th; ++row)
        memcpy(dst + (UINT64)row * rowPitch, bgra + (UINT64)row * tw * 4, (size_t)tw * 4);
    D3D12_TEXTURE_COPY_LOCATION srcLoc{};
    srcLoc.pResource = upload_.Get();
    srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    srcLoc.PlacedFootprint.Offset = uploadUsed_;
    srcLoc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    srcLoc.PlacedFootprint.Footprint.Width = (UINT)tw;
    srcLoc.PlacedFootprint.Footprint.Height = (UINT)th;
    srcLoc.PlacedFootprint.Footprint.Depth = 1;
    srcLoc.PlacedFootprint.Footprint.RowPitch = rowPitch;
    D3D12_TEXTURE_COPY_LOCATION dstLoc{};
    dstLoc.pResource = ts.res.Get();
    dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    list_->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);
    uploadUsed_ += bytes;

    D3D12_RESOURCE_BARRIER bar{};
    bar.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    bar.Transition.pResource = ts.res.Get();
    bar.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    bar.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    bar.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    list_->ResourceBarrier(1, &bar);

    const int heapIndex = (int)frame_ * (int)kSrvPerFrame + slot;
    D3D12_SHADER_RESOURCE_VIEW_DESC svd{};
    svd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    svd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    svd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    svd.Texture2D.MipLevels = 1;
    D3D12_CPU_DESCRIPTOR_HANDLE cpu = srvHeap_->GetCPUDescriptorHandleForHeapStart();
    cpu.ptr += (SIZE_T)heapIndex * srvStride_;
    device_->CreateShaderResourceView(ts.res.Get(), &svd, cpu);

    UINT64 off = 0;
    GpuVert* v = allocVerts(6, off);
    if (!v) return;
    float x0, y0, x1, y1;
    toNdc(width_, height_, x, y, x0, y0);
    toNdc(width_, height_, x + w, y + h, x1, y1);
    GpuVert q[6] = {
        {x0,y0,1,1,1,1,0,0},{x1,y0,1,1,1,1,1,0},{x0,y1,1,1,1,1,0,1},
        {x0,y1,1,1,1,1,0,1},{x1,y0,1,1,1,1,1,0},{x1,y1,1,1,1,1,1,1}
    };
    memcpy(v, q, sizeof(q));
    drawBatch(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST, (UINT)(off / sizeof(GpuVert)), 6, true, heapIndex);
}

void Dx12Renderer::drawBatch(D3D12_PRIMITIVE_TOPOLOGY topo, UINT start, UINT count, bool textured, int srv)
{
    list_->SetPipelineState(textured ? psoTex_.Get() : psoColor_.Get());
    if (textured && srv >= 0) {
        D3D12_GPU_DESCRIPTOR_HANDLE gpu = srvHeap_->GetGPUDescriptorHandleForHeapStart();
        gpu.ptr += (SIZE_T)srv * srvStride_;
        list_->SetGraphicsRootDescriptorTable(0, gpu);
    }
    list_->IASetPrimitiveTopology(topo);
    D3D12_VERTEX_BUFFER_VIEW vbv{};
    vbv.BufferLocation = vb_->GetGPUVirtualAddress();
    vbv.SizeInBytes = (UINT)vbCap_;
    vbv.StrideInBytes = sizeof(GpuVert);
    list_->IASetVertexBuffers(0, 1, &vbv);
    list_->DrawInstanced(count, 1, start, 0);
}

void Dx12Renderer::endFrame()
{
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = backbuf_[frame_].Get();
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    list_->ResourceBarrier(1, &b);
    list_->Close();
    ID3D12CommandList* lists[] = { list_.Get() };
    queue_->ExecuteCommandLists(1, lists);
    bbState_[frame_] = D3D12_RESOURCE_STATE_PRESENT;
    HRESULT hr = E_FAIL;
    if (tearing_ && !firstPresent_)
        hr = swap_->Present(0, DXGI_PRESENT_ALLOW_TEARING);
    if (FAILED(hr))
        hr = swap_->Present(1, 0);
    firstPresent_ = false;
    if (FAILED(hr)) {
        // Device removed / invalid present — stop drawing rather than spam black frames.
        ready_ = false;
        return;
    }
    ++fenceCursor_;
    queue_->Signal(fence_.Get(), fenceCursor_);
    fenceVal_[frame_] = fenceCursor_;
    frame_ = swap_->GetCurrentBackBufferIndex();
}
