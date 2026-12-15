// dsp_test.cpp - GreasyDrumz engine checks. Exit 0 = pass.
//
// SPDX-License-Identifier: MIT

#include "drum_engine.h"
#include "drum_programs.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace gdz;

static int gFails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++gFails; std::printf("FAIL %s:%d  ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const float SR = 44100.0f;

static void render(Engine& e, const float* p, int n, float* L, float* R, bool playing, double ppq, int note, int vel, int at)
{
    int smp = at, nt = note, vl = vel;
    const int nMidi = (note >= 0) ? 1 : 0;
    e.process(L, R, n, p, &smp, &nt, &vl, nMidi, playing, 120.0, ppq);
}

static float peak(const float* x, int n)
{
    float m = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        CHECK(std::isfinite(x[i]), "non-finite sample");
        const float a = std::fabs(x[i]);
        if (a > m) m = a;
    }
    return m;
}

static float energy(const float* x, int a, int b)
{
    double s = 0.0;
    if (a < 0) a = 0;
    for (int i = a; i < b; ++i) s += (double)x[i] * (double)x[i];
    return (float)s;
}

static void lowHigh(const float* x, int n, float& low, float& high)
{
    // One-pole split, cheap and good enough to tell a kick from a hat.
    float lp = 0.0f;
    const float c = 1.0f - std::exp(-2.0f * 3.14159265f * 180.0f / SR);
    double lo = 0, hi = 0;
    for (int i = 0; i < n; ++i)
    {
        lp += c * (x[i] - lp);
        const float h = x[i] - lp;
        lo += (double)lp * lp;
        hi += (double)h * h;
    }
    low = (float)lo; high = (float)hi;
}

// A fresh engine per render keeps the noise seed identical across comparisons.
static std::vector<float> isolatedHit(const float* p, int note) {
    Engine engine;
    engine.prepare(SR);
    engine.reset(p);
    std::vector<float> left(22050), right(left.size());
    render(engine, p, (int)left.size(), left.data(), right.data(), false, 0, note, 112, 0);
    return left;
}

static void testEditing() {
    static const int notes[kParts] = {36,38,40,41,45,47};
    static const int tunes[kParts] = {kKTune,kSTune,kCTune,kHTune,kTTune,kYTune};
    const float extremes[kLayerControls] = {100,-24,0,12,100,0,0,5};
    for (int part = 0; part < kParts; ++part) {
        float kit[kNumParams];
        writeProgram(14,kit);
        kit[kRoom] = kit[kFlam] = kit[kDrift] = 0;
        const auto reference = isolatedHit(kit,notes[part]);
        const int other = notes[(part+1)%kParts];
        const auto untouched = isolatedHit(kit,other);
        for (int j = 0; j < kLayerControls; ++j) {
            float& setting = kit[layerIndex(part)+j];
            const float start = setting;
            setting = extremes[j];
            const auto changed = isolatedHit(kit,notes[part]);
            double residual = 0;
            for (size_t i = 0; i < changed.size(); ++i) {
                const double delta = changed[i]-reference[i];
                residual += delta*delta;
            }
            CHECK(residual > 0.0001, "part %d layer control %d inaudible (%f)",part,j,residual);
            CHECK(isolatedHit(kit,other) == untouched, "part %d control %d changes another voice",part,j);
            setting = start;
        }
        writeProgram(0,kit);
        const auto dry = isolatedHit(kit,notes[part]);
        kit[tunes[part]] += 12;
        CHECK(dry != isolatedHit(kit,notes[part]), "part %d tune disconnected",part);
    }
    float kit[kNumParams];
    writeProgram(0,kit);
    kit[kRoom] = kit[kFlam] = 0;
    Engine e;
    e.prepare(SR);
    e.reset(kit);
    const int n = (int)SR*2;
    std::vector<float> left(n),right(n);
    render(e,kit,n,left.data(),right.data(),false,0,40,112,0);
    CHECK(!e.voices_[vClap].active && energy(left.data(),n-512,n)<1e-10,
          "clap burst train failed to release");

    // With maximum Human the downbeat crosses a block edge. It must fire just once.
    writeProgram(0,kit);
    kit[kHuman]=100;
    kit[kFlam]=kit[kRoom]=kit[kDrift]=0;
    Engine whole,split;
    whole.prepare(SR); split.prepare(SR);
    whole.reset(kit); split.reset(kit);
    const int span = 5000;
    std::vector<float> ref(span), rightRef(span), blocks(span), rightBlocks(span);
    whole.process(ref.data(),rightRef.data(),span,kit,nullptr,nullptr,nullptr,0,true,120,0);
    for (int at=0; at<span; at+=32) {
        const int count = std::min(32,span-at);
        split.process(blocks.data()+at,rightBlocks.data()+at,count,kit,nullptr,nullptr,nullptr,0,true,120,2.0*at/SR);
    }
    CHECK(ref == blocks && rightRef == rightBlocks, "delayed downbeat depends on block size");
}

static void testVoiceChannels() {
    static constexpr int notes[] = {36,38,40,41,43,45,47};
    for (int voice=0; voice<vCount; ++voice) {
        const int part=partForVoice(voice);
        float p[kNumParams];
        writeProgram(14,p);
        p[kRoom]=p[kDrift]=p[kFlam]=0;
        float* c=p+channelIndex(part);
        const auto dry=isolatedHit(p,notes[voice]);
        const int other=voice==vKick ? 38 : 36;
        const auto neighbour=isolatedHit(p,other);
        c[Cutoff]=560; c[Resonance]=35;
        CHECK(dry==isolatedHit(p,notes[voice]),"bypassed filter changed part %d",part);
        auto previous=dry;
        for (int mode=1; mode<=3; ++mode) {
            c[FilterMode]=(float)mode;
            auto current=isolatedHit(p,notes[voice]);
            CHECK(current!=previous && current!=dry,"filter mode %d on lane %d",mode,voice);
            previous=current;
        }
        c[Resonance]=86;
        CHECK(previous!=isolatedHit(p,notes[voice]),"resonance disconnected on %d",voice);
        c[AttackGain]=8; c[SustainGain]=-6; c[Window]=15; c[PanTrim]=70;
        CHECK(neighbour==isolatedHit(p,other),"voice channel edits leaked from %d",voice);
    }

    // The onset and steady-state gain should be independently adjustable.
    DrumChannel channel;
    channel.prepare(SR);
    float controls[kChannelControls]{};
    controls[AttackGain]=6; controls[SustainGain]=-6; controls[Window]=20;
    channel.trigger(controls);
    CHECK(channel.process(0.25f)>0.47f,"shaper failed to boost the onset");
    float tail=0;
    for (int i=0; i<10000; ++i) tail=channel.process(0.25f);
    CHECK(tail>0.124f && tail<0.127f,"shaper sustain gain %f",tail);

    // Move a fader on a long isolated layer while its note is already ringing.
    float p[kNumParams];
    writeProgram(0,p);
    p[kRoom]=p[kFlam]=p[kDrift]=p[kRun]=0;
    p[layerIndex(0)+WaveMix]=100;
    p[layerIndex(0)+WaveDecay]=2400;
    Engine e;
    e.prepare(SR); e.reset(p);
    std::vector<float> left(4096),right(4096);
    render(e,p,256,left.data(),right.data(),false,0,36,112,0);
    p[kKLevel]=0;
    e.process(left.data(),right.data(),4096,p,nullptr,nullptr,nullptr,0,false,120,0);
    CHECK(energy(left.data(),0,64)>0.001f,"fader cut abruptly");
    CHECK(energy(left.data(),3500,4096)<1e-9f,"fader failed to mute ringing hit");
    p[kKLevel]=100;
    e.process(left.data(),right.data(),4096,p,nullptr,nullptr,nullptr,0,false,120,0);
    CHECK(energy(left.data(),800,1600)>0.01f,"fader failed to restore the same hit");
}

int main()
{
    testEditing();
    testVoiceChannels();
    for (int i = 0; i < kNumPrograms; ++i)
    {
        const Prog& g = programDef(i);
        for (int r = 0; r < 8; ++r)
            CHECK(std::strlen(g.row[r]) == 16, "program %s row %d is %d chars", g.name, r, (int)std::strlen(g.row[r]));
    }

    float kit[kNumParams];
    writeProgram(0, kit);
    kit[kHuman] = 0.0f;
    kit[kFlam] = 0.0f;
    kit[kDrift] = 0.0f;
    kit[kRun] = 0.0f;

    Engine e;
    e.prepare(SR);

    const int N = (int)SR;
    std::vector<float> L(N), R(N);

    e.reset(kit);
    render(e, kit, N, L.data(), R.data(), false, 0.0, 36, 110, 0);
    const float pk = peak(L.data(), N);
    float lo, hi;
    lowHigh(L.data(), 8000, lo, hi);
    CHECK(pk > 0.05f && pk < 0.95f, "kick peak %f", pk);
    CHECK(lo > hi * 1.5f, "kick should be mostly low (low %f high %f)", lo, hi);
    CHECK(std::fabs(peak(L.data(), N) - peak(R.data(), N)) < 0.15f, "kick is hard to one side");

    e.reset(kit);
    render(e, kit, N, L.data(), R.data(), false, 0.0, 38, 110, 0);   // D = snare
    const float sn = peak(L.data(), N);
    lowHigh(L.data(), 4000, lo, hi);
    CHECK(sn > 0.04f && sn < 0.95f, "snare peak %f", sn);
    CHECK(hi > lo * 0.4f, "snare should have noise (low %f high %f)", lo, hi);

    e.reset(kit);
    render(e, kit, N, L.data(), R.data(), false, 0.0, 41, 100, 0);   // F = closed hat
    const float closedTail = energy(L.data(), (int)(0.25f * SR), (int)(0.45f * SR));
    e.reset(kit);
    render(e, kit, N, L.data(), R.data(), false, 0.0, 43, 100, 0);   // G = open hat
    const float openTail = energy(L.data(), (int)(0.25f * SR), (int)(0.45f * SR));
    CHECK(openTail > closedTail * 3.0f, "open hat tail %f should outlast closed %f", openTail, closedTail);
    CHECK(peak(L.data(), N) > 0.02f, "open hat silent");

    // Choke: open, then closed 30 ms later. The open tail should collapse.
    e.reset(kit);
    {
        int smp[2] = {0, (int)(0.03f * SR)};
        int nt[2] = {43, 41};
        int vl[2] = {110, 110};
        e.process(L.data(), R.data(), N, kit, smp, nt, vl, 2, false, 120.0, 0.0);
    }
    const float choked = energy(L.data(), (int)(0.12f * SR), (int)(0.35f * SR));
    CHECK(choked < openTail * 0.35f, "choke didn't cut the open hat (%f vs %f)", choked, openTail);

    // Pattern: Crate kicks on steps 0 and 4. Human and flam off, run on.
    kit[kRun] = 1.0f;
    e.reset(kit);
    const int longN = (int)(0.6f * SR);
    L.assign(longN, 0.0f); R.assign(longN, 0.0f);
    e.process(L.data(), R.data(), longN, kit, nullptr, nullptr, nullptr, 0, true, 120.0, 0.0);
    const float step = SR * 0.125f;   // 16th at 120
    const float e0 = energy(L.data(), 0, 400);
    const float e4 = energy(L.data(), (int)(4 * step), (int)(4 * step) + 400);
    const float gap = energy(L.data(), (int)(1.5f * step), (int)(1.5f * step) + 400);
    CHECK(e0 > 1.0e-4f, "step 0 didn't fire (%f)", e0);
    CHECK(e4 > 1.0e-4f, "step 4 didn't fire (%f)", e4);
    CHECK(gap * 8.0f < e0, "a rest still had a hit (gap %f downbeat %f)", gap, e0);
    CHECK(peak(L.data(), longN) < 0.95f, "pattern peak %f", peak(L.data(), longN));

    // Bend off is bit-identical even with the bend knobs up and Route on Feed.
    auto renderBend = [&](float bend, float knob, int route, std::vector<float>& oL) {
        float q[kNumParams];
        writeProgram(0, q);
        q[kHuman] = 0; q[kDrift] = 0; q[kFlam] = 0; q[kRun] = 1;
        q[kBend] = bend;
        q[kWobble] = q[kCrush] = q[kRing] = q[kSlip] = q[kDirt] = q[kEcho] = knob;
        q[kRoute] = (float)route;
        Engine b;
        b.prepare(SR);
        b.reset(q);
        oL.assign(longN, 0.0f);
        std::vector<float> oR(longN, 0.0f);
        b.process(oL.data(), oR.data(), longN, q, nullptr, nullptr, nullptr, 0, true, 120.0, 0.0);
    };
    std::vector<float> a, b, c;
    renderBend(0, 0, 0, a);
    renderBend(0, 100, 2, b);
    int differ = 0;
    for (int i = 0; i < longN; ++i) if (a[i] != b[i]) ++differ;
    CHECK(differ == 0, "Bend off changed %d samples", differ);
    renderBend(1, 80, 1, c);
    int changed = 0;
    for (int i = 0; i < longN; ++i) if (a[i] != c[i]) ++changed;
    CHECK(changed > 100, "Bend on with the knobs up should move the sound (%d)", changed);

    // Every factory program stays finite, in range, and not silent while the clock runs.
    for (int i = 0; i < kNumPrograms; ++i)
    {
        float q[kNumParams];
        writeProgram(i, q);
        Engine p;
        p.prepare(SR);
        p.reset(q);
        std::vector<float> oL(longN), oR(longN);
        p.process(oL.data(), oR.data(), longN, q, nullptr, nullptr, nullptr, 0, true, 120.0, 0.0);
        const float pkL = peak(oL.data(), longN);
        const float pkR = peak(oR.data(), longN);
        CHECK(pkL > 0.02f && pkR > 0.02f, "%s silent L %f R %f", programDef(i).name, pkL, pkR);
        CHECK(pkL < 0.95f && pkR < 0.95f, "%s peak L %f R %f", programDef(i).name, pkL, pkR);
        const float side = std::fabs(pkL - pkR);
        CHECK(side < 0.55f, "%s one-sided L %f R %f", programDef(i).name, pkL, pkR);
    }

    // Stress: random but finite parameters, several blocks.
    Engine s;
    s.prepare(SR);
    float q[kNumParams];
    writeProgram(0, q);
    s.reset(q);
    uint32_t rng = 0x12345678u;
    std::vector<float> oL(512), oR(512);
    for (int block = 0; block < 80; ++block)
    {
        for (int i = 0; i < kNumParams; ++i)
        {
            rng = rng * 1664525u + 1013904223u;
            q[i] = (float)(rng % 200) - 40.0f;
        }
        int smp = (int)(rng % 500), nt = 24 + (int)(rng % 80), vl = (int)(rng % 128);
        s.process(oL.data(), oR.data(), 512, q, &smp, &nt, &vl, 1, true, 80.0 + (rng % 200), (double)block * 0.1);
        CHECK(peak(oL.data(), 512) < 1.05f, "stress peak %f", peak(oL.data(), 512));
    }

    if (gFails)
    {
        std::printf("%d FAILED\n", gFails);
        return 1;
    }
    std::printf("ok\n");
    return 0;
}
