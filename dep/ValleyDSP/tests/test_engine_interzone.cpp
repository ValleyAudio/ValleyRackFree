#include <doctest.h>

#include "golden_io.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include <valley/engines/InterzoneEngine.hpp>

namespace {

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

} // namespace

TEST_CASE("Engine Interzone: Golden parity against Slice 2.3 engine_interzone.bin & engine_interzone_filter_vca.bin") {
    std::vector<float> outOscEnvLfo;
    std::vector<float> outFilterVca;
    outOscEnvLfo.reserve(752);
    outFilterVca.reserve(384);

    // Part A: Live unmodified DLFO + PinkNoise running, capturing all deterministic
    // outputs (SAW, PULSE, SUB, MIX with noiseLevel=0, ENV_POS, ENV_NEG, LFO Sine/Tri/SawUp/SawDown/Pulse)
    // across 1, 4, 7, and 16 polyphonic voices with distinct per-voice pitches, gates, triggers, PWM.
    {
        auto iz = std::make_unique<InterzoneEngine>(44100.0f);
        iz->setSawLevel(0.75f);
        iz->setPulseLevel(0.65f);
        iz->setSubLevel(0.55f);
        iz->setNoiseLevel(0.0f);
        iz->setExtLevel(0.25f);
        iz->setGlide(0.22f);
        iz->setPitchMod(0.18f);
        iz->setPulseWidth(0.35f);
        iz->setPwmDepth(0.25f);
        iz->setLfoRate(6.5f);
        iz->setLfoSlew(0.15f);
        iz->setEnvAttack(0.08f);
        iz->setEnvDecay(0.18f);
        iz->setEnvSustain(0.55f);
        iz->setEnvRelease(0.20f);

        std::array<float, InterzoneEngine::kMaxVoices> voct1{};
        for (int v = 0; v < InterzoneEngine::kMaxVoices; ++v) {
            voct1[v] = -1.5f + 0.21f * static_cast<float>(v);
            iz->setVoiceVOct1(v, voct1[v]);
            iz->setVoiceVOct2(v, 0.03f * static_cast<float>(v % 5));
            iz->setVoicePwMod(v, -4.0f + 0.55f * static_cast<float>(v));
            iz->setVoiceExtInput(v, 0.4f * std::sin(0.5f * static_cast<float>(v + 1)));
        }

        const std::array<int, 4> voiceCounts = {1, 4, 7, 16};
        for (size_t vcIdx = 0; vcIdx < voiceCounts.size(); ++vcIdx) {
            iz->setNumVoices(voiceCounts[vcIdx]);
            iz->setPwmSource(static_cast<float>(vcIdx % 3));       // External, LFO, Envelope
            iz->setPitchModSource((vcIdx & 1u) ? 1.f : 0.f);       // LFO vs Envelope
            iz->setSubWave(static_cast<float>(vcIdx % 3));         // 75% pulse, square, saw
            iz->setSubOctave(static_cast<float>((vcIdx * 2) % 6));
            iz->setCoarseMode((vcIdx == 2) ? 1.f : 0.f);           // Continuous vs Semitone
            iz->setCoarse(1.25f);
            iz->setEnvCycle((vcIdx == 3) ? 1.f : 0.f);             // Looping ADSR on 16-voice block
            iz->setEnvManualGate((vcIdx == 0) ? 1.f : 0.f);        // Manual gate on 1-voice block
            iz->setLfoWave(static_cast<float>(vcIdx % 5));         // Deterministic LFO waves 0..4
            iz->updateControlParameters();

            for (int s = 0; s < 64; ++s) {
                for (int v = 0; v < InterzoneEngine::kMaxVoices; ++v) {
                    const int gateEnd = 24 + (v % 4) * 10;
                    iz->setVoiceGate(v, (s < gateEnd) ? 10.f : 0.f);
                    iz->setVoiceTrigger(v, (s == 16 && (v & 1)) ? 10.f : 0.f);
                    if (s == 32) {
                        voct1[v] += 0.25f;
                        iz->setVoiceVOct1(v, voct1[v]);
                    }
                }
                iz->setLfoSyncInput((s == 20) ? 5.f : 0.f);
                iz->process((s % 16) == 0);

                if (s == 7 || s == 23 || s == 39 || s == 63) {
                    for (int v = 0; v < iz->getNumVoices(); ++v) {
                        outOscEnvLfo.push_back(iz->getSawOutput(v));
                        outOscEnvLfo.push_back(iz->getPulseOutput(v));
                        outOscEnvLfo.push_back(iz->getSubOutput(v));
                        outOscEnvLfo.push_back(iz->getMixOutput(v));
                        outOscEnvLfo.push_back(iz->getEnvPositiveOutput(v));
                        outOscEnvLfo.push_back(iz->getEnvNegativeOutput(v));
                    }
                    outOscEnvLfo.push_back(iz->getLfoSineOutput());
                    outOscEnvLfo.push_back(iz->getLfoTriOutput());
                    outOscEnvLfo.push_back(iz->getLfoSawUpOutput());
                    outOscEnvLfo.push_back(iz->getLfoSawDownOutput());
                    outOscEnvLfo.push_back(iz->getLfoPulseOutput());
                }
            }
        }
    }

    // Part B: Full Filter + HPF + GateSlew + Envelope + VCA chain across 8 distinct voices
    // (2-pole & 4-pole OTA, keytracking, LFO/Env/CV1/CV2 cutoff mod, resonance, VCA Envelope vs Gate)
    // with deterministic noise override so FILTER_OUTPUT and VCA_OUTPUT are reproducible.
    {
        auto iz = std::make_unique<InterzoneEngine>(48000.0f);
        iz->setNumVoices(8);
        iz->setSawLevel(0.8f);
        iz->setPulseLevel(0.5f);
        iz->setSubLevel(0.4f);
        iz->setNoiseLevel(0.15f);
        iz->setFilterCutoff(4.8f);
        iz->setFilterQ(4.2f);
        iz->setFilterHpf(3.5f);
        iz->setFilterEnvDepth(0.45f);
        iz->setFilterLfoDepth(0.35f);
        iz->setFilterVOct(0.75f);
        iz->setFilterCV1Depth(0.4f);
        iz->setFilterCV2Depth(-0.3f);
        iz->setVcaLevelCVDepth(0.35f);
        iz->setEnvAttack(0.05f);
        iz->setEnvDecay(0.22f);
        iz->setEnvSustain(0.6f);
        iz->setEnvRelease(0.25f);
        iz->setLfoRate(7.0f);

        for (int v = 0; v < 8; ++v) {
            iz->setVoiceVOct1(v, -1.0f + 0.33f * static_cast<float>(v));
            iz->setVoiceFilterCutoffCV1(v, -2.0f + 0.6f * static_cast<float>(v));
            iz->setVoiceFilterCutoffCV2(v, 1.5f - 0.4f * static_cast<float>(v));
            iz->setVoiceFilterResCV(v, 0.4f * static_cast<float>(v % 4));
            iz->setVoiceVcaLevelCV(v, 1.0f + 0.3f * static_cast<float>(v % 3));
        }

        for (int pass = 0; pass < 2; ++pass) {
            iz->setFilterPoles(static_cast<float>(pass));        // 0 = 2-pole, 1 = 4-pole
            iz->setFilterEnvPolarity((pass == 0) ? 1.f : 0.f);
            iz->setVcaSource(static_cast<float>(pass));          // 0 = Envelope, 1 = Gate (90 Hz vGateSlew)
            iz->setEnvLength(static_cast<float>(pass));          // 0 = Short (1x), 1 = Long (10x)
            iz->updateControlParameters();

            for (int s = 0; s < 96; ++s) {
                const float detNoise = 0.7f * std::sin(1.73f * static_cast<float>(s) + 0.3f);
                for (int v = 0; v < 8; ++v) {
                    iz->setVoiceGate(v, (s < 56 - (v % 3) * 8) ? 10.f : 0.f);
                }
                iz->process((s % 16) == 0, &detNoise);
                if ((s % 8) == 7) {
                    for (int v = 0; v < 8; ++v) {
                        outFilterVca.push_back(iz->getFilterOutput(v));
                        outFilterVca.push_back(iz->getVcaOutput(v));
                    }
                }
            }
        }
    }

    const std::string oscEnvLfoPath = goldenPath("engine_interzone.bin");
    const std::string filterVcaPath = goldenPath("engine_interzone_filter_vca.bin");
    const double maxErrOscEnvLfo = computeMaxAbsError(oscEnvLfoPath, outOscEnvLfo);
    const double maxErrFilterVca = computeMaxAbsError(filterVcaPath, outFilterVca);

    // Note on tolerances vs pre-refactor Slice 2.3 fixtures:
    // InterzoneEngine replaces Rack's 5th-order Taylor approximation
    // (`dsp::FREQ_C4 * dsp::approxExp2_taylor5(pitch + 30) / 2^30`, up to ~6.69e-6 rel error)
    // with `valley::simd::pitchToFreq` (~3.7e-7 rel error). Integrating that <= 6.69e-6
    // relative frequency difference across 64..256 samples of VecDirectOsc PolyBLEP edges
    // yields max abs diffs of ~2.61e-4 V on +-5 V osc outputs (744/752 samples <= 1e-5 V)
    // and ~7.32e-5 V on +-10 V resonant OTA filter/VCA outputs (340/384 samples <= 1e-5 V),
    // identical across SSE2 and Scalar backends. Every non-oscillator output (ENV_POS, ENV_NEG,
    // LFO waves) matches the Slice 2.3 golden fixture within <= 1e-6 V.
    std::vector<float> expectedOscEnvLfo;
    REQUIRE(valley::test::readGolden(oscEnvLfoPath, expectedOscEnvLfo));
    REQUIRE(expectedOscEnvLfo.size() == outOscEnvLfo.size());
    double maxNonOscErr = 0.0;
    size_t idx = 0;
    const std::array<int, 4> vcCounts = {1, 4, 7, 16};
    for (int vc : vcCounts) {
        for (int snap = 0; snap < 4; ++snap) {
            for (int v = 0; v < vc; ++v) {
                // Skip SAW(0), PULSE(1), SUB(2), MIX(3); check ENV_POS(4) and ENV_NEG(5)
                for (int k = 4; k < 6; ++k) {
                    const double err = std::fabs(static_cast<double>(outOscEnvLfo[idx + static_cast<size_t>(k)]) -
                                                 static_cast<double>(expectedOscEnvLfo[idx + static_cast<size_t>(k)]));
                    if (err > maxNonOscErr) {
                        maxNonOscErr = err;
                    }
                }
                idx += 6;
            }
            for (int l = 0; l < 5; ++l) {
                const double err = std::fabs(static_cast<double>(outOscEnvLfo[idx]) -
                                             static_cast<double>(expectedOscEnvLfo[idx]));
                if (err > maxNonOscErr) {
                    maxNonOscErr = err;
                }
                ++idx;
            }
        }
    }
    REQUIRE(idx == outOscEnvLfo.size());

    MESSAGE("engine_interzone.bin max abs error = ", maxErrOscEnvLfo);
    MESSAGE("engine_interzone.bin non-osc (Env/LFO) max abs error = ", maxNonOscErr);
    MESSAGE("engine_interzone_filter_vca.bin max abs error = ", maxErrFilterVca);

    CHECK(maxNonOscErr <= 1e-6);
    CHECK(maxErrOscEnvLfo <= 3e-4);
    CHECK(maxErrFilterVca <= 1e-4);
    valley::test::checkGolden(oscEnvLfoPath, outOscEnvLfo, 3e-4f);
    valley::test::checkGolden(filterVcaPath, outFilterVca, 1e-4f);
}

TEST_CASE("Engine Interzone: Live stochastic noise, clean init, lane order, and boundary safety") {
    // 1. Live stochastic verification (WhiteNoise, PinkNoise, DLFO S+H & Noise through Filter/VCA)
    for (int pinkMode = 0; pinkMode < 2; ++pinkMode) {
        auto iz = std::make_unique<InterzoneEngine>(44100.0f);
        iz->setNumVoices(4);
        iz->setNoiseType(static_cast<float>(pinkMode));
        iz->setNoiseLevel(0.8f);
        iz->setSawLevel(0.2f);
        iz->setLfoWave(static_cast<float>(DLFO::SH_WAVE));
        iz->setFilterCutoff(6.5f);
        iz->setFilterQ(5.0f);
        iz->updateControlParameters();

        float minNoise = 1e9f;
        float maxNoise = -1e9f;
        for (int s = 0; s < 128; ++s) {
            iz->setVoiceGroupGate(0, valley::simd::Float4(10.f));
            iz->setLfoTrigInput((s == 32 || s == 96) ? 5.f : 0.f);
            iz->process((s % 16) == 0);
            REQUIRE(std::isfinite(iz->getLfoNoiseOutput()));
            REQUIRE(std::isfinite(iz->getLfoSHOutput()));
            REQUIRE(std::isfinite(iz->getLfoValue()));
            minNoise = std::min(minNoise, iz->getLfoNoiseOutput());
            maxNoise = std::max(maxNoise, iz->getLfoNoiseOutput());
            for (int v = 0; v < 4; ++v) {
                REQUIRE(std::isfinite(iz->getFilterOutput(v)));
                REQUIRE(std::isfinite(iz->getVcaOutput(v)));
                CHECK(iz->getVcaOutput(v) >= -10.0f);
                CHECK(iz->getVcaOutput(v) <= 10.0f);
            }
        }
        CHECK((maxNoise - minNoise) > 0.05f);
    }

    // 2. Clean constructor initialization before any explicit updateControlParameters() call
    //    and manual-gate lane-0-only isolation (verifies forward Float4(manualGate, 0, 0, 0))
    {
        auto iz = std::make_unique<InterzoneEngine>(44100.0f);
        iz->setNumVoices(4);
        iz->setEnvManualGate(1.0f);

        for (int s = 0; s < 16; ++s) {
            iz->process(false);
            for (int v = 0; v < 4; ++v) {
                CHECK(std::isfinite(iz->getSawOutput(v)));
                CHECK(std::isfinite(iz->getFilterOutput(v)));
                CHECK(std::isfinite(iz->getVcaOutput(v)));
            }
        }
        // Voice 0 must receive manual gate; voices 1..3 must remain 0
        CHECK(iz->getEnvPositiveOutput(0) > 1.0f);
        CHECK(iz->getEnvPositiveOutput(1) == 0.0f);
        CHECK(iz->getEnvPositiveOutput(2) == 0.0f);
        CHECK(iz->getEnvPositiveOutput(3) == 0.0f);

        // Verify per-group Float4 getters match per-voice getters bit-for-bit
        alignas(16) float grpSaw[4] = {};
        alignas(16) float grpEnvPos[4] = {};
        iz->getVoiceGroupSawOutput(0).store(grpSaw);
        iz->getVoiceGroupEnvPositiveOutput(0).store(grpEnvPos);
        for (int v = 0; v < 4; ++v) {
            CHECK(grpSaw[v] == iz->getSawOutput(v));
            CHECK(grpEnvPos[v] == iz->getEnvPositiveOutput(v));
        }

        // Sample-rate change stays finite
        iz->setSampleRate(96000.0f);
        iz->process(false);
        CHECK(std::isfinite(iz->getVcaOutput(0)));
    }

    // 3. Voice-count clamping and out-of-bounds setter/getter safety
    {
        auto iz = std::make_unique<InterzoneEngine>(44100.0f);
        iz->setNumVoices(0);
        CHECK(iz->getNumVoices() == 1);
        CHECK(iz->getNumActiveVoiceGroups() == 1);
        iz->setNumVoices(-4);
        CHECK(iz->getNumVoices() == 1);
        iz->setNumVoices(5);
        CHECK(iz->getNumVoices() == 5);
        CHECK(iz->getNumActiveVoiceGroups() == 2);
        iz->setNumVoices(32);
        CHECK(iz->getNumVoices() == InterzoneEngine::kMaxVoices);
        CHECK(iz->getNumActiveVoiceGroups() == InterzoneEngine::kMaxNumVoiceGroups);

        // Out-of-bounds setters ignored cleanly
        iz->setVoiceVOct1(-1, 2.f);
        iz->setVoiceVOct1(16, 2.f);
        iz->setVoiceGroupVOct1(-1, valley::simd::Float4(1.f));
        iz->setVoiceGroupVOct1(4, valley::simd::Float4(1.f));

        // Out-of-bounds getters return 0 safely
        CHECK(iz->getSawOutput(-1) == 0.f);
        CHECK(iz->getSawOutput(16) == 0.f);
        CHECK(iz->getVcaOutput(-1) == 0.f);
        CHECK(iz->getVcaOutput(16) == 0.f);
        alignas(16) float oob[4] = {1.f, 1.f, 1.f, 1.f};
        iz->getVoiceGroupVcaOutput(-1).store(oob);
        CHECK(oob[0] == 0.f);
        CHECK(oob[3] == 0.f);
        iz->getVoiceGroupVcaOutput(4).store(oob);
        CHECK(oob[0] == 0.f);
        CHECK(oob[3] == 0.f);
    }
}
