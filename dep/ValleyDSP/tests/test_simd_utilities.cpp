#include <doctest.h>

#include "golden_io.hpp"

#include <valley/simd/SimdUtilities.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {

using valley::simd::Float4;
using valley::simd::Int4;
using valley::simd::Mask4;

constexpr float kPiF = 3.14159265358979323846f;

std::string goldenPath(const char* filename) {
    return std::string(VALLEYDSP_GOLDEN_DIR) + "/" + filename;
}

std::uint32_t floatToBits(float f) noexcept {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}

std::array<float, 4> unpackF4(Float4 v) noexcept {
    std::array<float, 4> out{};
    v.storeu(out.data());
    return out;
}

void appendF4(std::vector<float>& out, Float4 v) {
    const auto lanes = unpackF4(v);
    out.push_back(lanes[0]);
    out.push_back(lanes[1]);
    out.push_back(lanes[2]);
    out.push_back(lanes[3]);
}

void appendI4(std::vector<std::int32_t>& out, Int4 v) {
    std::int32_t tmp[4] = {0, 0, 0, 0};
    v.storeu(tmp);
    out.push_back(tmp[0]);
    out.push_back(tmp[1]);
    out.push_back(tmp[2]);
    out.push_back(tmp[3]);
}

void appendMaskBits(std::vector<std::int32_t>& out, Mask4 m) {
    appendI4(out, valley::simd::select(m, Int4(-1), Int4::zero()));
}

double relativeError(float actual, double expected) noexcept {
    const double diff = std::fabs(static_cast<double>(actual) - expected);
    const double denom = std::fabs(expected);
    return (denom > 0.0) ? (diff / denom) : diff;
}

// Scalar reference versions of the exact shaping equations for independent lane verification
float refLinterp(float a, float b, float frac) noexcept {
    return a + frac * (b - a);
}

float refPinch(float a, float f) noexcept {
    const float x = (1.0f - f) * 0.5f;
    const bool lt = (a < x);
    const float denom = lt ? x : (1.0f - x);
    const float m = 0.5f / denom;
    const float c = 0.5f - m * x;
    return m * a + (lt ? 0.0f : c);
}

float refPolyblep(float t, float dt) noexcept {
    if (t < dt) {
        const float u = t / dt;
        return (u + u) - u * u - 1.0f;
    }
    if (t > 1.0f - dt) {
        const float u = (t - 1.0f) / dt;
        return (u + u) + u * u + 1.0f;
    }
    return 0.0f;
}

} // namespace

// ============================================================================
// 1. Exact Replay of Slice 2.2 Golden Fixtures (vec_simd_utilities*.bin)
// ============================================================================

TEST_CASE("valley::simd::SimdUtilities matches Slice 2.2 golden fixtures") {
    std::vector<float> outF;
    std::vector<std::int32_t> outI;
    outF.reserve(2048);
    outI.reserve(512);

    // Mask4::allTrue() (replaces legacy all-ones mask helper)
    appendMaskBits(outI, Mask4::allTrue());

    // linterp (distinct 4 lanes; negative, boundary, fractional, overshoot)
    {
        const Float4 a(-3.5f, -0.25f, 1.0f, 4.75f);
        const Float4 b(2.25f, 5.5f, -1.75f, 10.0f);
        const std::array<Float4, 4> fracs = {
            Float4(-0.25f, 0.0f, 0.5f, 1.0f),
            Float4(0.15f, 0.35f, 0.75f, 1.25f),
            Float4(1.0f, 0.625f, 0.0f, -0.5f),
            Float4(0.001f, 0.333f, 0.667f, 0.999f),
        };
        for (const auto& f : fracs) {
            appendF4(outF, valley::simd::linterp(a, b, f));
        }
    }

    // abs, posRectify, negRectify
    {
        const std::array<Float4, 4> inputs = {
            Float4(-4.5f, -0.001f, 0.0f, 3.25f),
            Float4(1.5f, -2.75f, 0.5f, -0.125f),
            Float4(-100.0f, 0.0f, -1.0f, 100.0f),
            Float4(0.0f, -0.0f, 1e-5f, -1e-5f),
        };
        for (const auto& x : inputs) {
            appendF4(outF, valley::simd::abs(x));
            appendF4(outF, valley::simd::posRectify(x));
            appendF4(outF, valley::simd::negRectify(x));
        }
    }

    // select(cond, b, a) across all key mask patterns (verifies switch -> select translation)
    {
        const Float4 aF(-10.5f, -1.25f, 2.5f, 99.0f);
        const Float4 bF(0.5f, 17.75f, -8.25f, -0.125f);
        const Int4 aI(-1000, -7, 42, 123456);
        const Int4 bI(99, 555, -8888, 0);
        const std::array<std::array<bool, 4>, 6> masks = {{
            {false, false, false, false},
            {true, true, true, true},
            {true, false, true, false},
            {false, true, false, true},
            {true, true, false, false},
            {false, false, true, true},
        }};
        for (const auto& m : masks) {
            const Mask4 mask(m[0], m[1], m[2], m[3]);
            appendF4(outF, valley::simd::select(mask, bF, aF));
            appendI4(outI, valley::simd::select(mask, bI, aI));
        }
    }

    // clamp(Float4) & clamp(Int4)
    {
        const Float4 loF(-2.0f, 0.0f, -0.5f, 1.0f);
        const Float4 hiF(2.0f, 1.0f, 0.5f, 5.0f);
        const std::array<Float4, 4> valsF = {
            Float4(-5.0f, 0.5f, 0.5f, 0.25f),
            Float4(-2.0f, -0.1f, 0.9f, 5.0f),
            Float4(0.0f, 1.0f, -0.5f, 3.25f),
            Float4(7.5f, 2.5f, -1.5f, 12.0f),
        };
        for (const auto& v : valsF) {
            appendF4(outF, valley::simd::clamp(v, loF, hiF));
        }

        const Int4 loI(-10, 0, -5, 100);
        const Int4 hiI(10, 15, 5, 200);
        const std::array<Int4, 4> valsI = {
            Int4(-25, 7, 5, 50),
            Int4(-10, -1, 6, 200),
            Int4(0, 15, -5, 150),
            Int4(99, 100, -100, 999),
        };
        for (const auto& v : valsI) {
            appendI4(outI, valley::simd::clamp(v, loI, hiI));
        }
    }

    // Phase/shaping helpers: mirror, pinch, tilt, lean, twist, wrap, reflect, pulse,
    // step4, step8, step16, varStep
    {
        const std::array<Float4, 5> aVecs = {
            Float4(0.0f, 0.12f, 0.333333f, 0.5f),
            Float4(0.18f, 0.41f, 0.666666f, 0.89f),
            Float4(0.05f, 0.33f, 0.67f, 0.99f),
            Float4(0.25f, 0.5f, 0.75f, 1.0f),
            Float4(0.91f, 0.62f, 0.28f, 0.03f),
        };
        const std::array<Float4, 5> fVecs = {
            Float4(-0.90f, -0.35f, 0.0f, 0.85f),
            Float4(-0.50f, 0.005f, 0.45f, 0.92f),
            Float4(0.0f, -0.004f, 0.25f, -0.75f),
            Float4(0.65f, -0.80f, 0.12f, 0.55f),
            Float4(-0.15f, 0.30f, -0.60f, 0.95f),
        };

        for (std::size_t i = 0; i < aVecs.size(); ++i) {
            const Float4 a = aVecs[i];
            const Float4 f = fVecs[i];
            appendF4(outF, valley::simd::mirror(a, f));
            appendF4(outF, valley::simd::pinch(a, f));
            appendF4(outF, valley::simd::tilt(a, f));
            appendF4(outF, valley::simd::lean(a, f));
            appendF4(outF, valley::simd::twist(a, f));
            appendF4(outF, valley::simd::wrap(a, f));
            appendF4(outF, valley::simd::reflect(a, f));
            appendF4(outF, valley::simd::pulse(a, f));
            appendF4(outF, valley::simd::step4(a, f));
            appendF4(outF, valley::simd::step8(a, f));
            appendF4(outF, valley::simd::step16(a, f));
            appendF4(outF, valley::simd::varStep(a, f));
        }

        // Extra negative/overshoot tests for wrap, tilt, step4/8/16
        const Float4 negA(-0.75f, -0.15f, 0.45f, 1.35f);
        const Float4 mixedF(-0.6f, 0.0f, 0.3f, 0.8f);
        appendF4(outF, valley::simd::wrap(negA, mixedF));
        appendF4(outF, valley::simd::tilt(negA, mixedF));
        appendF4(outF, valley::simd::step4(negA, mixedF));
        appendF4(outF, valley::simd::step8(negA, mixedF));
        appendF4(outF, valley::simd::step16(negA, mixedF));
    }

    // wrap1 & circle
    {
        const std::array<Float4, 5> vals = {
            Float4(-3.75f, -1.0f, 0.0f, 1.35f),
            Float4(-2.25f, -0.5f, 0.999f, 2.5f),
            Float4(-0.999f, -0.001f, 1.0f, 3.85f),
            Float4(-4.1f, -1.5f, 0.25f, 4.9f),
            Float4(0.5f, -1.01f, 1.01f, -2.99f),
        };
        for (const auto& v : vals) {
            appendF4(outF, valley::simd::wrap1(v));
            appendF4(outF, valley::simd::circle(v));
        }
    }

    // polyblep (lowMask, middle, highMask, exact boundaries, mixed across lanes)
    {
        const Float4 dt(0.01f, 0.05f, 0.10f, 0.20f);
        const std::array<Float4, 6> ts = {
            Float4(0.0f, 0.025f, 0.50f, 0.95f),
            Float4(0.005f, 0.05f, 0.90f, 0.99f),
            Float4(0.01f, 0.95f, 0.05f, 0.10f),
            Float4(0.995f, 0.975f, 0.95f, 0.85f),
            Float4(0.50f, 0.001f, 0.999f, 0.199f),
            Float4(1.0f, 0.0f, 0.099f, 0.801f),
        };
        for (const auto& t : ts) {
            appendF4(outF, valley::simd::polyblep(t, dt));
        }
    }

    // sine & cosine Taylor polynomials across [-pi, pi]
    {
        for (int i = 0; i < 16; ++i) {
            const float base = -kPiF + (2.0f * kPiF) * (static_cast<float>(i) / 16.0f);
            const Float4 x(base,
                           base + 0.07f,
                           -base * 0.5f + 0.13f,
                           base * 0.75f - 0.19f);
            appendF4(outF, valley::simd::sine(x));
            appendF4(outF, valley::simd::cosine(x));
        }
        const Float4 corners(-kPiF, -kPiF * 0.5f, 0.0f, kPiF);
        appendF4(outF, valley::simd::sine(corners));
        appendF4(outF, valley::simd::cosine(corners));
    }

    // expApprox (8th-order Taylor polynomial)
    {
        const std::array<Float4, 6> xs = {
            Float4(-3.0f, -1.5f, -0.5f, 0.0f),
            Float4(-2.25f, -0.75f, 0.25f, 1.0f),
            Float4(-0.01f, 0.01f, 0.5f, 1.5f),
            Float4(-3.14159f, -1.0f, -0.1f, -0.001f),
            Float4(0.125f, 0.375f, 0.625f, 0.875f),
            Float4(-1.9f, -0.4f, 0.4f, 1.2f),
        };
        for (const auto& x : xs) {
            appendF4(outF, valley::simd::expApprox(x));
        }
    }

    const std::size_t kShapingAndTaylorCount = outF.size();
    REQUIRE(kShapingAndTaylorCount == 588u);

    // pow (positive base x, negative/zero/positive exponent y)
    {
        const std::array<std::pair<Float4, Float4>, 5> pairs = {{
            {Float4(0.5f, 0.9f, 0.99f, 0.999f), Float4(0.5f, 1.0f, 2.0f, 0.25f)},
            {Float4(10000.0f, 10000.0f, 10000.0f, 10000.0f), Float4(0.0f, -0.25f, -0.65f, -1.0f)},
            {Float4(2.0f, 3.5f, 10.0f, 0.25f), Float4(-2.0f, -0.5f, 0.5f, 1.5f)},
            {Float4(1.0f, 4.0f, 0.1f, 8.0f), Float4(0.0f, 0.5f, -1.0f, 0.333333f)},
            {Float4(0.95f, 0.985f, 0.995f, 0.9995f), Float4(0.91875f, 1.0f, 0.459375f, 1.5f)},
        }};
        for (const auto& p : pairs) {
            appendF4(outF, valley::simd::pow(p.first, p.second));
        }
    }

    const std::size_t kAfterPowCount = outF.size();
    REQUIRE(kAfterPowCount == 608u);

    // pitchToFreq across V/Oct range [-5, +6]
    {
        const std::array<Float4, 5> pitches = {
            Float4(-5.0f, -3.25f, -1.5f, 0.0f),
            Float4(-2.0f, -0.5f, 0.5f, 1.0f),
            Float4(0.0833333f, 0.5833333f, 1.25f, 2.75f),
            Float4(2.0f, 3.5f, 4.75f, 6.0f),
            Float4(-4.12f, -0.07f, 1.33f, 5.15f),
        };
        for (const auto& p : pitches) {
            appendF4(outF, valley::simd::pitchToFreq(p));
        }
    }

    REQUIRE(outF.size() == 628u);
    REQUIRE(outI.size() == 44u);

    // 1. Int32 golden fixture: exact 0 ULP parity
    std::vector<std::int32_t> expectedI;
    REQUIRE(valley::test::readGolden(goldenPath("vec_simd_utilities_int.bin"), expectedI));
    REQUIRE(expectedI.size() == outI.size());
    CHECK(outI == expectedI);

    // 2. Float32 golden fixture:
    //    - Indices [0..587] (arithmetic, selection, clamp, shaping, Taylor): absErr <= 1e-6f
    //    - Indices [588..627] (pow & pitchToFreq vs pre-refactor reference): relErr <= 1e-5f
    std::vector<float> expectedF;
    REQUIRE(valley::test::readGolden(goldenPath("vec_simd_utilities.bin"), expectedF));
    REQUIRE(expectedF.size() == outF.size());

    double maxShapingAbsErr = 0.0;
    for (std::size_t i = 0; i < kShapingAndTaylorCount; ++i) {
        REQUIRE(std::isfinite(outF[i]));
        const double absErr = std::fabs(static_cast<double>(outF[i]) -
                                        static_cast<double>(expectedF[i]));
        maxShapingAbsErr = std::max(maxShapingAbsErr, absErr);
        INFO("Shaping/Taylor golden index " << i << ": expected=" << expectedF[i]
                                            << ", actual=" << outF[i]);
        CHECK(absErr <= 1e-6);
    }

    double maxPowGoldenRelErr = 0.0;
    for (std::size_t i = kShapingAndTaylorCount; i < kAfterPowCount; ++i) {
        REQUIRE(std::isfinite(outF[i]));
        const double relErr = relativeError(outF[i], static_cast<double>(expectedF[i]));
        maxPowGoldenRelErr = std::max(maxPowGoldenRelErr, relErr);
        INFO("pow golden index " << i << ": expected=" << expectedF[i]
                                 << ", actual=" << outF[i]);
        CHECK(relErr <= 1e-5);
    }

    double maxPitchGoldenRelErr = 0.0;
    for (std::size_t i = kAfterPowCount; i < outF.size(); ++i) {
        REQUIRE(std::isfinite(outF[i]));
        const double relErr = relativeError(outF[i], static_cast<double>(expectedF[i]));
        maxPitchGoldenRelErr = std::max(maxPitchGoldenRelErr, relErr);
        INFO("pitchToFreq golden index " << i << ": expected=" << expectedF[i]
                                         << ", actual=" << outF[i]);
        CHECK(relErr <= 1e-5);
    }

    MESSAGE("Golden parity max errors — shaping/Taylor absErr=" << maxShapingAbsErr
            << ", pow relErr=" << maxPowGoldenRelErr
            << ", pitchToFreq relErr=" << maxPitchGoldenRelErr);
}

// ============================================================================
// 2. Dense Accuracy & Extreme-Domain Sweeps for exp / log / pow / pitchToFreq
// ============================================================================

TEST_CASE("valley::simd::exp accuracy sweep and extreme clamping") {
    // Exact identities at +0.0f and -0.0f
    {
        const auto got = unpackF4(valley::simd::exp(Float4(0.0f, -0.0f, 1.0f, -1.0f)));
        CHECK(floatToBits(got[0]) == floatToBits(1.0f));
        CHECK(floatToBits(got[1]) == floatToBits(1.0f));
        CHECK(relativeError(got[2], std::exp(1.0)) <= 1e-5);
        CHECK(relativeError(got[3], std::exp(-1.0)) <= 1e-5);
    }

    // Dense distinct 4-lane sweep over audio/V-Oct/envelope range [-20, 20] and [-85, 87]
    double maxRelErrAudio = 0.0;
    for (int i = -4000; i <= 4000; ++i) {
        const float base = static_cast<float>(i) * 0.005f; // [-20, +20]
        const std::array<float, 4> xs = {
            base,
            base * 0.5f - 0.137f,
            -base * 0.85f + 0.291f,
            base * 0.95f + 0.019f,
        };
        const auto got = unpackF4(valley::simd::exp(Float4(xs[0], xs[1], xs[2], xs[3])));
        for (int lane = 0; lane < 4; ++lane) {
            REQUIRE(std::isfinite(got[lane]));
            REQUIRE(got[lane] > 0.0f);
            const double relErr = relativeError(got[lane], std::exp(static_cast<double>(xs[lane])));
            maxRelErrAudio = std::max(maxRelErrAudio, relErr);
        }
    }
    INFO("exp max relative error on [-20, 20]: " << maxRelErrAudio);
    CHECK(maxRelErrAudio <= 1e-5);

    double maxRelErrWide = 0.0;
    for (int i = 0; i <= 2000; ++i) {
        const float t = static_cast<float>(i) / 2000.0f;
        const std::array<float, 4> xs = {
            -85.0f + 172.0f * t,
            87.0f - 172.0f * t,
            -60.0f + 120.0f * t,
            -10.0f + 20.0f * t,
        };
        const auto got = unpackF4(valley::simd::exp(Float4(xs[0], xs[1], xs[2], xs[3])));
        for (int lane = 0; lane < 4; ++lane) {
            REQUIRE(std::isfinite(got[lane]));
            REQUIRE(got[lane] > 0.0f);
            const double relErr = relativeError(got[lane], std::exp(static_cast<double>(xs[lane])));
            maxRelErrWide = std::max(maxRelErrWide, relErr);
        }
    }
    INFO("exp max relative error on [-85, 87]: " << maxRelErrWide);
    CHECK(maxRelErrWide <= 1e-5);

    // Extreme negative and positive inputs mixed in the same 4-lane vector:
    // Must not trigger UBSan float-to-int overflow, must not produce NaN or Inf,
    // and must return 0.0f cleanly for large negative inputs.
    {
        const Float4 extreme1(-89.0f, -250.0f, -1.0e12f, -std::numeric_limits<float>::max());
        const auto got1 = unpackF4(valley::simd::exp(extreme1));
        for (int lane = 0; lane < 4; ++lane) {
            CHECK(std::isfinite(got1[lane]));
            CHECK(got1[lane] == 0.0f);
            CHECK(!std::signbit(got1[lane]));
        }

        const Float4 extreme2(-1000.0f, 0.0f, 89.0f, 1.0e20f);
        const auto got2 = unpackF4(valley::simd::exp(extreme2));
        CHECK(std::isfinite(got2[0]));
        CHECK(got2[0] == 0.0f);
        CHECK(floatToBits(got2[1]) == floatToBits(1.0f));
        CHECK(std::isfinite(got2[2]));
        CHECK(got2[2] > 1.0e38f);
        CHECK(std::isfinite(got2[3]));
        CHECK(got2[3] == got2[2]);

        const Float4 extreme3(-std::numeric_limits<float>::infinity(),
                              -95.0f,
                              95.0f,
                              std::numeric_limits<float>::max());
        const auto got3 = unpackF4(valley::simd::exp(extreme3));
        CHECK(std::isfinite(got3[0]));
        CHECK(got3[0] == 0.0f);
        CHECK(got3[1] == 0.0f);
        CHECK(std::isfinite(got3[2]));
        CHECK(std::isfinite(got3[3]));
        CHECK(got3[2] > 1.0e38f);
        CHECK(got3[3] == got3[2]);
    }

    // NaN propagation (both +qNaN and -qNaN) without corrupting finite lanes
    {
        const float qnan = std::numeric_limits<float>::quiet_NaN();
        const float negQnan = -qnan;
        const auto gotNan = unpackF4(valley::simd::exp(Float4(qnan, 0.0f, negQnan, 1.0f)));
        CHECK(std::isnan(gotNan[0]));
        CHECK(floatToBits(gotNan[1]) == floatToBits(1.0f));
        CHECK(std::isnan(gotNan[2]));
        CHECK(std::isfinite(gotNan[3]));
        CHECK(relativeError(gotNan[3], std::exp(1.0)) <= 1e-5);
    }

    MESSAGE("exp max relative error (audio [-20,20])=" << maxRelErrAudio
            << ", (wide [-85,87])=" << maxRelErrWide);
}

TEST_CASE("valley::simd::log accuracy sweep and domain handling") {
    // Exact identity log(1.0f) == 0.0f
    {
        const auto got = unpackF4(valley::simd::log(Float4(1.0f, 2.0f, 0.5f, 10.0f)));
        CHECK(floatToBits(got[0]) == floatToBits(0.0f));
        CHECK(relativeError(got[1], std::log(2.0)) <= 1e-5);
        CHECK(relativeError(got[2], std::log(0.5)) <= 1e-5);
        CHECK(relativeError(got[3], std::log(10.0)) <= 1e-5);
    }

    // Dense log-spaced sweep over [1e-8, 1e8] + dense neighborhood around 1.0f and sqrt(0.5)
    double maxRelErr = 0.0;
    for (int i = 0; i <= 4000; ++i) {
        if (i == 2000) {
            continue; // x == 1.0f tested above for exact 0.0f
        }
        const double exp10 = -8.0 + 16.0 * (static_cast<double>(i) / 4000.0);
        const float x0 = static_cast<float>(std::pow(10.0, exp10));
        const float x1 = static_cast<float>(std::pow(10.0, -exp10 * 0.75 + 0.031));
        const float x2 = 0.70710678f * (0.5f + static_cast<float>(i) / 4000.0f);
        const float delta = (static_cast<float>(i - 2000)) * 2.5e-5f;
        const float x3 = 1.0f + ((std::fabs(delta) < 1e-6f) ? 1.5e-5f : delta);

        const std::array<float, 4> xs = {x0, x1, x2, x3};
        const auto got = unpackF4(valley::simd::log(Float4(xs[0], xs[1], xs[2], xs[3])));
        for (int lane = 0; lane < 4; ++lane) {
            REQUIRE(std::isfinite(got[lane]));
            if (xs[lane] == 1.0f) {
                CHECK(got[lane] == 0.0f);
            } else {
                const double relErr =
                    relativeError(got[lane], std::log(static_cast<double>(xs[lane])));
                maxRelErr = std::max(maxRelErr, relErr);
            }
        }
    }
    INFO("log max relative error on [1e-8, 1e8] & near 1.0/sqrt(0.5): " << maxRelErr);
    CHECK(maxRelErr <= 1e-5);

    // Mixed positive, non-positive, and NaN lanes: non-positive and NaN lanes yield NaN
    // without corrupting valid lanes
    {
        const auto got = unpackF4(valley::simd::log(Float4(0.0f, 2.7182818f, -0.0f, -4.5f)));
        CHECK(std::isnan(got[0]));
        CHECK(std::isfinite(got[1]));
        CHECK(relativeError(got[1], std::log(2.718281828459045)) <= 1e-5);
        CHECK(std::isnan(got[2]));
        CHECK(std::isnan(got[3]));

        const float qnan = std::numeric_limits<float>::quiet_NaN();
        const float negQnan = -qnan;
        const auto gotNan = unpackF4(valley::simd::log(Float4(qnan, 1.0f, negQnan, 10.0f)));
        CHECK(std::isnan(gotNan[0]));
        CHECK(floatToBits(gotNan[1]) == floatToBits(0.0f));
        CHECK(std::isnan(gotNan[2]));
        CHECK(std::isfinite(gotNan[3]));
        CHECK(relativeError(gotNan[3], std::log(10.0)) <= 1e-5);
    }

    MESSAGE("log max relative error=" << maxRelErr);
}

TEST_CASE("valley::simd::pow accuracy sweep across audio, envelope, and V/Oct ranges") {
    // Exact identities and implicit scalar broadcast conversion (e.g. VecLoopingADSR pow(lamdaBase, -attack))
    {
        const auto got0 = unpackF4(valley::simd::pow(Float4(0.25f, 1.0f, 3.5f, 10000.0f), Float4::zero()));
        for (int lane = 0; lane < 4; ++lane) {
            CHECK(floatToBits(got0[lane]) == floatToBits(1.0f));
        }

        const auto got1 = unpackF4(valley::simd::pow(Float4(1.0f), Float4(-5.0f, -0.5f, 0.5f, 10.0f)));
        for (int lane = 0; lane < 4; ++lane) {
            CHECK(floatToBits(got1[lane]) == floatToBits(1.0f));
        }

        const Float4 attack(0.0f, 0.25f, 0.65f, 1.0f);
        const auto gotScalarBase = unpackF4(valley::simd::pow(10000.0f, -attack));
        for (int lane = 0; lane < 4; ++lane) {
            const float a = unpackF4(attack)[lane];
            REQUIRE(std::isfinite(gotScalarBase[lane]));
            CHECK(relativeError(gotScalarBase[lane], std::pow(10000.0, -static_cast<double>(a))) <= 1e-5);
        }
    }

    // Dense 2D sweep covering:
    // - V/Oct 2^x over [-10, 10]
    // - VecSegment / VecLPG near-unity envelope rates [0.94, 0.999995]^(44100/sr)
    // - VecLoopingADSR lamdaBase [10..10000]^[-1..0]
    // - General audio bases [0.01..100]^[-2..2]
    double maxRelErr = 0.0;

    for (int i = -2000; i <= 2000; ++i) {
        const float voct = static_cast<float>(i) * 0.005f; // [-10, +10]
        const float t01 = static_cast<float>(i + 2000) / 4000.0f; // [0, 1]

        const Float4 bases(2.0f,
                           0.94f + 0.059995f * t01,
                           10.0f + 9990.0f * t01,
                           0.02f + 49.98f * t01);
        const Float4 exps(voct,
                          0.25f + 2.0f * t01,
                          -t01,
                          -2.0f + 4.0f * (1.0f - t01));

        const auto bArr = unpackF4(bases);
        const auto eArr = unpackF4(exps);
        const auto got = unpackF4(valley::simd::pow(bases, exps));
        for (int lane = 0; lane < 4; ++lane) {
            REQUIRE(std::isfinite(got[lane]));
            REQUIRE(got[lane] > 0.0f);
            const double ref = std::pow(static_cast<double>(bArr[lane]),
                                        static_cast<double>(eArr[lane]));
            const double relErr = relativeError(got[lane], ref);
            maxRelErr = std::max(maxRelErr, relErr);
        }
    }

    INFO("pow max relative error across dense sweep: " << maxRelErr);
    CHECK(maxRelErr <= 1e-5);

    // Extreme underflow in pow returns clean 0.0f with zero NaNs/Infs
    {
        const auto got = unpackF4(valley::simd::pow(Float4(0.001f, 0.01f, 0.1f, 2.0f),
                                                    Float4(20.0f, 30.0f, 50.0f, -200.0f)));
        for (int lane = 0; lane < 4; ++lane) {
            CHECK(std::isfinite(got[lane]));
            CHECK(got[lane] == 0.0f);
        }
    }

    // Non-positive bases and NaN inputs consistently produce NaN across all backends
    {
        const float qnan = std::numeric_limits<float>::quiet_NaN();
        const auto gotNonPos = unpackF4(valley::simd::pow(Float4(0.0f, -1.0f, -0.0f, 2.0f),
                                                          Float4(2.0f, 2.0f, 0.5f, 3.0f)));
        CHECK(std::isnan(gotNonPos[0]));
        CHECK(std::isnan(gotNonPos[1]));
        CHECK(std::isnan(gotNonPos[2]));
        CHECK(std::isfinite(gotNonPos[3]));
        CHECK(relativeError(gotNonPos[3], 8.0) <= 1e-5);

        const auto gotNan = unpackF4(valley::simd::pow(Float4(qnan, 2.0f, 3.0f, -qnan),
                                                       Float4(1.0f, qnan, 2.0f, 0.5f)));
        CHECK(std::isnan(gotNan[0]));
        CHECK(std::isnan(gotNan[1]));
        CHECK(std::isfinite(gotNan[2]));
        CHECK(relativeError(gotNan[2], 9.0) <= 1e-5);
        CHECK(std::isnan(gotNan[3]));
    }

    MESSAGE("pow max relative error=" << maxRelErr);
}

TEST_CASE("valley::simd::pitchToFreq accuracy sweep over [-10, 10] V/Oct") {
    // 0 V == C4 (261.6255 Hz)
    {
        const auto got = unpackF4(valley::simd::pitchToFreq(Float4(0.0f, 1.0f, -1.0f, 2.0f)));
        CHECK(floatToBits(got[0]) == floatToBits(261.6255f));
        CHECK(relativeError(got[1], 261.6255 * 2.0) <= 1e-5);
        CHECK(relativeError(got[2], 261.6255 * 0.5) <= 1e-5);
        CHECK(relativeError(got[3], 261.6255 * 4.0) <= 1e-5);
    }

    double maxRelErr = 0.0;
    float prevLane0 = 0.0f;

    for (int i = -5000; i <= 5000; ++i) {
        const float p0 = static_cast<float>(i) * 0.002f; // [-10, +10] V/Oct
        const float p1 = std::clamp(p0 + 0.083333336f, -10.0f, 10.0f);
        const float p2 = -p0;
        const float p3 = p0 * 0.5f - 1.37f;

        const std::array<float, 4> ps = {p0, p1, p2, p3};
        const auto got = unpackF4(valley::simd::pitchToFreq(Float4(ps[0], ps[1], ps[2], ps[3])));

        for (int lane = 0; lane < 4; ++lane) {
            REQUIRE(std::isfinite(got[lane]));
            REQUIRE(got[lane] > 0.0f);
            const double ref =
                static_cast<double>(261.6255f) *
                std::exp(static_cast<double>(ps[lane]) * static_cast<double>(0.6931471806f));
            const double relErr = relativeError(got[lane], ref);
            maxRelErr = std::max(maxRelErr, relErr);
        }

        if (i > -5000) {
            CHECK(got[0] > prevLane0);
        }
        prevLane0 = got[0];
    }

    INFO("pitchToFreq max relative error over [-10, 10] V/Oct: " << maxRelErr);
    CHECK(maxRelErr <= 1e-5);
    MESSAGE("pitchToFreq max relative error=" << maxRelErr);
}

// ============================================================================
// 3. Distinct-Lane Translation-Trap & Branch Verification for Shaping Helpers
// ============================================================================

TEST_CASE("valley::simd shaping helpers distinct-lane branch and mask checks") {
    // linterp with distinct per-lane endpoints and fractions
    {
        const Float4 a(-2.0f, 0.0f, 10.0f, 5.0f);
        const Float4 b(6.0f, -4.0f, 20.0f, 5.0f);
        const Float4 t(0.25f, 0.75f, 0.5f, 1.5f);
        const auto got = unpackF4(valley::simd::linterp(a, b, t));
        CHECK(std::fabs(got[0] - refLinterp(-2.0f, 6.0f, 0.25f)) <= 1e-6f);
        CHECK(std::fabs(got[1] - refLinterp(0.0f, -4.0f, 0.75f)) <= 1e-6f);
        CHECK(std::fabs(got[2] - refLinterp(10.0f, 20.0f, 0.5f)) <= 1e-6f);
        CHECK(std::fabs(got[3] - refLinterp(5.0f, 5.0f, 1.5f)) <= 1e-6f);
    }

    // pinch mixed-mask check: exercises both (a < x) true and false branches in one vector
    {
        const Float4 a(0.10f, 0.85f, 0.20f, 0.75f);
        const Float4 f(-0.40f, -0.40f, 0.50f, 0.50f);
        const auto got = unpackF4(valley::simd::pinch(a, f));
        CHECK(std::fabs(got[0] - refPinch(0.10f, -0.40f)) <= 1e-6f);
        CHECK(std::fabs(got[1] - refPinch(0.85f, -0.40f)) <= 1e-6f);
        CHECK(std::fabs(got[2] - refPinch(0.20f, 0.50f)) <= 1e-6f);
        CHECK(std::fabs(got[3] - refPinch(0.75f, 0.50f)) <= 1e-6f);
    }

    // polyblep mixed-branch check: low, middle, high, and boundary in a single Float4
    {
        const Float4 t(0.02f, 0.50f, 0.96f, 0.10f);
        const Float4 dt(0.10f, 0.10f, 0.10f, 0.10f);
        const auto got = unpackF4(valley::simd::polyblep(t, dt));
        CHECK(std::fabs(got[0] - refPolyblep(0.02f, 0.10f)) <= 1e-6f);
        CHECK(std::fabs(got[1] - refPolyblep(0.50f, 0.10f)) <= 1e-6f);
        CHECK(std::fabs(got[2] - refPolyblep(0.96f, 0.10f)) <= 1e-6f);
        CHECK(std::fabs(got[3] - refPolyblep(0.10f, 0.10f)) <= 1e-6f);
    }

    // reflect & pulse mixed true/false select branches in a single Float4
    {
        const auto r = unpackF4(valley::simd::reflect(Float4(0.2f, 0.8f, 0.5f, 0.9f),
                                                      Float4(0.5f, 0.5f, 0.5f, 0.1f)));
        CHECK(std::fabs(r[0] - 0.2f) <= 1e-6f);
        CHECK(std::fabs(r[1] - 0.2f) <= 1e-6f);
        CHECK(std::fabs(r[2] - 0.5f) <= 1e-6f);
        CHECK(std::fabs(r[3] - 0.1f) <= 1e-6f);

        const auto p = unpackF4(valley::simd::pulse(Float4(0.25f, 0.75f, 1.25f, 1.75f),
                                                    Float4::zero()));
        CHECK(std::fabs(p[0] - 0.25f) <= 1e-6f);
        CHECK(std::fabs(p[1] - 0.75f) <= 1e-6f);
        CHECK(std::fabs(p[2] - 0.0f) <= 1e-6f);
        CHECK(std::fabs(p[3] - 0.0f) <= 1e-6f);
    }
}
