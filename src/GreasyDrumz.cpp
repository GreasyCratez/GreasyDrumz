// GreasyDrumz.cpp - a fusion drum computer for the MPC.
//
// SPDX-License-Identifier: MIT
//
// Six voices (kick, snare, clap, hat, tom, ride) plus a separate open hat, played from
// the keys and from a 16-step pattern that follows the MPC clock. The bus is punch,
// drive, a compressor, a short room and a soft ceiling. BENT is after the face; Bend
// at zero leaves the stock hit bit for bit.
//
// Keys, every octave: C kick, D snare, E clap, F closed hat, G open hat, A tom, B ride.
// Black keys are the harder variants (click, sidestick, tight hat, high tom, bell).
//
// Parameter 0 is the master level. The host nudges it on load; it only changes gain.

#include "mpc_plugin.h"
#include "drum_engine.h"
#include "drum_programs.h"
#include "gc_preset_report.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace gdz;

class GreasyDrumz : public mpc::Plugin
{
public:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "GreasyDrumz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('G', 'r', 'm', 'z');
        i.version = 301;
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    GreasyDrumz() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        writeProgram(0, def_);

        addParam(floatParam("level", "Level", -60.0f, 6.0f, def_[kLevel], "dB", 1));

        addF("k_tune", "Kick Tune", -24.0f, 24.0f, kKTune, "st", 1);
        addF("k_decay", "Kick Decay", 0.0f, 100.0f, kKDecay, "%", 0);
        addF("k_tone", "Kick Tone", 0.0f, 100.0f, kKTone, "%", 0);
        addF("k_level", "Kick Level", 0.0f, 100.0f, kKLevel, "%", 0);
        addF("s_tune", "Snare Tune", -24.0f, 24.0f, kSTune, "st", 1);
        addF("s_decay", "Snare Decay", 0.0f, 100.0f, kSDecay, "%", 0);
        addF("s_tone", "Snare Tone", 0.0f, 100.0f, kSTone, "%", 0);
        addF("s_level", "Snare Level", 0.0f, 100.0f, kSLevel, "%", 0);
        addF("c_tune", "Clap Tune", -24.0f, 24.0f, kCTune, "st", 1);
        addF("c_decay", "Clap Decay", 0.0f, 100.0f, kCDecay, "%", 0);
        addF("c_tone", "Clap Tone", 0.0f, 100.0f, kCTone, "%", 0);
        addF("c_level", "Clap Level", 0.0f, 100.0f, kCLevel, "%", 0);
        addF("drive", "Drive", 0.0f, 100.0f, kDrive, "%", 0);
        addF("comp", "Comp", 0.0f, 100.0f, kComp, "%", 0);
        addF("room", "Room", 0.0f, 100.0f, kRoom, "%", 0);

        addF("h_tune", "Hat Tune", -24.0f, 24.0f, kHTune, "st", 1);
        addF("h_decay", "Hat Decay", 0.0f, 100.0f, kHDecay, "%", 0);
        addF("h_tone", "Hat Tone", 0.0f, 100.0f, kHTone, "%", 0);
        addF("h_level", "Hat Level", 0.0f, 100.0f, kHLevel, "%", 0);
        addF("t_tune", "Tom Tune", -24.0f, 24.0f, kTTune, "st", 1);
        addF("t_decay", "Tom Decay", 0.0f, 100.0f, kTDecay, "%", 0);
        addF("t_tone", "Tom Tone", 0.0f, 100.0f, kTTone, "%", 0);
        addF("t_level", "Tom Level", 0.0f, 100.0f, kTLevel, "%", 0);
        addF("y_tune", "Ride Tune", -24.0f, 24.0f, kYTune, "st", 1);
        addF("y_decay", "Ride Decay", 0.0f, 100.0f, kYDecay, "%", 0);
        addF("y_tone", "Ride Tone", 0.0f, 100.0f, kYTone, "%", 0);
        addF("y_level", "Ride Level", 0.0f, 100.0f, kYLevel, "%", 0);
        addF("punch", "Punch", 0.0f, 100.0f, kPunch, "%", 0);
        addF("glue", "Glue", 0.0f, 100.0f, kGlue, "%", 0);
        addF("width", "Width", 0.0f, 100.0f, kWidth, "%", 0);
        addF("tilt", "Tilt", 0.0f, 100.0f, kTilt, "%", 0);

        addF("k_snap", "Kick Snap", 0.0f, 100.0f, kKSnap, "%", 0);
        addF("k_drop", "Kick Drop", 0.0f, 100.0f, kKDrop, "%", 0);
        addF("k_click", "Kick Click", 0.0f, 100.0f, kKClick, "%", 0);
        addParam(choiceParam("k_model", "Kick Model", {"Sub", "House", "Jungle", "Boom"}, (int)def_[kKModel]));
        addF("s_snap", "Snare Snap", 0.0f, 100.0f, kSSnap, "%", 0);
        addF("s_body", "Snare Body", 0.0f, 100.0f, kSBody, "%", 0);
        addF("s_noise", "Snare Noise", 0.0f, 100.0f, kSNoise, "%", 0);
        addParam(choiceParam("s_model", "Snare Model", {"Tight", "Disco", "Jungle", "Brush"}, (int)def_[kSModel]));
        addF("c_spread", "Clap Spread", 0.0f, 100.0f, kCSpread, "%", 0);
        addF("c_band", "Clap Band", 0.0f, 100.0f, kCBand, "%", 0);
        addF("c_tail", "Clap Tail", 0.0f, 100.0f, kCTail, "%", 0);
        addParam(choiceParam("c_model", "Clap Model", {"Group", "Room", "Tight", "Loose"}, (int)def_[kCModel]));
        addF("h_metal", "Hat Metal", 0.0f, 100.0f, kHMetal, "%", 0);
        addF("h_open", "Hat Open", 0.0f, 100.0f, kHOpen, "%", 0);
        addF("h_chick", "Hat Chick", 0.0f, 100.0f, kHChick, "%", 0);
        addParam(choiceParam("h_model", "Hat Model", {"Silver", "Dark", "Digital", "Shaker"}, (int)def_[kHModel]));

        addF("t_bend", "Tom Bend", 0.0f, 100.0f, kTBend, "%", 0);
        addF("t_attack", "Tom Attack", 0.0f, 100.0f, kTAttack, "%", 0);
        addF("t_colour", "Tom Colour", 0.0f, 100.0f, kTColour, "%", 0);
        addParam(choiceParam("t_model", "Tom Model", {"Tom", "Rim", "Conga", "Block"}, (int)def_[kTModel]));
        addF("y_wash", "Ride Wash", 0.0f, 100.0f, kYWash, "%", 0);
        addF("y_bell", "Ride Bell", 0.0f, 100.0f, kYBell, "%", 0);
        addF("y_size", "Ride Size", 0.0f, 100.0f, kYSize, "%", 0);
        addParam(choiceParam("y_model", "Ride Model", {"Ride", "Crash", "Bell", "Stack"}, (int)def_[kYModel]));
        addF("human", "Human", 0.0f, 100.0f, kHuman, "%", 0);
        addF("flam", "Flam", 0.0f, 100.0f, kFlam, "%", 0);
        addF("drift", "Drift", 0.0f, 100.0f, kDrift, "%", 0);
        addParam(boolParam("choke", "Choke", def_[kChoke] >= 0.5f));
        addF("kit_key", "Key", -24.0f, 24.0f, kKey, "st", 1);
        addF("vel", "Vel", 0.0f, 100.0f, kVel, "%", 0);
        addF("pump", "Pump", 0.0f, 100.0f, kPump, "%", 0);
        addF("lim", "Lim", 0.0f, 100.0f, kLim, "%", 0);

        addF("swing", "Swing", 0.0f, 100.0f, kSwing, "%", 0);
        addParam(intParam("length", "Length", 4, 16, (int)def_[kLength], ""));
        addF("accent", "Accent", 0.0f, 100.0f, kAccent, "%", 0);
        addParam(boolParam("run", "Run", def_[kRun] >= 0.5f));

        static const char* ids[8] = {"kick", "snare", "clap", "hat", "open", "tom", "ride", "accent"};
        static const char* names[8] = {"Kick", "Snare", "Clap", "Hat", "Open", "Tom", "Ride", "Accent"};
        for (int lane = 0; lane < 8; ++lane)
            for (int s = 0; s < kStepN; ++s)
            {
                char id[24], name[24];
                std::snprintf(id, sizeof id, "%s_%02d", ids[lane], s + 1);
                std::snprintf(name, sizeof name, "%s %d", names[lane], s + 1);
                const int idx = (lane < kLanes) ? stepIndex(lane, s) : (kAccent0 + s);
                addParam(boolParam(id, name, def_[idx] >= 0.5f));
            }

        addF("b_wobble", "Wobble", 0.0f, 100.0f, kWobble, "%", 0);
        addF("b_crush", "Crush", 0.0f, 100.0f, kCrush, "%", 0);
        addF("b_ring", "Ring", 0.0f, 100.0f, kRing, "%", 0);
        addF("b_slip", "Slip", 0.0f, 100.0f, kSlip, "%", 0);
        addF("b_dirt", "Dirt", 0.0f, 100.0f, kDirt, "%", 0);
        addF("b_echo", "Echo", 0.0f, 100.0f, kEcho, "%", 0);
        addParam(choiceParam("b_route", "Route", {"Stock", "Cross", "Feed"}, (int)def_[kRoute]));
        addParam(boolParam("b_bend", "Bend", def_[kBend] >= 0.5f));

        static const char* partNames[] = {"Kick", "Snare", "Clap", "Hat", "Tom", "Ride"};
        static const char* partIds[] = {"k", "s", "c", "h", "t", "y"};
        struct Control { const char* id; const char* name; float low, high; const char* unit; };
        static const Control layer[kLayerControls] = {
            {"wave_mix", "Wave Mix", 0, 100, "%"}, {"wave_pitch", "Wave Pitch", -24, 24, "st"},
            {"wave_shape", "Wave Shape", 0, 100, "%"}, {"wave_decay", "Wave Decay", 12, 2400, "ms"},
            {"tex_mix", "Texture Mix", 0, 100, "%"}, {"tex_alloy", "Alloy", 0, 100, "%"},
            {"tex_colour", "Grain Colour", 0, 100, "%"}, {"tex_decay", "Grain Decay", 5, 1800, "ms"}
        };
        for (int part = 0; part < kParts; ++part)
            for (int j = 0; j < kLayerControls; ++j) {
                char id[32], name[40];
                const auto& c = layer[j];
                std::snprintf(id, sizeof id, "%s_%s", partIds[part], c.id);
                std::snprintf(name, sizeof name, "%s %s", partNames[part], c.name);
                addF(id, name, c.low, c.high, layerIndex(part) + j, c.unit, 0);
            }

        static const Control channel[kChannelControls] = {
            {"filter", "Filter", 0, 3, ""}, {"cut", "Cutoff", 35, 18000, "Hz"},
            {"res", "Resonance", 0, 100, "%"}, {"atk_db", "Atk Gain", -12, 12, "dB"},
            {"sus_db", "Sus Gain", -12, 12, "dB"}, {"window", "Window", 4, 90, "ms"},
            {"pan", "Pan Trim", -100, 100, "%"}
        };
        for (int part = 0; part < kParts; ++part) {
            for (int j = 0; j < kChannelControls; ++j) {
                const auto& c = channel[j];
                char id[32], name[40];
                std::snprintf(id, sizeof id, "%s_%s", partIds[part], c.id);
                std::snprintf(name, sizeof name, "%s %s", partNames[part], c.name);
                const int idx = channelIndex(part) + j;
                if (j == FilterMode) addParam(choiceParam(id, name, {"Off", "LP", "BP", "HP"}, 0));
                else if (j == Cutoff) addParam(logParam(id, name, c.low, c.high, def_[idx], c.unit, 0));
                else addF(id, name, c.low, c.high, idx, c.unit, j == AttackGain || j == SustainGain ? 1 : 0);
            }
        }

        if (numParams() != kNumParams) mpc::log("GreasyDrumz: parameter count mismatch");

        for (int i = 0; i < kNumPrograms; ++i)
        {
            float v[kNumParams];
            writeProgram(i, v);
            std::vector<float> plain(v, v + kNumParams);
            addProgram(programDef(i).name, plain);
        }
    }

    void prepare(double sampleRate, int) override
    {
        engine_.prepare(sampleRate);
        pull();
        engine_.reset(plain_);
    }

    void reset() override
    {
        pull();
        engine_.reset(plain_);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        pull();
        int samples[128], notes[128], vels[128];
        const int nMidi = ctx.numMidiEvents < 128 ? ctx.numMidiEvents : 128;
        for (int i = 0; i < nMidi; ++i)
        {
            const mpc::MidiEvent& ev = ctx.midi[i];
            samples[i] = ev.sampleOffset;
            if (ev.isAllNotesOff()) { notes[i] = -1; vels[i] = 0; }
            else if (ev.isNoteOn()) { notes[i] = ev.note(); vels[i] = ev.velocity(); }
            else { notes[i] = ev.note(); vels[i] = 0; }
        }
        const bool playing = ctx.transport.valid && ctx.transport.playing;
        const double bpm = (ctx.transport.tempoValid && ctx.transport.bpm > 0.0) ? ctx.transport.bpm : 120.0;
        const double ppq = ctx.transport.ppqValid ? ctx.transport.ppqPos : 0.0;
        engine_.process(ctx.outputs[0], ctx.outputs[1], ctx.numFrames, plain_,
                        samples, notes, vels, nMidi, playing, bpm, ppq);
    }

private:
    Engine engine_;
    float def_[kNumParams] {};
    float plain_[kNumParams] {};

    void addF(const char* id, const char* name, float mn, float mx, int idx, const char* unit, int decimals)
    {
        addParam(mpc::floatParam(id, name, mn, mx, def_[idx], unit, decimals));
    }

    void pull()
    {
        for (int i = 0; i < kNumParams; ++i)
        {
            const float x = get(i);
            plain_[i] = std::isfinite(x) ? x : def_[i];
        }
    }
};

GC_PLUGIN_ENTRY(GreasyDrumz)
