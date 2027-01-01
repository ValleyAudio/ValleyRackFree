#pragma once

#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>

struct VecSineLFO {
    VecSineLFO() {
        pi = valley::simd::Float4(3.1415926f);
        output = valley::simd::Float4(0.f);
        phasor = valley::simd::Float4(0.f);
        phaseOffset = valley::simd::Float4(0.f);
        x = valley::simd::Float4(0.f);
        frequency = valley::simd::Float4(1.f);
        stepSize = valley::simd::Float4(0.f);

        setSampleRate(44100.f);
        setFrequency(valley::simd::Float4(1.f));
    }

    valley::simd::Float4 process() {
        using valley::simd::Float4;
        const Float4 ones(1.f);

        x = phasor + phaseOffset;
        x = x - (ones & (x >= ones));
        x = x * Float4(2.f);
        x = x - ones;
        x = x * pi;
        output = valley::simd::sine(x);

        phasor = phasor + stepSize;
        phasor = phasor - (ones & (phasor >= ones));

        return output;
    }

    void setFrequency(const valley::simd::Float4& newFrequency) {
        frequency = newFrequency;
        stepSize = frequency * sampleTime;
    }

    void setSampleRate(float sampleRate) {
        sampleTime = valley::simd::Float4(1.f / sampleRate);
        setFrequency(frequency);
    }

    valley::simd::Float4 output;
    valley::simd::Float4 phasor, phaseOffset, x;
    valley::simd::Float4 frequency, sampleTime, stepSize;
    valley::simd::Float4 pi;
};
