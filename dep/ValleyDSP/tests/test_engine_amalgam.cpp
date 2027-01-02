#include <doctest.h>

#include "golden_io.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <valley/engines/AmalgamEngine.hpp>
#include <valley/engines/VecAmalgam.hpp>

namespace {

using valley::simd::Float4;

std::string goldenPath(const char* filename) {
    return std::string(VALLEYDSP_GOLDEN_DIR) + "/" + filename;
}

double computeMaxAbsError(const std::string& path, const std::vector<float>& actual) {
    std::vector<float> expected;
    REQUIRE(valley::test::readGolden(path, expected));
    REQUIRE(expected.size() == actual.size());
    double maxErr = 0.0;
    for (size_t i = 0; i < actual.size(); ++i) {
        const double err = std::fabs(static_cast<double>(actual[i]) - static_cast<double>(expected[i]));
        if (err > maxErr) {
            maxErr = err;
        }
    }
    return maxErr;
}

inline void appendFloat4(std::vector<float>& out, const Float4& v) {
    alignas(16) float tmp[4] = {};
    v.store(tmp);
    out.push_back(tmp[0]);
    out.push_back(tmp[1]);
    out.push_back(tmp[2]);
    out.push_back(tmp[3]);
}

constexpr std::array<int, 13> kDeterministicAmalgamModes = {
    VecAmalgam::RING_MOD_1_MODE,
    VecAmalgam::RING_MOD_2_MODE,
    VecAmalgam::RING_MOD_3_MODE,
    VecAmalgam::DIODE_RING_MOD_MODE,
    VecAmalgam::MIN_MAX_MODE,
    VecAmalgam::SIGN_SWITCH_1_MODE,
    VecAmalgam::SIGN_SWITCH_2_MODE,
    VecAmalgam::X_FADE_MODE,
    VecAmalgam::ALPHA_PWM_MODE,
    VecAmalgam::BIT_AND_MODE,
    VecAmalgam::BIT_XOR_MODE,
    VecAmalgam::BIT_INTERLEAVE_MODE,
    VecAmalgam::BIT_INTERLEAVE_FLOAT_MODE,
};

} // namespace

TEST_CASE("Engine Amalgam: VecAmalgam golden parity against Slice 2.3 engine_vec_amalgam.bin") {
    std::vector<float> out;
    out.reserve(2944);

    const std::array<std::pair<float, float>, 4> paramPairs = {{
        {0.0f, 0.0f},
        {0.30f, 0.25f},
        {0.68f, 0.60f},
        {0.95f, 0.88f},
    }};

    for (int mode : kDeterministicAmalgamModes) {
        for (float sr : {44100.0f, 48000.0f}) {
            auto va = std::make_unique<VecAmalgam>();
            va->setSampleRate(sr);
            va->setMode(mode);

            for (const auto& pp : paramPairs) {
                for (int s = 0; s < 24; ++s) {
                    const float t = static_cast<float>(s);
                    const Float4 x(
                        0.85f * std::sin(0.23f * t + 0.1f),
                        -0.78f * std::cos(0.31f * t + 0.4f),
                        0.64f * std::sin(0.47f * t - 0.7f),
                        -0.88f * std::sin(0.19f * t + 1.2f));
                    const Float4 y(
                        0.76f * std::cos(0.37f * t - 0.2f),
                        0.82f * std::sin(0.29f * t + 0.9f),
                        -0.71f * std::cos(0.41f * t + 0.3f),
                        0.69f * std::sin(0.53f * t - 0.5f));
                    const Float4 z = va->process(x, y, pp.first, pp.second);
                    if ((s % 4) == 3 || s == 0) {
                        appendFloat4(out, z);
                    }
                }
            }
        }
    }

    // Mode clamping (-5 -> 0 == RING_MOD_1_MODE)
    {
        auto vaClamp = std::make_unique<VecAmalgam>();
        vaClamp->setSampleRate(44100.0f);
        vaClamp->setMode(-5);
        for (int s = 0; s < 8; ++s) {
            const float t = static_cast<float>(s);
            appendFloat4(out, vaClamp->process(Float4(0.3f + 0.05f * t, -0.4f, 0.7f, -0.2f),
                                               Float4(-0.5f, 0.6f, -0.3f, 0.8f),
                                               0.4f, 0.2f));
        }
    }

    const std::string path = goldenPath("engine_vec_amalgam.bin");
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("engine_vec_amalgam.bin max abs error = ", maxErr);
    CHECK(maxErr <= 1e-6);
    valley::test::checkGolden(path, out, 1e-6f);
}

TEST_CASE("Engine Amalgam: VecAmalgam stochastic modes finiteness, bounds, and bitwise invariants") {
    // 1) FLIP_FLOP_MODE: every lane output must equal either x[lane] or y[lane] bit-for-bit, and flip
    {
        auto va = std::make_unique<VecAmalgam>();
        va->setSampleRate(44100.0f);
        va->setMode(VecAmalgam::FLIP_FLOP_MODE);
        int pickedX = 0;
        int pickedY = 0;
        for (int s = 0; s < 256; ++s) {
            const float ph = static_cast<float>(s);
            const float xv[4] = {
                std::sin(0.45f * ph),
                std::sin(0.55f * ph + 0.5f),
                std::sin(0.65f * ph + 1.0f),
                std::sin(0.75f * ph + 1.5f),
            };
            const float yv[4] = {
                std::cos(0.38f * ph) * 0.7f,
                std::cos(0.48f * ph + 0.3f) * 0.7f,
                std::cos(0.58f * ph + 0.8f) * 0.7f,
                std::cos(0.68f * ph + 1.2f) * 0.7f,
            };
            alignas(16) float zv[4] = {};
            va->process(Float4(xv[0], xv[1], xv[2], xv[3]),
                        Float4(yv[0], yv[1], yv[2], yv[3]),
                        0.5f, 0.0f)
                .store(zv);
            for (int lane = 0; lane < 4; ++lane) {
                REQUIRE(std::isfinite(zv[lane]));
                const bool isX = (valley::test::detail::floatToBits(zv[lane]) ==
                                  valley::test::detail::floatToBits(xv[lane]));
                const bool isY = (valley::test::detail::floatToBits(zv[lane]) ==
                                  valley::test::detail::floatToBits(yv[lane]));
                CHECK((isX || isY));
                pickedX += isX ? 1 : 0;
                pickedY += isY ? 1 : 0;
            }
        }
        CHECK(pickedX > 0);
        CHECK(pickedY > 0);
    }

    // 2) BIT_AND_FLOAT_MODE: stochastic jitter mask ANDed with (xDS & yDS);
    //    verify finiteness, exact IEEE-754 bitwise subset invariant (zBits & ~xyAndBits) == 0,
    //    and non-degeneracy across all 4 distinct lanes.
    {
        auto va = std::make_unique<VecAmalgam>();
        va->setSampleRate(44100.0f);
        va->setMode(VecAmalgam::BIT_AND_FLOAT_MODE);
        int nonZeroCount = 0;
        int maskedDiffCount = 0;
        for (int s = 0; s < 128; ++s) {
            const float t = static_cast<float>(s) + 1.0f;
            const Float4 x(0.75f * std::sin(0.21f * t), -0.63f * std::cos(0.33f * t),
                           0.52f * std::sin(0.41f * t), -0.84f * std::cos(0.17f * t));
            const Float4 y(0.68f * std::sin(0.19f * t), -0.71f * std::cos(0.27f * t),
                           0.59f * std::sin(0.39f * t), -0.77f * std::cos(0.23f * t));
            const Float4 z = va->process(x, y, 0.7f, 0.0f);
            const Float4 xyRef = x & y;
            alignas(16) float zv[4] = {};
            alignas(16) float refv[4] = {};
            z.store(zv);
            xyRef.store(refv);
            for (int lane = 0; lane < 4; ++lane) {
                REQUIRE(std::isfinite(zv[lane]));
                const uint32_t zb = valley::test::detail::floatToBits(zv[lane]);
                const uint32_t rb = valley::test::detail::floatToBits(refv[lane]);
                CHECK((zb & ~rb) == 0u);
                if (zb != 0u) {
                    ++nonZeroCount;
                }
                if (zb != rb) {
                    ++maskedDiffCount;
                }
            }
        }
        CHECK(nonZeroCount > 0);
        CHECK(maskedDiffCount > 0);
    }

    // 3) BIT_HACK_FLOAT_MODE (plus upper mode clamping setMode(999) -> BIT_HACK_FLOAT_MODE)
    {
        auto vaFloat = std::make_unique<VecAmalgam>();
        vaFloat->setSampleRate(44100.0f);
        vaFloat->setMode(999);
        int nonZeroFloat = 0;
        for (int s = 0; s < 128; ++s) {
            const float t = static_cast<float>(s);
            const Float4 x(0.8f * std::sin(0.3f * t), -0.7f * std::cos(0.2f * t),
                           0.6f * std::sin(0.5f * t), -0.5f * std::cos(0.4f * t));
            const Float4 y(0.7f * std::cos(0.25f * t), -0.6f * std::sin(0.35f * t),
                           0.5f * std::cos(0.45f * t), -0.8f * std::sin(0.15f * t));
            alignas(16) float zv[4] = {};
            vaFloat->process(x, y, 0.5f, 0.3f).store(zv);
            for (int lane = 0; lane < 4; ++lane) {
                REQUIRE(std::isfinite(zv[lane]));
                CHECK(std::fabs(zv[lane]) < 2.0f);
                if (zv[lane] != 0.0f) {
                    ++nonZeroFloat;
                }
            }
        }
        CHECK(nonZeroFloat > 0);
    }

    // 4) BIT_HACK_MODE (verifies clean c32Vec initialization under ASan/UBSan + bounds + non-degeneracy)
    {
        auto vaInt = std::make_unique<VecAmalgam>();
        vaInt->setSampleRate(44100.0f);
        vaInt->setMode(VecAmalgam::BIT_HACK_MODE);
        int nonZeroInt = 0;
        for (int s = 0; s < 64; ++s) {
            const float t = static_cast<float>(s);
            const Float4 x(0.6f * std::sin(0.3f * t), -0.5f, 0.4f, -0.7f);
            const Float4 y(0.5f, -0.6f * std::cos(0.2f * t), 0.3f, -0.4f);
            alignas(16) float zv[4] = {};
            vaInt->process(x, y, 0.5f, 0.25f).store(zv);
            for (int lane = 0; lane < 4; ++lane) {
                REQUIRE(std::isfinite(zv[lane]));
                CHECK(zv[lane] >= -1.001f);
                CHECK(zv[lane] <= 1.001f);
                if (zv[lane] != 0.0f) {
                    ++nonZeroInt;
                }
            }
        }
        CHECK(nonZeroInt > 0);
    }
}

TEST_CASE("Engine Amalgam: AmalgamEngine golden parity against Slice 2.3 engine_amalgam.bin") {
    std::vector<float> out;
    out.reserve(876);

    auto am = std::make_unique<AmalgamEngine>(44100.0f);

    const float paramACV1 = 2.5f;
    const float paramACV1Param = 0.25f;
    const float paramBCV2 = -2.0f;
    const float paramBCV2Param = 0.2f;

    for (size_t idx = 0; idx < kDeterministicAmalgamModes.size(); ++idx) {
        const int mode = kDeterministicAmalgamModes[idx];
        const bool isIntBitMode = (mode == VecAmalgam::BIT_AND_MODE ||
                                   mode == VecAmalgam::BIT_XOR_MODE ||
                                   mode == VecAmalgam::BIT_INTERLEAVE_MODE);

        const float aParam = 0.2f + 0.05f * static_cast<float>(idx % 12);
        const float bParam = 0.15f + 0.06f * static_cast<float>((idx * 3) % 10);
        const bool dcCoupled = (idx & 1u) != 0u;
        const float xGain = isIntBitMode ? 1.0f : (1.2f + 0.35f * static_cast<float>(idx % 7));
        const float yGain = isIntBitMode ? 0.95f : (1.0f + 0.40f * static_cast<float>((idx + 2) % 7));
        const float voltScale = isIntBitMode ? 4.2f : 8.0f;

        const bool xLeftConn = true;
        const bool xRightConn = (idx != 3); // Mono-left normalling on idx == 3
        const bool yLeftConn = (idx != 5);  // Mono-right normalling on idx == 5
        const bool yRightConn = true;

        am->setMode(mode);
        CHECK(am->getMode() == mode);
        am->setParamA(clip(aParam + paramACV1 * 0.1f * paramACV1Param, 0.f, 1.f));
        am->setParamB(clip(bParam + paramBCV2 * 0.1f * paramBCV2Param, 0.f, 1.f));
        am->setDCCoupled(dcCoupled);
        CHECK(am->isDCCoupled() == dcCoupled);
        am->setXGain(xGain);
        am->setYGain(yGain);

        for (int s = 0; s < 32; ++s) {
            const float t = static_cast<float>(s);
            const float xLeft  = voltScale * std::sin(0.24f * t + 0.1f);
            const float xRight = voltScale * std::cos(0.31f * t - 0.4f);
            const float yLeft  = voltScale * std::sin(0.39f * t + 0.7f);
            const float yRight = voltScale * std::cos(0.18f * t + 1.1f);
            am->process(xLeft, xRight, yLeft, yRight, xLeftConn, xRightConn, yLeftConn, yRightConn);
            if ((s % 8) == 7 || s == 0) {
                for (int o = 0; o < AmalgamEngine::NUM_OUTPUTS; ++o) {
                    out.push_back(am->getOutput(o));
                }
            }
        }
    }

    // CV-modulated type selection & gain CV at 48 kHz
    am->setSampleRate(48000.0f);
    const float typeParam = 1.0f;
    const float typeCV1 = 2.0f;
    const float typeCV1Param = 0.5f;
    const float amalgamType =
        scale(typeCV1 * typeCV1Param, 0.f, 10.f, 0.f, static_cast<float>(VecAmalgam::NUM_MODES)) +
        typeParam;
    const int iAmalgamType =
        static_cast<int>(clip(amalgamType, 0.f, static_cast<float>(VecAmalgam::NUM_MODES - 1)));
    am->setMode(iAmalgamType);

    const float xGainParam = 1.5f;
    const float xGainCV = 3.0f;
    const float xGainCVParam = 0.5f;
    am->setXGain(clip(xGainCV * xGainCVParam * 0.4f + xGainParam, 0.f, 4.f));
    am->setDCCoupled(false);

    for (int s = 0; s < 32; ++s) {
        const float t = static_cast<float>(s);
        const float xLeft = 6.0f * std::sin(0.2f * t);
        const float xRight = -5.5f * std::cos(0.27f * t);
        const float yLeft = 4.8f * std::cos(0.35f * t);
        const float yRight = 5.2f * std::sin(0.43f * t);
        am->process(xLeft, xRight, yLeft, yRight, true, true, true, true);
        if ((s % 4) == 3) {
            for (int o = 0; o < AmalgamEngine::NUM_OUTPUTS; ++o) {
                out.push_back(am->getOutput(o));
            }
        }
    }

    const std::string path = goldenPath("engine_amalgam.bin");
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("engine_amalgam.bin max abs error = ", maxErr);
    CHECK(maxErr <= 1e-6);
    valley::test::checkGolden(path, out, 1e-6f);
}

TEST_CASE("Engine Amalgam: AmalgamEngine getters, normalling, DC coupling, and boundary safety") {
    auto am = std::make_unique<AmalgamEngine>(44100.0f);

    // Parameter clamping & out-of-range output index safety
    am->setMode(-99);
    CHECK(am->getMode() == 0);
    am->setMode(999);
    CHECK(am->getMode() == VecAmalgam::NUM_MODES - 1);
    am->setMode(VecAmalgam::RING_MOD_1_MODE);
    am->setXGain(10.0f);
    am->setYGain(-2.0f);
    am->setParamA(-1.0f);
    am->setParamB(5.0f);
    CHECK(am->getOutput(-1) == 0.0f);
    CHECK(am->getOutput(AmalgamEngine::NUM_OUTPUTS) == 0.0f);

    // Mono normalling + DC coupled positive inputs: named getters match indexed getters
    am->setXGain(1.0f);
    am->setYGain(1.0f);
    am->setParamA(0.25f);
    am->setParamB(0.15f);
    am->setDCCoupled(true);

    am->process(4.0f, -9.0f, 3.5f, -8.0f, true, false, true, false);
    CHECK(am->getXYLeftAndOutput() == am->getOutput(AmalgamEngine::X_Y_LEFT_AND_OUTPUT));
    CHECK(am->getXYLeftXorOutput() == am->getOutput(AmalgamEngine::X_Y_LEFT_XOR_OUTPUT));
    CHECK(am->getXYRightAndOutput() == am->getOutput(AmalgamEngine::X_Y_RIGHT_AND_OUTPUT));
    CHECK(am->getXYRightXorOutput() == am->getOutput(AmalgamEngine::X_Y_RIGHT_XOR_OUTPUT));
    CHECK(am->getZLeftOutput() == am->getOutput(AmalgamEngine::Z_LEFT_OUTPUT));
    CHECK(am->getZRightOutput() == am->getOutput(AmalgamEngine::Z_RIGHT_OUTPUT));
    CHECK(am->getZAndOutput() == am->getOutput(AmalgamEngine::Z_AND_OUTPUT));
    CHECK(am->getZXorOutput() == am->getOutput(AmalgamEngine::Z_XOR_OUTPUT));
    CHECK(am->getZLeftPulse1Output() == am->getOutput(AmalgamEngine::Z_LEFT_PULSE_1_OUTPUT));
    CHECK(am->getZRightPulse1Output() == am->getOutput(AmalgamEngine::Z_RIGHT_PULSE_1_OUTPUT));
    CHECK(am->getZLeftPulse2Output() == am->getOutput(AmalgamEngine::Z_LEFT_PULSE_2_OUTPUT));
    CHECK(am->getZRightPulse2Output() == am->getOutput(AmalgamEngine::Z_RIGHT_PULSE_2_OUTPUT));

    // With mono-left normalling on both X and Y, L and R channels are identical
    CHECK(am->getZLeftOutput() == doctest::Approx(am->getZRightOutput()).epsilon(1e-6));
    CHECK(am->getXYLeftAndOutput() == doctest::Approx(5.0f).epsilon(1e-6));
    CHECK(am->getXYRightAndOutput() == doctest::Approx(5.0f).epsilon(1e-6));
    CHECK(am->getXYLeftXorOutput() == doctest::Approx(0.0f).epsilon(1e-6));
    CHECK(am->getZAndOutput() == doctest::Approx(5.0f).epsilon(1e-6));
    CHECK(am->getZXorOutput() == doctest::Approx(0.0f).epsilon(1e-6));

    // Disconnected zero inputs remain finite
    am->setDCCoupled(false);
    for (int s = 0; s < 16; ++s) {
        am->process(0.0f, 0.0f, 0.0f, 0.0f, false, false, false, false);
        for (int o = 0; o < AmalgamEngine::NUM_OUTPUTS; ++o) {
            CHECK(std::isfinite(am->getOutput(o)));
        }
    }
}
