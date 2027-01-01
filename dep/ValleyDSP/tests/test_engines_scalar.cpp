#include <doctest.h>

#include "golden_io.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <valley/engines/Dattorro.hpp>
#include <valley/engines/PlateauEngine.hpp>
#include <valley/engines/TopographEngine.hpp>
#include <valley/engines/TopographPatternGenerator.hpp>
#include <valley/utilities/Utilities.hpp>

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string goldenPath(const char* filename) {
    return std::string(VALLEYDSP_GOLDEN_DIR) + "/" + filename;
}

int32_t packTopographOutputs(const TopographEngine& eng) {
    int32_t m = 0;
    for (int i = 0; i < 6; ++i) {
        if (eng.getOutput(i) > 5.0f) {
            m |= (1 << i);
        }
    }
    return m;
}

} // namespace

// ============================================================================
// 1. Dattorro1997Tank & Dattorro (against Slice 2.1 scalar_dattorro.bin)
// ============================================================================

TEST_CASE("Engines Scalar: Dattorro1997Tank and Dattorro") {
    std::vector<float> out;
    out.reserve(8192);

    // Dattorro1997Tank standalone
    {
        auto tank = std::make_unique<Dattorro1997Tank>(44100.0, 16.0, 4.0);
        tank->setSampleRate(44100.0);
        tank->setTimeScale(0.1);
        tank->setDecay(0.85);
        tank->setDiffusion(7.5);
        tank->setModSpeed(4.0);
        tank->setModDepth(0.8);
        tank->setModShape(0.35);
        tank->setHighCutFrequency(6000.0);
        tank->setLowCutFrequency(120.0);

        for (int i = 0; i < 512; ++i) {
            if (i == 220) tank->freeze(true);
            if (i == 320) tank->freeze(false);
            if (i == 420) tank->clear();
            const double inL = (i == 0 || i == 422) ? 1.0 : 0.0;
            const double inR = (i == 0 || i == 422) ? -0.5 : 0.0;
            double lOut = 0.0;
            double rOut = 0.0;
            tank->process(inL, inR, &lOut, &rOut);
            out.push_back(static_cast<float>(lOut));
            out.push_back(static_cast<float>(rOut));
        }
    }

    // Dattorro full reverb: Scenario A (44100 Hz, 2048 samples, full tail + freeze + clear)
    {
        auto rev = std::make_unique<Dattorro>(192000.0, 16.0, 4.0);
        rev->setSampleRate(44100.0);
        rev->setTimeScale(0.1);
        rev->setPreDelay(0.002);
        rev->setInputFilterLowCutoffPitch(2.0);
        rev->setInputFilterHighCutoffPitch(8.5);
        rev->enableInputDiffusion(true);
        rev->setDecay(0.82);
        rev->setTankDiffusion(8.0);
        rev->setTankFilterLowCutFrequency(2.5);
        rev->setTankFilterHighCutFrequency(8.0);
        rev->setTankModSpeed(2.5);
        rev->setTankModDepth(0.75);
        rev->setTankModShape(0.5);

        for (int i = 0; i < 2048; ++i) {
            if (i == 1024) rev->freeze(true);
            if (i == 1400) rev->freeze(false);
            if (i == 1700) rev->clear();

            double inL = 0.0;
            double inR = 0.0;
            if (i < 16 || (i >= 1704 && i < 1712)) {
                inL = (i == 0 || i == 1704) ? 1.0 : 0.25 * std::sin(0.4 * static_cast<double>(i));
                inR = (i == 0 || i == 1704) ? 0.5 : -0.25 * std::cos(0.3 * static_cast<double>(i));
            }
            rev->process(inL, inR);
            out.push_back(static_cast<float>(rev->getLeftOutput()));
            out.push_back(static_cast<float>(rev->getRightOutput()));
        }

        // Scenario B (48000 Hz, input diffusion disabled, sine input)
        rev->setSampleRate(48000.0);
        rev->setTimeScale(0.25);
        rev->setPreDelay(0.0);
        rev->enableInputDiffusion(false);
        rev->setDecay(0.5);
        rev->setTankDiffusion(4.0);
        for (int i = 0; i < 512; ++i) {
            const double s = 0.5 * std::sin(2.0 * kPi * 330.0 * static_cast<double>(i) / 48000.0);
            rev->process(s, -0.5 * s);
            out.push_back(static_cast<float>(rev->getLeftOutput()));
            out.push_back(static_cast<float>(rev->getRightOutput()));
        }

        // Scenario C (96000 Hz, input diffusion enabled, pre-delay active)
        rev->setSampleRate(96000.0);
        rev->setTimeScale(0.15);
        rev->setPreDelay(0.001);
        rev->enableInputDiffusion(true);
        rev->setDecay(0.75);
        rev->setTankDiffusion(9.0);
        for (int i = 0; i < 512; ++i) {
            const double imp = (i == 0) ? 1.0 : 0.1 * std::sin(2.0 * kPi * 440.0 * static_cast<double>(i) / 96000.0);
            rev->process(imp, imp * 0.75);
            out.push_back(static_cast<float>(rev->getLeftOutput()));
            out.push_back(static_cast<float>(rev->getRightOutput()));
        }
    }

    valley::test::checkGolden(goldenPath("scalar_dattorro.bin"), out, 1e-6f);
}

// ============================================================================
// 2. PatternGenerator (against Slice 2.1 scalar_pattern_generator.bin, 0 ULP)
// ============================================================================

TEST_CASE("Engines Scalar: Topograph PatternGenerator") {
    std::vector<int32_t> out;
    out.reserve(4096);

    const std::array<uint8_t, 8> u8Vals = {0, 1, 64, 127, 128, 192, 254, 255};
    for (uint8_t a : u8Vals) {
        for (uint8_t b : u8Vals) {
            out.push_back(static_cast<int32_t>(U8U8MulShift8(a, b)));
            out.push_back(static_cast<int32_t>(U8Mix(a, b, static_cast<uint8_t>((a + b) / 2))));
        }
    }

    const std::array<PatternGeneratorMode, 2> drumModes = {PATTERN_HENRI, PATTERN_ORIGINAL};
    const std::array<std::pair<float, float>, 4> mapCoords = {{
        {0.0f, 0.0f},
        {0.25f, 0.75f},
        {0.5f, 0.5f},
        {0.99f, 0.99f}
    }};

    for (PatternGeneratorMode mode : drumModes) {
        for (int accAltIdx = 0; accAltIdx < 2; ++accAltIdx) {
            PatternGenerator pg;
            pg.setPatternMode(mode);
            CHECK(pg.getPatternMode() == mode);
            pg.setRandomness(0.0f);
            pg.setAccentAltMode(accAltIdx == 1);
            pg.setBDDensity(0.75f);
            pg.setSDDensity(0.60f);
            pg.setHHDensity(0.85f);

            for (size_t c = 0; c < mapCoords.size(); ++c) {
                pg.setMapX(mapCoords[c].first);
                pg.setMapY(mapCoords[c].second);
                pg.reset();

                const uint8_t pulses = (c == 0) ? 1 : (c == 1 ? 3 : 6);
                const int numTicks = (c == 0) ? 96 : (c == 1 ? 32 : 16);
                for (int t = 0; t < numTicks; ++t) {
                    if (c == 0 && t == 48) {
                        pg.reset();
                    }
                    pg.tick(pulses);
                    out.push_back(static_cast<int32_t>(pg.getAllStates()));
                    out.push_back(static_cast<int32_t>(pg.getBeat()));
                    for (uint8_t ch = 0; ch < 6; ++ch) {
                        out.push_back(static_cast<int32_t>(pg.getDrumState(ch)));
                    }
                }
            }
        }
    }

    for (int accAltIdx = 0; accAltIdx < 2; ++accAltIdx) {
        PatternGenerator pg;
        pg.setPatternMode(PATTERN_EUCLIDEAN);
        CHECK(pg.getPatternMode() == PATTERN_EUCLIDEAN);
        pg.setAccentAltMode(accAltIdx == 1);
        pg.setEuclideanLength(0, 0.25f);
        pg.setEuclideanLength(1, 0.50f);
        pg.setEuclideanLength(2, 0.75f);
        CHECK(pg.getEuclideanLength(0) == static_cast<uint8_t>(0.25f * 255.0));
        CHECK(pg.getEuclideanLength(1) == static_cast<uint8_t>(0.50f * 255.0));
        CHECK(pg.getEuclideanLength(2) == static_cast<uint8_t>(0.75f * 255.0));
        pg.setBDDensity(0.50f);
        pg.setSDDensity(0.75f);
        pg.setHHDensity(0.90f);
        pg.reset();

        for (int t = 0; t < 96; ++t) {
            if (t == 60) {
                pg.reset();
            }
            pg.tick(1);
            out.push_back(static_cast<int32_t>(pg.getAllStates()));
            out.push_back(static_cast<int32_t>(pg.getBeat()));
        }
    }

    valley::test::checkGolden(goldenPath("scalar_pattern_generator.bin"), out);

    // Stochastic randomness > 0 sanity check
    for (PatternGeneratorMode mode : drumModes) {
        PatternGenerator pg;
        pg.setPatternMode(mode);
        pg.setMapX(0.5f);
        pg.setMapY(0.5f);
        pg.setBDDensity(0.65f);
        pg.setSDDensity(0.65f);
        pg.setHHDensity(0.65f);
        pg.setRandomness(1.0f);
        pg.reset();

        int activeHits = 0;
        for (int t = 0; t < 192; ++t) {
            pg.tick(1);
            const uint8_t st = pg.getAllStates();
            CHECK((st & 0x40u) != 0);
            CHECK(pg.getBeat() <= 1);
            for (uint8_t ch = 0; ch < 6; ++ch) {
                const uint8_t ds = pg.getDrumState(ch);
                CHECK(ds <= 1);
                activeHits += ds;
            }
        }
        CHECK(activeHits > 0);
    }
}

// ============================================================================
// 3. PlateauEngine (against Slice 2.3 engine_plateau.bin, <= 1e-6f)
// ============================================================================

TEST_CASE("Engines Scalar: PlateauEngine") {
    std::vector<float> out;
    out.reserve(1024);

    auto pl = std::make_unique<PlateauEngine>(44100.0f);

    pl->setSize(0.08f);
    pl->setDecay(scale(0.0f, 0.0f, 10.0f, 0.1f, 0.999f) + 0.85f);
    pl->setDiffusion(8.5f);
    pl->setPreDelay(0.001f);
    pl->setPreDelayCV(1.5f);
    pl->setPreDelayCVSensitivity(0);
    pl->setInputDampLow(10.0f - clip(8.0f + 5.0f, 0.0f, 10.0f));
    pl->setInputDampHigh(clip(8.5f + 5.0f, 0.0f, 10.0f));
    pl->setReverbDampLow(10.0f - clip(7.5f + 5.0f, 0.0f, 10.0f));
    pl->setReverbDampHigh(clip(8.0f + 5.0f, 0.0f, 10.0f));
    pl->setModSpeed(0.45f);
    pl->setModDepth(4.0f);
    pl->setModShape(0.35f);
    pl->setDry(0.6f);
    pl->setWet(0.8f);

    // Phase 1 (samples 0..599): Stereo impulse + asymmetric dual-sine burst -> reverb build-up
    for (int s = 0; s < 600; ++s) {
        float inL = 0.0f;
        float inR = 0.0f;
        if (s < 120) {
            const float t = static_cast<float>(s);
            inL = (s == 0 ? 8.0f : 0.0f) + 5.5f * std::sin(0.19f * t);
            inR = (s == 4 ? -7.5f : 0.0f) + 4.8f * std::cos(0.27f * t);
        }
        pl->process(inL, inR);
        if ((s % 4) == 0) {
            out.push_back(pl->getLeftOutput());
            out.push_back(pl->getRightOutput());
        }
    }

    // Phase 2 (samples 600..899): Freeze toggle latch -> hold frozen tail -> unfreeze
    pl->setFreezeToggle(true);
    for (int s = 0; s < 300; ++s) {
        pl->setFreezeInput((s >= 0 && s < 5) || (s >= 200 && s < 205));
        pl->process(0.0f, 0.0f);
        if ((s % 4) == 0) {
            out.push_back(pl->getLeftOutput());
            out.push_back(pl->getRightOutput());
        }
    }
    pl->setFreezeToggle(false);
    pl->setFreezeInput(false);

    // Phase 3 (samples 900..1349): Clear trigger -> 4ms fadeOut -> reverb.clear() -> 4ms fadeIn
    for (int s = 0; s < 450; ++s) {
        pl->setClearInput(s >= 8 && s < 20);
        const float inL = 2.5f * std::sin(0.15f * static_cast<float>(s));
        const float inR = -2.0f * std::cos(0.21f * static_cast<float>(s));
        pl->process(inL, inR);
        if ((s % 3) == 0) {
            out.push_back(pl->getLeftOutput());
            out.push_back(pl->getRightOutput());
        }
    }
    pl->setClearInput(false);
    CHECK(pl->isCleared());

    // Phase 4: Tuned mode, -18 dB input sensitivity, diffuseInput off, softDriveOutput saturator,
    // low pre-delay CV sensitivity, mono-left normalling, and 48 kHz sample rate
    pl->setSampleRate(48000.0f);
    pl->setTunedMode(true);
    pl->setSize(0.35f);
    pl->setDiffuseInput(false);
    pl->setInputSensitivity(1);
    pl->setPreDelayCVSensitivity(1);
    pl->setOutputSaturation(true);
    pl->setDry(1.0f);
    pl->setWet(1.0f);
    for (int s = 0; s < 320; ++s) {
        const float t = static_cast<float>(s);
        const float inL = (s < 160) ? (9.5f * std::sin(0.22f * t)) : 0.0f;
        pl->process(inL, 0.0f, true, false);
        if ((s % 4) == 0) {
            out.push_back(pl->getLeftOutput());
            out.push_back(pl->getRightOutput());
        }
    }

    valley::test::checkGolden(goldenPath("engine_plateau.bin"), out, 1e-6f);
}

// ============================================================================
// 4. TopographEngine (against Slice 2.3 engine_topograph.bin <= 1e-6f &
//    engine_topograph_events.bin 0 ULP exact sample-index edge parity)
// ============================================================================

TEST_CASE("Engines Scalar: TopographEngine") {
    std::vector<float> outF;
    std::vector<int32_t> outEvents;
    outF.reserve(2600);
    outEvents.reserve(400);

    // Scenario A: Internal Metronome (240 BPM at 44100 Hz) with swing = 0.35 in PULSE and GATE modes,
    // PATTERN_HENRI with chaos = 0 (randomness = 0 -> deterministic).
    for (int gateMode = 0; gateMode < 2; ++gateMode) {
        TopographEngine topo(44100.0f);
        topo.setPatternMode(PATTERN_HENRI);
        topo.setAccOutputMode(gateMode == 1 ? TopographEngine::ACC_CLK_RST
                                            : TopographEngine::INDIVIDUAL_ACCENTS);
        topo.setTriggerOutputMode(gateMode == 0 ? TopographEngine::PULSE : TopographEngine::GATE);
        topo.setTempoParam(1.0f);
        topo.setSwing(0.35f);
        topo.setMapX(0.38f);
        topo.setMapY(0.64f);
        topo.setChaos(0.0f);
        topo.setBDDensity(0.78f);
        topo.setSDDensity(0.72f);
        topo.setHHDensity(0.85f);

        int32_t prevMask = -1;
        for (int32_t s = 0; s < 6800; ++s) {
            if (s == 1) {
                topo.toggleRunning();
            }
            topo.process();

            const int32_t mask = packTopographOutputs(topo);
            if (mask != prevMask) {
                outEvents.push_back(s);
                outEvents.push_back(mask);
                prevMask = mask;
            }
            if ((s % 73) == 0) {
                for (int ch = 0; ch < 6; ++ch) {
                    outF.push_back(topo.getOutput(ch));
                }
            }
        }
    }

    // Scenario B: External clock mode across UGraph modes (0=PATTERN_ORIGINAL, 1=PATTERN_HENRI, 2=PATTERN_EUCLIDEAN)
    // and clock resolutions (4 PPQN, 8 PPQN, 24 PPQN), MOMENTARY run, mid-sequence RESET, PULSE & ext GATE.
    const std::array<PatternGeneratorMode, 3> ugraphModes = {
        PATTERN_ORIGINAL,
        PATTERN_HENRI,
        PATTERN_EUCLIDEAN,
    };
    const std::array<ClockResolution, 3> clockResolutions = {
        CLOCK_RESOLUTION_4_PPQN,
        CLOCK_RESOLUTION_8_PPQN,
        CLOCK_RESOLUTION_24_PPQN,
    };

    for (int m = 0; m < 3; ++m) {
        TopographEngine ug(48000.0f);
        ug.setPatternMode(ugraphModes[m]);
        ug.setAccOutputMode((m & 1) != 0 ? TopographEngine::ACC_CLK_RST
                                         : TopographEngine::INDIVIDUAL_ACCENTS);
        ug.setRunMode(TopographEngine::MOMENTARY);
        ug.setRunning(true);
        ug.setTempoParam(0.0f);
        ug.setExtClockResolution(clockResolutions[m]);
        ug.setTriggerOutputMode(m == 1 ? TopographEngine::GATE : TopographEngine::PULSE);
        ug.setMapX(0.62f);
        ug.setMapY(0.29f);
        ug.setChaos(ugraphModes[m] == PATTERN_EUCLIDEAN ? 0.45f : 0.0f);
        ug.setBDDensity(0.75f);
        ug.setSDDensity(0.68f);
        ug.setHHDensity(0.82f);

        int32_t prevMask = -1;
        for (int32_t s = 0; s < 3200; ++s) {
            const int phaseInCycle = s % 80;
            const bool extClockEdge = (s > 0 && phaseInCycle == 2);
            const bool extClockHigh = (s > 0 && phaseInCycle >= 2 && phaseInCycle < 42);
            if (s == 1601) {
                ug.reset();
            }
            ug.process(extClockEdge, extClockHigh);

            const int32_t mask = packTopographOutputs(ug);
            if (mask != prevMask) {
                outEvents.push_back(s);
                outEvents.push_back(mask);
                prevMask = mask;
            }
            if (phaseInCycle == 4 || phaseInCycle == 44) {
                for (int ch = 0; ch < 6; ++ch) {
                    outF.push_back(ug.getOutput(ch));
                }
            }
        }
    }

    valley::test::checkGolden(goldenPath("engine_topograph.bin"), outF, 1e-6f);
    valley::test::checkGolden(goldenPath("engine_topograph_events.bin"), outEvents);
}
