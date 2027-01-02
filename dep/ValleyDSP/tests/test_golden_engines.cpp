#include <doctest.h>

#include "golden_io.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include <valley/rom/DexterWavetableROM.hpp>
#include <valley/rom/TerrorformWavetableROM.hpp>

#include <valley/utilities/Utilities.hpp>
#include <valley/timers/Metronome.hpp>
#include <valley/timers/Oneshot.hpp>
#include "rack.hpp"
#include "simd/SIMDUtilities.hpp"
#include <valley/dsp/filters/OnePoleFilters.hpp>
#include <valley/dsp/filters/OTAFilter.hpp>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>
#include <valley/dsp/filters/VecOTAFilter.hpp>
#include <valley/dsp/filters/VecLPG.hpp>
#include <valley/dsp/fx/VecDiodeRingMod.hpp>
#include <valley/dsp/generators/Noise.hpp>
#include <valley/dsp/generators/QuadOsc.hpp>
#include <valley/dsp/generators/TFormSubOsc.hpp>
#include <valley/dsp/generators/VecDirectOsc.hpp>
#include <valley/dsp/generators/VecSineLFO.hpp>
#include <valley/dsp/modulation/DLFO.hpp>
#include <valley/dsp/modulation/LinearEnvelope.hpp>
#include <valley/dsp/modulation/VecLoopingADSR.hpp>
#include <valley/dsp/shaping/Enhancer.hpp>
#include <valley/dsp/shaping/NonLinear.hpp>
#include <valley/dsp/shaping/Shaper.hpp>
#include <valley/dsp/shaping/VecNonLinear.hpp>

#include <valley/engines/VecAmalgam.hpp>
#include <valley/engines/Chords.hpp>
#include <valley/engines/DexterCore.hpp>
#include <valley/engines/DexterRoutingMatrix.hpp>
#include <valley/engines/Dattorro.hpp>
#include <valley/engines/TopographPatternGenerator.hpp>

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

std::string goldenPath(const char* filename) {
    return std::string(VALLEYDSP_GOLDEN_DIR) + "/" + filename;
}

// Heap-allocated, >=16-byte aligned, zero-initialized container for large
// module/engine structs (e.g. VecOTAFilter[4] ~ 35 MB) that also prevents
// UBSan traps on unmodified legacy uninitialized members (DLFO::shIsTriggered,
// LinearEnvelope::justFinished, ScanningQuadOsc::vMoreThanMask,
// DexterCore::{op3FeedbackDepthVec, opSyncSource}, VecEnhancer::a, etc.).
template <typename T>
class HeapZeroInitBox {
public:
    template <typename... Args>
    explicit HeapZeroInitBox(Args&&... args) {
        constexpr size_t kAlign = alignof(T) < 16 ? 16 : alignof(T);
        raw_ = new unsigned char[sizeof(T) + kAlign];
        const uintptr_t addr = reinterpret_cast<uintptr_t>(raw_);
        const uintptr_t aligned = (addr + (kAlign - 1u)) & ~(static_cast<uintptr_t>(kAlign - 1u));
        void* mem = reinterpret_cast<void*>(aligned);
        std::memset(mem, 0, sizeof(T));
        ptr_ = ::new (mem) T(std::forward<Args>(args)...);
    }

    ~HeapZeroInitBox() {
        if (ptr_) {
            ptr_->~T();
        }
        delete[] raw_;
    }

    HeapZeroInitBox(const HeapZeroInitBox&) = delete;
    HeapZeroInitBox& operator=(const HeapZeroInitBox&) = delete;

    T& operator*() { return *ptr_; }
    T* operator->() { return ptr_; }

private:
    unsigned char* raw_ = nullptr;
    T* ptr_ = nullptr;
};

// Forward logical lane order helper: lane 0 = e0, lane 1 = e1, lane 2 = e2, lane 3 = e3.
inline __m128 makeF4(float e0, float e1, float e2, float e3) {
    return _mm_set_ps(e3, e2, e1, e0);
}

inline valley::simd::Float4 toFloat4(const __m128& v) {
    alignas(16) float tmp[4];
    _mm_store_ps(tmp, v);
    return valley::simd::Float4::load(tmp);
}

inline __m128 fromFloat4(const valley::simd::Float4& v) {
    alignas(16) float tmp[4];
    v.store(tmp);
    return _mm_load_ps(tmp);
}

inline valley::simd::Float4 rackToFloat4(rack::simd::float_4 v) {
    alignas(16) float tmp[4];
    v.store(tmp);
    return valley::simd::Float4::load(tmp);
}

inline void appendF4(std::vector<float>& out, const __m128& v) {
    float tmp[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    _mm_storeu_ps(tmp, v);
    out.push_back(tmp[0]);
    out.push_back(tmp[1]);
    out.push_back(tmp[2]);
    out.push_back(tmp[3]);
}

inline void unpackF4(const __m128& v, float (&dst)[4]) {
    _mm_storeu_ps(dst, v);
}

// ============================================================================
// 1. DexterCore (unmodified src/Dexter/DexterCore.{hpp,cpp})
//    Covers ALL 23 algorithms with distinct 4-lane frequencies, mod depths,
//    feedback, brightness, wavetables, shape modes, pre/post PM shaping,
//    parent & neighbour sync, weak sync, external FM/sync, reset, sample rates.
// ============================================================================

TEST_CASE("Golden Engine: DexterCore all 23 algorithms + sync/FM") {
    std::vector<float> out;
    out.reserve(12000);

    // Part A: All 23 algorithms (0..22) with distinct 4-lane operator frequencies
    for (int algo = 0; algo < static_cast<int>(DexterCore::kNumAlgorithms); ++algo) {
        HeapZeroInitBox<DexterCore> core;
        core->setSampleRate(44100.0f);
        core->setSyncSource(DexterCore::PARENT_SYNC_SOURCE);
        core->setAlgorithm(algo);
        core->setFeedback(0.05f + 0.008f * static_cast<float>(algo % 20));
        core->setBrightness((static_cast<float>((algo % 5) - 2)) * 0.15f);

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
            core->setWavebank(op, bank);
            core->setWavePosition(op, wavePos[op]);
            core->setShapeMode(op, static_cast<int>((algo + static_cast<int>(op) * 3) % 12));
            core->setShape(op, shapes[op]);
            core->setPhaseModPostPhasorShaping(op, ((algo + static_cast<int>(op)) & 1) != 0);
            core->setLevel(op, levels[op]);
            core->setOpPreFade(op, (op & 1u) != 0u);
            core->enableSync(op, false);
            core->enableIntSync(op, false);
            core->enableWeakSync(op, false);

            const float algoScale = 1.0f + 0.015f * static_cast<float>(algo);
            core->setFrequency(op, valley::simd::Float4(baseFreqs[op][0] * algoScale,
                                                        baseFreqs[op][1] * algoScale,
                                                        baseFreqs[op][2] * algoScale,
                                                        baseFreqs[op][3] * algoScale));
        }

        for (int s = 0; s < 32; ++s) {
            core->process();
            if (s == 0 || s == 1 || s == 7 || s == 15 || s == 23 || s == 31) {
                appendF4(out, fromFloat4(core->getMainOutput()));
                appendF4(out, fromFloat4(core->getBOutput()));
            }
            if (s == 31) {
                for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
                    appendF4(out, fromFloat4(core->getOpOutput(op)));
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
            HeapZeroInitBox<DexterCore> core;
            const float sr = (mIdx % 3 == 0) ? 44100.0f : ((mIdx % 3 == 1) ? 48000.0f : 96000.0f);
            core->setSampleRate(sr);
            core->setAlgorithm(static_cast<int>((mIdx * 4) % DexterCore::kNumAlgorithms));
            core->setSyncSource((mIdx & 1u) ? DexterCore::NEIGHBOUR_SYNC_SOURCE
                                            : DexterCore::PARENT_SYNC_SOURCE);
            core->setFeedback(0.14f);
            core->setBrightness(0.20f);

            for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
                core->setWavebank(op, static_cast<int>((op * 5 + mIdx * 2) % valley::rom::kNumDexterWavetables));
                core->setWavePosition(op, 0.2f * static_cast<float>(op + 1));
                core->setShapeMode(op, static_cast<int>((op + mIdx) % 12));
                core->setShape(op, 0.25f - 0.12f * static_cast<float>(op));
                core->setLevel(op, 0.8f - 0.1f * static_cast<float>(op));
                core->setSyncMode(op, syncModes[mIdx]);
                core->enableIntSync(op, true);
                core->enableWeakSync(op, (op == 1));
            }
            core->setFrequency(0, valley::simd::Float4(620.0f, 740.0f, 880.0f, 1040.0f));
            core->setFrequency(1, valley::simd::Float4(310.0f, 370.0f, 440.0f, 520.0f));
            core->setFrequency(2, valley::simd::Float4(930.0f, 555.0f, 660.0f, 780.0f));
            core->setFrequency(3, valley::simd::Float4(415.0f, 495.0f, 585.0f, 695.0f));

            for (int s = 0; s < 96; ++s) {
                core->externalFM(0, 0.04f * std::sin(0.15f * static_cast<float>(s)));
                core->externalSync(2, (s == 40 || s == 41) ? 1.0f : 0.0f);
                if (s == 64) {
                    core->resetPhase();
                }
                core->process();
                if ((s % 12) == 11 || s == 64 || s == 65) {
                    appendF4(out, fromFloat4(core->getMainOutput()));
                    appendF4(out, fromFloat4(core->getBOutput()));
                }
            }
        }
    }

    valley::test::checkGolden(goldenPath("engine_dexter_core_algos.bin"), out, 0.0f);
}

// ============================================================================
// 2. Dexter Signal Chain (mirrors unmodified src/Dexter/Dexter.{hpp,cpp})
//    Covers chords (1..7 notes across coreA & coreB), inversions, full
//    inversion, detune, stereo panning gain tables, mono chord mask tables,
//    modMatrix (all 13 destinations), indivBOutputs, pre-fade, LFO, sync.
// ============================================================================

struct DexterSignalChain {
    static constexpr unsigned long kNumShapeModes = 12;
    static constexpr unsigned long kNumSyncModes = 15;

    DexterCore::OpSyncSource opSyncSource = DexterCore::PARENT_SYNC_SOURCE;
    DexterCore coreA, coreB;
    DexterRoutingMatrix modMatrix[DexterCore::kNumOperators];

    alignas(16) float pLeftOut[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pRightOut[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pOP1[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pOP2[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pOP3[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pOP4[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pBOut[4] = {0.f, 0.f, 0.f, 0.f};

    __m128 leftOutVec, rightOutVec, zerosVec;
    __m128 bOutMaskVec;
    __m128 v0000, v0001, v0011, v0111, v1111, v0010, v0110, v1110;
    __m128 lowLeftGainVec, lowRightGainVec, highLeftGainVec, highRightGainVec;
    __m128 lowLeftGainTableVec[7];
    __m128 lowRightGainTableVec[7];
    __m128 highLeftGainTableVec[7];
    __m128 highRightGainTableVec[7];
    __m128 lowChordMaskTableVec[7];
    __m128 highChordMaskTableVec[7];
    __m128 lowChordMaskVec, highChordMaskVec;

    float multiples[27] = {0.125f, 0.25f, 0.5f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f,
                           9.f, 10.f, 11.f, 12.f, 13.f, 14.f, 15.f, 16.f,
                           17.f, 18.f, 19.f, 20.f, 21.f, 22.f, 23.f, 24.f};
    float outputLevels[7] = {1.f, 0.5f, 0.333333f, 0.25f, 0.2f, 0.166666f, 0.143f};

    std::vector<float> chordNotes;
    int currentChord = 0;
    float chordParam = 0.f;
    float chordDetune = 0.f;
    float chordDetuneParam = 0.f;
    int buttonFullInversion = 0;
    int fullInversion = 0;
    int chordKnob = 0;
    int invDepth = 0;
    int invDepthParam = 0;
    int invertKnob = 10;
    unsigned long indivBOutputs = 0;

    bool resetPhaseState = false;
    float resetPhaseButton = 0.f;
    float masterLFO = 0.f;
    int octaveAKnob = 3;
    int octaveBKnob = 3;
    float coreACoarseKnob = 0.f;
    float coreAFineKnob = 0.f;
    float coreBCoarseKnob = 0.f;
    float coreBFineKnob = 0.f;
    float aVOctCV = 0.f;
    float bVOctCV = 0.f;

    float chordCV = 0.f, chordDepthKnob = 0.f;
    float invertCV = 0.f, invertDepthKnob = 0.f;
    float detuneCV = 0.f, detuneKnob = 0.f, detuneDepthKnob = 0.f;
    float algoCV = 0.f, algoKnob = 0.f, algoDepthKnob = 0.f;
    float feedbackCV = 0.f, feedbackKnob = 0.f, feedbackDepthKnob = 0.f;
    float brightnessCV = 0.f, brightnessKnob = 0.f, brightnessDepthKnob = 0.f;
    float shapeCV = 0.f, allShapeKnob = 0.f, allShapeDepthKnob = 0.f;

    float opCoarseKnob[4] = {0.f, 0.f, 0.f, 0.f};
    float opFineKnob[4] = {0.f, 0.f, 0.f, 0.f};
    int opMultipleKnob[4] = {3, 3, 3, 3};
    int opWaveBankKnob[4] = {0, 0, 0, 0};
    float opWaveKnob[4] = {0.f, 0.f, 0.f, 0.f};
    float opShapeKnob[4] = {0.f, 0.f, 0.f, 0.f};
    float opLevelKnob[4] = {1.f, 0.f, 0.f, 0.f};

    float opPitchCV1[4] = {}, opPitchCV2[4] = {};
    float opPitchCV1Knob[4] = {}, opPitchCV2Knob[4] = {};
    float opWaveCV1[4] = {}, opWaveCV2[4] = {};
    float opWaveCV1Atten[4] = {}, opWaveCV2Atten[4] = {};
    float opShapeCV1[4] = {}, opShapeCV2[4] = {};
    float opShapeCV1Atten[4] = {}, opShapeCV2Atten[4] = {};
    float opLevelCV1[4] = {}, opLevelCV2[4] = {};
    float opLevelCV1Atten[4] = {}, opLevelCV2Atten[4] = {};

    float opModCV[4][4] = {};
    bool opModConnected[4][4] = {};
    float opModDepth[4][4] = {};
    unsigned long opModAssign[4][4] = {};

    unsigned long opMenuSyncMode[4] = {0, 0, 0, 0};
    unsigned long opMenuShapeMode[4] = {0, 0, 0, 0};
    float opButtonSync[4] = {0.f, 0.f, 0.f, 0.f};
    float opButtonWeakSync[4] = {0.f, 0.f, 0.f, 0.f};
    float opButtonPostShape[4] = {0.f, 0.f, 0.f, 0.f};
    float opButtonLFO[4] = {0.f, 0.f, 0.f, 0.f};
    float opButtonPreFade[4] = {0.f, 0.f, 0.f, 0.f};

    bool opSync[4] = {false, false, false, false};
    bool opWeakSync[4] = {false, false, false, false};
    bool opPostShape[4] = {false, false, false, false};
    unsigned long opSyncMode[4] = {0, 0, 0, 0};
    unsigned long opShapeMode[4] = {0, 0, 0, 0};

    float pOpPitches[8] = {0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f};
    __m128 opLowPitchVec[4], opHighPitchVec[4], opLowFreqVec[4], opHighFreqVec[4];
    float opPitch[4] = {}, opLevel[4] = {}, opWave[4] = {}, opShape[4] = {};
    int opWaveBank[4] = {};

    bool aRightConnected = true;

    // Outputs
    float outALeft = 0.f;
    float outARight = 0.f;
    float outOp[4] = {0.f, 0.f, 0.f, 0.f};
    float outB = 0.f;

    explicit DexterSignalChain(float sampleRate = 44100.f) {
        const int allOnes = static_cast<int>(0xFFFFFFFFu);
        v0000 = _mm_castsi128_ps(_mm_set1_epi32(0));
        v0001 = _mm_castsi128_ps(_mm_set_epi32(0, 0, 0, allOnes));
        v0011 = _mm_castsi128_ps(_mm_set_epi32(0, 0, allOnes, allOnes));
        v0111 = _mm_castsi128_ps(_mm_set_epi32(0, allOnes, allOnes, allOnes));
        v1111 = _mm_castsi128_ps(_mm_set_epi32(allOnes, allOnes, allOnes, allOnes));

        v0010 = _mm_castsi128_ps(_mm_set_epi32(0, 0, allOnes, 0));
        v0110 = _mm_castsi128_ps(_mm_set_epi32(0, allOnes, allOnes, 0));
        v1110 = _mm_castsi128_ps(_mm_set_epi32(allOnes, allOnes, allOnes, 0));

        bOutMaskVec = v0001;
        lowChordMaskVec = v0010;
        highChordMaskVec = v0000;

        lowChordMaskTableVec[0] = v0010;
        lowChordMaskTableVec[1] = v0110;
        lowChordMaskTableVec[2] = v1110;
        lowChordMaskTableVec[3] = v1110;
        lowChordMaskTableVec[4] = v1110;
        lowChordMaskTableVec[5] = v1110;
        lowChordMaskTableVec[6] = v1110;

        highChordMaskTableVec[0] = v0000;
        highChordMaskTableVec[1] = v0000;
        highChordMaskTableVec[2] = v0000;
        highChordMaskTableVec[3] = v0001;
        highChordMaskTableVec[4] = v0011;
        highChordMaskTableVec[5] = v0111;
        highChordMaskTableVec[6] = v1111;

        lowLeftGainTableVec[0] = _mm_set_ps(0.f,    0.f,    1.f, 0.f);
        lowLeftGainTableVec[1] = _mm_set_ps(0.f,    0.f,    1.f, 0.f);
        lowLeftGainTableVec[2] = _mm_set_ps(0.f,    0.5f,   1.f, 0.f);
        lowLeftGainTableVec[3] = _mm_set_ps(0.333f, 0.666f, 1.f, 0.f);
        lowLeftGainTableVec[4] = _mm_set_ps(0.5f,   0.75f,  1.f, 0.f);
        lowLeftGainTableVec[5] = _mm_set_ps(0.6f,   0.8f,   1.f, 0.f);
        lowLeftGainTableVec[6] = _mm_set_ps(0.666f, 0.833f, 1.f, 0.f);

        lowRightGainTableVec[0] = _mm_set_ps(0.f,    0.f,    1.f, 0.f);
        lowRightGainTableVec[1] = _mm_set_ps(0.f,    1.f,    0.f, 0.f);
        lowRightGainTableVec[2] = _mm_set_ps(1.f,    0.5f,   0.f, 0.f);
        lowRightGainTableVec[3] = _mm_set_ps(0.666f, 0.333f, 0.f, 0.f);
        lowRightGainTableVec[4] = _mm_set_ps(0.5f,   0.25f,  0.f, 0.f);
        lowRightGainTableVec[5] = _mm_set_ps(0.4f,   0.2f,   0.f, 0.f);
        lowRightGainTableVec[6] = _mm_set_ps(0.333f, 0.166f, 0.f, 0.f);

        highLeftGainTableVec[0] = _mm_set_ps(0.f, 0.f,    0.f,    0.f);
        highLeftGainTableVec[1] = _mm_set_ps(0.f, 0.f,    0.f,    0.f);
        highLeftGainTableVec[2] = _mm_set_ps(0.f, 0.f,    0.f,    0.f);
        highLeftGainTableVec[3] = _mm_set_ps(0.f, 0.f,    0.f,    0.f);
        highLeftGainTableVec[4] = _mm_set_ps(0.f, 0.f,    0.f,    0.25f);
        highLeftGainTableVec[5] = _mm_set_ps(0.f, 0.f,    0.2f,   0.4f);
        highLeftGainTableVec[6] = _mm_set_ps(0.f, 0.166f, 0.333f, 0.5f);

        highRightGainTableVec[0] = _mm_set_ps(0.f, 0.f,    0.f,    0.f);
        highRightGainTableVec[1] = _mm_set_ps(0.f, 0.f,    0.f,    0.f);
        highRightGainTableVec[2] = _mm_set_ps(0.f, 0.f,    0.f,    0.f);
        highRightGainTableVec[3] = _mm_set_ps(0.f, 0.f,    0.f,    1.f);
        highRightGainTableVec[4] = _mm_set_ps(0.f, 0.f,    1.f,    0.75f);
        highRightGainTableVec[5] = _mm_set_ps(0.f, 1.f,    0.8f,   0.6f);
        highRightGainTableVec[6] = _mm_set_ps(1.f, 0.833f, 0.666f, 0.5f);

        chordNotes = chords[0].getNotes();
        zerosVec = _mm_set1_ps(0.f);
        leftOutVec = zerosVec;
        rightOutVec = zerosVec;

        setSampleRate(sampleRate);
    }

    void setSampleRate(float sr) {
        coreA.setSampleRate(sr);
        coreB.setSampleRate(sr);
    }

    void makeChord(float chord, float invert) {
        currentChord = static_cast<Chords>(chord);
        invDepth = static_cast<int>(invert);
        chordNotes = chords[currentChord].getNotes();
        invertNotes(chordNotes, static_cast<int>(invert), fullInversion != 0);
        detuneNotes(chordNotes, chordDetune);
        for (auto& n : chordNotes) {
            n /= 12.f;
        }
    }

    void step() {
        // Mirrors Dexter::getParameters() + Dexter::step() verbatim
        chordParam = static_cast<float>(chordKnob) + (chordCV * chordDepthKnob * static_cast<float>(NUM_CHORDS - 1));
        chordParam = rack::math::clamp(chordParam, 0.f, static_cast<float>(NUM_CHORDS) - 1.f);
        chordDetuneParam = detuneKnob + detuneCV * detuneDepthKnob;
        chordDetuneParam = rack::math::clamp(chordDetuneParam, 0.f, 1.f) * -0.1f;
        invDepthParam = invertKnob + static_cast<int>(invertCV * invertDepthKnob) - 10;
        invDepthParam = rack::math::clamp(invDepthParam, -10, 10);

        if (static_cast<Chords>(chordParam) != currentChord || invDepthParam != invDepth ||
            chordDetuneParam != chordDetune || buttonFullInversion != fullInversion) {
            fullInversion = buttonFullInversion;
            chordDetune = chordDetuneParam;
            makeChord(chordParam, static_cast<float>(invDepthParam));
        }

        const size_t chordIdx = chordNotes.size() - 1;
        lowChordMaskVec = lowChordMaskTableVec[chordIdx];
        highChordMaskVec = highChordMaskTableVec[chordIdx];
        lowLeftGainVec = lowLeftGainTableVec[chordIdx];
        lowRightGainVec = lowRightGainTableVec[chordIdx];
        highLeftGainVec = highLeftGainTableVec[chordIdx];
        highRightGainVec = highRightGainTableVec[chordIdx];

        for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
            for (int r = 0; r < 4; ++r) {
                modMatrix[op].setRowDestination(
                    r, static_cast<DexterRoutingMatrix::Destination>(opModAssign[op][r]));
                modMatrix[op].setRowDepth(r, opModDepth[op][r]);
            }
        }

        if (resetPhaseButton != 0.f) {
            if (!resetPhaseState) {
                resetPhaseState = true;
                coreA.resetPhase();
                coreB.resetPhase();
            }
        } else {
            resetPhaseState = false;
        }

        coreA.setSyncSource(opSyncSource);
        coreB.setSyncSource(opSyncSource);

        float brightness = rack::math::clamp(brightnessKnob + brightnessCV * brightnessDepthKnob, -1.f, 1.f);
        float allShape = allShapeKnob + shapeCV * allShapeDepthKnob;
        float aPitch = static_cast<float>(octaveAKnob - 3) + coreACoarseKnob + coreAFineKnob + aVOctCV;
        float bPitch = static_cast<float>(octaveBKnob - 3) + coreBCoarseKnob + coreBFineKnob + bVOctCV;

        for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
            for (int r = 0; r < 4; ++r) {
                modMatrix[op].setRowSourceValue(r, opModCV[op][r] * 0.1f);
            }
            modMatrix[op].process();
        }

        for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
            opPitch[op] = opCoarseKnob[op] + opFineKnob[op];
            opPitch[op] += opPitchCV1[op] * opPitchCV1Knob[op];
            opPitch[op] += opPitchCV2[op] * opPitchCV2Knob[op];
            opPitch[op] += modMatrix[op].getDestinationValue(DexterRoutingMatrix::PITCH_DEST);
            int multiple = opMultipleKnob[op] +
                           static_cast<int>(modMatrix[op].getDestinationValue(DexterRoutingMatrix::RATIO_DEST));
            multiple = rack::math::clamp(multiple, 0, 26);

            pOpPitches[0] = opPitch[op] + bPitch;
            for (size_t i = 0; i < chordNotes.size(); ++i) {
                pOpPitches[i + 1] = opPitch[op] + aPitch + chordNotes[i];
            }

            opLowPitchVec[op] = _mm_loadu_ps(pOpPitches);
            opHighPitchVec[op] = _mm_loadu_ps(pOpPitches + 4);
            opLowFreqVec[op] = valley::_mm_pitch_freq_ps(opLowPitchVec[op]);
            opHighFreqVec[op] = valley::_mm_pitch_freq_ps(opHighPitchVec[op]);
            opLowFreqVec[op] = _mm_mul_ps(opLowFreqVec[op], _mm_set1_ps(multiples[multiple]));
            opHighFreqVec[op] = _mm_mul_ps(opHighFreqVec[op], _mm_set1_ps(multiples[multiple]));

            if (masterLFO > 0.f || opButtonLFO[op] > 0.f) {
                opLowFreqVec[op] = _mm_mul_ps(opLowFreqVec[op], _mm_set1_ps(0.01f));
                opHighFreqVec[op] = _mm_mul_ps(opHighFreqVec[op], _mm_set1_ps(0.01f));
            }
        }

        for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
            opWaveBank[op] = static_cast<int>(
                static_cast<float>(opWaveBankKnob[op]) +
                modMatrix[op].getDestinationValue(DexterRoutingMatrix::WAVE_BANK_DEST));
            opWaveBank[op] = rack::math::clamp(opWaveBank[op], 0, valley::rom::kNumDexterWavetables - 1);

            opWave[op] = opWaveKnob[op];
            opWave[op] += opWaveCV1[op] * (opWaveCV1Atten[op] * 0.1f);
            opWave[op] += opWaveCV2[op] * (opWaveCV2Atten[op] * 0.1f);
            opWave[op] += modMatrix[op].getDestinationValue(DexterRoutingMatrix::WAVE_POS_DEST);
            opWave[op] = rack::math::clamp(opWave[op], 0.f, 1.f);

            opShape[op] = opShapeKnob[op] + allShape;
            opShape[op] += opShapeCV1[op] * (opShapeCV1Atten[op] * 0.1f);
            opShape[op] += opShapeCV2[op] * (opShapeCV2Atten[op] * 0.1f);
            opShape[op] += modMatrix[op].getDestinationValue(DexterRoutingMatrix::SHAPE_DEST);
            opShape[op] = rack::math::clamp(opShape[op], -1.f, 1.f);

            opLevel[op] = opLevelKnob[op] + opLevelCV1[op] * (opLevelCV1Atten[op] * 0.1f);
            opLevel[op] += opLevelCV2[op] * (opLevelCV2Atten[op] * 0.1f);
            opLevel[op] += modMatrix[op].getDestinationValue(DexterRoutingMatrix::LEVEL_DEST);
            opLevel[op] = rack::math::clamp(opLevel[op], 0.f, 1.0f);
        }

        for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
            coreA.setFrequency(op, toFloat4(opLowFreqVec[op]));
            coreB.setFrequency(op, toFloat4(opHighFreqVec[op]));

            coreA.setWavebank(op, opWaveBank[op]);
            coreB.setWavebank(op, opWaveBank[op]);
            coreA.setWavePosition(op, opWave[op]);
            coreB.setWavePosition(op, opWave[op]);

            int sm = static_cast<int>(
                static_cast<float>(opMenuShapeMode[op]) +
                modMatrix[op].getDestinationValue(DexterRoutingMatrix::SHAPE_MODE_DEST));
            sm = rack::math::clamp(sm, 0, static_cast<int>(kNumShapeModes) - 1);
            opShapeMode[op] = static_cast<unsigned long>(sm);
            coreA.setShapeMode(op, static_cast<int>(opShapeMode[op]));
            coreB.setShapeMode(op, static_cast<int>(opShapeMode[op]));
            coreA.setShape(op, opShape[op]);
            coreB.setShape(op, opShape[op]);
            coreA.setPhaseModPostPhasorShaping(op, opPostShape[op]);
            coreB.setPhaseModPostPhasorShaping(op, opPostShape[op]);

            opPostShape[op] = (opButtonPostShape[op] +
                               modMatrix[op].getDestinationValue(DexterRoutingMatrix::POST_SHAPE_DEST)) > 0.5f;

            coreA.enableSync(op, opSync[op]);
            coreB.enableSync(op, opSync[op]);

            coreA.externalFM(op, modMatrix[op].getDestinationValue(DexterRoutingMatrix::EXT_FM_DEST));
            coreB.externalFM(op, modMatrix[op].getDestinationValue(DexterRoutingMatrix::EXT_FM_DEST));
            coreA.externalSync(op, modMatrix[op].getDestinationValue(DexterRoutingMatrix::EXT_SYNC_DEST));
            coreB.externalSync(op, modMatrix[op].getDestinationValue(DexterRoutingMatrix::EXT_SYNC_DEST));

            int syncM = static_cast<int>(
                static_cast<float>(opMenuSyncMode[op]) +
                modMatrix[op].getDestinationValue(DexterRoutingMatrix::SYNC_MODE_DEST));
            syncM = rack::math::clamp(syncM, 0, static_cast<int>(kNumSyncModes) - 1);
            opSyncMode[op] = static_cast<unsigned long>(syncM);
            coreA.setSyncMode(op, static_cast<int>(opSyncMode[op]));
            coreB.setSyncMode(op, static_cast<int>(opSyncMode[op]));

            bool modJackState = opModConnected[op][0] || opModConnected[op][1] ||
                                opModConnected[op][2] || opModConnected[op][3];
            coreA.enableSync(op, modJackState);
            coreB.enableSync(op, modJackState);

            opSync[op] = (opButtonSync[op] +
                          modMatrix[op].getDestinationValue(DexterRoutingMatrix::SYNC_ENABLE_DEST)) > 0.5f;
            coreA.enableIntSync(op, opSync[op]);
            coreB.enableIntSync(op, opSync[op]);

            opWeakSync[op] = (opButtonWeakSync[op] +
                              modMatrix[op].getDestinationValue(DexterRoutingMatrix::WEAK_SYNC_DEST)) > 0.f;
            coreA.enableWeakSync(op, opWeakSync[op]);
            coreB.enableWeakSync(op, opWeakSync[op]);

            coreA.setOpPreFade(op, opButtonPreFade[op] > 0.f);
            coreA.setLevel(op, opLevel[op]);
            coreB.setLevel(op, opLevel[op]);
        }

        auto round_int = [](double r) -> int {
            return static_cast<int>((r > 0.0) ? (r + 0.5) : (r - 0.5));
        };
        int algo = round_int(algoKnob + algoCV * algoDepthKnob *
                                            static_cast<float>(DexterCore::kNumAlgorithms - 1.f));
        algo = rack::math::clamp(algo, 0, static_cast<int>(DexterCore::kNumAlgorithms) - 1);
        coreA.setAlgorithm(algo);
        coreB.setAlgorithm(algo);

        float feedback = rack::math::clamp(feedbackKnob + feedbackCV * 0.025f * feedbackDepthKnob, 0.f, 0.25f);
        coreA.setFeedback(feedback);
        coreB.setFeedback(feedback);
        coreA.setBrightness(brightness);
        coreB.setBrightness(brightness);

        coreA.process();
        if (chordNotes.size() > 3) {
            coreB.process();
        }

        _mm_store_ps(pBOut, _mm_and_ps(fromFloat4(coreA.getBOutput()), bOutMaskVec));
        outB = pBOut[0];

        if (aRightConnected) {
            leftOutVec = _mm_add_ps(_mm_mul_ps(fromFloat4(coreA.getMainOutput()), lowLeftGainVec),
                                    _mm_mul_ps(fromFloat4(coreB.getMainOutput()), highLeftGainVec));
            rightOutVec = _mm_add_ps(_mm_mul_ps(fromFloat4(coreA.getMainOutput()), lowRightGainVec),
                                     _mm_mul_ps(fromFloat4(coreB.getMainOutput()), highRightGainVec));
            _mm_store_ps(pLeftOut, leftOutVec);
            _mm_store_ps(pRightOut, rightOutVec);
        } else {
            _mm_store_ps(pLeftOut, _mm_add_ps(_mm_and_ps(fromFloat4(coreA.getMainOutput()), lowChordMaskVec),
                                              _mm_and_ps(fromFloat4(coreB.getMainOutput()), highChordMaskVec)));
            _mm_store_ps(pRightOut, zerosVec);
        }

        if (indivBOutputs) {
            _mm_store_ps(pOP1, _mm_and_ps(fromFloat4(coreA.getOpOutput(0)), v0001));
            _mm_store_ps(pOP2, _mm_and_ps(fromFloat4(coreA.getOpOutput(1)), v0001));
            _mm_store_ps(pOP3, _mm_and_ps(fromFloat4(coreA.getOpOutput(2)), v0001));
            _mm_store_ps(pOP4, _mm_and_ps(fromFloat4(coreA.getOpOutput(3)), v0001));
        } else {
            _mm_store_ps(pOP1, _mm_add_ps(_mm_and_ps(fromFloat4(coreA.getOpOutput(0)), lowChordMaskVec),
                                          _mm_and_ps(fromFloat4(coreB.getOpOutput(0)), highChordMaskVec)));
            _mm_store_ps(pOP2, _mm_add_ps(_mm_and_ps(fromFloat4(coreA.getOpOutput(1)), lowChordMaskVec),
                                          _mm_and_ps(fromFloat4(coreB.getOpOutput(1)), highChordMaskVec)));
            _mm_store_ps(pOP3, _mm_add_ps(_mm_and_ps(fromFloat4(coreA.getOpOutput(2)), lowChordMaskVec),
                                          _mm_and_ps(fromFloat4(coreB.getOpOutput(2)), highChordMaskVec)));
            _mm_store_ps(pOP4, _mm_add_ps(_mm_and_ps(fromFloat4(coreA.getOpOutput(3)), lowChordMaskVec),
                                          _mm_and_ps(fromFloat4(coreB.getOpOutput(3)), highChordMaskVec)));
        }

        outALeft = 0.f;
        outARight = 0.f;
        outOp[0] = outOp[1] = outOp[2] = outOp[3] = 0.f;
        for (int i = 0; i < 4; ++i) {
            outALeft += pLeftOut[i];
            outARight += pRightOut[i];
            outOp[0] += pOP1[i];
            outOp[1] += pOP2[i];
            outOp[2] += pOP3[i];
            outOp[3] += pOP4[i];
        }
        const float chordGain = outputLevels[chordIdx];
        outALeft *= chordGain;
        outARight *= chordGain;
        outOp[0] *= chordGain;
        outOp[1] *= chordGain;
        outOp[2] *= chordGain;
        outOp[3] *= chordGain;
    }

    void appendOutputs(std::vector<float>& dst) const {
        dst.push_back(outALeft);
        dst.push_back(outARight);
        dst.push_back(outOp[0]);
        dst.push_back(outOp[1]);
        dst.push_back(outOp[2]);
        dst.push_back(outOp[3]);
        dst.push_back(outB);
    }
};

TEST_CASE("Golden Engine: Dexter full signal chain") {
    std::vector<float> out;
    out.reserve(6000);

    HeapZeroInitBox<DexterSignalChain> dex(44100.0f);
    dex->opMultipleKnob[0] = 3; // 1x
    dex->opMultipleKnob[1] = 4; // 2x
    dex->opMultipleKnob[2] = 5; // 3x
    dex->opMultipleKnob[3] = 7; // 5x
    dex->opLevelKnob[0] = 0.9f;
    dex->opLevelKnob[1] = 0.65f;
    dex->opLevelKnob[2] = 0.50f;
    dex->opLevelKnob[3] = 0.45f;
    dex->opWaveBankKnob[0] = 1;
    dex->opWaveBankKnob[1] = 4;
    dex->opWaveBankKnob[2] = 10;
    dex->opWaveBankKnob[3] = 17;
    dex->opWaveKnob[0] = 0.25f;
    dex->opWaveKnob[1] = 0.50f;
    dex->opWaveKnob[2] = 0.70f;
    dex->opWaveKnob[3] = 0.35f;
    dex->algoKnob = 12.f; // Separate A & B output algorithm
    dex->feedbackKnob = 0.12f;
    dex->brightnessKnob = 0.15f;
    dex->aVOctCV = 0.25f;
    dex->bVOctCV = -0.75f;
    dex->octaveAKnob = 3;
    dex->octaveBKnob = 2;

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
        dex->chordKnob = testChords[c];
        dex->invertKnob = testInverts[c];
        dex->buttonFullInversion = (c & 1u) ? 1 : 0;
        dex->detuneKnob = 0.12f * static_cast<float>(c);
        dex->aRightConnected = (c != 2); // Exercise mono sum on triad, stereo pan on others
        dex->indivBOutputs = (c == 4) ? 1ul : 0ul;
        dex->opButtonPreFade[1] = (c & 1u) ? 1.f : 0.f;

        for (int s = 0; s < 48; ++s) {
            dex->step();
            if ((s % 8) == 7) {
                dex->appendOutputs(out);
            }
        }
    }

    // Scenario 2: ModMatrix routing across all 13 destinations + sync + LFO + reset + 48 kHz
    dex->setSampleRate(48000.0f);
    dex->aRightConnected = true;
    dex->indivBOutputs = 0;
    dex->chordKnob = CHORD_MAJOR_7TH;
    dex->invertKnob = 12;
    dex->detuneKnob = 0.25f;
    dex->algoKnob = 4.f;
    dex->opSyncSource = DexterCore::NEIGHBOUR_SYNC_SOURCE;

    // Assign 13 destinations across the 4 operators x 4 mod slots
    dex->opModAssign[0][0] = DexterRoutingMatrix::PITCH_DEST;
    dex->opModAssign[0][1] = DexterRoutingMatrix::RATIO_DEST;
    dex->opModAssign[0][2] = DexterRoutingMatrix::WAVE_POS_DEST;
    dex->opModAssign[0][3] = DexterRoutingMatrix::WAVE_BANK_DEST;

    dex->opModAssign[1][0] = DexterRoutingMatrix::SHAPE_DEST;
    dex->opModAssign[1][1] = DexterRoutingMatrix::LEVEL_DEST;
    dex->opModAssign[1][2] = DexterRoutingMatrix::EXT_FM_DEST;
    dex->opModAssign[1][3] = DexterRoutingMatrix::EXT_SYNC_DEST;

    dex->opModAssign[2][0] = DexterRoutingMatrix::SHAPE_MODE_DEST;
    dex->opModAssign[2][1] = DexterRoutingMatrix::POST_SHAPE_DEST;
    dex->opModAssign[2][2] = DexterRoutingMatrix::SYNC_MODE_DEST;
    dex->opModAssign[2][3] = DexterRoutingMatrix::SYNC_ENABLE_DEST;

    dex->opModAssign[3][0] = DexterRoutingMatrix::WEAK_SYNC_DEST;
    dex->opModAssign[3][1] = DexterRoutingMatrix::PITCH_DEST;
    dex->opModAssign[3][2] = DexterRoutingMatrix::WAVE_POS_DEST;
    dex->opModAssign[3][3] = DexterRoutingMatrix::LEVEL_DEST;

    for (size_t op = 0; op < 4; ++op) {
        for (int r = 0; r < 4; ++r) {
            dex->opModConnected[op][r] = true;
            dex->opModDepth[op][r] = 0.35f;
            dex->opModCV[op][r] = 2.5f;
        }
    }
    dex->opButtonLFO[3] = 1.f;

    for (int s = 0; s < 80; ++s) {
        dex->opModCV[1][2] = 3.0f * std::sin(0.2f * static_cast<float>(s)); // EXT_FM
        dex->opModCV[1][3] = (s == 24 || s == 25) ? 5.0f : 0.0f;           // EXT_SYNC
        dex->resetPhaseButton = (s == 50) ? 1.0f : 0.0f;
        dex->masterLFO = (s >= 64) ? 1.0f : 0.0f;
        dex->step();
        if ((s % 5) == 4 || s == 50 || s == 51) {
            dex->appendOutputs(out);
        }
    }

    valley::test::checkGolden(goldenPath("engine_dexter.bin"), out, 0.0f);
}

// ============================================================================
// 3. VecAmalgam (unmodified src/Amalgam/VecAmalgam.{hpp,cpp})
//    Covers all 13 deterministic modes at 0 ULP across distinct 4-lane inputs,
//    downsampling rates (paramB), and sample rates, plus thorough bounds /
//    finiteness / bitwise-invariant verification of the 4 stochastic modes
//    (without relying on uninitialized c32Vec in bitHack at line 222).
// ============================================================================

constexpr std::array<int, 13> kDeterministicAmalgamModes = {
    VecAmalgam::RING_MOD_1_MODE,
    VecAmalgam::RING_MOD_2_MODE,
    VecAmalgam::RING_MOD_3_MODE,
    VecAmalgam::DIODE_RING_MOD_MODE,
    VecAmalgam::MIN_MAX_MODE,
    VecAmalgam::SIGN_SWITCH_1_MODE,
    VecAmalgam::SIGN_SWITCH_2_MODE,
    VecAmalgam::X_FADE_MODE,
    VecAmalgam::ALPHA_PWM_MODE,
    VecAmalgam::BIT_AND_MODE,
    VecAmalgam::BIT_XOR_MODE,
    VecAmalgam::BIT_INTERLEAVE_MODE,
    VecAmalgam::BIT_INTERLEAVE_FLOAT_MODE,
};

TEST_CASE("Golden Engine: VecAmalgam deterministic + stochastic modes") {
    std::vector<float> out;
    out.reserve(6000);

    const std::array<std::pair<float, float>, 4> paramPairs = {{
        {0.0f, 0.0f},
        {0.30f, 0.25f},
        {0.68f, 0.60f},
        {0.95f, 0.88f},
    }};

    for (int mode : kDeterministicAmalgamModes) {
        for (float sr : {44100.0f, 48000.0f}) {
            HeapZeroInitBox<VecAmalgam> va;
            va->setSampleRate(sr);
            va->setMode(mode);

            for (const auto& pp : paramPairs) {
                for (int s = 0; s < 24; ++s) {
                    const float t = static_cast<float>(s);
                    // Keep |x|, |y| <= 0.88f so BIT_AND/BIT_XOR/BIT_INTERLEAVE
                    // int32 conversions (x * 0x7FFFFFFF) are strictly in-range on
                    // SSE2, ARM NEON, and Scalar UBSan.
                    const __m128 x = makeF4(
                        0.85f * std::sin(0.23f * t + 0.1f),
                        -0.78f * std::cos(0.31f * t + 0.4f),
                        0.64f * std::sin(0.47f * t - 0.7f),
                        -0.88f * std::sin(0.19f * t + 1.2f));
                    const __m128 y = makeF4(
                        0.76f * std::cos(0.37f * t - 0.2f),
                        0.82f * std::sin(0.29f * t + 0.9f),
                        -0.71f * std::cos(0.41f * t + 0.3f),
                        0.69f * std::sin(0.53f * t - 0.5f));
                    const __m128 z = fromFloat4(va->process(toFloat4(x), toFloat4(y), pp.first, pp.second));
                    if ((s % 4) == 3 || s == 0) {
                        appendF4(out, z);
                    }
                }
            }
        }
    }

    // Mode clamping check (-5 -> 0, 999 -> NUM_MODES - 1; test -5 against RING_MOD_1_MODE)
    {
        HeapZeroInitBox<VecAmalgam> vaClamp;
        vaClamp->setSampleRate(44100.0f);
        vaClamp->setMode(-5);
        for (int s = 0; s < 8; ++s) {
            const float t = static_cast<float>(s);
            appendF4(out, fromFloat4(vaClamp->process(toFloat4(makeF4(0.3f + 0.05f * t, -0.4f, 0.7f, -0.2f)),
                                                      toFloat4(makeF4(-0.5f, 0.6f, -0.3f, 0.8f)),
                                                      0.4f, 0.2f)));
        }
    }

    valley::test::checkGolden(goldenPath("engine_vec_amalgam.bin"), out, 0.0f);

    // Stochastic modes verification (no reliance on std::time seed or uninitialized c32Vec)
    // 1) FLIP_FLOP_MODE: every lane output must equal either x[lane] or y[lane], and flip state
    {
        HeapZeroInitBox<VecAmalgam> va;
        va->setSampleRate(44100.0f);
        va->setMode(VecAmalgam::FLIP_FLOP_MODE);
        int pickedX = 0;
        int pickedY = 0;
        for (int s = 0; s < 256; ++s) {
            const float ph = static_cast<float>(s);
            const float xv[4] = {
                std::sin(0.45f * ph),
                std::sin(0.55f * ph + 0.5f),
                std::sin(0.65f * ph + 1.0f),
                std::sin(0.75f * ph + 1.5f),
            };
            const float yv[4] = {
                std::cos(0.38f * ph) * 0.7f,
                std::cos(0.48f * ph + 0.3f) * 0.7f,
                std::cos(0.58f * ph + 0.8f) * 0.7f,
                std::cos(0.68f * ph + 1.2f) * 0.7f,
            };
            float zv[4] = {};
            unpackF4(fromFloat4(va->process(toFloat4(makeF4(xv[0], xv[1], xv[2], xv[3])),
                                            toFloat4(makeF4(yv[0], yv[1], yv[2], yv[3])),
                                            0.5f, 0.0f)),
                     zv);
            for (int lane = 0; lane < 4; ++lane) {
                REQUIRE(std::isfinite(zv[lane]));
                const bool isX = (valley::test::detail::floatToBits(zv[lane]) ==
                                  valley::test::detail::floatToBits(xv[lane]));
                const bool isY = (valley::test::detail::floatToBits(zv[lane]) ==
                                  valley::test::detail::floatToBits(yv[lane]));
                CHECK((isX || isY));
                pickedX += isX ? 1 : 0;
                pickedY += isY ? 1 : 0;
            }
        }
        CHECK(pickedX > 0);
        CHECK(pickedY > 0);
    }

    // 2) BIT_AND_FLOAT_MODE: stochastic jitter mask ANDed with (xDS & yDS);
    //    verify finiteness, exact bitwise subset invariant (zBits & ~xyAndBits) == 0
    //    when paramB == 0 (no downsampling hold), and non-degeneracy.
    {
        HeapZeroInitBox<VecAmalgam> va;
        va->setSampleRate(44100.0f);
        va->setMode(VecAmalgam::BIT_AND_FLOAT_MODE);
        int nonZeroCount = 0;
        int maskedDiffCount = 0;
        for (int s = 0; s < 128; ++s) {
            const float t = static_cast<float>(s) + 1.0f;
            const __m128 x = makeF4(0.75f * std::sin(0.21f * t), -0.63f * std::cos(0.33f * t),
                                    0.52f * std::sin(0.41f * t), -0.84f * std::cos(0.17f * t));
            const __m128 y = makeF4(0.68f * std::sin(0.19f * t), -0.71f * std::cos(0.27f * t),
                                    0.59f * std::sin(0.39f * t), -0.77f * std::cos(0.23f * t));
            // paramB = 0.0f -> updateRate = 1.0f -> stepSize = 1.0f -> sampleVec high every tick
            const __m128 z = fromFloat4(va->process(toFloat4(x), toFloat4(y), 0.7f, 0.0f));
            const __m128 xyRef = _mm_and_ps(x, y);
            float zv[4] = {}, refv[4] = {};
            unpackF4(z, zv);
            unpackF4(xyRef, refv);
            for (int lane = 0; lane < 4; ++lane) {
                REQUIRE(std::isfinite(zv[lane]));
                const uint32_t zb = valley::test::detail::floatToBits(zv[lane]);
                const uint32_t rb = valley::test::detail::floatToBits(refv[lane]);
                CHECK((zb & ~rb) == 0u);
                if (zb != 0u) {
                    ++nonZeroCount;
                }
                if (zb != rb) {
                    ++maskedDiffCount;
                }
            }
        }
        CHECK(nonZeroCount > 0);
        CHECK(maskedDiffCount > 0);
    }

    // 3) BIT_HACK_FLOAT_MODE & BIT_HACK_MODE: verify finiteness & valid bounds
    //    without relying on uninitialized stack c32Vec in VecAmalgam::bitHack.
    {
        HeapZeroInitBox<VecAmalgam> vaFloat;
        vaFloat->setSampleRate(44100.0f);
        vaFloat->setMode(VecAmalgam::BIT_HACK_FLOAT_MODE);
        int nonZeroFloat = 0;
        for (int s = 0; s < 128; ++s) {
            const float t = static_cast<float>(s);
            // |x|, |y| < 2.0f guarantees IEEE-754 exponent MSB (bit 30) == 0,
            // so OR/AND/ANDNOT across history never produces NaN/Inf.
            const __m128 x = makeF4(0.8f * std::sin(0.3f * t), -0.7f * std::cos(0.2f * t),
                                    0.6f * std::sin(0.5f * t), -0.5f * std::cos(0.4f * t));
            const __m128 y = makeF4(0.7f * std::cos(0.25f * t), -0.6f * std::sin(0.35f * t),
                                    0.5f * std::cos(0.45f * t), -0.8f * std::sin(0.15f * t));
            float zv[4] = {};
            unpackF4(fromFloat4(vaFloat->process(toFloat4(x), toFloat4(y), 0.5f, 0.3f)), zv);
            for (int lane = 0; lane < 4; ++lane) {
                REQUIRE(std::isfinite(zv[lane]));
                CHECK(std::fabs(zv[lane]) < 2.0f);
                if (zv[lane] != 0.0f) {
                    ++nonZeroFloat;
                }
            }
        }
        CHECK(nonZeroFloat > 0);

        HeapZeroInitBox<VecAmalgam> vaInt;
        vaInt->setSampleRate(44100.0f);
        vaInt->setMode(VecAmalgam::BIT_HACK_MODE);
        for (int s = 0; s < 64; ++s) {
            const float t = static_cast<float>(s);
            const __m128 x = makeF4(0.6f * std::sin(0.3f * t), -0.5f, 0.4f, -0.7f);
            const __m128 y = makeF4(0.5f, -0.6f * std::cos(0.2f * t), 0.3f, -0.4f);
            float zv[4] = {};
            unpackF4(fromFloat4(vaInt->process(toFloat4(x), toFloat4(y), 0.5f, 0.25f)), zv);
            for (int lane = 0; lane < 4; ++lane) {
                // Any int32 / 0x7FFFFFFF is guaranteed finite in [-1.0001f, 1.0001f]
                // regardless of uninitialized c32Vec bits.
                REQUIRE(std::isfinite(zv[lane]));
                CHECK(zv[lane] >= -1.001f);
                CHECK(zv[lane] <= 1.001f);
            }
        }
    }
}

// ============================================================================
// 4. Amalgam Signal Chain (mirrors unmodified src/Amalgam/Amalgam.{hpp,cpp})
//    Covers all 12 outputs, all 13 deterministic modes, DC blocking HPFs
//    (AC vs DC coupled), input drive & output tanh saturation, stereo/mono
//    normalling, pulse x1/x2 window comparators, and AND/XOR logic outputs.
// ============================================================================

struct AmalgamSignalChain {
    __m128 zerosVec, fivesVec, halfsVec;
    __m128 xVec, yVec, zVec, xyAndVec, xyXorVec, zPls1MaskVec, zPls1Vec, zPls2Vec;

    VecAmalgam vecAmalgam;
    VecOnePoleHPFilter xyAndDCFilter, xyXorDCFilter;
    VecOnePoleHPFilter zOutDCFilter, zPls1DCFilter, zPls2DCFilter;
    OnePoleHPFilter zAndDCFilter, zXorDCFilter;

    // Params & CVs
    float xGainParam = 1.f, yGainParam = 1.f;
    float aParam = 0.f, bParam = 0.f;
    float typeParam = 0.f;
    float typeCV1 = 0.f, typeCV2 = 0.f, typeCV1Param = 0.f, typeCV2Param = 0.f;
    float xGainCV = 0.f, yGainCV = 0.f, xGainCVParam = 0.f, yGainCVParam = 0.f;
    float paramACV1 = 0.f, paramACV2 = 0.f, paramACV1Param = 0.f, paramACV2Param = 0.f;
    float paramBCV1 = 0.f, paramBCV2 = 0.f, paramBCV1Param = 0.f, paramBCV2Param = 0.f;
    float dcCoupleParam = 0.f;

    float xLeft = 0.f, xRight = 0.f, yLeft = 0.f, yRight = 0.f;
    bool xLeftConn = true, xRightConn = true, yLeftConn = true, yRightConn = true;

    // 12 outputs matching Amalgam::OutputIds order
    float outputs[12] = {};

    explicit AmalgamSignalChain(float sampleRate = 44100.f) {
        zerosVec = _mm_set1_ps(0.f);
        fivesVec = _mm_set1_ps(5.f);
        halfsVec = _mm_set1_ps(0.5f);
        xVec = yVec = zVec = xyAndVec = xyXorVec = zerosVec;

        vecAmalgam.setSampleRate(sampleRate);
        xyAndDCFilter.setSampleRate(sampleRate);
        xyXorDCFilter.setSampleRate(sampleRate);
        zOutDCFilter.setSampleRate(sampleRate);
        zPls1DCFilter.setSampleRate(sampleRate);
        zPls2DCFilter.setSampleRate(sampleRate);
        zAndDCFilter.setSampleRate(sampleRate);
        zXorDCFilter.setSampleRate(sampleRate);
        xyAndDCFilter.setCutoffFreq(1.f);
        xyXorDCFilter.setCutoffFreq(1.f);
        zOutDCFilter.setCutoffFreq(1.f);
        zPls1DCFilter.setCutoffFreq(1.f);
        zPls2DCFilter.setCutoffFreq(1.f);
        zAndDCFilter.setCutoffFreq(1.f);
        zXorDCFilter.setCutoffFreq(1.f);
    }

    void onSampleRateChange(float newSampleRate) {
        vecAmalgam.setSampleRate(newSampleRate);
        xyAndDCFilter.setSampleRate(newSampleRate);
        xyXorDCFilter.setSampleRate(newSampleRate);
        zOutDCFilter.setSampleRate(newSampleRate);
        zPls1DCFilter.setSampleRate(newSampleRate);
        zPls2DCFilter.setSampleRate(newSampleRate);
    }

    void process() {
        float amalgamType = typeCV1 * typeCV1Param + typeCV2 * typeCV2Param;
        amalgamType = rack::math::rescale(amalgamType, 0.f, 10.f, 0.f, static_cast<float>(VecAmalgam::NUM_MODES));
        amalgamType += typeParam;
        int iAmalgamType = static_cast<int>(
            rack::math::clamp(amalgamType, 0.f, static_cast<float>(VecAmalgam::NUM_MODES - 1)));
        vecAmalgam.setMode(iAmalgamType);

        float paramA = aParam + paramACV1 * 0.1f * paramACV1Param + paramACV2 * 0.1f * paramACV2Param;
        paramA = rack::math::clamp(paramA, 0.f, 1.f);

        float paramB = bParam + paramBCV1 * 0.1f * paramBCV1Param + paramBCV2 * 0.1f * paramBCV2Param;
        paramB = rack::math::clamp(paramB, 0.f, 1.f);

        bool dcCoupled = dcCoupleParam > 0.5f;
        xyAndDCFilter.setBypass(dcCoupled);
        xyXorDCFilter.setBypass(dcCoupled);
        zOutDCFilter.setBypass(dcCoupled);
        zPls1DCFilter.setBypass(dcCoupled);
        zPls2DCFilter.setBypass(dcCoupled);

        float xIn[2] = {xLeft, xRight};
        float yIn[2] = {yLeft, yRight};
        if (xLeftConn && !xRightConn) {
            xIn[1] = xIn[0];
        } else if (!xLeftConn && xRightConn) {
            xIn[0] = xIn[1];
        }
        if (yLeftConn && !yRightConn) {
            yIn[1] = yIn[0];
        } else if (!yLeftConn && yRightConn) {
            yIn[0] = yIn[1];
        }

        float xGain = rack::math::clamp(xGainCV * xGainCVParam * 0.4f + xGainParam, 0.f, 4.f);
        float yGain = rack::math::clamp(static_cast<float>(yGainCV * yGainCVParam * 0.4) + yGainParam, 0.f, 4.f);

        xVec = _mm_set_ps(xIn[0], xIn[0], xIn[1], xIn[1]);
        yVec = _mm_set_ps(yIn[0], yIn[0], yIn[1], yIn[1]);
        xVec = _mm_mul_ps(xVec, _mm_set1_ps(0.15f));
        yVec = _mm_mul_ps(yVec, _mm_set1_ps(0.15f));
        xVec = _mm_mul_ps(fromFloat4(vecDriveSignal(toFloat4(xVec), valley::simd::Float4(xGain))), _mm_set1_ps(1.333333f));
        yVec = _mm_mul_ps(fromFloat4(vecDriveSignal(toFloat4(yVec), valley::simd::Float4(yGain))), _mm_set1_ps(1.333333f));

        xyAndVec = _mm_switch_ps(zerosVec, fivesVec,
                                 _mm_and_ps(_mm_cmpgt_ps(xVec, zerosVec), _mm_cmpgt_ps(yVec, zerosVec)));
        xyXorVec = _mm_switch_ps(zerosVec, fivesVec,
                                 _mm_xor_ps(_mm_cmpgt_ps(xVec, zerosVec), _mm_cmpgt_ps(yVec, zerosVec)));
        xyAndVec = fromFloat4(xyAndDCFilter.process(toFloat4(xyAndVec)));
        xyXorVec = fromFloat4(xyXorDCFilter.process(toFloat4(xyXorVec)));

        zVec = fromFloat4(vecAmalgam.process(toFloat4(xVec), toFloat4(yVec), paramA, paramB));

        zPls1MaskVec = _mm_cmpgt_ps(zVec, zerosVec);
        zPls1Vec = _mm_and_ps(fivesVec,
                              _mm_and_ps(_mm_cmpgt_ps(zVec, zerosVec), _mm_cmple_ps(zVec, halfsVec)));
        zPls2Vec = _mm_and_ps(
            fivesVec,
            _mm_or_ps(_mm_and_ps(_mm_cmpgt_ps(zVec, zerosVec), _mm_cmple_ps(zVec, _mm_set1_ps(0.25f))),
                      _mm_and_ps(_mm_cmpgt_ps(zVec, halfsVec), _mm_cmple_ps(zVec, _mm_set1_ps(0.99f)))));

        zPls1Vec = fromFloat4(zPls1DCFilter.process(toFloat4(zPls1Vec)));
        zPls2Vec = fromFloat4(zPls2DCFilter.process(toFloat4(zPls2Vec)));

        float zOut[4] = {}, zPls1[4] = {}, zPls2[4] = {}, andOut[4] = {}, xorOut[4] = {};
        _mm_storeu_ps(zOut, zVec);
        _mm_storeu_ps(zPls1, zPls1Vec);
        _mm_storeu_ps(zPls2, zPls2Vec);
        _mm_storeu_ps(andOut, xyAndVec);
        _mm_storeu_ps(xorOut, xyXorVec);

        float zAnd = ((zOut[0] > 0.f) & (zOut[2] > 0.f)) ? 5.f : 0.f;
        float zXor = ((zOut[0] > 0.f) ^ (zOut[2] > 0.f)) ? 5.f : 0.f;
        zAndDCFilter.input = zAnd;
        zXorDCFilter.input = zXor;
        zAndDCFilter.process();
        zXorDCFilter.process();
        zAnd = dcCoupled ? zAnd : static_cast<float>(zAndDCFilter.output);
        zXor = dcCoupled ? zXor : static_cast<float>(zXorDCFilter.output);

        zVec = fromFloat4(zOutDCFilter.process(toFloat4(zVec)));
        _mm_storeu_ps(zOut, zVec);

        outputs[0]  = andOut[2];                                // X_Y_LEFT_AND_OUTPUT
        outputs[1]  = xorOut[2];                                // X_Y_LEFT_XOR_OUTPUT
        outputs[2]  = andOut[0];                                // X_Y_RIGHT_AND_OUTPUT
        outputs[3]  = xorOut[0];                                // X_Y_RIGHT_XOR_OUTPUT
        outputs[4]  = tanhDriveSignal(zOut[0], 0.66f) * 5.5f;   // Z_LEFT_OUTPUT
        outputs[5]  = tanhDriveSignal(zOut[2], 0.66f) * 5.5f;   // Z_RIGHT_OUTPUT
        outputs[6]  = zAnd;                                     // Z_AND_OUTPUT
        outputs[7]  = zXor;                                     // Z_XOR_OUTPUT
        outputs[8]  = zPls1[2];                                 // Z_LEFT_PULSE_1_OUTPUT
        outputs[9]  = zPls1[0];                                 // Z_RIGHT_PULSE_1_OUTPUT
        outputs[10] = zPls2[2];                                 // Z_LEFT_PULSE_2_OUTPUT
        outputs[11] = zPls2[0];                                 // Z_RIGHT_PULSE_2_OUTPUT
    }

    void appendOutputs(std::vector<float>& dst) const {
        for (float v : outputs) {
            dst.push_back(v);
        }
    }
};

TEST_CASE("Golden Engine: Amalgam full signal chain") {
    std::vector<float> out;
    out.reserve(8000);

    HeapZeroInitBox<AmalgamSignalChain> am(44100.0f);

    for (size_t idx = 0; idx < kDeterministicAmalgamModes.size(); ++idx) {
        const int mode = kDeterministicAmalgamModes[idx];
        const bool isIntBitMode = (mode == VecAmalgam::BIT_AND_MODE ||
                                   mode == VecAmalgam::BIT_XOR_MODE ||
                                   mode == VecAmalgam::BIT_INTERLEAVE_MODE);

        am->typeParam = static_cast<float>(mode);
        am->aParam = 0.2f + 0.05f * static_cast<float>(idx % 12);
        am->bParam = 0.15f + 0.06f * static_cast<float>((idx * 3) % 10);
        am->dcCoupleParam = (idx & 1u) ? 1.0f : 0.0f;

        // Keep |xVec|, |yVec| < 0.95f on int32 bit modes so xDSVec * 0x7FFFFFFF stays in int32 range;
        // exercise hot input drive saturation (xGain up to 3.8f, +-8V) on float/ring/shaping modes.
        am->xGainParam = isIntBitMode ? 1.0f : (1.2f + 0.35f * static_cast<float>(idx % 7));
        am->yGainParam = isIntBitMode ? 0.95f : (1.0f + 0.40f * static_cast<float>((idx + 2) % 7));
        const float voltScale = isIntBitMode ? 4.2f : 8.0f;

        am->xLeftConn = true;
        am->xRightConn = (idx != 3); // Test mono-left normalling on idx == 3
        am->yLeftConn = (idx != 5);  // Test mono-right normalling on idx == 5
        am->yRightConn = true;

        am->paramACV1 = 2.5f;
        am->paramACV1Param = 0.25f;
        am->paramBCV2 = -2.0f;
        am->paramBCV2Param = 0.2f;

        for (int s = 0; s < 32; ++s) {
            const float t = static_cast<float>(s);
            am->xLeft  = voltScale * std::sin(0.24f * t + 0.1f);
            am->xRight = voltScale * std::cos(0.31f * t - 0.4f);
            am->yLeft  = voltScale * std::sin(0.39f * t + 0.7f);
            am->yRight = voltScale * std::cos(0.18f * t + 1.1f);
            am->process();
            if ((s % 8) == 7 || s == 0) {
                am->appendOutputs(out);
            }
        }
    }

    // CV-modulated type selection & gain CV at 48 kHz
    am->onSampleRateChange(48000.0f);
    am->xLeftConn = am->xRightConn = am->yLeftConn = am->yRightConn = true;
    am->typeParam = 1.0f;
    am->typeCV1 = 2.0f;
    am->typeCV1Param = 0.5f; // -> rescale(1.0, 0, 10, 0, 17) = 1.7 + 1.0 = 2.7 -> mode 2 (RING_MOD_3)
    am->xGainParam = 1.5f;
    am->xGainCV = 3.0f;
    am->xGainCVParam = 0.5f;
    am->dcCoupleParam = 0.0f;
    for (int s = 0; s < 32; ++s) {
        const float t = static_cast<float>(s);
        am->xLeft = 6.0f * std::sin(0.2f * t);
        am->xRight = -5.5f * std::cos(0.27f * t);
        am->yLeft = 4.8f * std::cos(0.35f * t);
        am->yRight = 5.2f * std::sin(0.43f * t);
        am->process();
        if ((s % 4) == 3) {
            am->appendOutputs(out);
        }
    }

    valley::test::checkGolden(goldenPath("engine_amalgam.bin"), out, 0.0f);
}

// ============================================================================
// 5. Plateau Signal Chain (mirrors unmodified src/Plateau/Plateau.{hpp,cpp})
//    Covers Dattorro(192000, 16, 4.0f) + freeze momentary & toggle + clear
//    LinearEnvelope fadeOut -> reverb.clear() -> fadeIn + dry/wet + pre-delay
//    (normal/low CV sens) + tuned/untuned size + input sensitivity (0/-18 dB)
//    + output hard clamp vs tanhDriveSignal saturation + mono normalling.
// ============================================================================

struct PlateauSignalChain {
    static constexpr float preDelayNormSens = 0.1f;
    static constexpr float preDelayLowSens = 0.05f;
    static constexpr float sizeMin = 0.0025f;
    static constexpr float sizeMax = 4.0f;
    static constexpr float decayMax = 0.9999f;
    static constexpr float modSpeedMin = 0.f;
    static constexpr float modSpeedMax = 1.f;
    static constexpr float modDepthMin = 0.f;
    static constexpr float modDepthMax = 16.f;
    static constexpr float modShapeMin = 0.001f;
    static constexpr float modShapeMax = 0.999f;
    static constexpr float minus20dBGain = 0.1f;
    static constexpr float minus18dBGain = 0.12589254f;
    static constexpr float zerodBGain = 1.f;
    static constexpr float saturatorPreGain = 0.111f;
    static constexpr float saturatorDrive = 0.95f;
    static constexpr float saturatorPostGain = 9.999f;

    Dattorro reverb;
    LinearEnvelope envelope;

    // Parameters & CVs (defaults matching Plateau::Plateau())
    float dryParam = 1.f, dryCV = 0.f, dryCVParam = 0.f;
    float wetParam = 0.5f, wetCV = 0.f, wetCVParam = 0.f;
    float preDelayParam = 0.f, preDelayCV = 0.f;
    float inputLowDampParam = 10.f, inputLowDampCV = 0.f, inputLowDampCVParam = 0.f;
    float inputHighDampParam = 10.f, inputHighDampCV = 0.f, inputHighDampCVParam = 0.f;
    float sizeParam = 0.5f, sizeCV = 0.f, sizeCVParam = 0.f;
    float diffusionParam = 10.f, diffusionCV = 0.f, diffusionCVParam = 0.f;
    float decayParam = 0.54995f, decayCV = 0.f, decayCVParam = 0.f;
    float reverbLowDampParam = 10.f, reverbLowDampCV = 0.f, reverbLowDampCVParam = 0.f;
    float reverbHighDampParam = 10.f, reverbHighDampCV = 0.f, reverbHighDampCVParam = 0.f;
    float modSpeedParam = 0.f, modSpeedCV = 0.f, modSpeedCVParam = 0.f;
    float modDepthParam = 0.5f, modDepthCV = 0.f, modDepthCVParam = 0.f;
    float modShapeParam = 0.5f, modShapeCV = 0.f, modShapeCVParam = 0.f;

    float freezeParam = 0.f, freezeCV = 0.f;
    float freezeToggleParam = 0.f;
    float clearParam = 0.f, clearCV = 0.f;
    float tunedModeParam = 0.f;
    float diffuseInputParam = 1.f;

    int preDelayCVSensState = 0;
    int inputSensitivityState = 0;
    bool softDriveOutput = false;

    float leftInJack = 0.f, rightInJack = 0.f;
    bool leftConnected = true, rightConnected = true;

    // Internal state matching Plateau
    bool freezeButtonState = false;
    bool freezeToggle = false;
    bool freeze = false;
    bool frozen = false;
    bool clear = false;
    bool cleared = true;
    bool fadeOut = false;
    bool fadeIn = false;

    float outLeft = 0.f;
    float outRight = 0.f;

    explicit PlateauSignalChain(float sampleRate = 44100.f)
        : reverb(192000, 16, sizeMax) {
        reverb.setSampleRate(sampleRate);
        envelope.setSampleRate(sampleRate);
        envelope.setTime(0.004f);
        envelope.currentValue = 1.f;
    }

    void onSampleRateChange(float sampleRate) {
        reverb.setSampleRate(sampleRate);
        envelope.setSampleRate(sampleRate);
    }

    void process() {
        freezeToggle = freezeToggleParam > 0.f;
        int tuned = tunedModeParam > 0.5f ? 1 : 0;
        int diffuseInput = static_cast<int>(diffuseInputParam);

        if ((freezeParam > 0.5f || freezeCV > 0.5f) && !freezeButtonState) {
            freeze = freezeToggle ? !freeze : true;
            freezeButtonState = true;
        } else if (freezeParam <= 0.5f && freezeCV <= 0.5f && freezeButtonState) {
            freeze = freezeToggle ? freeze : false;
            freezeButtonState = false;
        }

        if (freeze && !frozen) {
            frozen = true;
            reverb.freeze(frozen);
        } else if (!freeze && frozen) {
            frozen = false;
            reverb.freeze(frozen);
        }

        if ((clearParam > 0.5f || clearCV > 0.5f) && !clear && cleared) {
            cleared = false;
            clear = true;
        } else if ((clearParam <= 0.5f && clearCV <= 0.5f) && cleared) {
            clear = false;
        }

        if (clear) {
            if (!cleared && !fadeOut && !fadeIn) {
                fadeOut = true;
                envelope.setStartEndPoints(1.f, 0.f);
                envelope.trigger();
            }
            if (fadeOut && envelope.justFinished) {
                reverb.clear();
                fadeOut = false;
                fadeIn = true;
                envelope.setStartEndPoints(0.f, 1.f);
                envelope.trigger();
            }
            if (fadeIn && envelope.justFinished) {
                fadeIn = false;
                cleared = true;
                envelope.currentValue = 1.f;
            }
        }
        envelope.process();

        float preDelayCVSens = (preDelayCVSensState == 1) ? preDelayLowSens : preDelayNormSens;
        float preDelay = preDelayParam + 0.5f * (std::pow(2.f, preDelayCV * preDelayCVSens) - 1.f);

        float size = sizeCV * sizeCVParam * 0.1f + sizeParam;
        if (tuned) {
            size = sizeMin * std::pow(2.f, size * 5.f);
            size = rack::math::clamp(size, sizeMin, 2.5f);
        } else {
            size *= size;
            size = rack::math::rescale(size, 0.f, 1.f, 0.01f, sizeMax);
            size = rack::math::clamp(size, 0.01f, sizeMax);
        }

        float diffusion = rack::math::clamp(diffusionCV * diffusionCVParam + diffusionParam, 0.f, 10.f);

        float decay = rack::math::rescale(decayCV * decayCVParam, 0.f, 10.f, 0.1f, 0.999f);
        decay += decayParam;
        decay = rack::math::clamp(decay, 0.1f, decayMax);
        decay = 1.f - decay;
        decay = 1.f - decay * decay;

        float inputDampLow = inputLowDampCV * inputLowDampCVParam + (inputLowDampParam + 5.f);
        inputDampLow = 10.f - rack::math::clamp(inputDampLow, 0.f, 10.f);

        float inputDampHigh = inputHighDampCV * inputHighDampCVParam + (inputHighDampParam + 5.f);
        inputDampHigh = rack::math::clamp(inputDampHigh, 0.f, 10.f);

        float reverbDampLow = reverbLowDampCV * reverbLowDampCVParam + (reverbLowDampParam + 5.f);
        reverbDampLow = 10.f - rack::math::clamp(reverbDampLow, 0.f, 10.f);

        float reverbDampHigh = reverbHighDampCV * reverbHighDampCVParam + (reverbHighDampParam + 5.f);
        reverbDampHigh = rack::math::clamp(reverbDampHigh, 0.f, 10.f);

        float modSpeed = rack::math::clamp(modSpeedCV * modSpeedCVParam * 0.1f + modSpeedParam,
                                           modSpeedMin, modSpeedMax);
        modSpeed = modSpeed * modSpeed * 99.f + 1.f;

        float modShape = modShapeCV * modShapeCVParam * 0.1f + modShapeParam;
        modShape = rack::math::rescale(modShape, 0.f, 1.f, modShapeMin, modShapeMax);
        modShape = rack::math::clamp(modShape, modShapeMin, modShapeMax);

        float modDepth = rack::math::rescale(modDepthCV * modDepthCVParam, 0.f, 10.f, modDepthMin, modDepthMax);
        modDepth = rack::math::clamp(modDepth + modDepthParam, modDepthMin, modDepthMax);

        float leftInput = leftInJack;
        float rightInput = rightInJack;
        if (!leftConnected && rightConnected) {
            leftInput = rightInput;
        } else if (leftConnected && !rightConnected) {
            rightInput = leftInput;
        }

        float inputSensitivity = inputSensitivityState ? minus18dBGain : zerodBGain;
        float dry = rack::math::clamp(dryCV * dryCVParam + dryParam, 0.f, 1.f);
        float wet = rack::math::clamp(wetCV * wetCVParam + wetParam, 0.f, 1.f) * 10.f;

        leftInput = rack::math::clamp(leftInput, -10.f, 10.f);
        rightInput = rack::math::clamp(rightInput, -10.f, 10.f);

        reverb.setTimeScale(size);
        reverb.setPreDelay(rack::math::clamp(preDelay, 0.f, 1.f));
        reverb.setInputFilterLowCutoffPitch(inputDampLow);
        reverb.setInputFilterHighCutoffPitch(inputDampHigh);
        reverb.enableInputDiffusion(diffuseInput > 0.5f);
        reverb.setDecay(decay);
        reverb.setTankDiffusion(diffusion);
        reverb.setTankFilterLowCutFrequency(reverbDampLow);
        reverb.setTankFilterHighCutFrequency(reverbDampHigh);
        reverb.setTankModSpeed(modSpeed);
        reverb.setTankModDepth(modDepth);
        reverb.setTankModShape(modShape);

        reverb.process(leftInput * minus20dBGain * inputSensitivity * envelope.currentValue,
                       rightInput * minus20dBGain * inputSensitivity * envelope.currentValue);

        float leftOutput = leftInput * dry + static_cast<float>(reverb.getLeftOutput()) * wet * envelope.currentValue;
        float rightOutput = rightInput * dry + static_cast<float>(reverb.getRightOutput()) * wet * envelope.currentValue;

        if (softDriveOutput) {
            outLeft = tanhDriveSignal(leftOutput * saturatorPreGain, saturatorDrive) * saturatorPostGain;
            outRight = tanhDriveSignal(rightOutput * saturatorPreGain, saturatorDrive) * saturatorPostGain;
        } else {
            outLeft = rack::math::clamp(leftOutput, -10.f, 10.f);
            outRight = rack::math::clamp(rightOutput, -10.f, 10.f);
        }
    }
};

TEST_CASE("Golden Engine: Plateau full signal chain") {
    std::vector<float> out;
    out.reserve(6500);

    HeapZeroInitBox<PlateauSignalChain> pl(44100.0f);

    // Compact size so tank delays circulate and build rich stereo reverb tail within ~600 samples
    pl->sizeParam = 0.08f;
    pl->decayParam = 0.85f;
    pl->diffusionParam = 8.5f;
    pl->preDelayParam = 0.001f;
    pl->preDelayCV = 1.5f;
    pl->preDelayCVSensState = 0;
    pl->inputLowDampParam = 8.0f;
    pl->inputHighDampParam = 8.5f;
    pl->reverbLowDampParam = 7.5f;
    pl->reverbHighDampParam = 8.0f;
    pl->modSpeedParam = 0.45f;
    pl->modDepthParam = 4.0f;
    pl->modShapeParam = 0.35f;
    pl->dryParam = 0.6f;
    pl->wetParam = 0.8f;

    // Phase 1 (samples 0..599): Stereo impulse + asymmetric dual-sine burst -> reverb build-up
    for (int s = 0; s < 600; ++s) {
        if (s < 120) {
            const float t = static_cast<float>(s);
            pl->leftInJack = (s == 0 ? 8.0f : 0.0f) + 5.5f * std::sin(0.19f * t);
            pl->rightInJack = (s == 4 ? -7.5f : 0.0f) + 4.8f * std::cos(0.27f * t);
        } else {
            pl->leftInJack = 0.0f;
            pl->rightInJack = 0.0f;
        }
        pl->process();
        if ((s % 4) == 0) {
            out.push_back(pl->outLeft);
            out.push_back(pl->outRight);
        }
    }

    // Phase 2 (samples 600..899): Freeze toggle latch -> hold frozen tail -> unfreeze
    pl->freezeToggleParam = 1.0f;
    for (int s = 0; s < 300; ++s) {
        // Latch freeze on at s==0..4, unlatch at s==200..204
        pl->freezeParam = ((s >= 0 && s < 5) || (s >= 200 && s < 205)) ? 1.0f : 0.0f;
        pl->process();
        if ((s % 4) == 0) {
            out.push_back(pl->outLeft);
            out.push_back(pl->outRight);
        }
    }
    pl->freezeToggleParam = 0.0f;

    // Phase 3 (samples 900..1349): Clear trigger -> 4ms fadeOut (~177 samples) -> reverb.clear() -> 4ms fadeIn (~177 samples)
    for (int s = 0; s < 450; ++s) {
        pl->clearCV = (s >= 8 && s < 20) ? 5.0f : 0.0f;
        pl->leftInJack = 2.5f * std::sin(0.15f * static_cast<float>(s));
        pl->rightInJack = -2.0f * std::cos(0.21f * static_cast<float>(s));
        pl->process();
        if ((s % 3) == 0) {
            out.push_back(pl->outLeft);
            out.push_back(pl->outRight);
        }
    }
    CHECK(pl->cleared);

    // Phase 4: Tuned mode, -18 dB input sensitivity, diffuseInput off, softDriveOutput saturator,
    // low pre-delay CV sensitivity, mono-left normalling, and 48 kHz sample rate
    pl->onSampleRateChange(48000.0f);
    pl->tunedModeParam = 1.0f;
    pl->sizeParam = 0.35f;
    pl->diffuseInputParam = 0.0f;
    pl->inputSensitivityState = 1;
    pl->preDelayCVSensState = 1;
    pl->softDriveOutput = true;
    pl->dryParam = 1.0f;
    pl->wetParam = 1.0f;
    pl->leftConnected = true;
    pl->rightConnected = false; // Mono-left normalling
    for (int s = 0; s < 320; ++s) {
        const float t = static_cast<float>(s);
        pl->leftInJack = (s < 160) ? (9.5f * std::sin(0.22f * t)) : 0.0f;
        pl->rightInJack = 0.0f;
        pl->process();
        if ((s % 4) == 0) {
            out.push_back(pl->outLeft);
            out.push_back(pl->outRight);
        }
    }

    valley::test::checkGolden(goldenPath("engine_plateau.bin"), out, 0.0f);
}

// ============================================================================
// 6. Topograph & UGraph Signal Chain
//    (mirrors unmodified src/Topograph/Topograph.{hpp,cpp} & src/uGraph/uGraph.cpp)
//    Covers PatternGenerator (randomness = 0 in HENRI & ORIGINAL, plus
//    EUCLIDEAN), internal Metronome 24 PPQN + swing tempo split, external clock
//    (4, 8, 24 PPQN), 6x Oneshot 1ms PULSE mode, internal & external GATE modes,
//    INDIVIDUAL_ACCENTS vs ACC_CLK_RST, reset, and toggle/momentary run modes.
// ============================================================================

struct TopographSignalChain {
    enum TriggerOutputMode { PULSE, GATE };
    enum RunMode { TOGGLE, MOMENTARY };

    Metronome metro;
    PatternGenerator patternGenerator;
    uint8_t numTicks = ticks_granularity[2];
    rack::dsp::SchmittTrigger clockTrig;
    rack::dsp::SchmittTrigger resetTrig;
    rack::dsp::SchmittTrigger resetButtonTrig;
    rack::dsp::SchmittTrigger runButtonTrig;
    rack::dsp::SchmittTrigger runInputTrig;

    bool initExtReset = true;
    int running = 0;
    bool inExternalClockMode = false;
    bool advStep = false;
    long seqStep = 0;
    long elapsedTicks = 0;

    Oneshot drumTriggers[6];
    bool gateState[6] = {false, false, false, false, false, false};
    float outputs[6] = {0.f, 0.f, 0.f, 0.f, 0.f, 0.f};

    // Parameters & inputs
    float tempoParam = 0.406f;
    float mapXParam = 0.f, mapXCV = 0.f;
    float mapYParam = 0.f, mapYCV = 0.f;
    float chaosParam = 0.f, chaosCV = 0.f;
    float bdDensParam = 0.5f, bdFillCV = 0.f;
    float snDensParam = 0.5f, snFillCV = 0.f;
    float hhDensParam = 0.5f, hhFillCV = 0.f;
    float swingParam = 0.f, swingCV = 0.f;
    float resetButtonParam = 0.f, resetCV = 0.f;
    float runButtonParam = 0.f, runCV = 0.f;
    float clockCV = 0.f;

    TriggerOutputMode triggerOutputMode = PULSE;
    RunMode runMode = TOGGLE;
    int extClockResolution = 2; // 0 = 4 PPQN, 1 = 8 PPQN, 2 = 24 PPQN

    explicit TopographSignalChain(float sampleRate = 44100.f)
        : metro(120.f, sampleRate, 24.0f, 0.0f) {
        numTicks = ticks_granularity[2];
        for (int i = 0; i < 6; ++i) {
            drumTriggers[i] = Oneshot(0.001f, sampleRate);
            gateState[i] = false;
        }
    }

    void setSampleRate(float sampleRate) {
        metro.setSampleRate(sampleRate);
        for (int i = 0; i < 6; ++i) {
            drumTriggers[i].setSampleRate(sampleRate);
        }
    }

    void process() {
        if (runMode == TOGGLE) {
            if (runButtonTrig.process(runButtonParam) || runInputTrig.process(runCV)) {
                running = !running;
            }
        } else {
            running = static_cast<int>(runButtonParam + runCV);
            if (running == 0) {
                metro.reset();
            }
        }

        if (resetButtonTrig.process(resetButtonParam) || resetTrig.process(resetCV)) {
            patternGenerator.reset();
            metro.reset();
            seqStep = 0;
            elapsedTicks = 0;
        }

        float tempo = rack::math::rescale(tempoParam, 0.01f, 1.f, 40.f, 240.f);
        float swing = rack::math::clamp(swingParam + swingCV / 10.f, 0.f, 0.9f);
        float swingHighTempo = tempo / (1.f - swing);
        float swingLowTempo = tempo / (1.f + swing);
        if (elapsedTicks < 6) {
            metro.setTempo(swingLowTempo);
        } else {
            metro.setTempo(swingHighTempo);
        }

        if (tempoParam < 0.01) {
            if (initExtReset) {
                patternGenerator.reset();
                initExtReset = false;
            }
            numTicks = ticks_granularity[extClockResolution];
            inExternalClockMode = true;
        } else {
            initExtReset = true;
            numTicks = ticks_granularity[2];
            inExternalClockMode = false;
            metro.process();
        }

        float mapX = rack::math::clamp(mapXParam + (mapXCV / 10.f), 0.f, 1.f);
        float mapY = rack::math::clamp(mapYParam + (mapYCV / 10.f), 0.f, 1.f);
        float BDFill = rack::math::clamp(bdDensParam + (bdFillCV / 10.f), 0.f, 1.f);
        float SNFill = rack::math::clamp(snDensParam + (snFillCV / 10.f), 0.f, 1.f);
        float HHFill = rack::math::clamp(hhDensParam + (hhFillCV / 10.f), 0.f, 1.f);
        float chaos = rack::math::clamp(chaosParam + (chaosCV / 10.f), 0.f, 1.f);

        if (running) {
            if (inExternalClockMode) {
                if (clockTrig.process(clockCV)) {
                    advStep = true;
                }
            } else if (metro.hasTicked()) {
                advStep = true;
                elapsedTicks++;
                elapsedTicks %= 12;
            } else {
                advStep = false;
            }

            patternGenerator.setMapX(mapX);
            patternGenerator.setMapY(mapY);
            patternGenerator.setBDDensity(BDFill);
            patternGenerator.setSDDensity(SNFill);
            patternGenerator.setHHDensity(HHFill);
            patternGenerator.setRandomness(chaos);

            patternGenerator.setEuclideanLength(0, mapX);
            patternGenerator.setEuclideanLength(1, mapY);
            patternGenerator.setEuclideanLength(2, chaos);
        }

        if (advStep) {
            patternGenerator.tick(numTicks);
            for (int i = 0; i < 6; ++i) {
                if (patternGenerator.getDrumState(static_cast<uint8_t>(i))) {
                    drumTriggers[i].trigger();
                    gateState[i] = true;
                }
            }
            seqStep++;
            if (seqStep >= 32) {
                seqStep = 0;
            }
            advStep = false;
        }

        if (triggerOutputMode == PULSE) {
            for (int i = 0; i < 6; ++i) {
                drumTriggers[i].process();
                outputs[i] = drumTriggers[i].getState() ? 10.f : 0.f;
            }
        } else if (inExternalClockMode && triggerOutputMode == GATE) {
            for (int i = 0; i < 6; ++i) {
                if (clockCV > 0.f && gateState[i]) {
                    gateState[i] = false;
                    outputs[i] = 10.f;
                }
                if (clockCV <= 0.f) {
                    outputs[i] = 0.f;
                }
            }
        } else {
            for (int i = 0; i < 6; ++i) {
                if (metro.getElapsedTickTime() < 0.5 && gateState[i]) {
                    outputs[i] = 10.f;
                } else {
                    outputs[i] = 0.f;
                    gateState[i] = false;
                }
            }
        }
    }

    int32_t packedOutputMask() const {
        int32_t m = 0;
        for (int i = 0; i < 6; ++i) {
            if (outputs[i] > 5.0f) {
                m |= (1 << i);
            }
        }
        return m;
    }
};

TEST_CASE("Golden Engine: Topograph and UGraph signal chain") {
    std::vector<float> outF;
    std::vector<int32_t> outEvents;
    outF.reserve(2400);
    outEvents.reserve(1200);

    // Scenario A: Internal Metronome (240 BPM at 44100 Hz) with swing = 0.35 in PULSE and GATE modes,
    // PATTERN_HENRI with chaos = 0 (randomness = 0 -> deterministic).
    for (int gateMode = 0; gateMode < 2; ++gateMode) {
        HeapZeroInitBox<TopographSignalChain> topo(44100.0f);
        topo->patternGenerator.setPatternMode(PATTERN_HENRI);
        topo->patternGenerator.setAccentAltMode(gateMode == 1);
        topo->triggerOutputMode = (gateMode == 0) ? TopographSignalChain::PULSE : TopographSignalChain::GATE;
        topo->tempoParam = 1.0f; // 240 BPM (~459 samples/tick average, swung across elapsedTicks 0..11)
        topo->swingParam = 0.35f;
        topo->mapXParam = 0.38f;
        topo->mapYParam = 0.64f;
        topo->chaosParam = 0.0f; // randomness = 0
        topo->bdDensParam = 0.78f;
        topo->snDensParam = 0.72f;
        topo->hhDensParam = 0.85f;

        int32_t prevMask = -1;
        for (int32_t s = 0; s < 6800; ++s) {
            // Prime SchmittTrigger LOW on s==0, then toggle RUN high on s==1
            topo->runButtonParam = (s == 1) ? 1.0f : 0.0f;
            topo->process();

            const int32_t mask = topo->packedOutputMask();
            if (mask != prevMask) {
                outEvents.push_back(s);
                outEvents.push_back(mask);
                prevMask = mask;
            }
            if ((s % 73) == 0) {
                for (int ch = 0; ch < 6; ++ch) {
                    outF.push_back(topo->outputs[ch]);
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
    for (int m = 0; m < 3; ++m) {
        HeapZeroInitBox<TopographSignalChain> ug(48000.0f);
        ug->patternGenerator.setPatternMode(ugraphModes[m]);
        ug->patternGenerator.setAccentAltMode((m & 1) != 0);
        ug->runMode = TopographSignalChain::MOMENTARY;
        ug->runButtonParam = 1.0f;
        ug->tempoParam = 0.0f; // External clock mode (< 0.01)
        ug->extClockResolution = m; // 0 = 4 PPQN, 1 = 8 PPQN, 2 = 24 PPQN
        ug->triggerOutputMode = (m == 1) ? TopographSignalChain::GATE : TopographSignalChain::PULSE;
        ug->mapXParam = 0.62f;
        ug->mapYParam = 0.29f;
        // In EUCLIDEAN mode, chaos controls channel 2 Euclidean length deterministically!
        ug->chaosParam = (ugraphModes[m] == PATTERN_EUCLIDEAN) ? 0.45f : 0.0f;
        ug->bdDensParam = 0.75f;
        ug->snDensParam = 0.68f;
        ug->hhDensParam = 0.82f;

        int32_t prevMask = -1;
        // 40 external clock cycles * 80 samples/cycle = 3200 samples (covers > 32 pattern steps + reset)
        for (int32_t s = 0; s < 3200; ++s) {
            const int phaseInCycle = s % 80;
            // Prime SchmittTrigger LOW on s==0, then 50% duty external clock (high for 40 samples, low for 40)
            ug->clockCV = (s > 0 && phaseInCycle >= 2 && phaseInCycle < 42) ? 5.0f : 0.0f;
            ug->resetCV = (s == 1601) ? 5.0f : 0.0f;
            ug->process();

            const int32_t mask = ug->packedOutputMask();
            if (mask != prevMask) {
                outEvents.push_back(s);
                outEvents.push_back(mask);
                prevMask = mask;
            }
            if (phaseInCycle == 4 || phaseInCycle == 44) {
                for (int ch = 0; ch < 6; ++ch) {
                    outF.push_back(ug->outputs[ch]);
                }
            }
        }
    }

    valley::test::checkGolden(goldenPath("engine_topograph.bin"), outF, 0.0f);
    valley::test::checkGolden(goldenPath("engine_topograph_events.bin"), outEvents);
}

// ============================================================================
// 7. Feline Signal Chain (mirrors unmodified src/Feline/Feline.{hpp,cpp})
//    Covers all 4 filter modes (LP2, LP4, BP2, BP4), dual/stereo cutoff
//    spacing & spacing polarity, resonance, squared drive law, CV1/CV2 rows,
//    stereo & mono-normalled routing, LEFT/RIGHT/SUM outputs, and 48 kHz.
// ============================================================================

struct FelineSignalChain {
    VecOTAFilter filter;
    float prevLeftCutoff = 10.f;
    float prevRightCutoff = 10.f;

    float cutoffParam = 10.f;
    float resonanceParam = 0.f;
    float spacingParam = 0.f;
    float spacingPolarityParam = 0.f;
    float polesParam = 0.f;
    float typeParam = 0.f;
    float driveParam = 0.f;

    float cv1[5] = {}, cv2[5] = {};
    float cv1Param[5] = {}, cv2Param[5] = {};

    float leftIn = 0.f, rightIn = 0.f;
    bool leftConn = true, rightConn = true;

    float outLeft = 0.f;
    float outRight = 0.f;
    float outSum = 0.f;

    explicit FelineSignalChain(float sampleRate = 44100.f) {
        calcGTable(sampleRate);
        filter.setSampleRate(sampleRate);
        filter.setCutoff(valley::simd::Float4(10.f));
        filter.setQ(valley::simd::Float4(0.f));
        prevLeftCutoff = 10.f;
        prevRightCutoff = 10.f;
    }

    void onSampleRateChange(float sampleRate) {
        calcGTable(sampleRate);
        filter.setSampleRate(sampleRate);
    }

    void step() {
        float cutoff = cutoffParam + cv1[0] * cv1Param[0] + cv2[0] * cv2Param[0];
        float resonance = resonanceParam + cv1[1] * cv1Param[1] + cv2[1] * cv2Param[1];
        float spacing = spacingParam + cv1[3] * cv1Param[3] * 0.1f + cv2[3] * cv2Param[3] * 0.1f;
        spacing = rack::math::clamp(spacing, -1.f, 1.f);

        float leftCutoff = linterp(0.f, -spacing, spacingPolarityParam) + cutoff;
        float rightCutoff = cutoff + spacing;

        filter.setMode(static_cast<int>(polesParam + typeParam * 2.f));

        if (leftCutoff != prevLeftCutoff || rightCutoff != prevRightCutoff) {
            prevLeftCutoff = leftCutoff;
            prevRightCutoff = rightCutoff;
            filter.setCutoff(valley::simd::Float4(leftCutoff, rightCutoff, 0.f, 0.f));
        }

        filter.setQ(valley::simd::Float4(resonance));

        float drive = cv1[2] * 0.1f * cv1Param[2] + cv2[2] * 0.1f * cv2Param[2] + driveParam;
        drive = rack::math::clamp(drive, 0.f, 1.f);
        drive *= drive;
        drive = drive * 9.25f + 0.75f;

        float input[2] = {leftIn, rightIn};
        if (!leftConn && rightConn) {
            input[0] = rightIn;
        } else if (leftConn && !rightConn) {
            input[1] = leftIn;
        }

        input[0] *= drive;
        input[1] *= drive;
        valley::simd::Float4 vInput(input[0], input[1], 0.f, 0.f);
        valley::simd::Float4 vOutput = filter.process(vInput * valley::simd::Float4(0.5f));

        float output[4] = {};
        vOutput.storeu(output);
        outLeft = output[0] * 5.f;
        outRight = output[1] * 5.f;
        outSum = (output[0] + output[1]) * 2.5f;
    }
};

TEST_CASE("Golden Engine: Feline full signal chain") {
    std::vector<float> out;
    out.reserve(5000);

    HeapZeroInitBox<FelineSignalChain> fel(44100.0f);

    // All 4 pole/type combinations x spacing/polarity/resonance/drive variations
    for (int type = 0; type < 2; ++type) {
        for (int poles = 0; poles < 2; ++poles) {
            fel->typeParam = static_cast<float>(type);
            fel->polesParam = static_cast<float>(poles);
            fel->cutoffParam = 4.2f + 1.1f * static_cast<float>(type);
            fel->resonanceParam = 2.0f + 3.2f * static_cast<float>(poles);
            fel->spacingParam = (type == 0) ? 0.65f : -0.55f;
            fel->spacingPolarityParam = (poles == 0) ? 0.0f : 1.0f;
            fel->driveParam = 0.25f + 0.35f * static_cast<float>(poles + type);

            fel->cv1[0] = 1.5f;  fel->cv1Param[0] = 0.5f;   // Cutoff CV1
            fel->cv2[1] = 2.0f;  fel->cv2Param[1] = 0.4f;   // Resonance CV2
            fel->cv1[2] = 3.0f;  fel->cv1Param[2] = 0.3f;   // Drive CV1
            fel->cv2[3] = -2.5f; fel->cv2Param[3] = 0.5f;   // Spacing CV2

            fel->leftConn = true;
            fel->rightConn = true;

            for (int s = 0; s < 128; ++s) {
                const float t = static_cast<float>(s);
                fel->leftIn = 4.5f * std::sin(0.18f * t) + 1.8f * std::sin(0.61f * t);
                fel->rightIn = 4.2f * std::cos(0.23f * t) - 1.6f * std::sin(0.49f * t);
                fel->step();
                if ((s % 4) == 0) {
                    out.push_back(fel->outLeft);
                    out.push_back(fel->outRight);
                    out.push_back(fel->outSum);
                }
            }
        }
    }

    // Mono-left normalling, mono-right normalling, fractional spacingPolarity=0.5f, high Q & drive at 48 kHz
    fel->onSampleRateChange(48000.0f);
    fel->polesParam = 1.0f;
    fel->typeParam = 0.0f;
    fel->cutoffParam = 5.5f;
    fel->resonanceParam = 8.6f;
    fel->spacingParam = 0.8f;
    fel->spacingPolarityParam = 0.5f;
    fel->driveParam = 1.0f;

    for (int normCase = 0; normCase < 2; ++normCase) {
        fel->leftConn = (normCase == 0);
        fel->rightConn = (normCase == 1);
        for (int s = 0; s < 96; ++s) {
            const float sig = 5.0f * std::sin(0.21f * static_cast<float>(s));
            fel->leftIn = (normCase == 0) ? sig : -9.0f;
            fel->rightIn = (normCase == 1) ? sig : 9.0f;
            fel->step();
            if ((s % 4) == 0) {
                out.push_back(fel->outLeft);
                out.push_back(fel->outRight);
                out.push_back(fel->outSum);
            }
        }
    }

    valley::test::checkGolden(goldenPath("engine_feline.bin"), out, 0.0f);
}

// ============================================================================
// 8. Interzone Signal Chain (mirrors unmodified src/Interzone/Interzone.{hpp,cpp})
//    Covers polyphonic voices (1, 4, 7, 16) with distinct per-voice pitches,
//    gates, triggers, PWM CVs, VecDirectOsc[4], VecOTAFilter[4] (2/4-pole),
//    VecOnePoleHPFilter[4], VecLoopingADSR[4] (single/cycle, short/long,
//    manual gate), VecOnePoleLPFilter[8] (glide & 90 Hz gate slew), DLFO +
//    lfoSlew, VCA Envelope & Gate sources, plus stochastic White/Pink/S+H.
// ============================================================================

struct InterzoneSignalChain {
    static constexpr int kMaxNumVoiceGroups = 4;
    static constexpr int kNumVoicesPerGroup = 4;

    enum PWMSources { EXTERNAL_PWM, LFO_PWM, ENVELOPE_PWM };

    // Params (defaults matching Interzone::Interzone())
    float glideSlider = 0.f;
    float pitchModSlider = 0.f;
    float pwSlider = 0.5f;
    float pwModSlider = 0.f;
    float octaveSwitch = 0.f;
    float coarseKnob = 1.f;
    float fineKnob = 0.f;
    float pitchModEnvPolSwitch = 1.f;
    float pitchModSourceSwitch = 0.f;
    float pwModEnvPolSwitch = 0.f;
    float coarseModeSwitch = 0.f;
    float pwModSourceSwitch = 1.f;
    float subOctaveSlider = 3.f;

    float sawLevelSlider = 0.8f;
    float pulseLevelSlider = 0.f;
    float subLevelSlider = 0.f;
    float noiseLevelSlider = 0.f;
    float extLevelSlider = 0.f;
    float subWaveSwitch = 1.f;
    float noiseTypeSwitch = 0.f;

    float filterCutoffSlider = 10.f;
    float filterQSlider = 0.f;
    float filterHpfSlider = 0.f;
    float filterPolesSwitch = 1.f;
    float filterEnvSlider = 0.f;
    float filterModSlider = 0.f;
    float filterVOctSlider = 0.f;
    float filterEnvPolSwitch = 1.f;
    float filterCV1Knob = 0.f;
    float filterCV2Knob = 0.f;

    float envAttackSlider = 0.f;
    float envDecaySlider = 0.f;
    float envSustainSlider = 1.f;
    float envReleaseSlider = 0.f;
    float envLengthSwitch = 0.f;
    float envCycleSwitch = 0.f;
    float envManualSwitch = 0.f;

    float lfoRateSlider = 0.f;
    float lfoFineKnob = 0.f;
    float lfoSlewKnob = 0.f;
    float lfoWaveKnob = 0.f;
    float vcaSourceSwitch = 0.f;
    float vcaLevelCVKnob = 0.f;

    // Polyphonic & mono inputs (16 channels aligned)
    int voct1Channels = 1;
    int voct2Channels = 0;
    alignas(16) float voct1[16] = {};
    alignas(16) float voct2[16] = {};
    alignas(16) float pwModIn[16] = {};
    alignas(16) float gateIn[16] = {};
    alignas(16) float trigIn[16] = {};
    alignas(16) float extIn[16] = {};
    alignas(16) float filterCutoffIn1[16] = {};
    alignas(16) float filterCutoffIn2[16] = {};
    alignas(16) float filterResIn[16] = {};
    alignas(16) float vcaLevelCVIn[16] = {};
    float lfoRateIn = 0.f;
    float lfoTrigIn = 0.f;
    float lfoSyncIn = 0.f;

    // Optional deterministic noise override for testing FILTER_OUTPUT & VCA_OUTPUT
    // without std::random_device variance from WhiteNoise/PinkNoise
    bool useDeterministicNoiseOverride = false;
    float deterministicNoiseValue = 0.f;

    // Cached param vectors & DSP components matching Interzone
    float pitchParam = 0.f;
    float glideParam = 0.f;
    __m128 vPitchParam, vPitchModParam, vPitchModSource, vPitchModEnvPol;
    int subOctave = 0;
    __m128 vPwmDepth, vPulseWidth, vSubWidth, vPwmSource, vPwmEnvPol;
    __m128 vSawLevel, vPulseLevel, vSubLevel, vNoiseLevel, vExtInLevel;
    __m128 vFilterKeyTrack, vFilterCV1Depth, vFilterCV2Depth, vFilterLFODepth;
    __m128 vFilterEnvParam, vFilterEnvPol, vFilterCutoffParam, vFilterCutoff, vFilterQParam;
    int filterMode = 0;
    __m128 vHpfCutoff, vVCACVParam;
    rack::simd::float_4 vAttack, vDecay, vSustain, vRelease;

    float lfoValue = 0.f;
    __m128 vLfoValue;
    float noise = 0.f;
    __m128 vNoise;

    int numActiveVoices = 1;
    int numActiveVoiceGroups = 1;

    VecOnePoleLPFilter vGlide[kMaxNumVoiceGroups];
    VecDirectOsc vOsc[kMaxNumVoiceGroups];
    VecOTAFilter vFilter[kMaxNumVoiceGroups];
    VecOnePoleHPFilter vHighpass[kMaxNumVoiceGroups];
    __m128 vOutputLevel[kMaxNumVoiceGroups];
    DLFO lfo;
    PinkNoise pink;
    OnePoleLPFilter lfoSlew;
    VecOnePoleLPFilter vGateSlew[kMaxNumVoiceGroups];
    VecLoopingADSR vEnv[kMaxNumVoiceGroups];

    // Outputs
    alignas(16) float outSaw[16] = {};
    alignas(16) float outPulse[16] = {};
    alignas(16) float outSub[16] = {};
    alignas(16) float outMix[16] = {};
    alignas(16) float outFilter[16] = {};
    alignas(16) float outVca[16] = {};
    alignas(16) float outEnvPos[16] = {};
    alignas(16) float outEnvNeg[16] = {};
    float outLfoSine = 0.f;
    float outLfoTri = 0.f;
    float outLfoSawUp = 0.f;
    float outLfoSawDown = 0.f;
    float outLfoPulse = 0.f;
    float outLfoSH = 0.f;
    float outLfoNoise = 0.f;

    explicit InterzoneSignalChain(float sampleRate = 44100.f) {
        calcGTable(sampleRate);
        lfo.setSampleRate(sampleRate);
        lfoSlew.setSampleRate(sampleRate);
        lfoSlew.setCutoffFreq(14000.f);
        pink.setSampleRate(sampleRate);

        for (int i = 0; i < kMaxNumVoiceGroups; ++i) {
            vOsc[i].setSampleRate(sampleRate);
            vFilter[i].setSampleRate(sampleRate);
            vHighpass[i].setSampleRate(sampleRate);
            vEnv[i].setSampleRate(sampleRate);
            vGateSlew[i].setSampleRate(sampleRate);
            vGateSlew[i].setCutoffFreq(90.f);
            vGlide[i].setSampleRate(sampleRate);
        }

        vFilterCutoff = _mm_set1_ps(0.f);
        vFilterCutoffParam = _mm_set1_ps(0.f);
        updateParams();
    }

    void onSampleRateChange(float newSampleRate) {
        calcGTable(newSampleRate);
        lfo.setSampleRate(newSampleRate);
        lfoSlew.setSampleRate(newSampleRate);
        pink.setSampleRate(newSampleRate);
        for (int i = 0; i < kMaxNumVoiceGroups; ++i) {
            vOsc[i].setSampleRate(newSampleRate);
            vFilter[i].setSampleRate(newSampleRate);
            vHighpass[i].setSampleRate(newSampleRate);
            vEnv[i].setSampleRate(newSampleRate);
            vGateSlew[i].setSampleRate(newSampleRate);
            vGlide[i].setSampleRate(newSampleRate);
        }
        updateParams();
    }

    void updateParams() {
        lfo.setFrequency(0.1f * std::pow(2.f, lfoRateSlider + lfoFineKnob + lfoRateIn));
        lfoSlew.setCutoffFreq(1760.f * std::pow(2.f, (lfoSlewKnob * 2.f) * -6.f));

        glideParam = 330.f * std::pow(2.f, (glideSlider * 2.f) * -7.f);

        pitchParam = coarseModeSwitch > 0.5f ? semitone(coarseKnob + 0.04f) : coarseKnob;
        pitchParam -= 1.f;
        pitchParam += static_cast<int>(octaveSwitch) + fineKnob;
        vPitchParam = _mm_set1_ps(pitchParam);

        vPulseWidth = _mm_set1_ps(pwSlider);
        vPwmDepth = _mm_set1_ps(pwModSlider);
        vPwmEnvPol = _mm_add_ps(_mm_mul_ps(_mm_set1_ps(pwModEnvPolSwitch), _mm_set1_ps(-2.f)), _mm_set1_ps(1.f));
        vPwmSource = _mm_set1_ps(pwModSourceSwitch);
        subOctave = static_cast<int>(subOctaveSlider);

        vSawLevel = _mm_set1_ps(sawLevelSlider);
        vPulseLevel = _mm_set1_ps(pulseLevelSlider);
        vSubLevel = _mm_set1_ps(subLevelSlider);
        vNoiseLevel = _mm_set1_ps(noiseLevelSlider);
        vExtInLevel = _mm_set1_ps(extLevelSlider);

        vFilterCV1Depth = _mm_set1_ps(filterCV1Knob);
        vFilterCV2Depth = _mm_set1_ps(filterCV2Knob);
        vFilterLFODepth = _mm_set1_ps(filterModSlider);
        vFilterLFODepth = _mm_mul_ps(_mm_mul_ps(vFilterLFODepth, vFilterLFODepth), _mm_set1_ps(5.f));
        vFilterEnvParam = _mm_set1_ps(filterEnvSlider * 10.f);
        vFilterEnvPol = _mm_sub_ps(_mm_mul_ps(_mm_set1_ps(filterEnvPolSwitch), _mm_set1_ps(2.f)), _mm_set1_ps(1.f));
        vFilterCutoffParam = _mm_set1_ps(filterCutoffSlider);
        vFilterQParam = _mm_set1_ps(filterQSlider);
        filterMode = static_cast<int>(filterPolesSwitch);
        vFilterKeyTrack = _mm_set1_ps(filterVOctSlider);

        vHpfCutoff = _mm_set1_ps(440.f * std::pow(2.0f, filterHpfSlider - 5.f));
        vVCACVParam = _mm_set1_ps(vcaLevelCVKnob * 0.1f);

        vAttack = envAttackSlider;
        vDecay = envDecaySlider;
        vSustain = envSustainSlider;
        vRelease = envReleaseSlider;
        const valley::simd::Float4 vHpfCutoffF4 = toFloat4(vHpfCutoff);
        const valley::simd::Float4 vAttackF4 = rackToFloat4(vAttack);
        const valley::simd::Float4 vDecayF4 = rackToFloat4(vDecay);
        const valley::simd::Float4 vSustainF4 = rackToFloat4(vSustain);
        const valley::simd::Float4 vReleaseF4 = rackToFloat4(vRelease);
        for (int i = 0; i < kMaxNumVoiceGroups; ++i) {
            vGlide[i].setCutoffFreq(glideParam);
            vEnv[i].setADSR(vAttackF4, vDecayF4, vSustainF4, vReleaseF4);
            vEnv[i].looping = envCycleSwitch > 0.5f;
            vEnv[i].setTimeScale(envLengthSwitch > 0.5f ? 10.f : 1.f);
            vHighpass[i].setCutoffFreq(vHpfCutoffF4);
        }
    }

    void process(bool refreshParams = false) {
        numActiveVoices = std::max(voct1Channels, voct2Channels);
        numActiveVoices = numActiveVoices < 1 ? 1 : numActiveVoices;
        numActiveVoiceGroups = static_cast<int>(
            std::ceil(static_cast<float>(numActiveVoices) / static_cast<float>(kNumVoicesPerGroup)));
        numActiveVoiceGroups = numActiveVoiceGroups < 1 ? 1 : numActiveVoiceGroups;

        if (refreshParams) {
            updateParams();
        }

        lfo.sync(lfoSyncIn);
        lfo.trigger(lfoTrigIn);
        lfo.process();

        lfoSlew.input = lfo.out[static_cast<int>(lfoWaveKnob)];
        lfoSlew.process();
        lfoValue = lfoSlewKnob > 0.0001f ? static_cast<float>(lfoSlew.output)
                                         : static_cast<float>(lfoSlew.input);
        vLfoValue = _mm_set1_ps(lfoValue);

        pink.process();
        if (useDeterministicNoiseOverride) {
            noise = deterministicNoiseValue;
        } else {
            noise = noiseTypeSwitch > 0.5f ? static_cast<float>(pink.getValue())
                                           : lfo.out[DLFO::NOISE_WAVE];
        }
        vNoise = _mm_set1_ps(noise);

        rack::simd::float_4 vManualGate;
        vManualGate.v = _mm_set_ps(0.f, 0.f, 0.f, envManualSwitch);

        vPitchModEnvPol = _mm_set1_ps(pitchModEnvPolSwitch * 2.f - 1.f);
        vPitchModSource = pitchModSourceSwitch > 0.5f ? _mm_set1_ps(0.f) : _mm_high_ps();
        vPitchModParam = _mm_set1_ps(pitchModSlider);
        vPitchModParam = _mm_mul_ps(vPitchModParam, vPitchModParam);
        vSubWidth = _mm_set1_ps(subWaveSwitch < 1.f ? 0.75f : 0.5f);

        for (int i = 0; i < numActiveVoiceGroups; ++i) {
            const int startChan = i * kNumVoicesPerGroup;
            __m128 vPitch = _mm_add_ps(_mm_load_ps(voct1 + startChan),
                                       _mm_load_ps(voct2 + startChan));

            rack::simd::float_4 vGate = rack::simd::float_4::load(gateIn + startChan);
            vGate += (i == 0) ? vManualGate : rack::simd::float_4::zero();
            rack::simd::float_4 vTrigger = rack::simd::float_4::load(trigIn + startChan);
            const valley::simd::Float4 vGateF4 = rackToFloat4(vGate);
            vGateSlew[i].process(vGateF4);

            vEnv[i].process(vGateF4, rackToFloat4(vTrigger));
            const __m128 vEnvM128 = fromFloat4(vEnv[i].env);
            __m128 vVCACVInput = _mm_load_ps(vcaLevelCVIn + startChan);
            vOutputLevel[i] = vcaSourceSwitch > 0.5f ? fromFloat4(vGateSlew[i].z) : vEnvM128;
            vOutputLevel[i] = _mm_add_ps(vOutputLevel[i], _mm_mul_ps(vVCACVInput, vVCACVParam));
            vOutputLevel[i] = _mm_clamp_ps(vOutputLevel[i], _mm_set1_ps(0.f), _mm_set1_ps(1.f));
            (vEnv[i].env * 10.f).store(outEnvPos + startChan);
            (vEnv[i].env * -10.f).store(outEnvNeg + startChan);

            vPitch = fromFloat4(vGlide[i].process(toFloat4(vPitch)));
            __m128 vFilterCV1In = _mm_mul_ps(_mm_load_ps(filterCutoffIn1 + startChan), vFilterCV1Depth);
            __m128 vFilterCV2In = _mm_mul_ps(_mm_load_ps(filterCutoffIn2 + startChan), vFilterCV2Depth);
            vFilterCutoff = _mm_add_ps(vFilterCutoffParam, _mm_add_ps(vFilterCV1In, vFilterCV2In));
            vFilterCutoff = _mm_add_ps(vFilterCutoff, _mm_mul_ps(vPitch, vFilterKeyTrack));
            vFilterCutoff = _mm_add_ps(vFilterCutoff, _mm_mul_ps(vLfoValue, vFilterLFODepth));
            vFilterCutoff = _mm_add_ps(vFilterCutoff,
                                       _mm_mul_ps(_mm_mul_ps(vEnvM128, vFilterEnvPol), vFilterEnvParam));
            __m128 vFilterQ = _mm_add_ps(vFilterQParam, _mm_load_ps(filterResIn + startChan));

            __m128 vOscPitchMod = _mm_switch_ps(_mm_mul_ps(vEnvM128, vPitchModEnvPol),
                                                vLfoValue, vPitchModSource);
            vOscPitchMod = _mm_mul_ps(vOscPitchMod, vPitchModParam);
            vPitch = _mm_add_ps(vPitch, vPitchParam);
            rack::simd::float_4 rackSimd_vPitch = _mm_add_ps(vPitch, vOscPitchMod);
            rack::simd::float_4 rackSimd_vFreq =
                rack::dsp::FREQ_C4 * rack::dsp::approxExp2_taylor5(rackSimd_vPitch + 30.f) / 1073741824.f;
            vOsc[i].setFrequency(rackToFloat4(rackSimd_vFreq));
            vOsc[i].setSubOctave(subOctave);

            __m128 vExternalPwm = _mm_mul_ps(_mm_load_ps(pwModIn + startChan), _mm_set1_ps(-0.1f));
            __m128 vLfoPwm = _mm_set1_ps(lfoValue * -0.5f - 0.5f);
            __m128 vEnvPwm = _mm_mul_ps(vEnvM128, vPwmEnvPol);

            __m128 vPwm = _mm_switch_ps(vExternalPwm, vLfoPwm, _mm_cmpeq_ps(vPwmSource, _mm_set1_ps(LFO_PWM)));
            vPwm = _mm_switch_ps(vPwm, vEnvPwm, _mm_cmpeq_ps(vPwmSource, _mm_set1_ps(ENVELOPE_PWM)));
            vPwm = _mm_add_ps(_mm_mul_ps(vPwm, vPwmDepth), vPulseWidth);
            vOsc[i].pwm = toFloat4(_mm_clamp_ps(vPwm, _mm_set1_ps(0.f), _mm_set1_ps(0.5f)));
            vOsc[i].setSubWidth(toFloat4(vSubWidth));

            vFilter[i].setCutoff(toFloat4(vFilterCutoff));
            vFilter[i].setQ(toFloat4(vFilterQ));
            vFilter[i].setMode(filterMode);
        }

        for (int i = 0; i < numActiveVoiceGroups; ++i) {
            const int startChan = i * kNumVoicesPerGroup;
            vOsc[i].process();
            __m128 vSubWave = subWaveSwitch > 1.f ? fromFloat4(vOsc[i].subSaw) : fromFloat4(vOsc[i].subPulse);
            __m128 vExtInput = _mm_load_ps(extIn + startChan);
            __m128 vMix = _mm_mul_ps(fromFloat4(vOsc[i].saw), vSawLevel);
            vMix = _mm_add_ps(vMix, _mm_mul_ps(fromFloat4(vOsc[i].pulse), vPulseLevel));
            vMix = _mm_add_ps(vMix, _mm_mul_ps(vSubWave, vSubLevel));
            vMix = _mm_add_ps(vMix, _mm_mul_ps(vNoise, vNoiseLevel));
            vMix = _mm_add_ps(vMix, _mm_mul_ps(vExtInput, vExtInLevel));
            __m128 vFilterInput = _mm_mul_ps(vMix, _mm_set1_ps(2.f));

            vFilter[i].process(toFloat4(_mm_add_ps(vFilterInput, _mm_mul_ps(vNoise, _mm_set1_ps(8e-5f)))));
            __m128 vFilterOutput = fromFloat4(vHighpass[i].process(vFilter[i].out * valley::simd::Float4(5.f)));
            __m128 vOutput = _mm_mul_ps(vFilterOutput, vOutputLevel[i]);
            vOutput = _mm_clamp_ps(vOutput, _mm_set1_ps(-10.f), _mm_set1_ps(10.f));

            (vOsc[i].saw * valley::simd::Float4(5.f)).store(outSaw + startChan);
            (vOsc[i].pulse * valley::simd::Float4(5.f)).store(outPulse + startChan);
            _mm_store_ps(outSub + startChan, _mm_mul_ps(vSubWave, _mm_set1_ps(5.f)));
            _mm_store_ps(outMix + startChan, vMix);
            _mm_store_ps(outFilter + startChan, vFilterOutput);
            _mm_store_ps(outVca + startChan, vOutput);
        }

        outLfoSine = lfo.out[DLFO::SINE_WAVE] * 5.f;
        outLfoTri = lfo.out[DLFO::TRI_WAVE] * 5.f;
        outLfoSawUp = lfo.out[DLFO::SAW_UP_WAVE] * 5.f;
        outLfoSawDown = lfo.out[DLFO::SAW_DOWN_WAVE] * 5.f;
        outLfoPulse = lfo.out[DLFO::SQUARE_WAVE] * 5.f;
        outLfoSH = lfo.out[DLFO::SH_WAVE] * 5.f;
        outLfoNoise = noise * 5.f;
    }
};

TEST_CASE("Golden Engine: Interzone polyphonic signal chain") {
    std::vector<float> outOscEnvLfo;
    std::vector<float> outFilterVca;
    outOscEnvLfo.reserve(6000);
    outFilterVca.reserve(5000);

    // Part A: Live unmodified DLFO + PinkNoise running, capturing all 100% deterministic
    // outputs (SAW, PULSE, SUB, MIX with noiseLevel=0, ENV_POS, ENV_NEG, LFO Sine/Tri/SawUp/SawDown/Pulse)
    // across 1, 4, 7, and 16 polyphonic voices with distinct per-voice pitches, gates, triggers, PWM.
    {
        HeapZeroInitBox<InterzoneSignalChain> iz(44100.0f);
        iz->sawLevelSlider = 0.75f;
        iz->pulseLevelSlider = 0.65f;
        iz->subLevelSlider = 0.55f;
        iz->noiseLevelSlider = 0.0f;
        iz->extLevelSlider = 0.25f;
        iz->glideSlider = 0.22f;
        iz->pitchModSlider = 0.18f;
        iz->pwSlider = 0.35f;
        iz->pwModSlider = 0.25f;
        iz->lfoRateSlider = 6.5f;
        iz->lfoSlewKnob = 0.15f;
        iz->envAttackSlider = 0.08f;
        iz->envDecaySlider = 0.18f;
        iz->envSustainSlider = 0.55f;
        iz->envReleaseSlider = 0.20f;

        for (int v = 0; v < 16; ++v) {
            iz->voct1[v] = -1.5f + 0.21f * static_cast<float>(v);
            iz->voct2[v] = 0.03f * static_cast<float>(v % 5);
            iz->pwModIn[v] = -4.0f + 0.55f * static_cast<float>(v);
            iz->extIn[v] = 0.4f * std::sin(0.5f * static_cast<float>(v + 1));
        }

        const std::array<int, 4> voiceCounts = {1, 4, 7, 16};
        for (size_t vcIdx = 0; vcIdx < voiceCounts.size(); ++vcIdx) {
            iz->voct1Channels = voiceCounts[vcIdx];
            iz->pwModSourceSwitch = static_cast<float>(vcIdx % 3); // External, LFO, Envelope
            iz->pitchModSourceSwitch = (vcIdx & 1u) ? 1.f : 0.f;   // LFO vs Envelope
            iz->subWaveSwitch = static_cast<float>(vcIdx % 3);     // 75% pulse, square, saw
            iz->subOctaveSlider = static_cast<float>((vcIdx * 2) % 6);
            iz->coarseModeSwitch = (vcIdx == 2) ? 1.f : 0.f;       // Continuous vs Semitone
            iz->coarseKnob = 1.25f;
            iz->envCycleSwitch = (vcIdx == 3) ? 1.f : 0.f;         // Looping ADSR on 16-voice block
            iz->envManualSwitch = (vcIdx == 0) ? 1.f : 0.f;        // Manual gate on 1-voice block
            iz->lfoWaveKnob = static_cast<float>(vcIdx % 5);       // Deterministic LFO waves 0..4
            iz->updateParams();

            for (int s = 0; s < 64; ++s) {
                for (int v = 0; v < 16; ++v) {
                    // Distinct per-voice gate durations and mid-block trigger
                    const int gateEnd = 24 + (v % 4) * 10;
                    iz->gateIn[v] = (s < gateEnd) ? 10.f : 0.f;
                    iz->trigIn[v] = (s == 16 && (v & 1)) ? 10.f : 0.f;
                    if (s == 32) {
                        // Step pitches mid-block to exercise polyphonic vGlide
                        iz->voct1[v] += 0.25f;
                    }
                }
                iz->lfoSyncIn = (s == 20) ? 5.f : 0.f;
                iz->process((s % 16) == 0);

                if (s == 7 || s == 23 || s == 39 || s == 63) {
                    for (int v = 0; v < iz->numActiveVoices; ++v) {
                        outOscEnvLfo.push_back(iz->outSaw[v]);
                        outOscEnvLfo.push_back(iz->outPulse[v]);
                        outOscEnvLfo.push_back(iz->outSub[v]);
                        outOscEnvLfo.push_back(iz->outMix[v]);
                        outOscEnvLfo.push_back(iz->outEnvPos[v]);
                        outOscEnvLfo.push_back(iz->outEnvNeg[v]);
                    }
                    outOscEnvLfo.push_back(iz->outLfoSine);
                    outOscEnvLfo.push_back(iz->outLfoTri);
                    outOscEnvLfo.push_back(iz->outLfoSawUp);
                    outOscEnvLfo.push_back(iz->outLfoSawDown);
                    outOscEnvLfo.push_back(iz->outLfoPulse);
                }
            }
        }
    }

    // Part B: Full Filter + HPF + GateSlew + Envelope + VCA chain across 8 distinct voices
    // (2-pole & 4-pole OTA, keytracking, LFO/Env/CV1/CV2 cutoff mod, resonance, VCA Envelope vs Gate)
    // with deterministic noise sequence so FILTER_OUTPUT and VCA_OUTPUT are 0-ULP reproducible.
    {
        HeapZeroInitBox<InterzoneSignalChain> iz(48000.0f);
        iz->useDeterministicNoiseOverride = true;
        iz->voct1Channels = 8;
        iz->sawLevelSlider = 0.8f;
        iz->pulseLevelSlider = 0.5f;
        iz->subLevelSlider = 0.4f;
        iz->noiseLevelSlider = 0.15f;
        iz->filterCutoffSlider = 4.8f;
        iz->filterQSlider = 4.2f;
        iz->filterHpfSlider = 3.5f;
        iz->filterEnvSlider = 0.45f;
        iz->filterModSlider = 0.35f;
        iz->filterVOctSlider = 0.75f;
        iz->filterCV1Knob = 0.4f;
        iz->filterCV2Knob = -0.3f;
        iz->vcaLevelCVKnob = 0.35f;
        iz->envAttackSlider = 0.05f;
        iz->envDecaySlider = 0.22f;
        iz->envSustainSlider = 0.6f;
        iz->envReleaseSlider = 0.25f;
        iz->lfoRateSlider = 7.0f;

        for (int v = 0; v < 8; ++v) {
            iz->voct1[v] = -1.0f + 0.33f * static_cast<float>(v);
            iz->filterCutoffIn1[v] = -2.0f + 0.6f * static_cast<float>(v);
            iz->filterCutoffIn2[v] = 1.5f - 0.4f * static_cast<float>(v);
            iz->filterResIn[v] = 0.4f * static_cast<float>(v % 4);
            iz->vcaLevelCVIn[v] = 1.0f + 0.3f * static_cast<float>(v % 3);
        }

        for (int pass = 0; pass < 2; ++pass) {
            iz->filterPolesSwitch = static_cast<float>(pass); // 0 = 2-pole, 1 = 4-pole
            iz->filterEnvPolSwitch = (pass == 0) ? 1.f : 0.f;
            iz->vcaSourceSwitch = static_cast<float>(pass);   // 0 = Envelope, 1 = Gate (90 Hz vGateSlew)
            iz->envLengthSwitch = static_cast<float>(pass);   // 0 = Short (1x), 1 = Long (10x)
            iz->updateParams();

            for (int s = 0; s < 96; ++s) {
                iz->deterministicNoiseValue = 0.7f * std::sin(1.73f * static_cast<float>(s) + 0.3f);
                for (int v = 0; v < 8; ++v) {
                    iz->gateIn[v] = (s < 56 - (v % 3) * 8) ? 10.f : 0.f;
                }
                iz->process((s % 16) == 0);
                if ((s % 8) == 7) {
                    for (int v = 0; v < 8; ++v) {
                        outFilterVca.push_back(iz->outFilter[v]);
                        outFilterVca.push_back(iz->outVca[v]);
                    }
                }
            }
        }
    }

    valley::test::checkGolden(goldenPath("engine_interzone.bin"), outOscEnvLfo, 1e-5f);
    valley::test::checkGolden(goldenPath("engine_interzone_filter_vca.bin"), outFilterVca, 1e-5f);

    // Part C: Live stochastic verification (WhiteNoise, PinkNoise, DLFO S+H & Noise through Filter/VCA)
    {
        for (int pinkMode = 0; pinkMode < 2; ++pinkMode) {
            HeapZeroInitBox<InterzoneSignalChain> iz(44100.0f);
            iz->voct1Channels = 4;
            iz->noiseTypeSwitch = static_cast<float>(pinkMode);
            iz->noiseLevelSlider = 0.8f;
            iz->sawLevelSlider = 0.2f;
            iz->lfoWaveKnob = static_cast<float>(DLFO::SH_WAVE);
            iz->filterCutoffSlider = 6.5f;
            iz->filterQSlider = 5.0f;
            iz->updateParams();

            float minNoise = 1e9f;
            float maxNoise = -1e9f;
            for (int s = 0; s < 128; ++s) {
                for (int v = 0; v < 4; ++v) {
                    iz->gateIn[v] = 10.f;
                }
                iz->lfoTrigIn = (s == 32 || s == 96) ? 5.f : 0.f;
                iz->process((s % 16) == 0);
                REQUIRE(std::isfinite(iz->outLfoNoise));
                REQUIRE(std::isfinite(iz->outLfoSH));
                minNoise = std::min(minNoise, iz->outLfoNoise);
                maxNoise = std::max(maxNoise, iz->outLfoNoise);
                for (int v = 0; v < 4; ++v) {
                    REQUIRE(std::isfinite(iz->outFilter[v]));
                    REQUIRE(std::isfinite(iz->outVca[v]));
                    CHECK(iz->outVca[v] >= -10.0f);
                    CHECK(iz->outVca[v] <= 10.0f);
                }
            }
            CHECK((maxNoise - minNoise) > 0.05f);
        }
    }
}

// ============================================================================
// 9. Terrorform Signal Chain (mirrors unmodified src/Terrorform/Terrorform.{hpp,cpp})
//    Covers polyphonic voices (1..16), PM & True FM, FM VCA A/B, feedback skew,
//    dual sync & weak sync, TFormSubOsc, VecEnhancer + VecLPG in normal &
//    swapped routing across all 4 VecLPG modes and all 11 VecEnhancer modes,
//    user wavetable bank ops (clear/clone/move/defragment) + synthesis, and
//    stochastic WARBLE_MODE finiteness/bounds.
// ============================================================================

struct TerrorformSignalChain {
    static constexpr int kMaxNumGroups = 4;
    static constexpr int kMaxBanks = 64;
    static constexpr int kMaxNumWaves = 64;
    static constexpr int kWavelengthCap = 256;

    ScanningQuadOsc osc[kMaxNumGroups];
    VecEnhancer enhancer[kMaxNumGroups];
    VecLPG lpg[kMaxNumGroups];
    TFormSubOsc subOsc[kMaxNumGroups];
    VecOnePoleHPFilter mainOutDCBlock[kMaxNumGroups];
    VecOnePoleHPFilter rawOutDCBlock[kMaxNumGroups];
    VecOnePoleHPFilter enhancerOutDCBlock[kMaxNumGroups];
    VecSineLFO unisonDrifters[kMaxNumGroups];

    float drifterPhases[16] = {0.f, 0.0625f, 0.125f, 0.1875f, 0.25f, 0.3125f, 0.375f, 0.4375f,
                               0.5f, 0.5625f, 0.625f, 0.6875f, 0.75f, 0.8125f, 0.875f, 0.9375f};
    float drifterFreqs[16] = {0.00625f, 0.0125f, 0.01875f, 0.025f, 0.03125f, 0.0375f, 0.04375f, 0.05f,
                              0.05625f, 0.0625f, 0.06875f, 0.075f, 0.08125f, 0.0875f, 0.09375f, 0.1f};

    Shaper::Modes phasorShapeMap[Shaper::Modes::NUM_MODES] = {
        Shaper::Modes::BEND_MODE,       Shaper::Modes::TILT_MODE,        Shaper::Modes::LEAN_MODE,
        Shaper::Modes::TWIST_MODE,      Shaper::Modes::WRAP_MODE,        Shaper::Modes::SINEWRAP_MODE,
        Shaper::Modes::MIRROR_MODE,     Shaper::Modes::HARMONICS_MODE,   Shaper::Modes::WARBLE_MODE,
        Shaper::Modes::REFLECT_MODE,    Shaper::Modes::PULSE_MODE,       Shaper::Modes::STEP4_MODE,
        Shaper::Modes::STEP8_MODE,      Shaper::Modes::STEP16_MODE,      Shaper::Modes::VARSTEP_MODE,
        Shaper::Modes::BUZZ_X2_MODE,    Shaper::Modes::BUZZ_X4_MODE,     Shaper::Modes::BUZZ_X8_MODE,
        Shaper::Modes::WRINKLE_X2_MODE, Shaper::Modes::WRINKLE_X4_MODE,  Shaper::Modes::WRINKLE_X8_MODE,
        Shaper::Modes::SINE_DOWN_X2_MODE, Shaper::Modes::SINE_DOWN_X4_MODE, Shaper::Modes::SINE_DOWN_X8_MODE,
        Shaper::Modes::SINE_UP_X2_MODE, Shaper::Modes::SINE_UP_X4_MODE,  Shaper::Modes::SINE_UP_X8_MODE,
    };

    // User wavetable storage
    std::unique_ptr<float[]> userWaveTableData[kMaxBanks];
    char userWaveTableSizes[kMaxBanks] = {};
    int userWaveTableWavelengths[kMaxBanks] = {};
    bool userWaveTableFilled[kMaxBanks] = {};
    std::vector<std::string> userWaveTableNames;

    // 16-byte aligned scratch arrays matching Terrorform
    alignas(16) float freqs[16] = {};
    alignas(16) float waves[16] = {};
    alignas(16) float wavesCV[16] = {};
    alignas(16) float shapes[16] = {};
    alignas(16) float shapesCV[16] = {};
    alignas(16) float enhances[16] = {};
    alignas(16) float enhancesCV[16] = {};
    alignas(16) float attacks[16] = {};
    alignas(16) float decays[16] = {};
    alignas(16) float skew[16] = {};

    // Parameters
    float octaveParam = 0.f, coarseParam = 0.f, fineParam = 0.f;
    float voct1CVParam = 1.f, voct2CVParam = 1.f;
    float bankParam = 0.f, bankCV1Param = 0.f, bankCV2Param = 0.f;
    float waveParam = 0.f, waveCV1Param = 0.f, waveCV2Param = 0.f;
    float shapeTypeParam = 0.f, shapeTypeCV1Param = 0.f, shapeTypeCV2Param = 0.f;
    float shapeDepthParam = 0.f, shapeDepthCV1Param = 0.f, shapeDepthCV2Param = 0.f;
    float enhanceTypeParam = 0.f, enhanceTypeCV1Param = 0.f, enhanceTypeCV2Param = 0.f;
    float enhanceDepthParam = 0.f, enhanceDepthCV1Param = 0.f, enhanceDepthCV2Param = 0.f;
    float lpgAttackParam = 0.f, lpgAttackCV1Param = 0.f, lpgAttackCV2Param = 0.f;
    float lpgDecayParam = 0.5f, lpgDecayCV1Param = 0.f, lpgDecayCV2Param = 0.f;
    float skewKnobParam = 0.f;
    float subOscLevelParam = 0.f;
    float subOscWaveParam = 0.f;
    float fmA1AttenParam = 0.f, fmA2AttenParam = 0.f, fmAVCAAttenParam = 0.f;
    float fmB1AttenParam = 0.f, fmB2AttenParam = 0.f, fmBVCAAttenParam = 0.f;

    float userBankSwitchParam = 0.f;
    float weakSync1SwitchParam = 0.f, weakSync2SwitchParam = 0.f;
    float trueFMSwitchParam = 0.f;
    float swapSwitchParam = 0.f;
    float lfoSwitchParam = 0.f;
    float zeroSwitchParam = 0.f;
    float postPMShapeParam = 0.f;
    float lpgLongTimeSwitchParam = 0.f;
    float lpgVelocitySwitchParam = 0.f;
    float lpgTriggerSwitchParam = 0.f;

    int lpgMode = 0;
    unsigned long syncChoice = 0;
    int numVoices = 0;
    bool minus12dB = false;

    // Polyphonic & mono jack buffers (16-byte aligned)
    int voct1Channels = 1;
    int voct2Channels = 0;
    alignas(16) float voct1In[16] = {};
    alignas(16) float voct2In[16] = {};
    float bankIn1 = 0.f, bankIn2 = 0.f;
    alignas(16) float waveIn1[16] = {};
    alignas(16) float waveIn2[16] = {};
    float shapeTypeIn1 = 0.f, shapeTypeIn2 = 0.f;
    alignas(16) float shapeDepthIn1[16] = {};
    alignas(16) float shapeDepthIn2[16] = {};
    float enhanceTypeIn1 = 0.f, enhanceTypeIn2 = 0.f;
    alignas(16) float enhanceDepthIn1[16] = {};
    alignas(16) float enhanceDepthIn2[16] = {};
    alignas(16) float attackIn1[16] = {};
    alignas(16) float attackIn2[16] = {};
    alignas(16) float decayIn1[16] = {};
    alignas(16) float decayIn2[16] = {};
    alignas(16) float skewIn[16] = {};
    bool skewConnected = false;

    alignas(16) float sync1In[16] = {};
    alignas(16) float sync2In[16] = {};
    bool sync1IsMono = true, sync2IsMono = true;

    alignas(16) float trigger1In[16] = {};
    alignas(16) float trigger2In[16] = {};
    bool gateInput1IsMono = true, gateInput2IsMono = true;

    alignas(16) float fmA1In[16] = {};
    alignas(16) float fmA2In[16] = {};
    alignas(16) float fmB1In[16] = {};
    alignas(16) float fmB2In[16] = {};
    alignas(16) float fmAVCAIn[16] = {};
    alignas(16) float fmBVCAIn[16] = {};
    bool fmA1IsMono = true, fmA2IsMono = true, fmB1IsMono = true, fmB2IsMono = true;
    bool fmAVCAIsMono = true, fmBVCAIsMono = true;
    bool fmAVCAIsConnected = false, fmBVCAIsConnected = false;

    // Internal state matching Terrorform
    int numActiveChannels = 1;
    int numActiveGroups = 1;
    bool readFromUserWaves = false;
    int bankI = -1;
    bool wavebankChanged = true;
    float numWavesInTable = 1.f;
    __m128 vecNumWavesInTable;
    __m128 vecPrevSync1, vecPrevSync2;
    __m128 vecWeakSync1Flag, vecWeakSync2Flag;
    __m128 vecLpgVelocitySensitivityFlag;
    bool lpgLongTime = false;
    bool lpgVelocitySensitive = false;
    bool lpgTriggerMode = false;
    bool lfoModeEnabled = false;
    bool zeroFreqEnabled = false;
    bool postPMShapeEnabled = false;
    float prevTrueFMSwitchValue = 0.f;
    float skewParam = 0.f, skewCV = 0.f;
    int counter = 512;

    // 8 polyphonic outputs (16 channels each)
    alignas(16) float outPhasor[16] = {};
    alignas(16) float outEoc[16] = {};
    alignas(16) float outShapedPhasor[16] = {};
    alignas(16) float outRaw[16] = {};
    alignas(16) float outEnhancer[16] = {};
    alignas(16) float outSubOsc[16] = {};
    alignas(16) float outMain[16] = {};
    alignas(16) float outEnvelope[16] = {};

    explicit TerrorformSignalChain(float sampleRate = 44100.f) {
        const valley::rom::BankInfo& initialBank = valley::rom::getTerrorformBank(0);
        for (int i = 0; i < kMaxNumGroups; ++i) {
            osc[i].setWavebank(initialBank.data, initialBank.numWaves, initialBank.tableLength);
            osc[i].setScanPosition(0.f);
            osc[i].setSampleRate(sampleRate);
            osc[i].setShape(0.0f);
            osc[i].setShapeMode(0);
            osc[i].enableSync(true);
            enhancer[i].setSampleRate(sampleRate);
            lpg[i].setSampleRate(sampleRate);
            mainOutDCBlock[i].setSampleRate(sampleRate);
            rawOutDCBlock[i].setSampleRate(sampleRate);
            enhancerOutDCBlock[i].setSampleRate(sampleRate);
            rawOutDCBlock[i].setCutoffFreq(2.f);
            enhancerOutDCBlock[i].setCutoffFreq(2.f);
            unisonDrifters[i].phaseOffset = valley::simd::Float4::loadu(drifterPhases + i * 4);
            unisonDrifters[i].setFrequency(valley::simd::Float4::loadu(drifterFreqs + i * 4));
        }

        vecNumWavesInTable = _mm_set1_ps(1.f);
        vecPrevSync1 = _mm_set1_ps(0.f);
        vecPrevSync2 = _mm_set1_ps(0.f);
        vecWeakSync1Flag = _mm_set1_ps(0.f);
        vecWeakSync2Flag = _mm_set1_ps(0.f);
        vecLpgVelocitySensitivityFlag = _mm_set1_ps(0.f);

        userWaveTableNames.resize(kMaxBanks);
        for (int b = 0; b < kMaxBanks; ++b) {
            userWaveTableData[b] = std::make_unique<float[]>(kMaxNumWaves * kWavelengthCap);
            clearBank(b);
        }
    }

    void onSampleRateChange(float sampleRate) {
        for (int i = 0; i < kMaxNumGroups; ++i) {
            osc[i].setSampleRate(sampleRate);
            enhancer[i].setSampleRate(sampleRate);
            lpg[i].setSampleRate(sampleRate);
            mainOutDCBlock[i].setSampleRate(sampleRate);
            rawOutDCBlock[i].setSampleRate(sampleRate);
            enhancerOutDCBlock[i].setSampleRate(sampleRate);
        }
    }

    void forceSlowRefreshNextSample() {
        counter = 512;
    }

    void manageVoices() {
        if (numVoices == 0) {
            numActiveChannels = std::max(voct1Channels, voct2Channels);
        } else {
            numActiveChannels = numVoices;
        }
        numActiveChannels = numActiveChannels < 1 ? 1 : numActiveChannels;
        numActiveGroups = static_cast<int>(std::ceil(static_cast<float>(numActiveChannels) / 4.f));
        numActiveGroups = numActiveGroups < 1 ? 1 : numActiveGroups;
    }

    void clearBank(int bankNum) {
        for (int i = 0; i < kMaxNumWaves * kWavelengthCap; ++i) {
            userWaveTableData[bankNum][i] = 0.f;
        }
        userWaveTableFilled[bankNum] = false;
        userWaveTableSizes[bankNum] = 1;
        userWaveTableNames[bankNum] = "EMPTY_" + std::to_string(bankNum + 1);
        userWaveTableWavelengths[bankNum] = kWavelengthCap;
    }

    void clearUserWaveTables() {
        for (int i = 0; i < kMaxBanks; ++i) {
            clearBank(i);
        }
    }

    void cloneBank(int sourceBank, int destBank, int startWave, int endWave) {
        int k = startWave;
        for (int i = 0; i < kMaxNumWaves; ++i) {
            int offsetK = k * kWavelengthCap;
            int offsetI = i * kWavelengthCap;
            for (int j = 0; j < kWavelengthCap; ++j) {
                float a = (k <= endWave) ? userWaveTableData[sourceBank][j + offsetK] : 0.f;
                userWaveTableData[destBank][j + offsetI] = a;
            }
            ++k;
        }
        userWaveTableFilled[destBank] = userWaveTableFilled[sourceBank];
        userWaveTableSizes[destBank] = static_cast<char>((endWave - startWave) + 1);
        userWaveTableNames[destBank] = userWaveTableNames[sourceBank];
        userWaveTableWavelengths[destBank] = userWaveTableWavelengths[sourceBank];
    }

    void moveBank(int sourceBank, int destBank) {
        for (int i = 0; i < kMaxNumWaves; ++i) {
            int offsetI = i * kWavelengthCap;
            for (int j = 0; j < kWavelengthCap; ++j) {
                userWaveTableData[destBank][j + offsetI] = userWaveTableData[sourceBank][j + offsetI];
                userWaveTableData[sourceBank][j + offsetI] = 0.f;
            }
        }
        userWaveTableSizes[destBank] = userWaveTableSizes[sourceBank];
        userWaveTableFilled[destBank] = userWaveTableFilled[sourceBank];
        userWaveTableNames[destBank] = userWaveTableNames[sourceBank];
        userWaveTableWavelengths[destBank] = userWaveTableWavelengths[sourceBank];
        clearBank(sourceBank);
    }

    void defragmentBanks() {
        for (int i = 0; i < kMaxBanks; ++i) {
            if (!userWaveTableFilled[i]) {
                for (int j = i; j < kMaxBanks; ++j) {
                    if (userWaveTableFilled[j]) {
                        moveBank(j, i);
                        break;
                    }
                }
            }
        }
    }

    void process() {
        ++counter;
        if (counter > 512) {
            if (readFromUserWaves != (userBankSwitchParam > 0.5f)) {
                wavebankChanged = true;
            }
            readFromUserWaves = userBankSwitchParam > 0.5f;
            const int maxNumBanks = readFromUserWaves ? kMaxBanks : valley::rom::kNumTerrorformWavetables;

            float bankCV = (bankIn1 * bankCV1Param * 0.1f) + (bankIn2 * bankCV2Param * 0.1f);
            bankCV *= static_cast<float>(maxNumBanks - 1);
            float bank = rack::math::clamp(bankCV + bankParam, 0.f, static_cast<float>(maxNumBanks - 1));
            if (bankI != static_cast<int>(bank)) {
                bankI = static_cast<int>(bank);
                wavebankChanged = true;
            }

            float shapeTypeCV = (shapeTypeIn1 * shapeTypeCV1Param * 0.1f) +
                                (shapeTypeIn2 * shapeTypeCV2Param * 0.1f);
            shapeTypeCV *= (Shaper::Modes::NUM_MODES - 1.f);
            float shapeType = rack::math::clamp(shapeTypeCV + shapeTypeParam, 0.f,
                                                Shaper::Modes::NUM_MODES - 1.f);
            int shapeTypeI = static_cast<int>(phasorShapeMap[static_cast<int>(shapeType)]);

            postPMShapeEnabled = postPMShapeParam > 0.f;

            float enhanceTypeCV = (enhanceTypeIn1 * enhanceTypeCV1Param * 0.1f) +
                                  (enhanceTypeIn2 * enhanceTypeCV2Param * 0.1f);
            enhanceTypeCV *= static_cast<float>(VecEnhancer::VecEnhancerModes::NUM_MODES - 1);
            float enhanceType = rack::math::clamp(
                enhanceTypeCV + enhanceTypeParam, 0.f,
                static_cast<float>(VecEnhancer::VecEnhancerModes::NUM_MODES - 1));
            int enhanceTypeI = static_cast<int>(enhanceType);

            lfoModeEnabled = lfoSwitchParam > 0.f;

            int weakSync1Enable = weakSync1SwitchParam > 0.5f ? 1 : 0;
            int weakSync2Enable = weakSync2SwitchParam > 0.5f ? 1 : 0;
            vecWeakSync1Flag = weakSync1Enable ? _mm_high_ps() : _mm_set1_ps(0.f);
            vecWeakSync2Flag = weakSync2Enable ? _mm_high_ps() : _mm_set1_ps(0.f);

            if (!zeroFreqEnabled && (zeroSwitchParam > 0.f)) {
                for (int i = 0; i < kMaxNumGroups; ++i) {
                    osc[i].resetPhase();
                }
            }
            zeroFreqEnabled = zeroSwitchParam > 0.f;

            for (int c = 0; c < kMaxNumGroups; ++c) {
                lpg[c].mode = static_cast<VecLPG::Modes>(lpgMode);
                if (readFromUserWaves) {
                    osc[c].setWavebank(userWaveTableData[bankI].get(),
                                       userWaveTableSizes[bankI],
                                       userWaveTableWavelengths[bankI]);
                } else {
                    const valley::rom::BankInfo& romBank = valley::rom::getTerrorformBank(bankI);
                    osc[c].setWavebank(romBank.data, romBank.numWaves, romBank.tableLength);
                }
                osc[c].setShapeMode(shapeTypeI);
                enhancer[c].setMode(enhanceTypeI);
                osc[c].setSyncMode(static_cast<int>(syncChoice));
                osc[c].setPhaseModPostPhasorShaping(postPMShapeEnabled);
                mainOutDCBlock[c].setCutoffFreq(lfoModeEnabled ? 0.f : 2.f);
                rawOutDCBlock[c].setCutoffFreq(lfoModeEnabled ? 0.f : 2.f);
            }

            numWavesInTable = static_cast<float>(osc[0].getNumwaves()) - 1.f;
            vecNumWavesInTable = _mm_set1_ps(numWavesInTable);

            lpgLongTime = lpgLongTimeSwitchParam > 0.f;
            lpgVelocitySensitive = lpgVelocitySwitchParam > 0.f;
            lpgTriggerMode = lpgTriggerSwitchParam > 0.f;
            vecLpgVelocitySensitivityFlag = lpgVelocitySensitive ? _mm_high_ps() : _mm_set1_ps(0.f);

            skewParam = skewConnected ? 0.f : skewKnobParam * 0.18f;
            skewCV = skewConnected ? skewKnobParam : 0.f;

            manageVoices();
            counter = 0;
        }

        bool swapEnhancerAndLPG = swapSwitchParam > 0.f;
        float trueFMSwitchValue = trueFMSwitchParam;
        bool trueFMEnabled = trueFMSwitchValue > 0.f;
        if (trueFMSwitchValue != prevTrueFMSwitchValue) {
            for (int i = 0; i < numActiveGroups; ++i) {
                osc[i].resetPhase();
            }
        }
        prevTrueFMSwitchValue = trueFMSwitchValue;

        float rootPitch = static_cast<float>(static_cast<int>(octaveParam)) + coarseParam + fineParam;
        for (int i = 0; i < numActiveChannels; ++i) {
            freqs[i] = pitch2freq(voct1In[i] * voct1CVParam + voct2In[i] * voct2CVParam + rootPitch);
            wavesCV[i] = waveIn1[i] * waveCV1Param * 0.1f + waveIn2[i] * waveCV2Param * 0.1f;
            waves[i] = (waveParam + wavesCV[i]) * numWavesInTable;

            shapesCV[i] = shapeDepthIn1[i] * shapeDepthCV1Param * 0.1f +
                          shapeDepthIn2[i] * shapeDepthCV2Param * 0.1f;
            shapes[i] = shapeDepthParam + shapesCV[i];

            enhancesCV[i] = enhanceDepthIn1[i] * enhanceDepthCV1Param * 0.1f +
                            enhanceDepthIn2[i] * enhanceDepthCV2Param * 0.1f;
            enhances[i] = enhanceDepthParam + enhancesCV[i];

            attacks[i] = lpgAttackParam + attackIn1[i] * lpgAttackCV1Param * 0.1f +
                         attackIn2[i] * lpgAttackCV2Param * 0.1f;
            decays[i] = lpgDecayParam + decayIn1[i] * lpgDecayCV1Param * 0.1f +
                        decayIn2[i] * lpgDecayCV2Param * 0.1f;
            skew[i] = skewParam + skewIn[i] * skewCV * 0.018f;
        }

        __m128 vecFmA1Level = _mm_set1_ps(fmA1AttenParam * 0.2f);
        __m128 vecFmA2Level = _mm_set1_ps(fmA2AttenParam * 0.2f);
        __m128 vecFmB1Level = _mm_set1_ps(fmB1AttenParam * 0.2f);
        __m128 vecFmB2Level = _mm_set1_ps(fmB2AttenParam * 0.2f);
        __m128 vecFmAVCACV = _mm_set1_ps(fmAVCAAttenParam * 0.1f);
        __m128 vecFmBVCACV = _mm_set1_ps(fmBVCAAttenParam * 0.1f);

        for (int c = 0; c < numActiveGroups; ++c) {
            const int g = c * 4;

            __m128 vecSync1 = sync1IsMono ? _mm_set1_ps(sync1In[0]) : _mm_load_ps(sync1In + g);
            __m128 vecSync2 = sync2IsMono ? _mm_set1_ps(sync2In[0]) : _mm_load_ps(sync2In + g);
            __m128 vecSync1Pls = _mm_and_ps(_mm_set1_ps(1.f),
                                            _mm_and_ps(_mm_cmple_ps(vecPrevSync1, _mm_set1_ps(0.f)),
                                                       _mm_cmpgt_ps(vecSync1, _mm_set1_ps(0.f))));
            __m128 vecSync2Pls = _mm_and_ps(_mm_set1_ps(1.f),
                                            _mm_and_ps(_mm_cmple_ps(vecPrevSync2, _mm_set1_ps(0.f)),
                                                       _mm_cmpgt_ps(vecSync2, _mm_set1_ps(0.f))));
            __m128 vecQuarterPhase = _mm_cmplt_ps(fromFloat4(osc[c].getPhasor()), _mm_set1_ps(0.25f));
            vecSync1Pls = _mm_switch_ps(vecSync1Pls, _mm_and_ps(vecSync1Pls, vecQuarterPhase), vecWeakSync1Flag);
            vecSync2Pls = _mm_switch_ps(vecSync2Pls, _mm_and_ps(vecSync2Pls, vecQuarterPhase), vecWeakSync2Flag);
            vecPrevSync1 = vecSync1;
            vecPrevSync2 = vecSync2;
            osc[c].sync(toFloat4(_mm_add_ps(vecSync1Pls, vecSync2Pls)));

            __m128 vecTrigger1 = gateInput1IsMono ? _mm_set1_ps(trigger1In[0]) : _mm_load_ps(trigger1In + g);
            __m128 vecTrigger2 = gateInput2IsMono ? _mm_set1_ps(trigger2In[0]) : _mm_load_ps(trigger2In + g);
            vecTrigger1 = _mm_mul_ps(vecTrigger1, _mm_set1_ps(0.1f));
            vecTrigger2 = _mm_mul_ps(vecTrigger2, _mm_set1_ps(0.1f));
            vecTrigger1 = _mm_switch_ps(_mm_and_ps(_mm_set1_ps(1.f), _mm_cmpgt_ps(vecTrigger1, _mm_set1_ps(0.f))),
                                        vecTrigger1, vecLpgVelocitySensitivityFlag);
            vecTrigger2 = _mm_switch_ps(_mm_and_ps(_mm_set1_ps(1.f), _mm_cmpgt_ps(vecTrigger2, _mm_set1_ps(0.f))),
                                        vecTrigger2, vecLpgVelocitySensitivityFlag);

            lpg[c].setAttack(valley::simd::Float4::load(attacks + g), lpgLongTime);
            lpg[c].setDecay(valley::simd::Float4::load(decays + g), lpgLongTime);
            lpg[c].setTriggerMode(lpgTriggerMode);

            __m128 vecFmA = fmA1IsMono ? _mm_set1_ps(fmA1In[0]) : _mm_load_ps(fmA1In + g);
            vecFmA = _mm_mul_ps(vecFmA, vecFmA1Level);
            vecFmA = _mm_add_ps(vecFmA,
                                _mm_mul_ps(fmA2IsMono ? _mm_set1_ps(fmA2In[0]) : _mm_load_ps(fmA2In + g),
                                           vecFmA2Level));
            __m128 vecFmAVCA = fmAVCAIsMono ? _mm_set1_ps(fmAVCAIn[0]) : _mm_load_ps(fmAVCAIn + g);
            vecFmAVCA = fmAVCAIsConnected ? _mm_mul_ps(vecFmAVCA, vecFmAVCACV) : _mm_set1_ps(1.f);
            vecFmA = _mm_mul_ps(vecFmA, vecFmAVCA);

            __m128 vecFmB = fmB1IsMono ? _mm_set1_ps(fmB1In[0]) : _mm_load_ps(fmB1In + g);
            vecFmB = _mm_mul_ps(vecFmB, vecFmB1Level);
            vecFmB = _mm_add_ps(vecFmB,
                                _mm_mul_ps(fmB2IsMono ? _mm_set1_ps(fmB2In[0]) : _mm_load_ps(fmB2In + g),
                                           vecFmB2Level));
            __m128 vecFmBVCA = fmBVCAIsMono ? _mm_set1_ps(fmBVCAIn[0]) : _mm_load_ps(fmBVCAIn + g);
            vecFmBVCA = fmBVCAIsConnected ? _mm_mul_ps(vecFmBVCA, vecFmBVCACV) : _mm_set1_ps(1.f);
            vecFmB = _mm_mul_ps(vecFmB, vecFmBVCA);

            __m128 vecFmSum = _mm_add_ps(vecFmA, vecFmB);
            __m128 vecFreq = _mm_load_ps(freqs + g);
            vecFreq = _mm_mul_ps(vecFreq, lfoModeEnabled ? _mm_set1_ps(0.01f) : _mm_set1_ps(1.f));
            vecFreq = _mm_mul_ps(vecFreq, zeroFreqEnabled ? _mm_set1_ps(0.f) : _mm_set1_ps(1.f));
            vecFreq = _mm_add_ps(vecFreq, trueFMEnabled ? _mm_mul_ps(vecFmSum, _mm_set1_ps(1000.f))
                                                        : _mm_set1_ps(0.f));

            __m128 vecInputPhase = trueFMEnabled ? _mm_set1_ps(0.f) : vecFmSum;
            vecInputPhase = _mm_add_ps(vecInputPhase,
                                       _mm_mul_ps(fromFloat4(osc[c].getOutput()), _mm_load_ps(skew + g)));
            osc[c].inputPhase = toFloat4(vecInputPhase);

            __m128 vecWave = _mm_clamp_ps(_mm_load_ps(waves + g), _mm_set1_ps(0.f), vecNumWavesInTable);
            __m128 vecShape = _mm_clamp_ps(_mm_load_ps(shapes + g), _mm_set1_ps(0.f), _mm_set1_ps(1.f));
            __m128 vecEnhance = _mm_clamp_ps(_mm_load_ps(enhances + g), _mm_set1_ps(0.f), _mm_set1_ps(1.f));

            osc[c].setFrequency(toFloat4(vecFreq));
            osc[c].mm_setScanPosition(toFloat4(vecWave));
            osc[c].setShape(toFloat4(vecShape));
            osc[c].tick();

            subOsc[c].setWave(valley::simd::Float4(subOscWaveParam));
            __m128 vecSubOscOut = fromFloat4(subOsc[c].process(osc[c].getOutput(), osc[c].getPhasor(),
                                                               osc[c].getEOCPulse(), osc[c].getStepSize(),
                                                               osc[c].getDirection()));
            __m128 vecPhasorOutput = _mm_add_ps(_mm_mul_ps(fromFloat4(osc[c].getPhasor()), _mm_set1_ps(-2.f)),
                                                _mm_set1_ps(1.f));
            __m128 vecShapedPhasorOutput = _mm_sub_ps(_mm_mul_ps(fromFloat4(osc[c].getShapedPhasor()), _mm_set1_ps(2.f)),
                                                      _mm_set1_ps(1.f));
            enhancer[c].insertAuxSignals(osc[c].getPhasor(), osc[c].getStepSize(),
                                         osc[c].getEOCPulse(), osc[c].getDirection());
            vecPhasorOutput = _mm_mul_ps(vecPhasorOutput, _mm_set1_ps(-5.f));
            __m128 vecPreEnhancerOutput = fromFloat4(osc[c].getOutput());
            __m128 vecMainOutput;

            if (swapEnhancerAndLPG) {
                __m128 vecLpgInput = _mm_add_ps(
                    vecPreEnhancerOutput,
                    _mm_mul_ps(vecSubOscOut, _mm_set1_ps(subOscLevelParam)));
                vecMainOutput = fromFloat4(lpg[c].process(
                    toFloat4(vecLpgInput),
                    toFloat4(_mm_clamp_ps(_mm_add_ps(vecTrigger1, vecTrigger2), _mm_set1_ps(0.f), _mm_set1_ps(1.f)))));
                vecPreEnhancerOutput = _mm_mul_ps(vecPreEnhancerOutput, _mm_set1_ps(5.f));
                vecMainOutput = fromFloat4(enhancer[c].process(toFloat4(vecMainOutput), toFloat4(vecEnhance)));
            } else {
                vecMainOutput = fromFloat4(enhancer[c].process(toFloat4(vecPreEnhancerOutput), toFloat4(vecEnhance)));
                vecPreEnhancerOutput = _mm_mul_ps(vecPreEnhancerOutput, _mm_set1_ps(5.f));
                __m128 vecLpgInput = _mm_add_ps(
                    vecMainOutput,
                    _mm_mul_ps(vecSubOscOut, _mm_set1_ps(subOscLevelParam)));
                vecMainOutput = fromFloat4(lpg[c].process(
                    toFloat4(vecLpgInput),
                    toFloat4(_mm_clamp_ps(_mm_add_ps(vecTrigger1, vecTrigger2), _mm_set1_ps(0.f), _mm_set1_ps(1.f)))));
            }

            vecMainOutput = _mm_mul_ps(vecMainOutput, minus12dB ? _mm_set1_ps(1.25f) : _mm_set1_ps(5.f));
            vecMainOutput = _mm_min_ps(_mm_max_ps(vecMainOutput, _mm_set1_ps(-10.f)), _mm_set1_ps(10.f));

            _mm_store_ps(outPhasor + g, vecPhasorOutput);
            _mm_store_ps(outEoc + g, _mm_mul_ps(fromFloat4(osc[c].getEOCPulse()), _mm_set1_ps(5.f)));
            _mm_store_ps(outShapedPhasor + g, _mm_mul_ps(vecShapedPhasorOutput, _mm_set1_ps(5.f)));
            rawOutDCBlock[c].process(toFloat4(vecPreEnhancerOutput)).store(outRaw + g);
            enhancerOutDCBlock[c].process(enhancer[c].output * valley::simd::Float4(5.f)).store(outEnhancer + g);
            _mm_store_ps(outSubOsc + g, _mm_mul_ps(vecSubOscOut, _mm_set1_ps(5.f)));
            mainOutDCBlock[c].process(toFloat4(vecMainOutput)).store(outMain + g);
            (lpg[c].env * valley::simd::Float4(10.f)).store(outEnvelope + g);
        }
    }

    void appendVoiceOutputs(std::vector<float>& dst) const {
        for (int v = 0; v < numActiveChannels; ++v) {
            dst.push_back(outPhasor[v]);
            dst.push_back(outEoc[v]);
            dst.push_back(outShapedPhasor[v]);
            dst.push_back(outRaw[v]);
            dst.push_back(outEnhancer[v]);
            dst.push_back(outSubOsc[v]);
            dst.push_back(outMain[v]);
            dst.push_back(outEnvelope[v]);
        }
    }
};

TEST_CASE("Golden Engine: Terrorform polyphonic signal chain + user bank ops") {
    std::vector<float> out;
    out.reserve(11000);

    // Scenario A: Polyphonic voices (1, 4, 6, 16) across ROM banks, deterministic phasor shapes,
    // TFormSubOsc wave morphing, normal vs swapped Enhancer/LPG across all 4 VecLPG::Modes.
    {
        HeapZeroInitBox<TerrorformSignalChain> tf(44100.0f);
        for (int v = 0; v < 16; ++v) {
            tf->voct1In[v] = -1.2f + 0.19f * static_cast<float>(v);
            tf->waveIn1[v] = 0.5f * static_cast<float>(v % 6);
            tf->shapeDepthIn1[v] = 0.4f * static_cast<float>(v % 5);
            tf->enhanceDepthIn1[v] = 0.35f * static_cast<float>((v + 2) % 5);
            tf->attackIn1[v] = 0.3f * static_cast<float>(v % 4);
            tf->decayIn1[v] = 0.4f * static_cast<float>((v + 1) % 4);
            tf->trigger1In[v] = 7.5f - 0.3f * static_cast<float>(v % 8);
        }
        tf->waveCV1Param = 0.4f;
        tf->shapeDepthCV1Param = 0.35f;
        tf->enhanceDepthCV1Param = 0.35f;
        tf->lpgAttackCV1Param = 0.3f;
        tf->lpgDecayCV1Param = 0.3f;
        tf->gateInput1IsMono = false;

        const std::array<int, 4> voiceCounts = {1, 4, 6, 16};
        const std::array<int, 4> romBanks = {0, 14, 31, 61};
        const std::array<int, 4> shapeTypes = {3, 5, 16, 25}; // TWIST, SINEWRAP, BUZZ_X4, SINE_UP_X4 (all non-warble)
        const std::array<int, 4> enhTypes = {0, 5, 7, 9};     // BITCRUSH, OVERDRIVE, SHARPEN, FOLD

        for (int b = 0; b < 4; ++b) {
            tf->voct1Channels = voiceCounts[b];
            tf->bankParam = static_cast<float>(romBanks[b]);
            tf->waveParam = 0.35f;
            tf->shapeTypeParam = static_cast<float>(shapeTypes[b]);
            tf->shapeDepthParam = 0.42f;
            tf->enhanceTypeParam = static_cast<float>(enhTypes[b]);
            tf->enhanceDepthParam = 0.48f;
            tf->postPMShapeParam = (b & 1) ? 1.f : 0.f;
            tf->swapSwitchParam = (b >= 2) ? 1.f : 0.f;        // Normal vs Swapped Enhancer/LPG!
            tf->lpgMode = b;                                   // BYPASS, VCA, FILTER, BOTH
            tf->lpgLongTimeSwitchParam = (b == 3) ? 1.f : 0.f;
            tf->lpgVelocitySwitchParam = (b >= 1) ? 1.f : 0.f;
            tf->lpgTriggerSwitchParam = (b == 2) ? 1.f : 0.f;
            tf->lpgAttackParam = 0.08f;
            tf->lpgDecayParam = 0.35f;
            tf->subOscWaveParam = 0.3f * static_cast<float>(b);
            tf->subOscLevelParam = 0.45f;
            tf->skewKnobParam = 0.35f;
            tf->minus12dB = (b == 3);
            tf->forceSlowRefreshNextSample();

            for (int s = 0; s < 32; ++s) {
                for (int v = 0; v < 16; ++v) {
                    tf->trigger1In[v] = (s < 16) ? (8.0f - 0.25f * static_cast<float>(v)) : 0.0f;
                }
                tf->process();
                if (s == 3 || s == 15 || s == 31) {
                    tf->appendVoiceOutputs(out);
                }
            }
        }
    }

    // Scenario B: Phase Modulation vs True FM + FM A/B VCA + polyphonic Dual Sync + Weak Sync 1 & 2
    {
        HeapZeroInitBox<TerrorformSignalChain> tf(44100.0f);
        tf->voct1Channels = 4;
        tf->bankParam = 10.f; // SINE_HARM
        tf->waveParam = 0.4f;
        tf->shapeTypeParam = 7.f; // HARMONICS_MODE
        tf->shapeDepthParam = 0.3f;
        tf->enhanceTypeParam = 6.f; // RING_MOD
        tf->enhanceDepthParam = 0.5f;
        tf->lpgMode = VecLPG::BOTH_MODE;
        tf->lpgAttackParam = 0.02f;
        tf->lpgDecayParam = 0.45f;
        tf->fmA1AttenParam = 0.75f;
        tf->fmA2AttenParam = 0.45f;
        tf->fmB1AttenParam = 0.60f;
        tf->fmAVCAAttenParam = 0.8f;
        tf->fmAVCAIsConnected = true;
        tf->fmBVCAIsConnected = false;
        tf->fmA1IsMono = false;
        tf->sync1IsMono = false;
        tf->sync2IsMono = true;
        tf->skewConnected = true;
        tf->skewKnobParam = 0.5f;

        for (int v = 0; v < 4; ++v) {
            tf->voct1In[v] = -0.5f + 0.45f * static_cast<float>(v);
            tf->skewIn[v] = -3.0f + 2.0f * static_cast<float>(v);
        }

        for (int fmPass = 0; fmPass < 2; ++fmPass) {
            tf->trueFMSwitchParam = static_cast<float>(fmPass); // 0 = PM, 1 = True FM (also triggers resetPhase!)
            tf->syncChoice = (fmPass == 0) ? ScanningQuadOsc::FIFTH_SYNC : ScanningQuadOsc::RISE_A_SYNC;
            tf->weakSync1SwitchParam = (fmPass == 1) ? 1.f : 0.f;
            tf->weakSync2SwitchParam = (fmPass == 0) ? 1.f : 0.f;
            tf->forceSlowRefreshNextSample();

            for (int s = 0; s < 48; ++s) {
                const float t = static_cast<float>(s);
                tf->fmA2In[0] = 2.5f * std::cos(0.28f * t);
                tf->fmB1In[0] = 1.8f * std::sin(0.41f * t);
                tf->fmAVCAIn[0] = 6.0f + 3.0f * std::sin(0.11f * t);
                tf->sync2In[0] = (s == 18 || s == 36) ? 5.0f : 0.0f;
                tf->trigger1In[0] = (s < 28) ? 8.0f : 0.0f;
                for (int v = 0; v < 4; ++v) {
                    tf->fmA1In[v] = 3.5f * std::sin(0.22f * t + 0.4f * static_cast<float>(v));
                    tf->sync1In[v] = ((s + v * 5) % 19 == 0) ? 5.0f : -1.0f;
                }
                tf->process();
                if ((s % 12) == 11) {
                    tf->appendVoiceOutputs(out);
                }
            }
        }
    }

    // Scenario C: User wavetable bank ops (clearUserWaveTables, populate, cloneBank slice,
    // moveBank, clearBank, defragmentBanks) + synthesis from user banks across remaining
    // VecEnhancer modes (including int32 BIT_AND=2 & BIT_XOR=3 on safe [-0.82, 0.82] user waves!)
    // + LFO/zeroFreq modes + 48 kHz.
    {
        HeapZeroInitBox<TerrorformSignalChain> tf(48000.0f);
        tf->clearUserWaveTables();

        // Populate bank 3 with 6 distinct waves bounded in [-0.82f, 0.82f]
        tf->userWaveTableFilled[3] = true;
        tf->userWaveTableSizes[3] = 6;
        tf->userWaveTableWavelengths[3] = TerrorformSignalChain::kWavelengthCap;
        tf->userWaveTableNames[3] = "USER_SYNTH_A";
        for (int w = 0; w < 6; ++w) {
            for (int j = 0; j < TerrorformSignalChain::kWavelengthCap; ++j) {
                const float ph = (2.0f * kPiF * static_cast<float>(j)) /
                                 static_cast<float>(TerrorformSignalChain::kWavelengthCap);
                tf->userWaveTableData[3][w * TerrorformSignalChain::kWavelengthCap + j] =
                    0.52f * std::sin(ph * static_cast<float>(w + 1)) +
                    0.26f * std::cos(ph * static_cast<float>(2 * w + 1));
            }
        }

        // Clone waves [2..4] (3 waves) of bank 3 into bank 9
        tf->cloneBank(3, 9, 2, 4);
        CHECK(tf->userWaveTableFilled[9]);
        CHECK(tf->userWaveTableSizes[9] == 3);
        CHECK(tf->userWaveTableNames[9] == "USER_SYNTH_A");

        // Move bank 9 -> bank 12 (clears bank 9)
        tf->moveBank(9, 12);
        CHECK(!tf->userWaveTableFilled[9]);
        CHECK(tf->userWaveTableFilled[12]);
        CHECK(tf->userWaveTableSizes[12] == 3);

        // Populate bank 20, clear bank 3, then defragment -> bank 12 moves to 0, bank 20 moves to 1!
        tf->userWaveTableFilled[20] = true;
        tf->userWaveTableSizes[20] = 2;
        tf->userWaveTableWavelengths[20] = TerrorformSignalChain::kWavelengthCap;
        tf->userWaveTableNames[20] = "USER_SYNTH_B";
        for (int w = 0; w < 2; ++w) {
            for (int j = 0; j < TerrorformSignalChain::kWavelengthCap; ++j) {
                const float ph = (2.0f * kPiF * static_cast<float>(j)) /
                                 static_cast<float>(TerrorformSignalChain::kWavelengthCap);
                tf->userWaveTableData[20][w * TerrorformSignalChain::kWavelengthCap + j] =
                    0.75f * std::sin(ph * static_cast<float>(w + 2) + 0.3f);
            }
        }
        tf->clearBank(3);
        tf->defragmentBanks();
        CHECK(tf->userWaveTableFilled[0]);
        CHECK(tf->userWaveTableNames[0] == "USER_SYNTH_A");
        CHECK(tf->userWaveTableSizes[0] == 3);
        CHECK(tf->userWaveTableFilled[1]);
        CHECK(tf->userWaveTableNames[1] == "USER_SYNTH_B");
        CHECK(tf->userWaveTableSizes[1] == 2);
        CHECK(!tf->userWaveTableFilled[12]);
        CHECK(!tf->userWaveTableFilled[20]);

        // Synthesize 4 polyphonic voices from defragmented user banks 0 and 1 across remaining
        // VecEnhancer modes: QUANTIZE(1), BIT_AND(2), BIT_XOR(3), BIT_AND_FLOAT(4), SINE(8), MIRROR(10)
        tf->userBankSwitchParam = 1.0f;
        tf->voct1Channels = 4;
        for (int v = 0; v < 4; ++v) {
            tf->voct1In[v] = -0.75f + 0.55f * static_cast<float>(v);
        }

        const std::array<int, 6> remainingEnhModes = {1, 2, 3, 4, 8, 10};
        for (size_t eIdx = 0; eIdx < remainingEnhModes.size(); ++eIdx) {
            tf->bankParam = static_cast<float>(eIdx & 1u); // User bank 0 or 1
            tf->waveParam = 0.5f;
            tf->shapeTypeParam = static_cast<float>(eIdx); // BEND, TILT, LEAN, TWIST, WRAP, SINEWRAP
            tf->shapeDepthParam = 0.35f;
            tf->enhanceTypeParam = static_cast<float>(remainingEnhModes[eIdx]);
            tf->enhanceDepthParam = 0.55f;
            tf->swapSwitchParam = (eIdx & 1u) ? 1.f : 0.f;
            tf->lpgMode = VecLPG::VCA_MODE;
            tf->lfoSwitchParam = (eIdx == 5) ? 1.f : 0.f;
            tf->zeroSwitchParam = (eIdx == 4) ? 1.f : 0.f;
            tf->trigger1In[0] = 10.f;
            tf->forceSlowRefreshNextSample();

            for (int s = 0; s < 24; ++s) {
                tf->process();
                if (s == 11 || s == 23) {
                    tf->appendVoiceOutputs(out);
                }
            }
        }
    }

    valley::test::checkGolden(goldenPath("engine_terrorform.bin"), out, 0.0f);

    // Stochastic WARBLE_MODE (shapeTypeParam = 8 -> phasorShapeMap[8] == WARBLE_MODE):
    // Verify finiteness, output bounds, and non-degeneracy without capturing RNG bytes.
    {
        HeapZeroInitBox<TerrorformSignalChain> tf(44100.0f);
        tf->voct1Channels = 4;
        tf->bankParam = 0.f;
        tf->shapeTypeParam = 8.f; // WARBLE_MODE
        tf->shapeDepthParam = 0.75f;
        tf->enhanceTypeParam = 5.f;
        tf->enhanceDepthParam = 0.4f;
        tf->lpgMode = VecLPG::BYPASS_MODE;
        for (int v = 0; v < 4; ++v) {
            tf->voct1In[v] = 0.25f * static_cast<float>(v);
        }
        tf->forceSlowRefreshNextSample();

        float maxAbsMain = 0.f;
        for (int s = 0; s < 96; ++s) {
            tf->process();
            for (int v = 0; v < 4; ++v) {
                REQUIRE(std::isfinite(tf->outPhasor[v]));
                REQUIRE(std::isfinite(tf->outShapedPhasor[v]));
                REQUIRE(std::isfinite(tf->outRaw[v]));
                REQUIRE(std::isfinite(tf->outMain[v]));
                CHECK(std::fabs(tf->outMain[v]) <= 11.0f);
                maxAbsMain = std::max(maxAbsMain, std::fabs(tf->outMain[v]));
            }
        }
        CHECK(maxAbsMain > 0.1f);
    }
}

} // namespace
