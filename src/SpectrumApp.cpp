#include "SpectrumApp.h"
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <vector>

static SpectrumApp* gApp = nullptr;
static const wchar_t kClassName[] = L"CWSL7RadioSpectrumWnd";

struct BandModeFreq { int lo, hi, wspr, ft2, ft4, ft8; };
static const BandModeFreq kBandModes[] = {
    { 1800000,  2000000,  1836600,  1838000,  1840000,  1840000 },
    { 3500000,  4000000,  3568600,  3571000,  3575000,  3573000 },
    { 7000000,  7300000,  7038600,  7072000,  7075000,  7074000 },
    {10100000, 10150000, 10138700, 10134000, 10140000, 10136000 },
    {14000000, 14350000, 14095600, 14072000, 14080000, 14074000 },
    {18068000, 18168000, 18104600, 18098000, 18104000, 18100000 },
    {21000000, 21450000, 21094600, 21072000, 21080000, 21074000 },
    {24890000, 24990000, 24924600, 24913000, 24919000, 24915000 },
    {28000000, 29700000, 28124600, 28072000, 28080000, 28074000 },
    {50000000, 54000000, 50293000, 50311000, 50318000, 50313000 },
};

int SpectrumApp::modeCenterHz(int L0, int zoomMode)
{
    int listed = 0;
    for (const auto& b : kBandModes) {
        if (L0 >= b.lo && L0 <= b.hi) {
            if (zoomMode == kZoomWspr) listed = b.wspr;
            else if (zoomMode == kZoomFt2) listed = b.ft2;
            else if (zoomMode == kZoomFt4) listed = b.ft4;
            else if (zoomMode == kZoomFt8) listed = b.ft8;
            break;
        }
    }
    if (listed > 0) return listed;
    if (zoomMode == kZoomWspr) return L0 - 2000;
    if (zoomMode == kZoomFt2)  return L0 + 2000;
    if (zoomMode == kZoomFt4)  return L0 + 1000;
    if (zoomMode == kZoomFt8)  return L0;
    return L0;
}

int SpectrumApp::currentSpanHz(int rx, int sampleRate) const
{
    const int def = (zoomMode_ == kZoomFull) ? sampleRate : kZoomBwHz;
    const int s = (rx >= 0 && rx < kNumRadios && spanHz_[rx] > 0) ? spanHz_[rx] : def;
    if (s < 200) return 200;
    if (s > sampleRate) return sampleRate;
    return s;
}

bool SpectrumApp::zoomWindowHz(int rx, int L0, int sampleRate, int& fLo, int& fHi) const
{
    const int spanLo = L0 - sampleRate / 2;
    const int spanHi = L0 + sampleRate / 2;
    const int bw = currentSpanHz(rx, sampleRate);
    const int pan = (rx >= 0 && rx < kNumRadios) ? panHz_[rx] : 0;
    int c;
    if (zoomMode_ == kZoomFull)
        c = L0 + pan;
    else
        c = modeCenterHz(L0, zoomMode_) + kUsbCentreHz + pan;
    fLo = c - bw / 2;
    fHi = c + bw / 2;
    if (fHi < spanLo || fLo > spanHi) { fLo = spanLo; fHi = spanHi; return false; }
    if (fLo < spanLo) { fLo = spanLo; fHi = fLo + bw; }
    if (fHi > spanHi) { fHi = spanHi; fLo = fHi - bw; }
    if (fLo < spanLo) { fLo = spanLo; fHi = spanHi; }
    return true;
}

static void binsForHz(int L0, int sampleRate, int bins, int fLo, int fHi, int& bin0, int& bin1)
{
    const double hz0 = (double)L0 - 0.5 * (double)sampleRate;
    const double hzPerBin = (double)sampleRate / (double)bins;
    bin0 = (int)((fLo - hz0) / hzPerBin);
    bin1 = (int)((fHi - hz0) / hzPerBin);
    if (bin0 < 0) bin0 = 0;
    if (bin1 >= bins) bin1 = bins - 1;
    if (bin1 <= bin0) bin1 = bin0 + 1;
    if (bin1 >= bins) bin1 = bins - 1;
}

SpectrumApp::~SpectrumApp()
{
    usb_.stop();
    stopWorkers();
    gpu_.waitIdle();
    if (font_) DeleteObject(font_);
}

bool SpectrumApp::init(HINSTANCE hInst, int smNumber, bool simulate)
{
    hInst_ = hInst; smNumber_ = smNumber; simulate_ = simulate; gApp = this;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst_;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = kClassName;
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    if (!RegisterClassExW(&wc)) return false;

    wchar_t title[256];
    if (simulate_)
        swprintf(title, 256, L"Specktrom v1.1.22  —  SIMULATE");
    else if (smNumber_ < 0)
        swprintf(title, 256, L"Specktrom v1.1.22");
    else
        swprintf(title, 256, L"Specktrom v1.1.22  —  Tee %d", smNumber_);

    hwnd_ = CreateWindowExW(0, kClassName, title, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            0, 0, 1920, 1080, nullptr, nullptr, hInst_, nullptr);
    if (!hwnd_) return false;
    font_ = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    createButtons();
    for (int i = 0; i < kNumRadios; ++i) {
        RadioSlot& s = radios_[i];
        s.index = i;
        char nm[64];
        if (smNumber_ < 0) sprintf(nm, "CWSL%dBand", i);
        else               sprintf(nm, "CWSL%dBand%d", i, smNumber_);
        s.name = nm;
        s.sampleRate = kDefaultRate;
        s.blockInSamples = 2048;
        s.iq.assign(kFftSize, {0.f, 0.f});
        makeHann(s.window, kFftSize);
        s.db.assign(kFftSize, -120.f);
        s.waterfall.assign((size_t)kWaterfallRows * kFftSize, 0);
    }
    ShowWindow(hwnd_, SW_SHOWMAXIMIZED);
    UpdateWindow(hwnd_);
    if (!gpu_.init(hwnd_)) {
        MessageBoxW(hwnd_, L"DirectX 12 init failed. This program needs Windows 10 or 11 with DirectX 12.",
                    L"Specktrom", MB_ICONERROR);
        return false;
    }
    startWorkers();
    SetTimer(hwnd_, kTimerId, kTimerMs, nullptr);
    return true;
}

void SpectrumApp::createButtons()
{
    const DWORD style = WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON;
    btnView_  = CreateWindowW(L"BUTTON", L"2D | 3d", style, 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BTN_VIEW,  hInst_, nullptr);
    btnWspr_  = CreateWindowW(L"BUTTON", L"WSPR 3 kHz", style, 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BTN_WSPR,  hInst_, nullptr);
    btnFt2_   = CreateWindowW(L"BUTTON", L"FT2 3 kHz",  style, 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BTN_FT2,   hInst_, nullptr);
    btnFt4_   = CreateWindowW(L"BUTTON", L"FT4 3 kHz",  style, 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BTN_FT4,   hInst_, nullptr);
    btnFt8_   = CreateWindowW(L"BUTTON", L"FT8 3 kHz",  style, 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BTN_FT8,   hInst_, nullptr);
    btnReset_ = CreateWindowW(L"BUTTON", L"Reset zoom", style, 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BTN_RESET, hInst_, nullptr);
    btnZoomIn_  = CreateWindowW(L"BUTTON", L"+", style, 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BTN_ZOOMIN,  hInst_, nullptr);
    btnZoomOut_ = CreateWindowW(L"BUTTON", L"-", style, 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BTN_ZOOMOUT, hInst_, nullptr);
    btnAgc_ = CreateWindowW(L"BUTTON", L"AGC ON", style, 0, 0, 10, 10, hwnd_, (HMENU)(INT_PTR)IDC_BTN_AGC, hInst_, nullptr);
    HWND btns[] = { btnView_, btnWspr_, btnFt2_, btnFt4_, btnFt8_, btnReset_, btnZoomIn_, btnZoomOut_, btnAgc_ };
    for (HWND b : btns) if (b && font_) SendMessageW(b, WM_SETFONT, (WPARAM)font_, TRUE);
    layoutButtons();
}

void SpectrumApp::layoutButtons()
{
    GetClientRect(hwnd_, &client_);
    const int W = client_.right - client_.left;
    const int pad = 6, h = kToolbarH - 8, n = 9;
    int bw = (W - pad * (n + 1)) / n;
    if (bw < 44) bw = 44;
    if (bw > 160) bw = 160;
    HWND btns[] = { btnView_, btnWspr_, btnFt2_, btnFt4_, btnFt8_, btnReset_, btnZoomIn_, btnZoomOut_, btnAgc_ };
    int x = pad;
    for (int i = 0; i < n; ++i) {
        if (btns[i]) MoveWindow(btns[i], x, 4, bw, h, TRUE);
        x += bw + pad;
    }
}

void SpectrumApp::updateViewButton()
{
    if (btnView_) SetWindowTextW(btnView_, viewMode_ == kView3d ? L"2d | 3D" : L"2D | 3d");
}
void SpectrumApp::updateAgcButton()
{
    if (btnAgc_) SetWindowTextW(btnAgc_, usb_.agcOn() ? L"AGC ON" : L"agc off");
}
void SpectrumApp::toggleAgc()
{
    usb_.setAgc(!usb_.agcOn());
    updateAgcButton();
    invalidatePlots();
}

int SpectrumApp::run()
{
    MSG msg{};
    for (;;) {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return (int)msg.wParam;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        paintGpu();
    }
}

void SpectrumApp::toggleView() { viewMode_ = (viewMode_ == kView2d) ? kView3d : kView2d; updateViewButton(); invalidatePlots(); }
void SpectrumApp::setZoom(int mode)
{
    zoomMode_ = mode;
    for (int i = 0; i < kNumRadios; ++i) {
        panHz_[i] = 0;
        spanHz_[i] = (mode == kZoomFull) ? 0 : kZoomBwHz;
    }
    const bool digital = (mode == kZoomWspr || mode == kZoomFt2 || mode == kZoomFt4 || mode == kZoomFt8);
    usb_.setAgc(!digital);
    updateAgcButton();
    if (digital) {
        int rx = usb_.running() ? usb_.rx() : focusRx_;
        if (rx < 0) rx = hitTestRadio(mouseX_, mouseY_);
        if (rx < 0) {
            for (int i = 0; i < kNumRadios; ++i)
                if (radios_[i].connected || simulate_) { rx = i; break; }
        }
        if (rx >= 0 && radios_[rx].L0 > 100000) {
            const double dial = (double)modeCenterHz(radios_[rx].L0, mode);
            const int sr = radios_[rx].sampleRate > 0 ? radios_[rx].sampleRate : kDefaultRate;
            if (!usb_.running() || usb_.rx() != rx)
                usb_.start(rx, dial, sr);
            else
                usb_.nudge(dial - usb_.tuneHz());
            usb_.setAgc(false);
            updateAgcButton();
        }
    }
    invalidatePlots();
}

void SpectrumApp::zoomSpan(bool zoomIn)
{
    if (usb_.running() && usb_.rx() >= 0) {
        zoomSpanRadio(usb_.rx(), zoomIn);
        return;
    }
    int rx = focusRx_;
    if (rx < 0) rx = hitTestRadio(mouseX_, mouseY_);
    if (rx >= 0) {
        zoomSpanRadio(rx, zoomIn);
        return;
    }
    for (int i = 0; i < kNumRadios; ++i) {
        if (paneValid_[i]) zoomSpanRadio(i, zoomIn);
    }
}

void SpectrumApp::zoomSpanRadio(int rx, bool zoomIn)
{
    if (rx < 0 || rx >= kNumRadios) return;
    const int sr = radios_[rx].sampleRate > 0 ? radios_[rx].sampleRate : kDefaultRate;
    const int L0 = radios_[rx].L0;
    int fLo = 0, fHi = 0;
    zoomWindowHz(rx, L0, sr, fLo, fHi);
    int span = fHi - fLo;
    if (span < 200) span = 200;
    double centre;
    if (usb_.running() && usb_.rx() == rx)
        centre = usb_.tuneHz() + 0.5 * (double)kZoomBwHz;
    else {
        int dummyRx = -1;
        double mouseHz = 0.0;
        if (freqAtPoint(mouseX_, mouseY_, dummyRx, mouseHz) && dummyRx == rx)
            centre = mouseHz;
        else
            centre = 0.5 * ((double)fLo + (double)fHi);
    }
    int newSpan = zoomIn ? (int)(span * 0.5) : (int)(span * 2.0);
    if (newSpan < 200) newSpan = 200;
    if (newSpan > sr) newSpan = sr;
    spanHz_[rx] = newSpan;
    if (zoomMode_ == kZoomFull)
        panHz_[rx] = (int)(centre - (double)L0);
    else
        panHz_[rx] = (int)(centre - (double)(modeCenterHz(L0, zoomMode_) + kUsbCentreHz));
    // Keep the window inside the slice.
    int nLo = 0, nHi = 0;
    zoomWindowHz(rx, L0, sr, nLo, nHi);
    (void)nLo; (void)nHi;
    invalidatePlots();
}

void SpectrumApp::onMouseWheel(int x, int y, int delta)
{
    const int notches = delta / 120;
    if (notches == 0) return;

    if ((GetKeyState(VK_CONTROL) & 0x8000) && notches != 0) {
        zoomSpan(notches > 0);
        return;
    }

    if (usb_.running()) {
        double step = 10.0; // Hz per notch
        if (GetKeyState(VK_SHIFT) & 0x8000) step = 50.0;
        const int rx = usb_.rx();
        double hz = usb_.tuneHz() + step * (double)notches;
        if (rx >= 0 && rx < kNumRadios) {
            const int L0 = radios_[rx].L0;
            const int sr = radios_[rx].sampleRate > 0 ? radios_[rx].sampleRate : kDefaultRate;
            const double lo = (double)L0 - 0.5 * (double)sr;
            const double hi = (double)L0 + 0.5 * (double)sr;
            if (hz < lo) hz = lo;
            if (hz > hi) hz = hi;
        }
        usb_.nudge(hz - usb_.tuneHz());
        invalidatePlots();
        return;
    }

    int rx = focusRx_;
    if (rx < 0) rx = hitTestRadio(x, y);
    if (rx < 0) return;
    RadioSlot& slot = radios_[rx];
    const int sr = slot.sampleRate > 0 ? slot.sampleRate : kDefaultRate;
    const int L0 = slot.L0;
    const int bw = currentSpanHz(rx, sr);
    if (bw >= sr) return; // fully zoomed out — nothing to pan
    const int spanLo = L0 - sr / 2;
    const int spanHi = L0 + sr / 2;
    const int step = ((bw / 15) > 50 ? (bw / 15) : 50) * notches;
    int pan = panHz_[rx] + step;
    const int centre0 = (zoomMode_ == kZoomFull) ? L0 : (modeCenterHz(L0, zoomMode_) + kUsbCentreHz);
    int fLo = centre0 + pan - bw / 2;
    int fHi = centre0 + pan + bw / 2;
    if (fLo < spanLo) pan += (spanLo - fLo);
    if (fHi > spanHi) pan -= (fHi - spanHi);
    panHz_[rx] = pan;
    invalidatePlots();
}
void SpectrumApp::invalidatePlots()
{
    RECT r; GetClientRect(hwnd_, &r); r.top = kToolbarH;
    if (r.bottom > r.top) InvalidateRect(hwnd_, &r, FALSE);
}

LRESULT CALLBACK SpectrumApp::WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (!gApp) return DefWindowProc(h, m, w, l);
    switch (m) {
    case WM_SIZE: GetClientRect(h, &gApp->client_); gApp->layoutButtons(); gApp->invalidatePlots(); return 0;
    case WM_TIMER: if (w == kTimerId) gApp->onTimer(); return 0;
    case WM_MOUSEMOVE: gApp->onMouseMove((int)(short)LOWORD(l), (int)(short)HIWORD(l)); return 0;
    case WM_MOUSELEAVE: gApp->onMouseLeave(); return 0;
    case WM_LBUTTONDBLCLK: gApp->onDoubleClick((int)(short)LOWORD(l), (int)(short)HIWORD(l)); return 0;
    case WM_LBUTTONDOWN: gApp->onLeftDown((int)(short)LOWORD(l), (int)(short)HIWORD(l)); return 0;
    case WM_LBUTTONUP: gApp->onLeftUp((int)(short)LOWORD(l), (int)(short)HIWORD(l)); return 0;
    case WM_RBUTTONDOWN: gApp->onRightClick((int)(short)LOWORD(l), (int)(short)HIWORD(l)); return 0;
    case WM_MOUSEWHEEL: {
        POINT pt = { (int)(short)LOWORD(l), (int)(short)HIWORD(l) };
        ScreenToClient(h, &pt);
        gApp->onMouseWheel(pt.x, pt.y, GET_WHEEL_DELTA_WPARAM(w));
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case IDC_BTN_VIEW:  gApp->toggleView(); break;
        case IDC_BTN_WSPR:  gApp->setZoom(kZoomWspr); break;
        case IDC_BTN_FT2:   gApp->setZoom(kZoomFt2);  break;
        case IDC_BTN_FT4:   gApp->setZoom(kZoomFt4);  break;
        case IDC_BTN_FT8:   gApp->setZoom(kZoomFt8);  break;
        case IDC_BTN_RESET: gApp->setZoom(kZoomFull); break;
        case IDC_BTN_ZOOMIN:  gApp->zoomSpan(true);  break;
        case IDC_BTN_ZOOMOUT: gApp->zoomSpan(false); break;
        case IDC_BTN_AGC: gApp->toggleAgc(); break;
        }
        return 0;
    case WM_KEYDOWN:
        if (w == '3' || w == VK_SPACE || w == 'V') gApp->toggleView();
        else if (w == '1') gApp->setZoom(kZoomWspr);
        else if (w == '2') gApp->setZoom(kZoomFt2);
        else if (w == '4') gApp->setZoom(kZoomFt4);
        else if (w == '8') gApp->setZoom(kZoomFt8);
        else if (w == '0' || w == 'R') gApp->setZoom(kZoomFull);
        else if (w == VK_ESCAPE) {
            if (gApp->usb_.running()) gApp->usb_.stop();
            else gApp->setFocusRadio(-1);
        }
        else if (w == 'S') gApp->usb_.stop();
        else if (w == 'L') gApp->usb_.toggleSideband();
        else if (w == 'A') gApp->toggleAgc();
        else if (w == VK_LEFT)  gApp->onMouseWheel(gApp->mouseX_, gApp->mouseY_, -120);
        else if (w == VK_RIGHT) gApp->onMouseWheel(gApp->mouseX_, gApp->mouseY_,  120);
        else if (w == VK_OEM_PLUS || w == VK_ADD || w == '=') gApp->zoomSpan(true);
        else if (w == VK_OEM_MINUS || w == VK_SUBTRACT) gApp->zoomSpan(false);
        return 0;
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_DESTROY: gApp->usb_.stop(); gApp->stopWorkers(); KillTimer(h, kTimerId); PostQuitMessage(0); return 0;
    default: return DefWindowProc(h, m, w, l);
    }
}

void SpectrumApp::onTimer() { invalidatePlots(); }
void SpectrumApp::onMouseMove(int x, int y)
{
    if (!trackingMouse_) {
        TRACKMOUSEEVENT tme{}; tme.cbSize = sizeof(tme); tme.dwFlags = TME_LEAVE; tme.hwndTrack = hwnd_;
        TrackMouseEvent(&tme); trackingMouse_ = true;
    }
    mouseX_ = x; mouseY_ = y; mouseInPlot_ = (y >= kToolbarH);
    if (draggingTune_ && usb_.running()) {
        int rx = -1;
        double hz = 0.0;
        if (freqAtPoint(x, y, rx, hz) && rx == usb_.rx())
            usb_.nudge(hz - usb_.tuneHz());
    }
}
void SpectrumApp::onMouseLeave()
{
    trackingMouse_ = false;
    if (!draggingTune_) { mouseInPlot_ = false; mouseX_ = mouseY_ = -1; }
}
void SpectrumApp::onLeftDown(int x, int y)
{
    SetFocus(hwnd_);
    if (!usb_.running()) return;
    int rx = -1;
    double hz = 0.0;
    if (!freqAtPoint(x, y, rx, hz) || rx != usb_.rx()) return;
    const double dial = usb_.tuneHz();
    if (hz < dial - 80.0 || hz > dial + (double)kZoomBwHz + 80.0) return;
    draggingTune_ = true;
    SetCapture(hwnd_);
    usb_.nudge(hz - dial);
}
void SpectrumApp::onLeftUp(int, int)
{
    if (!draggingTune_) return;
    draggingTune_ = false;
    ReleaseCapture();
}
int SpectrumApp::hitTestRadio(int x, int y) const
{
    for (int i = 0; i < kNumRadios; ++i) {
        if (!paneValid_[i]) continue;
        const RECT& r = paneRect_[i];
        if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) return i;
    }
    return -1;
}
void SpectrumApp::setFocusRadio(int rx)
{
    if (rx < 0 || rx >= kNumRadios) rx = -1;
    if (focusRx_ == rx) return;
    focusRx_ = rx;
    for (int i = 0; i < kNumRadios; ++i) paneValid_[i] = false;
    invalidatePlots();
}
void SpectrumApp::onDoubleClick(int x, int y)
{
    if (y < kToolbarH) return;
    if (focusRx_ >= 0) { setFocusRadio(-1); return; }
    const int hit = hitTestRadio(x, y);
    if (hit >= 0) setFocusRadio(hit);
    SetFocus(hwnd_);
}

bool SpectrumApp::freqAtPoint(int x, int y, int& rx, double& hz) const
{
    rx = hitTestRadio(x, y);
    if (rx < 0) return false;
    const RECT& pr = paneRect_[rx];
    if (y < pr.top + kHeaderH) return false;
    int ax0 = axisX0_[rx], ax1 = axisX1_[rx];
    if (ax1 <= ax0) { ax0 = pr.left + 4; ax1 = pr.right - 4; }
    if (x < ax0 || x >= ax1 || ax1 <= ax0 + 1) return false;
    int L0 = radios_[rx].L0;
    int sr = radios_[rx].sampleRate;
    int fLo = 0, fHi = 0;
    zoomWindowHz(rx, L0, sr, fLo, fHi);
    const double t = (double)(x - ax0) / (double)(ax1 - ax0);
    hz = (double)fLo + t * (double)(fHi - fLo);
    return true;
}

void SpectrumApp::onRightClick(int x, int y)
{
    SetFocus(hwnd_);
    int rx = -1;
    double hz = 0.0;
    if (!freqAtPoint(x, y, rx, hz)) {
        if (usb_.running()) usb_.stop();
        return;
    }
    const int sr = radios_[rx].sampleRate > 0 ? radios_[rx].sampleRate : kDefaultRate;
    if (usb_.running() && usb_.rx() == rx) {
        const double dial = usb_.tuneHz();
        if (hz >= dial - 50.0 && hz <= dial + (double)kZoomBwHz + 50.0) {
            usb_.stop();
            return;
        }
    }
    usb_.start(rx, hz, sr);
    const bool digital = (zoomMode_ == kZoomWspr || zoomMode_ == kZoomFt2 || zoomMode_ == kZoomFt4 || zoomMode_ == kZoomFt8);
    usb_.setAgc(!digital);
}

bool SpectrumApp::tryOpenSlot(RadioSlot& slot)
{
    if (slot.sm.IsOpen()) return true;
    char err[256] = {};
    if (!slot.sm.Open(slot.name.c_str(), FALSE, err)) return false;
    SM_HDR* h = slot.sm.GetHeader();
    if (h) {
        if (h->SampleRate > 0) slot.sampleRate = h->SampleRate;
        if (h->BlockInSamples > 0) slot.blockInSamples = h->BlockInSamples;
        slot.L0 = h->L0;
    }
    slot.connected = true;
    return true;
}

void SpectrumApp::startWorkers()
{
    for (int i = 0; i < kNumRadios; ++i) {
        radios_[i].run = true;
        radios_[i].worker = std::thread(&SpectrumApp::worker, this, i);
    }
}
void SpectrumApp::stopWorkers()
{
    for (int i = 0; i < kNumRadios; ++i) {
        radios_[i].run = false;
        if (radios_[i].sm.IsOpen()) radios_[i].sm.BreakWaitForNewData();
    }
    for (int i = 0; i < kNumRadios; ++i) {
        if (radios_[i].worker.joinable()) radios_[i].worker.join();
        radios_[i].sm.Close();
    }
}

void SpectrumApp::simulateBlock(RadioSlot& slot)
{
    const float sr = (float)slot.sampleRate;
    static thread_local unsigned rng = 0x1234u + (unsigned)slot.index * 97u;
    const int genN = 2048;
    std::vector<std::complex<float>> buf((size_t)genN);
    static const int simL0[] = { 1840000, 3573000, 7074000, 10136000, 14074000, 21074000, 28074000 };
    slot.L0 = simL0[slot.index % 7];
    const int wspr = modeCenterHz(slot.L0, kZoomWspr);
    const int ft2  = modeCenterHz(slot.L0, kZoomFt2);
    const int ft4  = modeCenterHz(slot.L0, kZoomFt4);
    const int ft8  = modeCenterHz(slot.L0, kZoomFt8);
    const double tones[] = {
        (double)(wspr - slot.L0) + 200.0, (double)(ft2 - slot.L0) + 400.0,
        (double)(ft4 - slot.L0) + 600.0, (double)(ft8 - slot.L0) + 800.0,
        -80000.0 + slot.index * 3000.0, 72000.0 - slot.index * 2500.0
    };
    const double twopi = 6.283185307179586;
    for (int n = 0; n < genN; ++n) {
        rng = rng * 1664525u + 1013904223u;
        float ii = ((int)(rng >> 16) - 32768) / 32768.0f * 0.04f;
        rng = rng * 1664525u + 1013904223u;
        float qq = ((int)(rng >> 16) - 32768) / 32768.0f * 0.04f;
        for (double f : tones) {
            const double ph = twopi * f * (double)n / (double)sr;
            const float a = (std::abs(f) < 25000.0) ? 0.35f : 0.18f;
            ii += a * (float)std::cos(ph);
            qq += a * (float)std::sin(ph);
        }
        buf[(size_t)n] = {ii, qq};
    }
    processBlock(slot, buf.data(), genN);
    slot.connected = true;
    slot.lastWrite = GetTickCount();
}

void SpectrumApp::worker(int i)
{
    RadioSlot& slot = radios_[i];
    std::vector<std::complex<float>> block;
    int failStreak = 0;
    while (slot.run) {
        if (simulate_) { simulateBlock(slot); Sleep(11); continue; }
        if (!slot.sm.IsOpen()) {
            if (!tryOpenSlot(slot)) { Sleep(500); continue; }
            block.resize((size_t)slot.blockInSamples);
        }
        if (!slot.sm.WaitForNewData(750)) {
            if (++failStreak > 8) { slot.connected = false; slot.sm.Close(); failStreak = 0; }
            continue;
        }
        failStreak = 0;
        SM_HDR* h = slot.sm.GetHeader();
        if (h) {
            slot.sampleRate = h->SampleRate > 0 ? h->SampleRate : kDefaultRate;
            slot.L0 = h->L0;
            if (h->BlockInSamples > 0 && h->BlockInSamples != slot.blockInSamples) {
                slot.blockInSamples = h->BlockInSamples;
                block.resize((size_t)slot.blockInSamples);
            }
        }
        const DWORD need = (DWORD)slot.blockInSamples * sizeof(std::complex<float>);
        int drained = 0;
        while (slot.sm.BytesToRead() >= need) {
            if (!slot.sm.Read((PBYTE)block.data(), need)) break;
            if (++drained > 16) break;
        }
        if (drained == 0) continue;
        slot.lastWrite = slot.sm.GetLastWrite();
        slot.connected = true;
        const int n = slot.blockInSamples < kFftSize ? slot.blockInSamples : kFftSize;
        processBlock(slot, block.data(), n);
    }
}

void SpectrumApp::processBlock(RadioSlot& slot, const std::complex<float>* samples, int n)
{
    if (n <= 0) return;
    if ((int)slot.iq.size() != kFftSize) slot.iq.assign(kFftSize, {0.f, 0.f});
    if (n >= kFftSize) {
        memcpy(slot.iq.data(), samples + (n - kFftSize), (size_t)kFftSize * sizeof(std::complex<float>));
        slot.iqCount = kFftSize;
    } else {
        const int keep = kFftSize - n;
        if (slot.iqCount >= kFftSize && keep > 0)
            memmove(slot.iq.data(), slot.iq.data() + n, (size_t)keep * sizeof(std::complex<float>));
        else if (slot.iqCount + n > kFftSize) {
            const int drop = slot.iqCount + n - kFftSize;
            memmove(slot.iq.data(), slot.iq.data() + drop, (size_t)(slot.iqCount - drop) * sizeof(std::complex<float>));
            slot.iqCount -= drop;
        }
        const int dest = (slot.iqCount < kFftSize) ? slot.iqCount : keep;
        memcpy(slot.iq.data() + dest, samples, (size_t)n * sizeof(std::complex<float>));
        slot.iqCount += n;
        if (slot.iqCount > kFftSize) slot.iqCount = kFftSize;
    }
    if (slot.iqCount < kFftSize) return;
    std::vector<std::complex<float>> fft((size_t)kFftSize);
    for (int k = 0; k < kFftSize; ++k) fft[(size_t)k] = slot.iq[(size_t)k] * slot.window[(size_t)k];
    fftRadix2(fft.data(), kFftSize);
    std::vector<float> db((size_t)kFftSize);
    const float norm = 1.0f / (float)kFftSize;
    for (int k = 0; k < kFftSize; ++k) {
        const auto z = fft[(size_t)k] * norm;
        const float mag2 = z.real() * z.real() + z.imag() * z.imag() + 1e-20f;
        db[(size_t)k] = 10.0f * std::log10(mag2);
    }
    std::vector<float> shifted((size_t)kFftSize);
    const int half = kFftSize / 2;
    for (int k = 0; k < half; ++k) {
        shifted[(size_t)k] = db[(size_t)(k + half)];
        shifted[(size_t)(k + half)] = db[(size_t)k];
    }
    std::lock_guard<std::mutex> lock(slot.mtx);
    slot.db.swap(shifted);
    unsigned char* row = &slot.waterfall[(size_t)slot.wfWrite * kFftSize];
    float peak = -200.f, acc = 0.f;
    for (int k = 0; k < kFftSize; ++k) {
        const float d = slot.db[(size_t)k];
        if (d > peak) peak = d;
        acc += d;
    }
    const float mean = acc / (float)kFftSize;
    float lo = mean - 15.f, hi = peak + 3.f;
    if (hi - lo < 25.f) lo = hi - 25.f;
    const float span = hi - lo;
    for (int k = 0; k < kFftSize; ++k) {
        float v = (slot.db[(size_t)k] - lo) / span;
        if (v < 0.f) v = 0.f; if (v > 1.f) v = 1.f;
        row[k] = (unsigned char)(v * 255.0f);
    }
    slot.wfWrite = (slot.wfWrite + 1) % kWaterfallRows;
    slot.hasSpectrum = true;
    if (usb_.running())
        usb_.pushIq(slot.index, samples, n, slot.L0, slot.sampleRate);
}

static void palRgb(unsigned char v, float& r, float& g, float& b)
{
    const float t = v / 255.0f;
    if (t < 0.25f) { const float u = t / 0.25f; r = 0; g = 0; b = (20 + 180 * u) / 255.f; }
    else if (t < 0.50f) { const float u = (t - 0.25f) / 0.25f; r = 0; g = (220 * u) / 255.f; b = 200 / 255.f; }
    else if (t < 0.75f) { const float u = (t - 0.50f) / 0.25f; r = u; g = 220 / 255.f; b = (200 * (1.0f - u)) / 255.f; }
    else { const float u = (t - 0.75f) / 0.25f; r = 1.f; g = (220 + 35 * u) / 255.f; b = u; }
}

void SpectrumApp::blitLabel(int x, int y, const wchar_t* text, unsigned cr, unsigned bg)
{
    if (!text || !font_) return;
    HDC hdc = CreateCompatibleDC(nullptr);
    if (!hdc) return;
    HGDIOBJ oldF = SelectObject(hdc, font_);
    SIZE sz{}; GetTextExtentPoint32W(hdc, text, (int)wcslen(text), &sz);
    const int tw = sz.cx + 10, th = sz.cy + 8;
    if (tw <= 0 || th <= 0) { SelectObject(hdc, oldF); DeleteDC(hdc); return; }
    HDC mem = CreateCompatibleDC(hdc);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = tw; bmi.bmiHeader.biHeight = -th;
    bmi.bmiHeader.biPlanes = 1; bmi.bmiHeader.biBitCount = 32; bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(mem, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ oldB = SelectObject(mem, bmp);
    RECT rc = { 0, 0, tw, th };
    HBRUSH br = CreateSolidBrush(bg);
    FillRect(mem, &rc, br); DeleteObject(br);
    SetBkMode(mem, TRANSPARENT); SelectObject(mem, font_); SetTextColor(mem, cr);
    TextOutW(mem, 4, 3, text, (int)wcslen(text));
    GdiFlush();
    // GDI 32-bit DIBs leave alpha = 0. DX12 blend is SrcAlpha, so labels were invisible.
    if (bits) {
        unsigned char* pix = (unsigned char*)bits;
        const int n = tw * th;
        for (int i = 0; i < n; ++i)
            pix[i * 4 + 3] = 255;
    }
    gpu_.addTexturedQuad((float)x, (float)y, (float)tw, (float)th, (unsigned char*)bits, tw, th);
    SelectObject(mem, oldB); DeleteObject(bmp); DeleteDC(mem);
    SelectObject(hdc, oldF); DeleteDC(hdc);
}

void SpectrumApp::draw3dFftGpu(int rx, int plotX, int plotY, int plotW, int plotH,
                              const std::vector<unsigned char>& wf, int wfWrite,
                              int bin0, int bin1)
{
    if (plotW < 16 || plotH < 16) return;
    gpu_.addFilledRect((float)plotX, (float)plotY, (float)plotW, (float)plotH, 6/255.f, 8/255.f, 14/255.f);
    const int cols = kFftSize, rows = kWaterfallRows;
    int nf = plotW / 3;
    int nt = plotH / 5;
    if (nf < 48) nf = 48;
    if (nf > 256) nf = 256;
    if (nt < 24) nt = 24;
    if (nt > rows) nt = rows;
    if (nt > 80) nt = 80;
    if (bin0 < 0) bin0 = 0;
    if (bin1 >= cols) bin1 = cols - 1;
    if (bin1 <= bin0) bin1 = (bin0 + 8 < cols) ? bin0 + 8 : cols - 1;
    const int useCols = bin1 - bin0 + 1;
    std::vector<unsigned char> grid((size_t)nt * nf, 0);
    for (int t = 0; t < nt; ++t) {
        const int src = (wfWrite - nt + t + rows * 4) % rows;
        const unsigned char* srcRow = &wf[(size_t)src * cols];
        for (int f = 0; f < nf; ++f) {
            const int c0 = bin0 + f * useCols / nf;
            const int c1 = bin0 + (f + 1) * useCols / nf;
            int peak = 0;
            for (int c = c0; c < c1 && c <= bin1 && c < cols; ++c)
                if (srcRow[c] > peak) peak = srcRow[c];
            grid[(size_t)t * nf + f] = (unsigned char)peak;
        }
    }
    const float margin = 8.f;
    const float usableW = (float)plotW - 2.f * margin;
    const float usableH = (float)plotH - 2.f * margin;
    const float freqStepX = usableW * 0.72f / (float)(nf - 1);
    const float freqStepY = usableH * 0.18f / (float)(nf - 1);
    const float timeStepX = -usableW * 0.22f / (float)(nt - 1);
    const float timeStepY =  usableH * 0.38f / (float)(nt - 1);
    const float ampScale  = usableH * 0.42f / 255.f;
    const float originX   = (float)plotX + margin + usableW * 0.22f;
    const float originY   = (float)plotY + margin + usableH * 0.72f;
    // Front ridge (newest time) is the frequency axis the user reads.
    const float xLo = originX + (float)(nt - 1) * timeStepX;
    const float xHi = originX + (float)(nf - 1) * freqStepX + (float)(nt - 1) * timeStepX;
    if (rx >= 0 && rx < kNumRadios) {
        axisX0_[rx] = (int)(xLo < xHi ? xLo : xHi);
        axisX1_[rx] = (int)(xLo < xHi ? xHi : xLo);
        if (axisX1_[rx] <= axisX0_[rx]) axisX1_[rx] = axisX0_[rx] + 1;
    }
    int usbF0 = 0, usbF1 = -1;
    bool usbBand = false;
    if (usb_.running() && usb_.rx() == rx && radios_[rx].sampleRate > 0) {
        const double hz0 = (double)radios_[rx].L0 - 0.5 * (double)radios_[rx].sampleRate;
        const double hzPer = (double)radios_[rx].sampleRate / (double)kFftSize;
        const double uh = usb_.tuneHz();
        const int bA = (int)((uh - hz0) / hzPer);
        const int bB = (int)((uh + (double)kZoomBwHz - hz0) / hzPer);
        auto binToF = [&](int bin) -> int {
            int f = (bin - bin0) * (nf - 1) / (useCols > 1 ? useCols : 1);
            if (f < 0) f = 0;
            if (f > nf - 1) f = nf - 1;
            return f;
        };
        if (bB >= bin0 && bA <= bin1) {
            usbF0 = binToF(bA);
            usbF1 = binToF(bB);
            if (usbF1 <= usbF0) usbF1 = usbF0 + 1;
            if (usbF1 > nf - 1) usbF1 = nf - 1;
            usbBand = usbF1 > usbF0;
        }
    }

    auto proj = [&](int f, int t, unsigned char amp, float& x, float& y) {
        x = originX + f * freqStepX + t * timeStepX;
        y = originY + f * freqStepY + t * timeStepY - (float)amp * ampScale;
    };
    std::vector<GpuVert> tris;
    tris.reserve((size_t)(nt - 1) * (nf - 1) * 6);
    for (int t = 0; t < nt - 1; ++t) {
        const float shade = 0.55f + 0.45f * ((float)t / (float)(nt - 1));
        for (int f = 0; f < nf - 1; ++f) {
            const unsigned char a00 = grid[(size_t)t * nf + f];
            const unsigned char a10 = grid[(size_t)t * nf + f + 1];
            const unsigned char a01 = grid[(size_t)(t + 1) * nf + f];
            const unsigned char a11 = grid[(size_t)(t + 1) * nf + f + 1];
            const int avg = ((int)a00 + a10 + a01 + a11) / 4;
            if (avg < 6 && !(usbBand && f >= usbF0 && f < usbF1)) continue;
            float r, g, b; palRgb((unsigned char)avg, r, g, b); r *= shade; g *= shade; b *= shade;
            if (usbBand && f >= usbF0 && f < usbF1) {
                r = r * 0.35f + 0.25f;
                g = g * 0.35f + 0.95f;
                b = b * 0.35f + 0.70f;
            }
            float x00,y00,x10,y10,x01,y01,x11,y11;
            proj(f,t,a00,x00,y00); proj(f+1,t,a10,x10,y10);
            proj(f,t+1,a01,x01,y01); proj(f+1,t+1,a11,x11,y11);
            GpuVert q[6] = {
                {x00,y00,r,g,b,1,0,0},{x10,y10,r,g,b,1,0,0},{x11,y11,r,g,b,1,0,0},
                {x00,y00,r,g,b,1,0,0},{x11,y11,r,g,b,1,0,0},{x01,y01,r,g,b,1,0,0}
            };
            tris.insert(tris.end(), q, q + 6);
        }
    }
    if (!tris.empty()) gpu_.addTriangles(tris.data(), (int)tris.size());

    if (usbBand) {
        // Ribbons on the mesh: USB dial and dial+3 kHz, following amplitude vs time.
        auto ridge = [&](int f) {
            std::vector<GpuVert> line((size_t)nt);
            for (int t = 0; t < nt; ++t) {
                unsigned char amp = grid[(size_t)t * nf + f];
                float x, y;
                proj(f, t, amp, x, y);
                line[(size_t)t] = {x, y, 0.35f, 1.f, 0.75f, 1.f, 0, 0};
            }
            gpu_.addLineStrip(line.data(), nt);
        };
        ridge(usbF0);
        ridge(usbF1);
        std::vector<GpuVert> front((size_t)(usbF1 - usbF0 + 1));
        int nfront = 0;
        for (int f = usbF0; f <= usbF1; ++f) {
            unsigned char amp = grid[(size_t)(nt - 1) * nf + f];
            float x, y;
            proj(f, nt - 1, amp, x, y);
            front[(size_t)nfront++] = {x, y, 0.35f, 1.f, 0.75f, 1.f, 0, 0};
        }
        if (nfront >= 2) gpu_.addLineStrip(front.data(), nfront);
        blitLabel(plotX + 6, plotY + 18, L"USB 3 kHz on mesh", RGB(160, 255, 220), RGB(6, 8, 14));
    }
}

void SpectrumApp::paintGpu()
{
    if (!gpu_.ready() || !hwnd_) return;
    GetClientRect(hwnd_, &client_);
    const int W = client_.right - client_.left;
    const int H = client_.bottom - client_.top;
    if (W <= 8 || H <= 8) return;
    gpu_.beginFrame(W, H);
    gpu_.clear(12/255.f, 12/255.f, 16/255.f);
    gpu_.addFilledRect(0, 0, (float)W, (float)kToolbarH, 0.08f, 0.08f, 0.10f);
    int active[kNumRadios]; int nActive = 0;
    for (int i = 0; i < kNumRadios; ++i) paneValid_[i] = false;
    for (int i = 0; i < kNumRadios; ++i)
        if (simulate_ || radios_[i].connected) active[nActive++] = i;
    const int plotTop = kToolbarH, plotH = H - plotTop;
    if (nActive == 0) {
        blitLabel(40, plotTop + plotH / 2,
                  L"No CWSL_Tee rings open. Enable 192 kHz slices in Skimmer Server, or run --simulate.",
                  RGB(200, 200, 210), RGB(12, 12, 16));
    } else {
        if (focusRx_ >= 0) {
            bool shown = false;
            for (int v = 0; v < nActive; ++v) if (active[v] == focusRx_) {
                RECT r = { 0, plotTop, W, plotTop + plotH }; drawRadioGpu(focusRx_, r); shown = true; break;
            }
            if (!shown) focusRx_ = -1;
        }
        if (focusRx_ < 0) {
            const int cols = (nActive <= 1) ? 1 : 2;
            const int rows = (nActive + cols - 1) / cols;
            const int cellW = W / cols, cellH = plotH / rows;
            for (int vis = 0; vis < nActive; ++vis) {
                const int col = vis % cols, row = vis / cols;
                int x0 = col * cellW;
                if ((nActive % cols) == 1 && vis == nActive - 1) x0 = (W - cellW) / 2;
                RECT r = { x0, plotTop + row * cellH, x0 + cellW, plotTop + (row + 1) * cellH };
                drawRadioGpu(active[vis], r);
            }
        }
    }
    gpu_.endFrame();
}

void SpectrumApp::drawRadioGpu(int i, const RECT& r)
{
    RadioSlot local;
    {
        std::lock_guard<std::mutex> lock(radios_[i].mtx);
        local.connected = radios_[i].connected; local.sampleRate = radios_[i].sampleRate;
        local.L0 = radios_[i].L0; local.name = radios_[i].name; local.hasSpectrum = radios_[i].hasSpectrum;
        local.db = radios_[i].db; local.waterfall = radios_[i].waterfall; local.wfWrite = radios_[i].wfWrite;
        local.lastWrite = radios_[i].lastWrite;
    }
    paneRect_[i] = r; paneValid_[i] = true;
    const int x = r.left, y = r.top, w = r.right - r.left, h = r.bottom - r.top;
    gpu_.addFilledRect((float)x, (float)y, (float)w, (float)h, 18/255.f, 18/255.f, 24/255.f);
    int fLo = 0, fHi = 0;
    const bool zoomOk = zoomWindowHz(i, local.L0, local.sampleRate, fLo, fHi);
    const wchar_t* modeName = (viewMode_ == kView3d) ? L"3D" : L"2D";
    wchar_t zoomName[48];
    const int viewBw = (fHi > fLo) ? (fHi - fLo) : local.sampleRate;
    const wchar_t* modeTag =
        (zoomMode_ == kZoomWspr) ? L"WSPR" :
        (zoomMode_ == kZoomFt2)  ? L"FT2"  :
        (zoomMode_ == kZoomFt4)  ? L"FT4"  :
        (zoomMode_ == kZoomFt8)  ? L"FT8"  : L"SPAN";
    if (viewBw >= 10000)
        swprintf(zoomName, 48, L"%s %.0f kHz", modeTag, viewBw / 1000.0);
    else
        swprintf(zoomName, 48, L"%s %d Hz", modeTag, viewBw);
    wchar_t line[360];
    wchar_t usbTxt[80] = L"";
    if (usb_.running() && usb_.rx() == i)
        swprintf(usbTxt, 80, L"   %s %.6f MHz → SPK%s",
                 usb_.lsb() ? L"LSB" : L"USB", usb_.tuneHz() / 1e6,
                 usb_.agcOn() ? L"  AGC on" : L"  AGC off");
    swprintf(line, 360, L"RX%d  %S   LO %.3f MHz   %s   [%s]  zoom %s%s%s%s",
        i, local.name.c_str(), local.L0 / 1e6,
        local.connected ? L"LIVE" : (simulate_ ? L"SIM" : L"NO CWSL_Tee"),
        modeName, zoomName,
        (zoomMode_ != kZoomFull && !zoomOk) ? L" (mode off-slice)" : L"",
        (focusRx_ == i) ? L"   FULL  dbl-click/Esc back" : L"",
        usbTxt);
    blitLabel(x + 8, y + 3, line, local.connected ? RGB(90, 220, 140) : RGB(230, 90, 90), RGB(18, 18, 24));
    const int plotX = x + 4, plotW = w - 8, labelH = 28, avail = h - kHeaderH - labelH;
    if (avail < 8) return;
    int specH = 0, specY = 0, d3H = 0, d3Y = 0, wfH = 0, wfY = 0;
    if (viewMode_ == kView3d) { d3Y = y + kHeaderH; d3H = avail; }
    else { specH = avail / 2; specY = y + kHeaderH; wfY = specY + specH; wfH = avail - specH; }
    if (specH > 0) gpu_.addFilledRect((float)plotX, (float)specY, (float)plotW, (float)specH, 8/255.f, 8/255.f, 12/255.f);
    if (wfH > 0) gpu_.addFilledRect((float)plotX, (float)wfY, (float)plotW, (float)wfH, 4/255.f, 6/255.f, 12/255.f);
    int bin0 = 0, bin1 = kFftSize - 1;
    if ((int)local.db.size() >= 2)
        binsForHz(local.L0, local.sampleRate, (int)local.db.size(), fLo, fHi, bin0, bin1);
    if (local.hasSpectrum && specH > 8 && plotW > 4 && (int)local.db.size() >= 2) {
        const int bins = (int)local.db.size();
        float peak = -200.f, acc = 0.f; int nacc = 0;
        for (int k = bin0; k <= bin1 && k < bins; ++k) {
            if (local.db[(size_t)k] > peak) peak = local.db[(size_t)k];
            acc += local.db[(size_t)k]; ++nacc;
        }
        const float mean = nacc ? acc / (float)nacc : -80.f;
        float dbMin = mean - 15.f, dbMax = peak + 3.f;
        if (dbMax - dbMin < 25.f) dbMin = dbMax - 25.f;
        const float span = dbMax - dbMin;
        const int ptsN = (plotW > 1024) ? 1024 : plotW;
        const int spanBins = (bin1 > bin0) ? (bin1 - bin0) : 1;
        std::vector<GpuVert> pts((size_t)ptsN);
        for (int xpix = 0; xpix < ptsN; ++xpix) {
            const int k0 = bin0 + xpix * spanBins / (ptsN - 1);
            float vmax = local.db[(size_t)std::min(k0, bins - 1)];
            const int k1 = bin0 + (xpix + 1) * spanBins / (ptsN - 1);
            for (int k = k0; k <= k1 && k < bins; ++k)
                if (local.db[(size_t)k] > vmax) vmax = local.db[(size_t)k];
            float v = (vmax - dbMin) / span; if (v < 0) v = 0; if (v > 1) v = 1;
            pts[(size_t)xpix].x = (float)plotX + (float)xpix * (float)plotW / (float)(ptsN - 1);
            pts[(size_t)xpix].y = (float)(specY + specH - 2) - v * (float)(specH - 4);
            pts[(size_t)xpix].r = 80/255.f; pts[(size_t)xpix].g = 220/255.f; pts[(size_t)xpix].b = 1.f; pts[(size_t)xpix].a = 1.f;
        }
        gpu_.addLineStrip(pts.data(), ptsN);
    }
    if (d3H > 8 && local.hasSpectrum)
        draw3dFftGpu(i, plotX, d3Y, plotW, d3H, local.waterfall, local.wfWrite, bin0, bin1);
    if (wfH > 2 && plotW > 2 && local.hasSpectrum) {
        const int rows = kWaterfallRows, cols = kFftSize;
        const int srcW = (bin1 >= bin0) ? (bin1 - bin0 + 1) : cols;
        const int tw = (srcW > kWfTexW) ? kWfTexW : srcW, th = rows;
        std::vector<unsigned char> pixels((size_t)tw * th * 4, 0);
        for (int row = 0; row < th; ++row) {
            const int src = (local.wfWrite - rows + row + rows * 4) % rows;
            const unsigned char* srcRow = &local.waterfall[(size_t)src * cols];
            unsigned char* dst = &pixels[(size_t)row * tw * 4];
            for (int c = 0; c < tw; ++c) {
                const int srcC = bin0 + c * srcW / tw;
                const unsigned char v = (srcC >= 0 && srcC < cols) ? srcRow[srcC] : 0;
                float r, g, b; palRgb(v, r, g, b);
                dst[c * 4 + 0] = (unsigned char)(b * 255.f);
                dst[c * 4 + 1] = (unsigned char)(g * 255.f);
                dst[c * 4 + 2] = (unsigned char)(r * 255.f);
                dst[c * 4 + 3] = 255;
            }
        }
        gpu_.addTexturedQuad((float)plotX, (float)wfY, (float)plotW, (float)wfH, pixels.data(), tw, th);
    }
    if (viewMode_ != kView3d) {
        axisX0_[i] = plotX;
        axisX1_[i] = plotX + plotW;
    }
    const int tickY = y + h - labelH + 4;
    wchar_t tick[64];
    swprintf(tick, 64, L"%.3f", fLo / 1e6);
    blitLabel(plotX, tickY, tick, RGB(160, 170, 180), RGB(18, 18, 24));
    swprintf(tick, 64, L"%.3f", 0.5f * (fLo + fHi) / 1e6);
    blitLabel(plotX + plotW / 2 - 24, tickY, tick, RGB(160, 170, 180), RGB(18, 18, 24));
    swprintf(tick, 64, L"%.3f MHz", fHi / 1e6);
    blitLabel(plotX + plotW - 90, tickY, tick, RGB(160, 170, 180), RGB(18, 18, 24));
    const int plotTop = y + kHeaderH, plotBot = y + h - labelH;
    int ax0 = axisX0_[i], ax1 = axisX1_[i];
    if (ax1 <= ax0) { ax0 = plotX; ax1 = plotX + plotW; }
    if (viewMode_ != kView3d && usb_.running() && usb_.rx() == i && (ax1 - ax0) > 1 && fHi > fLo) {
        const double uh = usb_.tuneHz();
        const double uhi = uh + (double)kZoomBwHz; // 3 kHz USB passband above dial
        auto hzToX = [&](double hz) -> int {
            double t = (hz - (double)fLo) / (double)(fHi - fLo);
            if (t < 0) t = 0; if (t > 1) t = 1;
            return ax0 + (int)(t * (ax1 - ax0));
        };
        const bool any = (uhi >= (double)fLo && uh <= (double)fHi);
        if (any) {
            const int x0 = hzToX(uh);
            const int x1 = hzToX(uhi);
            int bw = x1 - x0; if (bw < 2) bw = 2;
            gpu_.addFilledRect((float)x0, (float)plotTop, (float)bw, (float)(plotBot - plotTop),
                               80/255.f, 1.f, 180/255.f, 0.22f);
            GpuVert edges[4] = {
                {(float)x0, (float)plotTop, 1.f, 80/255.f, 1.f, 180/255.f, 0, 0},
                {(float)x0, (float)plotBot, 1.f, 80/255.f, 1.f, 180/255.f, 0, 0},
                {(float)x1, (float)plotTop, 1.f, 80/255.f, 1.f, 180/255.f, 0, 0},
                {(float)x1, (float)plotBot, 1.f, 80/255.f, 1.f, 180/255.f, 0, 0}
            };
            gpu_.addLineStrip(edges, 2);
            gpu_.addLineStrip(edges + 2, 2);
            blitLabel(x0 + 3, plotTop + 2, L"USB 3 kHz", RGB(160, 255, 220), RGB(8, 16, 14));
        }
    }
    if (mouseInPlot_ && (ax1 - ax0) > 1 && mouseX_ >= ax0 && mouseX_ < ax1 && mouseY_ >= plotTop && mouseY_ < plotBot) {
        const double t = (double)(mouseX_ - ax0) / (double)(ax1 - ax0);
        const double hz = (double)fLo + t * (double)(fHi - fLo);
        const long long hzR = (long long)(hz + (hz >= 0 ? 0.5 : -0.5));
        GpuVert hair[2] = {
            {(float)mouseX_, (float)plotTop, 1.f, 220/255.f, 80/255.f, 1.f, 0, 0},
            {(float)mouseX_, (float)plotBot, 1.f, 220/255.f, 80/255.f, 1.f, 0, 0}
        };
        gpu_.addLineStrip(hair, 2);
        wchar_t freq[96];
        swprintf(freq, 96, L"%lld Hz   %.6f MHz", hzR, hzR / 1e6);
        int tx = mouseX_ + 8; if (tx + 180 > plotX + plotW) tx = mouseX_ - 188; if (tx < plotX) tx = plotX;
        int ty = mouseY_ - 22; if (ty < plotTop) ty = mouseY_ + 8;
        blitLabel(tx, ty, freq, RGB(255, 230, 90), RGB(8, 10, 16));
    }
}
