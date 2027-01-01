#pragma once

#include <valley/simd/Simd.hpp>
#include <valley/utilities/Utilities.hpp>

#define DSJ_VEC_DIODE_TABLE_N 512

class VecDiode {
public:
    VecDiode();
    valley::simd::Float4 process(valley::simd::Float4 x);
    void setV(float vB, float vL);
private:
    valley::simd::Float4 den;

    float vB = 0.f, vL = 0.f, vLScaled = 0.f;
    float makeupGain = 1.f;
    float makeupGainTable[512][512];
    float calcNLP(float x, float vB, float vL);
    float calcLin(float x, float vB, float vL);
    valley::simd::Float4 vecCalcNLP(valley::simd::Float4 x, float vB, float vL);
    valley::simd::Float4 vecCalcLin(valley::simd::Float4 x, float vB, float vL);
    float subCalcLin(float vB, float vL);
    void calcMakeupGain();
};

class VecDiodeRingMod {
public:
    valley::simd::Float4 process(valley::simd::Float4 x, valley::simd::Float4 y, float vB, float vL);
private:
    VecDiode d;
};
