//
// VecLoopingADSR.cpp
// Author: Dale Johnson
//
// Copyright (c) 2020 Dale Johnson, Valley Audio
// Licensed under GPLv3
//

#include <valley/dsp/modulation/VecLoopingADSR.hpp>
#include <valley/simd/SimdUtilities.hpp>
#include <valley/utilities/Utilities.hpp>

void VecLoopingADSR::process(const valley::simd::Float4& gate, const valley::simd::Float4& trigger) {
    using valley::simd::Float4;
    using valley::simd::Mask4;
    using valley::simd::select;

    const Float4 ones(1.f);

    // Gate and Looping
    prevGated = gated;
    gated = gate >= ones;
    if (looping) {
        gated = (prevGated | latched) | gated;
        attacking = sustaining | attacking;
    }

    // Retrigger
    prevTriggered = triggered;
    triggered = trigger >= ones;
    latched = ((~prevTriggered) & triggered) | latched;
    latched = (~gated) & latched;
    attacking = triggered | attacking;

    // Get target and lambda for exponential decay
    const Float4 attackTarget(1.2f);
    Float4 target = select(gated, select(attacking, attackTarget, sustain), select(latched, attackTarget, Float4::zero()));
    Float4 lambda = select(gated | latched, select(attacking, attackLambda, decayLambda), releaseLambda);

    // Adjust env
    env += (target - env) * lambda * sampleTime;

    // Turn off attacking state if envelope is HIGH
    const Mask4 envHigh = env >= ones;
    attacking = (~envHigh) & attacking;
    latched = (~envHigh) & latched;

    // Turn on attacking state if gate is LOW
    attacking = attacking | (~gated);

    sustaining = (sustain <= env) & (env < sustain + EPSILON);
}

void VecLoopingADSR::setTimeScale(float timeScale) {
    timeScale = clip(timeScale, 0.f, 10.f);
    minTimeScaled = MIN_TIME * timeScale;
    maxTimeScaled = MAX_TIME * timeScale;
    lamdaBase = maxTimeScaled / minTimeScaled;
}

void VecLoopingADSR::setSampleRate(float newSampleRate) {
    sampleTime = 1.f / newSampleRate;
}

void VecLoopingADSR::setADSR(const valley::simd::Float4& attack, const valley::simd::Float4& decay,
                             const valley::simd::Float4& sustain, const valley::simd::Float4& release) {
    using valley::simd::Float4;
    using valley::simd::clamp;
    using valley::simd::pow;

    const Float4 zeros = Float4::zero();
    const Float4 ones(1.f);
    this->attack = clamp(attack, zeros, ones);
    this->decay = clamp(decay, zeros, ones);
    this->sustain = clamp(sustain, zeros, ones);
    this->release = clamp(release, zeros, ones);

    const Float4 base(lamdaBase);
    const Float4 minTime(minTimeScaled);
    attackLambda = pow(base, -this->attack) / minTime;
    decayLambda = pow(base, -this->decay) / minTime;
    releaseLambda = pow(base, -this->release) / minTime;
}
