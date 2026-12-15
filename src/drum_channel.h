// SPDX-License-Identifier: MIT
// Per-hit processing, after the model, FM and grain generators have been mixed.
#pragma once

#include "drum_params.h"
#include "dsp/math.h"
#include "dsp/svf.h"
#include <algorithm>
#include <cmath>

namespace gdz {
class DrumChannel {
public:
    void prepare(float sampleRate) {
        sr_ = sampleRate;
        filter_.setSampleRate(sr_);
        fastAttack_ = coefficient(0.6f);
        release_ = coefficient(28.0f);
    }

    void trigger(const float* settings) {
        filter_.reset();
        mode_ = std::clamp(static_cast<int>(settings[FilterMode]), 0, 3);
        if (mode_ != 0)
            filter_.set(settings[Cutoff], std::clamp(settings[Resonance] * 0.008f, 0.0f, 0.80f));
        fast_ = slow_ = 0;
        shape_ = settings[AttackGain] != 0 || settings[SustainGain] != 0;
        if (shape_) {
            attack_ = mpc::dsp::dbToGain(std::clamp(settings[AttackGain], -12.0f, 12.0f));
            sustain_ = mpc::dsp::dbToGain(std::clamp(settings[SustainGain], -12.0f, 12.0f));
            slowAttack_ = coefficient(std::clamp(settings[Window], 4.0f, 90.0f));
        }
    }

    float process(float sample) {
        if (mode_ != 0)
            sample = filter_.process(sample, mode_ - 1); // Off, LP, BP, HP
        if (!shape_) return sample;
        const float rectified = std::fabs(sample);
        fast_ += (rectified > fast_ ? fastAttack_ : release_) * (rectified - fast_);
        slow_ += (fast_ > slow_ ? slowAttack_ : release_) * (fast_ - slow_);
        // Only a rising envelope contributes to the attack gain. Settled tones and
        // decaying tails follow the sustain gain, independent of the hit's velocity.
        const float onset = std::clamp((fast_ - slow_) / (fast_ + 1.0e-7f), 0.0f, 1.0f);
        return sample * (sustain_ + onset * (attack_ - sustain_));
    }

private:
    float coefficient(float ms) const { return 1.0f - std::exp(-1000.0f / (ms * sr_)); }
    mpc::dsp::SVF filter_;
    float sr_ = 44100, fastAttack_ = 0, slowAttack_ = 0, release_ = 0;
    float fast_ = 0, slow_ = 0, attack_ = 1, sustain_ = 1;
    int mode_ = 0;
    bool shape_ = false;
};
} // namespace gdz
