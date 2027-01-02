#include <doctest.h>

#include "golden_io.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <valley/engines/TerrorformEngine.hpp>

namespace {

constexpr float kPiF = 3.14159265358979323846f;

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

void appendVoiceOutputs(std::vector<float>& dst, const TerrorformEngine& tf) {
    for (int v = 0; v < tf.getNumActiveChannels(); ++v) {
        dst.push_back(tf.getPhasorOutput(v));
        dst.push_back(tf.getEocOutput(v));
        dst.push_back(tf.getShapedPhasorOutput(v));
        dst.push_back(tf.getRawOutput(v));
        dst.push_back(tf.getEnhancerOutput(v));
        dst.push_back(tf.getSubOscOutput(v));
        dst.push_back(tf.getMainOutput(v));
        dst.push_back(tf.getEnvelopeOutput(v));
    }
}

} // namespace

TEST_CASE("Engine Terrorform: Golden parity against Slice 2.3 engine_terrorform.bin") {
    std::vector<float> out;
    out.reserve(1288);

    // Scenario A: Polyphonic voices (1, 4, 6, 16) across ROM banks, deterministic phasor shapes,
    // TFormSubOsc wave morphing, normal vs swapped Enhancer/LPG across all 4 VecLPG::Modes.
    {
        auto tf = std::make_unique<TerrorformEngine>(44100.0f);
        for (int v = 0; v < 16; ++v) {
            tf->setVoiceVOct1(v, -1.2f + 0.19f * static_cast<float>(v));
            tf->setVoiceWaveInput1(v, 0.5f * static_cast<float>(v % 6));
            tf->setVoiceShapeDepthInput1(v, 0.4f * static_cast<float>(v % 5));
            tf->setVoiceEnhanceDepthInput1(v, 0.35f * static_cast<float>((v + 2) % 5));
            tf->setVoiceAttackInput1(v, 0.3f * static_cast<float>(v % 4));
            tf->setVoiceDecayInput1(v, 0.4f * static_cast<float>((v + 1) % 4));
            tf->setVoiceTrigger1Input(v, 7.5f - 0.3f * static_cast<float>(v % 8));
        }
        tf->setWaveCV1Depth(0.4f);
        tf->setShapeDepthCV1Depth(0.35f);
        tf->setEnhanceDepthCV1Depth(0.35f);
        tf->setLpgAttackCV1Depth(0.3f);
        tf->setLpgDecayCV1Depth(0.3f);
        tf->setTrigger1IsMono(false);

        const std::array<int, 4> voiceCounts = {1, 4, 6, 16};
        const std::array<int, 4> romBanks = {0, 14, 31, 61};
        const std::array<int, 4> shapeTypes = {3, 5, 16, 25}; // TWIST, SINEWRAP, BUZZ_X4, SINE_UP_X4
        const std::array<int, 4> enhTypes = {0, 5, 7, 9};     // BITCRUSH, OVERDRIVE, SHARPEN, FOLD

        for (int b = 0; b < 4; ++b) {
            tf->setVOctChannels(voiceCounts[b], 0);
            tf->setBank(static_cast<float>(romBanks[b]));
            tf->setWave(0.35f);
            tf->setShapeType(static_cast<float>(shapeTypes[b]));
            tf->setShapeDepth(0.42f);
            tf->setEnhanceType(static_cast<float>(enhTypes[b]));
            tf->setEnhanceDepth(0.48f);
            tf->setPostPMShapeSwitch((b & 1) ? 1.f : 0.f);
            tf->setSwapSwitch((b >= 2) ? 1.f : 0.f);
            tf->setLpgMode(b);
            tf->setLpgLongTimeSwitch((b == 3) ? 1.f : 0.f);
            tf->setLpgVelocitySwitch((b >= 1) ? 1.f : 0.f);
            tf->setLpgTriggerSwitch((b == 2) ? 1.f : 0.f);
            tf->setLpgAttack(0.08f);
            tf->setLpgDecay(0.35f);
            tf->setSubOscWave(0.3f * static_cast<float>(b));
            tf->setSubOscLevel(0.45f);
            tf->setSkewKnob(0.35f);
            tf->setMinus12dB(b == 3);
            tf->forceSlowRefreshNextSample();

            for (int s = 0; s < 32; ++s) {
                for (int v = 0; v < 16; ++v) {
                    tf->setVoiceTrigger1Input(v, (s < 16) ? (8.0f - 0.25f * static_cast<float>(v)) : 0.0f);
                }
                tf->process();
                if (s == 3 || s == 15 || s == 31) {
                    appendVoiceOutputs(out, *tf);
                }
            }
        }
    }

    // Scenario B: Phase Modulation vs True FM + FM A/B VCA + polyphonic Dual Sync + Weak Sync 1 & 2
    {
        auto tf = std::make_unique<TerrorformEngine>(44100.0f);
        tf->setVOctChannels(4, 0);
        tf->setBank(10.f); // SINE_HARM
        tf->setWave(0.4f);
        tf->setShapeType(7.f); // HARMONICS_MODE
        tf->setShapeDepth(0.3f);
        tf->setEnhanceType(6.f); // RING_MOD (MULTIPLY_MODE)
        tf->setEnhanceDepth(0.5f);
        tf->setLpgMode(VecLPG::BOTH_MODE);
        tf->setLpgAttack(0.02f);
        tf->setLpgDecay(0.45f);
        tf->setFmA1Atten(0.75f);
        tf->setFmA2Atten(0.45f);
        tf->setFmB1Atten(0.60f);
        tf->setFmAVCAAtten(0.8f);
        tf->setFmAVCAIsConnected(true);
        tf->setFmBVCAIsConnected(false);
        tf->setFmA1IsMono(false);
        tf->setSync1IsMono(false);
        tf->setSync2IsMono(true);
        tf->setSkewConnected(true);
        tf->setSkewKnob(0.5f);

        for (int v = 0; v < 4; ++v) {
            tf->setVoiceVOct1(v, -0.5f + 0.45f * static_cast<float>(v));
            tf->setVoiceSkewInput(v, -3.0f + 2.0f * static_cast<float>(v));
        }

        for (int fmPass = 0; fmPass < 2; ++fmPass) {
            tf->setTrueFMSwitch(static_cast<float>(fmPass));
            tf->setSyncChoice((fmPass == 0) ? ScanningQuadOsc::FIFTH_SYNC : ScanningQuadOsc::RISE_A_SYNC);
            tf->setWeakSync1Switch((fmPass == 1) ? 1.f : 0.f);
            tf->setWeakSync2Switch((fmPass == 0) ? 1.f : 0.f);
            tf->forceSlowRefreshNextSample();

            for (int s = 0; s < 48; ++s) {
                const float t = static_cast<float>(s);
                tf->setVoiceFmA2Input(0, 2.5f * std::cos(0.28f * t));
                tf->setVoiceFmB1Input(0, 1.8f * std::sin(0.41f * t));
                tf->setVoiceFmAVCAInput(0, 6.0f + 3.0f * std::sin(0.11f * t));
                tf->setVoiceSync2Input(0, (s == 18 || s == 36) ? 5.0f : 0.0f);
                tf->setVoiceTrigger1Input(0, (s < 28) ? 8.0f : 0.0f);
                for (int v = 0; v < 4; ++v) {
                    tf->setVoiceFmA1Input(v, 3.5f * std::sin(0.22f * t + 0.4f * static_cast<float>(v)));
                    tf->setVoiceSync1Input(v, ((s + v * 5) % 19 == 0) ? 5.0f : -1.0f);
                }
                tf->process();
                if ((s % 12) == 11) {
                    appendVoiceOutputs(out, *tf);
                }
            }
        }
    }

    // Scenario C: User wavetable bank ops (clearUserWaveTables, populate, cloneBank slice,
    // moveBank, clearBank, defragmentBanks) + synthesis from user banks across remaining
    // VecEnhancer modes (including int32 BIT_AND=2 & BIT_XOR=3 on safe [-0.82, 0.82] user waves!)
    // + LFO/zeroFreq modes + 48 kHz.
    {
        auto tf = std::make_unique<TerrorformEngine>(48000.0f);
        tf->clearUserWaveTables();

        // Populate bank 3 with 6 distinct waves bounded in [-0.82f, 0.82f]
        tf->setUserWaveTableFilled(3, true);
        tf->setUserWaveTableSize(3, 6);
        tf->setUserWaveTableWavelength(3, TFORM_WAVELENGTH_CAP);
        tf->setUserWaveTableName(3, "USER_SYNTH_A");
        float* bank3Data = tf->getUserWaveTableData(3);
        REQUIRE(bank3Data != nullptr);
        for (int w = 0; w < 6; ++w) {
            for (int j = 0; j < TFORM_WAVELENGTH_CAP; ++j) {
                const float ph = (2.0f * kPiF * static_cast<float>(j)) /
                                 static_cast<float>(TFORM_WAVELENGTH_CAP);
                bank3Data[w * TFORM_WAVELENGTH_CAP + j] =
                    0.52f * std::sin(ph * static_cast<float>(w + 1)) +
                    0.26f * std::cos(ph * static_cast<float>(2 * w + 1));
            }
        }

        // Clone waves [2..4] (3 waves) of bank 3 into bank 9
        tf->cloneBank(3, 9, 2, 4);
        CHECK(tf->isUserWaveTableFilled(9));
        CHECK(tf->getUserWaveTableSize(9) == 3);
        CHECK(tf->getUserWaveTableName(9) == "USER_SYNTH_A");

        // Move bank 9 -> bank 12 (clears bank 9)
        tf->moveBank(9, 12);
        CHECK(!tf->isUserWaveTableFilled(9));
        CHECK(tf->isUserWaveTableFilled(12));
        CHECK(tf->getUserWaveTableSize(12) == 3);

        // Populate bank 20, clear bank 3, then defragment -> bank 12 moves to 0, bank 20 moves to 1
        tf->setUserWaveTableFilled(20, true);
        tf->setUserWaveTableSize(20, 2);
        tf->setUserWaveTableWavelength(20, TFORM_WAVELENGTH_CAP);
        tf->setUserWaveTableName(20, "USER_SYNTH_B");
        float* bank20Data = tf->getUserWaveTableData(20);
        REQUIRE(bank20Data != nullptr);
        for (int w = 0; w < 2; ++w) {
            for (int j = 0; j < TFORM_WAVELENGTH_CAP; ++j) {
                const float ph = (2.0f * kPiF * static_cast<float>(j)) /
                                 static_cast<float>(TFORM_WAVELENGTH_CAP);
                bank20Data[w * TFORM_WAVELENGTH_CAP + j] =
                    0.75f * std::sin(ph * static_cast<float>(w + 2) + 0.3f);
            }
        }
        tf->clearBank(3);
        tf->defragmentBanks();
        CHECK(tf->isUserWaveTableFilled(0));
        CHECK(tf->getUserWaveTableName(0) == "USER_SYNTH_A");
        CHECK(tf->getUserWaveTableSize(0) == 3);
        CHECK(tf->isUserWaveTableFilled(1));
        CHECK(tf->getUserWaveTableName(1) == "USER_SYNTH_B");
        CHECK(tf->getUserWaveTableSize(1) == 2);
        CHECK(!tf->isUserWaveTableFilled(12));
        CHECK(!tf->isUserWaveTableFilled(20));

        // Synthesize 4 polyphonic voices from defragmented user banks 0 and 1 across remaining
        // VecEnhancer modes: QUANTIZE(1), BIT_AND(2), BIT_XOR(3), BIT_AND_FLOAT(4), SINE(8), MIRROR(10)
        tf->setUserBankSwitch(1.0f);
        tf->setVOctChannels(4, 0);
        for (int v = 0; v < 4; ++v) {
            tf->setVoiceVOct1(v, -0.75f + 0.55f * static_cast<float>(v));
        }

        const std::array<int, 6> remainingEnhModes = {1, 2, 3, 4, 8, 10};
        for (size_t eIdx = 0; eIdx < remainingEnhModes.size(); ++eIdx) {
            tf->setBank(static_cast<float>(eIdx & 1u));
            tf->setWave(0.5f);
            tf->setShapeType(static_cast<float>(eIdx));
            tf->setShapeDepth(0.35f);
            tf->setEnhanceType(static_cast<float>(remainingEnhModes[eIdx]));
            tf->setEnhanceDepth(0.55f);
            tf->setSwapSwitch((eIdx & 1u) ? 1.f : 0.f);
            tf->setLpgMode(VecLPG::VCA_MODE);
            tf->setLfoSwitch((eIdx == 5) ? 1.f : 0.f);
            tf->setZeroSwitch((eIdx == 4) ? 1.f : 0.f);
            tf->setVoiceTrigger1Input(0, 10.f);
            tf->forceSlowRefreshNextSample();

            for (int s = 0; s < 24; ++s) {
                tf->process();
                if (s == 11 || s == 23) {
                    appendVoiceOutputs(out, *tf);
                }
            }
        }
    }

    const std::string path = goldenPath("engine_terrorform.bin");
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("engine_terrorform.bin max abs error = ", maxErr);
    CHECK(maxErr <= 1e-6);
    valley::test::checkGolden(path, out, 1e-6f);
}

TEST_CASE("Engine Terrorform: Stochastic WARBLE_MODE, group accessors, alignment, and boundary safety") {
    // 1. Stochastic WARBLE_MODE (shapeTypeParam = 8 -> phasorShapeMap[8] == WARBLE_MODE)
    {
        auto tf = std::make_unique<TerrorformEngine>(44100.0f);
        tf->setVOctChannels(4, 0);
        tf->setBank(0.f);
        tf->setShapeType(8.f); // WARBLE_MODE
        tf->setShapeDepth(0.75f);
        tf->setEnhanceType(5.f);
        tf->setEnhanceDepth(0.4f);
        tf->setLpgMode(VecLPG::BYPASS_MODE);
        for (int v = 0; v < 4; ++v) {
            tf->setVoiceVOct1(v, 0.25f * static_cast<float>(v));
        }
        tf->forceSlowRefreshNextSample();

        float maxAbsMain = 0.f;
        for (int s = 0; s < 96; ++s) {
            tf->process();
            for (int v = 0; v < 4; ++v) {
                REQUIRE(std::isfinite(tf->getPhasorOutput(v)));
                REQUIRE(std::isfinite(tf->getShapedPhasorOutput(v)));
                REQUIRE(std::isfinite(tf->getRawOutput(v)));
                REQUIRE(std::isfinite(tf->getMainOutput(v)));
                CHECK(std::fabs(tf->getMainOutput(v)) <= 11.0f);
                maxAbsMain = std::max(maxAbsMain, std::fabs(tf->getMainOutput(v)));
            }
        }
        CHECK(maxAbsMain > 0.1f);
    }

    // 2. User bank 16-byte alignment, group Float4 vs per-voice getters, telemetry, and sample-rate change
    {
        auto tf = std::make_unique<TerrorformEngine>(44100.0f);
        for (int b = 0; b < TFORM_MAX_BANKS; ++b) {
            const float* ptr = tf->getUserWaveTableData(b);
            REQUIRE(ptr != nullptr);
            CHECK((reinterpret_cast<std::uintptr_t>(ptr) % 16u) == 0u);
        }

        tf->setNumVoices(8);
        tf->setVoiceGroupVOct1(0, valley::simd::Float4(-1.0f, -0.5f, 0.0f, 0.5f));
        tf->setVoiceGroupVOct1(1, valley::simd::Float4(0.75f, 1.0f, 1.25f, 1.5f));
        tf->setVoiceGroupTrigger1Input(0, valley::simd::Float4(10.f));
        tf->setVoiceGroupTrigger1Input(1, valley::simd::Float4(10.f));
        tf->setLpgMode(VecLPG::BOTH_MODE);
        tf->setDisplayCVSwitch(1.0f);
        tf->setBank(4.0f);
        tf->setBankInput1(5.0f);
        tf->setBankCV1Depth(0.2f);
        tf->forceSlowRefreshNextSample();

        for (int s = 0; s < 16; ++s) {
            tf->process();
        }
        CHECK(tf->getNumActiveChannels() == 8);
        CHECK(tf->getNumActiveGroups() == 2);
        CHECK(tf->isDisplayCVEnabled());
        CHECK(tf->getBankDisplay() > 4.0f);

        for (int g = 0; g < 2; ++g) {
            alignas(16) float grpPhasor[4] = {};
            alignas(16) float grpEoc[4] = {};
            alignas(16) float grpShaped[4] = {};
            alignas(16) float grpRaw[4] = {};
            alignas(16) float grpEnh[4] = {};
            alignas(16) float grpEnv[4] = {};
            alignas(16) float grpSub[4] = {};
            alignas(16) float grpMain[4] = {};
            tf->getVoiceGroupPhasorOutput(g).store(grpPhasor);
            tf->getVoiceGroupEocOutput(g).store(grpEoc);
            tf->getVoiceGroupShapedPhasorOutput(g).store(grpShaped);
            tf->getVoiceGroupRawOutput(g).store(grpRaw);
            tf->getVoiceGroupEnhancerOutput(g).store(grpEnh);
            tf->getVoiceGroupEnvelopeOutput(g).store(grpEnv);
            tf->getVoiceGroupSubOscOutput(g).store(grpSub);
            tf->getVoiceGroupMainOutput(g).store(grpMain);
            for (int lane = 0; lane < 4; ++lane) {
                const int v = g * 4 + lane;
                CHECK(grpPhasor[lane] == tf->getPhasorOutput(v));
                CHECK(grpEoc[lane] == tf->getEocOutput(v));
                CHECK(grpShaped[lane] == tf->getShapedPhasorOutput(v));
                CHECK(grpRaw[lane] == tf->getRawOutput(v));
                CHECK(grpEnh[lane] == tf->getEnhancerOutput(v));
                CHECK(grpEnv[lane] == tf->getEnvelopeOutput(v));
                CHECK(grpSub[lane] == tf->getSubOscOutput(v));
                CHECK(grpMain[lane] == tf->getMainOutput(v));
                CHECK(grpMain[lane] == tf->getOutput(TerrorformEngine::MAIN_OUTPUT, v));
            }
        }

        tf->setSampleRate(96000.0f);
        tf->process();
        CHECK(std::isfinite(tf->getMainOutput(0)));
    }

    // 3. Out-of-bounds setter/getter & self-move safety
    {
        auto tf = std::make_unique<TerrorformEngine>(44100.0f);
        tf->setUserWaveTableFilled(5, true);
        tf->setUserWaveTableName(5, "KEEP_ME");
        tf->moveBank(5, 5); // Self-move must not erase bank 5
        CHECK(tf->isUserWaveTableFilled(5));
        CHECK(tf->getUserWaveTableName(5) == "KEEP_ME");

        tf->clearBank(-1);
        tf->clearBank(TFORM_MAX_BANKS);
        tf->cloneBank(-1, 0, 0, 1);
        tf->cloneBank(0, TFORM_MAX_BANKS, 0, 1);
        tf->moveBank(-1, 0);
        tf->moveBank(0, TFORM_MAX_BANKS);
        CHECK(tf->getUserWaveTableData(-1) == nullptr);
        CHECK(tf->getUserWaveTableData(TFORM_MAX_BANKS) == nullptr);
        CHECK(tf->getUserWaveTableName(-1).empty());
        CHECK(tf->getUserWaveTableName(TFORM_MAX_BANKS).empty());

        tf->setNumVoices(99);
        CHECK(tf->getNumVoices() == TerrorformEngine::kMaxVoices);
        tf->setNumVoices(-3);
        CHECK(tf->getNumVoices() == 0);
        tf->setLpgMode(99);
        CHECK(tf->getLpgMode() == static_cast<int>(VecLPG::BOTH_MODE));
        tf->setSyncChoice(999);
        CHECK(tf->getSyncChoice() == static_cast<unsigned long>(ScanningQuadOsc::NUM_SYNC_MODES - 1));

        tf->setVoiceVOct1(-1, 1.f);
        tf->setVoiceVOct1(16, 1.f);
        tf->setVoiceGroupVOct1(-1, valley::simd::Float4(1.f));
        tf->setVoiceGroupVOct1(4, valley::simd::Float4(1.f));
        CHECK(tf->getMainOutput(-1) == 0.f);
        CHECK(tf->getMainOutput(16) == 0.f);
        CHECK(tf->getOutput(-1, 0) == 0.f);
        CHECK(tf->getOutput(TerrorformEngine::NUM_OUTPUTS, 0) == 0.f);
        alignas(16) float oob[4] = {1.f, 1.f, 1.f, 1.f};
        tf->getVoiceGroupMainOutput(-1).store(oob);
        CHECK(oob[0] == 0.f);
        CHECK(oob[3] == 0.f);
        tf->getVoiceGroupMainOutput(4).store(oob);
        CHECK(oob[0] == 0.f);
        CHECK(oob[3] == 0.f);
    }
}
