#include <valley/dsp/filters/VecOnePoleFilters.hpp>
#include <valley/simd/SimdUtilities.hpp>

using valley::simd::Float4;

VecOnePoleLPFilter::VecOnePoleLPFilter() {
    cutoffFreq = 0.f;
    fc = Float4::zero();
    setSampleRate(44100.f);
    setCutoffFreq(sampleRate / 2.f);
    clear();
}

VecOnePoleLPFilter::VecOnePoleLPFilter(float newCutoffFreq) {
    cutoffFreq = 0.f;
    fc = Float4::zero();
    setSampleRate(44100.f);
    setCutoffFreq(newCutoffFreq);
    clear();
}

Float4 VecOnePoleLPFilter::process(const Float4& input) {
    z = (a * input) + (z * b);
    return z;
}

void VecOnePoleLPFilter::clear() {
    z = Float4(0.f);
}

void VecOnePoleLPFilter::setSampleRate(float newSampleRate) {
    sampleRate = newSampleRate;
    sampleTime = 1.f / sampleRate;
    maxCutoffFreq = sampleRate / 2.f - 2.f;
    setCutoffFreq(cutoffFreq);
}

void VecOnePoleLPFilter::setCutoff(const Float4& newCutoff) {
    b = newCutoff;
    a = Float4(1.f) - b;
}

void VecOnePoleLPFilter::setCutoffFreq(float newCutoffFreq) {
    cutoffFreq = newCutoffFreq > maxCutoffFreq ? maxCutoffFreq : newCutoffFreq;
    b = Float4(expf(static_cast<float>(-VALLEY_2M_PI * cutoffFreq * sampleTime)));
    a = Float4(1.f) - b;
}

void VecOnePoleLPFilter::setCutoffFreq(const Float4& newCutoffFreq) {
    fc = valley::simd::clamp(newCutoffFreq, Float4(1.f), Float4(maxCutoffFreq));
    fc = fc * Float4(static_cast<float>(-VALLEY_2M_PI * sampleTime));
    b = valley::simd::expApprox(fc);
    a = Float4(1.f) - b;
}

void VecOnePoleLPFilter::setCutoffFreqAlt(float newCutoffFreq) {
    cutoffFreq = newCutoffFreq > maxCutoffFreq ? maxCutoffFreq : newCutoffFreq;
    a = Float4(static_cast<float>(sin(VALLEY_2M_PI * cutoffFreq * sampleTime)));
    b = Float4(1.f) - a;
}

void VecOnePoleLPFilter::setCutoffFreqAlt(const Float4& newCutoffFreq) {
    fc = valley::simd::clamp(newCutoffFreq, Float4(1.f), Float4(maxCutoffFreq));
    fc = fc * Float4(static_cast<float>(sin(VALLEY_2M_PI * sampleTime)));
    a = valley::simd::sine(fc);
    b = Float4(1.f) - a;
}

float VecOnePoleLPFilter::getMaxCutoffFreq() const {
    return maxCutoffFreq;
}

///////////////////////////////////////////////////////////////////////////////

VecOnePoleHPFilter::VecOnePoleHPFilter() {
    cutoffFreq = 0.f;
    fc = Float4::zero();
    setSampleRate(44100.f);
    setCutoffFreq(sampleRate / 2.f);
    clear();
    bypassed = false;
}

VecOnePoleHPFilter::VecOnePoleHPFilter(float newCutoffFreq) {
    cutoffFreq = 0.f;
    fc = Float4::zero();
    setSampleRate(44100.f);
    setCutoffFreq(newCutoffFreq);
    clear();
    bypassed = false;
}

Float4 VecOnePoleHPFilter::process(const Float4& input) {
    z = (a * input) + (z * b);
    return bypassed ? input : (input - z);
}

void VecOnePoleHPFilter::clear() {
    z = Float4(0.f);
}

void VecOnePoleHPFilter::setSampleRate(float newSampleRate) {
    sampleRate = newSampleRate;
    sampleTime = 1.f / sampleRate;
    maxCutoffFreq = sampleRate / 2.f - 2.f;
    setCutoffFreq(cutoffFreq);
}

void VecOnePoleHPFilter::setCutoffFreq(float newCutoffFreq) {
    cutoffFreq = newCutoffFreq > maxCutoffFreq ? maxCutoffFreq : newCutoffFreq;
    b = Float4(expf(static_cast<float>(-VALLEY_2M_PI * cutoffFreq * sampleTime)));
    a = Float4(1.f) - b;
}

void VecOnePoleHPFilter::setCutoffFreq(const Float4& newCutoffFreq) {
    fc = valley::simd::clamp(newCutoffFreq, Float4(1.f), Float4(maxCutoffFreq));
    fc = fc * Float4(static_cast<float>(-VALLEY_2M_PI * sampleTime));
    b = valley::simd::expApprox(fc);
    a = Float4(1.f) - b;
}

float VecOnePoleHPFilter::getMaxCutoffFreq() const {
    return maxCutoffFreq;
}

void VecOnePoleHPFilter::setBypass(bool bypass) {
    bypassed = bypass;
}
