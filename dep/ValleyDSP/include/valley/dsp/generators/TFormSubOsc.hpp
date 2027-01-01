#pragma once

#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>

class TFormSubOsc {
public:
    TFormSubOsc() {
        pi = valley::simd::Float4(3.1415926f);
        posEpsilon = valley::simd::Float4(0.00001f);
        negEpsilon = valley::simd::Float4(-0.00001f);
        output = valley::simd::Float4(0.f);
        c = valley::simd::Float4(0.f);
        scaledStepSize = valley::simd::Float4(0.f);
        prev = valley::simd::Float4(0.f);
        trig = valley::simd::Float4(0.f);
        reset();
        setWave(valley::simd::Float4(0.25f));
    }

    valley::simd::Float4 process(const valley::simd::Float4& x,
                                 const valley::simd::Float4& phasor,
                                 const valley::simd::Float4& eoc,
                                 const valley::simd::Float4& stepSize,
                                 const valley::simd::Float4& direction) {
        using valley::simd::Float4;
        using valley::simd::linterp;
        using valley::simd::polyblep;
        using valley::simd::select;

        const Float4 zeros(0.f);
        const Float4 halfs(0.5f);
        const Float4 ones(1.f);
        const Float4 twos(2.f);

        counter = counter + (ones & eoc);
        counter = select(counter > ones, zeros, counter);
        scaledStepSize = stepSize * direction;

        // Saw wave
        a = phasor * halfs;
        a = a + counter * halfs;
        b = a + halfs;
        b = b - (ones & (b >= ones));
        Float4 saw = b * twos - ones;
        saw = saw - polyblep(b, scaledStepSize);

        // Square wave derived from Saw wave
        y = select(a < halfs, ones, Float4(-1.f));
        y = y + polyblep(a, scaledStepSize);
        Float4 square = y - polyblep(b, scaledStepSize);

        // Sine wave
        c = (a - halfs) * Float4(2.005f); // Correct inaccuracy
        Float4 sine = valley::simd::sine(c * pi) * Float4(-1.f);

        // Glitch wave
        trig = select((x > posEpsilon) & (prev <= negEpsilon), ones - trig, trig);
        prev = x;
        Float4 vGlitch = trig * twos - ones;

        output = linterp(sine, saw, wave1);
        output = linterp(output, square, wave2);
        output = linterp(output, vGlitch, wave3);
        return output;
    }

    void setWave(const valley::simd::Float4& param) {
        using valley::simd::Float4;
        using valley::simd::clamp;
        using valley::simd::min;

        const Float4 zeros(0.f);
        const Float4 ones(1.f);
        const Float4 scaled = param * Float4(3.f);
        wave1 = min(scaled, ones);
        wave2 = clamp(scaled - ones, zeros, ones);
        wave3 = clamp(scaled - Float4(2.f), zeros, ones);
    }

    void reset() {
        a = valley::simd::Float4(0.f);
        b = valley::simd::Float4(0.f);
        y = valley::simd::Float4(0.f);
        counter = valley::simd::Float4(0.f);
    }

    valley::simd::Float4 output;

private:
    valley::simd::Float4 pi;
    valley::simd::Float4 posEpsilon, negEpsilon;
    valley::simd::Float4 a, b, c, y;
    valley::simd::Float4 counter, scaledStepSize, trig, prev;
    valley::simd::Float4 wave1, wave2, wave3;
};
