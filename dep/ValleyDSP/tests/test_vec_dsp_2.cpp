#include <doctest.h>

#include "golden_io.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <valley/simd/Simd.hpp>
#include <valley/dsp/modulation/VecLoopingADSR.hpp>
#include <valley/dsp/filters/VecOTAFilter.hpp>
#include <valley/dsp/generators/VecSineLFO.hpp>
#include <valley/dsp/generators/VecDirectOsc.hpp>
#include <valley/dsp/generators/TFormSubOsc.hpp>

namespace {

using valley::simd::Float4;
using valley::simd::Int4;
using valley::simd::Mask4;

constexpr float kPiF = 3.14159265358979323846f;
constexpr std::array<float, 3> kSampleRates = {44100.0f, 48000.0f, 96000.0f};

std::string goldenPath(const char* filename) {
    return std::string(VALLEYDSP_GOLDEN_DIR) + "/" + filename;
}

inline void appendFloat4(std::vector<float>& out, const Float4& v) {
    alignas(16) float tmp[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    v.store(tmp);
    out.push_back(tmp[0]);
    out.push_back(tmp[1]);
    out.push_back(tmp[2]);
    out.push_back(tmp[3]);
}

// 4 distinct, non-symmetric audio stimulus lanes in [-0.92, +0.92] matching Slice 2.2 golden capture.
inline Float4 distinctAudioStimulus4(int i) {
    const double t = static_cast<double>(i);
    const float s0 = (i == 0) ? 0.90f
                              : static_cast<float>(0.55 * std::sin(2.0 * kPiF * 0.031 * t) +
                                                   0.25 * std::sin(2.0 * kPiF * 0.173 * t));
    const float s1 = (i == 3) ? -0.85f
                              : static_cast<float>(0.50 * std::cos(2.0 * kPiF * 0.053 * t + 0.4) -
                                                   0.30 * std::sin(2.0 * kPiF * 0.211 * t));
    const float s2 = (i == 7) ? 0.78f
                              : static_cast<float>(0.62 * std::sin(2.0 * kPiF * 0.079 * t + 1.1) +
                                                   0.18 * std::cos(2.0 * kPiF * 0.289 * t));
    const float s3 = (i == 11) ? -0.92f
                               : static_cast<float>(0.45 * std::sin(2.0 * kPiF * 0.113 * t + 2.3) -
                                                    0.35 * std::cos(2.0 * kPiF * 0.347 * t));
    return Float4(s0, s1, s2, s3);
}

inline double computeMaxAbsError(const std::string& path, const std::vector<float>& actual) {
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

} // namespace

// ============================================================================
// 1. VecLoopingADSR.{hpp,cpp}
// ============================================================================

TEST_CASE("Vec DSP 2: VecLoopingADSR") {
    std::vector<float> out;
    out.reserve(4096);

    // Non-looping: distinct 4-lane ADSR (including 0/1 corners & out-of-range clamp),
    // staggered gates, retrigger while gated, retrigger while ungated (latched)
    for (float sr : kSampleRates) {
        VecLoopingADSR adsr;
        adsr.looping = false;
        adsr.setSampleRate(sr);
        adsr.setTimeScale(0.25f);
        adsr.setADSR(
            Float4(-0.1f, 0.05f, 0.18f, 0.35f),
            Float4(0.05f, 0.15f, 0.30f, 1.2f),
            Float4(0.0f, 0.35f, 0.70f, 1.0f),
            Float4(0.02f, 0.12f, 0.25f, 0.50f));

        for (int i = 0; i < 120; ++i) {
            const Float4 gate(
                (i >= 2 && i < 55) ? 5.0f : 0.0f,
                (i >= 6 && i < 70) ? 1.0f : 0.0f,
                (i >= 12 && i < 45) ? 8.0f : 0.0f,
                (i >= 4 && i < 80) ? 2.5f : 0.0f);
            const Float4 trig(
                (i == 30 || i == 90) ? 5.0f : 0.0f,
                (i == 40 || i == 95) ? 1.0f : 0.0f,
                (i == 65) ? 5.0f : 0.0f,
                (i == 25 || i == 100) ? 3.0f : 0.0f);
            adsr.process(gate, trig);
            appendFloat4(out, adsr.env);
        }
    }

    // Looping mode: fast ADSR with distinct per-lane rates so multiple cycles occur
    {
        VecLoopingADSR adsr;
        adsr.looping = true;
        adsr.setSampleRate(44100.0f);
        adsr.setTimeScale(0.10f);
        adsr.setADSR(
            Float4(0.0f, 0.08f, 0.14f, 0.20f),
            Float4(0.02f, 0.10f, 0.16f, 0.22f),
            Float4(0.0f, 0.20f, 0.45f, 0.65f),
            Float4(0.05f, 0.12f, 0.20f, 0.30f));

        for (int i = 0; i < 160; ++i) {
            const Float4 gate(
                (i >= 2 && i < 130) ? 5.0f : 0.0f,
                (i >= 8 && i < 140) ? 5.0f : 0.0f,
                (i >= 15 && i < 120) ? 5.0f : 0.0f,
                (i >= 1 && i < 150) ? 5.0f : 0.0f);
            const Float4 trig(
                (i == 75) ? 5.0f : 0.0f,
                (i == 85) ? 5.0f : 0.0f,
                (i == 95) ? 5.0f : 0.0f,
                (i == 105) ? 5.0f : 0.0f);
            adsr.process(gate, trig);
            appendFloat4(out, adsr.env);
        }
    }

    // TimeScale corners (1.0f, 3.5f, 15.0f clamped to 10.0f)
    for (float ts : std::array<float, 3>{1.0f, 3.5f, 15.0f}) {
        VecLoopingADSR adsr;
        adsr.looping = false;
        adsr.setSampleRate(44100.0f);
        adsr.setTimeScale(ts);
        adsr.setADSR(
            Float4(0.0f, 0.2f, 0.5f, 1.0f),
            Float4(0.0f, 0.3f, 0.6f, 1.0f),
            Float4(0.1f, 0.4f, 0.7f, 0.9f),
            Float4(0.0f, 0.25f, 0.55f, 1.0f));
        for (int i = 0; i < 40; ++i) {
            const Float4 gate(
                i < 20 ? 5.0f : 0.0f,
                i < 25 ? 5.0f : 0.0f,
                i < 15 ? 5.0f : 0.0f,
                i < 30 ? 5.0f : 0.0f);
            adsr.process(gate, Float4::zero());
            appendFloat4(out, adsr.env);
        }
    }

    const std::string path = goldenPath("vec_looping_adsr.bin");
    valley::test::checkGolden(path, out, 1e-5f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_looping_adsr.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-5);
}

// ============================================================================
// 2. VecOTAFilter.{hpp,cpp}
// ============================================================================

TEST_CASE("Vec DSP 2: VecOTAFilter") {
    std::vector<float> out;
    out.reserve(4096);

    auto filter = std::make_unique<VecOTAFilter>();

    // Test all 6 Modes enum values at 44100 Hz with distinct 4-lane cutoff & Q
    const std::array<int, 6> modes = {
        VecOTAFilter::LP2_MODE,
        VecOTAFilter::LP4_MODE,
        VecOTAFilter::BP2_MODE,
        VecOTAFilter::BP4_MODE,
        VecOTAFilter::HP2_MODE,
        VecOTAFilter::HP4_MODE,
    };

    filter->setSampleRate(44100.0f);
    for (int m : modes) {
        filter->setMode(m);
        filter->setCutoff(Float4(1.2f, 3.8f, 6.4f, 8.9f));
        filter->setQ(Float4(0.0f, 2.5f, 6.0f, 9.2f));
        for (int i = 0; i < 48; ++i) {
            appendFloat4(out, filter->process(distinctAudioStimulus4(i)));
        }
    }

    // Parameter clamping corners (pitch < 0 and > 10, Q < 0 and > 10) + 48 kHz
    filter->setSampleRate(48000.0f);
    filter->setMode(VecOTAFilter::LP4_MODE);
    filter->setCutoff(Float4(-1.5f, 0.0f, 5.0f, 12.5f));
    filter->setQ(Float4(-2.0f, 0.0f, 4.5f, 15.0f));
    for (int i = 0; i < 48; ++i) {
        appendFloat4(out, filter->process(distinctAudioStimulus4(i)));
    }

    const std::string path = goldenPath("vec_ota_filter.bin");
    valley::test::checkGolden(path, out, 1e-6f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_ota_filter.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-6);
}

// ============================================================================
// 3. VecSineLFO.hpp
// ============================================================================

TEST_CASE("Vec DSP 2: VecSineLFO") {
    std::vector<float> out;
    out.reserve(1024);

    // Constructed directly on stack without ZeroInitBox (verifies UBSan-clean ctor)
    for (float sr : kSampleRates) {
        VecSineLFO lfo;
        lfo.setSampleRate(sr);
        lfo.setFrequency(Float4(45.0f, 210.0f, 880.0f, 2640.0f));
        lfo.phaseOffset = Float4(0.0f, 0.25f, 0.63f, 0.91f);

        for (int i = 0; i < 48; ++i) {
            appendFloat4(out, lfo.process());
        }
    }

    const std::string path = goldenPath("vec_sine_lfo.bin");
    valley::test::checkGolden(path, out, 1e-6f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_sine_lfo.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-6);
}

// ============================================================================
// 4. VecDirectOsc.hpp
// ============================================================================

TEST_CASE("Vec DSP 2: VecDirectOsc") {
    std::vector<float> out;
    out.reserve(8192);

    // All 7 Harmonic settings with distinct 4-lane freq, pwm, subWidth, phaseShift
    // Constructed directly on stack without ZeroInitBox (verifies UBSan-clean ctor)
    for (int h = 0; h < VecDirectOsc::NUM_HARMONICS; ++h) {
        VecDirectOsc osc;
        osc.setSampleRate(44100.0f);
        osc.setFrequency(Float4(220.0f, 554.37f, 1174.66f, 2960.0f));
        osc.pwm = Float4(0.12f, 0.35f, 0.50f, 0.84f);
        osc.setSubWidth(Float4(0.18f, 0.42f, 0.67f, 0.88f));
        osc.setSubOctave(h);

        for (int i = 0; i < 48; ++i) {
            const float ps = 0.35f * std::sin(2.0f * kPiF * static_cast<float>(i) / 24.0f);
            osc.phaseShift = Float4(ps, -ps * 0.8f, ps * 1.3f, -ps * 0.4f);
            osc.process();
            appendFloat4(out, osc.saw);
            appendFloat4(out, osc.pulse);
            appendFloat4(out, osc.subSaw);
            appendFloat4(out, osc.subPulse);
        }
    }

    // Sample-rate sweep (48 kHz, 96 kHz)
    for (float sr : std::array<float, 2>{48000.0f, 96000.0f}) {
        VecDirectOsc osc;
        osc.setSampleRate(sr);
        osc.setFrequency(Float4(330.0f, 660.0f, 1320.0f, 2640.0f));
        osc.pwm = Float4(0.2f, 0.4f, 0.6f, 0.8f);
        osc.setSubWidth(Float4(0.25f, 0.5f, 0.75f, 0.9f));
        osc.setSubOctave(VecDirectOsc::SUB_FIFTH_HARMONIC);

        for (int i = 0; i < 32; ++i) {
            osc.process();
            appendFloat4(out, osc.saw);
            appendFloat4(out, osc.pulse);
            appendFloat4(out, osc.subSaw);
            appendFloat4(out, osc.subPulse);
        }
    }

    // Also confirm default-constructed VecDirectOsc processes cleanly without setting pwm first
    {
        VecDirectOsc defaultOsc;
        defaultOsc.process();
        alignas(16) float tmp[4] = {};
        defaultOsc.pulse.store(tmp);
        for (int c = 0; c < 4; ++c) {
            CHECK(std::isfinite(tmp[c]));
        }
    }

    const std::string path = goldenPath("vec_direct_osc.bin");
    valley::test::checkGolden(path, out, 1e-6f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_direct_osc.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-6);
}

// ============================================================================
// 5. TFormSubOsc.hpp
// ============================================================================

TEST_CASE("Vec DSP 2: TFormSubOsc") {
    std::vector<float> out;
    out.reserve(2048);

    TFormSubOsc sub;
    const std::array<Float4, 4> waveBlends = {
        Float4(0.0f, 0.20f, 0.50f, 0.85f),
        Float4(0.33f, 0.66f, 1.0f, 0.12f),
        Float4(0.95f, 0.05f, 0.42f, 0.73f),
        Float4(1.0f, 0.75f, 0.25f, 0.0f),
    };
    const std::array<float, 4> step = {0.031f, 0.057f, 0.089f, 0.137f};
    const Float4 stepVec(step[0], step[1], step[2], step[3]);

    for (size_t w = 0; w < waveBlends.size(); ++w) {
        sub.reset();
        sub.setWave(waveBlends[w]);
        std::array<float, 4> ph = {0.05f, 0.27f, 0.61f, 0.84f};
        const Float4 dir = (w % 2 == 0) ? Float4(1.0f, 0.5f, 1.5f, 2.0f)
                                        : Float4(1.0f, -1.0f, 0.75f, -0.5f);

        for (int i = 0; i < 64; ++i) {
            std::array<bool, 4> eoc = {false, false, false, false};
            for (int c = 0; c < 4; ++c) {
                ph[c] += step[c];
                if (ph[c] >= 1.0f) {
                    ph[c] -= 1.0f;
                    eoc[c] = true;
                }
            }
            const Float4 phasorVec(ph[0], ph[1], ph[2], ph[3]);
            const Float4 eocPulse(eoc[0] ? 1.0f : 0.0f,
                                  eoc[1] ? 1.0f : 0.0f,
                                  eoc[2] ? 1.0f : 0.0f,
                                  eoc[3] ? 1.0f : 0.0f);
            appendFloat4(out, sub.process(distinctAudioStimulus4(i), phasorVec, eocPulse, stepVec, dir));
        }
    }

    const std::string path = goldenPath("vec_tform_sub_osc.bin");
    valley::test::checkGolden(path, out, 1e-6f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_tform_sub_osc.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-6);

    // Also verify all-ones bitmask eoc (0xFFFFFFFF / 0x00000000) matches 1.0f / 0.0f pulse eoc bit-for-bit
    {
        TFormSubOsc subPulse;
        TFormSubOsc subMask;
        const Float4 wave(0.15f, 0.45f, 0.72f, 0.95f);
        subPulse.setWave(wave);
        subMask.setWave(wave);
        const Float4 dir(1.0f, 0.5f, 1.5f, -1.0f);
        const Float4 ph(0.12f, 0.37f, 0.64f, 0.91f);
        const Float4 x = distinctAudioStimulus4(5);
        const Float4 eocPulse(1.0f, 0.0f, 1.0f, 0.0f);
        const Float4 eocMask = valley::simd::bitcastToFloat(
            valley::simd::select(Mask4(true, false, true, false), Int4(-1), Int4(0)));
        alignas(16) float a[4] = {};
        alignas(16) float b[4] = {};
        subPulse.process(x, ph, eocPulse, stepVec, dir).store(a);
        subMask.process(x, ph, eocMask, stepVec, dir).store(b);
        for (int c = 0; c < 4; ++c) {
            CHECK(a[c] == b[c]);
        }
    }
}
