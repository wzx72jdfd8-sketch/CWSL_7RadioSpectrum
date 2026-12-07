#include "UsbDecoder.h"
#include <cmath>
#include <cstring>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

void UsbDecoder::designFilters()
{
    auto make = [](bool lowpass, double fc, double fs, double Q) -> Biquad {
        Biquad b;
        const double w0 = 2.0 * M_PI * fc / fs;
        const double cw = std::cos(w0);
        const double sw = std::sin(w0);
        const double alpha = sw / (2.0 * Q);
        double b0, b1, b2;
        if (lowpass) {
            b0 = (1.0 - cw) * 0.5;
            b1 = 1.0 - cw;
            b2 = (1.0 - cw) * 0.5;
        } else {
            b0 = (1.0 + cw) * 0.5;
            b1 = -(1.0 + cw);
            b2 = (1.0 + cw) * 0.5;
        }
        const double a0 = 1.0 + alpha;
        b.b0 = b0 / a0;
        b.b1 = b1 / a0;
        b.b2 = b2 / a0;
        b.a1 = (-2.0 * cw) / a0;
        b.a2 = (1.0 - alpha) / a0;
        return b;
    };
    // USB voice passband at 12 kHz audio: 300 Hz .. 3000 Hz.
    hpf2_ = make(false, 300.0, (double)kAudioRate, 0.7071);
    lpf_[0] = make(true, 3000.0, (double)kAudioRate, 0.541196);
    lpf_[1] = make(true, 3000.0, (double)kAudioRate, 1.306563);

    // Anti-alias FIR before ÷16. Cutoff 4 kHz so the 12 kHz stream has no image of the 3 kHz passband.
    const int iqRate = decimN_ * kAudioRate;
    fir_.assign(kFirN, 0.0);
    const int mid = kFirN / 2;
    const double fc = 4000.0 / (double)iqRate;
    double sum = 0.0;
    for (int n = 0; n < kFirN; ++n) {
        const int k = n - mid;
        const double w = 0.54 - 0.46 * std::cos(2.0 * M_PI * n / (kFirN - 1));
        const double sinc = (k == 0) ? 2.0 * fc : std::sin(2.0 * M_PI * fc * k) / (M_PI * k);
        fir_[n] = sinc * w;
        sum += fir_[n];
    }
    for (double& t : fir_) t /= sum;
    firZi_.assign(kFirN, 0.0);
    firZq_.assign(kFirN, 0.0);
    firPos_ = 0;

    // 31-tap Hilbert on the 12 kHz Q channel. I is delayed by 15 samples to match.
    hilb_.assign(kHilbN, 0.0);
    const int hm = kHilbN / 2;
    for (int n = 0; n < kHilbN; ++n) {
        const int k = n - hm;
        if (k == 0 || (k & 1) == 0) { hilb_[n] = 0.0; continue; }
        const double w = 0.54 - 0.46 * std::cos(2.0 * M_PI * n / (kHilbN - 1));
        hilb_[n] = w * (2.0 / (M_PI * k));
    }
    hilbZ_.assign(kHilbN, 0.0);
    iDelay_.assign(kHilbN, 0.0);
    hilbPos_ = iPos_ = 0;
}

bool UsbDecoder::start(int rx, double tuneHz, int iqRate)
{
    stop();
    if (iqRate <= 0) iqRate = 192000;
    decimN_ = iqRate / kAudioRate;
    if (decimN_ < 2) decimN_ = 2;
    phase_ = 0.0;
    decimAccI_ = decimAccQ_ = 0.0;
    decimCount_ = 0;
    hpfX_ = hpfY_ = 0.0;
    agc_ = 8.0;
    designFilters();
    q_.assign(kAudioRate * 2, 0); // 2 s ring
    qHead_ = qTail_ = 0;

    WAVEFORMATEX fmt{};
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 1;
    fmt.nSamplesPerSec = kAudioRate;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 2;
    fmt.nAvgBytesPerSec = kAudioRate * 2;

    if (waveOutOpen(&wave_, WAVE_MAPPER, &fmt, (DWORD_PTR)&UsbDecoder::waveProc,
                    (DWORD_PTR)this, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
        wave_ = nullptr;
        return false;
    }

    for (int i = 0; i < kHdrCount; ++i) {
        pcm_[i].assign(kHdrSamp, 0);
        hdr_[i] = {};
        hdr_[i].lpData = (LPSTR)pcm_[i].data();
        hdr_[i].dwBufferLength = (DWORD)(kHdrSamp * sizeof(short));
        waveOutPrepareHeader(wave_, &hdr_[i], sizeof(WAVEHDR));
        waveOutWrite(wave_, &hdr_[i], sizeof(WAVEHDR));
    }

    rx_.store(rx);
    tuneHz_.store(tuneHz);
    running_.store(true);
    return true;
}

void UsbDecoder::nudge(double deltaHz)
{
    if (!running_.load()) return;
    tuneHz_.store(tuneHz_.load() + deltaHz);
}

void UsbDecoder::stop()
{
    running_.store(false);
    rx_.store(-1);
    if (!wave_) return;
    waveOutReset(wave_);
    for (int i = 0; i < kHdrCount; ++i) {
        if (hdr_[i].lpData)
            waveOutUnprepareHeader(wave_, &hdr_[i], sizeof(WAVEHDR));
        hdr_[i] = {};
        pcm_[i].clear();
    }
    waveOutClose(wave_);
    wave_ = nullptr;
}

void CALLBACK UsbDecoder::waveProc(HWAVEOUT, UINT msg, DWORD_PTR inst, DWORD_PTR p1, DWORD_PTR)
{
    if (msg != WOM_DONE || !inst) return;
    auto* self = reinterpret_cast<UsbDecoder*>(inst);
    if (!self->running_.load()) return;
    self->refill(reinterpret_cast<WAVEHDR*>(p1));
}

void UsbDecoder::refill(WAVEHDR* hdr)
{
    if (!hdr || !hdr->lpData) return;
    auto* dst = reinterpret_cast<short*>(hdr->lpData);
    const int n = (int)(hdr->dwBufferLength / sizeof(short));
    std::lock_guard<std::mutex> lock(mtx_);
    const size_t cap = q_.size();
    for (int i = 0; i < n; ++i) {
        if (qHead_ != qTail_) {
            dst[i] = q_[qHead_];
            qHead_ = (qHead_ + 1) % cap;
        } else {
            dst[i] = 0;
        }
    }
    if (wave_ && running_.load())
        waveOutWrite(wave_, hdr, sizeof(WAVEHDR));
}

void UsbDecoder::pushIq(int rx, const std::complex<float>* samples, int n, int L0, int iqRate)
{
    if (!running_.load() || rx != rx_.load() || !samples || n <= 0) return;
    demodBlock(samples, n, L0, iqRate);
}

void UsbDecoder::demodBlock(const std::complex<float>* samples, int n, int L0, int iqRate)
{
    if (iqRate <= 0) iqRate = 192000;
    const int decim = (iqRate / kAudioRate) < 2 ? 2 : (iqRate / kAudioRate);
    const double twoPi = 2.0 * M_PI;
    const double tune = tuneHz_.load();
    const double offset = tune - (double)L0; // Hz relative to slice centre
    const double w = twoPi * offset / (double)iqRate;

    std::lock_guard<std::mutex> lock(mtx_);
    const size_t cap = q_.size();
    if (cap == 0) return;

    for (int i = 0; i < n; ++i) {
        const double c = std::cos(phase_);
        const double s = std::sin(phase_);
        phase_ += w;
        if (phase_ > twoPi) phase_ -= twoPi;
        if (phase_ < -twoPi) phase_ += twoPi;

        // Mix so the clicked carrier sits at DC. USB energy is then +300..+2700 Hz.
        const double ii = (double)samples[i].real();
        const double qq = (double)samples[i].imag();
        const double mi = ii * c + qq * s;
        const double mq = qq * c - ii * s;

        if (fir_.empty()) continue;
        firZi_[firPos_] = mi;
        firZq_[firPos_] = mq;
        double fi = 0.0, fq = 0.0;
        int idx = firPos_;
        for (int k = 0; k < kFirN; ++k) {
            fi += fir_[k] * firZi_[idx];
            fq += fir_[k] * firZq_[idx];
            if (--idx < 0) idx = kFirN - 1;
        }
        firPos_ = (firPos_ + 1) % kFirN;

        if (++decimCount_ < decim) continue;
        decimCount_ = 0;

        // Phasing SSB: delay I to the Hilbert group delay, then USB = I - H(Q), LSB = I + H(Q).
        iDelay_[iPos_] = fi;
        const int iRead = (iPos_ + 1) % kHilbN;
        const double iD = iDelay_[iRead];
        iPos_ = iRead;

        hilbZ_[hilbPos_] = fq;
        double hQ = 0.0;
        int hidx = hilbPos_;
        for (int k = 0; k < kHilbN; ++k) {
            hQ += hilb_[k] * hilbZ_[hidx];
            if (--hidx < 0) hidx = kHilbN - 1;
        }
        hilbPos_ = (hilbPos_ + 1) % kHilbN;

        double x = lsb_.load() ? (iD + hQ) : (iD - hQ);
        x = hpf2_.process(x);
        x = lpf_[0].process(x);
        x = lpf_[1].process(x);

        const double env = std::fabs(x);
        if (agcOn_.load()) {
            const double target = 0.18;
            if (env > 1e-6) {
                const double want = target / env;
                agc_ = agc_ * 0.995 + want * 0.005;
            }
            if (agc_ > 80.0) agc_ = 80.0;
            if (agc_ < 0.2) agc_ = 0.2;
        }
        // WSPR/FT# want a fixed gain so relative SNR is not pumped.
        const double g = agcOn_.load() ? agc_ : 8.0;
        double a = x * g;
        if (a > 0.95) a = 0.95;
        if (a < -0.95) a = -0.95;

        const size_t next = (qTail_ + 1) % cap;
        if (next == qHead_)
            qHead_ = (qHead_ + 1) % cap; // drop oldest if the speaker is behind
        q_[qTail_] = (short)(a * 30000.0);
        qTail_ = next;
    }
}
