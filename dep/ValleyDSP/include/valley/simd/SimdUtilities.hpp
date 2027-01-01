#pragma once

#include <cstdint>

#include "Simd.hpp"

namespace valley::simd {

// =============================================================================
// Portable Vector Transcendentals (Implemented via Float4 / Int4 / Mask4)
// =============================================================================

inline Float4 exp(Float4 x) noexcept {
    constexpr float kExpHi = 88.3762626647949f;
    constexpr float kExpLo = -88.3762626647949f;
    constexpr float kLog2E = 1.44269504088896341f;
    constexpr float kLn2Hi = 0.693359375f;
    constexpr float kLn2Lo = -2.12194440e-4f;

    const Float4 one(1.0f);
    const Mask4 nanMask = (x != x);
    const Mask4 underflowMask = (x <= Float4(kExpLo));
    const Float4 xc = clamp(x, Float4(kExpLo), Float4(kExpHi));

    // Range reduction: xc = r + fn * ln(2), with r in [-ln(2)/2, +ln(2)/2].
    Float4 fx = xc * Float4(kLog2E) + Float4(0.5f);
    const Int4 emm0 = truncToInt(fx);
    const Float4 tmp = toFloat(emm0);
    fx = tmp - (one & (tmp > fx));

    const Float4 r = (xc - fx * Float4(kLn2Hi)) - fx * Float4(kLn2Lo);
    const Float4 z = r * r;

    Float4 y(1.9875691500e-4f);
    y = y * r + Float4(1.3981999507e-3f);
    y = y * r + Float4(8.3334519073e-3f);
    y = y * r + Float4(4.1665795894e-2f);
    y = y * r + Float4(1.6666665459e-1f);
    y = y * r + Float4(5.0000001201e-1f);
    y = y * z + r + one;

    const Int4 n = clamp(truncToInt(fx), Int4(-127), Int4(127));
    const Float4 pow2n = bitcastToFloat(shiftLeft<23>(n + Int4(0x7f)));
    return select(nanMask, x, select(underflowMask, Float4::zero(), y * pow2n));
}

inline Float4 log(Float4 x) noexcept {
    constexpr std::int32_t kMinNormBits = 0x00800000;
    constexpr std::int32_t kInvExpMask = static_cast<std::int32_t>(~0x7f800000u);
    constexpr float kSqrtHalf = 0.707106781186547524f;
    constexpr float kLn2Hi = 0.693359375f;
    constexpr float kLn2Lo = -2.12194440e-4f;

    const Float4 one(1.0f);
    const Mask4 invalidMask = ~(x > Float4::zero());

    // Clamp away subnormals and non-positive values prior to IEEE-754 exponent unpack.
    x = max(x, bitcastToFloat(Int4(kMinNormBits)));

    const Int4 emm0 = shiftRightLogical<23>(bitcastToInt(x)) - Int4(0x7f);
    x = (x & bitcastToFloat(Int4(kInvExpMask))) | Float4(0.5f);

    Float4 e = toFloat(emm0) + one;

    const Mask4 mask = (x < Float4(kSqrtHalf));
    const Float4 tmp = x & mask;
    x = x - one;
    e = e - (one & mask);
    x = x + tmp;

    const Float4 z = x * x;

    Float4 y(7.0376836292e-2f);
    y = y * x + Float4(-1.1514610310e-1f);
    y = y * x + Float4(1.1676998740e-1f);
    y = y * x + Float4(-1.2420140846e-1f);
    y = y * x + Float4(1.4249322787e-1f);
    y = y * x + Float4(-1.6668057665e-1f);
    y = y * x + Float4(2.0000714765e-1f);
    y = y * x + Float4(-2.4999993993e-1f);
    y = y * x + Float4(3.3333331174e-1f);
    y = y * x * z;

    y = y + e * Float4(kLn2Lo);
    y = y - z * Float4(0.5f);

    const Float4 result = x + y + e * Float4(kLn2Hi);
    return result | invalidMask;
}

inline Float4 pow(Float4 base, Float4 exponent) noexcept {
    return exp(exponent * log(base));
}

inline Float4 pitchToFreq(Float4 pitch) noexcept {
    const Float4 pitchLog = pitch * Float4(0.6931471806f);
    return Float4(261.6255f) * exp(pitchLog);
}

// =============================================================================
// Ported Taylor Polynomial Approximations
// =============================================================================

inline Float4 sine(Float4 x) noexcept {
    constexpr float k1F3 = static_cast<float>(0.1666666667);
    constexpr float k1F5 = static_cast<float>(0.008333333333);
    constexpr float k1F7 = static_cast<float>(0.0001984126984);
    constexpr float k1F9 = static_cast<float>(0.000002755731922);

    const Float4 x2 = x * x;
    const Float4 x3 = x2 * x;
    const Float4 x5 = x2 * x3;
    const Float4 x7 = x2 * x5;
    const Float4 x9 = x2 * x7;
    Float4 out = x - x3 * Float4(k1F3);
    out = out + x5 * Float4(k1F5);
    out = out - x7 * Float4(k1F7);
    return out + x9 * Float4(k1F9);
}

inline Float4 cosine(Float4 x) noexcept {
    constexpr float k1F2 = static_cast<float>(0.5);
    constexpr float k1F4 = static_cast<float>(0.04166666667);
    constexpr float k1F6 = static_cast<float>(0.001388888889);
    constexpr float k1F8 = static_cast<float>(0.0000248015873);

    const Float4 x2 = x * x;
    const Float4 x4 = x2 * x2;
    const Float4 x6 = x4 * x2;
    const Float4 x8 = x6 * x2;
    Float4 out = Float4(1.0f) - x2 * Float4(k1F2);
    out = out + x4 * Float4(k1F4);
    out = out - x6 * Float4(k1F6);
    return out + x8 * Float4(k1F8);
}

inline Float4 expApprox(Float4 x) noexcept {
    constexpr float k1F2 = static_cast<float>(0.5);
    constexpr float k1F3 = static_cast<float>(0.1666666667);
    constexpr float k1F4 = static_cast<float>(0.04166666667);
    constexpr float k1F5 = static_cast<float>(0.008333333333);
    constexpr float k1F6 = static_cast<float>(0.001388888889);
    constexpr float k1F7 = static_cast<float>(0.0001984126984);
    constexpr float k1F8 = static_cast<float>(0.0000248015873);

    const Float4 x2 = x * x;
    const Float4 x3 = x2 * x;
    const Float4 x4 = x2 * x2;
    const Float4 x5 = x2 * x3;
    const Float4 x6 = x2 * x4;
    const Float4 x7 = x2 * x5;
    const Float4 x8 = x2 * x6;
    Float4 out = Float4(1.0f) + x;
    out = out + x2 * Float4(k1F2);
    out = out + x3 * Float4(k1F3);
    out = out + x4 * Float4(k1F4);
    out = out + x5 * Float4(k1F5);
    out = out + x6 * Float4(k1F6);
    out = out + x7 * Float4(k1F7);
    return out + x8 * Float4(k1F8);
}

// =============================================================================
// Ported DSP Shaping & Interpolation Helpers
// =============================================================================

inline Float4 linterp(Float4 a, Float4 b, Float4 frac) noexcept {
    return a + frac * (b - a);
}

inline Float4 posRectify(Float4 a) noexcept {
    return max(a, Float4::zero());
}

inline Float4 negRectify(Float4 a) noexcept {
    return min(a, Float4::zero());
}

inline Float4 mirror(Float4 a, Float4 f) noexcept {
    const Float4 ones(1.0f);
    const Float4 twos(2.0f);
    const Float4 half(0.5f);

    Float4 x = a * twos - ones;
    x = x * (abs(f) * Float4(9.0f) + ones);
    x = (x + ones) * half;
    x = abs(x);
    x = x * half;
    const Int4 xInt = truncToInt(x);
    const Float4 xIntF = toFloat(xInt);
    x = x - xIntF;

    Float4 y = a * twos - ones;
    y = y * (abs(f) * Float4(9.0f) + ones);
    y = (y + ones) * half;
    y = abs(y);
    const Int4 yInt = truncToInt(y);
    const Float4 yIntF = toFloat(yInt);
    const Float4 z = y - yIntF;

    return select(x >= half, ones - z, z);
}

inline Float4 pinch(Float4 a, Float4 f) noexcept {
    const Float4 ones(1.0f);
    const Float4 half(0.5f);

    Float4 x = (ones - f) * half;
    const Mask4 mask = (a < x);

    const Float4 denom = (mask & x) + ((~mask) & (ones - x));
    const Float4 m = half / denom;
    const Float4 c = half - m * x;

    x = m * a + ((~mask) & c);
    return x;
}

inline Float4 tilt(Float4 a, Float4 f) noexcept {
    const Float4 three(3.0f);
    Float4 x = f * three;
    x = abs(x);
    x = x + Float4(1.0f);
    x = a * x;
    const Mask4 mask = (f < Float4::zero());
    x = x + (mask & (f * three));
    return x;
}

inline Float4 lean(Float4 a, Float4 f) noexcept {
    const Float4 ones(1.0f);
    const Mask4 mask = (f < Float4::zero());
    Float4 x = select(mask, ones - a, a);
    x = x * x;
    x = x * x;
    const Float4 xx = select(mask, ones - x, x);
    const Float4 ff = select(mask, f * Float4(-1.0f), f);
    return linterp(a, xx, ff);
}

inline Float4 twist(Float4 a, Float4 f) noexcept {
    const Float4 ones(1.0f);
    const Float4 negHalf(-0.5f);
    const Float4 fVec = f * Float4(1.98f) + ones;
    const Mask4 midMask = (a > Float4(0.333333f)) & (a <= Float4(0.666666f));
    const Mask4 highMask = (a > Float4(0.666666f));

    const Float4 k = fVec * negHalf + Float4(1.5f);
    const Float4 x1 = a * k;
    const Float4 x2 = a * fVec + (fVec - ones) * negHalf;
    Float4 out = x1;
    out = select(midMask, x2, out);
    return select(highMask, x1 + (ones - k), out);
}

inline Float4 wrap(Float4 a, Float4 f) noexcept {
    const Float4 x = a * (abs(f) * Float4(8.0f) + Float4(1.0f));
    const Int4 xInt = truncToInt(x);
    const Float4 xIntF = toFloat(xInt);
    return x - xIntF;
}

inline Float4 wrap1(Float4 a) noexcept {
    const Int4 aInt = truncToInt(a);
    const Float4 aIntF = toFloat(aInt);
    return a - aIntF;
}

inline Float4 circle(Float4 a) noexcept {
    const Float4 half(0.5f);
    const Float4 two(2.0f);

    Float4 pos = posRectify(a);
    Float4 neg = negRectify(a);
    Float4 shifts = pos * half + half;
    Int4 shiftsI = truncToInt(shifts);
    shifts = toFloat(shiftsI) * two;
    pos = pos - shifts;

    shifts = abs(neg) * half + half;
    shiftsI = truncToInt(shifts);
    shifts = toFloat(shiftsI) * two;
    neg = neg + shifts;
    return pos + neg;
}

inline Float4 reflect(Float4 a, Float4 f) noexcept {
    return select(a > f, Float4(1.0f) - a, a);
}

inline Float4 pulse(Float4 a, Float4 f) noexcept {
    const Float4 half(0.5f);
    Float4 x = a * half;
    x = x * (abs(f) * Float4(8.0f) + Float4(1.0f));
    const Int4 xInt = truncToInt(x);
    const Float4 xIntF = toFloat(xInt);
    x = x - xIntF;
    return select(x > half, Float4::zero(), a);
}

inline Float4 step4(Float4 a, Float4 f) noexcept {
    const Float4 four(4.0f);
    const Float4 aScale = a * four;
    const Int4 aInt = truncToInt(aScale);
    Float4 aIntF = toFloat(aInt);
    aIntF = aIntF / four;
    return linterp(a, aIntF, abs(f));
}

inline Float4 step8(Float4 a, Float4 f) noexcept {
    const Float4 eight(8.0f);
    const Float4 aScale = a * eight;
    const Int4 aInt = truncToInt(aScale);
    Float4 aIntF = toFloat(aInt);
    aIntF = aIntF / eight;
    return linterp(a, aIntF, abs(f));
}

inline Float4 step16(Float4 a, Float4 f) noexcept {
    const Float4 sixteen(16.0f);
    const Float4 aScale = a * sixteen;
    const Int4 aInt = truncToInt(aScale);
    Float4 aIntF = toFloat(aInt);
    aIntF = aIntF / sixteen;
    return linterp(a, aIntF, abs(f));
}

inline Float4 varStep(Float4 a, Float4 f) noexcept {
    const Float4 sixtyFour(64.0f);
    const Float4 absF = abs(f);
    Float4 ff = sixtyFour - absF * sixtyFour;
    const Float4 aScale = a * ff;
    const Int4 aInt = truncToInt(aScale);
    Float4 aIntF = toFloat(aInt);
    aIntF = aIntF / ff;
    ff = absF * Float4(100.0f);
    ff = clamp(ff, Float4::zero(), Float4(1.0f));
    return linterp(a, aIntF, ff);
}

inline Float4 polyblep(Float4 t, Float4 dt) noexcept {
    const Float4 ones(1.0f);
    const Mask4 lowMask = (t < dt);
    const Mask4 highMask = (t > (ones - dt));

    Float4 tVec = t - (ones & highMask);
    tVec = tVec / dt;
    const Float4 ttVec = tVec * tVec;
    tVec = tVec + tVec;
    const Float4 yVec = ((tVec - ttVec) - ones) & lowMask;
    return select(highMask, (tVec + ttVec) + ones, yVec);
}

} // namespace valley::simd
