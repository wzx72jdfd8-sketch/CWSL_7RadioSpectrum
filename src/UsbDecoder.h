#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <complex>
#include <atomic>
#include <mutex>
#include <vector>
#include <cstdint>

// USB SSB monitor: mix CWSL_Tee IQ to the clicked carrier, low-pass /
// decimate to 12 kHz, AGC, and play on the default waveOut device.
class UsbDecoder {
public:
    static const int kAudioRate = 12000;
    static const int kHdrCount  = 4;
    static const int kHdrSamp   = 1024;

    UsbDecoder() = default;
    ~UsbDecoder() { stop(); }

    bool start(int rx, double tuneHz, int iqRate);
    void stop();
    bool running() const { return running_.load(); }
    int  rx() const { return rx_.load(); }
    double tuneHz() const { return tuneHz_.load(); }
    void nudge(double deltaHz);
    void setLsb(bool lsb) { lsb_.store(lsb); }
    bool lsb() const { return lsb_.load(); }
    void toggleSideband() { lsb_.store(!lsb_.load()); }
    void setAgc(bool on) { agcOn_.store(on); }
    bool agcOn() const { return agcOn_.load(); }

    void pushIq(int rx, const std::complex<float>* samples, int n, int L0, int iqRate);

private:
    static void CALLBACK waveProc(HWAVEOUT h, UINT msg, DWORD_PTR inst, DWORD_PTR p1, DWORD_PTR p2);
    void refill(WAVEHDR* hdr);
    void demodBlock(const std::complex<float>* samples, int n, int L0, int iqRate);

    std::atomic<bool>   running_{false};
    std::atomic<int>    rx_{-1};
    std::atomic<double> tuneHz_{0.0};
    std::atomic<bool>   lsb_{false};
    std::atomic<bool>   agcOn_{true};

    HWAVEOUT wave_ = nullptr;
    WAVEHDR  hdr_[kHdrCount]{};
    std::vector<short> pcm_[kHdrCount];

    std::mutex mtx_;
    std::vector<short> q_;
    size_t qHead_ = 0, qTail_ = 0;

    double phase_ = 0.0;
    double decimAccI_ = 0.0, decimAccQ_ = 0.0;
    int    decimCount_ = 0;
    int    decimN_ = 16;
    double hpfX_ = 0.0, hpfY_ = 0.0;
    double agc_ = 1.0;

    // 300 Hz high-pass + 3 kHz low-pass (two cascaded Butterworth biquads) at 12 kHz.
    struct Biquad {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1 = 0, z2 = 0;
        double process(double x) {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() { z1 = z2 = 0; }
    };
    Biquad hpf2_;
    Biquad lpf_[2];
    void designFilters();

    static const int kFirN = 63;
    static const int kHilbN = 31;
    std::vector<double> fir_;
    std::vector<double> hilb_;
    std::vector<double> firZi_;
    std::vector<double> firZq_;
    std::vector<double> hilbZ_;
    std::vector<double> iDelay_;
    int firPos_ = 0;
    int hilbPos_ = 0;
    int iPos_ = 0;
};
