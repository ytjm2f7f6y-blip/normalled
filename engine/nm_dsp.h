// Normalled: the small DSP pieces of its own (everything else is Mutable Instruments' code).
//   - RipplesFilter: Ripples is an analog module, so there is no code to port. This models its
//     circuit: four transconductance (OTA) integrator stages in a resonant loop, each saturating
//     softly, with the 2-pole band pass, 2-pole low pass and 4-pole low pass taken from the stages,
//     as the hardware's three outputs are.
//   - Resampler: a windowed-sinc converter between fixed rates (the engine runs at 48 kHz, as
//     Plaits and Rings do; Clouds runs at 32 kHz; the host runs at whatever it likes).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace nm {

constexpr float kPi = 3.14159265358979f;

inline float clampf(float x, float lo, float hi) { return std::min(hi, std::max(lo, x)); }
inline float semitones(float s) { return std::exp2(s * (1.f / 12.f)); }

// tanh, accurate enough for saturation and cheap.
inline float softclip(float x) {
    x = clampf(x, -3.f, 3.f);
    const float x2 = x * x;
    return x * (27.f + x2) / (27.f + 9.f * x2);
}

struct OnePoleHP {
    float z = 0.f, a = 0.f;
    void set(float hz, float rate) { a = std::exp(-2.f * kPi * hz / rate); }
    float process(float x) {
        z = x + a * (z - x);  // z tracks the low part
        return x - z;
    }
    void reset() { z = 0.f; }
};

// The Ripples model. cutoff in Hz, resonance 0..1, drive 0..1. mode 0: LP4, 1: LP2, 2: BP2.
class RipplesFilter {
public:
    void setRate(float r) { rate_ = r; }
    void reset() { s_[0] = s_[1] = s_[2] = s_[3] = 0.f; y4_ = 0.f; }
    float process(float in, float cutoffHz, float resonance, float drive, int mode) {
        // Two steps per sample (the loop's saturation needs the extra headroom above 20 kHz).
        const float fc = clampf(cutoffHz, 10.f, rate_ * 0.45f);
        const float g = std::tan(kPi * fc / (2.f * rate_));
        const float G = g / (1.f + g);
        const float k = 4.1f * resonance * resonance * (1.02f - 0.25f * resonance);
        const float gain = 1.f + 7.f * drive * drive;
        // A little of the input rides past the resonance, as the hardware's level stays up.
        const float x = softclip(in * gain * 0.7f) * (1.f + 0.45f * k);
        float out = 0.f;
        for (int step = 0; step < 2; ++step) {
            const float u = softclip(x - k * y4_);
            float v = u;
            float y[4];
            for (int i = 0; i < 4; ++i) {
                // A one-pole integrator (trapezoidal), its input bent by the OTA's tanh.
                const float w = (softclip(v) - s_[i]) * G;
                y[i] = w + s_[i];
                s_[i] = y[i] + w;
                v = y[i];
            }
            y4_ = y[3];
            if (mode == 0) out = y[3];
            else if (mode == 1) out = y[1];
            else out = 2.f * (y[0] - y[1]);
        }
        if (!std::isfinite(out)) { reset(); out = 0.f; }
        return out / (gain * 0.55f + 0.45f);
    }
private:
    float rate_ = 48000.f, s_[4] = {}, y4_ = 0.f;
};

// A windowed-sinc resampler for a fixed ratio (in rate / out rate), streaming one channel.
class Resampler {
public:
    void init(double inRate, double outRate, int halfTaps = 16) {
        ratio_ = inRate / outRate;
        half_ = halfTaps;
        cutoff_ = 0.92 * std::min(1.0, 1.0 / ratio_);     // of the lower Nyquist
        phases_ = 256;
        table_.assign(size_t(phases_ + 1) * size_t(2 * half_), 0.f);
        for (int p = 0; p <= phases_; ++p) {
            const double frac = double(p) / phases_;
            double sum = 0.0;
            for (int t = 0; t < 2 * half_; ++t) {
                const double x = (t - half_ + 1) - frac;     // distance from the output point
                const double s = x == 0.0 ? cutoff_ : std::sin(M_PI * x * cutoff_) / (M_PI * x);
                const double wpos = (x / half_);
                const double w = std::fabs(wpos) >= 1.0 ? 0.0 : 0.42 + 0.5 * std::cos(M_PI * wpos) + 0.08 * std::cos(2 * M_PI * wpos);
                table_[size_t(p) * size_t(2 * half_) + size_t(t)] = float(s * w);
                sum += s * w;
            }
            for (int t = 0; t < 2 * half_; ++t) table_[size_t(p) * size_t(2 * half_) + size_t(t)] /= float(sum);
        }
        hist_.assign(size_t(4 * half_ + 4096), 0.f);
        reset();
    }
    void reset() {
        std::fill(hist_.begin(), hist_.end(), 0.f);
        write_ = 2 * half_;
        pos_ = double(half_);
    }
    // Feed input samples.
    void push(const float* in, int n) {
        for (int i = 0; i < n; ++i) {
            if (write_ >= int(hist_.size())) compact();
            hist_[size_t(write_++)] = in[i];
        }
    }
    // How many output samples can be made now.
    int available() const {
        const double last = double(write_ - half_ - 1);
        if (pos_ > last) return 0;
        return int((last - pos_) / ratio_) + 1;
    }
    int pull(float* out, int n) {
        int made = 0;
        const double last = double(write_ - half_ - 1);
        while (made < n && pos_ <= last) {
            const int ip = int(pos_);
            const double frac = pos_ - ip;
            const int ph = int(frac * phases_ + 0.5);
            const float* k = &table_[size_t(ph) * size_t(2 * half_)];
            const float* h = &hist_[size_t(ip - half_ + 1)];
            float acc = 0.f;
            for (int t = 0; t < 2 * half_; ++t) acc += h[t] * k[t];
            out[made++] = acc;
            pos_ += ratio_;
        }
        return made;
    }
    int latencyIn() const { return half_; }
private:
    void compact() {
        const int keep = std::max(0, int(pos_) - half_ - 1);
        const int n = write_ - keep;
        std::memmove(hist_.data(), hist_.data() + keep, size_t(n) * sizeof(float));
        write_ = n;
        pos_ -= keep;
    }
    double ratio_ = 1.0, cutoff_ = 1.0, pos_ = 0.0;
    int half_ = 16, phases_ = 256, write_ = 0;
    std::vector<float> table_, hist_;
};

// A fixed-capacity FIFO of floats (no allocation on the audio thread).
class Fifo {
public:
    void init(size_t capacity) { buf_.assign(capacity + 1, 0.f); r_ = w_ = 0; }
    void clear() { r_ = w_ = 0; }
    size_t size() const { return (w_ + buf_.size() - r_) % buf_.size(); }
    void push(float x) {
        buf_[w_] = x;
        w_ = (w_ + 1) % buf_.size();
        if (w_ == r_) r_ = (r_ + 1) % buf_.size();     // full: drop the oldest
    }
    void push(const float* x, int n) { for (int i = 0; i < n; ++i) push(x[i]); }
    float pop() {
        if (r_ == w_) return 0.f;
        const float x = buf_[r_];
        r_ = (r_ + 1) % buf_.size();
        return x;
    }
private:
    std::vector<float> buf_;
    size_t r_ = 0, w_ = 0;
};

// Fixed-ratio 3:2 conversions for Clouds (48 kHz <-> 32 kHz), built on the same resampler.
struct StereoResampler {
    Resampler l, r;
    void init(double in, double out, int halfTaps = 16) { l.init(in, out, halfTaps); r.init(in, out, halfTaps); }
    void reset() { l.reset(); r.reset(); }
};

}  // namespace nm
