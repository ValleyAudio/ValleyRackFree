#include <valley/engines/AmalgamEngine.hpp>

AmalgamEngine::AmalgamEngine(float sampleRate) {
    vecAmalgam.setSampleRate(sampleRate);
    xyAndDCFilter.setSampleRate(sampleRate);
    xyXorDCFilter.setSampleRate(sampleRate);
    zOutDCFilter.setSampleRate(sampleRate);
    zPls1DCFilter.setSampleRate(sampleRate);
    zPls2DCFilter.setSampleRate(sampleRate);
    zAndDCFilter.setSampleRate(sampleRate);
    zXorDCFilter.setSampleRate(sampleRate);
    xyAndDCFilter.setCutoffFreq(1.f);
    xyXorDCFilter.setCutoffFreq(1.f);
    zOutDCFilter.setCutoffFreq(1.f);
    zPls1DCFilter.setCutoffFreq(1.f);
    zPls2DCFilter.setCutoffFreq(1.f);
    zAndDCFilter.setCutoffFreq(1.f);
    zXorDCFilter.setCutoffFreq(1.f);
}

void AmalgamEngine::setSampleRate(float sampleRate) {
    // Preserves Amalgam::onSampleRateChange() behavior verbatim (updates VecAmalgam
    // and the 5x VecOnePoleHPFilter instances without clearing zAndDCFilter / zXorDCFilter).
    vecAmalgam.setSampleRate(sampleRate);
    xyAndDCFilter.setSampleRate(sampleRate);
    xyXorDCFilter.setSampleRate(sampleRate);
    zOutDCFilter.setSampleRate(sampleRate);
    zPls1DCFilter.setSampleRate(sampleRate);
    zPls2DCFilter.setSampleRate(sampleRate);
}

void AmalgamEngine::setMode(int newMode) {
    mode = clip(newMode, 0, static_cast<int>(VecAmalgam::NUM_MODES) - 1);
}

int AmalgamEngine::getMode() const {
    return mode;
}

void AmalgamEngine::setXGain(float gain) {
    xGain = clip(gain, 0.f, 4.f);
}

void AmalgamEngine::setYGain(float gain) {
    yGain = clip(gain, 0.f, 4.f);
}

void AmalgamEngine::setParamA(float value) {
    paramA = clip(value, 0.f, 1.f);
}

void AmalgamEngine::setParamB(float value) {
    paramB = clip(value, 0.f, 1.f);
}

void AmalgamEngine::setDCCoupled(bool enabled) {
    dcCoupled = enabled;
}

bool AmalgamEngine::isDCCoupled() const {
    return dcCoupled;
}

void AmalgamEngine::process(float xLeft, float xRight, float yLeft, float yRight,
                            bool xLeftConnected, bool xRightConnected,
                            bool yLeftConnected, bool yRightConnected) {
    using valley::simd::Float4;

    vecAmalgam.setMode(mode);

    xyAndDCFilter.setBypass(dcCoupled);
    xyXorDCFilter.setBypass(dcCoupled);
    zOutDCFilter.setBypass(dcCoupled);
    zPls1DCFilter.setBypass(dcCoupled);
    zPls2DCFilter.setBypass(dcCoupled);

    float xIn[2] = {xLeft, xRight};
    float yIn[2] = {yLeft, yRight};

    // Normal route left and right inputs if used in mono
    if (xLeftConnected && !xRightConnected) {
        xIn[1] = xIn[0];
    } else if (!xLeftConnected && xRightConnected) {
        xIn[0] = xIn[1];
    }

    if (yLeftConnected && !yRightConnected) {
        yIn[1] = yIn[0];
    } else if (!yLeftConnected && yRightConnected) {
        yIn[0] = yIn[1];
    }

    const Float4 zerosVec(0.f);
    const Float4 fivesVec(5.f);
    const Float4 halfsVec(0.5f);

    // Preserve original Amalgam stereo lane mapping:
    // RIGHT (xIn[1]) in lanes 0..1, LEFT (xIn[0]) in lanes 2..3.
    Float4 xVec(xIn[1], xIn[1], xIn[0], xIn[0]);
    Float4 yVec(yIn[1], yIn[1], yIn[0], yIn[0]);
    xVec = xVec * Float4(0.15f);
    yVec = yVec * Float4(0.15f);
    xVec = vecDriveSignal(xVec, Float4(xGain)) * Float4(1.333333f);
    yVec = vecDriveSignal(yVec, Float4(yGain)) * Float4(1.333333f);

    // AND and XOR
    Float4 xyAndVec = valley::simd::select((xVec > zerosVec) & (yVec > zerosVec), fivesVec, zerosVec);
    Float4 xyXorVec = valley::simd::select((xVec > zerosVec) ^ (yVec > zerosVec), fivesVec, zerosVec);
    xyAndVec = xyAndDCFilter.process(xyAndVec);
    xyXorVec = xyXorDCFilter.process(xyXorVec);

    Float4 zVec = vecAmalgam.process(xVec, yVec, paramA, paramB);

    Float4 zPls1Vec = fivesVec & ((zVec > zerosVec) & (zVec <= halfsVec));
    Float4 zPls2Vec = fivesVec & (((zVec > zerosVec) & (zVec <= Float4(0.25f))) |
                                  ((zVec > halfsVec) & (zVec <= Float4(0.99f))));

    zPls1Vec = zPls1DCFilter.process(zPls1Vec);
    zPls2Vec = zPls2DCFilter.process(zPls2Vec);

    alignas(16) float zOut[4] = {};
    alignas(16) float zPls1[4] = {};
    alignas(16) float zPls2[4] = {};
    alignas(16) float andOut[4] = {};
    alignas(16) float xorOut[4] = {};
    zVec.store(zOut);
    zPls1Vec.store(zPls1);
    zPls2Vec.store(zPls2);
    xyAndVec.store(andOut);
    xyXorVec.store(xorOut);

    float zAnd = ((zOut[0] > 0.f) && (zOut[2] > 0.f)) ? 5.f : 0.f;
    float zXor = ((zOut[0] > 0.f) != (zOut[2] > 0.f)) ? 5.f : 0.f;
    zAndDCFilter.input = zAnd;
    zXorDCFilter.input = zXor;
    zAndDCFilter.process();
    zXorDCFilter.process();
    zAnd = dcCoupled ? zAnd : static_cast<float>(zAndDCFilter.output);
    zXor = dcCoupled ? zXor : static_cast<float>(zXorDCFilter.output);

    zVec = zOutDCFilter.process(zVec);
    zVec.store(zOut);

    outputs[X_Y_LEFT_AND_OUTPUT]    = andOut[2];
    outputs[X_Y_LEFT_XOR_OUTPUT]    = xorOut[2];
    outputs[X_Y_RIGHT_AND_OUTPUT]   = andOut[0];
    outputs[X_Y_RIGHT_XOR_OUTPUT]   = xorOut[0];
    outputs[Z_LEFT_OUTPUT]          = tanhDriveSignal(zOut[0], 0.66f) * 5.5f;
    outputs[Z_RIGHT_OUTPUT]         = tanhDriveSignal(zOut[2], 0.66f) * 5.5f;
    outputs[Z_AND_OUTPUT]           = zAnd;
    outputs[Z_XOR_OUTPUT]           = zXor;
    outputs[Z_LEFT_PULSE_1_OUTPUT]  = zPls1[2];
    outputs[Z_RIGHT_PULSE_1_OUTPUT] = zPls1[0];
    outputs[Z_LEFT_PULSE_2_OUTPUT]  = zPls2[2];
    outputs[Z_RIGHT_PULSE_2_OUTPUT] = zPls2[0];
}

float AmalgamEngine::getOutput(int outputId) const {
    if (outputId >= 0 && outputId < NUM_OUTPUTS) {
        return outputs[outputId];
    }
    return 0.f;
}

float AmalgamEngine::getXYLeftAndOutput() const {
    return outputs[X_Y_LEFT_AND_OUTPUT];
}

float AmalgamEngine::getXYLeftXorOutput() const {
    return outputs[X_Y_LEFT_XOR_OUTPUT];
}

float AmalgamEngine::getXYRightAndOutput() const {
    return outputs[X_Y_RIGHT_AND_OUTPUT];
}

float AmalgamEngine::getXYRightXorOutput() const {
    return outputs[X_Y_RIGHT_XOR_OUTPUT];
}

float AmalgamEngine::getZLeftOutput() const {
    return outputs[Z_LEFT_OUTPUT];
}

float AmalgamEngine::getZRightOutput() const {
    return outputs[Z_RIGHT_OUTPUT];
}

float AmalgamEngine::getZAndOutput() const {
    return outputs[Z_AND_OUTPUT];
}

float AmalgamEngine::getZXorOutput() const {
    return outputs[Z_XOR_OUTPUT];
}

float AmalgamEngine::getZLeftPulse1Output() const {
    return outputs[Z_LEFT_PULSE_1_OUTPUT];
}

float AmalgamEngine::getZRightPulse1Output() const {
    return outputs[Z_RIGHT_PULSE_1_OUTPUT];
}

float AmalgamEngine::getZLeftPulse2Output() const {
    return outputs[Z_LEFT_PULSE_2_OUTPUT];
}

float AmalgamEngine::getZRightPulse2Output() const {
    return outputs[Z_RIGHT_PULSE_2_OUTPUT];
}
