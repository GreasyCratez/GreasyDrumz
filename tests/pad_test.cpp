// pad_test.cpp - the PADS page: swap, Reset All, state round trip, old state, pads.dat. Exit 0 = pass.
// Run with MPC_PLUGIN_FOLDER set to a scratch folder (tools/run_tests.py does).
//
// SPDX-License-Identifier: MIT
#include "GreasyDrumz.cpp"

#include <cstdlib>
#include <string>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { ++fails; std::printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : 0; }

struct Unit
{
    AEffect* e = VSTPluginMain(host);
    GreasyDrumz* p = static_cast<GreasyDrumz*>(static_cast<mpc::Plugin*>(e->object));
    std::vector<float> l = std::vector<float>(512), r = l;
    Unit() { op(effOpen); e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100.0f); op(effSetBlockSize, 512); op(effMainsChanged, 1); run(); }
    ~Unit() { op(effClose); }
    VstIntPtr op(VstInt32 o, VstIntPtr v = 0, void* ptr = nullptr) { return e->dispatcher(e, o, 0, v, ptr, 0.0f); }
    void run(int note = -1)
    {
        VstMidiEvent m {};
        VstEvents ev {};
        if (note >= 0)
        {
            m.type = kVstMidiType; m.byteSize = sizeof m;
            m.midiData[0] = char(0x90); m.midiData[1] = char(note); m.midiData[2] = 100;
            ev.numEvents = 1; ev.events[0] = reinterpret_cast<VstEvent*>(&m);
            op(effProcessEvents, 0, &ev);
        }
        float* out[2] = { l.data(), r.data() };
        e->processReplacing(e, nullptr, out, 512);
    }
    // the first blocks of a hit (noise is not reseeded by reset(), so compare fresh units)
    std::vector<float> sound(int note)
    {
        run(note);
        std::vector<float> s = l;
        for (int i = 0; i < 3; ++i) { run(); s.insert(s.end(), l.begin(), l.end()); }
        return s;
    }
    int pad(int s) const { return int(std::lround(p->get(GreasyDrumz::kPad0 + s))); }
    int learn() const { return int(std::lround(p->get(GreasyDrumz::kLearn))); }
    void arm(int v) { p->set(GreasyDrumz::kLearn, float(v)); run(); }
    std::vector<uint8_t> save() { uint8_t* d = nullptr; const VstIntPtr n = op(effGetChunk, 0, &d); return { d, d + n }; }
    void load(std::vector<uint8_t> c) { op(effSetChunk, VstIntPtr(c.size()), c.data()); run(); }
};

static std::vector<float> fresh(int note, const std::vector<uint8_t>* chunk = nullptr);

// What 0.3.3 wrote: the first 294 parameters and no extra state.
static std::vector<uint8_t> oldChunk(const std::vector<uint8_t>& now)
{
    size_t pos = 12;
    for (int i = 0; i < gdz::kNumParams; ++i) pos += 1 + now[pos] + 8;
    std::vector<uint8_t> c(now.begin(), now.begin() + long(pos));
    c[8] = uint8_t(gdz::kNumParams & 255); c[9] = uint8_t(gdz::kNumParams >> 8);
    c.insert(c.end(), 4, 0);
    return c;
}

static std::vector<float> fresh(int note, const std::vector<uint8_t>* chunk)
{
    Unit u;
    u.p->set(gdz::kRun, 0.0f); u.p->set(gdz::kHuman, 0.0f); u.p->set(gdz::kDrift, 0.0f); u.p->set(gdz::kRoom, 0.0f);
    std::vector<uint8_t> c = chunk ? *chunk : u.save();
    u.load(c);
    return u.sound(note);
}

int main()
{
    const std::string file = std::string(std::getenv("MPC_PLUGIN_FOLDER")) + "/pads.dat";
    std::remove(file.c_str());
    std::vector<uint8_t> kept;
    {
        Unit u;
        u.p->set(gdz::kRun, 0.0f); u.p->set(gdz::kHuman, 0.0f); u.p->set(gdz::kDrift, 0.0f); u.p->set(gdz::kRoom, 0.0f);
        for (int s = 0; s < 12; ++s) CHECK(u.pad(s) == 36 + s);
        const auto built = u.save();
        const auto kick = fresh(36, &built), snare = fresh(38, &built);
        CHECK(kick != snare);
        u.arm(1); u.run(38);                                   // Kick waits; hit A03
        CHECK(u.learn() == 0);
        CHECK(u.pad(0) == 38 && u.pad(2) == 36);
        const auto swapped = u.save();                         // same sound settings as `built`
        CHECK(fresh(38, &swapped) == kick && fresh(36, &swapped) == snare);
        u.op(effSetProgram, 3); u.run();
        CHECK(u.pad(0) == 38 && u.pad(2) == 36);               // a program keeps the pads
        kept = u.save();
        u.arm(13);                                             // Reset All
        CHECK(u.learn() == 0 && u.pad(0) == 36 && u.pad(2) == 38);
        u.load(kept);
        CHECK(u.pad(0) == 38 && u.pad(2) == 36);
        u.load(oldChunk(kept));
        CHECK(u.pad(0) == 36 && u.pad(2) == 38 && u.learn() == 0);
        u.arm(1);
        for (int i = 0; i < 900; ++i) u.run();                 // over 10 s
        CHECK(u.learn() == 0);
        u.run(38); CHECK(u.pad(0) == 36);
        u.arm(3); u.run(48);                                   // Snare onto A13, a repeat of the kick
        CHECK(u.pad(2) == 48 && u.pad(0) == 36);
        u.load(kept); u.arm(13); u.arm(1); u.run(38);
    }
    { Unit u; CHECK(u.pad(0) == 38 && u.pad(2) == 36); }       // pads.dat: a new track starts the same
    std::remove(file.c_str());
    if (fails) { std::printf("%d FAILED\n", fails); return 1; }
    std::printf("pads ok\n");
    return 0;
}
