#include <doctest.h>

#include "golden_io.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <valley/dsp/generators/DOsc.hpp>
#include <valley/dsp/generators/Noise.hpp>
#include <valley/dsp/modulation/DADSR.hpp>
#include <valley/dsp/modulation/DLFO.hpp>
#include <valley/dsp/modulation/LFO.hpp>
#include <valley/dsp/modulation/LinearEnvelope.hpp>
#include <valley/engines/Chords.hpp>
#include <valley/engines/DexterRoutingMatrix.hpp>

namespace {

constexpr std::array<float, 3> kSampleRates = {44100.0f, 48000.0f, 96000.0f};

std::string goldenPath(const char* filename) {
    return std::string(VALLEYDSP_GOLDEN_DIR) + "/" + filename;
}

} // namespace

TEST_CASE("Scalar DSP 2: DOsc") {
    std::vector<float> out;
    out.reserve(4096);

    const std::array<float, 3> pwms = {0.1f, 0.5f, 0.9f};
    const std::array<float, 4> freqs = {110.0f, 440.0f, 3520.0f, 30000.0f};

    for (size_t s = 0; s < kSampleRates.size(); ++s) {
        DOsc osc;
        osc.setSampleRate(kSampleRates[s]);
        osc.pwm = pwms[s];
        osc.setFrequency(freqs[s]);
        osc.setSubWave(static_cast<int>(s));

        for (int h = 0; h < DOsc::NUM_HARMONICS; ++h) {
            osc.setSubOctave(h);
            for (int i = 0; i < 32; ++i) {
                osc.process();
                out.push_back(osc.saw);
                out.push_back(osc.pulse);
                out.push_back(osc.subSaw);
                out.push_back(osc.subPulse);
            }
        }
    }

    // Nyquist frequency clamp corner
    {
        DOsc osc;
        osc.setSampleRate(44100.0f);
        osc.setFrequency(freqs[3]);
        osc.setSubOctave(DOsc::OCTAVE_HARMONIC);
        osc.setSubWave(2);
        for (int i = 0; i < 32; ++i) {
            osc.process();
            out.push_back(osc.saw);
            out.push_back(osc.pulse);
            out.push_back(osc.subSaw);
            out.push_back(osc.subPulse);
        }
    }

    valley::test::checkGolden(goldenPath("scalar_dosc.bin"), out);
}

TEST_CASE("Scalar DSP 2: WhiteNoise and PinkNoise") {
    // WhiteNoise: finite, within [-1, 1], non-degenerate
    {
        WhiteNoise wn;
        double sum = 0.0;
        double sumSq = 0.0;
        float minVal = 1.0f;
        float maxVal = -1.0f;
        constexpr int kN = 2048;

        for (int i = 0; i < kN; ++i) {
            const float v = wn.process();
            REQUIRE(std::isfinite(v));
            CHECK(v >= -1.0f);
            CHECK(v <= 1.0f);
            CHECK(wn.getValue() == v);
            sum += v;
            sumSq += static_cast<double>(v) * static_cast<double>(v);
            if (v < minVal) minVal = v;
            if (v > maxVal) maxVal = v;
        }
        const double mean = sum / kN;
        const double variance = (sumSq / kN) - (mean * mean);
        CHECK(minVal < -0.5f);
        CHECK(maxVal > 0.5f);
        CHECK(variance > 0.1);
    }

    // PinkNoise across sample rates: finite, bounded, reset on setSampleRate, non-degenerate
    for (float sr : kSampleRates) {
        PinkNoise pn;
        pn.setSampleRate(static_cast<double>(sr));
        CHECK(pn.getValue() == 0.0);

        double sum = 0.0;
        double sumSq = 0.0;
        double minVal = 1e9;
        double maxVal = -1e9;
        constexpr int kN = 2048;

        for (int i = 0; i < kN; ++i) {
            const double v = pn.process();
            REQUIRE(std::isfinite(v));
            CHECK(std::fabs(v) < 5.0);
            CHECK(pn.getValue() == v);
            sum += v;
            sumSq += v * v;
            if (v < minVal) minVal = v;
            if (v > maxVal) maxVal = v;
        }
        const double mean = sum / kN;
        const double variance = (sumSq / kN) - (mean * mean);
        CHECK(minVal < 0.0);
        CHECK(maxVal > 0.0);
        CHECK(variance > 1e-4);
    }
}

TEST_CASE("Scalar DSP 2: DEnv (DADSR)") {
    std::vector<float> out;
    out.reserve(3000);

    // Full ADSR gate lifecycle across sample rates
    for (float sr : kSampleRates) {
        DEnv env;
        env.setSampleRate(sr);
        env.attackTime = 0.15f;
        env.decayTime = 0.2f;
        env.sustain = 0.45f;
        env.releaseTime = 0.2f;
        env.timeScale = 1.5f;
        env.loop = false;

        for (int i = 0; i < 400; ++i) {
            const float gate = (i >= 8 && i < 240) ? 1.0f : 0.0f;
            env.process(gate, 0.0f);
            out.push_back(env.value);
        }
    }

    // Trigger-only pulse (attack -> release without gate)
    {
        DEnv env;
        env.setSampleRate(44100.0f);
        env.attackTime = 0.1f;
        env.decayTime = 0.2f;
        env.sustain = 0.6f;
        env.releaseTime = 0.15f;
        for (int i = 0; i < 256; ++i) {
            const float trig = (i == 4 || i == 140) ? 1.0f : 0.0f;
            env.process(0.0f, trig);
            out.push_back(env.value);
        }
    }

    // Looping mode & corner parameters
    {
        DEnv env;
        env.setSampleRate(48000.0f);
        env.attackTime = 0.05f;
        env.decayTime = 0.1f;
        env.sustain = 0.25f;
        env.releaseTime = 0.05f;
        env.timeScale = 2.0f;
        env.loop = true;

        for (int i = 0; i < 256; ++i) {
            const float gate = (i >= 4 && i < 200) ? 1.0f : 0.0f;
            env.process(gate, 0.0f);
            out.push_back(env.value);
        }
    }

    valley::test::checkGolden(goldenPath("scalar_dadsr.bin"), out);
}

TEST_CASE("Scalar DSP 2: DLFO") {
    std::vector<float> out;
    out.reserve(4096);

    const std::array<float, 3> freqs = {220.0f, 440.0f, 880.0f};
    for (size_t s = 0; s < kSampleRates.size(); ++s) {
        DLFO lfo;
        lfo.setSampleRate(kSampleRates[s]);
        lfo.setFrequency(freqs[s]);

        int shChanges = 0;
        float prevSh = lfo.out[DLFO::SH_WAVE];
        double noiseSumSq = 0.0;

        for (int i = 0; i < 256; ++i) {
            lfo.sync((i >= 100 && i < 104) ? 1.0f : 0.0f);
            lfo.trigger((i >= 150 && i < 154) ? 1.0f : 0.0f);

            lfo.process();

            out.push_back(lfo.out[DLFO::SINE_WAVE]);
            out.push_back(lfo.out[DLFO::TRI_WAVE]);
            out.push_back(lfo.out[DLFO::SAW_UP_WAVE]);
            out.push_back(lfo.out[DLFO::SAW_DOWN_WAVE]);
            out.push_back(lfo.out[DLFO::SQUARE_WAVE]);

            const float sh = lfo.out[DLFO::SH_WAVE];
            const float nz = lfo.out[DLFO::NOISE_WAVE];
            REQUIRE(std::isfinite(sh));
            REQUIRE(std::isfinite(nz));
            CHECK(sh >= -1.0f);
            CHECK(sh <= 1.0f);
            CHECK(nz >= -1.0f);
            CHECK(nz <= 1.0f);
            if (sh != prevSh) {
                ++shChanges;
                prevSh = sh;
            }
            noiseSumSq += static_cast<double>(nz) * static_cast<double>(nz);
        }

        CHECK(shChanges > 0);
        CHECK(noiseSumSq > 10.0);
    }

    valley::test::checkGolden(goldenPath("scalar_dlfo.bin"), out);
}

TEST_CASE("Scalar DSP 2: LFO and TriSawLFO") {
    std::vector<float> out;
    out.reserve(4096);

    const std::array<double, 4> phases = {0.0, 0.25, -0.25, 0.75};
    for (float sr : kSampleRates) {
        LFO lfo;
        lfo.setSamplerate(static_cast<double>(sr));
        lfo.setFrequency(330.0);
        for (double ph : phases) {
            lfo.phase = ph;
            for (int i = 0; i < 64; ++i) {
                out.push_back(static_cast<float>(lfo.process()));
            }
        }
    }

    const std::array<double, 6> revPoints = {0.0, 0.0001, 0.25, 0.5, 0.85, 1.0};
    for (float sr : kSampleRates) {
        TriSawLFO tri(static_cast<double>(sr), 440.0);
        for (double rp : revPoints) {
            tri.setRevPoint(rp);
            for (int i = 0; i < 64; ++i) {
                if (i == 32) {
                    tri.setFrequency(880.0);
                }
                const double v = tri.process();
                CHECK(tri.getOutput() == v);
                out.push_back(static_cast<float>(v));
            }
        }
        tri.setSamplerate(static_cast<double>(sr) * 0.5);
        for (int i = 0; i < 32; ++i) {
            out.push_back(static_cast<float>(tri.process()));
        }
    }

    valley::test::checkGolden(goldenPath("scalar_lfo.bin"), out);
}

TEST_CASE("Scalar DSP 2: LinearEnvelope") {
    std::vector<float> out;
    out.reserve(2048);

    const std::array<std::pair<float, float>, 3> ramps = {{
        {0.0f, 1.0f},
        {1.0f, 0.0f},
        {-2.5f, 3.75f}
    }};

    for (size_t s = 0; s < kSampleRates.size(); ++s) {
        LinearEnvelope env;
        // Verify default-initialized members are UBSan-clean prior to trigger
        CHECK(env.currentValue == 0.0f);
        CHECK(env.justFinished == false);
        env.setSampleRate(kSampleRates[s]);
        env.setTime(0.002f);
        env.setStartEndPoints(ramps[s].first, ramps[s].second);

        for (int i = 0; i < 300; ++i) {
            if (i == 4 || i == 160) {
                env.trigger();
            }
            const float v = env.process();
            out.push_back(v);
            out.push_back(env.justFinished ? 1.0f : 0.0f);
        }
    }

    valley::test::checkGolden(goldenPath("scalar_linear_envelope.bin"), out);
}

TEST_CASE("Scalar DSP 2: Chords") {
    std::vector<float> out;
    out.reserve(1024);

    for (int c = 0; c < NUM_CHORDS; ++c) {
        CHECK(!chords[c].getName().empty());
        const Notes notes = chords[c].getNotes();
        CHECK(notes.size() == chords[c].size());
        out.push_back(static_cast<float>(chords[c].size()));
        for (float n : notes) {
            out.push_back(n);
        }
    }

    const std::array<int, 5> invChords = {
        CHORD_ONE_NOTE, CHORD_MAJOR_TRIAD, CHORD_DOM_9TH, CHORD_MINOR_11TH, CHORD_OCT_2OCT
    };
    const std::array<int, 7> invCounts = {-5, -2, -1, 0, 1, 2, 5};

    for (int chordIdx : invChords) {
        for (int inv : invCounts) {
            for (int full = 0; full < 2; ++full) {
                Notes notes = chords[chordIdx].getNotes();
                invertNotes(notes, inv, full == 1);
                for (float n : notes) {
                    out.push_back(n);
                }
            }
        }
    }

    const std::array<int, 4> detChords = {
        CHORD_ONE_NOTE, CHORD_MAJOR_TRIAD, CHORD_MINOR_11TH, CHORD_UNISON8
    };
    const std::array<float, 4> detAmounts = {-1.0f, 0.0f, 0.35f, 1.0f};
    for (int chordIdx : detChords) {
        for (float amt : detAmounts) {
            Notes notes = chords[chordIdx].getNotes();
            detuneNotes(notes, amt);
            for (float n : notes) {
                out.push_back(n);
            }
        }
    }

    valley::test::checkGolden(goldenPath("scalar_chords.bin"), out);
}

TEST_CASE("Scalar DSP 2: DexterRoutingMatrix") {
    std::vector<float> out;
    out.reserve(512);

    DexterRoutingMatrix mtx;

    for (int d = 0; d < DexterRoutingMatrix::NUM_DESTS; ++d) {
        const auto dest = static_cast<DexterRoutingMatrix::Destination>(d);
        for (int r = 0; r < 4; ++r) {
            mtx.setRowDestination(r, DexterRoutingMatrix::PITCH_DEST);
            mtx.setRowSourceValue(r, 0.0f);
            mtx.setRowDepth(r, 0.0f);
        }
        mtx.setRowDestination(d % 4, dest);
        mtx.setRowSourceValue(d % 4, -0.75f + 0.15f * static_cast<float>(d));
        mtx.setRowDepth(d % 4, 0.5f);
        mtx.process();
        for (int k = 0; k < DexterRoutingMatrix::NUM_DESTS; ++k) {
            out.push_back(mtx.getDestinationValue(
                static_cast<DexterRoutingMatrix::Destination>(k)));
        }
    }

    mtx.setRowDestination(0, DexterRoutingMatrix::RATIO_DEST);
    mtx.setRowSourceValue(0, 0.5f);
    mtx.setRowDepth(0, 0.8f);

    mtx.setRowDestination(1, DexterRoutingMatrix::RATIO_DEST);
    mtx.setRowSourceValue(1, -0.25f);
    mtx.setRowDepth(1, 0.4f);

    mtx.setRowDestination(2, DexterRoutingMatrix::WAVE_BANK_DEST);
    mtx.setRowSourceValue(2, 1.0f);
    mtx.setRowDepth(2, -0.5f);

    mtx.setRowDestination(3, DexterRoutingMatrix::SYNC_MODE_DEST);
    mtx.setRowSourceValue(3, 0.75f);
    mtx.setRowDepth(3, 1.0f);

    mtx.process();
    for (int k = 0; k < DexterRoutingMatrix::NUM_DESTS; ++k) {
        out.push_back(mtx.getDestinationValue(
            static_cast<DexterRoutingMatrix::Destination>(k)));
    }

    for (int r = 0; r < 4; ++r) {
        mtx.setRowDestination(r, DexterRoutingMatrix::LEVEL_DEST);
        mtx.setRowSourceValue(r, 0.25f * static_cast<float>(r + 1));
        mtx.setRowDepth(r, (r % 2 == 0) ? 0.5f : -0.5f);
    }
    mtx.process();
    for (int k = 0; k < DexterRoutingMatrix::NUM_DESTS; ++k) {
        out.push_back(mtx.getDestinationValue(
            static_cast<DexterRoutingMatrix::Destination>(k)));
    }

    valley::test::checkGolden(goldenPath("scalar_dexter_routing_matrix.bin"), out);
}
