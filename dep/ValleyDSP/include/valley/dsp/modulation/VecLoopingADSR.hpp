//
// VecLoopingADSR.hpp
// Author: Dale Johnson
//
// Copyright (c) 2020 Dale Johnson, Valley Audio
// Licensed under GPLv3
//
// Based on the ADSR module from the VCV Fundamental plugin.
// It adds a looping mode and timescale parameter.
//

#pragma once

#include <valley/simd/Simd.hpp>

class VecLoopingADSR {
public:
    valley::simd::Float4 attack = valley::simd::Float4::zero();
    valley::simd::Float4 decay = valley::simd::Float4::zero();
    valley::simd::Float4 sustain = valley::simd::Float4::zero();
    valley::simd::Float4 release = valley::simd::Float4::zero();
    valley::simd::Float4 env = valley::simd::Float4::zero();
    float sampleTime = 1.f / 44100.f;

    bool looping = false;

    VecLoopingADSR() = default;

    void process(const valley::simd::Float4& gate, const valley::simd::Float4& trigger);
    void setTimeScale(float timeScale);
    void setSampleRate(float newSampleRate);
    void setADSR(const valley::simd::Float4& attack, const valley::simd::Float4& decay,
                 const valley::simd::Float4& sustain, const valley::simd::Float4& release);

private:
    float MIN_TIME = 1e-3f;
    float MAX_TIME = 10.f;
    float lamdaBase = MAX_TIME / MIN_TIME;
    float minTimeScaled = MAX_TIME;
    float maxTimeScaled = MIN_TIME;
    float EPSILON = 0.01f;

    valley::simd::Mask4 attacking = valley::simd::Mask4::zero();
    valley::simd::Mask4 sustaining = valley::simd::Mask4::zero();

    valley::simd::Float4 attackLambda = valley::simd::Float4::zero();
    valley::simd::Float4 decayLambda = valley::simd::Float4::zero();
    valley::simd::Float4 releaseLambda = valley::simd::Float4::zero();
    valley::simd::Mask4 gated = valley::simd::Mask4::zero();
    valley::simd::Mask4 prevGated = valley::simd::Mask4::zero();
    valley::simd::Mask4 triggered = valley::simd::Mask4::zero();
    valley::simd::Mask4 prevTriggered = valley::simd::Mask4::zero();
    valley::simd::Mask4 latched = valley::simd::Mask4::zero();
};
