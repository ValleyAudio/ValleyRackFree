//
//  VecSegment.hpp
//
//  Created by Dale Johnson on 27/4/2020.
//  Copyright © 2020 Dale Johnson. All rights reserved.
//

#pragma once

#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>

struct VecSegment {
    valley::simd::Float4 seg, rate, output;
    valley::simd::Float4 epsilon;

    VecSegment() {
        epsilon = valley::simd::Float4(0.000031f);
        seg = valley::simd::Float4(0.f);
        output = valley::simd::Float4(0.f);
        rate = valley::simd::Float4(1.f);
        reciprocalTimeScale = valley::simd::Float4(1.f);
    }

    valley::simd::Float4 process() {
        output = seg;
        seg = seg * valley::simd::pow(rate, reciprocalTimeScale);
        return output;
    }

    void setStartValue(const valley::simd::Float4& x) {
        seg = x;
    }

    void setTimeScale(const valley::simd::Float4& newTimeScale) {
        reciprocalTimeScale = valley::simd::Float4(1.f) / newTimeScale;
    }

    valley::simd::Mask4 hasFinished() {
        return seg < epsilon;
    }
private:
    valley::simd::Float4 reciprocalTimeScale;
};
