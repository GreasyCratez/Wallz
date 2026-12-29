// The sound, measured. Drives the engine itself and the plugin class (for programs, Morph, Strum, bypass).
#include "../src/Wallz.cpp"
#include "sig.h"
#include <chrono>

static int fails = 0;
static void check(bool ok, const char* what) { std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what); if (!ok) ++fails; }

struct Out { Buf l, r; };
static Out run(wz::Engine& e, const wz::Settings& s, const Buf& in, size_t len)
{
    Out o{Buf(len), Buf(len)};
    Buf i(len); for (size_t k = 0; k < std::min(len, in.size()); k++) i[k] = in[k];
    for (size_t at = 0; at < len; at += 64) { const int m = int(std::min<size_t>(64, len - at)); e.process(s, &i[at], &i[at], &o.l[at], &o.r[at], m); }
    return o;
}
static wz::Settings wetOnly()
{
    wz::Settings s; s.mix = 1; s.amount = 0; s.body = 0; s.spread = 0; s.drive = .15f; s.lowcut = 0; return s;
}
static Buf click(float amp = .5f) { Buf b(64); for (int i = 0; i < 48; i++) b[i] = amp * std::sin(3.14159f * i / 48); return b; }
static Buf burst(double f, float sec, float amp = .25f) { Buf b(size_t(sec * SR)); for (size_t i = 0; i < b.size(); i++) b[i] = amp * float(std::sin(6.283185307 * f * i / SR)) * std::min(1.f, std::min(i / 400.f, (b.size() - i) / 400.f)); return b; }

// seconds to fall 60 dB, from the slope between -5 and -30 dB of the energy left (Schroeder)
static double rt60(const Buf& x, size_t from)
{
    std::vector<double> e(x.size() - from + 1, 0.0);
    for (size_t i = x.size(); i-- > from;) e[i - from] = e[i - from + 1] + double(x[i]) * x[i];
    double t5 = -1, t30 = -1;
    for (size_t i = 0; i < e.size() - 1; i++) { const double d = 10 * std::log10(e[i] / e[0] + 1e-20); if (t5 < 0 && d < -5) t5 = i / double(SR); if (d < -30) { t30 = i / double(SR); break; } }
    return t30 < 0 ? -1 : (t30 - t5) * 60 / 25;
}
static Buf band(const Buf& x, float f) { wz::Biquad a, b; a.set(2, f, 1.4f, SR); b.set(2, f, 1.4f, SR); Buf y(x.size()); for (size_t i = 0; i < x.size(); i++) y[i] = b.run(a.run(x[i])); return y; }

int main(int argc, char** argv)
{
    static const char* const modes[] = {"Single", "Thirds", "Fifths", "Chroma"};
    std::printf("tuning (every string, 5 tunes; error in cents)\n");
    {
        double worst = 0, sum = 0; int count = 0;
        for (int mode = 0; mode < 4; mode++)
        {
            double mw = 0;
            for (float note : {24.f, 36.f, 48.f, 60.f, 72.f})
            {
                float semis[12]; const int n = wz::Engine::tuningOf(mode, 0, semis);
                const double root = 440 * std::pow(2., (note - 69) / 12.);
                for (int i = 0; i < n; i++)
                {
                    wz::Engine e; e.prepare(SR);
                    wz::Settings s = wetOnly(); s.root = float(root); s.mode = mode; s.decay = .72f; s.damping = .9f; s.solo = i;
                    const double want = root * std::pow(2., semis[i] / 12.);
                    Buf in = burst(want, .25f);
                    const Out o = run(e, s, in, size_t(2.3f * SR));
                    const double f = peakFreq(o.l, size_t(.4f * SR), size_t(1.8f * SR), want);
                    const double c = 1200 * std::log2(f / want);
                    mw = std::max(mw, std::fabs(c)); sum += std::fabs(c); count++;
                }
            }
            std::printf("  %-7s worst %.2f ct\n", modes[mode], mw);
            worst = std::max(worst, mw);
        }
        std::printf("  %d strings measured: mean %.2f, worst %.2f ct\n", count, sum / count, worst);
        check(worst < 3, "every string within 3 cents");
        for (int oct : {-1, 1})
        {
            wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.mode = wz::Fifths; s.octave = oct; s.decay = .72f; s.damping = .9f; s.solo = 2;
            const double want = 130.813 * std::pow(2., oct + 2 * 7.01955 / 12.);
            const Out o = run(e, s, burst(want, .25f), size_t(2.3f * SR));
            const double c = 1200 * std::log2(peakFreq(o.l, size_t(.4f * SR), size_t(1.8f * SR), want) / want);
            std::printf("  octave %+d: %.2f ct\n", oct, c); check(std::fabs(c) < 3, "octave switch in tune");
        }
    }
    std::printf("RT60 after a click, seconds (all / 200 Hz / 1 kHz / 4 kHz), Fifths at C3\n");
    {
        double byDecay[4], hi[3];
        int k = 0;
        for (float decay : {0.f, .3f, .55f, .8f})
        {
            wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.mode = wz::Fifths; s.decay = decay;
            const Out o = run(e, s, click(), size_t(30 * SR));
            byDecay[k] = rt60(o.l, 100);
            std::printf("  decay %3.0f  damping 70: %6.2f %6.2f %6.2f %6.2f\n", decay * 100, byDecay[k], rt60(band(o.l, 200), 100), rt60(band(o.l, 1000), 100), rt60(band(o.l, 4000), 100));
            k++;
        }
        k = 0;
        for (float damp : {0.f, .5f, 1.f})
        {
            wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.mode = wz::Fifths; s.decay = .65f; s.damping = damp;
            const Out o = run(e, s, click(), size_t(16 * SR));
            hi[k] = rt60(band(o.l, 2000), 100);
            std::printf("  damping %3.0f decay 65: %6.2f %6.2f %6.2f %6.2f\n", damp * 100, rt60(o.l, 100), rt60(band(o.l, 200), 100), hi[k], rt60(band(o.l, 4000), 100));
            k++;
        }
        check(byDecay[0] < byDecay[1] && byDecay[1] < byDecay[2] && byDecay[2] < byDecay[3], "Decay lengthens the ring");
        check(byDecay[0] < .5 && byDecay[3] > 4, "from a thud to many seconds");
        check(hi[0] < hi[1] && hi[1] < hi[2], "Damping: muted to metallic");
    }
    std::printf("sympathy (Single, C3: wet while a note plays, 1 s, and the ring after it)\n");
    for (bool bare : {true, false})
    {
        auto wet = [&](double f, double* after) {
            wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.decay = .6f; s.nogov = bare;
            const Out o = run(e, s, burst(f, 1.f, .1f), size_t(2.5f * SR));
            if (after) *after = rmsOf(o.l, size_t(1.05f * SR), size_t(1.6f * SR));
            return rmsOf(o.l, size_t(.5f * SR), size_t(1.f * SR));
        };
        double am, an; const double m = wet(130.813, &am);
        double worst = 1e9, adj = 1e9;
        std::printf("  %s: matching %.1f dB (input %.1f); other notes", bare ? "the bare bank" : "at the output, after the level governor", dB(m), dB(.1 * .7071));
        for (double semi : {1.0, 3.0, 6.0, 8.0, 10.0})
        {
            const double v = wet(130.813 * std::pow(2., semi / 12), &an), d = std::min(dB(m) - dB(v), dB(am) - dB(an));
            std::printf("  +%.0f st %.1f", semi, dB(v));
            if (semi == 1.0) adj = d; else worst = std::min(worst, d);
        }
        std::printf("\n    matching above a semitone off %.1f dB, above the others %.1f dB\n", adj, worst);
        if (bare) check(std::min(adj, worst) >= 12, "matching notes ring at least 12 dB more");
        else { check(worst >= 12, "and stay 12 dB apart after the governor (3 semitones off or more)"); check(adj >= 7, "7 dB apart a semitone off"); }
    }
    {
        wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); const Out o = run(e, s, click(.8f), size_t(3 * SR));
        std::printf("  a click: wet peak %.1f dBFS, 0.5 s later %.1f dB rms\n", dB(peakOf(o.l)), dB(rmsOf(o.l, size_t(.5f * SR), size_t(.7f * SR))));
        check(peakOf(o.l) > .03, "a click strikes the strings");
    }
    std::printf("bloom, at the output, after the level governor (Single, C3, notes held 1.5 s)\n");
    {
        auto run1 = [&](double f, float mix) {
            wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.decay = .6f; s.mix = mix;
            return run(e, s, burst(f, 1.5f, .1f), size_t(1.5f * SR));
        };
        auto swell = [&](const Out& o) { return dB(rmsOf(o.l, size_t(.9f * SR), size_t(1.4f * SR))) - dB(rmsOf(o.l, 0, size_t(.1f * SR))); };
        const double a = swell(run1(130.813, 1.f)), b = swell(run1(130.813 * std::pow(2., 6. / 12), 1.f));
        // whole output at Mix 50. A pure tone and its own string can add or cancel by phase, so: the mean over several notes
        auto mean = [&](std::initializer_list<double> notes) {
            double sum = 0; int n = 0;
            for (double semi : notes) { const Out o = run1(130.813 * std::pow(2., semi / 12), .5f); const double v = rmsOf(o.l, size_t(.7f * SR), size_t(1.4f * SR)); sum += v * v; n++; }
            return 10 * std::log10(sum / n);
        };
        const double mixed = mean({0, 12, 19, 24}) - mean({3, 6, 15, 21});
        std::printf("  strings, first 0.1 s to 0.9-1.4 s: matching note %+.1f dB, other note %+.1f dB\n", a, b);
        std::printf("  whole output at Mix 50, held: matching notes %+.1f dB above the others (mean of four each)\n", mixed);
        check(a >= 4 && a - b >= 3, "a matching note swells");
        check(mixed >= 1.5, "and is heard to at Mix 50");
    }
    std::printf("endless (Decay 100, 75 s after one chord)\n");
    for (int mode = 0; mode < 4; mode++)
    {
        wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.mode = mode; s.decay = 1; s.damping = .55f;
        Music mu = music(88, 1); Buf in(mu.chord.begin(), mu.chord.begin() + 44100);
        const Out o = run(e, s, in, size_t(75 * SR));
        const double a = rmsOf(o.l, size_t(10 * SR), size_t(20 * SR)), b = rmsOf(o.l, size_t(65 * SR), size_t(75 * SR));
        std::printf("  %-7s 10-20 s %.1f dB, 65-75 s %.1f dB, peak %.2f\n", modes[mode], dB(a), dB(b), peakOf(o.l));
        check(std::fabs(dB(a) - dB(b)) < 3 && dB(b) > -40 && peakOf(o.l) < .9, "holds within 3 dB, bounded");
    }
    std::printf("limiter (matching sine, Single, how much distortion)\n");
    for (float amp : {.03f, .2f, .8f})
    {
        wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.decay = .6f; s.solo = 0;
        const Out o = run(e, s, burst(130.813, 2.f, amp), size_t(2 * SR));
        const size_t a = size_t(1.2f * SR), n = size_t(.7f * SR);
        const double f1 = tone(o.l, a, n, 130.813); double h = 0; for (int k = 2; k < 12; k++) { const double v = tone(o.l, a, n, 130.813 * k); h += v * v; }
        std::printf("  input %4.0f dB: THD %.2f %%, out %.1f dB\n", dB(amp), 100 * std::sqrt(h) / f1, dB(f1));
    }
    std::printf("Tune sweep while ringing (2 s from C2 to C4): largest jump against a still tune\n");
    {
        auto rough = [&](bool sweep) {
            wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.decay = .8f; s.damping = .5f; s.root = 65.4f;
            run(e, s, click(), size_t(.2f * SR));
            double worst = 0; float p1 = 0, p2 = 0, pk = 0; Buf z(64), l(64), r(64);
            for (int b = 0; b < int(2 * SR / 64); b++)
            {
                if (sweep) s.root = float(65.4 * std::pow(4., b / (2 * SR / 64)));
                e.process(s, z.data(), z.data(), l.data(), r.data(), 64);
                for (int i = 0; i < 64; i++) { worst = std::max(worst, std::fabs(double(l[i]) - 2 * p1 + p2)); pk = std::max(pk, std::fabs(l[i])); p2 = p1; p1 = l[i]; }
            }
            return worst / (pk + 1e-9);
        };
        const double a = rough(false), b = rough(true);
        std::printf("  second difference / peak: still %.3f, swept %.3f\n", a, b);
        check(b < 3 * a + .05, "no zipper");
    }
    std::printf("the string clock as a lo-fi edge (noise-free 1 kHz into Chroma: energy not at harmonics of any string is aliasing)\n");
    {
        for (float root : {32.7f, 130.813f, 523.25f})
        {
            wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.root = root; s.drive = .15f; s.decay = .3f;
            const double f = root * 8;                                   // well inside the band at every clock
            const Out o = run(e, s, burst(f, 1.f, .2f), size_t(1 * SR));
            const size_t a = size_t(.4f * SR), n = size_t(.5f * SR);
            const double sig = tone(o.l, a, n, f); double img = 0;
            for (int k = 1; k <= 3; k++) for (double g : {root * 160 * k - f, root * 160 * k + f}) if (g < 20000) img = std::max(img, tone(o.l, a, n, g));
            std::printf("  clock %6.0f Hz: tone %.1f dB, strongest image %.1f dB below\n", root * 160, dB(sig), dB(sig) - dB(img));
        }
    }
    std::printf("switching Mode, Tuning, Octave while ringing\n");
    {
        wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.decay = .75f; s.mode = wz::Fifths;
        Out o = run(e, s, click(), size_t(.5f * SR));
        double steady = 0; for (size_t i = o.l.size() - 8000; i < o.l.size(); i++) steady = std::max(steady, std::fabs(double(o.l[i]) - o.l[i - 1]));
        double worst = 0; float last = o.l.back();
        for (int k = 0; k < 12; k++)
        {
            s.mode = k % 4; s.tuning = k > 5 ? 2 : 0; s.octave = k % 3 - 1;
            const Out q = run(e, s, k == 6 ? click() : Buf(), size_t(.15f * SR));
            for (size_t i = 0; i < q.l.size(); i++) { if (!(k == 6 && i < 2000)) worst = std::max(worst, std::fabs(double(q.l[i]) - last)); last = q.l[i]; }
        }
        std::printf("  largest step: %.4f while still, %.4f across 12 switches\n", steady, worst);
        check(worst < steady * 3 + .02, "no click");
    }
    std::printf("level across modes (Init settings, engine wet only, 8 s)\n");
    {
        const Music mu = music();
        for (const Buf* in : {&mu.drums, &mu.chord})
        {
            double lo = 1e9, hiv = -1e9;
            std::printf("  %-5s", in == &mu.drums ? "drums" : "chord");
            for (int mode = 0; mode < 4; mode++)
            {
                wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.mode = mode; s.decay = .58f; s.damping = .68f; s.drive = .28f; s.body = .22f; s.lowcut = .18f; s.spread = .5f;
                const Out o = run(e, s, *in, in->size());
                const double v = dB(rmsOf(o.l, size_t(2 * SR), o.l.size()));
                lo = std::min(lo, v); hiv = std::max(hiv, v);
                std::printf("  %s %.1f", modes[mode], v);
            }
            std::printf("  (dry %.1f) spread %.1f dB\n", dB(rmsOf(*in, size_t(2 * SR), in->size())), hiv - lo);
            check(hiv - lo <= 3, "modes within 3 dB");
            const double dryDb = dB(rmsOf(*in, size_t(2 * SR), in->size()));
            check(lo >= dryDb - 5 && hiv <= dryDb + 1.5, "strings within 5 dB under and 1.5 dB over the input");
        }
    }
    std::printf("mono sum, silence, safety\n");
    {
        const Music mu = music();
        wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.spread = .8f;
        const Out o = run(e, s, mu.chord, size_t(4 * SR));
        double side = 0, mid = 0, lr = 0, rr = 0; for (size_t i = 0; i < o.l.size(); i++) { const double m = .5 * (o.l[i] + o.r[i]), d = .5 * (o.l[i] - o.r[i]); side += d * d; mid += m * m; lr += double(o.l[i]) * o.l[i]; rr += double(o.r[i]) * o.r[i]; }
        std::printf("  spread 100: side %.1f dB under mid, left/right %.2f dB\n", 10 * std::log10(mid / side), 10 * std::log10(lr / rr));
        check(10 * std::log10(mid / side) > 3 && std::fabs(10 * std::log10(lr / rr)) < 1.5, "wide, centred, mono keeps it");
        const Out q = run(e, s, Buf(), size_t(20 * SR));
        std::printf("  20 s after the input stopped: %.1f dB\n", dB(rmsOf(q.l, q.l.size() - 44100, q.l.size())));
        check(rmsOf(q.l, q.l.size() - 44100, q.l.size()) < 3e-5, "falls silent");
        Buf bad(4096, .5f); bad[10] = NAN; bad[20] = INFINITY; bad[30] = 1e30f;
        s.decay = 1; s.drive = 1; s.buzz = 1; s.peg = s.crack = s.rust = s.starve = s.cross = s.stuck = s.hammer = 1; s.wave = 1; s.amount = 1; s.rate = 200; s.shape = 1; s.body = 1;
        run(e, s, bad, 44100);
        const Out z = run(e, s, mu.drums, mu.drums.size());
        bool finite = true; for (float v : z.l) finite = finite && std::isfinite(v);
        std::printf("  everything at once with NaN fed in: peak %.2f\n", std::max(peakOf(z.l), peakOf(z.r)));
        check(finite && peakOf(z.l) < 2 && peakOf(z.r) < 2, "finite and bounded");
    }
    std::printf("the front panel\n");
    {
        const Music mu = music();
        auto play = [&](Wallz& p, const Buf& in, size_t len, double bpm = 0) {
            Out o{Buf(len), Buf(len)};
            for (size_t at = 0; at < len; at += 128)
            {
                float a[128]{}, b[128]{};
                for (int i = 0; i < 128 && at + i < in.size(); i++) a[i] = b[i] = in[at + i];
                const float* ip[] = {a, b}; float* op[] = {a, b};
                mpc::ProcessContext c; c.inputs = ip; c.outputs = op; c.numInputs = c.numOutputs = 2; c.numFrames = 128; c.sampleRate = SR;
                if (bpm > 0) { c.transport.valid = c.transport.tempoValid = c.transport.playing = c.transport.ppqValid = true; c.transport.bpm = bpm; c.transport.ppqPos = at / double(SR) * bpm / 60; }
                p.process(c);
                for (int i = 0; i < 128 && at + i < len; i++) { o.l[at + i] = a[i]; o.r[at + i] = b[i]; }
            }
            return o;
        };
        {
            Wallz p; p.prepare(SR, 128); p.set(pEngage, 0);
            const Out o = play(p, mu.chord, 88200);
            bool same = true; for (size_t i = 4410; i < 88200; i++) same = same && o.l[i] == mu.chord[i];
            check(same, "Engage off: the input bit for bit");
        }
        {
            Wallz a, b; a.prepare(SR, 128); b.prepare(SR, 128);
            for (int i = bPeg; i <= bHammer; i++) b.set(i, 100);
            const Out x = play(a, mu.drums, 88200), y = play(b, mu.drums, 88200);
            check(x.l == y.l && x.r == y.r, "Bend off: bit identical whatever the bend knobs say");
        }
        {
            Wallz p; p.prepare(SR, 128);
            const Out quiet = play(p, Buf(), 44100); check(peakOf(quiet.l) == 0, "silence in, silence out");
            p.set(pStrum, 1); const Out s = play(p, Buf(), 88200); p.set(pStrum, 0);
            std::printf("  strum: peak %.1f dBFS\n", dB(peakOf(s.l))); check(peakOf(s.l) > .08 && peakOf(s.l) < .9, "Strum rings the bank by itself");
            play(p, Buf(), 6 * 44100); p.set(pAux, 1); const Out t = play(p, Buf(), 44100);
            check(peakOf(t.l) > .08, "Aux in Strum mode strums too");
            play(p, Buf(), 6 * 44100); p.set(pGrid, EveryBeat); const Out g = play(p, Buf(), 4 * 44100, 120);
            check(rmsOf(g.l, 3 * 44100, 4 * 44100) > .005, "Each Beat keeps strumming on the clock");
        }
        {
            Wallz p; p.prepare(SR, 128); p.set(pAuxMode, Morph); p.set(pTune, .5f); p.set(pTuneB, .75f); p.set(pRise, 40); p.set(pAmount, 0);
            play(p, Buf(), 4410); p.set(pAux, 1); play(p, Buf(), 3 * 44100);
            p.set(pStrum, 1); const Out o = play(p, Buf(), 88200);
            const double f = peakFreq(o.l, 8000, 60000, 261.63);
            std::printf("  Morph to C4: strongest near %.2f Hz\n", f); check(tone(o.l, 8000, 60000, 261.63) > 4 * tone(o.l, 8000, 60000, 130.81 * 1.03), "Morph moves to the second set");
        }
        {
            Wallz p; p.prepare(SR, 128); std::string s;
            p.formatValue(pTune, .5f, s); check(s == "C3", "Tune shows the note");
            p.set(pKey, 10); p.formatValue(pTune, .5f, s); std::printf("  key A at noon: %s\n", s.c_str()); check(s[0] == 'A', "Key holds the root to its note");
        }
        std::printf("programs (drums + chord, 8 s): peak, rms against the input, after 2 s of silence following a pick\n");
        {
            Buf in(mu.chord.size()); for (size_t i = 0; i < in.size(); i++) in[i] = mu.chord[i] + mu.drums[i];
            const double ref = rmsOf(in, 0, in.size());
            static Wallz p; p.prepare(SR, 128);
            double worstPick = 0, lo = 1e9, hi = -1e9, top = 0;
            for (int i = 0; i < p.numPrograms(); i++)
            {
                p.setProgram(i);
                const Out o = play(p, in, in.size(), 88);
                const double v = dB(rmsOf(o.l, 0, o.l.size())) - dB(ref), pk = std::max(peakOf(o.l), peakOf(o.r));
                lo = std::min(lo, v); hi = std::max(hi, v); top = std::max(top, pk);
                std::printf("  %-24s %.2f %+5.1f dB\n", p.programName(i), pk, v);
                p.setProgram(0);
                const Out z = play(p, Buf(), 8192);
                if (i) worstPick = std::max(worstPick, peakOf(z.l, 512, 8192));
                p.setProgram(i); play(p, Buf(), 4096);
            }
            std::printf("  %d programs: %+.1f .. %+.1f dB, highest peak %.2f, loudest tail left after a preset pick %.5f\n", p.numPrograms(), lo, hi, top, worstPick);
            check(p.numPrograms() >= 28, "28 programs or more");
            check(hi - lo < 7 && top < .9, "levels even, no clipping");
        }
    }
    std::printf("CPU (PC, one core; Chroma with every effect, highest string clock)\n");
    {
        const Music mu = music();
        for (float root : {130.813f, 523.25f})
        {
            wz::Engine e; e.prepare(SR); wz::Settings s = wetOnly(); s.mode = wz::Chroma; s.root = root; s.body = 1; s.lowcut = .5f; s.buzz = .5f; s.amount = .1f; s.decay = .95f;
            run(e, s, mu.drums, 44100);
            const auto t0 = std::chrono::steady_clock::now();
            for (int k = 0; k < 4; k++) run(e, s, mu.drums, mu.drums.size());
            const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const double pct = 100 * sec / (4 * mu.drums.size() / double(SR));
            std::printf("  clock %.0f Hz: %.2f %%\n", e.clockRate(), pct);
            check(pct < 4, "under 4 %");
        }
    }
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
