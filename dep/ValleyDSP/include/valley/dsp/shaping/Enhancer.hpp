#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>
#include <valley/dsp/shaping/VecNonLinear.hpp>
#include <valley/utilities/Utilities.hpp>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

class VecEnhancer {
public:
    enum VecEnhancerModes {
        BITCRUSH_MODE = 0,
        QUANTIZE_MODE,
        BIT_AND_MODE,
        BIT_XOR_MODE,
        BIT_AND_FLOAT_MODE,
        OVERDRIVE_MODE,
        MULTIPLY_MODE,
        SHARPEN_MODE,
        CHEBYSHEV_MODE,
        FOLD_MODE,
        MIRROR_MODE,
        NUM_MODES
    };

    valley::simd::Float4 output;

    VecEnhancer() {
        using valley::simd::Float4;
        using valley::simd::Int4;
        using valley::simd::Mask4;

        posEpsilon = Float4(0.00001f);
        negEpsilon = Float4(-0.00001f);

        mode = BITCRUSH_MODE;
        counter = Float4(0.f);
        a = Float4(0.f);
        b = Float4(0.f);
        x = Float4(0.f);
        y = Float4(0.f);
        z = Float4(0.f);
        xInt = Int4(0);
        yInt = Int4(0);
        zInt = Int4(0);
        aInt = Int4(0);
        invIntMaxF = Float4(1.f) / Float4(static_cast<float>(0x7FFFFFFF));

        doSample = Mask4::zero();
        updateRate = Float4(1.f);

        phasor = Float4(0.f);
        phasorStepSize = Float4(0.f);
        eoc = Float4(0.f);
        direction = Float4(0.f);

        output = Float4(0.f);

        std::srand(static_cast<unsigned int>(std::time(NULL)));
        for (auto i = 0; i < 4; ++i) {
            randZ[i] = std::rand();
            randW[i] = std::rand();
        }

        setSampleRate(44100.f);

        p[BITCRUSH_MODE] = &VecEnhancer::bitCrush;
        p[QUANTIZE_MODE] = &VecEnhancer::quantize;
        p[BIT_AND_MODE] = &VecEnhancer::bitAND;
        p[BIT_XOR_MODE] = &VecEnhancer::bitXOR;
        p[BIT_AND_FLOAT_MODE] = &VecEnhancer::bitANDFloat;
        p[OVERDRIVE_MODE] = &VecEnhancer::overdrive;
        p[MULTIPLY_MODE] = &VecEnhancer::multiply;
        p[SHARPEN_MODE] = &VecEnhancer::sharpen;
        p[FOLD_MODE] = &VecEnhancer::fold;
        p[CHEBYSHEV_MODE] = &VecEnhancer::chebyshev;
        p[MIRROR_MODE] = &VecEnhancer::mirror;
    }

    inline valley::simd::Float4 process(const valley::simd::Float4& x,
                                        const valley::simd::Float4& param) {
        using valley::simd::Float4;
        updateRate = Float4(1.f) - param;
        updateRate = updateRate * updateRate;
        updateRate = updateRate * updateRate;
        updateRate = updateRate * Float4(updateRateScale);
        updateRate = updateRate + Float4(updateRateOffset);
        output = (this->*p[mode])(x, param);
        return output;
    }

    void setMode(int newMode) {
        if (mode == newMode) {
            return;
        }

        mode = newMode;
        if (mode < 0) {
            mode = 0;
        }
        else if (mode >= NUM_MODES) {
            mode = NUM_MODES - 1;
        }
    }

    // Reset internal flags and registers
    void reset() {
        using valley::simd::Float4;
        counter = Float4(0.f);
        a = Float4(0.f);
        b = Float4(0.f);
        x = Float4(0.f);
        y = Float4(0.f);
        z = Float4(0.f);
    }

    void setSampleRate(float newSampleRate) {
        filter.setSampleRate(newSampleRate);
        updateRateOffset = 0.03f * (44100.f / newSampleRate);
        updateRateScale = 1.f - updateRateOffset;
    }

    void insertAuxSignals(const valley::simd::Float4& auxPhasor,
                          const valley::simd::Float4& auxPhasorStepSize,
                          const valley::simd::Float4& auxEoc,
                          const valley::simd::Float4& auxDirection) {
        phasor = auxPhasor;
        phasorStepSize = auxPhasorStepSize;
        eoc = auxEoc;
        direction = auxDirection;
        phasorStepSize = auxPhasorStepSize * auxDirection;
    }

private:
    valley::simd::Float4 (VecEnhancer::*p[NUM_MODES])(const valley::simd::Float4& x,
                                                      const valley::simd::Float4& param);

    valley::simd::Float4 bitCrush(const valley::simd::Float4& x,
                                  const valley::simd::Float4& param) {
        using valley::simd::Float4;
        using valley::simd::Mask4;
        (void)param;
        counter = counter + updateRate;
        doSample = (counter >= Float4(1.f)) & Mask4::allTrue();
        counter = valley::simd::select(doSample, counter - Float4(1.f), counter);
        y = valley::simd::select(doSample, x, y);
        return y;
    }

    valley::simd::Float4 quantize(const valley::simd::Float4& x,
                                  const valley::simd::Float4& param) {
        using valley::simd::Float4;
        a = Float4(1.f) - (param * Float4(0.8f));
        a = (a * a) * Float4(64.f);
        y = x * a;
        yInt = valley::simd::truncToInt(y);
        y = valley::simd::toFloat(yInt);
        y = y / a;
        return valley::simd::linterp(x, y, valley::simd::clamp(param * Float4(64.f),
                                                               Float4(0.f),
                                                               Float4(1.f)));
    }

    valley::simd::Float4 bitANDFloat(const valley::simd::Float4& x,
                                     const valley::simd::Float4& param) {
        return valley::simd::linterp(x, x & phasor, param);
    }

    valley::simd::Float4 bitAND(const valley::simd::Float4& x,
                                const valley::simd::Float4& param) {
        using valley::simd::Float4;
        const Float4 scale(static_cast<float>(0x7FFFFFFF));
        xInt = valley::simd::truncToInt(x * scale);
        yInt = valley::simd::truncToInt(phasor * scale);
        yInt = xInt & yInt;
        y = valley::simd::toFloat(yInt) * invIntMaxF;
        return valley::simd::linterp(x, y, param);
    }

    valley::simd::Float4 bitXOR(const valley::simd::Float4& x,
                                const valley::simd::Float4& param) {
        using valley::simd::Float4;
        const Float4 scale(static_cast<float>(0x7FFFFFFF));
        xInt = valley::simd::truncToInt(x * scale);
        yInt = valley::simd::truncToInt(phasor * scale);
        yInt = xInt ^ yInt;
        a = valley::simd::toFloat(yInt) * invIntMaxF;
        return valley::simd::linterp(x, a, param);
    }

    valley::simd::Float4 overdrive(const valley::simd::Float4& x,
                                   const valley::simd::Float4& param) {
        using valley::simd::Float4;
        a = a * Float4(200.f);
        a = param + Float4(1.f);
        return vecDriveSignal(x, a);
    }

    valley::simd::Float4 multiply(const valley::simd::Float4& x,
                                  const valley::simd::Float4& param) {
        using valley::simd::Float4;
        a = param * Float4(16.f);
        y = x * valley::simd::cosine(valley::simd::circle(phasor * a) *
                                     Float4(static_cast<float>(M_PI)));
        return valley::simd::linterp(x, y, valley::simd::clamp(a, Float4(0.f), Float4(1.f)));
    }

    valley::simd::Float4 sharpen(const valley::simd::Float4& x,
                                 const valley::simd::Float4& param) {
        using valley::simd::Float4;
        y = ((x * x) * x) * x;
        y = valley::simd::select(x < Float4(0.f), y * Float4(-1.f), y);
        return valley::simd::linterp(x, y, param);
    }

    valley::simd::Float4 fold(const valley::simd::Float4& x,
                              const valley::simd::Float4& param) {
        using valley::simd::Float4;
        y = (x * Float4(0.5f)) + Float4(0.5f);
        y = valley::simd::mirror(y, param + Float4(0.00001f));
        y = (y + Float4(-0.5f)) * Float4(2.f);
        return y;
    }

    // Fold the input signal x with the sine function
    valley::simd::Float4 chebyshev(const valley::simd::Float4& x,
                                   const valley::simd::Float4& param) {
        using valley::simd::Float4;
        a = param * Float4(8.f);
        y = valley::simd::sine(valley::simd::circle(x * a) *
                               Float4(static_cast<float>(M_PI)));
        return valley::simd::linterp(x, y, valley::simd::clamp(a, Float4(0.f), Float4(1.f)));
    }

    /** Similar to folding, but the wave arrives wraps round to negative. Uses cross fadeing to tame
        the buzzing.
    */
    valley::simd::Float4 mirror(const valley::simd::Float4& x,
                                const valley::simd::Float4& param) {
        using valley::simd::Float4;
        a = param * Float4(4.f);
        aInt = valley::simd::truncToInt(a + Float4(1.f));
        a = valley::simd::wrap1(a);
        b = valley::simd::toFloat(aInt);
        b = b - Float4(0.000001f);
        return valley::simd::linterp(valley::simd::circle(x * b),
                                     valley::simd::circle(x * (b + Float4(1.f))),
                                     a);
    }

    /** Saw sub-oscillator that is derived from and external phasor using piecewise transform
        to create a sub-octave phasor, which is then anti-aliased using a PolyBLEP
    */
    valley::simd::Float4 subSaw(const valley::simd::Float4& x,
                                const valley::simd::Float4& param) {
        using valley::simd::Float4;
        filter.setCutoffFreq((param * param) * Float4(22050.f));
        counter = counter + (Float4(1.f) & eoc);
        counter = valley::simd::select(counter > Float4(1.f), Float4(0.f), counter);

        a = phasor * Float4(0.5f);
        a = a + (counter * Float4(0.5f));
        y = a * Float4(2.f);
        y = y - Float4(1.f);
        y = y - valley::simd::polyblep(a, phasorStepSize);

        return x + (y * param);
    }

    /** Similar to above except a square wave is further derived from the sub-octave phasor and
        anti-aliased using two PolyBLEPs
    */
    valley::simd::Float4 subSquare(const valley::simd::Float4& x,
                                   const valley::simd::Float4& param) {
        using valley::simd::Float4;
        filter.setCutoffFreq((param * param) * Float4(22050.f));
        counter = counter + (Float4(1.f) & eoc);
        counter = valley::simd::select(counter > Float4(1.f), Float4(0.f), counter);

        a = phasor * Float4(0.5f);
        a = a + (counter * Float4(0.5f));
        b = a + Float4(0.5f);
        b = b - (Float4(1.f) & (b >= Float4(1.f)));
        y = valley::simd::select(a < Float4(0.5f), Float4(1.f), Float4(-1.f));
        y = y + valley::simd::polyblep(a, phasorStepSize);
        y = y - valley::simd::polyblep(b, phasorStepSize);

        return x + (y * param);
    }

    /** Using a similar principle to the previous sub-octave methods, make a sub-octave phasor, then
        shape it using a Chebyshev shaper
    */
    valley::simd::Float4 subChebyshev(const valley::simd::Float4& x,
                                      const valley::simd::Float4& param) {
        using valley::simd::Float4;
        counter = counter + eoc;
        counter = counter - (Float4(2.f) & (counter == Float4(2.f)));

        a = valley::simd::select(counter == Float4(1.f), Float4(1.f) - phasor, phasor);
        y = a * Float4(2.f);
        y = y - Float4(1.f);

        b = param * Float4(8.f);
        y = valley::simd::sine(valley::simd::circle(y * b) *
                               Float4(static_cast<float>(M_PI)));
        return x + (y * valley::simd::clamp(b, Float4(0.f), Float4(1.f)));
    }

    int mode = -1;
    float updateRateScale = 0.f, updateRateOffset = 0.f;
    valley::simd::Float4 updateRate, counter;
    valley::simd::Mask4 doSample = valley::simd::Mask4::zero();
    valley::simd::Float4 posEpsilon, negEpsilon;
    valley::simd::Float4 a, b, x, y, z;
    valley::simd::Int4 xInt, yInt, zInt, aInt;
    valley::simd::Float4 invIntMaxF;
    valley::simd::Float4 phasor, phasorStepSize, eoc, direction;

    VecOnePoleLPFilter filter;

    uint32_t randZ[4] = {0};
    uint32_t randW[4] = {0};
};
