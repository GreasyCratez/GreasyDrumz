// Player's own pads ("remap like a game"): tap a sound on the PADS page, hit a pad, and the two swap.
// Works as a note-to-note translation in front of the plugin's own MIDI handling, so the engine does not change.
// Saved in the project (appended behind the plugin's own extra state) and in pads.dat in the plugin folder, so a new
// track starts with the same pads. Same behaviour as Drumz's PADS page.
//
// Audio thread: translate(), padOf(), learn(), reset() are lock-free and do no I/O. A small thread writes pads.dat.
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace gc {

class PadMap {
  public:
    static constexpr int kNone = 128;                     // no pad plays this sound

    PadMap() { clear(); }
    ~PadMap() { stop(); }
    PadMap(const PadMap&) = delete;
    PadMap& operator=(const PadMap&) = delete;

    // Constructor only. firstNote[i] = the note that plays sound i as built. folder = mpc::detail::computePluginFolder()
    // (not mpc::pluginFolder(): its static crashes at unload).
    void start(const std::string& folder, const int* firstNote, int count) {
        first_.assign(firstNote, firstNote + count);
        file_ = folder + "/pads.dat";
        read();
        stop_.store(false);
        writer_ = std::thread([this] { run(); });
    }
    void stop() {
        if (!writer_.joinable()) return;
        stop_.store(true);
        writer_.join();
        if (dirty_.exchange(false)) write();
    }

    // The note the plugin should handle when this note comes in. Use it for note on, note off and poly pressure.
    int translate(int note) const {
        note &= 127;
        const int v = map_[note].load(std::memory_order_relaxed);
        return v < 0 ? note : v;
    }
    // The pad (note) the screen names for a sound: one the player chose, else the as-built one, else kNone.
    int padOf(int sound) const {
        const int target = first_[size_t(sound)];
        for (int n = 0; n < 128; n++) if (map_[n].load(std::memory_order_relaxed) == target) return n;
        return map_[target].load(std::memory_order_relaxed) < 0 ? target : kNone;
    }
    // The player hit pad `note` while `sound` waits: that pad takes the sound, the sound's old pad takes what this one had.
    void learn(int sound, int note) {
        note &= 127;
        const int old = padOf(sound), other = translate(note), target = first_[size_t(sound)];
        if (old == note) return;
        put(note, target);
        if (old < kNone) put(old, other);
        dirty_.store(true, std::memory_order_release);
    }
    void reset() { clear(); dirty_.store(true, std::memory_order_release); }
    void clear() { for (auto& m : map_) m.store(-1, std::memory_order_relaxed); }

    // saveExtraState: call AFTER the plugin has written its own part.
    void save(std::vector<uint8_t>& out) const {
        out.insert(out.end(), {'P', 'A', 'D', 'M'});
        for (auto& m : map_) out.push_back(uint8_t(int8_t(m.load(std::memory_order_relaxed))));
    }
    // loadExtraState: call FIRST; returns how many bytes are the plugin's own (all of them for an older project).
    size_t load(const uint8_t* data, size_t size) {
        if (size < 132 || std::memcmp(data + size - 132, "PADM", 4) != 0) return size;
        set(data + size - 128);
        return size - 132;
    }

  private:
    void put(int note, int target) { map_[note].store(int16_t(target == note ? -1 : target), std::memory_order_relaxed); }
    void set(const uint8_t* b) {
        for (int n = 0; n < 128; n++) {
            const int v = int8_t(b[n]);
            map_[n].store(int16_t(v >= 0 ? v : -1), std::memory_order_relaxed);
        }
    }
    void read() {
        if (FILE* f = std::fopen(file_.c_str(), "rb")) {
            uint8_t b[129];
            if (std::fread(b, 1, sizeof b, f) == 128) set(b);
            std::fclose(f);
        }
    }
    void write() {
        uint8_t b[128];
        for (int n = 0; n < 128; n++) b[n] = uint8_t(int8_t(map_[n].load(std::memory_order_relaxed)));
        const std::string tmp = file_ + ".tmp";
        FILE* f = std::fopen(tmp.c_str(), "wb");
        if (!f) return;                                   // a read-only drive: the project still has it
        const bool ok = std::fwrite(b, 1, sizeof b, f) == sizeof b;
        if (std::fclose(f) || !ok) { std::remove(tmp.c_str()); return; }
#if defined(_WIN32)
        std::remove(file_.c_str());
#endif
        std::rename(tmp.c_str(), file_.c_str());
    }
    void run() {
        while (!stop_.load()) {
            if (dirty_.exchange(false, std::memory_order_acq_rel)) write();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    std::atomic<int16_t> map_[128];                       // -1 = as built
    std::atomic<bool> dirty_{false}, stop_{false};
    std::vector<int> first_;
    std::string file_;
    std::thread writer_;
};

}  // namespace gc
