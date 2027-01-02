//
//  VecAmalgam.cpp
//  BitCombiner
//
//  Created by Dale Johnson on 26/11/2018.
//  Copyright © 2018 Dale Johnson. All rights reserved.
//

#include <valley/engines/VecAmalgam.hpp>

using valley::simd::Float4;
using valley::simd::Int4;
using valley::simd::Mask4;

VecAmalgam::VecAmalgam() {
    zerosVec = Float4(0.f);
    onesVec = Float4(1.f);
    negOnesVec = Float4(-1.f);
    halfsVec = Float4(0.5f);
    ffTargetVec = Mask4::zero();
    highVec = valley::simd::bitcastToFloat(Int4(static_cast<int32_t>(0xFFFFFFFFu)));

    zVec = zerosVec;
    xPrevVec = zerosVec;
    yPrevVec = zerosVec;
    xREdgeVec = Mask4::zero();
    yREdgeVec = Mask4::zero();
    chance32Vec = highVec;

    step_ = 1.f;
    stepSize_ = 0.f;
    engineSampleRate_ = 44100.f;
    internalSampleRate_ = 44100.f;
    quarterNyquist_ = 44100.f / 32.f;
    updateRate_ = 1.f;
    sampleVec = Mask4::zero();
    xDSVec = zerosVec;
    yDSVec = zerosVec;
    zDSVec = zerosVec;

    p[RING_MOD_1_MODE] = &VecAmalgam::ringMod1;
    p[RING_MOD_2_MODE] = &VecAmalgam::ringMod2;
    p[RING_MOD_3_MODE] = &VecAmalgam::ringMod3;
    p[DIODE_RING_MOD_MODE] = &VecAmalgam::diodeRingMod;
    p[MIN_MAX_MODE] = &VecAmalgam::minMax;
    p[SIGN_SWITCH_1_MODE] = &VecAmalgam::signSwitch1;
    p[SIGN_SWITCH_2_MODE] = &VecAmalgam::signSwitch2;
    p[X_FADE_MODE] = &VecAmalgam::xFade;
    p[FLIP_FLOP_MODE] = &VecAmalgam::flipFlop;
    p[ALPHA_PWM_MODE] = &VecAmalgam::alphaPWM;
    p[BIT_AND_MODE] = &VecAmalgam::bitAND;
    p[BIT_XOR_MODE] = &VecAmalgam::bitXOR;
    p[BIT_INTERLEAVE_MODE] = &VecAmalgam::bitInterleave;
    p[BIT_HACK_MODE] = &VecAmalgam::bitHack;
    p[BIT_AND_FLOAT_MODE] = &VecAmalgam::bitANDFloat;
    p[BIT_INTERLEAVE_FLOAT_MODE] = &VecAmalgam::bitInterleaveFloat;
    p[BIT_HACK_FLOAT_MODE] = &VecAmalgam::bitHackFloat;

    mode_ = RING_MOD_1_MODE;

    std::srand(static_cast<unsigned int>(std::time(nullptr)));
    for(auto i = 0; i < 4; ++i) {
        z_[i] = static_cast<uint32_t>(std::rand());
        w_[i] = static_cast<uint32_t>(std::rand());
        k_[i] = 0.f;
        k32_[i] = 0;
    }
    setSampleRate(44100.f);
}

void VecAmalgam::setMode(int mode) {
    mode_ = mode;
    if(mode_ < 0) {
        mode_ = 0;
    }
    else if(mode_ >= NUM_MODES) {
        mode_ = NUM_MODES - 1;
    }
}

void VecAmalgam::setSampleRate(float sampleRate) {
    engineSampleRate_ = sampleRate;
    quarterNyquist_ = engineSampleRate_ / 32.f;
}

void VecAmalgam::calcStepSize() {
    internalSampleRate_ = quarterNyquist_ * powf(2.f, (updateRate_ * 5.f));
    stepSize_ = internalSampleRate_ / engineSampleRate_;
}

Float4 VecAmalgam::ringMod1(const Float4& x, const Float4& y, float paramA, float paramB) {
    const Mask4 gateMask = (y > Float4(paramB * 1.066f)) | (y < Float4(paramB * -1.066f));
    zVec = y & gateMask;
    return (x * Float4(1.f - 0.5f * paramA) + Float4(paramA * 0.5f)) * zVec;
}

Float4 VecAmalgam::ringMod2(const Float4& x, const Float4& y, float paramA, float paramB) {
    Float4 xFoldedVec = x * halfsVec + halfsVec;
    Float4 yFoldedVec = y * halfsVec + halfsVec;
    xFoldedVec = valley::simd::mirror(xFoldedVec, Float4(paramA + 0.00001f));
    yFoldedVec = valley::simd::mirror(yFoldedVec, Float4(paramB + 0.00001f));
    xFoldedVec = (xFoldedVec + Float4(-0.5f)) * Float4(2.f);
    yFoldedVec = (yFoldedVec + Float4(-0.5f)) * Float4(2.f);

    return xFoldedVec * yFoldedVec;
}

Float4 VecAmalgam::ringMod3(const Float4& x, const Float4& y, float paramA, float paramB) {
    Float4 xFoldedVec = x * halfsVec + halfsVec;
    Float4 yFoldedVec = y * halfsVec + halfsVec;
    xFoldedVec = valley::simd::mirror(xFoldedVec, Float4(paramA + 0.00001f));
    yFoldedVec = valley::simd::mirror(yFoldedVec, Float4(paramA + 0.00001f));
    xFoldedVec = (xFoldedVec + Float4(-0.5f)) * Float4(2.f);
    yFoldedVec = (yFoldedVec + Float4(-0.5f)) * Float4(-2.f);

    const Mask4 xLogicVec = xFoldedVec > zerosVec;
    const Mask4 yLogicVec = yFoldedVec > zerosVec;
    const Mask4 zLogicVec = xLogicVec ^ yLogicVec;
    zVec = zLogicVec & onesVec;
    zVec = zVec * Float4(-2.f) + onesVec;

    return valley::simd::linterp(xFoldedVec * yFoldedVec, zVec, Float4(paramB));
}

Float4 VecAmalgam::diodeRingMod(const Float4& x, const Float4& y, float paramA, float paramB) {
    return diodeRingModCore.process(x, y, paramA, paramB);
}

Float4 VecAmalgam::minMax(const Float4& x, const Float4& y, float paramA, float paramB) {
    const Mask4 sel = x > y;
    const Float4 maxVal = valley::simd::select(sel, x, y);
    const Float4 minVal = valley::simd::select(sel, y, x);
    const Float4 delta = maxVal - minVal;
    zVec = valley::simd::linterp(minVal, maxVal, Float4(paramA));
    return valley::simd::linterp(zVec, zVec * delta, Float4(paramB));
}

Float4 VecAmalgam::signSwitch1(const Float4& x, const Float4& y, float paramA, float paramB) {
    const Float4 midPoint(paramA * 2.f - 1.f);
    const Float4 thresh(paramB);
    return (x & (x >= (midPoint + thresh))) + (y & (y < (midPoint - thresh)));
}

Float4 VecAmalgam::signSwitch2(const Float4& x, const Float4& y, float paramA, float paramB) {
    const Float4 midPoint(paramA * 2.f - 1.f);
    const Float4 thresh(paramB);
    zVec = valley::simd::select(x > (midPoint + thresh), x, zerosVec);
    return valley::simd::select(y < (midPoint - thresh), y, zVec);
}

Float4 VecAmalgam::xFade(const Float4& x, const Float4& y, float paramA, float paramB) {
    Float4 xScaled = x * halfsVec + halfsVec;
    xScaled = xScaled * Float4(paramB);
    return valley::simd::linterp(x, y, valley::simd::clamp(Float4(paramA) + xScaled, zerosVec, onesVec));
}

Float4 VecAmalgam::flipFlop(const Float4& x, const Float4& y, float paramA, float paramB) {
    const Float4 thresh(paramB);
    for(auto i = 0; i < 4; ++i) {
        k_[i] = static_cast<float>(mwcRand(z_[i], w_[i])) / static_cast<float>(UINT32_MAX);
    }
    const Mask4 chanceXVec = Float4::loadu(k_) > Float4(paramA);

    for(auto i = 0; i < 4; ++i) {
        k_[i] = static_cast<float>(mwcRand(z_[i], w_[i])) / static_cast<float>(UINT32_MAX);
    }
    const Mask4 chanceYVec = Float4::loadu(k_) > Float4(1.f - paramA);

    xREdgeVec = (x > thresh) & (xPrevVec <= thresh);
    yREdgeVec = (y > thresh) & (yPrevVec <= thresh);
    xREdgeVec = xREdgeVec & chanceXVec;
    yREdgeVec = yREdgeVec & chanceYVec;

    ffTargetVec = (~xREdgeVec) & ffTargetVec;
    ffTargetVec = ffTargetVec | yREdgeVec;
    xPrevVec = x;
    yPrevVec = y;
    return valley::simd::select(ffTargetVec, y, x);
}

Float4 VecAmalgam::alphaPWM(const Float4& x, const Float4& y, float paramA, float paramB) {
    zVec = valley::simd::abs(x) * halfsVec;
    zVec = zVec * (Float4(paramA) * Float4(16.f) + onesVec);
    const Int4 xInt = valley::simd::truncToInt(zVec);
    const Float4 xIntF = valley::simd::toFloat(xInt);
    zVec = zVec - xIntF;
    return valley::simd::select(zVec > Float4(1.f - paramB), Float4(0.f), x) * y;
}

Float4 VecAmalgam::bitAND(const Float4& x, const Float4& y, float paramA, float paramB) {
    (void)paramB;
    paramA = 1.f - paramA * 0.8f;
    paramA *= paramA;
    downSample(valley::simd::varStep(x, Float4(1.f - paramA)),
               valley::simd::varStep(y, Float4(1.f - paramA)));
    const Float4 scale(static_cast<float>(0x7FFFFFFF));
    const Int4 a32Vec = valley::simd::truncToInt(xDSVec * scale);
    const Int4 b32Vec = valley::simd::truncToInt(yDSVec * scale);
    const Int4 c32Vec = a32Vec & b32Vec;
    return valley::simd::toFloat(c32Vec) / scale;
}

Float4 VecAmalgam::bitXOR(const Float4& x, const Float4& y, float paramA, float paramB) {
    (void)paramB;
    paramA = 1.f - paramA * 0.8f;
    paramA *= paramA;
    downSample(valley::simd::varStep(x, Float4(1.f - paramA)),
               valley::simd::varStep(y, Float4(1.f - paramA)));
    const Float4 scale(static_cast<float>(0x7FFFFFFF));
    const Int4 a32Vec = valley::simd::truncToInt(xDSVec * scale);
    const Int4 b32Vec = valley::simd::truncToInt(yDSVec * scale);
    const Int4 c32Vec = a32Vec ^ b32Vec;
    return valley::simd::toFloat(c32Vec) / scale;
}

Float4 VecAmalgam::bitInterleave(const Float4& x, const Float4& y, float paramA, float paramB) {
    (void)paramB;
    paramA = 1.f - paramA * 0.8f;
    paramA *= paramA;
    downSample(valley::simd::varStep(x, Float4(1.f - paramA)),
               valley::simd::varStep(y, Float4(1.f - paramA)));
    const Float4 scale(static_cast<float>(0x7FFFFFFF));
    const Int4 a32Vec = valley::simd::truncToInt(xDSVec * scale);
    const Int4 b32Vec = valley::simd::truncToInt(yDSVec * scale);
    const Int4 c32Vec = (a32Vec & Int4(0x55555555)) |
                        (b32Vec & Int4(static_cast<int32_t>(0xAAAAAAAAu)));
    return valley::simd::toFloat(c32Vec) / scale;
}

Float4 VecAmalgam::bitHack(const Float4& x, const Float4& y, float paramA, float paramB) {
    (void)paramB;
    chance32Vec = highVec;
    uint32_t random = 0;
    for(auto i = 0; i < 4; ++i) {
        random = mwcRand(z_[i], w_[i]);
        k32_[i] = static_cast<int>((static_cast<float>(random) / static_cast<float>(UINT32_MAX)) >
                                           (0.5f - paramA * paramA * 0.5f)
                                       ? random
                                       : 0xFFFFFFFFu);
    }
    chance32Vec = valley::simd::bitcastToFloat(Int4(k32_[0], k32_[1], k32_[2], k32_[3]));

    downSample(x, y);
    const Float4 scale(static_cast<float>(0x7FFFFFFF));
    const Int4 a32Vec = valley::simd::truncToInt(xDSVec * scale);
    const Int4 b32Vec = valley::simd::truncToInt(yDSVec * scale);
    const Int4 chanceInt = valley::simd::bitcastToInt(chance32Vec);
    Int4 c32Vec = Int4::zero();
    c32Vec = (c32Vec | (a32Vec & b32Vec)) & chanceInt; // Make 1 if a == 1 AND b == 1
    c32Vec = c32Vec & ~((~a32Vec & ~b32Vec) & chanceInt); // Make 0 if a == 0 AND b == 0
    zVec = valley::simd::toFloat(c32Vec) / scale;
    zDSVec = valley::simd::select(sampleVec, zVec, zDSVec);
    return zDSVec;
}

Float4 VecAmalgam::bitANDFloat(const Float4& x, const Float4& y, float paramA, float paramB) {
    (void)paramB;
    chance32Vec = highVec;
    uint32_t random = 0;
    for(auto i = 0; i < 4; ++i) {
        random = mwcRand(z_[i], w_[i]);
        k32_[i] = static_cast<int>((static_cast<float>(random) / static_cast<float>(UINT32_MAX)) >
                                           (0.5f - paramA * paramA * 0.5f)
                                       ? random
                                       : 0xFFFFFFFFu);
    }
    chance32Vec = valley::simd::bitcastToFloat(Int4(k32_[0], k32_[1], k32_[2], k32_[3]));

    downSample(x, y);
    zVec = (xDSVec & yDSVec) & chance32Vec;
    zDSVec = valley::simd::select(sampleVec, zVec, zDSVec);
    return zDSVec;
}

Float4 VecAmalgam::bitInterleaveFloat(const Float4& x, const Float4& y, float paramA, float paramB) {
    (void)paramB;
    paramA = 1.f - paramA * 0.8f;
    paramA *= paramA;
    downSample(valley::simd::varStep(x, Float4(1.f - paramA)),
               valley::simd::varStep(y, Float4(1.f - paramA)));
    const Float4 maskEven = valley::simd::bitcastToFloat(Int4(0x55555555));
    const Float4 maskOdd = valley::simd::bitcastToFloat(Int4(static_cast<int32_t>(0xAAAAAAAAu)));
    return (xDSVec & maskEven) | (yDSVec & maskOdd);
}

Float4 VecAmalgam::bitHackFloat(const Float4& x, const Float4& y, float paramA, float paramB) {
    (void)paramB;
    chance32Vec = highVec;
    uint32_t random = 0;
    for(auto i = 0; i < 4; ++i) {
        random = mwcRand(z_[i], w_[i]);
        k32_[i] = static_cast<int>((static_cast<float>(random) / static_cast<float>(UINT32_MAX)) >
                                           (0.5f - paramA * paramA * 0.5f)
                                       ? random
                                       : 0xFFFFFFFFu);
    }
    chance32Vec = valley::simd::bitcastToFloat(Int4(k32_[0], k32_[1], k32_[2], k32_[3]));

    downSample(x, y);
    zVec = (zVec | (xDSVec & yDSVec)) & chance32Vec;
    const Float4 clearMask = ((xDSVec ^ highVec) & (yDSVec ^ highVec)) & chance32Vec;
    zVec = valley::simd::andNot(clearMask, zVec);
    zDSVec = valley::simd::select(sampleVec, zVec, zDSVec);
    return zDSVec;
}
