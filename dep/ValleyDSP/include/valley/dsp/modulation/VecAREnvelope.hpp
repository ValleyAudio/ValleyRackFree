//
//  VecSegment.hpp
//
//  Created by Dale Johnson on 27/4/2020.
//  Copyright © 2020 Dale Johnson. All rights reserved.
//

#pragma once

#include <valley/simd/Simd.hpp>
#include "VecSegment.hpp"

struct VecAREnvelope {
    VecSegment s;
    valley::simd::Float4 zeros, ones;
    valley::simd::Mask4 high;
    valley::simd::Float4 env;
    valley::simd::Float4 prevTrigger;
    valley::simd::Mask4 rising, falling;
    valley::simd::Float4 riseRate, fallRate;
    valley::simd::Mask4 risingEdge, fallingEdge;
    valley::simd::Mask4 riseFinished;
    valley::simd::Float4 targetValue;
    valley::simd::Float4 inputEpsilon, risingEpsilon, fallingEpsilon;
    bool inOneShotMode;

    VecAREnvelope() {
        zeros = valley::simd::Float4(0.f);
        ones = valley::simd::Float4(1.f);
        high = valley::simd::Mask4::allTrue();
        env = zeros;
        prevTrigger = zeros;
        rising = valley::simd::Mask4::zero();
        falling = high;
        risingEdge = valley::simd::Mask4::zero();
        fallingEdge = valley::simd::Mask4::zero();
        riseFinished = valley::simd::Mask4::zero();
        targetValue = zeros;

        riseRate = valley::simd::Float4(0.99f);
        fallRate = valley::simd::Float4(0.99f);
        inputEpsilon = valley::simd::Float4(0.0001f);
        risingEpsilon = valley::simd::Float4(0.002f);
        fallingEpsilon = valley::simd::Float4(0.000031f);
        inOneShotMode = false;
    }

    valley::simd::Float4 process(const valley::simd::Float4& trigger) {
        using valley::simd::select;

        // Generate edge triggers that set start values when trigger changes
        risingEdge = (trigger > inputEpsilon) & (prevTrigger <= inputEpsilon);
        if (inOneShotMode) {
            rising = rising | risingEdge;
            fallingEdge = rising & ((~risingEdge) & s.hasFinished());
            rising = (~fallingEdge) & rising;
        }
        else {
            fallingEdge = (trigger <= inputEpsilon) & (prevTrigger > inputEpsilon);
            rising = trigger > zeros;
        }

        falling = (~rising) & high;
        targetValue = select(risingEdge, trigger, targetValue);

        // Now set a start value when an edge is detected
        s.setStartValue(select(risingEdge, targetValue - s.seg, s.seg));
        s.setStartValue(select(fallingEdge, targetValue - s.seg, s.seg));

        s.epsilon = select(risingEdge, risingEpsilon, s.epsilon);
        s.epsilon = select(fallingEdge, fallingEpsilon, s.epsilon);

        s.rate = select(rising, riseRate, fallRate);
        s.process();
        env = select(rising, targetValue - s.seg, s.seg);

        prevTrigger = trigger;
        return env;
    }

    void setTimeScale(const valley::simd::Float4& tScale) {
        s.setTimeScale(tScale);
    }

    valley::simd::Mask4 hasFinished() const {
        return env < s.epsilon;
    }
};
