#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <vector>
#include <cstdint>

using Microsoft::WRL::ComPtr;

struct GpuVert {
    float x, y;
    float r, g, b, a;
    float u, v;
};

class Dx12Renderer {
public:
    bool init(HWND hwnd);
    void resize(int w, int h);
    void beginFrame(int w, int h);
    void clear(float r, float g, float b);
    void addFilledRect(float x, float y, float w, float h, float r, float g, float b, float a = 1.f);
    void addLineStrip(const GpuVert* v, int n);
    void addTriangles(const GpuVert* v, int n);
    void addTexturedQuad(float x, float y, float w, float h,
                         const unsigned char* bgra, int tw, int th);
    void endFrame();
    void waitIdle();
    bool ready() const { return ready_; }

private:
    static const int kFrames = 2;
    static const UINT kSrvPerFrame = 48;
    static const UINT kSrvCount = kFrames * kSrvPerFrame;

    bool createDevice();
    bool createSwapchain();
    bool createPipelines();
    void createFrameRes();
    void waitFrame();
    GpuVert* allocVerts(int n, UINT64& vbOff);
    void drawBatch(D3D12_PRIMITIVE_TOPOLOGY topo, UINT start, UINT count, bool textured, int srv);

    HWND hwnd_ = nullptr;
    int  width_ = 0;
    int  height_ = 0;
    bool ready_ = false;
    bool tearing_ = false;

    ComPtr<ID3D12Device> device_;
    ComPtr<ID3D12CommandQueue> queue_;
    ComPtr<IDXGISwapChain3> swap_;
    ComPtr<ID3D12DescriptorHeap> rtvHeap_;
    ComPtr<ID3D12DescriptorHeap> srvHeap_;
    UINT rtvStride_ = 0;
    UINT srvStride_ = 0;
    ComPtr<ID3D12Resource> backbuf_[kFrames];
    ComPtr<ID3D12CommandAllocator> alloc_[kFrames];
    ComPtr<ID3D12GraphicsCommandList> list_;
    ComPtr<ID3D12Fence> fence_;
    HANDLE fenceEvent_ = nullptr;
    UINT64 fenceVal_[kFrames]{};
    UINT64 fenceCursor_ = 0;
    UINT frame_ = 0;

    ComPtr<ID3D12RootSignature> root_;
    ComPtr<ID3D12PipelineState> psoColor_;
    ComPtr<ID3D12PipelineState> psoTex_;

    ComPtr<ID3D12Resource> vb_;
    UINT8* vbMap_ = nullptr;
    UINT64 vbCap_ = 0;
    UINT64 vbUsed_ = 0;

    ComPtr<ID3D12Resource> upload_;
    UINT8* uploadMap_ = nullptr;
    UINT64 uploadCap_ = 0;
    UINT64 uploadUsed_ = 0;

    struct TexSlot {
        ComPtr<ID3D12Resource> res;
        int w = 0, h = 0;
    };
    TexSlot tex_[kFrames][kSrvPerFrame];
    int nextSrv_ = 0;
    D3D12_RESOURCE_STATES bbState_[kFrames]{};
    bool firstPresent_ = true;

    D3D12_VIEWPORT vp_{};
    D3D12_RECT sc_{};
};
