#include <doctest.h>

#include "golden_io.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <valley/simd/Simd.hpp>
#include <valley/dsp/shaping/VecNonLinear.hpp>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>
#include <valley/dsp/fx/VecDiodeRingMod.hpp>
#include <valley/dsp/modulation/VecSegment.hpp>
#include <valley/dsp/modulation/VecAREnvelope.hpp>
#include <valley/dsp/filters/VecLPG.hpp>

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

inline void appendMask4Bits(std::vector<int32_t>& out, const Mask4& m) {
    alignas(16) int32_t tmp[4] = {0, 0, 0, 0};
    valley::simd::select(m, Int4(-1), Int4(0)).store(tmp);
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
// 1. VecNonLinear.hpp
// ============================================================================

TEST_CASE("Vec DSP 1: VecNonLinear") {
    std::vector<float> out;
    out.reserve(512);

    const std::array<Float4, 4> drives = {
        Float4(0.5f, 1.0f, 2.0f, 4.0f),
        Float4(1.25f, 0.75f, 3.5f, 0.25f),
        Float4(0.0f, 1.0f, 1.5f, 8.0f),
        Float4(2.5f, 0.9f, 1.1f, 5.0f),
    };

    for (int i = -12; i <= 12; ++i) {
        const float base = static_cast<float>(i) * 0.16f;
        const Float4 x(base,
                       -base * 0.7f + 0.15f,
                       base * 1.15f - 0.22f,
                       -base * 0.45f - 0.6f);
        for (const auto& d : drives) {
            appendFloat4(out, vecDriveSignal(x, d));
        }
    }

    // Boundary points of vecDriveSignal (-1.25, -0.75, 0.75, 1.25)
    appendFloat4(out, vecDriveSignal(Float4(-1.25f, -0.75f, 0.75f, 1.25f), Float4(1.0f)));
    appendFloat4(out, vecDriveSignal(Float4(-1.26f, -0.76f, 0.76f, 1.26f), Float4(1.0f)));
    appendFloat4(out, vecDriveSignal(Float4(-1.24f, -0.74f, 0.74f, 1.24f), Float4(1.0f)));

    // VecPolyTanh (stub returns 0.0f)
    appendFloat4(out, VecPolyTanh(Float4(-2.0f, -0.5f, 0.25f, 1.75f)));

    const std::string path = goldenPath("vec_nonlinear.bin");
    valley::test::checkGolden(path, out, 1e-6f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_nonlinear.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-6);
}

// ============================================================================
// 2. VecOnePoleFilters.{hpp,cpp}
// ============================================================================

TEST_CASE("Vec DSP 1: VecOnePoleFilters") {
    std::vector<float> out;
    out.reserve(4096);

    for (float sr : kSampleRates) {
        VecOnePoleLPFilter lpf;
        lpf.setSampleRate(sr);
        out.push_back(lpf.getMaxCutoffFreq());

        // Scalar setCutoffFreq (including > maxCutoffFreq clamp check)
        lpf.setCutoffFreq(100000.0f);
        out.push_back(lpf.cutoffFreq);
        lpf.setCutoffFreq(1200.0f);
        lpf.clear();
        for (int i = 0; i < 32; ++i) {
            appendFloat4(out, lpf.process(distinctAudioStimulus4(i)));
        }

        // Vector setCutoffFreq with 4 distinct frequencies (incl. clamping corners)
        lpf.clear();
        lpf.setCutoffFreq(Float4(0.1f, 350.0f, 4200.0f, 99999.0f));
        for (int i = 0; i < 32; ++i) {
            appendFloat4(out, lpf.process(distinctAudioStimulus4(i)));
        }

        // Alt scalar & vector cutoffs
        lpf.clear();
        lpf.setCutoffFreqAlt(800.0f);
        for (int i = 0; i < 24; ++i) {
            appendFloat4(out, lpf.process(distinctAudioStimulus4(i)));
        }
        lpf.clear();
        lpf.setCutoffFreqAlt(Float4(50.0f, 600.0f, 3500.0f, 12000.0f));
        for (int i = 0; i < 24; ++i) {
            appendFloat4(out, lpf.process(distinctAudioStimulus4(i)));
        }

        // Direct setCutoff(b) with 4 distinct poles
        lpf.clear();
        lpf.setCutoff(Float4(0.1f, 0.5f, 0.85f, 0.98f));
        for (int i = 0; i < 24; ++i) {
            appendFloat4(out, lpf.process(distinctAudioStimulus4(i)));
        }
    }

    // 1-arg constructor of VecOnePoleLPFilter directly on stack (UBSan-clean without ZeroInitBox)
    {
        VecOnePoleLPFilter lpf(2400.0f);
        for (int i = 0; i < 16; ++i) {
            appendFloat4(out, lpf.process(distinctAudioStimulus4(i)));
        }
    }

    // VecOnePoleHPFilter: scalar cutoff, vector cutoff, bypass, clear, 1-arg ctor
    for (float sr : kSampleRates) {
        VecOnePoleHPFilter hpf;
        hpf.setSampleRate(sr);
        out.push_back(hpf.getMaxCutoffFreq());

        hpf.setCutoffFreq(180.0f);
        hpf.setBypass(false);
        hpf.clear();
        for (int i = 0; i < 32; ++i) {
            appendFloat4(out, hpf.process(distinctAudioStimulus4(i)));
        }

        hpf.clear();
        hpf.setCutoffFreq(Float4(15.0f, 220.0f, 1800.0f, 8000.0f));
        for (int i = 0; i < 32; ++i) {
            if (i == 16) {
                hpf.setBypass(true);
            } else if (i == 24) {
                hpf.setBypass(false);
            }
            appendFloat4(out, hpf.process(distinctAudioStimulus4(i)));
        }
    }

    // 1-arg constructor of VecOnePoleHPFilter directly on stack (UBSan-clean without ZeroInitBox)
    {
        VecOnePoleHPFilter hpf(400.0f);
        for (int i = 0; i < 16; ++i) {
            appendFloat4(out, hpf.process(distinctAudioStimulus4(i)));
        }
    }

    const std::string path = goldenPath("vec_onepole_filters.bin");
    valley::test::checkGolden(path, out, 1e-6f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_onepole_filters.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-6);
}

// ============================================================================
// 3. VecDiodeRingMod.{hpp,cpp}
// ============================================================================

TEST_CASE("Vec DSP 1: VecDiodeRingMod") {
    std::vector<float> out;
    out.reserve(2048);

    const std::array<std::pair<float, float>, 5> vParams = {{
        {0.0f, 0.0f},
        {0.15f, 0.35f},
        {0.50f, 0.60f},
        {0.85f, 0.90f},
        {1.0f, 1.0f},
    }};

    // Direct VecDiode coverage across all 3 conduction regions
    {
        auto diode = std::make_unique<VecDiode>();
        for (const auto& vp : vParams) {
            diode->setV(vp.first, vp.second);
            for (int i = 0; i < 8; ++i) {
                const float base = -0.5f + static_cast<float>(i) * 0.3f;
                const Float4 x(base, base + 0.13f, base * 0.6f + 0.45f, 1.5f - base);
                appendFloat4(out, diode->process(x));
            }
        }
    }

    // VecDiodeRingMod across distinct 4-lane x and y and all (vB, vL) corners
    {
        auto ringMod = std::make_unique<VecDiodeRingMod>();
        for (const auto& vp : vParams) {
            for (int i = 0; i < 24; ++i) {
                const Float4 x = distinctAudioStimulus4(i);
                const Float4 y = distinctAudioStimulus4(i + 17);
                appendFloat4(out, ringMod->process(x, y, vp.first, vp.second));
            }
        }
    }

    const std::string path = goldenPath("vec_diode_ringmod.bin");
    valley::test::checkGolden(path, out, 1e-6f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_diode_ringmod.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-6);
}

// ============================================================================
// 4. VecSegment.hpp
// ============================================================================

TEST_CASE("Vec DSP 1: VecSegment") {
    std::vector<float> outF;
    std::vector<int32_t> outI;
    outF.reserve(512);
    outI.reserve(512);

    VecSegment seg;
    seg.setStartValue(Float4(0.25f, 0.60f, 0.90f, 1.0f));
    seg.rate = Float4(0.70f, 0.85f, 0.93f, 0.97f);
    seg.setTimeScale(Float4(0.5f, 1.0f, 1.5f, 2.5f));

    for (int i = 0; i < 96; ++i) {
        appendFloat4(outF, seg.process());
        appendMask4Bits(outI, seg.hasFinished());
    }

    const std::string pathF = goldenPath("vec_segment.bin");
    const std::string pathI = goldenPath("vec_segment_int.bin");
    valley::test::checkGolden(pathF, outF, 1e-5f);
    valley::test::checkGolden(pathI, outI);
    const double maxErr = computeMaxAbsError(pathF, outF);
    MESSAGE("vec_segment.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-5);
}

// ============================================================================
// 5. VecAREnvelope.hpp
// ============================================================================

TEST_CASE("Vec DSP 1: VecAREnvelope") {
    std::vector<float> outF;
    std::vector<int32_t> outI;
    outF.reserve(1024);
    outI.reserve(1024);

    // Gate mode (inOneShotMode = false)
    {
        VecAREnvelope env;
        env.inOneShotMode = false;
        env.riseRate = Float4(0.75f, 0.88f, 0.94f, 0.97f);
        env.fallRate = Float4(0.80f, 0.90f, 0.95f, 0.98f);
        env.setTimeScale(Float4(0.75f, 1.0f, 48000.0f / 44100.0f, 1.5f));

        for (int i = 0; i < 96; ++i) {
            const Float4 trig(
                (i >= 2 && i < 26) || (i >= 52 && i < 72) ? 1.0f : 0.0f,
                (i >= 6 && i < 40) ? 0.8f : 0.0f,
                (i >= 10 && i < 22) || (i >= 30 && i < 60) ? 0.65f : 0.0f,
                (i >= 1 && i < 55) ? 0.95f : 0.0f);
            appendFloat4(outF, env.process(trig));
            appendMask4Bits(outI, env.hasFinished());
        }
    }

    // One-shot mode (inOneShotMode = true) with mid-decay retriggers
    {
        VecAREnvelope env;
        env.inOneShotMode = true;
        env.riseRate = Float4(0.60f, 0.78f, 0.86f, 0.91f);
        env.fallRate = Float4(0.82f, 0.91f, 0.94f, 0.96f);
        env.setTimeScale(Float4(0.65f, 1.0f, 1.25f, 1.6f));

        for (int i = 0; i < 96; ++i) {
            const Float4 trig(
                (i == 2 || i == 42) ? 1.0f : 0.0f,
                (i == 5 || i == 55) ? 0.7f : 0.0f,
                (i == 8 || i == 30) ? 0.9f : 0.0f,
                (i == 1 || i == 65) ? 0.5f : 0.0f);
            appendFloat4(outF, env.process(trig));
            appendMask4Bits(outI, env.hasFinished());
        }
    }

    const std::string pathF = goldenPath("vec_ar_envelope.bin");
    const std::string pathI = goldenPath("vec_ar_envelope_int.bin");
    valley::test::checkGolden(pathF, outF, 1e-5f);
    valley::test::checkGolden(pathI, outI);
    const double maxErr = computeMaxAbsError(pathF, outF);
    MESSAGE("vec_ar_envelope.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-5);
}

// ============================================================================
// 6. VecLPG.hpp
// ============================================================================

TEST_CASE("Vec DSP 1: VecLPG") {
    std::vector<float> out;
    out.reserve(4096);

    const std::array<VecLPG::Modes, 4> modes = {
        VecLPG::BYPASS_MODE,
        VecLPG::VCA_MODE,
        VecLPG::FILTER_MODE,
        VecLPG::BOTH_MODE,
    };

    for (auto m : modes) {
        VecLPG lpg;
        lpg.mode = m;
        lpg.setSampleRate(44100.0f);
        lpg.setAttack(Float4(0.02f, 0.18f, 0.45f, 0.85f), false);
        lpg.setDecay(Float4(0.05f, 0.25f, 0.55f, 0.90f), false);
        lpg.setTriggerMode(false);

        for (int i = 0; i < 64; ++i) {
            const Float4 trig(
                (i >= 2 && i < 24) ? 1.0f : 0.0f,
                (i >= 6 && i < 36) ? 0.75f : 0.0f,
                (i >= 10 && i < 20) || (i >= 32 && i < 50) ? 0.9f : 0.0f,
                (i >= 1 && i < 44) ? 0.5f : 0.0f);
            appendFloat4(out, lpg.process(distinctAudioStimulus4(i), trig));
        }
    }

    // One-shot trigger mode + longScale = true + 48 kHz + clear()
    {
        VecLPG lpg;
        lpg.mode = VecLPG::BOTH_MODE;
        lpg.setSampleRate(48000.0f);
        lpg.setAttack(Float4(0.0f, 0.2f, 0.6f, 1.0f), true);
        lpg.setDecay(Float4(0.0f, 0.3f, 0.7f, 1.0f), true);
        lpg.setTriggerMode(true);
        lpg.clear();

        for (int i = 0; i < 64; ++i) {
            const Float4 trig(
                (i == 1 || i == 35) ? 1.0f : 0.0f,
                (i == 4 || i == 40) ? 0.8f : 0.0f,
                (i == 8) ? 0.6f : 0.0f,
                (i == 2 || i == 22) ? 0.95f : 0.0f);
            appendFloat4(out, lpg.process(distinctAudioStimulus4(i), trig));
        }
    }

    const std::string path = goldenPath("vec_lpg.bin");
    valley::test::checkGolden(path, out, 1e-5f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_lpg.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-5);
}
