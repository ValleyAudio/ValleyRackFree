#include <doctest.h>

#include "golden_io.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <valley/utilities/Utilities.hpp>
#include <valley/timers/Metronome.hpp>
#include <valley/timers/Oneshot.hpp>
#include <valley/dsp/delays/InterpDelay.hpp>
#include <valley/dsp/delays/AllpassFilter.hpp>
#include <valley/dsp/delays/MultiTapInterpDelay.hpp>
#include <valley/dsp/delays/MultiTapAllpassFilter.hpp>
#include <valley/dsp/shaping/NonLinear.hpp>
#include <valley/dsp/filters/OnePoleFilters.hpp>
#include <valley/dsp/filters/OTAFilter.hpp>
#include <valley/dsp/fx/DiodeRingMod.hpp>

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr std::array<float, 3> kSampleRates = {44100.0f, 48000.0f, 96000.0f};

std::string goldenPath(const char* filename) {
    return std::string(VALLEYDSP_GOLDEN_DIR) + "/" + filename;
}

float testStimulus(int i, int n) {
    if (i == 0) {
        return 1.0f;
    }
    if (i == n / 2) {
        return -0.75f;
    }
    const double t = static_cast<double>(i);
    return static_cast<float>(0.6 * std::sin(2.0 * kPi * 0.037 * t) +
                              0.25 * std::sin(2.0 * kPi * 0.19 * t));
}

} // namespace

TEST_CASE("Scalar DSP 1: Utilities") {
    std::vector<float> outFloat;
    outFloat.reserve(256);

    const std::array<float, 6> fracs = {-0.25f, 0.0f, 0.25f, 0.5f, 1.0f, 1.25f};
    for (float f : fracs) {
        outFloat.push_back(linterp(-2.5f, 3.75f, f));
        outFloat.push_back(static_cast<float>(linterp(10.0, -4.0, static_cast<double>(f))));
    }

    const std::array<float, 7> clipVals = {-10.0f, -1.0f, -0.5f, 0.0f, 0.5f, 1.0f, 10.0f};
    for (float v : clipVals) {
        outFloat.push_back(clip(v, -1.0f, 1.0f));
        outFloat.push_back(clip(v, 0.0f, 0.75f));
    }

    const std::array<float, 7> scaleVals = {-1.5f, -1.0f, 0.0f, 0.25f, 0.5f, 1.0f, 2.0f};
    for (float v : scaleVals) {
        outFloat.push_back(scale(v, -1.0f, 1.0f, 0.0f, 10.0f));
        outFloat.push_back(scale(v, 0.0f, 1.0f, 5.0f, -5.0f));
    }

    for (int i = -24; i <= 24; ++i) {
        const float x = static_cast<float>(i) * 0.13f;
        outFloat.push_back(semitone(x));
    }

    for (int i = -40; i <= 48; ++i) {
        const float pitch = static_cast<float>(i) * 0.125f;
        outFloat.push_back(pitch2freq(pitch));
    }

    valley::test::checkGolden(goldenPath("scalar_utilities.bin"), outFloat);

    std::vector<int32_t> outInt;
    outInt.reserve(272);
    for (int v = -5; v <= 10; ++v) {
        outInt.push_back(clip(v, 0, 7));
    }
    uint32_t w = 521288629u;
    uint32_t z = 362436069u;
    for (int i = 0; i < 256; ++i) {
        outInt.push_back(static_cast<int32_t>(mwcRand(w, z)));
    }
    valley::test::checkGolden(goldenPath("scalar_utilities_int.bin"), outInt);

#ifdef _WIN32
    CHECK(extractDirectoryFromFilePath("C:\\foo\\bar\\file.wav") == "C:\\foo\\bar");
    CHECK(extractDirectoryFromFilePath("file.wav") == "");
#else
    CHECK(extractDirectoryFromFilePath("/Users/test/audio/wave.wav") == "/Users/test/audio");
    CHECK(extractDirectoryFromFilePath("/root.wav") == "");
    CHECK(extractDirectoryFromFilePath("plain.wav") == "");
    CHECK(extractDirectoryFromFilePath("") == "");
#endif
}

TEST_CASE("Scalar DSP 1: Metronome") {
    std::vector<float> out;
    out.reserve(3000);

    {
        Metronome m;
        m.setTempo(240.0f);
        m.setDivision(64.0f);
        m.setPhase(0.0f);
        for (int i = 0; i < 256; ++i) {
            if (i == 128) {
                m.reset();
            }
            m.process();
            out.push_back(m.hasTicked() ? 1.0f : 0.0f);
            out.push_back(m.getElapsedTickTime());
        }
    }

    const std::array<float, 3> phases = {0.0f, 0.25f, 0.75f};
    for (size_t s = 0; s < kSampleRates.size(); ++s) {
        const float sr = kSampleRates[s];
        Metronome m(180.0f, sr, 96.0f, phases[s]);
        for (int i = 0; i < 320; ++i) {
            if (i == 100) {
                m.setTempo(300.0f);
                m.setDivision(128.0f);
            }
            if (i == 180) {
                m.setPhase(0.5f);
            }
            if (i == 220) {
                m.reset();
            }
            if (i == 260) {
                m.setSampleRate(sr * 0.5f);
            }
            m.process();
            out.push_back(m.hasTicked() ? 1.0f : 0.0f);
            out.push_back(m.getElapsedTickTime());
        }
    }

    valley::test::checkGolden(goldenPath("scalar_metronome.bin"), out);
}

TEST_CASE("Scalar DSP 1: Oneshot") {
    std::vector<int32_t> out;
    out.reserve(1500);

    {
        Oneshot os;
        os.setDuration(-0.5f);
        os.trigger();
        for (int i = 0; i < 8; ++i) {
            os.process();
            out.push_back(os.getState());
        }
        os.setDuration(0.001f);
        os.trigger();
        for (int i = 0; i < 128; ++i) {
            if (i == 20) {
                os.trigger();
            }
            os.process();
            out.push_back(os.getState());
        }
    }

    for (float sr : kSampleRates) {
        Oneshot os(0.0015f, sr);
        for (int i = 0; i < 320; ++i) {
            if (i == 4 || i == 200) {
                os.trigger();
            }
            if (i == 180) {
                os.setSampleRate(sr * 0.5f);
                os.setDuration(0.001f);
            }
            os.process();
            out.push_back(os.getState());
        }
    }

    valley::test::checkGolden(goldenPath("scalar_oneshot.bin"), out);
}

TEST_CASE("Scalar DSP 1: Delays and Allpass filters") {
    std::vector<float> out;
    out.reserve(4096);

    {
        InterpDelay<float> d(64, 0);
        const std::array<float, 5> delayTimes = {0.0f, 5.35f, 31.75f, -4.0f, 99.0f};
        for (size_t c = 0; c < delayTimes.size(); ++c) {
            d.setDelayTime(delayTimes[c]);
            for (int i = 0; i < 80; ++i) {
                if (c == 1 && i == 40) {
                    d.clear();
                }
                d.input = testStimulus(i, 80);
                d.process();
                out.push_back(d.output);
                out.push_back(d.tap(7));
                out.push_back(d.tap(63));
            }
        }
    }

    {
        InterpDelay<double> d(32, 4);
        d.setDelayTime(12.625);
        for (int i = 0; i < 96; ++i) {
            d.input = static_cast<double>(testStimulus(i, 96));
            d.process();
            out.push_back(static_cast<float>(d.output));
        }
    }

    {
        AllpassFilter<float> ap(64, 11, 0.65f);
        for (int i = 0; i < 160; ++i) {
            if (i == 60) {
                ap.setGain(-0.72f);
            }
            if (i == 110) {
                ap.clear();
                ap.setGain(0.0f);
            }
            ap.input = testStimulus(i, 160);
            out.push_back(ap.process());
        }

        AllpassFilter<double> apd(48, 7, -0.5);
        for (int i = 0; i < 96; ++i) {
            apd.input = static_cast<double>(testStimulus(i, 96));
            out.push_back(static_cast<float>(apd.process()));
        }
    }

    {
        NestedAllPassType1<float> nap(64, 9, 17);
        nap.gain1 = 0.5f;
        nap.gain2 = -0.4f;
        nap.decay1 = 0.8f;
        nap.decay2 = 0.7f;
        for (int i = 0; i < 160; ++i) {
            if (i == 80) {
                nap.clear();
            }
            nap.input = testStimulus(i, 160);
            out.push_back(nap.process());
        }
    }

    {
        MultiTapInterpDelay<float, 4> mt1(64, 6.25f);
        mt1.setDelayTime(1, 13.5f);
        mt1.setDelayTime(2, -3.0f);
        mt1.setDelayTime(3, 100.0f);
        for (int i = 0; i < 96; ++i) {
            if (i == 48) {
                mt1.clear();
            }
            mt1.input = testStimulus(i, 96);
            mt1.process();
            for (int t = 0; t < 4; ++t) {
                out.push_back(mt1.output[t]);
            }
        }

        std::array<float, 4> initTimes = {0.0f, 3.25f, 11.5f, 29.8f};
        MultiTapInterpDelay<float, 4> mt2(64, initTimes);
        for (int i = 0; i < 64; ++i) {
            if (i == 32) {
                mt2.setDelayTimes({2.5f, 8.75f, 19.1f, 40.0f});
            }
            mt2.input = testStimulus(i, 64);
            mt2.process();
            for (int t = 0; t < 4; ++t) {
                out.push_back(mt2.output[t]);
            }
        }
    }

    {
        MultiTapAllpassFilter<float, 3> mtap1(64, 7, 0.6f);
        for (int i = 0; i < 80; ++i) {
            if (i == 40) {
                mtap1.clear();
            }
            mtap1.input = testStimulus(i, 80);
            out.push_back(mtap1.process());
            out.push_back(mtap1.delay.output[1]);
            out.push_back(mtap1.delay.output[2]);
        }

        std::array<float, 3> tapTimes = {5.5f, 12.25f, 23.75f};
        MultiTapAllpassFilter<float, 3> mtap2(64, tapTimes, -0.55f);
        for (int i = 0; i < 80; ++i) {
            mtap2.input = testStimulus(i, 80);
            out.push_back(mtap2.process());
            out.push_back(mtap2.delay.output[1]);
            out.push_back(mtap2.delay.output[2]);
        }
    }

    valley::test::checkGolden(goldenPath("scalar_delays.bin"), out);
}

TEST_CASE("Scalar DSP 1: NonLinear tanhDriveSignal") {
    std::vector<float> out;
    out.reserve(1024);

    const std::array<float, 5> drives = {0.0f, 0.5f, 1.0f, 1.5f, 3.0f};
    const std::array<float, 9> exactCorners = {
        -2.0f, -1.25f, -1.0f, -0.75f, 0.0f, 0.75f, 1.0f, 1.25f, 2.0f
    };

    for (float d : drives) {
        for (float x : exactCorners) {
            out.push_back(tanhDriveSignal(x, d));
        }
        for (int i = -60; i <= 60; ++i) {
            const float x = static_cast<float>(i) * 0.05f;
            out.push_back(tanhDriveSignal(x, d));
        }
    }

    valley::test::checkGolden(goldenPath("scalar_nonlinear.bin"), out);
}

TEST_CASE("Scalar DSP 1: OnePole filters and DCBlocker") {
    std::vector<float> out;
    out.reserve(4096);

    const std::array<double, 4> lpCutoffs = {50.0, 1000.0, 8000.0, 20000.0};
    for (float sr : kSampleRates) {
        const double dsr = static_cast<double>(sr);
        OnePoleLPFilter lpf(1000.0, dsr);
        CHECK(lpf.getMaxCutoffFreq() == doctest::Approx(dsr / 2.0 - 1.0));

        for (size_t c = 0; c < lpCutoffs.size(); ++c) {
            lpf.setCutoffFreq(lpCutoffs[c]);
            for (int i = 0; i < 64; ++i) {
                if (c == 1 && i == 32) {
                    lpf.clear();
                }
                lpf.input = (i == 0 ? 1.0 : 0.0) +
                            0.5 * std::sin(2.0 * kPi * 440.0 * static_cast<double>(i) / dsr) +
                            0.25;
                out.push_back(static_cast<float>(lpf.process()));
            }
        }

        lpf.setSampleRate(96000.0);
        lpf.setCutoffFreq(2500.0);
        for (int i = 0; i < 32; ++i) {
            lpf.input = static_cast<double>(testStimulus(i, 32));
            out.push_back(static_cast<float>(lpf.process()));
        }
    }

    const std::array<double, 3> hpCutoffs = {20.0, 500.0, 5000.0};
    for (float sr : kSampleRates) {
        const double dsr = static_cast<double>(sr);
        OnePoleHPFilter hpf(20.0, dsr);
        for (size_t c = 0; c < hpCutoffs.size(); ++c) {
            hpf.setCutoffFreq(hpCutoffs[c]);
            for (int i = 0; i < 64; ++i) {
                if (c == 1 && i == 32) {
                    hpf.clear();
                }
                hpf.input = 0.8 + 0.5 * std::sin(2.0 * kPi * 300.0 * static_cast<double>(i) / dsr);
                out.push_back(static_cast<float>(hpf.process()));
            }
        }

        hpf.setSampleRate(48000.0);
        hpf.setCutoffFreq(1200.0);
        for (int i = 0; i < 32; ++i) {
            hpf.input = static_cast<double>(testStimulus(i, 32));
            out.push_back(static_cast<float>(hpf.process()));
        }
    }

    {
        DCBlocker dcDefault;
        CHECK(dcDefault.getMaxCutoffFreq() == doctest::Approx(22050.0));
        for (int i = 0; i < 64; ++i) {
            if (i == 32) {
                dcDefault.clear();
            }
            const double in = 1.0 + 0.5 * std::sin(2.0 * kPi * 0.05 * static_cast<double>(i));
            out.push_back(static_cast<float>(dcDefault.process(in)));
        }

        DCBlocker dcCustom(35.0);
        for (float sr : kSampleRates) {
            dcCustom.setSampleRate(static_cast<double>(sr));
            CHECK(dcCustom.getMaxCutoffFreq() == doctest::Approx(static_cast<double>(sr) / 2.0));
            dcCustom.clear();
            for (int i = 0; i < 64; ++i) {
                const double in = (i == 0 ? 1.0 : 0.75) +
                                  0.4 * std::sin(2.0 * kPi * 0.11 * static_cast<double>(i));
                out.push_back(static_cast<float>(dcCustom.process(in)));
            }
        }
    }

    valley::test::checkGolden(goldenPath("scalar_onepole_filters.bin"), out);
}

TEST_CASE("Scalar DSP 1: OTAFilter and TPTOnePoleStage") {
    std::vector<float> out;
    out.reserve(4096);

    {
        TPTOnePoleStage stage;
        stage.setSampleRate(48000.0f);
        CHECK(stage.getSampleRate() == doctest::Approx(48000.0f));
        stage.calcG(0.35f);
        stage.enableNLP(false);
        for (int i = 0; i < 64; ++i) {
            out.push_back(stage.process(testStimulus(i, 64)));
        }
        stage.setG(0.6f);
        stage.enableNLP(true);
        for (int i = 0; i < 64; ++i) {
            out.push_back(stage.process(testStimulus(i, 64)));
        }
    }

    // Default-constructed OTAFilter directly on stack (verifies UBSan cleanliness without ZeroInitBox)
    {
        OTAFilter defaultFilt;
        const float y = defaultFilt.process(0.5f);
        CHECK(std::isfinite(y));
    }

    const std::array<float, 3> poleModes = {0.0f, 0.5f, 1.0f};
    const std::array<float, 5> cutoffs = {-1.0f, 0.0f, 4.25f, 7.5f, 12.0f};
    const std::array<float, 3> qValues = {0.0f, 5.0f, 9.5f};

    for (size_t s = 0; s < kSampleRates.size(); ++s) {
        const float sr = kSampleRates[s];
        calcGTable(sr);

        OTAFilter filt;
        filt.setSampleRate(sr);
        filt.set4Pole(poleModes[s]);
        filt.enableNLP(s == 1);

        for (size_t c = 0; c < cutoffs.size(); ++c) {
            filt.setCutoff(cutoffs[c]);
            filt.setQ(qValues[c % qValues.size()]);
            for (int i = 0; i < 96; ++i) {
                const float in = (i == 0 ? 1.0f : 0.0f) +
                                 0.6f * std::sin(static_cast<float>(2.0 * kPi * 220.0 * i / sr));
                out.push_back(filt.process(in));
            }
        }
    }

    valley::test::checkGolden(goldenPath("scalar_ota_filter.bin"), out);
}

TEST_CASE("Scalar DSP 1: Diode and DiodeRingMod") {
    std::vector<float> out;
    out.reserve(2048);

    auto diode = std::make_unique<Diode>();
    const std::array<std::pair<float, float>, 5> vCorners = {{
        {0.0f, 0.0f},
        {0.0f, 1.0f},
        {0.35f, 0.5f},
        {0.75f, 0.8f},
        {1.0f, 1.0f}
    }};

    for (const auto& corner : vCorners) {
        diode->setV(corner.first, corner.second);
        for (int i = -60; i <= 60; ++i) {
            const float x = static_cast<float>(i) * 0.025f;
            out.push_back(diode->process(x));
        }
    }

    auto ringMod = std::make_unique<DiodeRingMod>();
    for (const auto& corner : vCorners) {
        for (int i = 0; i < 128; ++i) {
            const float phase = static_cast<float>(i) / 128.0f;
            const float x = std::sin(static_cast<float>(2.0 * kPi) * phase * 3.0f);
            const float y = -1.0f + 2.0f * phase;
            out.push_back(ringMod->process(x, y, corner.first, corner.second));
        }
    }

    valley::test::checkGolden(goldenPath("scalar_diode_ringmod.bin"), out);
}
