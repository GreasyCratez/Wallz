// sig.h - test signals of our own, a WAV writer and small measuring helpers.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <string>
#include <vector>

typedef std::vector<float> Buf;
constexpr float SR = 44100;
static unsigned gRng = 5;
inline float noise() { gRng = gRng * 1664525u + 1013904223u; return float(int(gRng)) / 2147483648.f; }

struct Music { Buf drums, chord, bass, b808; };
inline Music music(float bpm = 88, int bars = 4)
{
    const float q = 60 / bpm * SR; const size_t N = size_t(q * 4 * bars);
    Music m{Buf(N), Buf(N), Buf(N), Buf(N)};
    auto add = [&](Buf& o, float at, float len, auto fn) { const size_t s = size_t(at * q); for (size_t i = 0; i < size_t(len * SR) && s + i < N; i++) o[s + i] += fn(float(i) / SR); };
    for (int bar = 0; bar < bars; bar++)
    {
        for (float k : {0.f, 1.75f, 2.5f}) { float ph = 0; add(m.drums, bar * 4 + k, .3f, [&](float t) { ph += (48 + 110 * std::exp(-t * 32)) / SR; return .55f * std::sin(6.2832f * ph) * std::exp(-t * 11); }); }
        for (float k : {1.f, 3.f}) add(m.drums, bar * 4 + k, .22f, [&](float t) { return .26f * noise() * std::exp(-t * 22) + .25f * std::sin(6.2832f * 190 * t) * std::exp(-t * 28); });
        for (int h = 0; h < 8; h++) { float z = 0; add(m.drums, bar * 4 + h * .5f + (h & 1 ? .06f : 0), .05f, [&](float t) { const float n = noise(), y = n - z; z = n; return .07f * y * std::exp(-t * 90); }); }
        static const float ch[4][4] = {{220, 261.63f, 329.63f, 392}, {174.61f, 220, 261.63f, 329.63f}, {146.83f, 220, 261.63f, 349.23f}, {164.81f, 207.65f, 293.66f, 392}};
        for (float at : {0.f, 1.5f}) for (int v = 0; v < 4; v++) { const float f = ch[bar % 4][v]; add(m.chord, bar * 4 + at + v * .02f, 1.4f, [&](float t) { return .10f * std::sin(6.2832f * f * t + 1.6f * std::exp(-t * 5) * std::sin(6.2832f * f * t)) * std::min(1.f, t * 300) * std::exp(-t * 2.2f); }); }
        static const float bs[4] = {55, 43.65f, 36.71f, 41.2f};
        for (float at : {0.f, .75f, 2.f, 3.25f}) { const float f = bs[bar % 4] * (at == 2.f ? 2 : 1); add(m.bass, bar * 4 + at, .5f, [&](float t) { float y = 0; for (int h = 1; h < 8; h++) y += std::sin(6.2832f * f * h * t) / h * std::exp(-t * h * 2.5f); return .2f * y * std::min(1.f, t * 200) * std::min(1.f, (.5f - t) * 30); }); }
        for (float at : {0.f, 2.f}) { float ph = 0; add(m.b808, bar * 4 + at, 1.2f, [&](float t) { ph += (43.65f + 90 * std::exp(-t * 40)) / SR; return .5f * std::sin(6.2832f * ph) * std::exp(-t * 2.2f) * std::min(1.f, t * 500); }); }
    }
    return m;
}
inline void wav(const std::string& p, const Buf& l, const Buf& r)
{
    FILE* f = std::fopen(p.c_str(), "wb"); if (!f) return;
    const unsigned n = unsigned(l.size()), d = n * 4, v[11] = {0x46464952, 36 + d, 0x45564157, 0x20746d66, 16, 0x00020001, 44100, 176400, 0x00100004, 0x61746164, d};
    std::fwrite(v, 4, 11, f);
    for (unsigned i = 0; i < n; i++) { short s[2] = {short(std::max(-1.f, std::min(1.f, l[i])) * 32767), short(std::max(-1.f, std::min(1.f, r[i])) * 32767)}; std::fwrite(s, 2, 2, f); }
    std::fclose(f);
}
inline double rmsOf(const Buf& x, size_t a, size_t b) { double e = 0; b = std::min(b, x.size()); for (size_t i = a; i < b; i++) e += double(x[i]) * x[i]; return std::sqrt(e / std::max<size_t>(1, b - a)); }
inline double dB(double v) { return 20 * std::log10(v + 1e-12); }
inline double peakOf(const Buf& x, size_t a = 0, size_t b = ~size_t(0)) { double p = 0; for (size_t i = a; i < std::min(b, x.size()); i++) p = std::max(p, std::fabs(double(x[i]))); return p; }
// magnitude of one frequency (Hann window) over [a, a+n)
inline double tone(const Buf& x, size_t a, size_t n, double f)
{
    std::complex<double> s = 0, w = std::polar(1.0, -2 * 3.14159265358979 * f / SR), z = 1;
    double norm = 0;
    for (size_t i = 0; i < n && a + i < x.size(); i++) { const double h = .5 - .5 * std::cos(2 * 3.14159265358979 * i / n); s += z * (double(x[a + i]) * h); z *= w; norm += h; }
    return 2 * std::abs(s) / norm;
}
// the strongest frequency within +-4 % of `about`
inline double peakFreq(const Buf& x, size_t a, size_t n, double about)
{
    double lo = about * .96, hi = about * 1.04, best = about;
    for (int pass = 0; pass < 4; pass++)
    {
        double bv = -1; const double step = (hi - lo) / 40;
        for (int i = 0; i <= 40; i++) { const double f = lo + step * i, v = tone(x, a, n, f); if (v > bv) { bv = v; best = f; } }
        lo = best - step; hi = best + step;
    }
    return best;
}
