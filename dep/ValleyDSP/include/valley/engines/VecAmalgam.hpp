//
//  VecAmalgam.hpp
//  BitCombiner
//
//  Created by Dale Johnson on 26/11/2018.
//  Copyright © 2018 Dale Johnson. All rights reserved.
//

#ifndef VecAmalgam_hpp
#define VecAmalgam_hpp

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>
#include <valley/dsp/fx/VecDiodeRingMod.hpp>
#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>
#include <valley/utilities/Utilities.hpp>

class VecAmalgam {
public:
    enum {
        RING_MOD_1_MODE,
        RING_MOD_2_MODE,
        RING_MOD_3_MODE,
        DIODE_RING_MOD_MODE,
        MIN_MAX_MODE,
        SIGN_SWITCH_1_MODE,
        SIGN_SWITCH_2_MODE,
        X_FADE_MODE,
        FLIP_FLOP_MODE,
        ALPHA_PWM_MODE,
        BIT_AND_MODE,
        BIT_XOR_MODE,
        BIT_INTERLEAVE_MODE,
        BIT_HACK_MODE,

        BIT_AND_FLOAT_MODE,
        BIT_INTERLEAVE_FLOAT_MODE,
        BIT_HACK_FLOAT_MODE,
        NUM_MODES
    } Modes = RING_MOD_1_MODE;

    VecAmalgam();

    inline valley::simd::Float4 process(const valley::simd::Float4& x,
                                        const valley::simd::Float4& y,
                                        float paramA,
                                        float paramB) {
        // Calculate sample clock for bit wise ops
        updateRate_ = 1.f - paramB;
        calcStepSize();
        sampleVec = valley::simd::Mask4::zero();
        step_ += stepSize_;
        if(step_ >= 1.f) {
            step_ -= 1.f;
            sampleVec = valley::simd::Mask4::allTrue();
        }

        return (this->*p[mode_])(x, y, paramA, paramB);
    }

    void setMode(int mode);
    void setSampleRate(float sampleRate);

private:
    int mode_;
    valley::simd::Float4 zVec;
    valley::simd::Float4 zerosVec, onesVec, negOnesVec, halfsVec, highVec;

    // Flip Flop
    valley::simd::Mask4 ffTargetVec;
    valley::simd::Float4 xPrevVec, yPrevVec;
    valley::simd::Mask4 xREdgeVec, yREdgeVec;
    uint32_t z_[4];
    uint32_t w_[4];
    float k_[4];

    VecDiodeRingMod diodeRingModCore;

    // 32 bit mode vars
    int k32_[4];
    valley::simd::Float4 chance32Vec;

    // Sample reduction
    float step_, stepSize_, engineSampleRate_, internalSampleRate_;
    float quarterNyquist_, updateRate_;
    valley::simd::Mask4 sampleVec;
    valley::simd::Float4 xDSVec, yDSVec, zDSVec;

    void calcStepSize();

    valley::simd::Float4 (VecAmalgam::*p[NUM_MODES])(const valley::simd::Float4& x,
                                                     const valley::simd::Float4& y,
                                                     float paramA,
                                                     float paramB);

    valley::simd::Float4 ringMod1(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 ringMod2(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 ringMod3(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 diodeRingMod(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 minMax(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 signSwitch1(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 signSwitch2(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 xFade(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 flipFlop(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 alphaPWM(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 bitAND(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 bitXOR(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 bitInterleave(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 bitHack(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 bitANDFloat(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 bitInterleaveFloat(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);
    valley::simd::Float4 bitHackFloat(const valley::simd::Float4& x, const valley::simd::Float4& y, float paramA, float paramB);

    inline void downSample(const valley::simd::Float4& x, const valley::simd::Float4& y) {
        xDSVec = valley::simd::select(sampleVec, x, xDSVec);
        yDSVec = valley::simd::select(sampleVec, y, yDSVec);
    }
};
#endif /* VecAmalgam_hpp */
