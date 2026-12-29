// Renders listening demos (drum loop, 808, chords, bass of our own) through programs: build/demos/*.wav
#include "../src/Wallz.cpp"
#include "sig.h"
int main(int, char** a)
{
    const Music m = music(88, 4);
    const size_t N = m.drums.size() + 4 * 44100;
    static Wallz p;
    struct D { const char* prog; const Buf* src; const char* name; };
    const D demos[] = {{"Init", &m.drums, "init-drums"}, {"Init", &m.chord, "init-chord"}, {"Init", &m.bass, "init-bass"}, {"Init", &m.b808, "init-808"},
                       {"Cinder Block Piano", &m.drums, "piano-drums"}, {"Cathedral of Fifths", &m.chord, "cathedral-chord"}, {"Kick Drum Cello", &m.b808, "cello-808"},
                       {"Flange Trousers", &m.chord, "flange-chord"}, {"Tanpura Bed", &m.drums, "tanpura-drums"}, {"Endless Drone", &m.chord, "drone-chord"}, {"Bent: Cracked Bridge", &m.drums, "crack-drums"}};
    for (const D& d : demos)
    {
        int at_ = -1; for (int i = 0; i < p.numPrograms(); i++) if (std::string(p.programName(i)) == d.prog) at_ = i;
        if (at_ < 0) continue;
        p.prepare(SR, 128); p.reset(); p.setProgram(at_);
        Buf l(N), r(N);
        for (size_t at = 0; at + 128 <= N; at += 128)
        {
            float x[128]{}, y[128]{};
            for (int i = 0; i < 128 && at + i < d.src->size(); i++) x[i] = y[i] = (*d.src)[at + i];
            const float* ip[] = {x, y}; float* op[] = {x, y};
            mpc::ProcessContext c; c.inputs = ip; c.outputs = op; c.numInputs = c.numOutputs = 2; c.numFrames = 128; c.sampleRate = SR;
            c.transport.valid = c.transport.tempoValid = c.transport.playing = c.transport.ppqValid = true; c.transport.bpm = 88; c.transport.ppqPos = at / double(SR) * 88 / 60;
            p.process(c);
            std::copy(x, x + 128, &l[at]); std::copy(y, y + 128, &r[at]);
        }
        wav(std::string(a[1]) + "/" + d.name + ".wav", l, r);
        std::printf("%-22s %-20s peak %.2f rms %.1f dB\n", d.name, d.prog, std::max(peakOf(l), peakOf(r)), dB(rmsOf(l, 0, m.drums.size())));
    }
}
