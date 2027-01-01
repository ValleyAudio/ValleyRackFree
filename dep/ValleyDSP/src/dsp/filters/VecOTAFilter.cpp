//
//  VecOTAFilter.cpp
//
//  Created by Dale Johnson on 13/02/2018.
//  Copyright © 2018 Dale Johnson. All rights reserved.
//

#include <valley/dsp/filters/VecOTAFilter.hpp>
#include <valley/simd/SimdUtilities.hpp>

VecTPTOnePoleStage::VecTPTOnePoleStage() {
    zeros = valley::simd::Float4(0.f);
    ones = valley::simd::Float4(1.f);
    G = zeros;
    z = zeros;
}

void VecTPTOnePoleStage::setSampleRate(float newSampleRate) {
    sampleRate = newSampleRate;
}

float VecTPTOnePoleStage::getSampleRate() const {
    return sampleRate;
}

////////////////////////////////////////////////////////////////////////////////////////////////////

VecOTAFilter::VecOTAFilter() {
    ones = valley::simd::Float4(1.f);
    zeros = valley::simd::Float4(0.f);
    out = zeros;
    k = zeros;

    pitch = zeros;
    cutoff = zeros;

    g = zeros;
    h = ones;
    hRecip = ones;

    G = zeros;
    G2 = zeros;
    G3 = zeros;
    sigma = zeros;
    gamma = zeros;
    u = zeros;

    lp1Result = zeros;
    lp2Result = zeros;
    lp3Result = zeros;
    lp4Result = zeros;

    pole0Coeff = zeros;
    pole1Coeff = zeros;
    pole2Coeff = zeros;
    pole3Coeff = zeros;
    pole4Coeff = zeros;

    tanhRecip = 1.f / tanhDriveSignal(1.f, 1.f);

    for (auto& x : kGTable)
        x = 0.f;

    for (auto& x : kHTable)
        x = 0.f;

    setSampleRate(44100.f);
    mode = -1;
    setMode(LP4_MODE);
}

void VecOTAFilter::setSampleRate(float newSampleRate) {
    sampleRate = newSampleRate;
    calcInternalGTable();
    stage1.setSampleRate(sampleRate);
    stage2.setSampleRate(sampleRate);
    stage3.setSampleRate(sampleRate);
    stage4.setSampleRate(sampleRate);
    setCutoff(pitch);
}

void VecOTAFilter::setCutoff(const valley::simd::Float4& newPitch) {
    using valley::simd::Float4;
    using valley::simd::Int4;
    using valley::simd::clamp;
    using valley::simd::linterp;
    using valley::simd::toFloat;
    using valley::simd::truncToInt;

    pitch = clamp(newPitch, zeros, Float4(10.f));
    cutoff = pitch * Float4(100000.f);

    Int4 cutoffI = truncToInt(cutoff);
    cutoffI.storeu(pos);
    Float4 frac = cutoff - toFloat(cutoffI);

    for (auto& p : pos)
        p = (p < 0 ? 0 : p) > (G_TABLE_SIZE - 2) ? (G_TABLE_SIZE - 2) : p;

    alignas(16) float lowG[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float highG[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float lowH[4] = {1.f, 1.f, 1.f, 1.f};
    alignas(16) float highH[4] = {1.f, 1.f, 1.f, 1.f};

    for(auto i = 0; i < 4; ++i) {
        lowG[i] = kGTable[pos[i]];
        highG[i] = kGTable[pos[i] + 1];
        lowH[i] = kHTable[pos[i]];
        highH[i] = kHTable[pos[i] + 1];
    }

    Float4 vLowG = Float4::load(lowG);
    Float4 vHighG = Float4::load(highG);
    g = linterp(vLowG, vHighG, frac);

    Float4 vLowH = Float4::load(lowH);
    Float4 vHighH = Float4::load(highH);
    hRecip = linterp(vLowH, vHighH, frac);

    G = g * hRecip;

    stage1.G = G;
    stage2.G = G;
    stage3.G = G;
    stage4.G = G;
    G2 = G * G;
    G3 = G2 * G;
    gamma = G3 * G;
}

void VecOTAFilter::setQ(const valley::simd::Float4& Q) {
  using valley::simd::Float4;
  k = Float4(0.4f) * valley::simd::clamp(Q, Float4(0.f), Float4(10.f));
}

void VecOTAFilter::calcInternalGTable() {
    float f = 0.f;
    float wd = 0.f;
    float T = 1.f / sampleRate;
    float T_2 = T / 2.f;
    float wa = 0.f;
    float g = 0.f;
    float h = 0.f;

    for(auto i = 0; i < G_TABLE_SIZE; ++i) {
        f = 440.f * powf(2.f, ((i - 500000.f) / 100000.f));
        wd = 2.f * M_PI * f;
        wa = (2.f / T) * tanf(wd * T_2);
        g = wa * T_2;
        kGTable[i] = g;
        h = g + 1.f;
        h = 1.f / h;
        kHTable[i] = h;
    }
}
