//
//  VecLPG.hpp
//
//  Created by Dale Johnson on 6/12/2019.
//  Copyright © 2019 Dale Johnson. All rights reserved.
//

#pragma once

#include <valley/simd/Simd.hpp>
#include <valley/dsp/modulation/VecAREnvelope.hpp>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>

/** A vectorised lowpass gate with simple AR envelope generator.
*/
class VecLPG {
public:
    valley::simd::Float4 env;
    valley::simd::Float4 attack, decay;
    valley::simd::Float4 cutoff, maxCutoff;
    valley::simd::Float4 filterSwitch;
    valley::simd::Float4 vca, filter, output;
    VecOnePoleLPFilter lpf1, lpf2;

    enum Modes {
        BYPASS_MODE = 0,
        VCA_MODE,
        FILTER_MODE,
        BOTH_MODE
    };
    Modes mode;

    VecLPG() {
        zeros = valley::simd::Float4(0.f);
        ones = valley::simd::Float4(1.f);
        halfs = valley::simd::Float4(0.5f);
        quarters = valley::simd::Float4(0.25f);
        scale = valley::simd::Float4(0.75f);
        longOffset = valley::simd::Float4(0.25f);
        offset = zeros;
        env = zeros;
        attack = zeros;
        filterSwitch = zeros;
        vca = zeros;
        filter = zeros;
        output = zeros;
        maxCutoff = valley::simd::Float4(22050.f);
        cutoff = maxCutoff;
        setDecay(ones, false);
        mode = BYPASS_MODE;
    }

    valley::simd::Float4 process(const valley::simd::Float4& x, const valley::simd::Float4& trigger) {
        env = envelope.process(trigger);
        vca = x * env;
        cutoff = ((env * env) * env) * maxCutoff;
        lpf1.setCutoffFreqAlt(cutoff * valley::simd::Float4(0.5f));
        lpf2.a = lpf1.a;
        lpf2.b = lpf1.b;
        filter = lpf2.process(lpf1.process(x));

        output = x;
        switch (mode) {
            case BYPASS_MODE : break;
            case VCA_MODE : output = vca; break;
            case FILTER_MODE : output = filter; break;
            case BOTH_MODE : output = env * filter; break;
        }

        return output;
    }

    void clear() {
        env = zeros;
    }

    void setAttack(const valley::simd::Float4& newAttack, bool longScale) {
        offset = longScale ? longOffset : zeros;
        valley::simd::Float4 x = valley::simd::clamp(newAttack, zeros, ones) * (scale + offset);
        x = valley::simd::Float4(0.62f) - valley::simd::Float4(0.62f) * x;
        attack = x * x;
        attack = attack * x;
        attack = attack * x;
        attack = attack * x;
        attack = attack * x;
        attack = valley::simd::Float4(0.99999f) - attack;
        envelope.riseRate = attack;
    }

    void setDecay(const valley::simd::Float4& newDecay, bool longScale) {
        offset = longScale ? longOffset : zeros;
        valley::simd::Float4 x = valley::simd::clamp(newDecay, zeros, ones) * (scale + offset);
        x = valley::simd::Float4(0.4f) - valley::simd::Float4(0.4f) * x;
        decay = x * x;
        decay = decay * x;
        decay = decay * x;
        decay = decay * x;
        decay = decay * x;
        decay = valley::simd::Float4(0.999995f) - decay;
        envelope.fallRate = decay;
    }

    void setSampleRate(float newSampleRate) {
        lpf1.setSampleRate(newSampleRate);
        lpf2.setSampleRate(newSampleRate);
        envelope.setTimeScale(valley::simd::Float4(newSampleRate) / valley::simd::Float4(44100.f));
    }

    void setTriggerMode(bool triggerMode) {
        envelope.inOneShotMode = triggerMode;
    }

private:
    valley::simd::Float4 zeros, ones, halfs, quarters;
    valley::simd::Float4 scale, offset, longOffset;
    VecAREnvelope envelope;
};
