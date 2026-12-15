// drum_params.h - GreasyDrumz parameter indices. Order is permanent once anyone has a project.
//
// SPDX-License-Identifier: MIT
//
// 0 is the master level (the host nudges it on every load; it only scales the output).
// The original model controls, step grid and bend block occupy indices 0..203.
// Each part's two new generators share one eight-parameter block after them.

#pragma once

namespace gdz {

constexpr int kLanes = 7;
constexpr int kStepN = 16;

constexpr int kLevel = 0;

constexpr int kKTune = 1, kKDecay = 2, kKTone = 3, kKLevel = 4;
constexpr int kSTune = 5, kSDecay = 6, kSTone = 7, kSLevel = 8;
constexpr int kCTune = 9, kCDecay = 10, kCTone = 11, kCLevel = 12;
constexpr int kDrive = 13, kComp = 14, kRoom = 15;

constexpr int kHTune = 16, kHDecay = 17, kHTone = 18, kHLevel = 19;
constexpr int kTTune = 20, kTDecay = 21, kTTone = 22, kTLevel = 23;
constexpr int kYTune = 24, kYDecay = 25, kYTone = 26, kYLevel = 27;
constexpr int kPunch = 28, kGlue = 29, kWidth = 30, kTilt = 31;

constexpr int kKSnap = 32, kKDrop = 33, kKClick = 34, kKModel = 35;
constexpr int kSSnap = 36, kSBody = 37, kSNoise = 38, kSModel = 39;
constexpr int kCSpread = 40, kCBand = 41, kCTail = 42, kCModel = 43;
constexpr int kHMetal = 44, kHOpen = 45, kHChick = 46, kHModel = 47;

constexpr int kTBend = 48, kTAttack = 49, kTColour = 50, kTModel = 51;
constexpr int kYWash = 52, kYBell = 53, kYSize = 54, kYModel = 55;
constexpr int kHuman = 56, kFlam = 57, kDrift = 58, kChoke = 59;
constexpr int kKey = 60, kVel = 61, kPump = 62, kLim = 63;

constexpr int kSwing = 64, kLength = 65, kAccent = 66, kRun = 67;

constexpr int kStep0 = 68;                              // 7 lanes x 16 steps
constexpr int kAccent0 = kStep0 + kLanes * kStepN;      // 180, one accent row
constexpr int kWobble = kAccent0 + kStepN;              // 196
constexpr int kCrush = 197, kRing = 198, kSlip = 199, kDirt = 200, kEcho = 201;
constexpr int kRoute = 202, kBend = 203;
enum LayerControl { WaveMix, WavePitch, WaveShape, WaveDecay,
                    TextureMix, TextureAlloy, TextureColour, TextureDecay, kLayerControls };
constexpr int kLayer0 = kBend + 1;
constexpr int kParts = 6;
constexpr int layerIndex(int part) { return kLayer0 + part * kLayerControls; }
enum ChannelControl { FilterMode, Cutoff, Resonance, AttackGain, SustainGain, Window, PanTrim, kChannelControls };
constexpr int channelIndex(int part) { return layerIndex(kParts) + part * kChannelControls; }
constexpr int kNumParams = channelIndex(kParts);
constexpr int partForVoice(int voice) { return voice >= 4 ? voice - 1 : voice; }

static_assert(kStep0 == 68, "step grid moved");
static_assert(kAccent0 == 180, "accent row moved");
static_assert(kWobble == 196, "BENT block moved");
static_assert(channelIndex(0) == 252, "layer block moved");
static_assert(kNumParams == 294, "parameter count");

enum Voice { vKick = 0, vSnare, vClap, vHatC, vHatO, vTom, vCym, vCount };

inline int stepIndex(int lane, int step) { return kStep0 + lane * kStepN + step; }

} // namespace gdz
