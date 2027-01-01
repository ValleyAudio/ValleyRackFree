#pragma once

#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>

struct VecDirectOsc {
    VecDirectOsc() {
        using valley::simd::Float4;
        using valley::simd::Mask4;

        a = Float4(0.f);
        saw = Float4(0.f);
        pulse = Float4(0.f);
        subSaw = Float4(0.f);
        subPulse = Float4(0.f);
        pwm = Float4(0.f);
        frequency = Float4(440.f);
        phasor = Float4(0.f);
        prevPhasor = Float4(0.f);
        phaseShift = Float4(0.f);

        flyBack = Mask4::zero();
        flyForward = Mask4::zero();
        offset = Float4(0.f);

        subScale = Float4(1.f);
        subLimit = Float4(1.f);
        subOffsetDegree = Float4(0.f);
        subPulseWidth = Float4(0.5f);
        subWidthOffset = (subPulseWidth - Float4(0.5f)) * Float4(2.f);

        sawHpf.setCutoffFreq(20.f);
        pulseHpf.setCutoffFreq(20.f);
        subSawHpf.setCutoffFreq(20.f);
        subPulseHpf.setCutoffFreq(20.f);

        setSampleRate(44100.f);
        setSubOctave(0);
    }

    void process() {
        using valley::simd::Float4;
        using valley::simd::Int4;
        using valley::simd::abs;
        using valley::simd::polyblep;
        using valley::simd::toFloat;
        using valley::simd::truncToInt;

        const Float4 zeros(0.f);
        const Float4 halfs(0.5f);
        const Float4 ones(1.f);
        const Float4 twos(2.f);

        // Wrap the phasor
        a = a - (ones & (a >= ones));
        a = a + (ones & (a < zeros));
        phasor = a + phaseShift;
        phasor = phasor - (ones & (phasor >= ones));
        phasor = phasor + (ones & (phasor < zeros));

        flyBack = (prevPhasor - phasor) >= halfs;
        flyForward = (phasor - prevPhasor) > halfs;

        const Float4 absStepSize = abs(stepSize);
        saw = phasor * twos - ones;
        saw = saw - polyblep(phasor, absStepSize);

        // Calculate pulse wave
        Float4 revPhasor = phasor + pwm;
        revPhasor = revPhasor - (ones & (revPhasor >= ones));
        revPhasor = ones - revPhasor;
        pulse = revPhasor * twos - ones;
        pulse = saw + (pulse - polyblep(revPhasor, absStepSize));
        pulse = pulse + (pwm - halfs) * twos;

        // Derive sub wave
        offset = offset + (ones & flyBack);
        offset = offset - (ones & flyForward);
        offset = offset - (subLimit & (offset == subLimit));
        offset = offset + (subLimit & (offset < zeros));

        Float4 subPhasor = phasor * subScale + offset * subOffsetDegree;
        Int4 xInt = truncToInt(subPhasor);
        subPhasor = subPhasor - toFloat(xInt);
        subSaw = subPhasor * twos - ones;
        subSaw = subSaw - polyblep(subPhasor, subStepSize);

        subPhasor = subPhasor + subPulseWidth;
        xInt = truncToInt(subPhasor);
        subPhasor = subPhasor - toFloat(xInt);
        subPhasor = ones - subPhasor;
        subPulse = subPhasor * twos - ones;
        subPulse = subPulse - polyblep(subPhasor, subStepSize);
        subPulse = subPulse + subSaw;
        subPulse = subPulse + subWidthOffset;

        prevPhasor = phasor;
        a = a + stepSize;

        saw = sawHpf.process(saw);
        pulse = pulseHpf.process(pulse);
        subSaw = subSawHpf.process(subSaw);
        subPulse = subPulseHpf.process(subPulse);
    }

    void setFrequency(const valley::simd::Float4& newFrequency) {
        frequency = newFrequency;
        stepSize = frequency * sampleTime;
        subStepSize = valley::simd::abs(stepSize) * subScale;
    }

    void setSampleRate(float newSampleRate) {
        sampleTime = valley::simd::Float4(1.f / newSampleRate);
        setFrequency(frequency);
        sawHpf.setSampleRate(newSampleRate);
        pulseHpf.setSampleRate(newSampleRate);
        subSawHpf.setSampleRate(newSampleRate);
        subPulseHpf.setSampleRate(newSampleRate);
    }

    /** Sets the pulse width of the sub pulse wave. */
    void setSubWidth(const valley::simd::Float4& newSubPulseWidth) {
        subPulseWidth = newSubPulseWidth;
        subWidthOffset = (subPulseWidth - valley::simd::Float4(0.5f)) * valley::simd::Float4(2.f);
    }

    /**
     * Set sub wave coefficients. The sub wave is derived using segmented pieces of the main phasor
     * which are rescaled and offset to build a new phasor at a different frequency.
     */
    void setSubOctave(int octave) {
        using valley::simd::Float4;
        switch(octave) {
            case SUB_2_OCTAVE_HARMONIC:
                subScale = Float4(0.25f);
                subLimit = Float4(4.f);
                subOffsetDegree = Float4(0.25f);
                break;
            case SUB_OCTAVE_HARMONIC:
                subScale = Float4(0.5f);
                subLimit = Float4(2.f);
                subOffsetDegree = Float4(0.5f);
                break;
            case SUB_FIFTH_HARMONIC:
                subScale = Float4(0.75f);
                subLimit = Float4(4.f);
                subOffsetDegree = Float4(0.75f);
                break;
            case ZEROETH_HARMONIC:
                subScale = Float4(1.f);
                subLimit = Float4(1.f);
                subOffsetDegree = Float4(0.f);
                break;
            case FIFTH_HARMONIC:
                subScale = Float4(1.5f);
                subLimit = Float4(2.f);
                subOffsetDegree = Float4(0.5f);
                break;
            case OCTAVE_HARMONIC:
                subScale = Float4(2.f);
                subLimit = Float4(1.f);
                subOffsetDegree = Float4(0.f);
                break;
            case DOUBLE_OCTAVE_HARMONIC:
                subScale = Float4(4.f);
                subLimit = Float4(1.f);
                subOffsetDegree = Float4(0.f);
                break;
            default:
                subScale = Float4(1.f);
                subLimit = Float4(1.f);
                subOffsetDegree = Float4(0.f);
        }
        subStepSize = stepSize * subScale;
    }

    enum Harmonic {
        SUB_2_OCTAVE_HARMONIC = 0,
        SUB_OCTAVE_HARMONIC,
        SUB_FIFTH_HARMONIC,
        ZEROETH_HARMONIC,
        FIFTH_HARMONIC,
        OCTAVE_HARMONIC,
        DOUBLE_OCTAVE_HARMONIC,
        NUM_HARMONICS
    };

    valley::simd::Float4 phasor, a, prevPhasor, phaseShift;
    valley::simd::Float4 frequency, sampleTime, stepSize, subStepSize;
    valley::simd::Float4 pwm;
    valley::simd::Float4 saw, pulse;
    valley::simd::Float4 subSaw, subPulse;
    VecOnePoleHPFilter sawHpf, pulseHpf, subSawHpf, subPulseHpf;
    valley::simd::Mask4 flyBack, flyForward;
    valley::simd::Float4 offset, subLimit, subScale, subOffsetDegree;
    valley::simd::Float4 subPulseWidth, subWidthOffset;
};
