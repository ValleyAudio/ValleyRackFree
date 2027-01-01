#pragma once

#include <cmath>
#include <valley/simd/Simd.hpp>

#ifndef VALLEY_2M_PI
#define VALLEY_2M_PI 2.0 * M_PI
#endif

struct VecOnePoleLPFilter {
    VecOnePoleLPFilter();
    VecOnePoleLPFilter(float cutoffFreq);
    valley::simd::Float4 process(const valley::simd::Float4& input);
    void clear();
    void setCutoff(const valley::simd::Float4& newCutoff);
    void setCutoffFreq(float newCutoffFreq);
    void setCutoffFreq(const valley::simd::Float4& newCutoffFreq);
    void setCutoffFreqAlt(float newCutoffFreq);
    void setCutoffFreqAlt(const valley::simd::Float4& newCutoffFreq);
    void setSampleRate(float newSampleRate);
    float getMaxCutoffFreq() const;

    float sampleRate;
    float sampleTime;
    float cutoffFreq;
    float maxCutoffFreq;
    valley::simd::Float4 fc;
    valley::simd::Float4 a;
    valley::simd::Float4 b;
    valley::simd::Float4 z;
};

///////////////////////////////////////////////////////////////////////////////

struct VecOnePoleHPFilter {
    VecOnePoleHPFilter();
    VecOnePoleHPFilter(float cutoffFreq);
    valley::simd::Float4 process(const valley::simd::Float4& input);
    void clear();
    void setCutoffFreq(float newCutoffFreq);
    void setCutoffFreq(const valley::simd::Float4& newCutoffFreq);
    void setSampleRate(float newSampleRate);
    float getMaxCutoffFreq() const;
    void setBypass(bool bypass);

    float sampleRate;
    float sampleTime;
    float cutoffFreq;
    float maxCutoffFreq;
    bool bypassed;
    valley::simd::Float4 fc;
    valley::simd::Float4 a;
    valley::simd::Float4 b;
    valley::simd::Float4 z;
};
