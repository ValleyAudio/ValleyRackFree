#pragma once

#include <valley/dsp/modulation/LinearEnvelope.hpp>
#include <valley/dsp/shaping/NonLinear.hpp>
#include <valley/engines/Dattorro.hpp>
#include <valley/utilities/Utilities.hpp>

class PlateauEngine {
public:
    static constexpr float preDelayNormSens = 0.1f;
    static constexpr float preDelayLowSens = 0.05f;
    static constexpr float sizeMin = 0.0025f;
    static constexpr float sizeMax = 4.0f;
    static constexpr float decayMin = 0.1f;
    static constexpr float decayMax = 0.9999f;
    static constexpr float modSpeedMin = 0.f;
    static constexpr float modSpeedMax = 1.f;
    static constexpr float modDepthMin = 0.f;
    static constexpr float modDepthMax = 16.f;
    static constexpr float modShapeMin = 0.001f;
    static constexpr float modShapeMax = 0.999f;

    static constexpr float minus20dBGain = 0.1f;
    static constexpr float minus18dBGain = 0.12589254f;
    static constexpr float zerodBGain = 1.f;

    static constexpr float saturatorPreGain = 0.111f;
    static constexpr float saturatorDrive = 0.95f;
    static constexpr float saturatorPostGain = 9.999f;

    explicit PlateauEngine(float sampleRate = 44100.f);

    void setSampleRate(float sampleRate);

    void setDry(float dryLevel);
    void setWet(float wetLevel);
    void setPreDelay(float preDelaySeconds);
    void setPreDelayCV(float cvVolts);
    void setPreDelayCVSensitivity(int state);
    int getPreDelayCVSensitivity() const;

    void setSize(float normalizedSize);
    void setTunedMode(bool enabled);
    bool getTunedMode() const;

    void setDiffusion(float diffusionValue);
    void setDecay(float decayValue);

    void setInputDampLow(float pitch);
    void setInputDampHigh(float pitch);
    void setReverbDampLow(float pitch);
    void setReverbDampHigh(float pitch);
    void setDiffuseInput(bool enabled);
    bool getDiffuseInput() const;

    void setModSpeed(float normalizedSpeed);
    void setModShape(float normalizedShape);
    void setModDepth(float depth);

    void setInputSensitivity(int state);
    int getInputSensitivity() const;
    void setOutputSaturation(bool enabled);
    bool getOutputSaturation() const;

    void setFreezeToggle(bool toggle);
    bool getFreezeToggle() const;
    void setFreezeState(bool freezeState);
    void setFreezeInput(bool high);
    void setClearInput(bool high);

    bool isFrozen() const;
    bool isClearing() const;
    bool isCleared() const;

    void process(float leftIn, float rightIn,
                 bool leftConnected = true, bool rightConnected = true);

    float getLeftOutput() const;
    float getRightOutput() const;

private:
    Dattorro reverb;
    LinearEnvelope envelope;

    float dry = 1.f;
    float wet = 5.f;
    float preDelay = 0.f;
    float preDelayCV = 0.f;
    int preDelayCVSensState = 0;

    float sizeInput = 0.5f;
    bool tuned = false;
    float diffusion = 10.f;
    float decay = 0.797455f;

    float inputDampLow = 0.f;
    float inputDampHigh = 10.f;
    float reverbDampLow = 0.f;
    float reverbDampHigh = 10.f;
    bool diffuseInput = true;

    float modSpeed = 1.f;
    float modShape = 0.5f;
    float modDepth = 0.5f;

    int inputSensitivityState = 0;
    bool softDriveOutput = false;

    bool freezeToggle = false;
    bool freezeInputHigh = false;
    bool freezeButtonState = false;
    bool freeze = false;
    bool frozen = false;

    bool clearInputHigh = false;
    bool clear = false;
    bool cleared = true;
    bool fadeOut = false;
    bool fadeIn = false;

    float leftOutput = 0.f;
    float rightOutput = 0.f;
};
