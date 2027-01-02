#include <doctest.h>

#include "golden_io.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include <valley/engines/Chords.hpp>
#include <valley/engines/DexterCore.hpp>
#include <valley/engines/DexterEngine.hpp>
#include <valley/engines/DexterRoutingMatrix.hpp>
#include <valley/rom/DexterWavetableROM.hpp>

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

inline void appendDexterOutputs(std::vector<float>& dst, const DexterEngine& dex) {
    dst.push_back(dex.getALeftOutput());
    dst.push_back(dex.getARightOutput());
    dst.push_back(dex.getOpOutput(0));
    dst.push_back(dex.getOpOutput(1));
    dst.push_back(dex.getOpOutput(2));
    dst.push_back(dex.getOpOutput(3));
    dst.push_back(dex.getBOutput());
}

} // namespace

TEST_CASE("Engine Dexter: DexterCore golden parity against Slice 2.3 engine_dexter_core_algos.bin") {
    std::vector<float> out;
    out.reserve(1952);

    // Direct stack construction (no ZeroInitBox) explicitly verifies UBSan
    // cleanliness of DexterCore::DexterCore() (op3FeedbackDepthVec & opSyncSource).
    {
        DexterCore defaultCore;
        defaultCore.setSampleRate(44100.0f);
        defaultCore.setFrequency(0, 220.0f);
        defaultCore.setLevel(0, 0.5f);
        defaultCore.process();
        alignas(16) float mainTmp[4] = {};
        defaultCore.getMainOutput().store(mainTmp);
        for (float v : mainTmp) {
            CHECK(std::isfinite(v));
        }
    }

    // Part A: All 23 algorithms (0..22) with distinct 4-lane operator frequencies
    for (int algo = 0; algo < static_cast<int>(DexterCore::kNumAlgorithms); ++algo) {
        DexterCore core;
        core.setSampleRate(44100.0f);
        core.setSyncSource(DexterCore::PARENT_SYNC_SOURCE);
        core.setAlgorithm(algo);
        core.setFeedback(0.05f + 0.008f * static_cast<float>(algo % 20));
        core.setBrightness((static_cast<float>((algo % 5) - 2)) * 0.15f);

        const float baseFreqs[4][4] = {
            {110.0f, 146.83f, 185.00f, 220.0f},
            {221.5f, 293.66f, 369.99f, 441.2f},
            {330.7f, 440.50f, 554.37f, 659.25f},
            {165.4f, 587.33f, 277.18f, 880.0f},
        };
        const float levels[4] = {0.85f, 0.72f, 0.64f, 0.58f};
        const float wavePos[4] = {0.15f, 0.42f, 0.68f, 0.91f};
        const float shapes[4] = {-0.45f, 0.35f, -0.25f, 0.55f};

        for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
            const int bank = static_cast<int>((algo * 3 + static_cast<int>(op) * 7) %
                                              valley::rom::kNumDexterWavetables);
            core.setWavebank(op, bank);
            core.setWavePosition(op, wavePos[op]);
            core.setShapeMode(op, static_cast<int>((algo + static_cast<int>(op) * 3) % 12));
            core.setShape(op, shapes[op]);
            core.setPhaseModPostPhasorShaping(op, ((algo + static_cast<int>(op)) & 1) != 0);
            core.setLevel(op, levels[op]);
            core.setOpPreFade(op, (op & 1u) != 0u);
            core.enableSync(op, false);
            core.enableIntSync(op, false);
            core.enableWeakSync(op, false);

            const float algoScale = 1.0f + 0.015f * static_cast<float>(algo);
            core.setFrequency(op, Float4(baseFreqs[op][0] * algoScale,
                                         baseFreqs[op][1] * algoScale,
                                         baseFreqs[op][2] * algoScale,
                                         baseFreqs[op][3] * algoScale));
        }

        for (int s = 0; s < 32; ++s) {
            core.process();
            if (s == 0 || s == 1 || s == 7 || s == 15 || s == 23 || s == 31) {
                appendFloat4(out, core.getMainOutput());
                appendFloat4(out, core.getBOutput());
            }
            if (s == 31) {
                for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
                    appendFloat4(out, core.getOpOutput(op));
                }
            }
        }
    }

    // Part B: Internal sync (PARENT vs NEIGHBOUR), weak sync, sync modes, ext FM & ext sync, reset, 48k/96k
    {
        const std::array<int, 6> syncModes = {
            ScanningQuadOsc::HARD_SYNC,
            ScanningQuadOsc::FIFTH_SYNC,
            ScanningQuadOsc::OCTAVE_SYNC,
            ScanningQuadOsc::RISE_A_SYNC,
            ScanningQuadOsc::PULL_B_SYNC,
            ScanningQuadOsc::HOLD_SYNC,
        };

        for (size_t mIdx = 0; mIdx < syncModes.size(); ++mIdx) {
            DexterCore core;
            const float sr = (mIdx % 3 == 0) ? 44100.0f : ((mIdx % 3 == 1) ? 48000.0f : 96000.0f);
            core.setSampleRate(sr);
            core.setAlgorithm(static_cast<int>((mIdx * 4) % DexterCore::kNumAlgorithms));
            core.setSyncSource((mIdx & 1u) ? DexterCore::NEIGHBOUR_SYNC_SOURCE
                                           : DexterCore::PARENT_SYNC_SOURCE);
            core.setFeedback(0.14f);
            core.setBrightness(0.20f);

            for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
                core.setWavebank(op, static_cast<int>((op * 5 + mIdx * 2) % valley::rom::kNumDexterWavetables));
                core.setWavePosition(op, 0.2f * static_cast<float>(op + 1));
                core.setShapeMode(op, static_cast<int>((op + mIdx) % 12));
                core.setShape(op, 0.25f - 0.12f * static_cast<float>(op));
                core.setLevel(op, 0.8f - 0.1f * static_cast<float>(op));
                core.setSyncMode(op, syncModes[mIdx]);
                core.enableIntSync(op, true);
                core.enableWeakSync(op, (op == 1));
            }
            core.setFrequency(0, Float4(620.0f, 740.0f, 880.0f, 1040.0f));
            core.setFrequency(1, Float4(310.0f, 370.0f, 440.0f, 520.0f));
            core.setFrequency(2, Float4(930.0f, 555.0f, 660.0f, 780.0f));
            core.setFrequency(3, Float4(415.0f, 495.0f, 585.0f, 695.0f));

            for (int s = 0; s < 96; ++s) {
                core.externalFM(0, 0.04f * std::sin(0.15f * static_cast<float>(s)));
                core.externalSync(2, (s == 40 || s == 41) ? 1.0f : 0.0f);
                if (s == 64) {
                    core.resetPhase();
                }
                core.process();
                if ((s % 12) == 11 || s == 64 || s == 65) {
                    appendFloat4(out, core.getMainOutput());
                    appendFloat4(out, core.getBOutput());
                }
            }
        }
    }

    const std::string path = goldenPath("engine_dexter_core_algos.bin");
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("engine_dexter_core_algos.bin max abs error = ", maxErr);
    CHECK(maxErr <= 1e-6);
    valley::test::checkGolden(path, out, 1e-6f);
}

TEST_CASE("Engine Dexter: DexterEngine golden parity against Slice 2.3 engine_dexter.bin") {
    std::vector<float> out;
    out.reserve(420);

    auto dex = std::make_unique<DexterEngine>(44100.0f);
    dex->setOpMultiple(0, 3); // 1x
    dex->setOpMultiple(1, 4); // 2x
    dex->setOpMultiple(2, 5); // 3x
    dex->setOpMultiple(3, 7); // 5x
    dex->setOpLevel(0, 0.9f, 0.f, 0.f, 0.f, 0.f);
    dex->setOpLevel(1, 0.65f, 0.f, 0.f, 0.f, 0.f);
    dex->setOpLevel(2, 0.50f, 0.f, 0.f, 0.f, 0.f);
    dex->setOpLevel(3, 0.45f, 0.f, 0.f, 0.f, 0.f);
    dex->setOpWaveBank(0, 1);
    dex->setOpWaveBank(1, 4);
    dex->setOpWaveBank(2, 10);
    dex->setOpWaveBank(3, 17);
    dex->setOpWave(0, 0.25f, 0.f, 0.f, 0.f, 0.f);
    dex->setOpWave(1, 0.50f, 0.f, 0.f, 0.f, 0.f);
    dex->setOpWave(2, 0.70f, 0.f, 0.f, 0.f, 0.f);
    dex->setOpWave(3, 0.35f, 0.f, 0.f, 0.f, 0.f);
    dex->setAlgorithm(12.f, 0.f, 0.f); // Separate A & B output algorithm
    dex->setFeedback(0.12f, 0.f, 0.f);
    dex->setBrightness(0.15f, 0.f, 0.f);
    dex->setVoiceAPitch(3, 0.f, 0.f, 0.25f);
    dex->setVoiceBPitch(2, 0.f, 0.f, -0.75f);

    // Scenario 1: Chord sizes 1, 2, 3, 4, 5, 6, 7 across stereo & mono, inversions, fullInversion, detune
    const std::array<int, 7> testChords = {
        CHORD_ONE_NOTE,      // 1 note
        CHORD_5TH,           // 2 notes
        CHORD_MINOR_TRIAD,   // 3 notes (coreA full)
        CHORD_DOM_7TH,       // 4 notes (coreA + coreB lane 0)
        CHORD_DOM_9TH,       // 5 notes (coreA + coreB lanes 0..1)
        CHORD_MINOR_11TH,    // 6 notes (coreA + coreB lanes 0..2)
        CHORD_UNISON8,       // 7 notes (coreA + coreB lanes 0..3)
    };
    const std::array<int, 7> testInverts = {10, 11, 8, 13, 6, 15, 10};

    for (size_t c = 0; c < testChords.size(); ++c) {
        dex->setChord(testChords[c], 0.f, 0.f);
        dex->setInversion(testInverts[c], 0.f, 0.f, (c & 1u) != 0u);
        dex->setDetune(0.12f * static_cast<float>(c), 0.f, 0.f);
        const bool aRightConnected = (c != 2); // Mono sum on triad, stereo pan on others
        dex->setIndivBOutputs(c == 4);
        dex->setOpPreFade(1, (c & 1u) != 0u);

        for (int s = 0; s < 48; ++s) {
            dex->process(aRightConnected);
            if ((s % 8) == 7) {
                appendDexterOutputs(out, *dex);
            }
        }
    }

    // Scenario 2: ModMatrix routing across all 13 destinations + sync + LFO + reset + 48 kHz
    dex->setSampleRate(48000.0f);
    dex->setIndivBOutputs(false);
    dex->setChord(CHORD_MAJOR_7TH, 0.f, 0.f);
    dex->setInversion(12, 0.f, 0.f, true);
    dex->setDetune(0.25f, 0.f, 0.f);
    dex->setAlgorithm(4.f, 0.f, 0.f);
    dex->setSyncSource(DexterCore::NEIGHBOUR_SYNC_SOURCE);

    const DexterRoutingMatrix::Destination assigns[4][4] = {
        {DexterRoutingMatrix::PITCH_DEST, DexterRoutingMatrix::RATIO_DEST,
         DexterRoutingMatrix::WAVE_POS_DEST, DexterRoutingMatrix::WAVE_BANK_DEST},
        {DexterRoutingMatrix::SHAPE_DEST, DexterRoutingMatrix::LEVEL_DEST,
         DexterRoutingMatrix::EXT_FM_DEST, DexterRoutingMatrix::EXT_SYNC_DEST},
        {DexterRoutingMatrix::SHAPE_MODE_DEST, DexterRoutingMatrix::POST_SHAPE_DEST,
         DexterRoutingMatrix::SYNC_MODE_DEST, DexterRoutingMatrix::SYNC_ENABLE_DEST},
        {DexterRoutingMatrix::WEAK_SYNC_DEST, DexterRoutingMatrix::PITCH_DEST,
         DexterRoutingMatrix::WAVE_POS_DEST, DexterRoutingMatrix::LEVEL_DEST}
    };

    for (size_t op = 0; op < 4; ++op) {
        for (int r = 0; r < 4; ++r) {
            dex->setOpModSlot(op, r, assigns[op][r], 0.35f, 2.5f, true);
        }
    }
    dex->setOpLFO(3, true);

    for (int s = 0; s < 80; ++s) {
        const float extFmCV = 3.0f * std::sin(0.2f * static_cast<float>(s));
        const float extSyncCV = (s == 24 || s == 25) ? 5.0f : 0.0f;
        dex->setOpModSlot(1, 2, DexterRoutingMatrix::EXT_FM_DEST, 0.35f, extFmCV, true);
        dex->setOpModSlot(1, 3, DexterRoutingMatrix::EXT_SYNC_DEST, 0.35f, extSyncCV, true);
        dex->setResetPhaseInput(s == 50);
        dex->setMasterLFO(s >= 64);
        dex->process(true);
        if ((s % 5) == 4 || s == 50 || s == 51) {
            appendDexterOutputs(out, *dex);
        }
    }

    const std::string path = goldenPath("engine_dexter.bin");
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("engine_dexter.bin max abs error = ", maxErr);
    CHECK(maxErr <= 1e-5);
    valley::test::checkGolden(path, out, 1e-5f);
}

TEST_CASE("Engine Dexter: DexterEngine stereo panning vs mono sum, Voice B isolation, and boundary safety") {
    auto dexStereo = std::make_unique<DexterEngine>(44100.0f);
    auto dexMono = std::make_unique<DexterEngine>(44100.0f);

    // Out-of-bounds safety checks
    CHECK(dexStereo->getOutput(-1) == 0.0f);
    CHECK(dexStereo->getOutput(DexterEngine::NUM_OUTPUTS) == 0.0f);
    CHECK(dexStereo->getOpOutput(DexterCore::kNumOperators) == 0.0f);
    dexStereo->setOpPitch(99, 1.f, 0.f, 0.f, 0.f, 0.f, 0.f);
    dexStereo->setOpModSlot(99, 0, DexterRoutingMatrix::PITCH_DEST, 1.f, 5.f, true);
    dexStereo->setOpModSlot(0, 99, DexterRoutingMatrix::PITCH_DEST, 1.f, 5.f, true);

    // Configure identical 5-note chord (CHORD_DOM_9TH -> coreA lanes 1..3 + coreB lanes 0..1)
    // where leftGain + rightGain == 1.0 across all 5 active chord lanes.
    for (DexterEngine* d : {dexStereo.get(), dexMono.get()}) {
        d->setChord(CHORD_DOM_9TH, 0.f, 0.f);
        d->setInversion(10, 0.f, 0.f, false);
        d->setDetune(0.15f, 0.f, 0.f);
        d->setAlgorithm(12.f, 0.f, 0.f); // [1]->[0]->A, [3]->[2]->B
        d->setVoiceAPitch(3, 0.1f, 0.f, 0.f);
        d->setVoiceBPitch(2, -0.3f, 0.f, 0.f);
        d->setOpLevel(0, 0.85f, 0.f, 0.f, 0.f, 0.f);
        d->setOpLevel(1, 0.55f, 0.f, 0.f, 0.f, 0.f);
        d->setOpLevel(2, 0.75f, 0.f, 0.f, 0.f, 0.f);
        d->setOpLevel(3, 0.45f, 0.f, 0.f, 0.f, 0.f);
    }

    double maxStereoMonoSumDiff = 0.0;
    for (int s = 0; s < 32; ++s) {
        dexStereo->process(true);
        dexMono->process(false);

        CHECK(dexStereo->getChordSize() == 5);
        CHECK(dexStereo->getAlgorithm() == 12);
        CHECK(dexStereo->getALeftOutput() == dexStereo->getOutput(DexterEngine::A_LEFT_OUTPUT));
        CHECK(dexStereo->getARightOutput() == dexStereo->getOutput(DexterEngine::A_RIGHT_OUTPUT));
        CHECK(dexStereo->getBOutput() == dexStereo->getOutput(DexterEngine::B_OUTPUT));
        for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
            CHECK(dexStereo->getOpOutput(op) ==
                  dexStereo->getOutput(DexterEngine::OP_1_OUTPUT + static_cast<int>(op)));
        }

        // Mono mode zeroes A_RIGHT_OUTPUT, leaves B_OUTPUT identical, and A_LEFT_OUTPUT == L + R
        CHECK(dexMono->getARightOutput() == 0.0f);
        CHECK(dexMono->getBOutput() == doctest::Approx(dexStereo->getBOutput()).epsilon(1e-6));
        const double sumDiff = std::fabs(
            static_cast<double>(dexMono->getALeftOutput()) -
            (static_cast<double>(dexStereo->getALeftOutput()) +
             static_cast<double>(dexStereo->getARightOutput())));
        if (sumDiff > maxStereoMonoSumDiff) {
            maxStereoMonoSumDiff = sumDiff;
        }
    }
    CHECK(maxStereoMonoSumDiff <= 1e-6);
}
