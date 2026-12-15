// drum_programs.h - factory kits. Program 0 is also the parameter default, so a fresh
// instance already has a pattern and the transport can play it.
//
// SPDX-License-Identifier: MIT

#pragma once

#include "drum_params.h"

namespace gdz {

constexpr int kNumPrograms = 17;

struct Prog {
    const char* name;
    const char* row[8];     // kick snare clap hat open tom ride accent, 'x' = on
    int kModel, sModel, cModel, hModel, tModel, yModel;
    float kTune, kDecay, sTune, sDecay, hDecay, swing, room, drive, pump, bend;
    int route;              // 0 stock, 1 cross, 2 feed (heard only while Bend is on)
    float wobble, crush, ring, slip, dirt, echo;
};

// Patterns are 16 steps. Dots are rests. Written out so a later edit can see the groove.
inline const Prog& programDef(int i)
{
    static const Prog kProgs[kNumPrograms] = {
        { "Crate",
          { "x...x..x..x.x...", "....x.......x..x", "....x.......x...", "x.x.x.x.x.x.x.x.",
            "...x.......x....", "..........x.....", "..............x.", "x...x.......x..." },
          1, 0, 0, 0, 0, 0, -2.f, 62.f, 0.f, 44.f, 52.f, 54.f, 18.f, 16.f, 26.f, 0.f,
          0, 0, 0, 0, 0, 0, 0 },
        { "Warehouse",
          { "x...x...x...x...", "....x.......x...", "....x.......x...", "x.x.x.x.x.x.x.x.",
            "..x...x...x...x.", "................", "x...............", "x...x...x...x..." },
          1, 1, 1, 0, 0, 1, -5.f, 78.f, -1.f, 48.f, 64.f, 52.f, 30.f, 14.f, 22.f, 0.f,
          0, 0, 0, 0, 0, 0, 0 },
        { "Liquid",
          { "x..x..x.x..x..x.", "..x..x....x..x..", "..x.....x.....x.", "xxxxxxxxxxxxxxxx",
            "....x.......x...", "........x.......", "................", "x..x....x..x...." },
          2, 2, 2, 0, 0, 0, 3.f, 34.f, 2.f, 28.f, 36.f, 50.f, 10.f, 22.f, 12.f, 0.f,
          0, 0, 0, 0, 0, 0, 0 },
        { "Roller",
          { "x..x....x.x...x.", "....x..x....x..x", "....x.......x...", "x.xxx.x.x.xxx.x.",
            "......x.........", ".....x......x...", "...............x", "x...x...x...x..." },
          2, 1, 0, 1, 0, 1, 1.f, 40.f, 1.f, 36.f, 40.f, 52.f, 14.f, 28.f, 18.f, 0.f,
          0, 0, 0, 0, 0, 0, 0 },
        { "Boom Bap",
          { "x.....x...x.....", "....x.......x...", "....x.......x...", "x.x...x.x.x...x.",
            "......x.........", "........x.......", "................", "x...x.....x....." },
          3, 1, 0, 1, 0, 0, -4.f, 84.f, -2.f, 52.f, 46.f, 64.f, 34.f, 12.f, 8.f, 0.f,
          0, 0, 0, 0, 0, 0, 0 },
        { "Trap Door",
          { "x.......x..x....", "........x.......", "........x...x...", "xxxxxxxxxxxxxxxx",
            "................", "................", "....x...........", "x.......x......." },
          0, 0, 2, 2, 0, 2, -6.f, 70.f, 4.f, 24.f, 22.f, 50.f, 8.f, 20.f, 48.f, 0.f,
          0, 0, 0, 0, 0, 0, 0 },
        { "Garage",
          { "x...x...x...x..x", "....x.......x...", "..x.x.....x.x...", "x.x.x.x.x.x.x.x.",
            "...x.......x....", "................", ".............x..", "x...x...x...x..." },
          1, 1, 3, 0, 0, 0, -1.f, 58.f, 0.f, 40.f, 58.f, 68.f, 22.f, 18.f, 20.f, 0.f,
          0, 0, 0, 0, 0, 0, 0 },
        { "Peak Time",
          { "x...x...x...x...", "....x.......x...", "....x...x...x...", "xxxxxxxxxxxxxxxx",
            "..x.....x.....x.", "................", "x...........x...", "x...x...x...x..." },
          1, 0, 0, 0, 0, 1, -3.f, 66.f, 1.f, 38.f, 44.f, 50.f, 12.f, 36.f, 34.f, 0.f,
          0, 0, 0, 0, 0, 0, 0 },
        { "Rim Shop",
          { "x.....x.x.......", "....x.......x...", "................", "x...x...x...x...",
            "................", "x.x...x...x.x.x.", "................", "x...x.....x....." },
          3, 0, 0, 1, 1, 0, -2.f, 72.f, 3.f, 30.f, 30.f, 60.f, 20.f, 10.f, 6.f, 0.f,
          0, 0, 0, 0, 0, 0, 0 },
        { "Silver",
          { "x.......x.......", "....x.......x...", "................", "x.x.x.x.x.x.x.x.",
            "..x...x...x...x.", "................", "x...x...x...x...", "x.......x......." },
          0, 3, 0, 2, 0, 3, 0.f, 48.f, 6.f, 34.f, 70.f, 50.f, 16.f, 8.f, 10.f, 0.f,
          0, 0, 0, 0, 0, 0, 0 },
        { "Bent: Slip",
          { "x..x..x.x..x..x.", "..x..x....x..x..", "..x.....x.....x.", "xxxxxxxxxxxxxxxx",
            "....x.......x...", "........x.......", "................", "x..x....x..x...." },
          2, 2, 0, 0, 0, 0, 2.f, 36.f, 2.f, 30.f, 34.f, 50.f, 12.f, 18.f, 14.f, 1.f,
          0, 35.f, 0, 0, 55.f, 0, 0 },
        { "Bent: Ring Dirt",
          { "x...x..x..x.x...", "....x.......x..x", "....x.......x...", "x.x.x.x.x.x.x.x.",
            "...x.......x....", "..........x.....", "..............x.", "x...x.......x..." },
          1, 2, 1, 1, 0, 0, -1.f, 58.f, 0.f, 46.f, 50.f, 56.f, 24.f, 24.f, 20.f, 1.f,
          0, 0, 0, 62.f, 0, 48.f, 0 },
        { "Bent: Crate Echo",
          { "x...x..x..x.x...", "....x.......x..x", "....x.......x...", "x.x.x.x.x.x.x.x.",
            "...x.......x....", "..........x.....", "..............x.", "x...x.......x..." },
          1, 0, 0, 0, 0, 1, -2.f, 64.f, 0.f, 42.f, 56.f, 54.f, 20.f, 14.f, 16.f, 1.f,
          0, 0, 28.f, 0, 0, 0, 52.f },
        { "Bent: Crossfeed",
          { "x...x...x...x...", "....x.......x...", "....x.......x...", "x.x.x.x.x.x.x.x.",
            "..x...x...x...x.", "................", "x...............", "x...x...x...x..." },
          3, 1, 1, 0, 0, 0, -4.f, 80.f, -1.f, 50.f, 60.f, 52.f, 42.f, 18.f, 18.f, 1.f,
          2, 22.f, 0, 30.f, 0, 18.f, 24.f },
        { "Glass Current",
          { "x...x..x..x.x...", "....x.......x...", ".......x.....x..", "x.x.x.x.x.x.x.x.",
            "...x.......x....", "..x......x...x..", "......x.......x.", "x.......x...x..." },
          0, 0, 2, 0, 2, 2, -2, 52, 1, 29, 45, 54, 24, 12, 16, 0, 0, 0, 0, 0, 0, 0, 0 },
        { "Dust Relay",
          { "x.....x.x.......", "....x.......x..x", "............x...", "x.x...x.x.x...x.",
            "...x............", "..........x.....", "..............x.", "x.....x.....x..." },
          3, 3, 3, 3, 3, 3, -4, 68, -3, 52, 35, 63, 30, 22, 14, 0, 0, 0, 0, 0, 0, 0, 0 },
        { "Tin Voltage",
          { "x..x..x...x.x...", "....x.......x...", ".......x.......x", "x.x.x.x.xxx.x.x.",
            "...x.......x....", ".x...x...x...x..", "..x.......x.....", "x...x.....x....." },
          2, 2, 2, 2, 1, 3, -1, 39, 2, 32, 28, 51, 12, 27, 20, 0, 0, 0, 0, 0, 0, 0, 0 },
    };
    if (i < 0) i = 0;
    if (i >= kNumPrograms) i = kNumPrograms - 1;
    return kProgs[i];
}

inline void writeProgram(int index, float* v)
{
    for (int i = 0; i < kNumParams; ++i) v[i] = 0.0f;
    const Prog& g = programDef(index);

    v[kLevel] = -6.0f;
    v[kKTune] = g.kTune; v[kKDecay] = g.kDecay; v[kKTone] = 58.0f; v[kKLevel] = 86.0f;
    v[kSTune] = g.sTune; v[kSDecay] = g.sDecay; v[kSTone] = 60.0f; v[kSLevel] = 74.0f;
    v[kCTune] = 0.0f; v[kCDecay] = 40.0f; v[kCTone] = 52.0f; v[kCLevel] = 62.0f;
    v[kDrive] = g.drive; v[kComp] = 24.0f; v[kRoom] = g.room;

    v[kHTune] = 0.0f; v[kHDecay] = g.hDecay; v[kHTone] = 74.0f; v[kHLevel] = 56.0f;
    v[kTTune] = -2.0f; v[kTDecay] = 46.0f; v[kTTone] = 48.0f; v[kTLevel] = 68.0f;
    v[kYTune] = 0.0f; v[kYDecay] = 66.0f; v[kYTone] = 62.0f; v[kYLevel] = 48.0f;
    v[kPunch] = 32.0f; v[kGlue] = 28.0f; v[kWidth] = 62.0f; v[kTilt] = 50.0f;

    v[kKSnap] = 48.0f; v[kKDrop] = 72.0f; v[kKClick] = 64.0f; v[kKModel] = (float)g.kModel;
    v[kSSnap] = 58.0f; v[kSBody] = 62.0f; v[kSNoise] = 70.0f; v[kSModel] = (float)g.sModel;
    v[kCSpread] = 46.0f; v[kCBand] = 55.0f; v[kCTail] = 50.0f; v[kCModel] = (float)g.cModel;
    v[kHMetal] = 68.0f; v[kHOpen] = 72.0f; v[kHChick] = 26.0f; v[kHModel] = (float)g.hModel;

    v[kTBend] = 64.0f; v[kTAttack] = 42.0f; v[kTColour] = 50.0f; v[kTModel] = (float)g.tModel;
    v[kYWash] = 46.0f; v[kYBell] = 38.0f; v[kYSize] = 55.0f; v[kYModel] = (float)g.yModel;
    v[kHuman] = 6.0f; v[kFlam] = 10.0f; v[kDrift] = 4.0f; v[kChoke] = 1.0f;
    v[kKey] = 0.0f; v[kVel] = 78.0f; v[kPump] = g.pump; v[kLim] = 28.0f;

    v[kSwing] = g.swing; v[kLength] = 16.0f; v[kAccent] = 70.0f; v[kRun] = 1.0f;

    for (int lane = 0; lane < 8; ++lane)
        for (int s = 0; s < kStepN; ++s)
        {
            const bool on = g.row[lane][s] == 'x';
            if (lane < kLanes) v[stepIndex(lane, s)] = on ? 1.0f : 0.0f;
            else v[kAccent0 + s] = on ? 1.0f : 0.0f;
        }

    v[kWobble] = g.wobble; v[kCrush] = g.crush; v[kRing] = g.ring; v[kSlip] = g.slip;
    v[kDirt] = g.dirt; v[kEcho] = g.echo; v[kRoute] = (float)g.route; v[kBend] = g.bend;

    // New generators start dry on the original kits. Each new kit voices all six parts.
    static const float waveMs[kParts] = {420, 180, 110, 240, 560, 840};
    static const float grainMs[kParts] = {28, 175, 260, 230, 55, 780};
    for (int part = 0; part < kParts; ++part) {
        float* channel = v + channelIndex(part);
        channel[Cutoff] = 3200;
        channel[Window] = 24;
        float* layer = v + layerIndex(part);
        layer[WaveShape] = 35;
        layer[TextureAlloy] = 30;
        layer[TextureColour] = 58;
        layer[WaveDecay] = waveMs[part];
        layer[TextureDecay] = grainMs[part];
    }
    static const float showcase[3][kParts][kLayerControls] = {
        {{28,-12,14,520,10,15,65,12},{31,7,58,165,24,42,72,132},{12,7,33,80,45,15,60,190},
         {25,12,70,206,38,82,83,245},{68,12,73,650,12,93,79,54},{32,19,58,780,48,92,84,980}},
        {{16,-12,8,650,18,0,34,18},{12,-7,16,190,63,6,36,280},{8,-12,22,78,68,2,28,355},
         {5,0,27,120,62,14,44,340},{45,-5,32,340,27,14,34,85},{12,-12,29,390,55,32,44,600}},
        {{35,0,56,170,12,79,60,16},{49,5,81,110,31,64,75,105},{22,-5,77,62,58,82,64,103},
         {28,7,95,104,61,91,79,190},{80,7,92,205,13,85,48,45},{49,12,88,380,46,98,74,540}}
    };
    if (index >= 14 && index < kNumPrograms)
        for (int part = 0; part < kParts; ++part)
            for (int j = 0; j < kLayerControls; ++j)
                v[layerIndex(part) + j] = showcase[index - 14][part][j];

    if (index == 8) { v[kTLevel] = 80.0f; v[kTModel] = 1.0f; v[kSLevel] = 60.0f; }          // Rim Shop
    if (index == 4) { v[kKLevel] = 90.0f; v[kRoom] = g.room; v[kKDrop] = 84.0f; }           // Boom Bap
    if (index == 5) { v[kHLevel] = 48.0f; v[kKLevel] = 92.0f; v[kSLevel] = 70.0f; }         // Trap Door
    if (index == 9) { v[kYLevel] = 64.0f; v[kHLevel] = 62.0f; v[kKLevel] = 70.0f; }         // Silver
}

} // namespace gdz
