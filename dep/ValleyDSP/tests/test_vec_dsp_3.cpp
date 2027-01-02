#include <doctest.h>

#include "golden_io.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include <valley/rom/TerrorformWavetableROM.hpp>
#include <valley/simd/Simd.hpp>
#include <valley/dsp/shaping/Shaper.hpp>
#include <valley/dsp/generators/QuadOsc.hpp>
#include <valley/dsp/shaping/Enhancer.hpp>

namespace {

using valley::simd::Float4;
using valley::simd::Int4;
using valley::simd::Mask4;

constexpr float kPiF = 3.14159265358979323846f;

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

inline Float4 makeMaskFloat4(bool b0, bool b1, bool b2, bool b3) {
    return valley::simd::bitcastToFloat(
        valley::simd::select(Mask4(b0, b1, b2, b3), Int4(-1), Int4(0)));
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
// 1. Shaper.{hpp,cpp}
// ============================================================================

TEST_CASE("Vec DSP 3: Shaper") {
    std::vector<float> out;
    out.reserve(4096);

    Shaper shaper;

    // Distinct 4-lane (a, f) vectors with |f| < 1.0f (safe across bend & varStep)
    const std::array<Float4, 4> aVecs = {
        Float4(0.0f, 0.21f, 0.50f, 0.89f),
        Float4(0.07f, 0.333333f, 0.666666f, 0.98f),
        Float4(0.15f, 0.44f, 0.72f, 0.95f),
        Float4(0.92f, 0.61f, 0.29f, 0.04f),
    };
    const std::array<Float4, 4> fVecs = {
        Float4(-0.85f, -0.25f, 0.0f, 0.75f),
        Float4(-0.45f, 0.005f, 0.38f, 0.92f),
        Float4(0.0625f, 0.22f, 0.58f, 0.88f),
        Float4(-0.70f, 0.14f, -0.08f, 0.64f),
    };

    // Validate all 26 deterministic modes against vec_shaper.bin; verify WARBLE_MODE finiteness & bounds
    for (int m = 0; m < Shaper::NUM_MODES; ++m) {
        shaper.setShapeMode(m);
        if (m == Shaper::WARBLE_MODE) {
            float minVal = 1e9f;
            float maxVal = -1e9f;
            bool sawDifference = false;
            float prevLane0 = 0.0f;
            for (int i = 0; i < 64; ++i) {
                const Float4 y = shaper.process(aVecs[i % aVecs.size()],
                                                Float4(0.2f, 0.5f, 0.75f, 0.95f));
                alignas(16) float tmp[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                y.store(tmp);
                for (int c = 0; c < 4; ++c) {
                    CHECK(std::isfinite(tmp[c]));
                    CHECK(tmp[c] >= -0.01f);
                    CHECK(tmp[c] <= 1.01f);
                    if (tmp[c] < minVal) minVal = tmp[c];
                    if (tmp[c] > maxVal) maxVal = tmp[c];
                }
                if (i > 0 && tmp[0] != prevLane0) {
                    sawDifference = true;
                }
                prevLane0 = tmp[0];
            }
            CHECK(sawDifference);
            CHECK(maxVal > minVal);
            continue;
        }

        for (size_t k = 0; k < aVecs.size(); ++k) {
            appendFloat4(out, shaper.process(aVecs[k], fVecs[k]));
        }
    }

    const std::string path = goldenPath("vec_shaper.bin");
    valley::test::checkGolden(path, out, 1e-6f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_shaper.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-6);
}

// ============================================================================
// 2. QuadOsc.{hpp,cpp} (ScanningQuadOsc)
// ============================================================================

TEST_CASE("Vec DSP 3: ScanningQuadOsc") {
    std::vector<float> out;
    out.reserve(16384);

    const valley::rom::BankInfo& bank = valley::rom::getTerrorformBank(0);
    REQUIRE(bank.data != nullptr);
    REQUIRE(bank.numWaves >= 4);
    REQUIRE(bank.tableLength >= 64);

    // (a) Explicit setFrequency(f0, f1, f2, f3) with 4 distinct frequencies
    //     + mm_setScanPosition + getOutput(ch) + phasor/stepSize/shapedPhasor/EOC/dir
    //     Constructed directly on stack without ZeroInitBox (verifies UBSan-clean ctor).
    {
        ScanningQuadOsc osc;
        osc.setSampleRate(44100.0f);
        osc.setWavebank(bank.data, bank.numWaves, bank.tableLength);
        CHECK(osc.getNumwaves() == bank.numWaves);

        osc.setFrequency(110.0f, 220.0f, 330.0f, 440.0f);
        {
            alignas(16) float stepLanes[4] = {};
            osc.getStepSize().store(stepLanes);
            CHECK(std::fabs(stepLanes[0] - (440.0f / 44100.0f)) <= 1e-7f);
            CHECK(std::fabs(stepLanes[1] - (330.0f / 44100.0f)) <= 1e-7f);
            CHECK(std::fabs(stepLanes[2] - (220.0f / 44100.0f)) <= 1e-7f);
            CHECK(std::fabs(stepLanes[3] - (110.0f / 44100.0f)) <= 1e-7f);
        }

        const float maxScan = static_cast<float>(bank.numWaves - 1);
        osc.mm_setScanPosition(Float4(0.0f, maxScan * 0.27f, maxScan * 0.63f, maxScan));
        osc.setShapeMode(Shaper::BEND_MODE);
        osc.setShape(Float4(-0.45f, 0.0f, 0.35f, 0.72f));
        osc.setPhaseModPostPhasorShaping(false);

        appendFloat4(out, osc.getStepSize());
        for (int i = 0; i < 64; ++i) {
            osc.inputPhase = Float4(0.0f, 0.13f, -0.27f, 1.42f);
            osc.tick();
            appendFloat4(out, osc.getOutput());
            for (int c = 0; c < 4; ++c) {
                out.push_back(osc.getOutput(c));
            }
            appendFloat4(out, osc.getPhasor());
            appendFloat4(out, osc.getShapedPhasor());
            appendFloat4(out, osc.getEOCPulse());
            appendFloat4(out, osc.getDirection());
        }
    }

    // (b) Pre-shaping PM vs Post-shaping PM, bank scanning sweep, Nyquist clamping,
    //     resetPhase, multiple shaper modes, sample-rate sweep
    for (bool postPM : std::array<bool, 2>{false, true}) {
        ScanningQuadOsc osc;
        osc.setSampleRate(postPM ? 48000.0f : 44100.0f);
        osc.setWavebank(bank.data, bank.numWaves, bank.tableLength);
        osc.setFrequency(Float4(261.6255f, 740.0f, 1850.0f, 50000.0f)); // lane 3 clamps to Nyquist
        osc.setPhaseModPostPhasorShaping(postPM);
        osc.setShapeMode(postPM ? Shaper::TWIST_MODE : Shaper::MIRROR_MODE);
        osc.setShape(Float4(-0.6f, -0.1f, 0.25f, 0.8f));
        osc.setScanPosition(static_cast<float>(bank.numWaves - 1) * 0.42f);

        for (int i = 0; i < 48; ++i) {
            if (i == 24) {
                osc.resetPhase();
                const float ms = static_cast<float>(bank.numWaves - 1);
                osc.mm_setScanPosition(Float4(ms * 0.85f, ms * 0.15f, ms * 0.50f, 0.0f));
            }
            const float pm = 1.35f * std::sin(2.0f * kPiF * static_cast<float>(i) / 19.0f);
            osc.inputPhase = Float4(pm, -pm * 0.7f - 1.0f, pm * 0.4f + 0.5f, -0.5f * pm);
            osc.tick();
            appendFloat4(out, osc.getOutput());
            appendFloat4(out, osc.getShapedPhasor());
            appendFloat4(out, osc.getEOCPulse());
        }
    }

    // (c) All 16 SyncModes with distinct 4-lane frequencies and staggered sync triggers
    //     (note: sync() runs before first tick() on stack-constructed osc, verifying
    //     vMoreThanMask default initialization in ONE_SHOT_SYNC & LOCK_SHOT_SYNC).
    for (int sm = 0; sm < ScanningQuadOsc::NUM_SYNC_MODES; ++sm) {
        ScanningQuadOsc osc;
        osc.setSampleRate(44100.0f);
        osc.setWavebank(bank.data, bank.numWaves, bank.tableLength);
        osc.setFrequency(Float4(440.0f, 880.0f, 1320.0f, 2200.0f));
        osc.mm_setScanPosition(Float4(0.1f, 1.3f, 2.5f, 3.0f));
        osc.setShapeMode(Shaper::TILT_MODE);
        osc.setShape(0.25f);
        osc.setSyncMode(sm);
        osc.enableSync(true);

        for (int i = 0; i < 48; ++i) {
            const Float4 syncPulse(
                (i == 5 || i == 17 || i == 29 || i == 41) ? 1.0f : 0.0f,
                (i == 3 || i == 11 || i == 23 || i == 35) ? 1.0f : 0.0f,
                (i == 7 || i == 19 || i == 31 || i == 43) ? 1.0f : 0.0f,
                (i == 2 || i == 9 || i == 16 || i == 26 || i == 38) ? 1.0f : 0.0f);
            osc.sync(syncPulse);
            osc.tick();
            appendFloat4(out, osc.getOutput());
            appendFloat4(out, osc.getPhasor());
            appendFloat4(out, osc.getDirection());
        }
    }

    // enableSync(false) + scalar setFrequency + 96 kHz
    {
        ScanningQuadOsc osc;
        osc.setSampleRate(96000.0f);
        osc.setWavebank(bank.data, bank.numWaves, bank.tableLength);
        osc.setFrequency(660.0f);
        osc.setSyncMode(ScanningQuadOsc::REVERSE_SYNC);
        osc.enableSync(false);
        for (int i = 0; i < 24; ++i) {
            osc.sync(Float4(i == 4 ? 1.0f : 0.0f, i == 8 ? 1.0f : 0.0f,
                            i == 12 ? 1.0f : 0.0f, i == 16 ? 1.0f : 0.0f));
            osc.tick();
            appendFloat4(out, osc.getOutput());
            appendFloat4(out, osc.getDirection());
        }
    }

    const std::string path = goldenPath("vec_quad_osc.bin");
    valley::test::checkGolden(path, out, 1e-6f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_quad_osc.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-6);
}

// ============================================================================
// 3. Enhancer.hpp (VecEnhancer)
// ============================================================================

TEST_CASE("Vec DSP 3: VecEnhancer") {
    std::vector<float> out;
    out.reserve(8192);

    const std::array<float, 4> phStep = {0.029f, 0.061f, 0.103f, 0.157f};
    const Float4 stepVec(phStep[0], phStep[1], phStep[2], phStep[3]);
    const Float4 dirVec(1.0f, 0.5f, 1.5f, -1.0f);

    // Verify fresh stack-constructed VecEnhancer without reset() is UBSan-clean in OVERDRIVE_MODE
    {
        VecEnhancer defaultEnh;
        defaultEnh.setMode(VecEnhancer::OVERDRIVE_MODE);
        const Float4 y = defaultEnh.process(Float4(-0.5f, -0.1f, 0.2f, 0.7f),
                                            Float4(0.1f, 0.4f, 0.7f, 1.0f));
        alignas(16) float tmp[4] = {};
        y.store(tmp);
        for (int c = 0; c < 4; ++c) {
            CHECK(std::isfinite(tmp[c]));
        }
    }

    // All 11 modes constructed directly on stack without ZeroInitBox
    for (int m = 0; m < VecEnhancer::NUM_MODES; ++m) {
        VecEnhancer enh;
        enh.setSampleRate(44100.0f);
        enh.reset();
        enh.setMode(m);

        std::array<float, 4> ph = {0.04f, 0.29f, 0.58f, 0.81f};
        for (int i = 0; i < 40; ++i) {
            std::array<bool, 4> eoc = {false, false, false, false};
            for (int c = 0; c < 4; ++c) {
                ph[c] += phStep[c];
                if (ph[c] >= 1.0f) {
                    ph[c] -= 1.0f;
                    eoc[c] = true;
                }
            }
            enh.insertAuxSignals(Float4(ph[0], ph[1], ph[2], ph[3]),
                                 stepVec,
                                 makeMaskFloat4(eoc[0], eoc[1], eoc[2], eoc[3]),
                                 dirVec);

            const float t = static_cast<float>(i) / 39.0f;
            const Float4 param(t * 0.95f,
                               (1.0f - t) * 0.85f + 0.05f,
                               0.15f + 0.70f * (0.5f + 0.5f * std::sin(t * 2.0f * kPiF)),
                               0.02f + 0.96f * t);
            appendFloat4(out, enh.process(distinctAudioStimulus4(i), param));
        }
    }

    // Sample rates (48 kHz, 96 kHz) & mode clamping corners (-1 -> 0, NUM_MODES -> NUM_MODES - 1)
    for (float sr : std::array<float, 2>{48000.0f, 96000.0f}) {
        VecEnhancer enh;
        enh.setSampleRate(sr);
        enh.reset();
        enh.setMode(sr == 48000.0f ? -1 : VecEnhancer::NUM_MODES);
        enh.insertAuxSignals(Float4(0.1f, 0.35f, 0.62f, 0.89f),
                             stepVec,
                             makeMaskFloat4(false, true, false, false),
                             dirVec);
        for (int i = 0; i < 24; ++i) {
            appendFloat4(out, enh.process(distinctAudioStimulus4(i),
                                          Float4(0.15f, 0.42f, 0.71f, 0.93f)));
        }
    }

    const std::string path = goldenPath("vec_enhancer.bin");
    valley::test::checkGolden(path, out, 1e-6f);
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("vec_enhancer.bin max abs err = " << maxErr);
    CHECK(maxErr <= 1e-6);
}
