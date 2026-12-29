// wz_engine.h - Wallz: a bank of strings that ring because something was played near them.
//
//   in L+R /2 -> Drive (soft preamp) -> fixed low-pass -> resampled to the STRING CLOCK
//             -> 5 or 12 strings (delay, damping filter, DC block, tuning all-pass, own soft limiter; top of Decay adds
//                feedback round the whole bank) -> spread -> resampled back -> fixed low-pass, low cut, wooden body
//             -> level governor -> mixed with the untouched dry signal
//
// The whole bank runs at its own sample rate: 144 samples are one period of the root string. TUNE moves that rate, so all
// strings move together, darker and rougher when low, and the LFO bends them without any string length changing.
// Lengths only change with Mode, Tuning and Octave: each string then cross-fades from the old read point to the new one.
//
// Header-only and free of the plugin framework, so tests/engine_test.cpp drives it directly.
// MIT, (c) 2026 GreasyCratez.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace wz {

constexpr float kPi = 3.14159265358979f;
constexpr int   kStrings = 12;
constexpr int   kLen = 1024, kMask = kLen - 1;          // one string's delay line
constexpr int   kIn = 512, kInMask = kIn - 1;           // host-rate input ring
constexpr int   kOut = 512, kOutMask = kOut - 1;        // string-rate output ring
constexpr int   kRootLen = 144;
constexpr float kString = 1.9f;               // the strings' output level
constexpr float kHold = 1.05f, kHoldSteady = 1.28f;   // long view (amplitude over the input): struck playing +0.4 dB, held +2 dB
constexpr float kLid = 1.3f, kLidSteady = 2.1f;       // ceiling of a swell over the input's loudest 0.4 s lately (power): +1 / +3 dB
constexpr float kMinRate = 2600, kMaxRate = 96000;      // limits of the string clock
constexpr int   kZ = 4, kOs = 512;                      // resampler: zero crossings each side, table steps per crossing
constexpr int   kInDelay = 110;                         // host samples: the widest resampler kernel at the lowest clock

enum Mode { Single, Thirds, Fifths, Chroma };
enum Tuning { Own, Major, Minor, Sus, Octaves, Minor7 };

struct Settings
{
    float root = 130.813f;      // Hz of the root string before the octave switch; already quantised, fine tuned and morphed
    int   octave = 0;           // -1, 0, +1
    int   mode = Single, tuning = Own;
    float damping = .7f, decay = .55f, mix = .5f, drive = .25f;
    float buzz = 0, spread = .5f, body = .2f, lowcut = 0;
    float rate = .6f, amount = .1f, shape = 0, skew = .5f;
    int   wave = 0;             // 0 periodic, 1 random
    double lfoPhase = -1;       // >= 0: locked to the song
    float modTune = 1, modMix = 0, modDrive = 0, modDamp = 0, modDecay = 0;     // -1 .. 1
    int   solo = -1;            // tests only: hear one string
    bool  nogov = false;        // tests only: the bare bank, no level governor
    float level = 1;
    bool  engage = true, trails = false;
    // bends, 0..1, all zero when the Bend switch is off
    float peg = 0, crack = 0, rust = 0, starve = 0, cross = 0, stuck = 0, hammer = 0;
};

// Soft limiter: exactly linear up to t, then bends to a ceiling of 1.
inline float softLim(float x, float t)
{
    const float a = std::fabs(x);
    if (a <= t) return x;
    const float e = (a - t) / (1 - t);
    const float y = t + (1 - t) * e / (1 + e);
    return x < 0 ? -y : y;
}

inline float pow2(float x)          // 2^x, good to 0.01 cent, cheap enough for every sample
{
    x = std::max(-60.f, std::min(60.f, x));
    const int i = int(x + 64.f) - 64;
    const float f = x - float(i);
    const float p = 1.f + f * (.69314718f + f * (.24022651f + f * (.05550411f + f * (.00961813f + f * (.00133336f + f * .00015404f)))));
    union { uint32_t u; float v; } s; s.u = uint32_t(i + 127) << 23;
    return p * s.v;
}

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set(int type, float f, float q, float sr)      // 0 low-pass, 1 high-pass, 2 band-pass (gain 1 at f)
    {
        const float w = 2 * kPi * std::min(f, sr * .45f) / sr, c = std::cos(w), al = std::sin(w) / (2 * q), a0 = 1 + al;
        if (type == 0)      { b0 = (1 - c) / 2; b1 = 1 - c;    b2 = b0; }
        else if (type == 1) { b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0; }
        else                { b0 = al;          b1 = 0;        b2 = -al; }
        b0 /= a0; b1 /= a0; b2 /= a0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
    float run(float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void clear() { z1 = z2 = 0; }
    void flush() { if (std::fabs(z1) < 1e-12f) z1 = 0; if (std::fabs(z2) < 1e-12f) z2 = 0; }
};

struct String
{
    float z = 0, hx = 0, hy = 0, ax = 0, ay = 0;        // damping filter, DC blocker, all-pass
    int   n = 160, nOld = 160;
    float eta = 0, a = 0, r = .999f, g = .9f, gT = .9f, ig = .3f;
    float xf = 1;               // 1 = settled on n
    float period = 160;         // wanted period in string-clock samples
    float pNow = 0;             // the period the coefficients were made for
    float amp = 0, ampT = 0;    // 0 = this string is not there
    float panL = 1, panR = 1;
    int   w = 0;
    float off = 0, offT = 0;    // bent: samples of extra length
    int   burst = 0, burstLen = 1, burstWait = 0;
    float burstLp = 0, burstAmp = 0;
};

class Engine
{
public:
    void prepare(float sampleRate)
    {
        sr = sampleRate;
        lines.assign(size_t(kStrings) * kLen, 0.f);
        table.assign(size_t(kZ) * kOs + 2, 0.f);
        for (int i = 0; i <= kZ * kOs; i++)
        {
            const float u = float(i) / kOs, x = kPi * u;
            const float win = .42f + .5f * std::cos(x / kZ) + .08f * std::cos(2 * x / kZ);
            table[size_t(i)] = (i == 0 ? 1.f : std::sin(x) / x) * win;
        }
        reset();
    }

    void reset()
    {
        std::fill(lines.begin(), lines.end(), 0.f);
        for (auto& s : str) s = String();
        std::memset(in, 0, sizeof in);
        std::memset(outL, 0, sizeof outL);
        std::memset(outR, 0, sizeof outR);
        nIn = 0; count = 0; acc = 0;
        for (Biquad* b : {&pre, &postL, &postR, &cutL, &cutR, &bodyL[0], &bodyL[1], &bodyL[2], &bodyR[0], &bodyR[1], &bodyR[2], &fbLo}) b->clear();
        fbDc = fbX = fb = 0; chromaL = chromaR = shL = shR = 0;
        envIn = envWet = 0; gov = 1; kIn = kWl = kWr = pIn = pWet = heard = fIn = fWet = top = spike = steady = 0; hold = 0; cap = 1;
        lfo = 0; rndA = 0; rndB = .7f; seed = 0x5a17c3d1u;
        ctl = 0; first = true; fade = 1; flushing = false; stuckSeeded = false;
        pegClock = hammerClock = 0; starveJit = 0;
    }

    // A preset was picked: fade the wet away, empty the strings, fade back in. No stale tail, no click.
    void flush() { flushing = true; }

    // A strum the clock makes by itself keeps to the size of what has been played lately.
    float gridStrumLevel() const { return heard > 1e-3f ? .17f * std::min(1.f, heard * 1.6f + .02f) : .17f; }

    // Aux in Strum mode, or the Strum key: a soft pick across the strings, spread over `seconds`.
    void strum(float seconds, float level = .24f)
    {
        const float rate = clockNow > 0 ? clockNow : 20000.f;
        int live = 0;
        for (auto& s : str) live += s.ampT > 0;
        int k = 0;
        for (auto& s : str)
        {
            if (s.ampT <= 0) continue;
            s.burstWait = 1 + int(seconds * rate * float(k) / float(std::max(1, live - 1)));
            s.burstLen = std::max(16, int(s.period));
            s.burst = s.burstLen;
            s.burstAmp = level;
            k++;
        }
    }

    int   strings() const { int n = 0; for (auto& s : str) n += s.ampT > 0; return n; }
    float periodOf(int i) const { return str[i].period; }
    bool  live(int i) const { return str[i].ampT > 0; }
    float clockRate() const { return clockNow; }

    // Offsets in semitones of the strings of a mode / tuning. Returns how many strings there are.
    static int tuningOf(int mode, int tuning, float* semis)
    {
        const int n = mode == Chroma ? 12 : 5;
        if (tuning == Own)
        {
            for (int i = 0; i < n; i++)
                semis[i] = mode == Single ? 12.f * std::log2(float(i + 1)) : mode == Thirds ? 3.5f * i : mode == Fifths ? 7.01955f * i : float(i);
            return n;
        }
        static const float sets[5][6] = {{0, 4, 7, 12, 16, 19}, {0, 3, 7, 12, 15, 19}, {0, 5, 7, 12, 17, 19}, {0, 12, 19, 24, 31, 36}, {0, 3, 7, 10, 12, 15}};
        static const float chord[5][4] = {{0, 4, 7, 12}, {0, 3, 7, 12}, {0, 5, 7, 12}, {0, 12, 12, 24}, {0, 3, 7, 10}};
        const float* s = sets[tuning - 1];
        for (int i = 0; i < n; i++)
        {
            if (mode != Chroma) { semis[i] = s[i]; continue; }
            // twelve strings: the chord over three octaves, each copy a few cents apart so they shimmer
            const int per = tuning == Minor7 ? 4 : 3, oct = i / per;
            semis[i] = chord[tuning - 1][i % per] + 12.f * float(oct % 3) + (oct >= 3 ? .07f : oct == 0 ? 0.f : -.04f);
        }
        return n;
    }

    void process(const Settings& s, const float* inL, const float* inR, float* dstL, float* dstR, int frames)
    {
        for (int k = 0; k < frames; k++)
        {
            if (ctl <= 0) { control(s); ctl = 32; }
            ctl--;

            const float xl = inL[k], xr = inR[k];
            float mono = .5f * (xl + xr);
            if (!(std::fabs(mono) < 16.f)) mono = 0;      // NaN or absurd input never enters the strings

            // ---- the preamp: louder into a soft knee; its overtones are what the low string clock folds back
            smDrive += .002f * (driveNow - smDrive);
            const float dg = 1 + 23 * smDrive * smDrive, v = dg * mono;
            float d = v / std::sqrt(1 + v * v * 1.3f);
            d *= 1.f / (1 + 2.6f * smDrive);
            const bool feed = s.engage;
            smFeed += .004f * ((feed ? 1.f : 0.f) - smFeed);
            in[nIn & kInMask] = pre.run(d * smFeed);

            // ---- the string clock
            smRoot += .0015f * (rootLog - smRoot);
            const float l = lfoStep(s);
            const float depth = s.amount * s.amount * 2.f;                   // octaves, +-2 at full
            float clock = pow2(smRoot + l * depth * s.modTune) * float(kRootLen);
            if (s.starve > 0) clock *= 1 - s.starve * std::min(.6f, envIn * 2.2f + starveJit);
            clock = std::max(kMinRate, std::min(kMaxRate, clock));
            clockNow = clock;
            const float ratio = clock / sr;
            const float cIn = std::min(1.f, ratio * (1 + .35f * smDrive));
            acc += ratio;
            while (acc >= 1.f)
            {
                acc -= 1.f;
                const float t = float(-kInDelay) - acc / ratio;               // relative to the newest input sample
                tick(s, resampleIn(t, cIn));
            }

            // ---- back to the host rate
            const float cOut = std::min(1.f, .92f / ratio);
            const float half = kZ / cOut, p = acc - (half + 1.f);             // relative to the newest string sample
            float wl = 0, wr = 0, norm = 0;
            const int m0 = int(std::floor(p - half)) + 1, m1 = int(std::floor(p + half));
            for (int m = m0; m <= m1; m++)
            {
                const float h = kernel((p - float(m)) * cOut);
                const uint32_t at = (count - 1u + uint32_t(m)) & uint32_t(kOutMask);
                wl += h * outL[at]; wr += h * outR[at]; norm += h;
            }
            const float inv = norm > .001f ? 1.f / norm : 0.f;
            wl *= inv; wr *= inv;

            wl = postL.run(wl); wr = postR.run(wr);
            shL += .2f * (wl - shL); shR += .2f * (wr - shR);                  // a little air on the strings, above 1.5 kHz
            wl += .7f * (wl - shL); wr += .7f * (wr - shR);
            if (s.lowcut > 0) { wl = cutL.run(wl); wr = cutR.run(wr); }
            if (s.body > 0)
            {
                float bl = 0, br = 0;
                for (int i = 0; i < 3; i++) { bl += bodyL[i].run(wl); br += bodyR[i].run(wr); }
                const float b = s.body * 1.5f;
                wl = wl * (1 - .25f * s.body) + b * bl; wr = wr * (1 - .25f * s.body) + b * br;
            }

            // ---- level: a slow governor keeps the strings no louder than what plays them
            envIn  += .00035f * (mono * mono - envIn);
            envWet += .00035f * (.5f * (wl * wl + wr * wr) - envWet);
            // the two loudnesses as an ear weighs them (highs count more), averaged over half a second of playing
            kIn += .2f * (mono - kIn); kWl += .2f * (wl - kWl); kWr += .2f * (wr - kWr);
            heard = std::max(std::fabs(mono), heard * .99998f);                // falls by half in under a second
            if (std::fabs(mono) > 2e-4f) hold = int(.15f * sr);
            if (hold > 0)
            {
                hold--;
                const float yi = mono + .6f * (mono - kIn), yl = wl + .6f * (wl - kWl), yr = wr + .6f * (wr - kWr);
                const float a = 1.f / sr, qi = 2.5f / sr, qw = 5.f / sr, yy = .5f * (yl * yl + yr * yr);
                pIn += a * (yi * yi - pIn); pWet += a * (yy - pWet);                  // the long view: a second or so
                fIn += qi * (yi * yi - fIn); fWet += qw * (yy - fWet);                // the last moments
                top = std::max(fIn, top * (1.f - .35f / sr));                         // the loudest the input has been lately
                const float now = yi * yi;                                             // and how spiky it is: held or struck
                spike += (now > spike ? 40.f : 4.f) / sr * (now - spike);
            }
            const float g = s.nogov ? 1.f : gov * cap;
            wl *= g * s.level; wr *= g * s.level;

            // ---- preset pick: down, empty, up
            if (flushing) { fade -= 1.f / (.006f * sr); if (fade <= 0) { fade = 0; empty(); flushing = false; } }
            else if (fade < 1) fade = std::min(1.f, fade + 1.f / (.012f * sr));
            wl = softLim(wl * fade, .5f) * .84f; wr = softLim(wr * fade, .5f) * .84f;

            // ---- mix. Off: the input bit for bit once the cross-fade is over (or dry plus the ringing tail)
            smOn += (1.f / (.01f * sr)) * ((s.engage ? 1.f : 0.f) > smOn ? 1.f : (s.engage ? 1.f : 0.f) < smOn ? -1.f : 0.f);
            smOn = std::max(0.f, std::min(1.f, smOn));
            dry += .003f * (dryNow - dry); wet += .003f * (wetNow - wet);
            const float wetOn = s.trails ? 1.f : smOn;
            if (smOn <= 0 && !s.trails) { dstL[k] = xl; dstR[k] = xr; }
            else if (smOn <= 0)         { dstL[k] = xl + wl * wet; dstR[k] = xr + wr * wet; }
            else
            {
                const float dg2 = 1 + (dry - 1) * smOn;
                dstL[k] = xl * dg2 + wl * wet * wetOn;
                dstR[k] = xr * dg2 + wr * wet * wetOn;
            }
            dstL[k] = ceiling(dstL[k], smOn); dstR[k] = ceiling(dstR[k], smOn);
            nIn++;
        }
    }

private:
    // only when the sum of dry and strings runs hot; a bypassed pedal is left alone
    static float ceiling(float y, float on)
    {
        const float a = std::fabs(y);
        if (a <= .7f || on <= 0) return y;
        const float e = (a - .7f) / .19f, c = .7f + .19f * e / (1 + e);
        return (y < 0 ? -c : c) * on + y * (1 - on);
    }

    float sr = 44100;
    std::vector<float> lines, table;
    String str[kStrings];
    float in[kIn]{}, outL[kOut]{}, outR[kOut]{};
    uint32_t nIn = 0, count = 0;
    int   ctl = 0;
    float acc = 0, clockNow = 0, smRoot = 7.03f;
    Biquad pre, postL, postR, cutL, cutR, bodyL[3], bodyR[3], fbLo;
    float shL = 0, shR = 0, fbDc = 0, fbX = 0, fb = 0, fbAmt = 0, chromaA = 0, chromaL = 0, chromaR = 0;
    float envIn = 0, envWet = 0, gov = 1, kIn = 0, kWl = 0, kWr = 0, pIn = 0, pWet = 0, fIn = 0, fWet = 0, top = 0, cap = 1, spike = 0, steady = 0;
    int hold = 0;
    float heard = 0;
    float driveNow = 0, mixNow = .5f, smDrive = 0, rootLog = 7.03f, dryNow = 1, wetNow = 1, dry = 1, wet = 1, smOn = 1, smFeed = 1;
    float lfo = 0, lfoOut = 0, lfoSm = 0, rndA = 0, rndB = .7f, starveJit = 0;
    float fade = 1, pegClock = 0, hammerClock = 0, lastCut = -1, buzzNow = 0, knee = .5f;
    uint32_t seed = 0x5a17c3d1u;
    bool  first = true, flushing = false, stuckSeeded = false;

    float rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return float(seed >> 8) * (1.f / 8388608.f) - 1.f; }

    float kernel(float u) const
    {
        const float a = std::fabs(u) * kOs;
        if (a >= float(kZ * kOs)) return 0;
        const int i = int(a);
        const float f = a - float(i);
        return table[size_t(i)] + f * (table[size_t(i) + 1] - table[size_t(i)]);
    }

    float resampleIn(float t, float c) const                          // t <= -kInDelay: host samples before the newest
    {
        const float half = kZ / c;
        const int k0 = int(std::floor(t - half)) + 1, k1 = std::min(0, int(std::floor(t + half)));
        float y = 0, norm = 0;
        for (int i = k0; i <= k1; i++)
        {
            const float h = kernel((t - float(i)) * c);
            y += h * in[(nIn + uint32_t(i)) & uint32_t(kInMask)];
            norm += h;
        }
        return norm > .001f ? y / norm : 0.f;
    }

    float lfoStep(const Settings& s)
    {
        const float inc = s.rate / sr;
        float p0 = lfo;
        if (s.lfoPhase >= 0) lfo = float(s.lfoPhase - std::floor(s.lfoPhase)); else lfo += inc;
        bool wrapped = false;
        if (lfo >= 1) { lfo -= std::floor(lfo); wrapped = true; }
        if (s.lfoPhase >= 0 && lfo < p0 - .5f) wrapped = true;
        if (wrapped) { rndA = rndB; rndB = rnd(); }
        const float k = .5f + .48f * s.skew;                           // skew -1 .. 1 : bends the cycle into a ramp
        float y;
        if (s.wave == 0)
        {
            const float p = lfo < k ? .5f * lfo / k : .5f + .5f * (lfo - k) / (1 - k);
            const float tri = p < .25f ? 4 * p : p < .75f ? 2 - 4 * p : 4 * p - 4;
            if (s.shape <= .5f)
            {
                const float u = std::fabs(tri), sine = (tri < 0 ? -1.f : 1.f) * u * (1.5708f - u * u * (.6459f - .0752f * u * u));
                y = sine + (tri - sine) * s.shape * 2;
            }
            else
            {
                const float sq = tri >= 0 ? 1.f : -1.f, m = (s.shape - .5f) * 2;
                y = std::max(-1.f, std::min(1.f, tri * (1 + 15 * m * m))) * m + tri * (1 - m);
                if (m >= 1) y = sq;
            }
        }
        else
        {
            const float steps = s.shape > .75f ? float(2 + int((s.shape - .75f) * 24)) : 1.f;
            float p = lfo;
            if (steps > 1) p = std::floor(p * steps) / steps;
            const float span = std::max(.02f, 1 - s.shape / .75f);
            float t = std::min(1.f, p / span);
            if (s.skew > .02f || s.skew < -.02f) t = t + (lfo - t) * std::min(1.f, std::fabs(s.skew));
            const float e = t * t * (3 - 2 * t);
            y = s.skew < 0 ? rndB + (rndA - rndB) * e : rndA + (rndB - rndA) * e;
        }
        // a couple of milliseconds of glide: square and stepped waves jump without clicking
        lfoSm += .012f * (y - lfoSm);
        lfoOut = s.rate > 25 ? y : lfoSm;
        return lfoOut;
    }

    void empty()
    {
        std::fill(lines.begin(), lines.end(), 0.f);
        for (auto& q : str) { q.z = q.hx = q.hy = q.ax = q.ay = 0; q.burst = 0; q.xf = 1; q.nOld = q.n; q.off = q.offT = 0; q.pNow = 0; }
        std::memset(outL, 0, sizeof outL); std::memset(outR, 0, sizeof outR);
        for (Biquad* b : {&postL, &postR, &cutL, &cutR, &bodyL[0], &bodyL[1], &bodyL[2], &bodyR[0], &bodyR[1], &bodyR[2], &fbLo}) b->clear();
        fb = fbDc = fbX = 0; chromaL = chromaR = shL = shR = 0; gov = 1; envWet = 0; kWl = kWr = pIn = pWet = fIn = fWet = top = spike = steady = 0; cap = 1; stuckSeeded = false; first = true;
    }

    // Every 32 host samples: what the knobs mean for the strings.
    void control(const Settings& s)
    {
        const float l = lfoOut * s.amount;
        const float damping = std::max(0.f, std::min(1.f, s.damping + l * s.modDamp));
        const float decay = std::max(0.f, std::min(1.f, s.decay + l * s.modDecay));
        driveNow = std::max(0.f, std::min(1.f, s.drive + l * s.modDrive));
        mixNow = std::max(0.f, std::min(1.f, s.mix + l * s.modMix));
        buzzNow = std::min(1.f, s.buzz + s.crack);
        rootLog = std::log2(s.root);
        dryNow = std::cos(mixNow * .5f * kPi);                              // equal power: never louder at noon
        wetNow = std::sin(mixNow * .5f * kPi);

        if (first)
        {
            smRoot = rootLog; smDrive = driveNow; dry = dryNow; wet = wetNow; smOn = s.engage ? 1.f : 0.f; smFeed = smOn;
            pre.set(0, 9000, .7f, sr); postL.set(0, 11000, .6f, sr); postR = postL;
            const float f[3] = {108, 232, 455}, q[3] = {7, 6, 5};
            for (int i = 0; i < 3; i++) { bodyL[i].set(2, f[i], q[i], sr); bodyR[i].set(2, f[i] * 1.03f, q[i], sr); }
            lastCut = -1;
        }
        if (s.lowcut != lastCut) { lastCut = s.lowcut; const float z1 = cutL.z1, z2 = cutL.z2, y1 = cutR.z1, y2 = cutR.z2; cutL.set(1, 30 * pow2(s.lowcut * 5), .7f, sr); cutR = cutL; cutL.z1 = z1; cutL.z2 = z2; cutR.z1 = y1; cutR.z2 = y2; }

        float semis[kStrings];
        const int n = tuningOf(s.mode, s.tuning, semis);
        const float octave = pow2(float(-s.octave));
        const float fRoot = std::max(16.f, pow2(smRoot));
        // Decay: seconds to fall 60 dB at the root. Longer for low tunings, as on a real clocked bank.
        float t60 = .12f * std::pow(220.f, std::min(decay, .88f));
        t60 *= std::pow(130.8f / fRoot, .35f) * (s.mode == Fifths ? 1.35f : s.mode == Chroma ? .9f : 1.f) * (.45f + .55f * damping);
        const float drone = std::max(0.f, (decay - .84f) / .16f);        // the top of the knob: endless
        const float aLp = s.mode == Chroma ? 0.f : .02f + .88f * (1 - damping) * (1 - damping);
        fbAmt = drone * drone * .012f;
        {
            const float ch = 800.f * pow2(damping * 4.2f);              // chromatic: the damping filter stands behind the strings
            chromaA = s.mode == Chroma ? std::exp(-2 * kPi * std::min(ch, clockNow > 0 ? clockNow * .45f : ch) / (clockNow > 0 ? clockNow : 20000.f)) : 0.f;
        }
        fbLo.set(0, std::min(3500.f, (clockNow > 0 ? clockNow : 20000.f) * .3f), .6f, clockNow > 0 ? clockNow : 20000.f);
        knee = s.mode == Chroma ? .72f : .45f;

        for (int i = 0; i < kStrings; i++)
        {
            String& q = str[i];
            const bool there = i < n;
            q.ampT = there ? 1.f : 0.f;
            if (first) q.amp = q.ampT;
            if (!there)
            {
                q.amp = std::max(0.f, q.amp - .04f);
                continue;
            }
            if (q.amp == 0 && !first)                                   // a string that was not there: clean it first
            {
                std::memset(&lines[size_t(i) * kLen], 0, kLen * sizeof(float));
                q.z = q.hx = q.hy = q.ax = q.ay = 0;
            }
            q.amp = std::min(1.f, q.amp + .04f);
            const float p = std::max(3.f, std::min(float(kLen - 40), float(kRootLen) * octave * pow2(-semis[i] / 12.f)));
            q.period = p;
            const float w = 2 * kPi / p;
            // spread: lower string in the middle, the others fan out to both sides; left + right stays the same
            const float pan = s.spread * (i == 0 ? 0.f : (i & 1 ? .45f : -.45f) + (i & 1 ? .4f : -.4f) * float(i) / float(n - 1));
            q.panL = 1 - pan; q.panR = 1 + pan;
            const float tSec = p / (fRoot * kRootLen);
            float gT = std::pow(10.f, -3.f * tSec / t60);
            gT += (1.002f - gT) * drone * drone;
            const bool isStuck = s.stuck > 0 && i == n / 2;
            if (isStuck) gT += (1.002f - gT) * std::min(1.f, s.stuck * 2);
            const float a = std::min(.9f, aLp + s.rust * .45f * float((i * 5) % 7) / 7.f);
            const float r = 1 - w / 64.f;
            // gain and phase delay of the filters at the string's own pitch, so that it is in tune and Decay means Decay
            const float cw = std::cos(w), sw = std::sin(w);
            const float lpMag = (1 - a) / std::sqrt(1 - 2 * a * cw + a * a);
            const float lpDelay = std::atan2(a * sw, 1 - a * cw) / w;
            const float dcMag = .5f * (1 + r) * std::sqrt((2 - 2 * cw) / (1 - 2 * r * cw + r * r));
            const float dcDelay = -(std::atan2(sw, 1 - cw) - std::atan2(r * sw, 1 - r * cw)) / w;
            const float g = std::min(drone > 0 || isStuck ? 1.0025f : .9996f, gT / std::max(.2f, lpMag * dcMag));
            const float rest = p - lpDelay - dcDelay;
            const int ni = std::max(2, int(std::floor(rest - .3f)));
            const float fr = std::max(.1f, rest - float(ni));
            const float eta = std::sin((1 - fr) * w / 2) / std::sin((1 + fr) * w / 2);
            if (ni != q.n)
            {
                if (first) { q.n = q.nOld = ni; q.xf = 1; }
                else if (q.xf >= 1 && std::abs(ni - q.n) > 1) { q.nOld = q.n; q.n = ni; q.xf = 0; }
                else if (q.xf >= 1) q.n = ni;
            }
            if (ni == q.n) { q.eta = eta; q.pNow = p; }
            q.a = a; q.r = r;
            q.g = first ? g : q.g + .25f * (g - q.g);
            q.gT = gT;
            q.ig = .32f * std::sqrt(std::max(.004f, 1 - std::min(.996f, gT) * std::min(.996f, gT)));
        }

        // ---- the governor moves only while something is playing: tails and drones keep the gain they had
        // Two parts, both only ever cutting. Over a second or so the strings are held to the input's loudness; a note
        // that matches may still swell over that, up to a ceiling a little above the loudest the input has been.
        if (hold > 0 && pIn > 1e-10f && pWet > 1e-10f)
        {
                        // held playing (pads, long notes) has its peaks closer to its average than struck playing: it may bloom more
            steady = fIn > 1e-10f ? std::max(0.f, std::min(1.f, (4.f - spike / fIn) * .7f)) : 0.f;
            const float want = std::min(1.f, (kHold + (kHoldSteady - kHold) * steady) * std::sqrt(pIn / pWet));
            gov += .0009f * (want - gov);
        }
        if (hold > 0 && top > 1e-10f)
        {
            const float room = fWet * gov * gov, lid = (kLid + (kLidSteady - kLid) * steady) * top;
            const float want = room > lid ? std::sqrt(lid / room) : 1.f;
            cap += (want < cap ? .03f : .002f) * (want - cap);
        }
        // and never lets a drone or a strum run hot
        if (envWet * gov * gov > .1f) gov = std::max(.08f, gov * .995f);

        // ---- bends
        if (s.peg > 0 || s.rust > 0)
        {
            pegClock += 32.f / sr;
            if (pegClock > .5f - .4f * s.peg)
            {
                pegClock = 0;
                if (s.peg > 0) { String& q = str[int((rnd() * .5f + .5f) * float(n - 1) + .5f)]; q.offT = q.period * .06f * s.peg * (rnd() * .5f + .5f); }
            }
            for (int i = 0; i < n; i++)
            {
                String& q = str[i];
                const float rust = q.period * .022f * s.rust * float((i * 7) % 5 - 2) / 2.f;
                q.off += .03f * (q.offT + rust - q.off);
                q.offT *= .992f;
            }
        }
        else for (auto& q : str) { q.off = 0; q.offT = 0; }
        if (s.hammer > 0)
        {
            hammerClock += 32.f / sr;
            if (hammerClock > 1.f / (2.f + 12.f * s.hammer))
            {
                hammerClock = 0;
                String& q = str[int((rnd() * .5f + .5f) * float(n - 1) + .5f)];
                q.burstLen = q.burst = std::max(16, int(q.period * .6f)); q.burstWait = 1; q.burstAmp = .25f + .35f * s.hammer;
            }
        }
        if (s.stuck > 0 && !stuckSeeded) { String& q = str[n / 2]; q.burstLen = q.burst = std::max(16, int(q.period)); q.burstWait = 1; q.burstAmp = .5f * s.stuck; stuckSeeded = true; }
        if (s.stuck <= 0) stuckSeeded = false;
        starveJit = s.starve > 0 ? starveJit * .9f + (rnd() > .985f ? .35f : 0.f) : 0.f;

        for (Biquad* b : {&pre, &postL, &postR, &cutL, &cutR, &bodyL[0], &bodyL[1], &bodyL[2], &bodyR[0], &bodyR[1], &bodyR[2], &fbLo}) b->flush();
        if (std::fabs(shL) < 1e-12f) shL = 0;
        if (std::fabs(shR) < 1e-12f) shR = 0;
        if (envIn < 1e-12f) envIn = 0;
        if (std::fabs(kIn) < 1e-12f) kIn = 0;
        if (std::fabs(kWl) < 1e-12f) kWl = 0;
        if (std::fabs(kWr) < 1e-12f) kWr = 0;
        if (pIn < 1e-12f) pIn = 0;
        if (heard < 1e-12f) heard = 0;
        if (pWet < 1e-12f) pWet = 0;
        if (fIn < 1e-12f) fIn = 0;
        if (fWet < 1e-12f) fWet = 0;
        if (top < 1e-12f) top = 0;
        if (spike < 1e-12f) spike = 0;
        if (envWet < 1e-12f) envWet = 0;
        first = false;
    }

    // One sample of the string clock.
    void tick(const Settings& s, float x)
    {
        float l = 0, r = 0, sum = 0, prev = 0;
        const float feed = x + fb;
        const bool bent = s.peg > 0 || s.rust > 0;
        const float cross = s.cross * .06f;
        for (int i = 0; i < kStrings; i++)
        {
            String& q = str[i];
            if (q.amp <= 0) continue;
            float* d = &lines[size_t(i) * kLen];
            const int w = q.w;
            float y;
            if (bent || buzzNow > 0)
            {
                float len = float(q.n) + (bent ? q.off : 0.f);
                if (buzzNow > 0)                                        // the string rolls onto a wide bridge as it swings
                {
                    const float swing = std::max(0.f, q.ay);
                    len -= buzzNow * std::min(1.f, swing * 3.5f) * std::min(5.f, q.period * .035f);
                }
                len = std::max(1.f, std::min(float(kLen - 4), len));
                const int ni = int(len);
                const float f = len - float(ni);
                y = d[(w - ni) & kMask] * (1 - f) + d[(w - ni - 1) & kMask] * f;
            }
            else y = d[(w - q.n) & kMask];
            if (q.xf < 1)
            {
                y = d[(w - q.nOld) & kMask] * (1 - q.xf) + y * q.xf;
                q.xf += 1.f / 700.f;
            }
            q.z = (1 - q.a) * y + q.a * q.z;
            const float hp = .5f * (1 + q.r) * (q.z - q.hx) + q.r * q.hy;
            q.hx = q.z; q.hy = hp;
            const float ap = q.eta * (hp - q.ay) + q.ax;
            q.ax = hp; q.ay = ap;

            float e = 0;
            if (q.burst > 0)
            {
                if (q.burstWait > 0) q.burstWait--;
                else
                {
                    const float u = float(q.burst) / float(q.burstLen);
                    q.burstLp += .45f * (rnd() - q.burstLp);
                    e = q.burstLp * q.burstAmp * 4.f * u * (1 - u);
                    q.burst--;
                }
            }
            float v = softLim(feed * q.ig + ap * q.g + e + prev * cross, knee);
            if (std::fabs(v) < 1e-15f) v = 0;
            d[w & kMask] = v;
            q.w = (w + 1) & kMask;
            float o = s.solo < 0 || s.solo == i ? ap * q.amp : 0.f;
            prev = ap;
            if (s.crack > 0)                                            // a cracked bridge buzzes back against the string
            {
                const float th = .02f + .08f * (1 - s.crack);
                if (o > th) o = th - (o - th) * s.crack;
            }
            sum += o;
            l += o * q.panL; r += o * q.panR;
        }
        const int n = s.mode == Chroma ? 12 : 5;
        const float norm = kString * (n == 12 ? .7f : s.mode == Single ? 1.12f : 1.f);
        l *= norm; r *= norm;
        if (chromaA > 0)
        {
            chromaL = l + chromaA * (chromaL - l); chromaR = r + chromaA * (chromaR - r);
            l = chromaL; r = chromaR;
        }
        if (fbAmt > 0)                                                   // analog-style feedback round the whole bank
        {
            const float f = fbLo.run(sum);
            fbDc = f - fbX + .995f * fbDc; fbX = f;
            fb = softLim(fbDc * fbAmt, .2f) * .25f;
        }
        else fb = 0;
        if (std::fabs(chromaL) < 1e-15f) chromaL = 0;
        if (std::fabs(chromaR) < 1e-15f) chromaR = 0;
        outL[count & kOutMask] = l; outR[count & kOutMask] = r;
        count++;
    }
};

} // namespace wz
