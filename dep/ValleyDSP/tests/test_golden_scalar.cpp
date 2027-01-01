#include <doctest.h>

#include "golden_io.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include <valley/utilities/Utilities.hpp>
#include <valley/timers/Metronome.hpp>
#include <valley/timers/Oneshot.hpp>
#include <valley/dsp/delays/InterpDelay.hpp>
#include <valley/dsp/delays/AllpassFilter.hpp>
#include <valley/dsp/delays/MultiTapInterpDelay.hpp>
#include <valley/dsp/delays/MultiTapAllpassFilter.hpp>
#include <valley/dsp/filters/OnePoleFilters.hpp>
#include <valley/dsp/filters/OTAFilter.hpp>
#include <valley/dsp/fx/DiodeRingMod.hpp>
#include <valley/dsp/generators/DOsc.hpp>
#include <valley/dsp/generators/Noise.hpp>
#include <valley/dsp/modulation/DADSR.hpp>
#include <valley/dsp/modulation/DLFO.hpp>
#include <valley/dsp/modulation/LFO.hpp>
#include <valley/dsp/modulation/LinearEnvelope.hpp>
#include <valley/dsp/shaping/NonLinear.hpp>
#include "Plateau/Dattorro.hpp"
#include "Topograph/TopographPatternGenerator.hpp"
#include <valley/engines/Chords.hpp>
#include <valley/engines/DexterRoutingMatrix.hpp>

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr std::array<float, 3> kSampleRates = {44100.0f, 48000.0f, 96000.0f};

std::string goldenPath(const char* filename) {
    return std::string(VALLEYDSP_GOLDEN_DIR) + "/" + filename;
}

// Allocates zero-initialized aligned storage before running T's constructor so
// unmodified legacy classes with uninitialized non-trivial members (e.g.
// DLFO::shIsTriggered, DOsc::subScale) do not trip UBSan on stack garbage.
template <typename T>
class ZeroInitBox {
public:
    template <typename... Args>
    explicit ZeroInitBox(Args&&... args) {
        std::memset(storage_, 0, sizeof(storage_));
        ptr_ = ::new (static_cast<void*>(storage_)) T(std::forward<Args>(args)...);
    }

    ~ZeroInitBox() {
        if (ptr_) {
            ptr_->~T();
        }
    }

    ZeroInitBox(const ZeroInitBox&) = delete;
    ZeroInitBox& operator=(const ZeroInitBox&) = delete;

    T& operator*() { return *ptr_; }
    T* operator->() { return ptr_; }

private:
    alignas(T) unsigned char storage_[sizeof(T)];
    T* ptr_ = nullptr;
};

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

// ============================================================================
// 1. Utilities
// ============================================================================

TEST_CASE("Golden scalar: Utilities") {
    std::vector<float> outFloat;
    outFloat.reserve(256);

    // linterp (float & double)
    const std::array<float, 6> fracs = {-0.25f, 0.0f, 0.25f, 0.5f, 1.0f, 1.25f};
    for (float f : fracs) {
        outFloat.push_back(linterp(-2.5f, 3.75f, f));
        outFloat.push_back(static_cast<float>(linterp(10.0, -4.0, static_cast<double>(f))));
    }

    // clip
    const std::array<float, 7> clipVals = {-10.0f, -1.0f, -0.5f, 0.0f, 0.5f, 1.0f, 10.0f};
    for (float v : clipVals) {
        outFloat.push_back(clip(v, -1.0f, 1.0f));
        outFloat.push_back(clip(v, 0.0f, 0.75f));
    }

    // scale
    const std::array<float, 7> scaleVals = {-1.5f, -1.0f, 0.0f, 0.25f, 0.5f, 1.0f, 2.0f};
    for (float v : scaleVals) {
        outFloat.push_back(scale(v, -1.0f, 1.0f, 0.0f, 10.0f));
        outFloat.push_back(scale(v, 0.0f, 1.0f, 5.0f, -5.0f));
    }

    // semitone
    for (int i = -24; i <= 24; ++i) {
        const float x = static_cast<float>(i) * 0.13f;
        outFloat.push_back(semitone(x));
    }

    // pitch2freq sweep across [-5.0, +6.0] V/Oct
    for (int i = -40; i <= 48; ++i) {
        const float pitch = static_cast<float>(i) * 0.125f;
        outFloat.push_back(pitch2freq(pitch));
    }

    valley::test::checkGolden(goldenPath("scalar_utilities.bin"), outFloat);

    // Deterministic mwcRand sequence + int clip
    std::vector<int32_t> outInt;
    outInt.reserve(270);
    for (int v = -5; v <= 10; ++v) {
        outInt.push_back(clip(v, 0, 7));
    }
    uint32_t w = 521288629u;
    uint32_t z = 362436069u;
    for (int i = 0; i < 256; ++i) {
        outInt.push_back(static_cast<int32_t>(mwcRand(w, z)));
    }
    valley::test::checkGolden(goldenPath("scalar_utilities_int.bin"), outInt);

    // extractDirectoryFromFilePath (platform-native separator)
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

// ============================================================================
// 2. Timers: Metronome & Oneshot
// ============================================================================

TEST_CASE("Golden scalar: Metronome") {
    std::vector<float> out;
    out.reserve(3000);

    // Default constructor smoke + high division so multiple ticks occur quickly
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

    // Parameterized constructor across sample rates, phases, dynamic setters, and reset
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

TEST_CASE("Golden scalar: Oneshot") {
    std::vector<int32_t> out;
    out.reserve(1500);

    // Default ctor + negative duration clamp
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
                os.trigger(); // retrigger while active
            }
            os.process();
            out.push_back(os.getState());
        }
    }

    // 2-arg ctor across sample rates and sample-rate change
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

// ============================================================================
// 3. Delays: InterpDelay, AllpassFilter, NestedAllPassType1, MultiTap*
// ============================================================================

TEST_CASE("Golden scalar: Delays and Allpass filters") {
    std::vector<float> out;
    out.reserve(4096);

    // InterpDelay<float>: integer, fractional, clamp corners, tap(), clear()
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

    // InterpDelay<double>
    {
        InterpDelay<double> d(32, 4);
        d.setDelayTime(12.625);
        for (int i = 0; i < 96; ++i) {
            d.input = static_cast<double>(testStimulus(i, 96));
            d.process();
            out.push_back(static_cast<float>(d.output));
        }
    }

    // AllpassFilter<float> & AllpassFilter<double>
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

    // NestedAllPassType1<float>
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

    // MultiTapInterpDelay<float, 4> (both constructors)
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

    // MultiTapAllpassFilter<float, 3> (both constructors)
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

// ============================================================================
// 4. Scalar Filters: OnePoleLPFilter, OnePoleHPFilter, DCBlocker
// ============================================================================

TEST_CASE("Golden scalar: OnePole filters and DCBlocker") {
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

        // Dynamic sample rate change followed by new cutoff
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

    // DCBlocker (default ctor + cutoff ctor)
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

// ============================================================================
// 5. Scalar OTA Filter: TPTOnePoleStage & OTAFilter
// ============================================================================

TEST_CASE("Golden scalar: OTAFilter and TPTOnePoleStage") {
    std::vector<float> out;
    out.reserve(4096);

    // TPTOnePoleStage standalone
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

    // OTAFilter across sample rates, pole blends, cutoff & Q corners
    const std::array<float, 3> poleModes = {0.0f, 0.5f, 1.0f};
    const std::array<float, 5> cutoffs = {-1.0f, 0.0f, 4.25f, 7.5f, 12.0f};
    const std::array<float, 3> qValues = {0.0f, 5.0f, 9.5f};

    for (size_t s = 0; s < kSampleRates.size(); ++s) {
        const float sr = kSampleRates[s];
        calcGTable(sr);

        ZeroInitBox<OTAFilter> filt;
        filt->setSampleRate(sr);
        filt->set4Pole(poleModes[s]);
        filt->enableNLP(s == 1);

        for (size_t c = 0; c < cutoffs.size(); ++c) {
            filt->setCutoff(cutoffs[c]);
            filt->setQ(qValues[c % qValues.size()]);
            for (int i = 0; i < 96; ++i) {
                const float in = (i == 0 ? 1.0f : 0.0f) +
                                 0.6f * std::sin(static_cast<float>(2.0 * kPi * 220.0 * i / sr));
                out.push_back(filt->process(in));
            }
        }
    }

    valley::test::checkGolden(goldenPath("scalar_ota_filter.bin"), out);
}

// ============================================================================
// 6. Scalar FX: Diode & DiodeRingMod
// ============================================================================

TEST_CASE("Golden scalar: Diode and DiodeRingMod") {
    std::vector<float> out;
    out.reserve(2048);

    // Heap-allocate because Diode contains a 1 MB 512x512 lookup table.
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

// ============================================================================
// 7. Scalar Generators: DOsc & Noise (WhiteNoise, PinkNoise)
// ============================================================================

TEST_CASE("Golden scalar: DOsc") {
    std::vector<float> out;
    out.reserve(4096);

    const std::array<float, 3> pwms = {0.1f, 0.5f, 0.9f};
    const std::array<float, 4> freqs = {110.0f, 440.0f, 3520.0f, 30000.0f};

    for (size_t s = 0; s < kSampleRates.size(); ++s) {
        ZeroInitBox<DOsc> osc;
        osc->setSampleRate(kSampleRates[s]);
        osc->pwm = pwms[s];
        osc->setFrequency(freqs[s]);
        osc->setSubWave(static_cast<int>(s));

        for (int h = 0; h < DOsc::NUM_HARMONICS; ++h) {
            osc->setSubOctave(h);
            for (int i = 0; i < 32; ++i) {
                osc->process();
                out.push_back(osc->saw);
                out.push_back(osc->pulse);
                out.push_back(osc->subSaw);
                out.push_back(osc->subPulse);
            }
        }
    }

    // Nyquist frequency clamp corner
    {
        ZeroInitBox<DOsc> osc;
        osc->setSampleRate(44100.0f);
        osc->setFrequency(freqs[3]);
        osc->setSubOctave(DOsc::OCTAVE_HARMONIC);
        osc->setSubWave(2);
        for (int i = 0; i < 32; ++i) {
            osc->process();
            out.push_back(osc->saw);
            out.push_back(osc->pulse);
            out.push_back(osc->subSaw);
            out.push_back(osc->subPulse);
        }
    }

    valley::test::checkGolden(goldenPath("scalar_dosc.bin"), out);
}

TEST_CASE("Golden scalar: WhiteNoise and PinkNoise stochastic sanity") {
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

// ============================================================================
// 8. Scalar Modulation: DEnv (DADSR), DLFO, LFO, TriSawLFO, LinearEnvelope
// ============================================================================

TEST_CASE("Golden scalar: DEnv (DADSR)") {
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

TEST_CASE("Golden scalar: DLFO deterministic waveforms and stochastic S&H/noise") {
    std::vector<float> out;
    out.reserve(4096);

    const std::array<float, 3> freqs = {220.0f, 440.0f, 880.0f};
    for (size_t s = 0; s < kSampleRates.size(); ++s) {
        ZeroInitBox<DLFO> lfo;
        lfo->setSampleRate(kSampleRates[s]);
        lfo->setFrequency(freqs[s]);

        int shChanges = 0;
        float prevSh = lfo->out[DLFO::SH_WAVE];
        double noiseSumSq = 0.0;

        for (int i = 0; i < 256; ++i) {
            // Exercise sync rising & falling edge
            lfo->sync((i >= 100 && i < 104) ? 1.0f : 0.0f);
            // Exercise external S&H trigger
            lfo->trigger((i >= 150 && i < 154) ? 1.0f : 0.0f);

            lfo->process();

            // Capture the 5 deterministic waveforms
            out.push_back(lfo->out[DLFO::SINE_WAVE]);
            out.push_back(lfo->out[DLFO::TRI_WAVE]);
            out.push_back(lfo->out[DLFO::SAW_UP_WAVE]);
            out.push_back(lfo->out[DLFO::SAW_DOWN_WAVE]);
            out.push_back(lfo->out[DLFO::SQUARE_WAVE]);

            // Validate stochastic waveforms for finiteness, bounds, and non-degeneracy
            const float sh = lfo->out[DLFO::SH_WAVE];
            const float nz = lfo->out[DLFO::NOISE_WAVE];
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

TEST_CASE("Golden scalar: LFO and TriSawLFO") {
    std::vector<float> out;
    out.reserve(4096);

    // LFO across sample rates and phase offsets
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

    // TriSawLFO across sample rates and revPoint corners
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

TEST_CASE("Golden scalar: LinearEnvelope") {
    std::vector<float> out;
    out.reserve(2048);

    const std::array<std::pair<float, float>, 3> ramps = {{
        {0.0f, 1.0f},
        {1.0f, 0.0f},
        {-2.5f, 3.75f}
    }};

    for (size_t s = 0; s < kSampleRates.size(); ++s) {
        LinearEnvelope env;
        env.currentValue = 0.0f;
        env.justFinished = false;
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

// ============================================================================
// 9. Scalar Shaping: NonLinear (tanhDriveSignal)
// ============================================================================

TEST_CASE("Golden scalar: NonLinear tanhDriveSignal") {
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

// ============================================================================
// 10. Plateau Reverb: Dattorro1997Tank & Dattorro
// ============================================================================

TEST_CASE("Golden scalar: Dattorro1997Tank and Dattorro") {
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

    valley::test::checkGolden(goldenPath("scalar_dattorro.bin"), out);
}

// ============================================================================
// 11. Topograph: PatternGenerator (deterministic golden + stochastic sanity)
// ============================================================================

TEST_CASE("Golden scalar: Topograph PatternGenerator") {
    std::vector<int32_t> out;
    out.reserve(4096);

    // Helper math functions: U8U8MulShift8 & U8Mix
    const std::array<uint8_t, 8> u8Vals = {0, 1, 64, 127, 128, 192, 254, 255};
    for (uint8_t a : u8Vals) {
        for (uint8_t b : u8Vals) {
            out.push_back(static_cast<int32_t>(U8U8MulShift8(a, b)));
            out.push_back(static_cast<int32_t>(U8Mix(a, b, static_cast<uint8_t>((a + b) / 2))));
        }
    }

    // Deterministic Drum Modes: PATTERN_HENRI and PATTERN_ORIGINAL (randomness = 0)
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

    // Deterministic Euclidean mode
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
// 12. Dexter: Chords & DexterRoutingMatrix
// ============================================================================

TEST_CASE("Golden scalar: Dexter Chords") {
    std::vector<float> out;
    out.reserve(1024);

    // Verify all NUM_CHORDS definitions
    for (int c = 0; c < NUM_CHORDS; ++c) {
        CHECK(!chords[c].getName().empty());
        const Notes notes = chords[c].getNotes();
        CHECK(notes.size() == chords[c].size());
        out.push_back(static_cast<float>(chords[c].size()));
        for (float n : notes) {
            out.push_back(n);
        }
    }

    // invertNotes across representative chords, inversions, and fullInversion flag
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

    // detuneNotes across sizes 1..7 and bipolar detune amounts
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

TEST_CASE("Golden scalar: DexterRoutingMatrix") {
    std::vector<float> out;
    out.reserve(512);

    DexterRoutingMatrix mtx;

    // Single-row sweep across all 13 destinations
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

    // Multi-row accumulation onto the same destination & mixed destinations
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

    // Re-route all rows to LEVEL_DEST and confirm prior destinations zero out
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
