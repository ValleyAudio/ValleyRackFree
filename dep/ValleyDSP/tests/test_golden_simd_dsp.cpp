#include <doctest.h>

#include "golden_io.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include <valley/rom/TerrorformWavetableROM.hpp>

#include "simd/SIMDUtilities.hpp"
#include <valley/dsp/shaping/VecNonLinear.hpp>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>
#include "dsp/filters/VecOTAFilter.hpp"
#include <valley/dsp/filters/VecLPG.hpp>
#include <valley/dsp/fx/VecDiodeRingMod.hpp>
#include <valley/dsp/modulation/VecSegment.hpp>
#include <valley/dsp/modulation/VecAREnvelope.hpp>
#include "dsp/modulation/VecLoopingADSR.hpp"
#include "dsp/generators/VecSineLFO.hpp"
#include "dsp/generators/VecDirectOsc.hpp"
#include "dsp/generators/TFormSubOsc.hpp"
#include "dsp/shaping/Shaper.hpp"
#include "dsp/generators/QuadOsc.hpp"
#include "dsp/shaping/Enhancer.hpp"

// Satisfies static color table initializers pulled in transitively by Rack's
// color.hpp (via unmodified VecLoopingADSR.hpp -> rack.hpp) without linking
// libRack.dylib into this temporary legacy golden-capture executable.
extern "C" {
NVGcolor nvgRGBA(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    NVGcolor c{};
    c.r = static_cast<float>(r) / 255.0f;
    c.g = static_cast<float>(g) / 255.0f;
    c.b = static_cast<float>(b) / 255.0f;
    c.a = static_cast<float>(a) / 255.0f;
    return c;
}

NVGcolor nvgRGB(unsigned char r, unsigned char g, unsigned char b) {
    return nvgRGBA(r, g, b, 255);
}
} // extern "C"

namespace {

constexpr float kPiF = 3.14159265358979323846f;
constexpr std::array<float, 3> kSampleRates = {44100.0f, 48000.0f, 96000.0f};

std::string goldenPath(const char* filename) {
    return std::string(VALLEYDSP_GOLDEN_DIR) + "/" + filename;
}

// Allocates zero-initialized aligned storage before running T's constructor so
// unmodified legacy classes with uninitialized members (e.g., VecOnePole* 1-arg
// ctors, VecSineLFO::frequency, VecDirectOsc::pwm, VecEnhancer::a,
// ScanningQuadOsc::vMoreThanMask) do not trip UBSan on stack garbage.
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

// Forward logical lane order helpers: lane 0 = e0, lane 1 = e1, lane 2 = e2, lane 3 = e3.
inline __m128 makeF4(float e0, float e1, float e2, float e3) {
    return _mm_set_ps(e3, e2, e1, e0);
}

inline __m128i makeI4(int32_t e0, int32_t e1, int32_t e2, int32_t e3) {
    return _mm_set_epi32(e3, e2, e1, e0);
}

inline __m128 makeMask(bool b0, bool b1, bool b2, bool b3) {
    return _mm_castsi128_ps(_mm_set_epi32(b3 ? -1 : 0, b2 ? -1 : 0, b1 ? -1 : 0, b0 ? -1 : 0));
}

inline __m128i makeMaskI(bool b0, bool b1, bool b2, bool b3) {
    return _mm_set_epi32(b3 ? -1 : 0, b2 ? -1 : 0, b1 ? -1 : 0, b0 ? -1 : 0);
}

inline void appendF4(std::vector<float>& out, const __m128& v) {
    float tmp[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    _mm_storeu_ps(tmp, v);
    out.push_back(tmp[0]);
    out.push_back(tmp[1]);
    out.push_back(tmp[2]);
    out.push_back(tmp[3]);
}

inline void appendI4(std::vector<int32_t>& out, const __m128i& v) {
    int32_t tmp[4] = {0, 0, 0, 0};
    _mm_storeu_si128(reinterpret_cast<__m128i*>(tmp), v);
    out.push_back(tmp[0]);
    out.push_back(tmp[1]);
    out.push_back(tmp[2]);
    out.push_back(tmp[3]);
}

inline void appendMaskBits(std::vector<int32_t>& out, const __m128& m) {
    appendI4(out, _mm_castps_si128(m));
}

inline valley::simd::Float4 toFloat4(const __m128& v) {
    alignas(16) float tmp[4];
    _mm_store_ps(tmp, v);
    return valley::simd::Float4::load(tmp);
}

inline void appendFloat4(std::vector<float>& out, const valley::simd::Float4& v) {
    alignas(16) float tmp[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    v.store(tmp);
    out.push_back(tmp[0]);
    out.push_back(tmp[1]);
    out.push_back(tmp[2]);
    out.push_back(tmp[3]);
}

inline void appendMask4Bits(std::vector<int32_t>& out, const valley::simd::Mask4& m) {
    alignas(16) int32_t tmp[4] = {0, 0, 0, 0};
    valley::simd::select(m, valley::simd::Int4(-1), valley::simd::Int4(0)).store(tmp);
    out.push_back(tmp[0]);
    out.push_back(tmp[1]);
    out.push_back(tmp[2]);
    out.push_back(tmp[3]);
}

inline void appendRackF4(std::vector<float>& out, rack::simd::float_4 v) {
    float tmp[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    v.store(tmp);
    out.push_back(tmp[0]);
    out.push_back(tmp[1]);
    out.push_back(tmp[2]);
    out.push_back(tmp[3]);
}

// 4 distinct, non-symmetric audio stimulus lanes in [-0.92, +0.92] with
// lane-specific impulses, frequencies, and phases.
inline __m128 distinctAudioStimulus4(int i) {
    const double t = static_cast<double>(i);
    float s[4];
    s[0] = (i == 0) ? 0.90f
                    : static_cast<float>(0.55 * std::sin(2.0 * kPiF * 0.031 * t) +
                                         0.25 * std::sin(2.0 * kPiF * 0.173 * t));
    s[1] = (i == 3) ? -0.85f
                    : static_cast<float>(0.50 * std::cos(2.0 * kPiF * 0.053 * t + 0.4) -
                                         0.30 * std::sin(2.0 * kPiF * 0.211 * t));
    s[2] = (i == 7) ? 0.78f
                    : static_cast<float>(0.62 * std::sin(2.0 * kPiF * 0.079 * t + 1.1) +
                                         0.18 * std::cos(2.0 * kPiF * 0.289 * t));
    s[3] = (i == 11) ? -0.92f
                     : static_cast<float>(0.45 * std::sin(2.0 * kPiF * 0.113 * t + 2.3) -
                                          0.35 * std::cos(2.0 * kPiF * 0.347 * t));
    return makeF4(s[0], s[1], s[2], s[3]);
}

} // namespace

// ============================================================================
// 1. SIMDUtilities.hpp
// ============================================================================

TEST_CASE("Golden SIMD: SIMDUtilities") {
    std::vector<float> outF;
    std::vector<int32_t> outI;
    outF.reserve(2048);
    outI.reserve(512);

    // _mm_high_ps
    appendMaskBits(outI, _mm_high_ps());

    // _mm_linterp_ps (distinct 4 lanes; negative, boundary, fractional, overshoot)
    {
        const __m128 a = makeF4(-3.5f, -0.25f, 1.0f, 4.75f);
        const __m128 b = makeF4(2.25f, 5.5f, -1.75f, 10.0f);
        const std::array<__m128, 4> fracs = {
            makeF4(-0.25f, 0.0f, 0.5f, 1.0f),
            makeF4(0.15f, 0.35f, 0.75f, 1.25f),
            makeF4(1.0f, 0.625f, 0.0f, -0.5f),
            makeF4(0.001f, 0.333f, 0.667f, 0.999f),
        };
        for (const auto& f : fracs) {
            appendF4(outF, _mm_linterp_ps(a, b, f));
        }
    }

    // _mm_abs_ps, _mm_posRectify_ps, _mm_negRectify_ps
    {
        const std::array<__m128, 4> inputs = {
            makeF4(-4.5f, -0.001f, 0.0f, 3.25f),
            makeF4(1.5f, -2.75f, 0.5f, -0.125f),
            makeF4(-100.0f, 0.0f, -1.0f, 100.0f),
            makeF4(0.0f, -0.0f, 1e-5f, -1e-5f),
        };
        for (const auto& x : inputs) {
            appendF4(outF, _mm_abs_ps(x));
            appendF4(outF, _mm_posRectify_ps(x));
            appendF4(outF, _mm_negRectify_ps(x));
        }
    }

    // _mm_switch_ps & _mm_switch_int32 across all key mask patterns
    {
        const __m128 aF = makeF4(-10.5f, -1.25f, 2.5f, 99.0f);
        const __m128 bF = makeF4(0.5f, 17.75f, -8.25f, -0.125f);
        const __m128i aI = makeI4(-1000, -7, 42, 123456);
        const __m128i bI = makeI4(99, 555, -8888, 0);
        const std::array<std::array<bool, 4>, 6> masks = {{
            {false, false, false, false},
            {true, true, true, true},
            {true, false, true, false},
            {false, true, false, true},
            {true, true, false, false},
            {false, false, true, true},
        }};
        for (const auto& m : masks) {
            appendF4(outF, _mm_switch_ps(aF, bF, makeMask(m[0], m[1], m[2], m[3])));
            appendI4(outI, _mm_switch_int32(aI, bI, makeMaskI(m[0], m[1], m[2], m[3])));
        }
    }

    // _mm_clamp_ps & _mm_clamp_int32
    {
        const __m128 loF = makeF4(-2.0f, 0.0f, -0.5f, 1.0f);
        const __m128 hiF = makeF4(2.0f, 1.0f, 0.5f, 5.0f);
        const std::array<__m128, 4> valsF = {
            makeF4(-5.0f, 0.5f, 0.5f, 0.25f),
            makeF4(-2.0f, -0.1f, 0.9f, 5.0f),
            makeF4(0.0f, 1.0f, -0.5f, 3.25f),
            makeF4(7.5f, 2.5f, -1.5f, 12.0f),
        };
        for (const auto& v : valsF) {
            appendF4(outF, _mm_clamp_ps(v, loF, hiF));
        }

        const __m128i loI = makeI4(-10, 0, -5, 100);
        const __m128i hiI = makeI4(10, 15, 5, 200);
        const std::array<__m128i, 4> valsI = {
            makeI4(-25, 7, 5, 50),
            makeI4(-10, -1, 6, 200),
            makeI4(0, 15, -5, 150),
            makeI4(99, 100, -100, 999),
        };
        for (const auto& v : valsI) {
            appendI4(outI, _mm_clamp_int32(v, loI, hiI));
        }
    }

    // Phase/shaping helpers: mirror, pinch, tilt, lean, twist, wrap, reflect, pulse,
    // step4, step8, step16, varStep
    {
        const std::array<__m128, 5> aVecs = {
            makeF4(0.0f, 0.12f, 0.333333f, 0.5f),
            makeF4(0.18f, 0.41f, 0.666666f, 0.89f),
            makeF4(0.05f, 0.33f, 0.67f, 0.99f),
            makeF4(0.25f, 0.5f, 0.75f, 1.0f),
            makeF4(0.91f, 0.62f, 0.28f, 0.03f),
        };
        const std::array<__m128, 5> fVecs = {
            makeF4(-0.90f, -0.35f, 0.0f, 0.85f),
            makeF4(-0.50f, 0.005f, 0.45f, 0.92f),
            makeF4(0.0f, -0.004f, 0.25f, -0.75f),
            makeF4(0.65f, -0.80f, 0.12f, 0.55f),
            makeF4(-0.15f, 0.30f, -0.60f, 0.95f),
        };

        for (size_t i = 0; i < aVecs.size(); ++i) {
            const __m128 a = aVecs[i];
            const __m128 f = fVecs[i];
            appendF4(outF, _mm_mirror_ps(a, f));
            appendF4(outF, _mm_pinch_ps(a, f));
            appendF4(outF, _mm_tilt_ps(a, f));
            appendF4(outF, _mm_lean_ps(a, f));
            appendF4(outF, _mm_twist_ps(a, f));
            appendF4(outF, _mm_wrap_ps(a, f));
            appendF4(outF, _mm_reflect_ps(a, f));
            appendF4(outF, _mm_pulse_ps(a, f));
            appendF4(outF, _mm_step4_ps(a, f));
            appendF4(outF, _mm_step8_ps(a, f));
            appendF4(outF, _mm_step16_ps(a, f));
            appendF4(outF, _mm_varStep_ps(a, f));
        }

        // Extra negative/overshoot tests for wrap, tilt, step4/8/16
        const __m128 negA = makeF4(-0.75f, -0.15f, 0.45f, 1.35f);
        const __m128 mixedF = makeF4(-0.6f, 0.0f, 0.3f, 0.8f);
        appendF4(outF, _mm_wrap_ps(negA, mixedF));
        appendF4(outF, _mm_tilt_ps(negA, mixedF));
        appendF4(outF, _mm_step4_ps(negA, mixedF));
        appendF4(outF, _mm_step8_ps(negA, mixedF));
        appendF4(outF, _mm_step16_ps(negA, mixedF));
    }

    // _mm_wrap_1_ps & _mm_circle_ps
    {
        const std::array<__m128, 5> vals = {
            makeF4(-3.75f, -1.0f, 0.0f, 1.35f),
            makeF4(-2.25f, -0.5f, 0.999f, 2.5f),
            makeF4(-0.999f, -0.001f, 1.0f, 3.85f),
            makeF4(-4.1f, -1.5f, 0.25f, 4.9f),
            makeF4(0.5f, -1.01f, 1.01f, -2.99f),
        };
        for (const auto& v : vals) {
            appendF4(outF, _mm_wrap_1_ps(v));
            appendF4(outF, _mm_circle_ps(v));
        }
    }

    // _mm_polyblep_ps (lowMask, middle, highMask, exact boundaries, mixed across lanes)
    {
        const __m128 dt = makeF4(0.01f, 0.05f, 0.10f, 0.20f);
        const std::array<__m128, 6> ts = {
            makeF4(0.0f, 0.025f, 0.50f, 0.95f),
            makeF4(0.005f, 0.05f, 0.90f, 0.99f),
            makeF4(0.01f, 0.95f, 0.05f, 0.10f),
            makeF4(0.995f, 0.975f, 0.95f, 0.85f),
            makeF4(0.50f, 0.001f, 0.999f, 0.199f),
            makeF4(1.0f, 0.0f, 0.099f, 0.801f),
        };
        for (const auto& t : ts) {
            appendF4(outF, _mm_polyblep_ps(t, dt));
        }
    }

    // valley::_mm_sine_ps & valley::_mm_cosine_ps across [-pi, pi]
    {
        for (int i = 0; i < 16; ++i) {
            const float base = -kPiF + (2.0f * kPiF) * (static_cast<float>(i) / 16.0f);
            const __m128 x = makeF4(base,
                                    base + 0.07f,
                                    -base * 0.5f + 0.13f,
                                    base * 0.75f - 0.19f);
            appendF4(outF, valley::_mm_sine_ps(x));
            appendF4(outF, valley::_mm_cosine_ps(x));
        }
        const __m128 corners = makeF4(-kPiF, -kPiF * 0.5f, 0.0f, kPiF);
        appendF4(outF, valley::_mm_sine_ps(corners));
        appendF4(outF, valley::_mm_cosine_ps(corners));
    }

    // valley::_mm_exp_ps (Taylor polynomial)
    {
        const std::array<__m128, 6> xs = {
            makeF4(-3.0f, -1.5f, -0.5f, 0.0f),
            makeF4(-2.25f, -0.75f, 0.25f, 1.0f),
            makeF4(-0.01f, 0.01f, 0.5f, 1.5f),
            makeF4(-3.14159f, -1.0f, -0.1f, -0.001f),
            makeF4(0.125f, 0.375f, 0.625f, 0.875f),
            makeF4(-1.9f, -0.4f, 0.4f, 1.2f),
        };
        for (const auto& x : xs) {
            appendF4(outF, valley::_mm_exp_ps(x));
        }
    }

    // valley::_mm_power_ps (positive base x, negative/zero/positive exponent y)
    {
        const std::array<std::pair<__m128, __m128>, 5> pairs = {{
            {makeF4(0.5f, 0.9f, 0.99f, 0.999f), makeF4(0.5f, 1.0f, 2.0f, 0.25f)},
            {makeF4(10000.0f, 10000.0f, 10000.0f, 10000.0f), makeF4(0.0f, -0.25f, -0.65f, -1.0f)},
            {makeF4(2.0f, 3.5f, 10.0f, 0.25f), makeF4(-2.0f, -0.5f, 0.5f, 1.5f)},
            {makeF4(1.0f, 4.0f, 0.1f, 8.0f), makeF4(0.0f, 0.5f, -1.0f, 0.333333f)},
            {makeF4(0.95f, 0.985f, 0.995f, 0.9995f), makeF4(0.91875f, 1.0f, 0.459375f, 1.5f)},
        }};
        for (const auto& p : pairs) {
            appendF4(outF, valley::_mm_power_ps(p.first, p.second));
        }
    }

    // valley::_mm_pitch_freq_ps across V/Oct range [-5, +6]
    {
        const std::array<__m128, 5> pitches = {
            makeF4(-5.0f, -3.25f, -1.5f, 0.0f),
            makeF4(-2.0f, -0.5f, 0.5f, 1.0f),
            makeF4(0.0833333f, 0.5833333f, 1.25f, 2.75f),
            makeF4(2.0f, 3.5f, 4.75f, 6.0f),
            makeF4(-4.12f, -0.07f, 1.33f, 5.15f),
        };
        for (const auto& p : pitches) {
            appendF4(outF, valley::_mm_pitch_freq_ps(p));
        }
    }

    valley::test::checkGolden(goldenPath("vec_simd_utilities.bin"), outF, 0.0f);
    valley::test::checkGolden(goldenPath("vec_simd_utilities_int.bin"), outI);
}

// ============================================================================
// 2. VecNonLinear.hpp
// ============================================================================

TEST_CASE("Golden SIMD: VecNonLinear") {
    std::vector<float> out;
    out.reserve(512);

    const std::array<valley::simd::Float4, 4> drives = {
        valley::simd::Float4(0.5f, 1.0f, 2.0f, 4.0f),
        valley::simd::Float4(1.25f, 0.75f, 3.5f, 0.25f),
        valley::simd::Float4(0.0f, 1.0f, 1.5f, 8.0f),
        valley::simd::Float4(2.5f, 0.9f, 1.1f, 5.0f),
    };

    for (int i = -12; i <= 12; ++i) {
        const float base = static_cast<float>(i) * 0.16f;
        const valley::simd::Float4 x(base,
                                     -base * 0.7f + 0.15f,
                                     base * 1.15f - 0.22f,
                                     -base * 0.45f - 0.6f);
        for (const auto& d : drives) {
            appendFloat4(out, vecDriveSignal(x, d));
        }
    }

    // Boundary points of vecDriveSignal (-1.25, -0.75, 0.75, 1.25)
    appendFloat4(out, vecDriveSignal(valley::simd::Float4(-1.25f, -0.75f, 0.75f, 1.25f), valley::simd::Float4(1.0f)));
    appendFloat4(out, vecDriveSignal(valley::simd::Float4(-1.26f, -0.76f, 0.76f, 1.26f), valley::simd::Float4(1.0f)));
    appendFloat4(out, vecDriveSignal(valley::simd::Float4(-1.24f, -0.74f, 0.74f, 1.24f), valley::simd::Float4(1.0f)));

    // VecPolyTanh (unmodified stub returns 0.0f)
    appendFloat4(out, VecPolyTanh(valley::simd::Float4(-2.0f, -0.5f, 0.25f, 1.75f)));

    valley::test::checkGolden(goldenPath("vec_nonlinear.bin"), out, 0.0f);
}

// ============================================================================
// 3. VecOnePoleFilters.{hpp,cpp}
// ============================================================================

TEST_CASE("Golden SIMD: VecOnePoleFilters") {
    std::vector<float> out;
    out.reserve(4096);

    // VecOnePoleLPFilter: scalar cutoff, vector cutoff, alt scalar, alt vector, setCutoff, clear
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
            appendFloat4(out, lpf.process(toFloat4(distinctAudioStimulus4(i))));
        }

        // Vector setCutoffFreq with 4 distinct frequencies (incl. clamping corners)
        lpf.clear();
        lpf.setCutoffFreq(valley::simd::Float4(0.1f, 350.0f, 4200.0f, 99999.0f));
        for (int i = 0; i < 32; ++i) {
            appendFloat4(out, lpf.process(toFloat4(distinctAudioStimulus4(i))));
        }

        // Alt scalar & vector cutoffs
        lpf.clear();
        lpf.setCutoffFreqAlt(800.0f);
        for (int i = 0; i < 24; ++i) {
            appendFloat4(out, lpf.process(toFloat4(distinctAudioStimulus4(i))));
        }
        lpf.clear();
        lpf.setCutoffFreqAlt(valley::simd::Float4(50.0f, 600.0f, 3500.0f, 12000.0f));
        for (int i = 0; i < 24; ++i) {
            appendFloat4(out, lpf.process(toFloat4(distinctAudioStimulus4(i))));
        }

        // Direct setCutoff(b) with 4 distinct poles
        lpf.clear();
        lpf.setCutoff(valley::simd::Float4(0.1f, 0.5f, 0.85f, 0.98f));
        for (int i = 0; i < 24; ++i) {
            appendFloat4(out, lpf.process(toFloat4(distinctAudioStimulus4(i))));
        }
    }

    // 1-arg constructor of VecOnePoleLPFilter
    {
        VecOnePoleLPFilter lpf(2400.0f);
        for (int i = 0; i < 16; ++i) {
            appendFloat4(out, lpf.process(toFloat4(distinctAudioStimulus4(i))));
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
            appendFloat4(out, hpf.process(toFloat4(distinctAudioStimulus4(i))));
        }

        hpf.clear();
        hpf.setCutoffFreq(valley::simd::Float4(15.0f, 220.0f, 1800.0f, 8000.0f));
        for (int i = 0; i < 32; ++i) {
            if (i == 16) {
                hpf.setBypass(true);
            } else if (i == 24) {
                hpf.setBypass(false);
            }
            appendFloat4(out, hpf.process(toFloat4(distinctAudioStimulus4(i))));
        }
    }

    {
        VecOnePoleHPFilter hpf(400.0f);
        for (int i = 0; i < 16; ++i) {
            appendFloat4(out, hpf.process(toFloat4(distinctAudioStimulus4(i))));
        }
    }

    valley::test::checkGolden(goldenPath("vec_onepole_filters.bin"), out, 0.0f);
}

// ============================================================================
// 4. VecOTAFilter.{hpp,cpp}
// ============================================================================

TEST_CASE("Golden SIMD: VecOTAFilter") {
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
        filter->setCutoff(makeF4(1.2f, 3.8f, 6.4f, 8.9f));
        filter->setQ(makeF4(0.0f, 2.5f, 6.0f, 9.2f));
        for (int i = 0; i < 48; ++i) {
            appendF4(out, filter->process(distinctAudioStimulus4(i)));
        }
    }

    // Parameter clamping corners (pitch < 0 and > 10, Q < 0 and > 10) + 48 kHz
    filter->setSampleRate(48000.0f);
    filter->setMode(VecOTAFilter::LP4_MODE);
    filter->setCutoff(makeF4(-1.5f, 0.0f, 5.0f, 12.5f));
    filter->setQ(makeF4(-2.0f, 0.0f, 4.5f, 15.0f));
    for (int i = 0; i < 48; ++i) {
        appendF4(out, filter->process(distinctAudioStimulus4(i)));
    }

    valley::test::checkGolden(goldenPath("vec_ota_filter.bin"), out, 0.0f);
}

// ============================================================================
// 5. VecLPG.hpp
// ============================================================================

TEST_CASE("Golden SIMD: VecLPG") {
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
        lpg.setAttack(valley::simd::Float4(0.02f, 0.18f, 0.45f, 0.85f), false);
        lpg.setDecay(valley::simd::Float4(0.05f, 0.25f, 0.55f, 0.90f), false);
        lpg.setTriggerMode(false);

        for (int i = 0; i < 64; ++i) {
            const valley::simd::Float4 trig(
                (i >= 2 && i < 24) ? 1.0f : 0.0f,
                (i >= 6 && i < 36) ? 0.75f : 0.0f,
                (i >= 10 && i < 20) || (i >= 32 && i < 50) ? 0.9f : 0.0f,
                (i >= 1 && i < 44) ? 0.5f : 0.0f);
            appendFloat4(out, lpg.process(toFloat4(distinctAudioStimulus4(i)), trig));
        }
    }

    // One-shot trigger mode + longScale = true + 48 kHz + clear()
    {
        VecLPG lpg;
        lpg.mode = VecLPG::BOTH_MODE;
        lpg.setSampleRate(48000.0f);
        lpg.setAttack(valley::simd::Float4(0.0f, 0.2f, 0.6f, 1.0f), true);
        lpg.setDecay(valley::simd::Float4(0.0f, 0.3f, 0.7f, 1.0f), true);
        lpg.setTriggerMode(true);
        lpg.clear();

        for (int i = 0; i < 64; ++i) {
            const valley::simd::Float4 trig(
                (i == 1 || i == 35) ? 1.0f : 0.0f,
                (i == 4 || i == 40) ? 0.8f : 0.0f,
                (i == 8) ? 0.6f : 0.0f,
                (i == 2 || i == 22) ? 0.95f : 0.0f);
            appendFloat4(out, lpg.process(toFloat4(distinctAudioStimulus4(i)), trig));
        }
    }

    valley::test::checkGolden(goldenPath("vec_lpg.bin"), out, 1e-5f);
}

// ============================================================================
// 6. VecDiodeRingMod.{hpp,cpp}
// ============================================================================

TEST_CASE("Golden SIMD: VecDiodeRingMod") {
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
                const valley::simd::Float4 x(base, base + 0.13f, base * 0.6f + 0.45f, 1.5f - base);
                appendFloat4(out, diode->process(x));
            }
        }
    }

    // VecDiodeRingMod across distinct 4-lane x and y and all (vB, vL) corners
    {
        auto ringMod = std::make_unique<VecDiodeRingMod>();
        for (const auto& vp : vParams) {
            for (int i = 0; i < 24; ++i) {
                const valley::simd::Float4 x = toFloat4(distinctAudioStimulus4(i));
                const valley::simd::Float4 y = toFloat4(distinctAudioStimulus4(i + 17));
                appendFloat4(out, ringMod->process(x, y, vp.first, vp.second));
            }
        }
    }

    valley::test::checkGolden(goldenPath("vec_diode_ringmod.bin"), out, 0.0f);
}

// ============================================================================
// 7. VecSegment.hpp
// ============================================================================

TEST_CASE("Golden SIMD: VecSegment") {
    std::vector<float> outF;
    std::vector<int32_t> outI;
    outF.reserve(512);
    outI.reserve(512);

    VecSegment seg;
    seg.setStartValue(valley::simd::Float4(0.25f, 0.60f, 0.90f, 1.0f));
    seg.rate = valley::simd::Float4(0.70f, 0.85f, 0.93f, 0.97f);
    seg.setTimeScale(valley::simd::Float4(0.5f, 1.0f, 1.5f, 2.5f));

    for (int i = 0; i < 96; ++i) {
        appendFloat4(outF, seg.process());
        appendMask4Bits(outI, seg.hasFinished());
    }

    valley::test::checkGolden(goldenPath("vec_segment.bin"), outF, 1e-5f);
    valley::test::checkGolden(goldenPath("vec_segment_int.bin"), outI);
}

// ============================================================================
// 8. VecAREnvelope.hpp
// ============================================================================

TEST_CASE("Golden SIMD: VecAREnvelope") {
    std::vector<float> outF;
    std::vector<int32_t> outI;
    outF.reserve(1024);
    outI.reserve(1024);

    // Gate mode (inOneShotMode = false)
    {
        VecAREnvelope env;
        env.inOneShotMode = false;
        env.riseRate = valley::simd::Float4(0.75f, 0.88f, 0.94f, 0.97f);
        env.fallRate = valley::simd::Float4(0.80f, 0.90f, 0.95f, 0.98f);
        env.setTimeScale(valley::simd::Float4(0.75f, 1.0f, 48000.0f / 44100.0f, 1.5f));

        for (int i = 0; i < 96; ++i) {
            const valley::simd::Float4 trig(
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
        env.riseRate = valley::simd::Float4(0.60f, 0.78f, 0.86f, 0.91f);
        env.fallRate = valley::simd::Float4(0.82f, 0.91f, 0.94f, 0.96f);
        env.setTimeScale(valley::simd::Float4(0.65f, 1.0f, 1.25f, 1.6f));

        for (int i = 0; i < 96; ++i) {
            const valley::simd::Float4 trig(
                (i == 2 || i == 42) ? 1.0f : 0.0f,
                (i == 5 || i == 55) ? 0.7f : 0.0f,
                (i == 8 || i == 30) ? 0.9f : 0.0f,
                (i == 1 || i == 65) ? 0.5f : 0.0f);
            appendFloat4(outF, env.process(trig));
            appendMask4Bits(outI, env.hasFinished());
        }
    }

    valley::test::checkGolden(goldenPath("vec_ar_envelope.bin"), outF, 1e-5f);
    valley::test::checkGolden(goldenPath("vec_ar_envelope_int.bin"), outI);
}

// ============================================================================
// 9. VecLoopingADSR.{hpp,cpp}
// ============================================================================

TEST_CASE("Golden SIMD: VecLoopingADSR") {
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
            rack::simd::float_4(-0.1f, 0.05f, 0.18f, 0.35f),
            rack::simd::float_4(0.05f, 0.15f, 0.30f, 1.2f),
            rack::simd::float_4(0.0f, 0.35f, 0.70f, 1.0f),
            rack::simd::float_4(0.02f, 0.12f, 0.25f, 0.50f));

        for (int i = 0; i < 120; ++i) {
            const rack::simd::float_4 gate(
                (i >= 2 && i < 55) ? 5.0f : 0.0f,
                (i >= 6 && i < 70) ? 1.0f : 0.0f,
                (i >= 12 && i < 45) ? 8.0f : 0.0f,
                (i >= 4 && i < 80) ? 2.5f : 0.0f);
            const rack::simd::float_4 trig(
                (i == 30 || i == 90) ? 5.0f : 0.0f,
                (i == 40 || i == 95) ? 1.0f : 0.0f,
                (i == 65) ? 5.0f : 0.0f,
                (i == 25 || i == 100) ? 3.0f : 0.0f);
            adsr.process(gate, trig);
            appendRackF4(out, adsr.env);
        }
    }

    // Looping mode: fast ADSR with distinct per-lane rates so multiple cycles occur
    {
        VecLoopingADSR adsr;
        adsr.looping = true;
        adsr.setSampleRate(44100.0f);
        adsr.setTimeScale(0.10f);
        adsr.setADSR(
            rack::simd::float_4(0.0f, 0.08f, 0.14f, 0.20f),
            rack::simd::float_4(0.02f, 0.10f, 0.16f, 0.22f),
            rack::simd::float_4(0.0f, 0.20f, 0.45f, 0.65f),
            rack::simd::float_4(0.05f, 0.12f, 0.20f, 0.30f));

        for (int i = 0; i < 160; ++i) {
            const rack::simd::float_4 gate(
                (i >= 2 && i < 130) ? 5.0f : 0.0f,
                (i >= 8 && i < 140) ? 5.0f : 0.0f,
                (i >= 15 && i < 120) ? 5.0f : 0.0f,
                (i >= 1 && i < 150) ? 5.0f : 0.0f);
            const rack::simd::float_4 trig(
                (i == 75) ? 5.0f : 0.0f,
                (i == 85) ? 5.0f : 0.0f,
                (i == 95) ? 5.0f : 0.0f,
                (i == 105) ? 5.0f : 0.0f);
            adsr.process(gate, trig);
            appendRackF4(out, adsr.env);
        }
    }

    // TimeScale corners (1.0f, 3.5f, 15.0f clamped to 10.0f)
    for (float ts : std::array<float, 3>{1.0f, 3.5f, 15.0f}) {
        VecLoopingADSR adsr;
        adsr.looping = false;
        adsr.setSampleRate(44100.0f);
        adsr.setTimeScale(ts);
        adsr.setADSR(
            rack::simd::float_4(0.0f, 0.2f, 0.5f, 1.0f),
            rack::simd::float_4(0.0f, 0.3f, 0.6f, 1.0f),
            rack::simd::float_4(0.1f, 0.4f, 0.7f, 0.9f),
            rack::simd::float_4(0.0f, 0.25f, 0.55f, 1.0f));
        for (int i = 0; i < 40; ++i) {
            const rack::simd::float_4 gate(
                i < 20 ? 5.0f : 0.0f,
                i < 25 ? 5.0f : 0.0f,
                i < 15 ? 5.0f : 0.0f,
                i < 30 ? 5.0f : 0.0f);
            adsr.process(gate, rack::simd::float_4::zero());
            appendRackF4(out, adsr.env);
        }
    }

    valley::test::checkGolden(goldenPath("vec_looping_adsr.bin"), out, 0.0f);
}

// ============================================================================
// 10. VecSineLFO.hpp
// ============================================================================

TEST_CASE("Golden SIMD: VecSineLFO") {
    std::vector<float> out;
    out.reserve(1024);

    for (float sr : kSampleRates) {
        ZeroInitBox<VecSineLFO> lfo;
        lfo->setSampleRate(sr);
        lfo->setFrequency(makeF4(45.0f, 210.0f, 880.0f, 2640.0f));
        lfo->phaseOffset = makeF4(0.0f, 0.25f, 0.63f, 0.91f);

        for (int i = 0; i < 48; ++i) {
            appendF4(out, lfo->process());
        }
    }

    valley::test::checkGolden(goldenPath("vec_sine_lfo.bin"), out, 0.0f);
}

// ============================================================================
// 11. VecDirectOsc.hpp
// ============================================================================

TEST_CASE("Golden SIMD: VecDirectOsc") {
    std::vector<float> out;
    out.reserve(8192);

    // All 7 Harmonic settings with distinct 4-lane freq, pwm, subWidth, phaseShift
    for (int h = 0; h < VecDirectOsc::NUM_HARMONICS; ++h) {
        ZeroInitBox<VecDirectOsc> osc;
        osc->setSampleRate(44100.0f);
        osc->setFrequency(makeF4(220.0f, 554.37f, 1174.66f, 2960.0f));
        osc->pwm = makeF4(0.12f, 0.35f, 0.50f, 0.84f);
        osc->setSubWidth(makeF4(0.18f, 0.42f, 0.67f, 0.88f));
        osc->setSubOctave(h);

        for (int i = 0; i < 48; ++i) {
            const float ps = 0.35f * std::sin(2.0f * kPiF * static_cast<float>(i) / 24.0f);
            osc->phaseShift = makeF4(ps, -ps * 0.8f, ps * 1.3f, -ps * 0.4f);
            osc->process();
            appendF4(out, osc->saw);
            appendF4(out, osc->pulse);
            appendF4(out, osc->subSaw);
            appendF4(out, osc->subPulse);
        }
    }

    // Sample-rate sweep (48 kHz, 96 kHz)
    for (float sr : std::array<float, 2>{48000.0f, 96000.0f}) {
        ZeroInitBox<VecDirectOsc> osc;
        osc->setSampleRate(sr);
        osc->setFrequency(makeF4(330.0f, 660.0f, 1320.0f, 2640.0f));
        osc->pwm = makeF4(0.2f, 0.4f, 0.6f, 0.8f);
        osc->setSubWidth(makeF4(0.25f, 0.5f, 0.75f, 0.9f));
        osc->setSubOctave(VecDirectOsc::SUB_FIFTH_HARMONIC);

        for (int i = 0; i < 32; ++i) {
            osc->process();
            appendF4(out, osc->saw);
            appendF4(out, osc->pulse);
            appendF4(out, osc->subSaw);
            appendF4(out, osc->subPulse);
        }
    }

    valley::test::checkGolden(goldenPath("vec_direct_osc.bin"), out, 0.0f);
}

// ============================================================================
// 12. TFormSubOsc.hpp
// ============================================================================

TEST_CASE("Golden SIMD: TFormSubOsc") {
    std::vector<float> out;
    out.reserve(2048);

    TFormSubOsc sub;
    const std::array<__m128, 4> waveBlends = {
        makeF4(0.0f, 0.20f, 0.50f, 0.85f),
        makeF4(0.33f, 0.66f, 1.0f, 0.12f),
        makeF4(0.95f, 0.05f, 0.42f, 0.73f),
        makeF4(1.0f, 0.75f, 0.25f, 0.0f),
    };
    const std::array<float, 4> step = {0.031f, 0.057f, 0.089f, 0.137f};
    const __m128 stepVec = makeF4(step[0], step[1], step[2], step[3]);

    for (size_t w = 0; w < waveBlends.size(); ++w) {
        sub.reset();
        sub.setWave(waveBlends[w]);
        std::array<float, 4> ph = {0.05f, 0.27f, 0.61f, 0.84f};
        const __m128 dir = (w % 2 == 0) ? makeF4(1.0f, 0.5f, 1.5f, 2.0f)
                                        : makeF4(1.0f, -1.0f, 0.75f, -0.5f);

        for (int i = 0; i < 64; ++i) {
            std::array<bool, 4> eoc = {false, false, false, false};
            for (int c = 0; c < 4; ++c) {
                ph[c] += step[c];
                if (ph[c] >= 1.0f) {
                    ph[c] -= 1.0f;
                    eoc[c] = true;
                }
            }
            const __m128 phasorVec = makeF4(ph[0], ph[1], ph[2], ph[3]);
            const __m128 eocMask = makeMask(eoc[0], eoc[1], eoc[2], eoc[3]);
            appendF4(out, sub.process(distinctAudioStimulus4(i), phasorVec, eocMask, stepVec, dir));
        }
    }

    valley::test::checkGolden(goldenPath("vec_tform_sub_osc.bin"), out, 0.0f);
}

// ============================================================================
// 13. Shaper.{hpp,cpp}
// ============================================================================

TEST_CASE("Golden SIMD: Shaper") {
    std::vector<float> out;
    out.reserve(4096);

    Shaper shaper;

    // Distinct 4-lane (a, f) vectors with |f| < 1.0f (safe across bend & varStep)
    const std::array<__m128, 4> aVecs = {
        makeF4(0.0f, 0.21f, 0.50f, 0.89f),
        makeF4(0.07f, 0.333333f, 0.666666f, 0.98f),
        makeF4(0.15f, 0.44f, 0.72f, 0.95f),
        makeF4(0.92f, 0.61f, 0.29f, 0.04f),
    };
    const std::array<__m128, 4> fVecs = {
        makeF4(-0.85f, -0.25f, 0.0f, 0.75f),
        makeF4(-0.45f, 0.005f, 0.38f, 0.92f),
        makeF4(0.0625f, 0.22f, 0.58f, 0.88f),
        makeF4(-0.70f, 0.14f, -0.08f, 0.64f),
    };

    // Capture all 26 deterministic modes; verify WARBLE_MODE for finiteness & bounds
    for (int m = 0; m < Shaper::NUM_MODES; ++m) {
        shaper.setShapeMode(m);
        if (m == Shaper::WARBLE_MODE) {
            float minVal = 1e9f;
            float maxVal = -1e9f;
            bool sawDifference = false;
            float prevLane0 = 0.0f;
            for (int i = 0; i < 64; ++i) {
                const __m128 y = shaper.process(aVecs[i % aVecs.size()],
                                                makeF4(0.2f, 0.5f, 0.75f, 0.95f));
                float tmp[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                _mm_storeu_ps(tmp, y);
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
            appendF4(out, shaper.process(aVecs[k], fVecs[k]));
        }
    }

    valley::test::checkGolden(goldenPath("vec_shaper.bin"), out, 0.0f);
}

// ============================================================================
// 14. QuadOsc.{hpp,cpp} (ScanningQuadOsc)
// ============================================================================

TEST_CASE("Golden SIMD: ScanningQuadOsc") {
    std::vector<float> out;
    out.reserve(16384);

    // Pick a real multi-wave ROM bank from ValleyDSP_ROM
    const valley::rom::BankInfo& bank = valley::rom::getTerrorformBank(0);
    REQUIRE(bank.data != nullptr);
    REQUIRE(bank.numWaves >= 4);
    REQUIRE(bank.tableLength >= 64);

    // (a) Explicit setFrequency(f0, f1, f2, f3) with 4 distinct frequencies
    //     + mm_setScanPosition + getOutput(ch) + phasor/stepSize/shapedPhasor/EOC/dir
    {
        ZeroInitBox<ScanningQuadOsc> osc;
        osc->setSampleRate(44100.0f);
        osc->setWavebank(bank.data, bank.numWaves, bank.tableLength);
        CHECK(osc->getNumwaves() == bank.numWaves);

        osc->setFrequency(110.0f, 220.0f, 330.0f, 440.0f);
        const float maxScan = static_cast<float>(bank.numWaves - 1);
        osc->mm_setScanPosition(makeF4(0.0f, maxScan * 0.27f, maxScan * 0.63f, maxScan));
        osc->setShapeMode(Shaper::BEND_MODE);
        osc->setShape(makeF4(-0.45f, 0.0f, 0.35f, 0.72f));
        osc->setPhaseModPostPhasorShaping(false);

        appendF4(out, osc->getStepSize());
        for (int i = 0; i < 64; ++i) {
            osc->inputPhase = makeF4(0.0f, 0.13f, -0.27f, 1.42f);
            osc->tick();
            appendF4(out, osc->getOutput());
            // Also verify per-channel getter matches exact lane layout
            for (int c = 0; c < 4; ++c) {
                out.push_back(osc->getOutput(c));
            }
            appendF4(out, osc->getPhasor());
            appendF4(out, osc->getShapedPhasor());
            appendF4(out, osc->getEOCPulse());
            appendF4(out, osc->getDirection());
        }
    }

    // (b) Pre-shaping PM vs Post-shaping PM, bank scanning sweep, Nyquist clamping,
    //     resetPhase, multiple shaper modes, sample-rate sweep
    for (bool postPM : std::array<bool, 2>{false, true}) {
        ZeroInitBox<ScanningQuadOsc> osc;
        osc->setSampleRate(postPM ? 48000.0f : 44100.0f);
        osc->setWavebank(bank.data, bank.numWaves, bank.tableLength);
        osc->setFrequency(makeF4(261.6255f, 740.0f, 1850.0f, 50000.0f)); // lane 3 clamps to Nyquist
        osc->setPhaseModPostPhasorShaping(postPM);
        osc->setShapeMode(postPM ? Shaper::TWIST_MODE : Shaper::MIRROR_MODE);
        osc->setShape(makeF4(-0.6f, -0.1f, 0.25f, 0.8f));
        osc->setScanPosition(static_cast<float>(bank.numWaves - 1) * 0.42f);

        for (int i = 0; i < 48; ++i) {
            if (i == 24) {
                osc->resetPhase();
                const float ms = static_cast<float>(bank.numWaves - 1);
                osc->mm_setScanPosition(makeF4(ms * 0.85f, ms * 0.15f, ms * 0.50f, 0.0f));
            }
            const float pm = 1.35f * std::sin(2.0f * kPiF * static_cast<float>(i) / 19.0f);
            osc->inputPhase = makeF4(pm, -pm * 0.7f - 1.0f, pm * 0.4f + 0.5f, -0.5f * pm);
            osc->tick();
            appendF4(out, osc->getOutput());
            appendF4(out, osc->getShapedPhasor());
            appendF4(out, osc->getEOCPulse());
        }
    }

    // (c) All 16 SyncModes with distinct 4-lane frequencies and staggered sync triggers,
    //     plus enableSync(false) and 96 kHz check
    for (int sm = 0; sm < ScanningQuadOsc::NUM_SYNC_MODES; ++sm) {
        ZeroInitBox<ScanningQuadOsc> osc;
        osc->setSampleRate(44100.0f);
        osc->setWavebank(bank.data, bank.numWaves, bank.tableLength);
        osc->setFrequency(makeF4(440.0f, 880.0f, 1320.0f, 2200.0f));
        osc->mm_setScanPosition(makeF4(0.1f, 1.3f, 2.5f, 3.0f));
        osc->setShapeMode(Shaper::TILT_MODE);
        osc->setShape(0.25f);
        osc->setSyncMode(sm);
        osc->enableSync(true);

        for (int i = 0; i < 48; ++i) {
            // Staggered rising-edge sync pulses per lane
            const __m128 syncPulse = makeF4(
                (i == 5 || i == 17 || i == 29 || i == 41) ? 1.0f : 0.0f,
                (i == 3 || i == 11 || i == 23 || i == 35) ? 1.0f : 0.0f,
                (i == 7 || i == 19 || i == 31 || i == 43) ? 1.0f : 0.0f,
                (i == 2 || i == 9 || i == 16 || i == 26 || i == 38) ? 1.0f : 0.0f);
            osc->sync(syncPulse);
            osc->tick();
            appendF4(out, osc->getOutput());
            appendF4(out, osc->getPhasor());
            appendF4(out, osc->getDirection());
        }
    }

    // enableSync(false) + scalar setFrequency + 96 kHz
    {
        ZeroInitBox<ScanningQuadOsc> osc;
        osc->setSampleRate(96000.0f);
        osc->setWavebank(bank.data, bank.numWaves, bank.tableLength);
        osc->setFrequency(660.0f);
        osc->setSyncMode(ScanningQuadOsc::REVERSE_SYNC);
        osc->enableSync(false);
        for (int i = 0; i < 24; ++i) {
            osc->sync(makeF4(i == 4 ? 1.0f : 0.0f, i == 8 ? 1.0f : 0.0f,
                             i == 12 ? 1.0f : 0.0f, i == 16 ? 1.0f : 0.0f));
            osc->tick();
            appendF4(out, osc->getOutput());
            appendF4(out, osc->getDirection());
        }
    }

    valley::test::checkGolden(goldenPath("vec_quad_osc.bin"), out, 0.0f);
}

// ============================================================================
// 15. Enhancer.hpp (VecEnhancer)
// ============================================================================

TEST_CASE("Golden SIMD: VecEnhancer") {
    std::vector<float> out;
    out.reserve(8192);

    const std::array<float, 4> phStep = {0.029f, 0.061f, 0.103f, 0.157f};
    const __m128 stepVec = makeF4(phStep[0], phStep[1], phStep[2], phStep[3]);
    const __m128 dirVec = makeF4(1.0f, 0.5f, 1.5f, -1.0f);

    // All 11 modes + out-of-range setMode clamping (-1 and NUM_MODES)
    for (int m = 0; m < VecEnhancer::NUM_MODES; ++m) {
        ZeroInitBox<VecEnhancer> enh;
        enh->setSampleRate(44100.0f);
        enh->reset();
        enh->setMode(m);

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
            enh->insertAuxSignals(makeF4(ph[0], ph[1], ph[2], ph[3]),
                                  stepVec,
                                  makeMask(eoc[0], eoc[1], eoc[2], eoc[3]),
                                  dirVec);

            // Distinct 4-lane param sweeping across [0, 1]
            const float t = static_cast<float>(i) / 39.0f;
            const __m128 param = makeF4(t * 0.95f,
                                        (1.0f - t) * 0.85f + 0.05f,
                                        0.15f + 0.70f * (0.5f + 0.5f * std::sin(t * 2.0f * kPiF)),
                                        0.02f + 0.96f * t);
            appendF4(out, enh->process(distinctAudioStimulus4(i), param));
        }
    }

    // Sample rates (48 kHz, 96 kHz) & mode clamping corners (-1 -> 0, NUM_MODES -> NUM_MODES - 1)
    for (float sr : std::array<float, 2>{48000.0f, 96000.0f}) {
        ZeroInitBox<VecEnhancer> enh;
        enh->setSampleRate(sr);
        enh->reset();
        enh->setMode(sr == 48000.0f ? -1 : VecEnhancer::NUM_MODES);
        enh->insertAuxSignals(makeF4(0.1f, 0.35f, 0.62f, 0.89f),
                              stepVec,
                              makeMask(false, true, false, false),
                              dirVec);
        for (int i = 0; i < 24; ++i) {
            appendF4(out, enh->process(distinctAudioStimulus4(i),
                                       makeF4(0.15f, 0.42f, 0.71f, 0.93f)));
        }
    }

    valley::test::checkGolden(goldenPath("vec_enhancer.bin"), out, 0.0f);
}
