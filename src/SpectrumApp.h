#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <string>
#include <vector>
#include <complex>
#include <atomic>
#include <thread>
#include <mutex>
#include "SharedMemory.h"
#include "Fft.h"
#include "Dx12Renderer.h"
#include "UsbDecoder.h"

static const int  kNumRadios     = 7;
static const int  kDefaultRate   = 192000;
static const int  kFftSize       = 32768;
static const int  kWaterfallRows = 96;
static const int  kHeaderH       = 26;
static const int  kToolbarH      = 34;
static const int  kSpecH         = 88;
static const int  k3dFreqBins    = 256;
static const int  k3dTimeBins    = 96;
static const int  kWfTexW        = 1024;
static const int  kTimerId       = 1;
static const UINT kTimerMs       = 16;
static const int  kZoomBwHz      = 3000;
static const int  kUsbCentreHz   = 1500;  // 3 kHz USB window centred on dial+1500 Hz

enum ViewMode { kView2d = 0, kView3d = 1 };
enum ZoomMode { kZoomFull = 0, kZoomWspr = 1, kZoomFt2 = 2, kZoomFt4 = 3, kZoomFt8 = 4 };
enum {
    IDC_BTN_VIEW  = 1001, IDC_BTN_WSPR  = 1002, IDC_BTN_FT2   = 1003,
    IDC_BTN_FT4   = 1004, IDC_BTN_FT8   = 1005, IDC_BTN_RESET = 1006,
    IDC_BTN_ZOOMIN = 1007, IDC_BTN_ZOOMOUT = 1008, IDC_BTN_AGC = 1009
};

struct RadioSlot {
    int                 index = 0;
    std::string         name;
    CSharedMemory       sm;
    bool                connected = false;
    int                 sampleRate = kDefaultRate;
    int                 blockInSamples = 2048;
    int                 L0 = 0;
    DWORD               lastWrite = 0;
    std::vector<std::complex<float>> iq;
    int                              iqCount = 0;
    std::vector<float>               window;
    std::vector<float>               db;
    std::vector<unsigned char>       waterfall;
    int                              wfWrite = 0;
    bool                             hasSpectrum = false;
    std::mutex          mtx;
    std::thread         worker;
    std::atomic<bool>   run{false};
};

class SpectrumApp {
public:
    SpectrumApp() = default;
    ~SpectrumApp();
    bool init(HINSTANCE hInst, int smNumber, bool simulate);
    int  run();
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
private:
    void paintGpu();
    void drawRadioGpu(int i, const RECT& r);
    void draw3dFftGpu(int rx, int plotX, int plotY, int plotW, int plotH,
                      const std::vector<unsigned char>& wf, int wfWrite,
                      int bin0, int bin1);
    void startWorkers();
    void stopWorkers();
    void worker(int i);
    void processBlock(RadioSlot& slot, const std::complex<float>* samples, int n);
    void simulateBlock(RadioSlot& slot);
    bool tryOpenSlot(RadioSlot& slot);
    void invalidatePlots();
    void onTimer();
    void toggleView();
    void setZoom(int mode);
    void zoomSpan(bool zoomIn);
    void zoomSpanRadio(int rx, bool zoomIn);
    int  currentSpanHz(int rx, int sampleRate) const;
    void createButtons();
    void layoutButtons();
    void updateViewButton();
    void updateAgcButton();
    void toggleAgc();
    void onMouseMove(int x, int y);
    void onMouseLeave();
    void onDoubleClick(int x, int y);
    void onRightClick(int x, int y);
    void onLeftDown(int x, int y);
    void onLeftUp(int x, int y);
    bool freqAtPoint(int x, int y, int& rx, double& hz) const;
    int  hitTestRadio(int x, int y) const;
    void setFocusRadio(int rx);
    bool zoomWindowHz(int rx, int L0, int sampleRate, int& fLo, int& fHi) const;
    void onMouseWheel(int x, int y, int delta);
    static int modeCenterHz(int L0, int zoomMode);
    void blitLabel(int x, int y, const wchar_t* text, unsigned cr, unsigned bg);

    HINSTANCE   hInst_ = nullptr;
    HWND        hwnd_  = nullptr;
    HWND        btnView_  = nullptr;
    HWND        btnWspr_  = nullptr;
    HWND        btnFt2_   = nullptr;
    HWND        btnFt4_   = nullptr;
    HWND        btnFt8_   = nullptr;
    HWND        btnReset_ = nullptr;
    HWND        btnZoomIn_ = nullptr;
    HWND        btnZoomOut_ = nullptr;
    HWND        btnAgc_ = nullptr;
    HFONT       font_  = nullptr;
    int         smNumber_ = -1;
    bool        simulate_ = false;
    int         viewMode_ = kView2d;
    int         zoomMode_ = kZoomFull;
    RadioSlot   radios_[kNumRadios];
    RECT        client_{};
    int         mouseX_ = -1;
    int         mouseY_ = -1;
    bool        mouseInPlot_ = false;
    bool        trackingMouse_ = false;
    int         focusRx_ = -1;
    RECT        paneRect_[kNumRadios]{};
    bool        paneValid_[kNumRadios]{};
    int         axisX0_[kNumRadios]{};
    int         axisX1_[kNumRadios]{};
    int         panHz_[kNumRadios]{};
    int         spanHz_[kNumRadios]{};  // 0 = default for current mode
    bool        draggingTune_ = false;
    Dx12Renderer gpu_;
    UsbDecoder   usb_;
};
