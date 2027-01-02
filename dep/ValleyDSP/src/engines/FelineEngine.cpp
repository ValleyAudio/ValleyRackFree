#include <valley/engines/FelineEngine.hpp>

FelineEngine::FelineEngine(float sampleRate) {
    if (sampleRate != 44100.f) {
        filter.setSampleRate(sampleRate);
    }
    filter.setCutoff(valley::simd::Float4(10.f));
    filter.setQ(valley::simd::Float4(0.f));
    prevLeftCutoff = 10.f;
    prevRightCutoff = 10.f;
}

void FelineEngine::setSampleRate(float sampleRate) {
    filter.setSampleRate(sampleRate);
}

void FelineEngine::setCutoff(float cutoff) {
    cutoffParam = cutoff;
}

void FelineEngine::setResonance(float resonance) {
    resonanceParam = resonance;
}

void FelineEngine::setSpacing(float spacing) {
    spacingParam = spacing;
}

void FelineEngine::setSpacingPolarity(float polarity) {
    spacingPolarityParam = polarity;
}

void FelineEngine::setDrive(float drive) {
    driveParam = drive;
}

void FelineEngine::setMode(int newMode) {
    mode = newMode;
}

int FelineEngine::getMode() const {
    return mode;
}

void FelineEngine::setCV(int row, int col, float voltage) {
    if (row >= 0 && row < kNumCVRows && col >= 0 && col < kNumCVColumns) {
        cv[row][col] = voltage;
    }
}

void FelineEngine::setCVDepth(int row, int col, float depth) {
    if (row >= 0 && row < kNumCVRows && col >= 0 && col < kNumCVColumns) {
        cvDepth[row][col] = depth;
    }
}

void FelineEngine::process(float leftIn, float rightIn,
                           bool leftConnected, bool rightConnected) {
    float cutoff = cutoffParam;
    cutoff += cv[0][0] * cvDepth[0][0];
    cutoff += cv[1][0] * cvDepth[1][0];

    float resonance = resonanceParam;
    resonance += cv[0][1] * cvDepth[0][1];
    resonance += cv[1][1] * cvDepth[1][1];

    float spacing = spacingParam;
    spacing += cv[0][3] * cvDepth[0][3] * 0.1f;
    spacing += cv[1][3] * cvDepth[1][3] * 0.1f;
    spacing = clip(spacing, -1.f, 1.f);

    float leftCutoff = linterp(0.f, -spacing, spacingPolarityParam);
    leftCutoff += cutoff;
    const float rightCutoff = cutoff + spacing;

    filter.setMode(mode);

    if (leftCutoff != prevLeftCutoff || rightCutoff != prevRightCutoff) {
        prevLeftCutoff = leftCutoff;
        prevRightCutoff = rightCutoff;
        filter.setCutoff(valley::simd::Float4(leftCutoff, rightCutoff, 0.f, 0.f));
    }

    filter.setQ(valley::simd::Float4(resonance));

    float drive = cv[0][2] * 0.1f * cvDepth[0][2];
    drive += cv[1][2] * 0.1f * cvDepth[1][2];
    drive += driveParam;
    drive = clip(drive, 0.f, 1.f);
    drive *= drive;
    drive = drive * 9.25f + 0.75f;

    float inL = leftIn;
    float inR = rightIn;
    if (!leftConnected && rightConnected) {
        inL = rightIn;
    } else if (leftConnected && !rightConnected) {
        inR = leftIn;
    }

    inL *= drive;
    inR *= drive;
    const valley::simd::Float4 vInput(inL, inR, 0.f, 0.f);
    const valley::simd::Float4 vOutput = filter.process(vInput * valley::simd::Float4(0.5f));

    alignas(16) float out[4] = {0.f, 0.f, 0.f, 0.f};
    vOutput.store(out);
    leftOutput = out[0] * 5.f;
    rightOutput = out[1] * 5.f;
    sumOutput = (out[0] + out[1]) * 2.5f;
}

float FelineEngine::getLeftOutput() const {
    return leftOutput;
}

float FelineEngine::getRightOutput() const {
    return rightOutput;
}

float FelineEngine::getSumOutput() const {
    return sumOutput;
}
