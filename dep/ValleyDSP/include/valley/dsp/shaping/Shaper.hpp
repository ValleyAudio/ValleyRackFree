//
//  Shaper.hpp
//  Shaper - Vectorised waveform shaper
//
//  Created by Dale Johnson on 02/02/2018.
//  Copyright © 2023 Dale Johnson. All rights reserved.
//

#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>
#include <valley/utilities/Utilities.hpp>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>

class Shaper {
public:
    enum Modes {
        BEND_MODE,
        TILT_MODE,
        LEAN_MODE,
        TWIST_MODE,
        WRAP_MODE,
        MIRROR_MODE,
        REFLECT_MODE,
        PULSE_MODE,
        STEP4_MODE,
        STEP8_MODE,
        STEP16_MODE,
        VARSTEP_MODE,
        WARBLE_MODE,
        SINEWRAP_MODE,
        HARMONICS_MODE,
        BUZZ_X2_MODE,
        BUZZ_X4_MODE,
        BUZZ_X8_MODE,
        WRINKLE_X2_MODE,
        WRINKLE_X4_MODE,
        WRINKLE_X8_MODE,
        SINE_DOWN_X2_MODE,
        SINE_DOWN_X4_MODE,
        SINE_DOWN_X8_MODE,
        SINE_UP_X2_MODE,
        SINE_UP_X4_MODE,
        SINE_UP_X8_MODE,
        NUM_MODES
    };

    Shaper();
    valley::simd::Float4 process(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void setShapeMode(int newShapeMode);

private:
    Modes shapeMode = Modes::BEND_MODE;

    valley::simd::Float4 output;

    uint32_t z[4] = {0, 0, 0, 0};
    uint32_t w[4] = {0, 0, 0, 0};
    alignas(16) float random[4] = {0.f, 0.f, 0.f, 0.f};

    valley::simd::Float4 noise;
    VecOnePoleLPFilter filter1, filter2;

    // Shaping functions
    void bend(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void tilt(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void lean(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void lean2(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void twist(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void wrap(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void mirror(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void reflect(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void pulse(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void step4(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void step8(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void step16(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void varStep(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void sineWrap(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void harmonics(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void buzzX2(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void buzzX4(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void buzzX8(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void wrinkleX2(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void wrinkleX4(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void wrinkleX8(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void sineDownX2(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void sineDownX4(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void sineDownX8(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void sineUpX2(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void sineUpX4(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void sineUpX8(const valley::simd::Float4& a, const valley::simd::Float4& f);
    void warble(const valley::simd::Float4& a, const valley::simd::Float4& f);
};
