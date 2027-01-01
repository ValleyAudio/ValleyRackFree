#include <valley/dsp/fx/VecDiodeRingMod.hpp>

using valley::simd::Float4;
using valley::simd::select;

VecDiode::VecDiode() {
    den = Float4(1.f);

    float initPrecision = 0.01f;
    float precision = initPrecision;
    float direction = -1.f;

    float x = 0.f;
    float xMax = 0.999999f;
    float xMin = 0.999998f;
    for(auto i = 0; i < DSJ_VEC_DIODE_TABLE_N; ++i) {
        float setupVB = (float)i / (float)(DSJ_VEC_DIODE_TABLE_N - 1) * 0.75f;
        for(auto j = 0; j < DSJ_VEC_DIODE_TABLE_N; ++j) {
            float hB = 4.f;
            precision = initPrecision;
            direction = -1.f;
            float setupVL = scale((float)j, 0.f, (float)(DSJ_VEC_DIODE_TABLE_N - 1), setupVB, 1.f);
            setupVL = clip(setupVL, setupVB + 0.0001f, 1.f);
            while(true) {
                x = hB * calcLin(1.f, setupVB, setupVL);
                if(x >= xMin && x <= xMax) {
                    break;
                }
                hB += direction * precision;
                if(x < xMin && direction == -1.f) {
                    direction = 1.f;
                    precision *= 0.1f;
                }
                else if(x > xMax && direction == 1.f) {
                    direction = -1.f;
                    precision *= 0.1f;
                }
            }
            makeupGainTable[i][j] = hB;
        }
    }
}

Float4 VecDiode::process(Float4 x) {
    Float4 out = vecCalcNLP(x, vB, vLScaled) & (x > Float4(vB));
    out = select(x > Float4(vLScaled), vecCalcLin(x, vB, vLScaled), out);
    return out * Float4(makeupGain);
}

void VecDiode::setV(float newVB, float newVL) {
    vB = 0.75f * newVB;
    vL = clip(newVL, 0.0f, 1.f);
    vLScaled = scale(vL, 0.0f, 1.f, vB, 1.f);
    vLScaled = clip(vLScaled, vB + 0.001f, 1.f);
    den = Float4(1.f / (2.f * (vLScaled - vB)));
    calcMakeupGain();
}

float VecDiode::calcNLP(float x, float vB, float vL) {
    float num = x - vB;
    num *= num;
    return num / (2 * (vL - vB));
}

float VecDiode::calcLin(float x, float vB, float vL) {
    float num = vL - vB;
    num *= num;
    return x - vL + num / (2 * (vL - vB));
}

Float4 VecDiode::vecCalcNLP(Float4 x, float vB, float vL) {
    (void)vL;
    Float4 num = x - Float4(vB);
    num = num * num;
    return num * den;
}

Float4 VecDiode::vecCalcLin(Float4 x, float vB, float vL) {
    float num = vL - vB;
    num *= num;
    return (x - Float4(vL)) + (Float4(num) * den);
}

float VecDiode::subCalcLin(float vB, float vL) {
    float num = vL - vB;
    num *= num;
    return vL + num / (2 * (vL - vB));
}

void VecDiode::calcMakeupGain() {
    float vBF = scale(vB, 0.001f, 0.75f, 0.f, (float)DSJ_VEC_DIODE_TABLE_N - 1);
    float vLF = scale(vLScaled, vB, 1.f, 0.f, (float)DSJ_VEC_DIODE_TABLE_N - 1);
    int vBI_1 = clip((int)vBF, 0, DSJ_VEC_DIODE_TABLE_N - 1);
    int vLI_1 = clip((int)vLF, 0, DSJ_VEC_DIODE_TABLE_N - 1);
    int vBI_2 = clip(vBI_1 + 1, 0, DSJ_VEC_DIODE_TABLE_N - 1);
    int vLI_2 = clip(vLI_1 + 1, 0, DSJ_VEC_DIODE_TABLE_N - 1);

    vBF -= (float)vBI_1;
    vLF -= (float)vLI_1;

    float lutA = makeupGainTable[vBI_1][vLI_1];
    float lutB = makeupGainTable[vBI_1][vLI_2];
    float lutC = makeupGainTable[vBI_2][vLI_1];
    float lutD = makeupGainTable[vBI_2][vLI_2];

    makeupGain = linterp(linterp(lutA, lutB, vBF),
                         linterp(lutC, lutD, vBF), vLF);
}

Float4 VecDiodeRingMod::process(Float4 x, Float4 y, float vB, float vL) {
    d.setV(vB, vL);
    Float4 b = x * Float4(0.5f);
    Float4 a = y + b;
    b = y - b;
    Float4 negA = Float4(-1.f) * a;
    Float4 negB = Float4(-1.f) * b;
    return (d.process(a) + d.process(negA)) -
           (d.process(b) + d.process(negB));
}
