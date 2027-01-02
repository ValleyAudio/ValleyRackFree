//
//  Shaper.cpp
//  Shaper - Vectorised waveform shaper
//
//  Created by Dale Johnson on 02/02/2018.
//  Copyright © 2018 Dale Johnson. All rights reserved.
//

#include <valley/dsp/shaping/Shaper.hpp>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

using valley::simd::Float4;
using valley::simd::Int4;
using valley::simd::Mask4;

////////////////////////////////////////////////////////////////////////////////

Shaper::Shaper() {
    output = Float4(0.f);
    noise = Float4(0.f);

    std::srand(static_cast<unsigned int>(std::time(NULL)));
    for (auto& i : z) {
        i = std::rand();
    }

    for (auto& i : w) {
        i = std::rand();
    }

    filter1.setSampleRate(44100.f);
    filter1.setCutoffFreq(40.f);
    filter2.setSampleRate(44100.f);
    filter2.setCutoffFreq(40.f);
}

Float4 Shaper::process(const Float4& a, const Float4& f) {
    switch ((Modes)shapeMode) {
        case BEND_MODE: bend(a, f); break;
        case TILT_MODE: tilt(a, f); break;
        case LEAN_MODE: lean(a, f); break;
        case TWIST_MODE: twist(a, f); break;
        case WRAP_MODE: wrap(a, f); break;
        case MIRROR_MODE: mirror(a, f); break;
        case HARMONICS_MODE: harmonics(a, f); break;
        case WARBLE_MODE: warble(a, f); break;
        case REFLECT_MODE: reflect(a, f); break;
        case PULSE_MODE: pulse(a, f); break;
        case STEP4_MODE: step4(a, f); break;
        case STEP8_MODE: step8(a, f); break;
        case STEP16_MODE: step16(a, f); break;
        case VARSTEP_MODE: varStep(a, f); break;
        case SINEWRAP_MODE: sineWrap(a, f); break; // Dexter stops here
        case BUZZ_X2_MODE: buzzX2(a, f); break;
        case BUZZ_X4_MODE: buzzX4(a, f); break;
        case BUZZ_X8_MODE: buzzX8(a, f); break;
        case WRINKLE_X2_MODE: wrinkleX2(a, f); break;
        case WRINKLE_X4_MODE: wrinkleX4(a, f); break;
        case WRINKLE_X8_MODE: wrinkleX8(a, f); break;
        case SINE_DOWN_X2_MODE: sineDownX2(a, f); break;
        case SINE_DOWN_X4_MODE: sineDownX4(a, f); break;
        case SINE_DOWN_X8_MODE: sineDownX8(a, f); break;
        case SINE_UP_X2_MODE: sineUpX2(a, f); break;
        case SINE_UP_X4_MODE: sineUpX4(a, f); break;
        case SINE_UP_X8_MODE: sineUpX8(a, f); break;
        default: bend(a, f);
    }
    return output;
}

void Shaper::setShapeMode(int newShapeMode) {
    shapeMode = (Modes)newShapeMode;
}

void Shaper::bend(const Float4& a, const Float4& f) {
    Float4 x = (Float4(1.f) - f) * Float4(0.5f);
    Mask4 vMask = (a < x);
    Float4 vDenom = (vMask & x) + ((~vMask) & (Float4(1.f) - x));
    Float4 vM = Float4(0.5f) / vDenom;
    Float4 vC = Float4(0.5f) - (vM * x);
    output = (vM * a) + ((~vMask) & vC);
}

void Shaper::tilt(const Float4& a, const Float4& f) {
    Float4 x = f * Float4(3.f);
    x = valley::simd::abs(x);
    x = x + Float4(1.f);
    x = a * x;
    Mask4 vMask = (f < Float4(0.f));
    output = x + (vMask & (f * Float4(3.f)));
}

void Shaper::lean(const Float4& a, const Float4& f) {
    Float4 x = a * a;
    x = x * x;
    output = valley::simd::linterp(a, x, f);
}

void Shaper::lean2(const Float4& a, const Float4& f) {
    Float4 x = Float4(1.f) - a;
    x = x * x;
    x = x * x;
    x = Float4(1.f) - x;
    output = valley::simd::linterp(a, x, f * Float4(-1.f));
}

void Shaper::twist(const Float4& a, const Float4& f) {
    Float4 fScaled = (f * Float4(1.98f)) + Float4(1.f);
    Mask4 vMidMask = (a > Float4(1.f / 3.f)) & (a <= Float4(2.f / 3.f));
    Mask4 vHighMask = (a > Float4(2.f / 3.f));

    Float4 vK = (fScaled * Float4(-0.5f)) + Float4(1.5f);
    Float4 x1 = a * vK;
    Float4 x2 = (a * fScaled) + ((fScaled - Float4(1.f)) * Float4(-0.5f));
    output = x1;
    output = valley::simd::select(vMidMask, x2, output);
    output = valley::simd::select(vHighMask, x1 + (Float4(1.f) - vK), output);
}

void Shaper::wrap(const Float4& a, const Float4& f) {
    Float4 x = a * ((valley::simd::abs(f) * Float4(8.f)) + Float4(1.f));
    Int4 vXInt = valley::simd::truncToInt(x);
    Float4 vXIntF = valley::simd::toFloat(vXInt);
    output = x - vXIntF;
}

void Shaper::mirror(const Float4& a, const Float4& f) {
    // Make switching phasor
    Float4 x = (a * Float4(2.f)) - Float4(1.f);
    x = x * ((valley::simd::abs(f) * Float4(9.f)) + Float4(1.f));
    x = (x + Float4(1.f)) * Float4(0.5f);
    x = valley::simd::abs(x);
    x = x * Float4(0.5f);
    Int4 vXInt = valley::simd::truncToInt(x);
    Float4 vXIntF = valley::simd::toFloat(vXInt);
    x = x - vXIntF;

    Float4 y = (a * Float4(2.f)) - Float4(1.f);
    y = y * ((valley::simd::abs(f) * Float4(9.f)) + Float4(1.f));
    y = (y + Float4(1.f)) * Float4(0.5f);
    y = valley::simd::abs(y);
    Int4 vYInt = valley::simd::truncToInt(y);
    Float4 vYIntF = valley::simd::toFloat(vYInt);
    Float4 z = y - vYIntF;

    output = valley::simd::select(x > Float4(0.5f), Float4(1.f) - z, z);
}

void Shaper::reflect(const Float4& a, const Float4& f) {
    output = valley::simd::select(a < f, Float4(1.f) - a, a);
}

void Shaper::pulse(const Float4& a, const Float4& f) {
    Float4 x = a * Float4(0.5f);
    x = x * ((valley::simd::abs(f) * Float4(8.f)) + Float4(1.f));
    Int4 vXInt = valley::simd::truncToInt(x);
    Float4 vXIntF = valley::simd::toFloat(vXInt);
    x = x - vXIntF;
    output = valley::simd::select(x > Float4(0.5f), Float4(1.f), a);
}

void Shaper::step4(const Float4& a, const Float4& f) {
    Float4 vAScale = a * Float4(4.f);
    Int4 vAInt = valley::simd::truncToInt(vAScale);
    Float4 vAIntF = valley::simd::toFloat(vAInt);
    vAIntF = vAIntF * Float4(1.f / 4.f);
    output = valley::simd::linterp(a, vAIntF, valley::simd::abs(f));
}

void Shaper::step8(const Float4& a, const Float4& f) {
    Float4 vAScale = a * Float4(8.f);
    Int4 vAInt = valley::simd::truncToInt(vAScale);
    Float4 vAIntF = valley::simd::toFloat(vAInt);
    vAIntF = vAIntF * Float4(1.f / 8.f);
    output = valley::simd::linterp(a, vAIntF, valley::simd::abs(f));
}

void Shaper::step16(const Float4& a, const Float4& f) {
    Float4 vAScale = a * Float4(16.f);
    Int4 vAInt = valley::simd::truncToInt(vAScale);
    Float4 vAIntF = valley::simd::toFloat(vAInt);
    vAIntF = vAIntF * Float4(1.f / 16.f);
    output = valley::simd::linterp(a, vAIntF, valley::simd::abs(f));
}

void Shaper::varStep(const Float4& a, const Float4& f) {
    Float4 absF = valley::simd::abs(f);
    Float4 vFF = Float4(128.f) - (absF * Float4(128.f));
    Float4 vAScale = a * vFF;
    Int4 vAInt = valley::simd::truncToInt(vAScale);
    Float4 vAIntF = valley::simd::toFloat(vAInt);
    vAIntF = vAIntF / vFF;
    vFF = absF * Float4(100.f);
    vFF = valley::simd::clamp(vFF, Float4(0.f), Float4(1.f));
    output = valley::simd::linterp(a, vAIntF, vFF);
}

void Shaper::sineWrap(const Float4& a, const Float4& f) {
    Float4 x = (a * Float4(2.f)) - Float4(1.f);
    Float4 y = valley::simd::max(f, Float4(0.0625f));
    x = valley::simd::circle(x * (y * Float4(8.f)));
    output = valley::simd::sine(x * Float4(static_cast<float>(M_PI)));
    output = (output * Float4(0.5f)) + Float4(0.5f);
    output = valley::simd::linterp(a, output, valley::simd::min(f * Float4(8.f), Float4(1.f)));
}

void Shaper::warble(const Float4& a, const Float4& f) {
    for (int i = 0; i < 4; ++i) {
        random[i] = static_cast<float>(mwcRand(z[i], w[i])) / static_cast<float>(UINT32_MAX);
        random[i] = random[i] * 4.f - 2.f;
    }

    noise = Float4::load(random);
    noise = filter1.process(noise);
    noise = filter2.process(noise);
    Float4 y = a + (noise * f);
    y = valley::simd::circle((y * Float4(2.f)) - Float4(1.f));
    output = (y + Float4(1.f)) * Float4(0.5f);
}

void Shaper::harmonics(const Float4& a, const Float4& f) {
    Float4 vFF = valley::simd::max(f, Float4(0.0625f)) - Float4(0.0625f);
    vFF = vFF * Float4(6.4f);
    Float4 vM = valley::simd::min(f * Float4(16.f), Float4(1.f));

    Int4 vAInt = valley::simd::truncToInt(vFF + Float4(1.f));
    Float4 vAIntF = valley::simd::toFloat(vAInt);

    // First
    Float4 x = a * vAIntF;
    Float4 y = (x * Float4(2.f)) - Float4(1.f);
    y = valley::simd::circle(y);
    Float4 vB = valley::simd::sine(y * Float4(static_cast<float>(M_PI)));

    // Next
    x = a * (vAIntF + Float4(1.f));
    y = (x * Float4(2.f)) - Float4(1.f);
    y = valley::simd::circle(y);
    Float4 vC = valley::simd::sine(y * Float4(static_cast<float>(M_PI)));

    output = valley::simd::linterp(vB, vC, valley::simd::wrap1(vFF));
    output = (output * Float4(0.5f)) + Float4(0.5f);
    output = valley::simd::linterp(a, output, vM);
}

void Shaper::buzzX2(const Float4& a, const Float4& f) {
    Float4 x = valley::simd::circle(a * Float4(2.f));
    output = a + (x * f);
}

void Shaper::buzzX4(const Float4& a, const Float4& f) {
    Float4 x = valley::simd::circle(a * Float4(4.f));
    output = a + (x * f);
}

void Shaper::buzzX8(const Float4& a, const Float4& f) {
    Float4 x = valley::simd::circle(a * Float4(8.f));
    output = a + (x * f);
}

void Shaper::wrinkleX2(const Float4& a, const Float4& f) {
    Float4 x = valley::simd::circle(a * Float4(2.f));
    x = valley::simd::sine(x * Float4(static_cast<float>(M_PI)));
    output = a + (x * f);
    output = valley::simd::circle((output * Float4(2.f)) - Float4(1.f));
    output = (output + Float4(1.f)) * Float4(0.5f);
}

void Shaper::wrinkleX4(const Float4& a, const Float4& f) {
    Float4 x = valley::simd::circle(a * Float4(4.f));
    x = valley::simd::sine(x * Float4(static_cast<float>(M_PI)));
    output = a + (x * f);
    output = valley::simd::circle((output * Float4(2.f)) - Float4(1.f));
    output = (output + Float4(1.f)) * Float4(0.5f);
}

void Shaper::wrinkleX8(const Float4& a, const Float4& f) {
    Float4 x = valley::simd::circle(a * Float4(8.f));
    x = valley::simd::sine(x * Float4(static_cast<float>(M_PI)));
    output = a + (x * f);
    output = valley::simd::circle((output * Float4(2.f)) - Float4(1.f));
    output = (output + Float4(1.f)) * Float4(0.5f);
}

void Shaper::sineDownX2(const Float4& a, const Float4& f) {
    Float4 x = (Float4(1.f) - a) * f;
    Float4 y = valley::simd::circle(a * Float4(2.f));
    y = valley::simd::sine(y * Float4(static_cast<float>(M_PI)));
    y = x * y;
    output = a + y;
    output = valley::simd::circle((output * Float4(2.f)) - Float4(1.f));
    output = (output + Float4(1.f)) * Float4(0.5f);
}

void Shaper::sineDownX4(const Float4& a, const Float4& f) {
    Float4 x = (Float4(1.f) - a) * f;
    Float4 y = valley::simd::circle(a * Float4(4.f));
    y = valley::simd::sine(y * Float4(static_cast<float>(M_PI)));
    y = x * y;
    output = a + y;
    output = valley::simd::circle((output * Float4(2.f)) - Float4(1.f));
    output = (output + Float4(1.f)) * Float4(0.5f);
}

void Shaper::sineDownX8(const Float4& a, const Float4& f) {
    Float4 x = (Float4(1.f) - a) * f;
    Float4 y = valley::simd::circle(a * Float4(8.f));
    y = valley::simd::sine(y * Float4(static_cast<float>(M_PI)));
    y = x * y;
    output = a + y;
    output = valley::simd::circle((output * Float4(2.f)) - Float4(1.f));
    output = (output + Float4(1.f)) * Float4(0.5f);
}

void Shaper::sineUpX2(const Float4& a, const Float4& f) {
    Float4 x = a * f;
    Float4 y = valley::simd::circle(a * Float4(2.f));
    y = valley::simd::sine(y * Float4(static_cast<float>(M_PI)));
    y = x * y;
    output = a + y;
    output = valley::simd::circle((output * Float4(2.f)) - Float4(1.f));
    output = (output + Float4(1.f)) * Float4(0.5f);
}

void Shaper::sineUpX4(const Float4& a, const Float4& f) {
    Float4 x = a * f;
    Float4 y = valley::simd::circle(a * Float4(4.f));
    y = valley::simd::sine(y * Float4(static_cast<float>(M_PI)));
    y = x * y;
    output = a + y;
    output = valley::simd::circle((output * Float4(2.f)) - Float4(1.f));
    output = (output + Float4(1.f)) * Float4(0.5f);
}

void Shaper::sineUpX8(const Float4& a, const Float4& f) {
    Float4 x = a * f;
    Float4 y = valley::simd::circle(a * Float4(8.f));
    y = valley::simd::sine(y * Float4(static_cast<float>(M_PI)));
    y = x * y;
    output = a + y;
    output = valley::simd::circle((output * Float4(2.f)) - Float4(1.f));
    output = (output + Float4(1.f)) * Float4(0.5f);
}
