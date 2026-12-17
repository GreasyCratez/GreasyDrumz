// drum_engine.h - GreasyDrumz voices, pattern clock and bus.
//
// SPDX-License-Identifier: MIT
//
// Signal, per hit:
//   Kick   sine body + octave sub, exponential pitch drop, short noise click, snap sine.
//   Snare  two inharmonic sines + band-passed noise + a crack.
//   Clap   three or four staggered noise bursts, then a band-passed tail.
//   Hat    six metallic sines through a high-pass, plus a little noise. Closed and open
//          are separate voices so a closed hit can choke the open one.
//   Tom    sine with a pitch drop and a short noise attack. Rim / conga / block retune it.
//   Ride   a slower metallic cluster, a wash of noise, a bell partial on the attack.
// Then the bus: punch (a high-pass of the hit added back), drive, a gentle compressor,
// a short room, tilt, and a soft ceiling. The master level is outside this, smoothed.
//
// The pattern is 16th notes locked to the host's song position. Swing delays the off-beats.
// It never looks at the wall clock. MIDI plays the same voices whether or not the pattern runs.
//
// Bend Off skips wobble, crush, ring, slip, dirt, echo and both reroutes, so the sample
// stream matches a render with those knobs down.

#pragma once

#include "drum_layers.h"
#include "drum_channel.h"
#include "dsp/delay_line.h"
#include "dsp/math.h"
#include "dsp/noise.h"
#include "dsp/onepole.h"
#include "dsp/oscillator.h"
#include "dsp/smoother.h"
#include "dsp/svf.h"

#include <cmath>
#include <cstdint>

namespace gdz {

struct NoteMap {
    int voice = -1;
    float tune = 0.0f;
    float decay = 1.0f;
    float snap = 0.0f;
};

// White keys are the kit, every octave, so a Key 61 can play it. Black keys are the
// harder variants (click, sidestick, tight hat, high tom, bell).
inline NoteMap mapNote(int note)
{
    NoteMap m;
    if (note < 0 || note > 127) return m;
    switch (note % 12)
    {
        case 0:  m.voice = vKick; break;
        case 1:  m.voice = vKick;  m.snap = 0.75f; break;
        case 2:  m.voice = vSnare; break;
        case 3:  m.voice = vSnare; m.decay = 0.32f; m.snap = 0.9f; m.tune = 2.0f; break;
        case 4:  m.voice = vClap; break;
        case 5:  m.voice = vHatC; break;
        case 6:  m.voice = vHatC; m.decay = 0.5f; break;
        case 7:  m.voice = vHatO; break;
        case 8:  m.voice = vTom;  m.tune = 7.0f; break;
        case 9:  m.voice = vTom; break;
        case 10: m.voice = vCym;  m.decay = 0.38f; m.snap = 0.85f; break;
        default: m.voice = vCym; break;
    }
    return m;
}

struct Engine {
    static constexpr int kMaxEv = 160;

    struct Ev {
        int sample = 0;
        int voice = -1;          // -2 = all notes off
        float vel = 0.0f;
        float tune = 0.0f;
        float decay = 1.0f;
        float snap = 0.0f;
        bool seq = false;
    };

    struct Voice {
        DrumLayers layers;
        bool active = false;
        float gain = 0.0f;
        DrumChannel channel;
        mpc::dsp::Smoother levelL, levelR;
        float amp = 0.0f, ampC = 1.0f;
        float nAmp = 0.0f, nC = 1.0f;
        float pEnv = 0.0f, pC = 1.0f;
        float click = 0.0f, clickC = 1.0f;
        float tail = 0.0f, tailC = 1.0f;
        float baseInc = 0.0f;
        float drop = 0.0f;
        float drive = 0.0f;
        float fold = 0.0f;
        float noiseMix = 0.0f;
        float sub = 0.0f;
        float phases[8] {};
        float incs[8] {};
        int nPart = 0;
        int bursts = 0, timer = 0, gap = 1;
        float burstC = 0.9f;
        mpc::dsp::SVF svf;
        mpc::dsp::OnePoleLP lp;
        mpc::dsp::OnePoleHP hp;
        mpc::dsp::WhiteNoise noise;
        int flam = 0;
        float flamVel = 0.0f, flamTune = 0.0f, flamDec = 1.0f, flamSnap = 0.0f;
    };

    void prepare(double sampleRate)
    {
        sr_ = (float)sampleRate;
        if (sr_ < 8000.0f) sr_ = 8000.0f;
        if (sr_ > 192000.0f) sr_ = 192000.0f;
        mpc::dsp::WavetableSine warm;   // build the sine table off the audio thread
        (void)warm;
        const int roomMax = (int)(sr_ * 0.12f) + 8;
        const int echoMax = (int)(sr_ * 2.0f) + 8;
        for (int i = 0; i < 4; ++i) comb_[i].prepare(roomMax);
        echo_.prepare(echoMax);
        for (int i = 0; i < vCount; ++i)
        {
            voices_[i].channel.prepare(sr_);
            voices_[i].levelL.setTime(5, sr_);
            voices_[i].levelR.setTime(5, sr_);
            voices_[i].layers.prepare(sr_, i);
            voices_[i].svf.setSampleRate(sr_);
            voices_[i].noise.reseed(0xA341316Cu ^ (uint32_t)(i * 0x9E3779B9u));
        }
        master_.setTime(12.0f, sr_);
        reset(nullptr);
    }

    void reset(const float* params)
    {
        for (auto& v : voices_) kill(v);
        for (int i = 0; i < 4; ++i) { comb_[i].reset(); damp_[i].reset(); }
        echo_.reset();
        echoLp_.reset();
        tiltL_.reset(); tiltR_.reset();
        punchL_.reset(); punchR_.reset();
        nPend_ = 0;
        lastFire_ = -1.0e9;
        env_ = 0.0f;
        duck_ = 0.0f;
        wobPh_ = 0.0f;
        ringPh_ = 0.0f;
        crushN_ = 0;
        crushedL_ = crushedR_ = 0.0f;
        lastHat_ = 0.0f;
        lastMono_ = 0.0f;
        if (params) updateLevels(params, true);
        const float g = (params != nullptr) ? mpc::dsp::dbToGain(params[kLevel]) : mpc::dsp::dbToGain(-6.0f);
        master_.snap(g);
    }

    // midiVel 0 is a note-off (ignored). note < 0 is all-notes-off.
    void process(float* left, float* right, int n, const float* p,
                 const int* midiSample, const int* midiNote, const int* midiVel, int nMidi,
                 bool playing, double bpm, double ppq)
    {
        if (n <= 0) return;
        snapBus(p);
        master_.setTarget(mpc::dsp::dbToGain(clampf(p[kLevel], -60.0f, 6.0f)));
        updateLevels(p, false);

        Ev ev[kMaxEv];
        int nEv = 0;
        if (!playing || !run_ || ppq * 4.0 < lastFire_ - 0.25) nPend_ = 0;
        if (!playing || !run_) lastFire_ = -1.0e9;
        for (int i = 0; i < nPend_; ++i)
        {
            if (pend_[i].left < n) {
                push(ev, nEv, pend_[i].left, pend_[i]);
                pend_[i].left = -1;
            }
            else pend_[i].left -= n;
        }
        compactPending();
        scheduleSeq(ev, nEv, n, p, playing, bpm, ppq);
        for (int i = 0; i < nMidi && nEv < kMaxEv; ++i)
        {
            const int vel = midiVel[i];
            const int note = midiNote[i];
            const int smp = midiSample[i] < 0 ? 0 : (midiSample[i] >= n ? n - 1 : midiSample[i]);
            if (note < 0) { ev[nEv++] = Ev{smp, -2, 0, 0, 1, 0, false}; continue; }
            if (vel <= 0) continue;
            const NoteMap m = mapNote(note);
            if (m.voice < 0) continue;
            ev[nEv++] = Ev{smp, m.voice, (float)vel, m.tune, m.decay, m.snap, false};
        }
        sortEv(ev, nEv);

        int pos = 0;
        for (int i = 0; i < nEv; ++i)
        {
            const int at = ev[i].sample < pos ? pos : (ev[i].sample > n ? n : ev[i].sample);
            if (at > pos) renderSpan(left, right, pos, at, p);
            dispatch(ev[i], p);
            pos = at;
        }
        if (pos < n) renderSpan(left, right, pos, n, p);
    }

    Voice voices_[vCount];

private:
    float sr_ = 44100.0f;
    mpc::dsp::DelayLine comb_[4];
    mpc::dsp::DelayLine echo_;
    mpc::dsp::OnePoleLP damp_[4];
    mpc::dsp::OnePoleLP echoLp_;
    mpc::dsp::OnePoleLP tiltL_, tiltR_, punchL_, punchR_;
    mpc::dsp::Smoother master_;
    float env_ = 0.0f;
    float duck_ = 0.0f;
    float duckC_ = 0.99f;
    float atkC_ = 0.2f, relC_ = 0.01f;
    float wobPh_ = 0.0f, ringPh_ = 0.0f;
    int crushN_ = 0;
    float crushedL_ = 0.0f, crushedR_ = 0.0f;
    float lastHat_ = 0.0f, lastMono_ = 0.0f;
    double lastFire_ = -1.0e9;

    struct Pend { int left; int voice; float vel, tune, dec, snap; };
    Pend pend_[24];
    int nPend_ = 0;

    // bus snapshot, plain values, clamped
    float drive_ = 0, comp_ = 0, room_ = 0, punch_ = 0, glue_ = 0, tilt_ = 50, lim_ = 0;
    float pump_ = 0, human_ = 0, flam_ = 0, drift_ = 0, accent_ = 0;
    bool choke_ = true, run_ = true, bend_ = false;
    int length_ = 16, route_ = 0;
    float swing_ = 0;                 // off-beat delay in sixteenths, -0.4..0.4
    float wobble_ = 0, crush_ = 0, ring_ = 0, slip_ = 0, dirt_ = 0, echoAmt_ = 0;
    int echoSamp_ = 1000;
    float combSamp_[4] {};

    static float clampf(float x, float a, float b)
    {
        if (x < a) return a;
        if (x > b) return b;
        return x;
    }
    static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
    static float u100(float x) { return clampf(x, 0.0f, 100.0f) * 0.01f; }
    static float coef(float ms, float sr)
    {
        if (ms < 1.0f) ms = 1.0f;
        if (ms > 12000.0f) ms = 12000.0f;
        return std::exp(-6.907755f / (0.001f * ms * sr));
    }
    static float wrap(float& ph, float inc)
    {
        const float y = mpc::dsp::WavetableSine::lookup(ph);
        ph += inc;
        if (ph >= 1.0f) ph -= 1.0f;
        if (ph >= 1.0f) ph -= (float)(int)ph;
        if (ph < 0.0f) ph += 1.0f;
        return y;
    }
    static uint32_t mixh(uint32_t x)
    {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x;
    }

    void kill(Voice& v)
    {
        v.layers.wave.gain = v.layers.texture.gain = 0;
        v.active = false; v.amp = 0; v.nAmp = 0; v.click = 0; v.tail = 0; v.flam = 0;
        v.svf.reset(); v.lp.reset(); v.hp.reset();
    }

    void snapBus(const float* p)
    {
        drive_ = u100(p[kDrive]);
        comp_ = u100(p[kComp]);
        room_ = u100(p[kRoom]);
        punch_ = u100(p[kPunch]);
        glue_ = u100(p[kGlue]);
        tilt_ = clampf(p[kTilt], 0.0f, 100.0f);
        lim_ = u100(p[kLim]);
        pump_ = u100(p[kPump]);
        human_ = u100(p[kHuman]);
        flam_ = u100(p[kFlam]);
        drift_ = u100(p[kDrift]);
        accent_ = u100(p[kAccent]);
        choke_ = p[kChoke] >= 0.5f;
        run_ = p[kRun] >= 0.5f;
        bend_ = p[kBend] >= 0.5f;
        length_ = (int)std::lround(clampf(p[kLength], 4.0f, 16.0f));
        if (length_ < 4) length_ = 4;
        route_ = bend_ ? (int)std::lround(clampf(p[kRoute], 0.0f, 2.0f)) : 0;
        const float sw = clampf(p[kSwing], 0.0f, 100.0f);
        swing_ = (sw - 50.0f) / 50.0f * 0.42f;
        wobble_ = bend_ ? u100(p[kWobble]) : 0.0f;
        crush_ = bend_ ? u100(p[kCrush]) : 0.0f;
        ring_ = bend_ ? u100(p[kRing]) : 0.0f;
        slip_ = bend_ ? u100(p[kSlip]) : 0.0f;
        dirt_ = bend_ ? u100(p[kDirt]) : 0.0f;
        echoAmt_ = bend_ ? u100(p[kEcho]) : 0.0f;

        const float relMs = lerpf(35.0f, 260.0f, glue_);
        atkC_ = 1.0f - std::exp(-1.0f / (0.0012f * sr_));
        relC_ = 1.0f - std::exp(-1.0f / (0.001f * relMs * sr_));
        const float duckMs = lerpf(90.0f, 220.0f, 1.0f - pump_);
        duckC_ = coef(duckMs, sr_);

        const float times[4] = {19.0f, 27.0f, 33.0f, 41.0f};
        for (int i = 0; i < 4; ++i)
        {
            combSamp_[i] = clampf(times[i] * 0.001f * sr_, 2.0f, sr_ * 0.1f);
            damp_[i].setCutoff(lerpf(1800.0f, 7000.0f, room_), sr_);
        }
        echoLp_.setCutoff(3500.0f, sr_);
        const float hz = 180.0f + punch_ * 2200.0f;
        punchL_.setCutoff(hz, sr_);
        punchR_.setCutoff(hz, sr_);
        tiltL_.setCutoff(900.0f, sr_);
        tiltR_.setCutoff(900.0f, sr_);
    }

    void updateLevels(const float* p, bool snap) {
        static constexpr int levels[kParts] = {kKLevel, kSLevel, kCLevel, kHLevel, kTLevel, kYLevel};
        const float width = clampf(p[kWidth] / 55.0f, 0.0f, 1.85f);
        for (int i = 0; i < vCount; ++i) {
            const int part = partForVoice(i);
            // Every part starts centred, like a drum machine. The part's Pan
            // control (id "<part>_pan", kept for old projects) places it:
            // 0 = centre, -100/+100 = hard left/right. Width scales all pans.
            const float position = clampf(p[channelIndex(part) + PanTrim] * 0.01f, -1.0f, 1.0f);
            float left, right;
            mpc::dsp::equalPowerPan(clampf(position * width, -1.0f, 1.0f), left, right);
            const float level = u100(p[levels[part]]);
            auto& v = voices_[i];
            if (snap) { v.levelL.snap(left * level); v.levelR.snap(right * level); }
            else { v.levelL.setTarget(left * level); v.levelR.setTarget(right * level); }
        }
    }

    void push(Ev* ev, int& nEv, int sample, const Pend& q)
    {
        if (nEv >= kMaxEv) return;
        ev[nEv++] = Ev{sample, q.voice, q.vel, q.tune, q.dec, q.snap, true};
    }

    void compactPending()
    {
        int w = 0;
        for (int i = 0; i < nPend_; ++i)
            if (pend_[i].left >= 0 && w < 24) pend_[w++] = pend_[i];
        nPend_ = w;
    }

    void remember(int samplesFromNow, int voice, float vel, float tune, float dec, float snap)
    {
        if (nPend_ >= 24) return;
        pend_[nPend_++] = Pend{samplesFromNow, voice, vel, tune, dec, snap};
    }

    void scheduleSeq(Ev* ev, int& nEv, int n, const float* p, bool playing, double bpm, double ppq)
    {
        if (!(bpm > 20.0) || bpm > 400.0) bpm = 120.0;
        if (!(ppq > -1.0e8) || ppq > 1.0e8) ppq = 0.0;
        const double spqEarly = (double)sr_ * 60.0 / bpm;
        echoSamp_ = (int)clampf((float)(spqEarly * 0.5), 2.0f, sr_ * 1.9f);
        if (!(run_ && playing) || n <= 0) return;
        if (ppq * 4.0 < lastFire_ - 0.25) lastFire_ = ppq * 4.0 - 1.0;
        const double spq = (double)sr_ * 60.0 / bpm;                 // samples per quarter
        const double sp16 = spq * 0.25;
        const double t0 = ppq * 4.0;
        const double t1 = t0 + (double)n / sp16;
        const int s0 = (int)std::floor(t0) - 2;
        const int s1 = (int)std::floor(t1) + 2;
        for (int s = s0; s <= s1; ++s)
        {
            if (s < 0) continue;
            const double fire = (double)s + ((s & 1) ? (double)swing_ : 0.0);
            if (fire < t0 || fire >= t1) continue;
            if (fire <= lastFire_ + 1.0e-6) continue;
            lastFire_ = fire;
            int step = s % length_;
            if (slip_ > 0.0f)
            {
                const float u = (float)(mixh((uint32_t)s * 0x9E3779B9u) & 0xFFFFu) * (1.0f / 65535.0f);
                if (u < slip_ * 0.40f) step = (step + 1) % length_;
                else if (u > 1.0f - slip_ * 0.22f) step = (step + length_ - 1) % length_;
            }
            const bool accent = p[kAccent0 + step] >= 0.5f;
            float vel = accent ? lerpf(96.0f, 127.0f, accent_) : lerpf(78.0f, 104.0f, 1.0f - accent_ * 0.3f);
            int delay = 0;
            if (human_ > 0.004f)
            {
                const float u = (float)(mixh((uint32_t)(s * 131u + 17u)) & 1023u) * (1.0f / 1023.0f);
                delay = (int)(u * human_ * 0.016f * sr_);
            }
            int at = (int)std::lround((fire - t0) * sp16) + delay;
            static const int laneVoice[kLanes] = {vKick, vSnare, vClap, vHatC, vHatO, vTom, vCym};
            for (int lane = 0; lane < kLanes; ++lane)
            {
                if (p[stepIndex(lane, step)] < 0.5f) continue;
                if (lane == 4 && choke_ && p[stepIndex(3, step)] >= 0.5f) continue;
                if (at < n) 
                {
                    if (nEv < kMaxEv)
                        ev[nEv++] = Ev{at < 0 ? 0 : at, laneVoice[lane], vel, 0, 1, 0, true};
                }
                else remember(at - n, laneVoice[lane], vel, 0, 1, 0);
            }
        }
    }

    static void sortEv(Ev* ev, int n)
    {
        for (int i = 1; i < n; ++i)
        {
            const Ev key = ev[i];
            int j = i - 1;
            while (j >= 0 && ev[j].sample > key.sample) { ev[j + 1] = ev[j]; --j; }
            ev[j + 1] = key;
        }
    }

    void dispatch(const Ev& e, const float* p)
    {
        if (e.voice == -2)
        {
            for (auto& v : voices_) kill(v);
            return;
        }
        if (e.voice < 0 || e.voice >= vCount) return;
        if (e.voice == vHatC && choke_) kill(voices_[vHatO]);
        const float key = clampf(p[kKey], -24.0f, 24.0f);
        trigger(e.voice, e.vel, e.tune + key, e.decay, e.snap, p, true);
    }

    void trigger(int voice, float vel, float tune, float decayMul, float snapAdd, const float* p, bool allowFlam)
    {
        Voice& v = voices_[voice];
        v.active = true;
        v.svf.reset(); v.lp.reset(); v.hp.reset();
        for (int i = 0; i < 8; ++i) { v.phases[i] = 0.0f; v.incs[i] = 0.0f; }
        v.flam = 0;
        if (drift_ > 0.0f) tune += v.noise.process() * drift_ * 7.0f;
        const float sens = u100(p[kVel]);
        const float vn = clampf(vel / 127.0f, 0.0f, 1.0f);
        const float velG = (1.0f - sens) * 0.85f + sens * (0.30f + 0.70f * vn);
        static constexpr int tuneParam[] = {kKTune, kSTune, kCTune, kHTune, kHTune, kTTune, kYTune};
        const float ratio = mpc::dsp::semitonesToRatio(clampf(tune + p[tuneParam[voice]], -72.0f, 72.0f));
        decayMul = clampf(decayMul, 0.05f, 4.0f);

        float trim = 0.5f;
        switch (voice)
        {
            case vKick:  trim = 0.92f; setupKick(v, p, ratio, decayMul, snapAdd); break;
            case vSnare: trim = 0.62f; setupSnare(v, p, ratio, decayMul, snapAdd); break;
            case vClap:  trim = 0.55f; setupClap(v, p, ratio, decayMul); break;
            case vHatC:  trim = 0.50f; setupHat(v, p, ratio, decayMul, false); break;
            case vHatO:  trim = 0.46f; setupHat(v, p, ratio, decayMul, true); break;
            case vTom:   trim = 0.58f; setupTom(v, p, ratio, decayMul, snapAdd); break;
            default:     trim = 0.28f; setupCym(v, p, ratio, decayMul, snapAdd); break;
        }
        const int part = partForVoice(voice);
        const bool metallic = voice == vHatO || voice == vHatC || voice == vCym;
        const float baseHz = (metallic ? v.incs[0] : v.baseInc) * sr_;
        const float layerLength = voice == vHatC ? 0.32f : 1.0f;
        v.layers.start(p + layerIndex(part), baseHz, decayMul * layerLength, vn, sr_);
        v.channel.trigger(p + channelIndex(part));
        v.gain = velG * trim;
        if (voice == vKick) duck_ = 1.0f;

        if (allowFlam && flam_ > 0.02f && (voice == vSnare || voice == vClap))
        {
            v.flam = (int)(lerpf(0.008f, 0.032f, flam_) * sr_);
            if (v.flam < 1) v.flam = 1;
            v.flamVel = vel * 0.62f;
            v.flamTune = tune;
            v.flamDec = decayMul;
            v.flamSnap = snapAdd;
        }
    }

    void setupKick(Voice& v, const float* p, float ratio, float decayMul, float snapAdd)
    {
        const int model = (int)clampf(p[kKModel], 0.0f, 3.0f);
        static const float hz[4] = {40.0f, 53.0f, 76.0f, 46.0f};
        static const float d0[4] = {380.0f, 130.0f, 70.0f, 520.0f};
        static const float d1[4] = {1900.0f, 720.0f, 260.0f, 2600.0f};
        static const float oct[4] = {0.9f, 2.5f, 1.7f, 3.1f};
        static const float dms[4] = {80.0f, 38.0f, 22.0f, 60.0f};
        static const float clk[4] = {0.30f, 0.85f, 1.0f, 0.42f};
        static const float sub[4] = {0.62f, 0.18f, 0.05f, 0.48f};
        static const float drv[4] = {0.12f, 0.40f, 0.90f, 0.28f};
        const float dec = u100(p[kKDecay]);
        // Drop and Click reach true zero at 0 (0.3.2). The curves keep the factory
        // values where they were: Drop 72 and Click 64 sound as they did in 0.3.1.
        const float dropK = 1.25f * std::pow(u100(p[kKDrop]), 0.686f);
        v.baseInc = hz[model] * ratio / sr_;
        v.drop = oct[model] * dropK;
        v.amp = 1.0f; v.pEnv = 1.0f; v.click = 1.0f;
        v.ampC = coef(lerpf(d0[model], d1[model], dec) * decayMul, sr_);
        v.pC = coef(dms[model], sr_);
        v.clickC = coef(lerpf(4.0f, 14.0f, u100(p[kKClick])), sr_);
        v.sub = sub[model];
        v.drive = drv[model];
        v.noiseMix = clk[model] * 1.2f * std::pow(u100(p[kKClick]), 0.66f);
        v.fold = snapAdd + u100(p[kKSnap]);
        v.incs[2] = clampf(lerpf(1400.0f, 3200.0f, u100(p[kKTone])) / sr_, 0.0f, 0.45f);
        v.lp.setCutoff(lerpf(220.0f, 9000.0f, u100(p[kKTone])), sr_);
        v.nPart = 0;
    }

    void setupSnare(Voice& v, const float* p, float ratio, float decayMul, float snapAdd)
    {
        const int model = (int)clampf(p[kSModel], 0.0f, 3.0f);
        static const float hz[4] = {188.0f, 162.0f, 246.0f, 210.0f};
        static const float d0[4] = {90.0f, 140.0f, 60.0f, 180.0f};
        static const float d1[4] = {340.0f, 620.0f, 220.0f, 900.0f};
        static const float body[4] = {0.70f, 0.85f, 0.45f, 0.22f};
        const float dec = u100(p[kSDecay]);
        v.baseInc = hz[model] * ratio / sr_;
        v.incs[1] = v.baseInc * (model == 2 ? 1.73f : 1.62f);
        v.amp = body[model] * lerpf(0.45f, 1.15f, u100(p[kSBody]));
        v.ampC = coef(lerpf(d0[model], d1[model], dec) * 0.55f * decayMul, sr_);
        v.nAmp = 1.0f;
        v.nC = coef(lerpf(d0[model], d1[model] * 1.3f, dec) * decayMul, sr_);
        v.click = 1.0f;
        v.clickC = coef(lerpf(4.0f, 18.0f, u100(p[kSSnap]) + snapAdd), sr_);
        v.noiseMix = lerpf(0.35f, 1.15f, u100(p[kSNoise])) * (model == 3 ? 1.3f : 1.0f);
        v.drive = (model == 2 ? 0.55f : 0.12f) + snapAdd * 0.4f;
        v.drop = (model == 1 ? 0.25f : 0.45f);
        v.pEnv = 1.0f; v.pC = coef(40.0f, sr_);
        const float cut = lerpf(900.0f, 7000.0f, u100(p[kSTone]));
        v.svf.set(cut, model == 3 ? 0.25f : 0.42f);
        v.hp.setCutoff(180.0f, sr_);
        v.fold = u100(p[kSSnap]) + snapAdd;
    }

    void setupClap(Voice& v, const float* p, float ratio, float decayMul)
    {
        const int model = (int)clampf(p[kCModel], 0.0f, 3.0f);
        static const int bursts[4] = {3, 4, 2, 4};
        static const float gapMs[4] = {11.0f, 13.0f, 8.0f, 18.0f};
        static const float tail0[4] = {140.0f, 260.0f, 80.0f, 320.0f};
        static const float tail1[4] = {420.0f, 800.0f, 200.0f, 900.0f};
        const float spread = lerpf(0.6f, 1.6f, u100(p[kCSpread]));
        v.bursts = bursts[model];
        v.gap = (int)(gapMs[model] * spread * 0.001f * sr_);
        if (v.gap < 1) v.gap = 1;
        v.timer = 0;
        v.nAmp = 1.0f;
        v.burstC = coef(model == 2 ? 10.0f : 16.0f, sr_);
        v.tail = 0.15f;
        v.tailC = coef(lerpf(tail0[model], tail1[model], u100(p[kCTail])) * decayMul * lerpf(0.7f, 1.3f, u100(p[kCDecay])), sr_);
        v.baseInc = clampf(780.0f * ratio / sr_, 0.0f, 0.4f);
        v.svf.set(lerpf(700.0f, 3200.0f, u100(p[kCBand])) * lerpf(0.7f, 1.4f, u100(p[kCTone])) * ratio, 0.48f);
        v.amp = 1.0f; v.ampC = coef(30.0f, sr_);
        v.noiseMix = 1.0f;
    }

    void setupHat(Voice& v, const float* p, float ratio, float decayMul, bool open)
    {
        const int model = (int)clampf(p[kHModel], 0.0f, 3.0f);
        static const float ratios[6] = {1.0f, 1.47f, 1.82f, 2.51f, 2.97f, 3.55f};
        const float metal = lerpf(0.85f, 1.35f, u100(p[kHMetal]));
        const float base = (model == 1 ? 210.0f : 317.0f) * ratio * metal;
        v.nPart = (model == 3) ? 2 : 6;
        for (int i = 0; i < v.nPart; ++i)
            v.incs[i] = clampf(base * ratios[i] / sr_, 0.0f, 0.45f);
        const float chick = u100(p[kHChick]);
        const float openK = lerpf(0.45f, 1.4f, u100(p[kHOpen]));
        float ms;
        if (open) ms = lerpf(180.0f, 1500.0f, u100(p[kHDecay])) * openK;
        else ms = lerpf(18.0f, 160.0f, chick) * lerpf(0.7f, 1.5f, u100(p[kHDecay]));
        v.amp = 1.0f;
        v.ampC = coef(ms * decayMul, sr_);
        v.noiseMix = (model == 3 ? 0.95f : model == 1 ? 0.45f : 0.28f);
        v.fold = (model == 2) ? 0.85f : 0.0f;
        v.hp.setCutoff(lerpf(700.0f, 4200.0f, u100(p[kHTone])), sr_);
        v.click = 0.0f;
    }

    void setupTom(Voice& v, const float* p, float ratio, float decayMul, float snapAdd)
    {
        const int model = (int)clampf(p[kTModel], 0.0f, 3.0f);
        static const float hz[4] = {96.0f, 210.0f, 140.0f, 320.0f};
        static const float d0[4] = {160.0f, 40.0f, 220.0f, 30.0f};
        static const float d1[4] = {900.0f, 140.0f, 1100.0f, 90.0f};
        static const float drop[4] = {1.3f, 0.15f, 0.45f, 0.05f};
        const float bend = lerpf(0.4f, 1.4f, u100(p[kTBend]));
        v.baseInc = hz[model] * ratio / sr_;
        v.drop = drop[model] * bend;
        v.amp = 1.0f; v.pEnv = 1.0f;
        v.ampC = coef(lerpf(d0[model], d1[model], u100(p[kTDecay])) * decayMul, sr_);
        v.pC = coef(model == 1 ? 20.0f : 90.0f, sr_);
        v.nAmp = (model == 1 ? 0.8f : 0.45f) * lerpf(0.3f, 1.2f, u100(p[kTAttack]) + snapAdd);
        v.nC = coef(model == 1 ? 12.0f : 28.0f, sr_);
        v.click = snapAdd;
        v.lp.setCutoff(lerpf(400.0f, 6000.0f, u100(p[kTTone])), sr_);
        v.svf.set(lerpf(500.0f, 4000.0f, u100(p[kTColour])), 0.3f);
        v.incs[1] = v.baseInc * (model == 2 ? 2.3f : 1.5f);
    }

    void setupCym(Voice& v, const float* p, float ratio, float decayMul, float snapAdd)
    {
        const int model = (int)clampf(p[kYModel], 0.0f, 3.0f);
        static const float ratios[6] = {1.0f, 1.39f, 1.78f, 2.27f, 2.91f, 3.71f};
        static const float baseHz[4] = {180.0f, 240.0f, 410.0f, 200.0f};
        static const float d0[4] = {400.0f, 250.0f, 80.0f, 300.0f};
        static const float d1[4] = {2400.0f, 1400.0f, 360.0f, 1800.0f};
        const float size = lerpf(0.75f, 1.35f, u100(p[kYSize]));
        const float base = baseHz[model] * ratio / size;
        v.nPart = 6;
        for (int i = 0; i < 6; ++i) v.incs[i] = clampf(base * ratios[i] / sr_, 0.0f, 0.45f);
        float ms = lerpf(d0[model], d1[model], u100(p[kYDecay])) * decayMul;
        if (snapAdd > 0.2f) ms *= 0.45f;                 // bell variant
        v.amp = 1.0f;
        v.ampC = coef(ms, sr_);
        v.nAmp = lerpf(0.05f, 0.55f, u100(p[kYWash]));
        v.nC = coef(ms * 0.7f, sr_);
        v.click = lerpf(0.1f, 0.8f, u100(p[kYBell]) + snapAdd);
        v.clickC = coef(70.0f, sr_);
        v.hp.setCutoff(lerpf(2000.0f, 8000.0f, u100(p[kYTone])), sr_);
        v.noiseMix = 1.0f;
    }

    float tick(int voice, float wob, float ringS)
    {
        Voice& v = voices_[voice];
        if (!v.active && !v.layers.wave.active() && !v.layers.texture.active()) return 0;
        if (!v.active) return v.channel.process(v.layers.tick(0));
        float y = 0.0f;
        switch (voice)
        {
            case vKick:  y = tickKick(v, wob); break;
            case vSnare: y = tickSnare(v, ringS); break;
            case vClap:  y = tickClap(v); break;
            case vHatC:
            case vHatO:  y = tickHat(v); break;
            case vTom:   y = tickTom(v, wob); break;
            default:     y = tickCym(v); break;
        }
        return v.channel.process(v.layers.tick(v.active ? y : 0.0f));
    }

    float tickKick(Voice& v, float wob)
    {
        v.pEnv *= v.pC;
        v.amp *= v.ampC;
        v.click *= v.clickC;
        float inc = v.baseInc * (1.0f + v.drop * v.pEnv) * (1.0f + wob);
        if (inc > 0.45f) inc = 0.45f;
        if (inc < 0.0f) inc = 0.0f;
        const float body = wrap(v.phases[0], inc);
        const float sub = wrap(v.phases[1], inc * 0.5f);
        const float snap = wrap(v.phases[2], v.incs[2]);
        const float n = v.noise.process();
        float y = body * 0.82f + sub * v.sub + n * v.click * v.noiseMix + snap * v.click * v.fold * 0.35f;
        y = v.lp.process(y);
        if (v.drive > 0.02f) y = mpc::dsp::softClip(y * (1.0f + v.drive));
        y *= v.amp;
        if (v.amp < 1.0e-5f && v.click < 1.0e-4f) v.active = false;
        return y;
    }

    float tickSnare(Voice& v, float ringS)
    {
        v.amp *= v.ampC;
        v.nAmp *= v.nC;
        v.click *= v.clickC;
        v.pEnv *= v.pC;
        const float inc = v.baseInc * (1.0f + v.drop * v.pEnv);
        float body = wrap(v.phases[0], inc) * 0.75f + wrap(v.phases[1], v.incs[1]) * 0.4f;
        if (ring_ > 0.0f) body *= (1.0f - ring_ * 0.75f) + ring_ * 0.75f * ringS;
        float n = v.svf.process(v.noise.process(), mpc::dsp::SVF::Mode::Bandpass);
        n = v.hp.process(n);
        float y = body * v.amp + n * v.nAmp * v.noiseMix + v.noise.process() * v.click * v.fold * 0.5f;
        if (v.drive > 0.02f) y = mpc::dsp::fastTanh(y * (1.0f + v.drive));
        if (v.amp < 1.0e-5f && v.nAmp < 1.0e-5f) v.active = false;
        return y;
    }

    float tickClap(Voice& v)
    {
        if (v.bursts > 0)
        {
            if (v.timer <= 0) { v.nAmp = 1.0f; v.timer = v.gap; --v.bursts; }
            else --v.timer;
        }
        v.nAmp *= v.burstC;
        v.tail *= v.tailC;
        const float n = v.svf.process(v.noise.process(), mpc::dsp::SVF::Mode::Bandpass);
        const float ping = wrap(v.phases[0], v.baseInc) * v.nAmp;
        float y = n * (v.nAmp * 0.9f + v.tail * 0.75f) + ping * 0.22f;
        if (v.nAmp < 1.0e-4f && v.tail < 1.0e-4f && v.bursts == 0) v.active = false;
        return y;
    }

    float tickHat(Voice& v)
    {
        v.amp *= v.ampC;
        float m = 0.0f;
        for (int i = 0; i < v.nPart; ++i) m += wrap(v.phases[i], v.incs[i]);
        m *= 0.32f;
        if (v.fold > 0.0f)
        {
            const float x = m * (1.0f + v.fold * 2.2f);
            m = mpc::dsp::softClip(x);
        }
        m = v.hp.process(m);
        const float n = v.noise.process() * v.noiseMix;
        float y = (m + n * 0.55f) * v.amp;
        if (v.amp < 1.0e-5f) v.active = false;
        return y;
    }

    float tickTom(Voice& v, float wob)
    {
        v.amp *= v.ampC;
        v.nAmp *= v.nC;
        v.pEnv *= v.pC;
        float inc = v.baseInc * (1.0f + v.drop * v.pEnv) * (1.0f + wob);
        if (inc > 0.45f) inc = 0.45f;
        if (inc < 0.0f) inc = 0.0f;
        float y = wrap(v.phases[0], inc) * 0.9f + wrap(v.phases[1], v.incs[1]) * 0.18f;
        y += v.svf.process(v.noise.process(), mpc::dsp::SVF::Mode::Highpass) * v.nAmp;
        y = v.lp.process(y);
        y *= v.amp;
        if (v.amp < 1.0e-5f) v.active = false;
        return y;
    }

    float tickCym(Voice& v)
    {
        v.amp *= v.ampC;
        v.nAmp *= v.nC;
        v.click *= v.clickC;
        float m = 0.0f;
        for (int i = 0; i < v.nPart; ++i) m += wrap(v.phases[i], v.incs[i]);
        m *= 0.16f;
        m = v.hp.process(m);
        const float n = v.noise.process() * v.nAmp * 0.45f;
        const float bell = wrap(v.phases[6], v.incs[0] * 2.4f < 0.45f ? v.incs[0] * 2.4f : 0.4f) * v.click * 0.35f;
        float y = (m + n + bell) * v.amp;
        if (v.amp < 1.0e-5f && v.nAmp < 1.0e-5f) v.active = false;
        return y;
    }

    void renderSpan(float* left, float* right, int a, int b, const float* p)
    {
        (void)p;
        const bool doRoom = room_ > 0.004f;
        const bool doTilt = std::fabs(tilt_ - 50.0f) > 0.4f;
        const float tiltK = (tilt_ - 50.0f) / 50.0f;
        const bool doPunch = punch_ > 0.004f;
        const bool doDrive = drive_ > 0.004f;
        const bool doComp = comp_ > 0.004f;
        const bool doEcho = echoAmt_ > 0.004f;
        const bool doCrush = crush_ > 0.004f;
        const bool doDirt = dirt_ > 0.004f;
        const float ceilG = lerpf(0.97f, 0.72f, lim_);
        const int hold = 1 + (int)(crush_ * 14.0f);
        const float steps = std::ldexp(1.0f, 12 - (int)(crush_ * 8.0f));   // 12..4 bits, precomputed
        const float fbRoom = 0.22f + 0.40f * room_;
        const float send = room_ * 0.55f;

        for (int i = a; i < b; ++i)
        {
            float wob = 0.0f;
            if (wobble_ > 0.0f)
            {
                wobPh_ += 4.6f / sr_;
                if (wobPh_ >= 1.0f) wobPh_ -= 1.0f;
                wob = mpc::dsp::fastSin01(wobPh_) * wobble_ * 0.07f;
            }
            float ringS = 0.0f;
            if (ring_ > 0.0f || route_ == 1)
            {
                ringPh_ += 690.0f / sr_;
                if (ringPh_ >= 1.0f) ringPh_ -= 1.0f;
                ringS = mpc::dsp::WavetableSine::lookup(ringPh_);
            }
            if (route_ == 1) wob += lastHat_ * 0.18f;

            duck_ *= duckC_;
            const float duckG = (pump_ > 0.004f) ? (1.0f - pump_ * 0.70f * duck_) : 1.0f;

            // flam retriggers
            for (int vi = 0; vi < vCount; ++vi)
            {
                Voice& v = voices_[vi];
                if (v.flam == 1)
                {
                    v.flam = 0;
                    trigger(vi, v.flamVel, v.flamTune, v.flamDec, v.flamSnap, p, false);
                }
                else if (v.flam > 1) --v.flam;
            }

            float l = 0.0f, r = 0.0f;
            for (int vi = 0; vi < vCount; ++vi)
            {
                float y = tick(vi, wob, ringS);
                if (vi != vKick) y *= duckG;
                auto& v = voices_[vi];
                const float scaled = y * v.gain;
                l += scaled * v.levelL.process();
                r += scaled * v.levelR.process();
                if (vi == vHatC || vi == vHatO) lastHat_ = y;
            }

            if (doPunch)
            {
                const float hpL = l - punchL_.process(l);
                const float hpR = r - punchR_.process(r);
                l += hpL * punch_ * 1.15f;
                r += hpR * punch_ * 1.15f;
            }
            if (doDrive)
            {
                const float g = 1.0f + drive_ * 2.4f;
                l = mpc::dsp::fastTanh(l * g);
                r = mpc::dsp::fastTanh(r * g);
            }
            if (doComp)
            {
                const float aabs = 0.5f * (std::fabs(l) + std::fabs(r));
                const float c = (aabs > env_) ? atkC_ : relC_;
                env_ += c * (aabs - env_);
                const float thresh = lerpf(0.85f, 0.20f, comp_);
                if (env_ > thresh)
                {
                    float gr = thresh / env_;
                    gr = 1.0f - (1.0f - gr) * comp_;
                    const float make = 1.0f + comp_ * 0.45f;
                    l *= gr * make; r *= gr * make;
                }
            }

            if (doRoom)
            {
                float mono = 0.5f * (l + r);
                if (route_ == 2) mono += lastMono_ * 0.12f;
                mono = mpc::dsp::softClip(mono * 1.2f);
                float accL = 0.0f, accR = 0.0f;
                for (int c = 0; c < 4; ++c)
                {
                    float wet = comb_[c].readLinear(combSamp_[c]);
                    wet = damp_[c].process(wet);
                    comb_[c].write(mono * send + wet * fbRoom);
                    if (c & 1) accR += wet; else accL += wet;
                }
                l += accL * 0.28f; r += accR * 0.28f;
            }

            if (doTilt)
            {
                const float lpL = tiltL_.process(l);
                const float lpR = tiltR_.process(r);
                l += (l - lpL) * tiltK * 0.65f - lpL * tiltK * 0.25f;
                r += (r - lpR) * tiltK * 0.65f - lpR * tiltK * 0.25f;
            }

            if (doEcho)
            {
                float wet = echo_.readLinear((float)echoSamp_);
                wet = echoLp_.process(wet);
                const float mono = 0.5f * (l + r);
                echo_.write(mono + wet * echoAmt_ * 0.28f);
                const float m = echoAmt_ * 0.32f;
                l += wet * m; r += wet * m;
            }
            if (doCrush)
            {
                if (++crushN_ >= hold)
                {
                    crushN_ = 0;
                    crushedL_ = std::round(l * steps) / steps;
                    crushedR_ = std::round(r * steps) / steps;
                }
                const float m = crush_;
                l = l * (1.0f - m) + crushedL_ * m;
                r = r * (1.0f - m) + crushedR_ * m;
            }
            if (doDirt)
            {
                const float n = voices_[vSnare].noise.process() * dirt_ * 0.035f * (0.25f + duck_);
                l += n; r += n * 0.8f;
            }

            lastMono_ = 0.5f * (l + r);
            const float g = master_.process();
            l *= g; r *= g;
            l = mpc::dsp::fastTanh(l / ceilG) * ceilG;
            r = mpc::dsp::fastTanh(r / ceilG) * ceilG;
            left[i] = mpc::dsp::sanitize(l);
            right[i] = mpc::dsp::sanitize(r);
        }
    }
};

} // namespace gdz
