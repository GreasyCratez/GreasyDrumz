// SPDX-License-Identifier: MIT
// Two auxiliary generators per hit. The source weights are fixed at note-on.
#pragma once

#include "drum_params.h"
#include "dsp/noise.h"
#include "dsp/onepole.h"
#include "dsp/oscillator.h"

#include <algorithm>
#include <cmath>

namespace gdz {

struct DrumLayers {
    struct Decay {
        float gain = 0, multiplier = 0;
        void start(float level, float milliseconds, float sr) {
            gain = level;
            multiplier = std::exp(-6.907755f / (0.001f * milliseconds * sr));
        }
        bool active() const { return gain > 0.00001f; }
    };
    Decay wave, texture;
    mpc::dsp::WavetableSine carrier, modulator, plate, strike;
    mpc::dsp::OnePoleHP noiseHp;
    mpc::dsp::OnePoleLP noiseLp;
    mpc::dsp::WhiteNoise noise;
    float body = 1, index = 0, modEnv = 0, modDecay = 0, alloy = 0;

    void prepare(float sr, int lane) {
        carrier.setSampleRate(sr);
        modulator.setSampleRate(sr);
        plate.setSampleRate(sr);
        strike.setSampleRate(sr);
        noise.reseed(0x9E3779B9u * (lane + 1u));
    }

    void start(const float* controls, float hz, float decayScale, float velocity, float sr) {
        auto unit = [&](int i) { return std::clamp(controls[i] * 0.01f, 0.0f, 1.0f); };
        const float w = unit(WaveMix), t = unit(TextureMix);
        // Either generator can be soloed. At full levels the two share the headroom.
        const float sum = std::max(1.0f, w + t);
        body = std::max(0.0f, 1.0f - w - t);
        wave.gain = texture.gain = 0;
        if (w > 0) {
            const float pitch = std::clamp(controls[WavePitch], -24.0f, 24.0f);
            const float freq = hz * mpc::dsp::semitonesToRatio(pitch);
            const float shape = unit(WaveShape);
            carrier.setFrequency(freq);
            modulator.setFrequency(freq * (1.0f + 2.51f * shape));
            carrier.resetPhase();
            modulator.resetPhase();
            index = shape * shape * (0.35f + velocity * 0.55f);
            modEnv = 1;
            const float ms = std::clamp(controls[WaveDecay], 12.0f, 2400.0f) * decayScale;
            wave.start(w / sum, ms, sr);
            modDecay = std::exp(-3.0f / (ms * 0.001f * sr));
        }
        if (t > 0) {
            const float colour = unit(TextureColour);
            const float centre = std::min(340.0f * std::exp2(5.0f * colour), sr * 0.44f);
            noiseHp.setCutoff(centre * 0.48f, sr);
            noiseLp.setCutoff(centre, sr);
            noiseHp.reset();
            noiseLp.reset();
            plate.setFrequency(std::min(sr * 0.42f, (180.0f + hz) * (0.5f + 5.0f * colour)));
            strike.setFrequency(std::min(sr * 0.45f, (180.0f + hz) * (1.41f + 7.2f * colour)));
            plate.resetPhase();
            strike.resetPhase();
            alloy = unit(TextureAlloy);
            const float ms = std::clamp(controls[TextureDecay], 5.0f, 1800.0f) * decayScale;
            texture.start(t / sum, ms, sr);
        }
    }

    float tick(float model) {
        float y = body * model;
        if (wave.active()) {
            y += carrier.process(modulator.process() * index * modEnv) * wave.gain;
            wave.gain *= wave.multiplier;
            modEnv *= modDecay;
        }
        if (texture.active()) {
            const float sand = noiseLp.process(noiseHp.process(noise.process())) * 2.2f;
            const float metal = plate.process(strike.process() * 0.78f);
            y += (sand + (metal - sand) * alloy) * texture.gain;
            texture.gain *= texture.multiplier;
        }
        return y;
    }
};

} // namespace gdz
