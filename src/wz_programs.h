// wz_programs.h - Wallz's factory programs (included by Wallz.cpp). Names are moods and styles of our own.
// MIT, (c) 2026 GreasyCratez.
#pragma once

void Wallz::programs()
{
    using namespace wz;
    // the root of each program as a note (MIDI): C2 = 36, C3 = 48, C4 = 60
    prog("Init", {});
    // ---- rooms and pianos
    prog("Cinder Block Piano", {{pMode, Chroma}, {pTune, tn(48)}, {pDecay, 60}, {pDamping, 62}, {pDrive, 30}, {pMix, 46}, {pAmount, 6}, {pBody, 40}});
    prog("Empty Practice Room", {{pMode, Chroma}, {pTune, tn(43)}, {pDecay, 46}, {pDamping, 44}, {pMix, 40}, {pBody, 55}, {pLowCut, 30}});
    prog("Cathedral of Fifths", {{pMode, Fifths}, {pTune, tn(38)}, {pDecay, 80}, {pDamping, 72}, {pMix, 62}, {pSpread, 90}, {pAmount, 12}, {pRate, .25f}});
    prog("Dream Thirds", {{pMode, Thirds}, {pTune, tn(48)}, {pDecay, 70}, {pDamping, 70}, {pMix, 56}, {pAmount, 14}, {pRate, .4f}, {pSpread, 85}});
    prog("Upright Ghost", {{pMode, Single}, {pTune, tn(36)}, {pDecay, 32}, {pDamping, 30}, {pMix, 55}, {pBody, 85}, {pLowCut, 0}, {pAmount, 0}});
    // ---- keys and samples
    prog("Soul Sample Halo", {{pMode, Fifths}, {pTuning, Minor7}, {pKey, 1 + 0}, {pTune, tn(48)}, {pDecay, 62}, {pDamping, 60}, {pMix, 48}, {pLowCut, 35}});
    prog("Rhodes Sympathy", {{pMode, Fifths}, {pTuning, Major}, {pTune, tn(48)}, {pDecay, 56}, {pDamping, 56}, {pMix, 40}, {pDrive, 36}, {pAmount, 18}, {pRate, 4.2f}, {pShape, 0}});
    prog("Minor Loop Glue", {{pMode, Chroma}, {pTuning, Minor}, {pKey, 1 + 9}, {pTune, tn(45)}, {pDecay, 58}, {pDamping, 66}, {pMix, 44}});
    prog("Sus Pad Maker", {{pMode, Fifths}, {pTuning, Sus}, {pTune, tn(48)}, {pDecay, 82}, {pDamping, 76}, {pMix, 62}, {pSpread, 100}, {pAmount, 10}, {pRate, .2f}, {pLevel, .5f}});
    prog("Lo-Fi Tape Strings", {{pMode, Thirds}, {pTune, tn(34)}, {pDecay, 66}, {pDamping, 58}, {pDrive, 62}, {pAmount, 16}, {pRate, 1.3f}, {pWave, 1}, {pMix, 54}, {pLowCut, 25}});
    // ---- drums
    prog("Snare Rakes the Wires", {{pMode, Chroma}, {pTune, tn(55)}, {pDecay, 52}, {pDamping, 82}, {pDrive, 52}, {pMix, 42}, {pLowCut, 45}});
    prog("Kick Drum Cello", {{pMode, Single}, {pTune, tn(31)}, {pDecay, 50}, {pDamping, 42}, {pDrive, 40}, {pMix, 50}, {pBody, 70}, {pLowCut, 0}, {pSpread, 30}});
    prog("Break Comb", {{pMode, Single}, {pTune, tn(40)}, {pDecay, 38}, {pDamping, 90}, {pDrive, 55}, {pMix, 52}, {pAmount, 0}, {pLevel, -2.f}});
    prog("Hat Shimmer", {{pMode, Fifths}, {pOctave, 1}, {pTune, tn(60)}, {pDecay, 50}, {pDamping, 96}, {pMix, 40}, {pLowCut, 72}, {pSpread, 100}});
    // ---- motion
    prog("Jet Comb", {{pMode, Single}, {pTune, tn(48)}, {pDecay, 30}, {pDamping, 74}, {pDrive, 72}, {pMix, 48}, {pAmount, 44}, {pRate, .12f}, {pShape, 40}});
    prog("Slow Dive", {{pMode, Fifths}, {pTune, tn(50)}, {pDecay, 72}, {pDamping, 64}, {pAmount, 62}, {pRate, .09f}, {pShape, 50}, {pSkew, 100}, {pMix, 58}});
    prog("Tempo Pluck Steps", {{pMode, Single}, {pTune, tn(48)}, {pWave, 1}, {pShape, 100}, {pSync, 1}, {pRate, .03f * std::pow(200 / .03f, 6.5f / 8)}, {pAmount, 46}, {pDecay, 44}, {pDamping, 78}, {pMix, 50}});
    prog("Sigh in Octaves", {{pMode, Fifths}, {pTuning, Octaves}, {pTune, tn(43)}, {pDecay, 68}, {pAuxMode, Morph}, {pTuneB, tn(55)}, {pDecayB, 80}, {pRise, 66}, {pFall, 72}, {pMix, 55}});
    prog("Iron Throat", {{pMode, Thirds}, {pTune, tn(29)}, {pDrive, 80}, {pDamping, 46}, {pDecay, 54}, {pRate, 52}, {pAmount, 20}, {pMix, 56}, {pBuzz, 40}});
    // ---- played by itself
    prog("Harp Under Glass", {{pMode, Fifths}, {pTuning, Major}, {pOctave, 1}, {pTune, tn(43)}, {pStrumTime, 340}, {pDecay, 72}, {pGrid, EveryBar}, {pMix, 60}, {pSpread, 100}});
    prog("Tanpura Bed", {{pMode, Fifths}, {pTuning, Octaves}, {pTune, tn(36)}, {pBuzz, 82}, {pDecay, 74}, {pDamping, 74}, {pStrumTime, 700}, {pGrid, EveryBar}, {pMix, 58}});
    prog("Sitar Street", {{pMode, Single}, {pTune, tn(38)}, {pBuzz, 100}, {pDecay, 60}, {pDamping, 80}, {pDrive, 44}, {pMix, 52}});
    prog("Endless Drone", {{pMode, Fifths}, {pTune, tn(36)}, {pDecay, 100}, {pDamping, 56}, {pAuxMode, Strum}, {pStrumTime, 250}, {pAmount, 8}, {pRate, .15f}, {pMix, 55}, {pTrails, 1}});
    prog("Unstable Wall", {{pMode, Thirds}, {pTune, tn(41)}, {pDecay, 91}, {pDamping, 64}, {pWave, 1}, {pShape, 20}, {pRate, .5f}, {pAmount, 30}, {pModDecay, 6}, {pMix, 54}});
    prog("Eight Bit Cellar", {{pMode, Chroma}, {pOctave, 2}, {pTune, tn(26)}, {pDrive, 90}, {pDecay, 64}, {pDamping, 90}, {pRate, 7.5f}, {pShape, 100}, {pAmount, 24}, {pMix, 50}});
    // ---- bent
    prog("Bent: Loose Pegs", {{bBend, 1}, {bPeg, 80}, {bRust, 30}, {pDecay, 68}, {pTune, tn(45)}, {pMix, 56}});
    prog("Bent: Cracked Bridge", {{bBend, 1}, {bCrack, 82}, {pMode, Single}, {pTune, tn(38)}, {pDrive, 58}, {pDecay, 60}, {pDamping, 84}});
    prog("Bent: Flat Battery", {{bBend, 1}, {bStarve, 85}, {bCross, 30}, {pMode, Thirds}, {pTune, tn(43)}, {pDecay, 66}, {pDrive, 55}});
    prog("Bent: Music Box Jam", {{bBend, 1}, {bHammer, 70}, {bStuck, 36}, {pMode, Fifths}, {pTuning, Major}, {pOctave, 1}, {pTune, tn(48)}, {pDecay, 58}, {pMix, 50}});
    prog("Bent: Crossed Wires", {{bBend, 1}, {bCross, 90}, {bPeg, 30}, {pMode, Chroma}, {pTune, tn(40)}, {pDecay, 70}, {pDamping, 70}});
}
