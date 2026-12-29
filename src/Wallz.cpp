// Wallz - a sympathetic string resonator: five or twelve tuned strings ring because you played near them.
// The sound is made in wz_engine.h; this file is the front panel: parameters, programs, note names, Morph, Strum, the clock.
//
// input -> preamp (Drive) -> string clock (Tune, LFO) -> strings (Mode, Damping, Decay) -> governor -> Mix with the dry signal
//
// MIT, (c) 2026 GreasyCratez.
#include "mpc_plugin.h"
#include "gc_preset_report.h"
#include "wz_engine.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <utility>

namespace {
// Order and ids are permanent once released.
enum P { pLevel, pTune, pMix, pDrive, pDamping, pDecay, pRate, pAmount, pMode, pWave, pAuxMode, pOctave, pAux, pEngage,
         pBuzz, pSpread, pStrum, pKey, pQuant, pFine, pTuning, pStrumTime, pGrid, pBody, pLowCut, pShape, pSkew, pSync,
         pModTune, pModMix, pModDrive, pModDamp, pModDecay, pRise, pFall, pTuneB, pMixB, pDriveB, pDampB, pDecayB, pTrails,
         bPeg, bCrack, bRust, bStarve, bCross, bStuck, bHammer, bBend, kCount };
enum AuxMode { Morph, Strum };
enum Grid { GridOff, Snap8, Snap4, EveryBeat, EveryBar };

const char* const kNotes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
constexpr float kLowNote = 24.f, kSpan = 48.f;              // Tune: MIDI note 24 (C1) to 72 (C5), four octaves
const float kDiv[8] = {16, 8, 4, 2, 1, .5f, .25f, .125f};   // LFO length in quarter notes when synced
const char* const kDivName[8] = {"4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/32"};
int divOf(float norm) { return std::max(0, std::min(7, int(norm * 8))); }
float morphTime(float v) { return .01f * std::pow(2000.f, v * .01f); }      // 10 ms .. 20 s
}

class Wallz : public mpc::Plugin
{
    static mpc::PluginInfo infoForHost()
    {
        mpc::PluginInfo i;
        i.name = "Wallz"; i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('W', 'l', 'z', 'z');
        i.version = 1000; i.isInstrument = false;
        i.numInputs = i.numOutputs = 2; i.tailSamples = 44100 * 8;
        return i;
    }

    wz::Engine engine;
    float sr = 44100;
    float last[kCount]{};
    bool first = true;
    float morph = 0;
    int program = 0;
    bool strumWaiting = false;
    double lastGrid = -1e9, freePpq = 0;
    std::atomic<bool> syncedNow{false};

    // The root note (MIDI, not yet rounded) that a Tune position stands for, with Key, Quantize and Fine applied.
    float noteOf(float tune, int key, bool quant) const
    {
        float note = kLowNote + kSpan * std::max(0.f, std::min(1.f, tune));
        if (key > 0) { const float base = float(24 + key - 1); note = base + 12.f * std::floor((note - base) / 12.f + .5f); }
        else if (quant) note = std::floor(note + .5f);
        return note;
    }

public:
    Wallz() : mpc::Plugin(infoForHost())
    {
        addParam(mpc::floatParam("level", "Level", -24, 12, 0, "", 1));               // the whole pedal; harmless when the host nudges it
        // the face
        addParam(mpc::floatParam("tune", "Tune", 0, 1, .5f, "", 3));                   // the string clock: C1 .. C5
        addParam(mpc::intParam("mix", "Mix", 0, 100, 50, ""));                         // 50 = dry and strings both at full
        addParam(mpc::intParam("drive", "Drive", 0, 100, 28, ""));                     // preamp: sensitivity, then saturation
        addParam(mpc::intParam("damping", "Damping", 0, 100, 68, ""));                 // muted .. metallic
        addParam(mpc::intParam("decay", "Decay", 0, 100, 58, ""));                     // above 84: endless drones
        addParam(mpc::logParam("lfo_rate", "LFO Rate", .03f, 200, .7f, "", 2));
        addParam(mpc::intParam("lfo_amount", "LFO Amount", 0, 100, 9, ""));
        addParam(mpc::choiceParam("mode", "Mode", {"Single", "Thirds", "Fifths", "Chroma"}, wz::Fifths));
        addParam(mpc::choiceParam("wave", "Wave", {"Periodic", "Random"}, 0));
        addParam(mpc::choiceParam("aux_mode", "Aux Mode", {"Morph", "Strum"}, Strum));
        addParam(mpc::choiceParam("octave", "Octave", {"0", "+1", "-1"}, 0));
        addParam(mpc::boolParam("aux", "Aux", false));                                 // the left footswitch
        addParam(mpc::boolParam("engage", "Engage", true));
        // ours
        addParam(mpc::intParam("buzz", "Buzz", 0, 100, 0, ""));                        // a jawari-like bridge
        addParam(mpc::intParam("spread", "Spread", 0, 100, 65, ""));
        addParam(mpc::boolParam("strum", "Strum", false));
        addParam(mpc::choiceParam("key", "Key", {"Free", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 0));
        addParam(mpc::boolParam("quantize", "Quantize", true));
        addParam(mpc::intParam("fine", "Fine", -100, 100, 0, ""));
        addParam(mpc::choiceParam("tuning", "Tuning", {"Own", "Major", "Minor", "Sus", "Octaves", "Minor 7"}, 0));
        addParam(mpc::intParam("strum_time", "Strum Time", 0, 1000, 60, ""));
        addParam(mpc::choiceParam("grid", "Grid", {"Off", "Snap 1/8", "Snap 1/4", "Each Beat", "Each Bar"}, 0));
        addParam(mpc::intParam("body", "Body", 0, 100, 22, ""));
        addParam(mpc::intParam("low_cut", "Low Cut", 0, 100, 18, ""));
        addParam(mpc::intParam("shape", "Shape", 0, 100, 0, ""));                      // periodic: sine > triangle > square; random: smooth > steps
        addParam(mpc::intParam("skew", "Skew", -100, 100, 0, ""));
        addParam(mpc::boolParam("sync", "Sync", false));
        addParam(mpc::intParam("mod_tune", "Tune Mod", -100, 100, 100, ""));
        addParam(mpc::intParam("mod_mix", "Mix Mod", -100, 100, 0, ""));
        addParam(mpc::intParam("mod_drive", "Drive Mod", -100, 100, 0, ""));
        addParam(mpc::intParam("mod_damp", "Damp Mod", -100, 100, 0, ""));
        addParam(mpc::intParam("mod_decay", "Decay Mod", -100, 100, 0, ""));
        addParam(mpc::intParam("rise", "Rise", 0, 100, 55, ""));
        addParam(mpc::intParam("fall", "Fall", 0, 100, 55, ""));
        addParam(mpc::floatParam("morph_tune", "Morph Tune", 0, 1, .75f, "", 3));
        addParam(mpc::intParam("morph_mix", "Morph Mix", 0, 100, 66, ""));
        addParam(mpc::intParam("morph_drive", "Morph Drive", 0, 100, 40, ""));
        addParam(mpc::intParam("morph_damp", "Morph Damp", 0, 100, 80, ""));
        addParam(mpc::intParam("morph_decay", "Morph Decay", 0, 100, 92, ""));
        addParam(mpc::boolParam("trails", "Trails", false));
        addParam(mpc::intParam("b_peg", "Slip Peg", 0, 100, 0, ""));
        addParam(mpc::intParam("b_crack", "Crack", 0, 100, 0, ""));
        addParam(mpc::intParam("b_rust", "Rust", 0, 100, 0, ""));
        addParam(mpc::intParam("b_starve", "Starve", 0, 100, 0, ""));
        addParam(mpc::intParam("b_cross", "Cross", 0, 100, 0, ""));
        addParam(mpc::intParam("b_stuck", "Stuck", 0, 100, 0, ""));
        addParam(mpc::intParam("b_hammer", "Hammer", 0, 100, 0, ""));
        addParam(mpc::boolParam("b_bend", "Bend", false));
        programs();
    }

    void prepare(double rate, int) override
    {
        sr = float(rate > 0 ? rate : 44100);
        engine.prepare(sr);
        first = true; program = currentProgram(); morph = 0; strumWaiting = false; lastGrid = -1e9; freePpq = 0;
    }
    void reset() override { engine.reset(); first = true; strumWaiting = false; }

    bool formatValue(int i, float v, std::string& out) override
    {
        char s[32];
        if (i == pTune || i == pTuneB)
        {
            const float note = noteOf(v, getInt(pKey), getInt(pQuant) != 0) + getInt(pFine) * .01f;
            const int n = int(std::floor(note + .5f)), cents = int(std::floor((note - float(n)) * 100 + .5f));
            const int oct = n / 12 - 1 + (getInt(pOctave) == 1 ? 1 : getInt(pOctave) == 2 ? -1 : 0);
            if (cents) std::snprintf(s, sizeof s, "%s%d %+d", kNotes[n % 12], oct, cents);
            else std::snprintf(s, sizeof s, "%s%d", kNotes[n % 12], oct);
            out = s; return true;
        }
        if (i == pRate && getInt(pSync)) { out = kDivName[divOf(std::log(v / .03f) / std::log(200 / .03f))]; return true; }
        if ((i == pDecay || i == pDecayB) && v >= 99.5f) { out = "Endless"; return true; }
        if (i == pDecay && v > 84.5f) { std::snprintf(s, sizeof s, "Drone %d", int(v + .5f)); out = s; return true; }
        // the unit is part of the text: the MPC shows only the text, desktop hosts add the (empty) label
        if (i == pLevel) std::snprintf(s, sizeof s, v > .04f ? "+%.1f dB" : v < -.04f ? "%.1f dB" : "0.0 dB", double(v));
        else if (i == pRate) std::snprintf(s, sizeof s, v < 10 ? "%.2f Hz" : "%.0f Hz", double(v));
        else if (i == pLowCut) std::snprintf(s, sizeof s, "%d Hz", int(30 * std::pow(2.f, v * .05f) + .5f));
        else if (i == pStrumTime) std::snprintf(s, sizeof s, "%d ms", int(v + .5f));
        else if (i == pRise || i == pFall) { const float t = morphTime(v); if (t < 1) std::snprintf(s, sizeof s, "%d ms", int(t * 1000 + .5f)); else std::snprintf(s, sizeof s, "%.1f s", double(t)); }
        else if (i == pFine) std::snprintf(s, sizeof s, "%+d ct", int(std::floor(v + .5f)));
        else if (i == pSkew || (i >= pModTune && i <= pModDecay)) std::snprintf(s, sizeof s, int(std::floor(v + .5f)) ? "%+d %%" : "%d %%", int(std::floor(v + .5f)));
        else if (i == pMode || i == pWave || i == pAuxMode || i == pOctave || i == pAux || i == pEngage || i == pStrum || i == pKey ||
                 i == pQuant || i == pTuning || i == pGrid || i == pSync || i == pTrails || i == bBend) return false;
        else std::snprintf(s, sizeof s, "%d %%", int(v + .5f));
        out = s; return true;
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const int n = ctx.numFrames;
        if (n <= 0 || ctx.numOutputs < 1 || !ctx.outputs) return;
        float t[kCount];
        for (int i = 0; i < kCount; i++) t[i] = get(i);

        // ---- what moved since the last block
        int moved = 0;
        bool strum = false;
        if (!first)
        {
            for (int i = 0; i < kCount; i++) moved += t[i] != last[i] && i != pStrum && i != pAux;
            if (moved >= 6 || currentProgram() != program) { engine.flush(); morph = t[pAuxMode] < .5f && t[pAux] > .5f ? 1.f : 0.f; }      // a program, not a hand
            else
            {
                strum = t[pStrum] > .5f && last[pStrum] <= .5f;
                if (int(t[pAuxMode] + .5f) == Strum && (t[pAux] > .5f) != (last[pAux] > .5f)) strum = true;   // every tap of the switch
            }
        }
        std::copy(t, t + kCount, last);
        program = currentProgram();

        // ---- Morph: from the panel's settings to the second set and back
        const bool toB = int(t[pAuxMode] + .5f) == Morph && t[pAux] > .5f;
        const float dt = float(n) / sr;
        if (first) morph = toB ? 1.f : 0.f;
        if (toB) morph = std::min(1.f, morph + dt / morphTime(t[pRise]));
        else morph = std::max(0.f, morph - dt / morphTime(t[pFall]));
        auto blend = [&](int a, int b) { return t[a] + (t[b] - t[a]) * morph; };

        // ---- the clock
        const bool tempo = ctx.transport.valid && ctx.transport.tempoValid && ctx.transport.bpm >= 20 && ctx.transport.bpm <= 400;
        const double bpm = tempo ? ctx.transport.bpm : 120.0;
        const bool song = tempo && ctx.transport.playing && ctx.transport.ppqValid;
        const double ppq = song ? ctx.transport.ppqPos : freePpq;
        freePpq = ppq + double(n) / sr * bpm / 60.0;

        // ---- Strum, on the grid if asked
        const int grid = int(t[pGrid] + .5f);
        if (strum) strumWaiting = true;
        bool hit = false;
        if (grid == GridOff) hit = strumWaiting;
        else
        {
            const double step = grid == Snap8 ? .5 : grid == Snap4 || grid == EveryBeat ? 1.0 : 4.0;
            const double at = std::floor(freePpq / step);
            if (at != lastGrid)
            {
                if (lastGrid > -1e8 && (strumWaiting || (grid >= EveryBeat && t[pEngage] > .5f))) hit = true;
                lastGrid = at;
            }
        }

        wz::Settings s;
        const float note = noteOf(blend(pTune, pTuneB), int(t[pKey] + .5f), t[pQuant] > .5f) + t[pFine] * .01f;
        s.root = 440.f * std::pow(2.f, (note - 69.f) / 12.f);
        s.octave = int(t[pOctave] + .5f) == 1 ? 1 : int(t[pOctave] + .5f) == 2 ? -1 : 0;
        s.mode = int(t[pMode] + .5f); s.tuning = int(t[pTuning] + .5f);
        s.mix = blend(pMix, pMixB) * .01f; s.drive = blend(pDrive, pDriveB) * .01f;
        s.damping = blend(pDamping, pDampB) * .01f; s.decay = blend(pDecay, pDecayB) * .01f;
        s.buzz = t[pBuzz] * .01f; s.spread = t[pSpread] * .008f; s.body = t[pBody] * .01f; s.lowcut = t[pLowCut] * .01f;
        s.rate = t[pRate]; s.amount = t[pAmount] * .01f; s.shape = t[pShape] * .01f; s.skew = t[pSkew] * .01f; s.wave = int(t[pWave] + .5f);
        const bool sync = t[pSync] > .5f;
        syncedNow.store(sync, std::memory_order_relaxed);
        if (sync)
        {
            const float beats = kDiv[divOf(std::log(t[pRate] / .03f) / std::log(200 / .03f))];
            s.rate = float(bpm / 60.0) / beats;
            if (song) s.lfoPhase = ppq / beats - std::floor(ppq / beats);
        }
        s.modTune = t[pModTune] * .01f; s.modMix = t[pModMix] * .01f; s.modDrive = t[pModDrive] * .01f;
        s.modDamp = t[pModDamp] * .01f; s.modDecay = t[pModDecay] * .01f;
        s.level = std::pow(10.f, t[pLevel] * .05f);
        s.engage = t[pEngage] > .5f; s.trails = t[pTrails] > .5f;
        if (t[bBend] > .5f)
        {
            s.peg = t[bPeg] * .01f; s.crack = t[bCrack] * .01f; s.rust = t[bRust] * .01f; s.starve = t[bStarve] * .01f;
            s.cross = t[bCross] * .01f; s.stuck = t[bStuck] * .01f; s.hammer = t[bHammer] * .01f;
        }

        const float* in[2] = {nullptr, nullptr};
        for (int c = 0; c < 2; c++) if (ctx.inputs && ctx.numInputs > 0) in[c] = ctx.inputs[std::min(c, ctx.numInputs - 1)];
        float zero[64], spare[64];
        for (int at = 0; at < n;)
        {
            const int m = std::min(n - at, 64);
            if (!in[0] || !in[1]) std::fill(zero, zero + m, 0.f);
            engine.process(s, in[0] ? in[0] + at : zero, in[1] ? in[1] + at : zero, ctx.outputs[0] + at,
                           ctx.numOutputs > 1 && ctx.outputs[1] ? ctx.outputs[1] + at : spare, m);
            if (at == 0 && hit) { engine.strum(t[pStrumTime] * .001f, strumWaiting ? .24f : engine.gridStrumLevel()); strumWaiting = false; }
            if (s.lfoPhase >= 0) s.lfoPhase += double(m) * s.rate / sr;
            at += m;
        }
        first = false;
    }

private:
    using Set = std::initializer_list<std::pair<int, float>>;
    static float tn(int midi) { return (float(midi) - kLowNote) / kSpan; }          // a Tune position by note
    void prog(const char* name, Set set)
    {
        std::vector<float> v;
        for (int i = 0; i < kCount; i++) v.push_back(param(i).def);
        for (auto& p : set) v[(size_t)p.first] = p.second;
        addProgram(name, v);
    }
    void programs();
};

#include "wz_programs.h"

GC_PLUGIN_ENTRY(Wallz)
