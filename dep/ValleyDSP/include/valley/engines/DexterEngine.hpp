#pragma once

#include <cstddef>
#include <vector>
#include <valley/engines/Chords.hpp>
#include <valley/engines/DexterCore.hpp>
#include <valley/engines/DexterRoutingMatrix.hpp>
#include <valley/rom/DexterWavetableROM.hpp>
#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>
#include <valley/utilities/Utilities.hpp>

class DexterEngine {
public:
    static constexpr unsigned long kNumShapeModes = 12;
    static constexpr unsigned long kNumSyncModes = 15;
    static constexpr int kNumModSlots = 4;
    static constexpr int kNumMultiples = 27;

    enum OutputIds {
        A_LEFT_OUTPUT,
        A_RIGHT_OUTPUT,
        OP_1_OUTPUT,
        OP_2_OUTPUT,
        OP_3_OUTPUT,
        OP_4_OUTPUT,
        B_OUTPUT,
        NUM_OUTPUTS
    };

    explicit DexterEngine(float sampleRate = 44100.f);
    DexterEngine(const DexterEngine&) = delete;
    DexterEngine& operator=(const DexterEngine&) = delete;

    void setSampleRate(float sampleRate);
    void resetPhase();
    void setResetPhaseInput(bool high);

    void setMasterLFO(bool enabled);
    bool getMasterLFO() const;

    void setSyncSource(DexterCore::OpSyncSource source);
    DexterCore::OpSyncSource getSyncSource() const;

    void setIndivBOutputs(bool enabled);
    bool getIndivBOutputs() const;

    void setVoiceAPitch(int octaveKnob, float coarseKnob, float fineKnob, float voctCV);
    void setVoiceBPitch(int octaveKnob, float coarseKnob, float fineKnob, float voctCV);

    void setChord(int chordKnob, float chordCV, float chordDepthKnob);
    void setInversion(int invertKnob, float invertCV, float invertDepthKnob, bool fullInversionEnabled);
    void setDetune(float detuneKnob, float detuneCV, float detuneDepthKnob);

    void setAlgorithm(float algoKnob, float algoCV, float algoDepthKnob);
    int getAlgorithm() const;
    int getCurrentChord() const;
    size_t getChordSize() const;

    void setFeedback(float feedbackKnob, float feedbackCV, float feedbackDepthKnob);
    void setBrightness(float brightnessKnob, float brightnessCV, float brightnessDepthKnob);
    void setAllShape(float allShapeKnob, float shapeCV, float allShapeDepthKnob);

    void setOpPitch(size_t op, float coarseKnob, float fineKnob,
                    float pitchCV1, float pitchCV1Depth,
                    float pitchCV2, float pitchCV2Depth);
    void setOpMultiple(size_t op, int multipleKnob);
    void setOpWaveBank(size_t op, int bankKnob);
    void setOpWave(size_t op, float waveKnob,
                   float waveCV1, float waveCV1Atten,
                   float waveCV2, float waveCV2Atten);
    void setOpShape(size_t op, float shapeKnob,
                    float shapeCV1, float shapeCV1Atten,
                    float shapeCV2, float shapeCV2Atten);
    void setOpLevel(size_t op, float levelKnob,
                    float levelCV1, float levelCV1Atten,
                    float levelCV2, float levelCV2Atten);

    void setOpShapeMode(size_t op, int menuShapeMode);
    void setOpSyncMode(size_t op, int menuSyncMode);
    void setOpPostShape(size_t op, bool enabled);
    void setOpSync(size_t op, bool enabled);
    void setOpWeakSync(size_t op, bool enabled);
    void setOpLFO(size_t op, bool enabled);
    void setOpPreFade(size_t op, bool enabled);

    void setOpModSlot(size_t op, int slot,
                      DexterRoutingMatrix::Destination dest,
                      float depth, float cvVolts, bool connected);

    void process(bool aRightConnected = true);

    float getOutput(int outputId) const;
    float getALeftOutput() const;
    float getARightOutput() const;
    float getOpOutput(size_t op) const;
    float getBOutput() const;

private:
    void makeChord(float chord, float invert);

    DexterCore::OpSyncSource opSyncSource = DexterCore::PARENT_SYNC_SOURCE;
    DexterCore coreA;
    DexterCore coreB;
    DexterRoutingMatrix modMatrix[DexterCore::kNumOperators];

    alignas(16) float pLeftOut[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pRightOut[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pOP1[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pOP2[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pOP3[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pOP4[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pBOut[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float pOpPitches[8] = {0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f};

    valley::simd::Float4 leftOutVec;
    valley::simd::Float4 rightOutVec;
    valley::simd::Float4 zerosVec;

    valley::simd::Mask4 v0000;
    valley::simd::Mask4 v0001;
    valley::simd::Mask4 v0011;
    valley::simd::Mask4 v0111;
    valley::simd::Mask4 v1111;
    valley::simd::Mask4 v0010;
    valley::simd::Mask4 v0110;
    valley::simd::Mask4 v1110;
    valley::simd::Mask4 bOutMaskVec;

    valley::simd::Mask4 lowChordMaskTableVec[7];
    valley::simd::Mask4 highChordMaskTableVec[7];
    valley::simd::Mask4 lowChordMaskVec;
    valley::simd::Mask4 highChordMaskVec;

    valley::simd::Float4 lowLeftGainTableVec[7];
    valley::simd::Float4 lowRightGainTableVec[7];
    valley::simd::Float4 highLeftGainTableVec[7];
    valley::simd::Float4 highRightGainTableVec[7];
    valley::simd::Float4 lowLeftGainVec;
    valley::simd::Float4 lowRightGainVec;
    valley::simd::Float4 highLeftGainVec;
    valley::simd::Float4 highRightGainVec;

    valley::simd::Float4 opLowPitchVec[DexterCore::kNumOperators];
    valley::simd::Float4 opHighPitchVec[DexterCore::kNumOperators];
    valley::simd::Float4 opLowFreqVec[DexterCore::kNumOperators];
    valley::simd::Float4 opHighFreqVec[DexterCore::kNumOperators];

    float multiples[kNumMultiples] = {
        0.125f, 0.25f, 0.5f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f,
        7.f, 8.f, 9.f, 10.f, 11.f, 12.f, 13.f, 14.f, 15.f,
        16.f, 17.f, 18.f, 19.f, 20.f, 21.f, 22.f, 23.f, 24.f
    };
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
    bool indivBOutputs = false;

    bool resetPhaseInputHigh = false;
    bool resetPhaseState = false;
    bool masterLFO = false;

    int octaveAKnob = 3;
    int octaveBKnob = 3;
    float coreACoarseKnob = 0.f;
    float coreAFineKnob = 0.f;
    float coreBCoarseKnob = 0.f;
    float coreBFineKnob = 0.f;
    float aVOctCV = 0.f;
    float bVOctCV = 0.f;

    float chordCV = 0.f;
    float chordDepthKnob = 0.f;
    float invertCV = 0.f;
    float invertDepthKnob = 0.f;
    float detuneCV = 0.f;
    float detuneKnob = 0.f;
    float detuneDepthKnob = 0.f;
    float algoCV = 0.f;
    float algoKnob = 0.f;
    float algoDepthKnob = 0.f;
    float feedbackCV = 0.f;
    float feedbackKnob = 0.f;
    float feedbackDepthKnob = 0.f;
    float brightnessCV = 0.f;
    float brightnessKnob = 0.f;
    float brightnessDepthKnob = 0.f;
    float shapeCV = 0.f;
    float allShapeKnob = 0.f;
    float allShapeDepthKnob = 0.f;

    int algo = 0;
    float brightness = 0.f;
    float feedback = 0.f;
    float allShape = 0.f;

    float opCoarseKnob[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opFineKnob[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opPitchCV1[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opPitchCV1Knob[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opPitchCV2[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opPitchCV2Knob[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    int opMultipleKnob[DexterCore::kNumOperators] = {3, 3, 3, 3};
    int opWaveBankKnob[DexterCore::kNumOperators] = {0, 0, 0, 0};
    float opWaveKnob[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opWaveCV1[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opWaveCV1Atten[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opWaveCV2[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opWaveCV2Atten[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opShapeKnob[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opShapeCV1[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opShapeCV1Atten[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opShapeCV2[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opShapeCV2Atten[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opLevelKnob[DexterCore::kNumOperators] = {1.f, 0.f, 0.f, 0.f};
    float opLevelCV1[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opLevelCV1Atten[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opLevelCV2[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opLevelCV2Atten[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};

    DexterRoutingMatrix::Destination opModAssign[DexterCore::kNumOperators][kNumModSlots] = {
        {DexterRoutingMatrix::PITCH_DEST, DexterRoutingMatrix::PITCH_DEST,
         DexterRoutingMatrix::PITCH_DEST, DexterRoutingMatrix::PITCH_DEST},
        {DexterRoutingMatrix::PITCH_DEST, DexterRoutingMatrix::PITCH_DEST,
         DexterRoutingMatrix::PITCH_DEST, DexterRoutingMatrix::PITCH_DEST},
        {DexterRoutingMatrix::PITCH_DEST, DexterRoutingMatrix::PITCH_DEST,
         DexterRoutingMatrix::PITCH_DEST, DexterRoutingMatrix::PITCH_DEST},
        {DexterRoutingMatrix::PITCH_DEST, DexterRoutingMatrix::PITCH_DEST,
         DexterRoutingMatrix::PITCH_DEST, DexterRoutingMatrix::PITCH_DEST}
    };
    float opModDepth[DexterCore::kNumOperators][kNumModSlots] = {};
    float opModCV[DexterCore::kNumOperators][kNumModSlots] = {};
    bool opModConnected[DexterCore::kNumOperators][kNumModSlots] = {};

    int opMenuShapeMode[DexterCore::kNumOperators] = {0, 0, 0, 0};
    int opMenuSyncMode[DexterCore::kNumOperators] = {0, 0, 0, 0};
    float opButtonSync[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opButtonWeakSync[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opButtonPostShape[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opButtonLFO[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opButtonPreFade[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};

    bool opSync[DexterCore::kNumOperators] = {false, false, false, false};
    bool opWeakSync[DexterCore::kNumOperators] = {false, false, false, false};
    bool opPostShape[DexterCore::kNumOperators] = {false, false, false, false};
    int opShapeMode[DexterCore::kNumOperators] = {0, 0, 0, 0};
    int opSyncMode[DexterCore::kNumOperators] = {0, 0, 0, 0};

    float opPitch[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opLevel[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opWave[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    float opShape[DexterCore::kNumOperators] = {0.f, 0.f, 0.f, 0.f};
    int opWaveBank[DexterCore::kNumOperators] = {0, 0, 0, 0};

    float outputs[NUM_OUTPUTS] = {};
};
