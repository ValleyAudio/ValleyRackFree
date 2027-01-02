#pragma once

#include <valley/dsp/filters/OnePoleFilters.hpp>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>
#include <valley/dsp/shaping/NonLinear.hpp>
#include <valley/dsp/shaping/VecNonLinear.hpp>
#include <valley/engines/VecAmalgam.hpp>
#include <valley/simd/Simd.hpp>
#include <valley/utilities/Utilities.hpp>

class AmalgamEngine {
public:
    enum OutputIds {
        X_Y_LEFT_AND_OUTPUT,
        X_Y_LEFT_XOR_OUTPUT,
        X_Y_RIGHT_AND_OUTPUT,
        X_Y_RIGHT_XOR_OUTPUT,
        Z_LEFT_OUTPUT,
        Z_RIGHT_OUTPUT,
        Z_AND_OUTPUT,
        Z_XOR_OUTPUT,
        Z_LEFT_PULSE_1_OUTPUT,
        Z_RIGHT_PULSE_1_OUTPUT,
        Z_LEFT_PULSE_2_OUTPUT,
        Z_RIGHT_PULSE_2_OUTPUT,
        NUM_OUTPUTS
    };

    explicit AmalgamEngine(float sampleRate = 44100.f);

    void setSampleRate(float sampleRate);

    void setMode(int newMode);
    int getMode() const;

    void setXGain(float gain);
    void setYGain(float gain);
    void setParamA(float value);
    void setParamB(float value);
    void setDCCoupled(bool enabled);
    bool isDCCoupled() const;

    void process(float xLeft, float xRight, float yLeft, float yRight,
                 bool xLeftConnected = true, bool xRightConnected = true,
                 bool yLeftConnected = true, bool yRightConnected = true);

    float getOutput(int outputId) const;
    float getXYLeftAndOutput() const;
    float getXYLeftXorOutput() const;
    float getXYRightAndOutput() const;
    float getXYRightXorOutput() const;
    float getZLeftOutput() const;
    float getZRightOutput() const;
    float getZAndOutput() const;
    float getZXorOutput() const;
    float getZLeftPulse1Output() const;
    float getZRightPulse1Output() const;
    float getZLeftPulse2Output() const;
    float getZRightPulse2Output() const;

private:
    VecAmalgam vecAmalgam;
    VecOnePoleHPFilter xyAndDCFilter;
    VecOnePoleHPFilter xyXorDCFilter;
    VecOnePoleHPFilter zOutDCFilter;
    VecOnePoleHPFilter zPls1DCFilter;
    VecOnePoleHPFilter zPls2DCFilter;
    OnePoleHPFilter zAndDCFilter;
    OnePoleHPFilter zXorDCFilter;

    int mode = VecAmalgam::RING_MOD_1_MODE;
    float xGain = 1.f;
    float yGain = 1.f;
    float paramA = 0.f;
    float paramB = 0.f;
    bool dcCoupled = false;

    float outputs[NUM_OUTPUTS] = {};
};
