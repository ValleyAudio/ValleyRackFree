#pragma once

#include <valley/dsp/filters/VecOTAFilter.hpp>
#include <valley/simd/Simd.hpp>
#include <valley/utilities/Utilities.hpp>

class FelineEngine {
public:
    static constexpr int kNumCVRows = 2;
    static constexpr int kNumCVColumns = 5;

    explicit FelineEngine(float sampleRate = 44100.f);

    void setSampleRate(float sampleRate);

    void setCutoff(float cutoff);
    void setResonance(float resonance);
    void setSpacing(float spacing);
    void setSpacingPolarity(float polarity);
    void setDrive(float drive);
    void setMode(int mode);
    int getMode() const;

    void setCV(int row, int col, float voltage);
    void setCVDepth(int row, int col, float depth);

    void process(float leftIn, float rightIn,
                 bool leftConnected = true, bool rightConnected = true);

    float getLeftOutput() const;
    float getRightOutput() const;
    float getSumOutput() const;

private:
    VecOTAFilter filter;

    float cutoffParam = 10.f;
    float resonanceParam = 0.f;
    float spacingParam = 0.f;
    float spacingPolarityParam = 0.f;
    float driveParam = 0.f;
    int mode = VecOTAFilter::LP2_MODE;

    float cv[kNumCVRows][kNumCVColumns] = {};
    float cvDepth[kNumCVRows][kNumCVColumns] = {};

    float prevLeftCutoff = 10.f;
    float prevRightCutoff = 10.f;

    float leftOutput = 0.f;
    float rightOutput = 0.f;
    float sumOutput = 0.f;
};
