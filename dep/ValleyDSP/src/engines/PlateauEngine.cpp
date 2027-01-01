#include <valley/engines/PlateauEngine.hpp>
#include <cmath>

PlateauEngine::PlateauEngine(float sampleRate)
    : reverb(192000, 16, sizeMax) {
    reverb.setSampleRate(sampleRate);
    envelope.setSampleRate(sampleRate);
    envelope.setTime(0.004f);
    envelope.currentValue = 1.f;
    setDecay(0.54995f);
    setModSpeed(0.f);
    setModShape(0.5f);
    setModDepth(0.5f);
}

void PlateauEngine::setSampleRate(float sampleRate) {
    reverb.setSampleRate(sampleRate);
    envelope.setSampleRate(sampleRate);
}

void PlateauEngine::setDry(float dryLevel) {
    dry = clip(dryLevel, 0.f, 1.f);
}

void PlateauEngine::setWet(float wetLevel) {
    wet = clip(wetLevel, 0.f, 1.f) * 10.f;
}

void PlateauEngine::setPreDelay(float preDelaySeconds) {
    preDelay = preDelaySeconds;
}

void PlateauEngine::setPreDelayCV(float cvVolts) {
    preDelayCV = cvVolts;
}

void PlateauEngine::setPreDelayCVSensitivity(int state) {
    preDelayCVSensState = state;
}

int PlateauEngine::getPreDelayCVSensitivity() const {
    return preDelayCVSensState;
}

void PlateauEngine::setSize(float normalizedSize) {
    sizeInput = normalizedSize;
}

void PlateauEngine::setTunedMode(bool enabled) {
    tuned = enabled;
}

bool PlateauEngine::getTunedMode() const {
    return tuned;
}

void PlateauEngine::setDiffusion(float diffusionValue) {
    diffusion = clip(diffusionValue, 0.f, 10.f);
}

void PlateauEngine::setDecay(float decayValue) {
    float d = clip(decayValue, decayMin, decayMax);
    d = 1.f - d;
    decay = 1.f - d * d;
}

void PlateauEngine::setInputDampLow(float pitch) {
    inputDampLow = clip(pitch, 0.f, 10.f);
}

void PlateauEngine::setInputDampHigh(float pitch) {
    inputDampHigh = clip(pitch, 0.f, 10.f);
}

void PlateauEngine::setReverbDampLow(float pitch) {
    reverbDampLow = clip(pitch, 0.f, 10.f);
}

void PlateauEngine::setReverbDampHigh(float pitch) {
    reverbDampHigh = clip(pitch, 0.f, 10.f);
}

void PlateauEngine::setDiffuseInput(bool enabled) {
    diffuseInput = enabled;
}

bool PlateauEngine::getDiffuseInput() const {
    return diffuseInput;
}

void PlateauEngine::setModSpeed(float normalizedSpeed) {
    float speed = clip(normalizedSpeed, modSpeedMin, modSpeedMax);
    speed *= speed;
    modSpeed = speed * 99.f + 1.f;
}

void PlateauEngine::setModShape(float normalizedShape) {
    float shape = scale(normalizedShape, 0.f, 1.f, modShapeMin, modShapeMax);
    modShape = clip(shape, modShapeMin, modShapeMax);
}

void PlateauEngine::setModDepth(float depth) {
    modDepth = clip(depth, modDepthMin, modDepthMax);
}

void PlateauEngine::setInputSensitivity(int state) {
    inputSensitivityState = state;
}

int PlateauEngine::getInputSensitivity() const {
    return inputSensitivityState;
}

void PlateauEngine::setOutputSaturation(bool enabled) {
    softDriveOutput = enabled;
}

bool PlateauEngine::getOutputSaturation() const {
    return softDriveOutput;
}

void PlateauEngine::setFreezeToggle(bool toggle) {
    freezeToggle = toggle;
}

bool PlateauEngine::getFreezeToggle() const {
    return freezeToggle;
}

void PlateauEngine::setFreezeState(bool freezeState) {
    freeze = freezeState;
}

void PlateauEngine::setFreezeInput(bool high) {
    freezeInputHigh = high;
}

void PlateauEngine::setClearInput(bool high) {
    clearInputHigh = high;
}

bool PlateauEngine::isFrozen() const {
    return freeze;
}

bool PlateauEngine::isClearing() const {
    return clear;
}

bool PlateauEngine::isCleared() const {
    return cleared;
}

void PlateauEngine::process(float leftIn, float rightIn,
                            bool leftConnected, bool rightConnected) {
    // Freeze state machine
    if (freezeInputHigh && !freezeButtonState) {
        freeze = freezeToggle ? !freeze : true;
        freezeButtonState = true;
    } else if (!freezeInputHigh && freezeButtonState) {
        freeze = freezeToggle ? freeze : false;
        freezeButtonState = false;
    }

    if (freeze && !frozen) {
        frozen = true;
        reverb.freeze(frozen);
    } else if (!freeze && frozen) {
        frozen = false;
        reverb.freeze(frozen);
    }

    // Clear fade state machine
    if (clearInputHigh && !clear && cleared) {
        cleared = false;
        clear = true;
    } else if (!clearInputHigh && cleared) {
        clear = false;
    }

    if (clear) {
        if (!cleared && !fadeOut && !fadeIn) {
            fadeOut = true;
            envelope.setStartEndPoints(1.f, 0.f);
            envelope.trigger();
        }
        if (fadeOut && envelope.justFinished) {
            reverb.clear();
            fadeOut = false;
            fadeIn = true;
            envelope.setStartEndPoints(0.f, 1.f);
            envelope.trigger();
        }
        if (fadeIn && envelope.justFinished) {
            fadeIn = false;
            cleared = true;
            envelope.currentValue = 1.f;
        }
    }
    envelope.process();

    // Pre-delay and size scaling
    const float preDelayCVSens = (preDelayCVSensState == 1) ? preDelayLowSens : preDelayNormSens;
    const float effectivePreDelay =
        preDelay + 0.5f * (std::pow(2.f, preDelayCV * preDelayCVSens) - 1.f);

    float effectiveSize = sizeInput;
    if (tuned) {
        effectiveSize = sizeMin * std::pow(2.f, effectiveSize * 5.f);
        effectiveSize = clip(effectiveSize, sizeMin, 2.5f);
    } else {
        effectiveSize *= effectiveSize;
        effectiveSize = scale(effectiveSize, 0.f, 1.f, 0.01f, sizeMax);
        effectiveSize = clip(effectiveSize, 0.01f, sizeMax);
    }

    // Mono normalling and input clamping
    if (!leftConnected && rightConnected) {
        leftIn = rightIn;
    } else if (leftConnected && !rightConnected) {
        rightIn = leftIn;
    }
    leftIn = clip(leftIn, -10.f, 10.f);
    rightIn = clip(rightIn, -10.f, 10.f);

    const float inputSensitivity = inputSensitivityState ? minus18dBGain : zerodBGain;

    reverb.setTimeScale(effectiveSize);
    reverb.setPreDelay(clip(effectivePreDelay, 0.f, 1.f));
    reverb.setInputFilterLowCutoffPitch(inputDampLow);
    reverb.setInputFilterHighCutoffPitch(inputDampHigh);
    reverb.enableInputDiffusion(diffuseInput);
    reverb.setDecay(decay);
    reverb.setTankDiffusion(diffusion);
    reverb.setTankFilterLowCutFrequency(reverbDampLow);
    reverb.setTankFilterHighCutFrequency(reverbDampHigh);
    reverb.setTankModSpeed(modSpeed);
    reverb.setTankModDepth(modDepth);
    reverb.setTankModShape(modShape);

    reverb.process(leftIn * minus20dBGain * inputSensitivity * envelope.currentValue,
                   rightIn * minus20dBGain * inputSensitivity * envelope.currentValue);

    const float outL =
        leftIn * dry + static_cast<float>(reverb.getLeftOutput()) * wet * envelope.currentValue;
    const float outR =
        rightIn * dry + static_cast<float>(reverb.getRightOutput()) * wet * envelope.currentValue;

    if (softDriveOutput) {
        leftOutput = tanhDriveSignal(outL * saturatorPreGain, saturatorDrive) * saturatorPostGain;
        rightOutput = tanhDriveSignal(outR * saturatorPreGain, saturatorDrive) * saturatorPostGain;
    } else {
        leftOutput = clip(outL, -10.f, 10.f);
        rightOutput = clip(outR, -10.f, 10.f);
    }
}

float PlateauEngine::getLeftOutput() const {
    return leftOutput;
}

float PlateauEngine::getRightOutput() const {
    return rightOutput;
}
