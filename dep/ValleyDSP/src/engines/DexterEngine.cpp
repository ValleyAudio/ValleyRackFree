#include <valley/engines/DexterEngine.hpp>

using valley::simd::Float4;
using valley::simd::Mask4;

DexterEngine::DexterEngine(float sampleRate) {
    // Forward logical lane order: (lane_0, lane_1, lane_2, lane_3).
    // coreA lane_0 is Voice B; coreA lanes 1..3 and coreB lanes 0..3 hold Chord notes 0..6.
    v0000 = Mask4::zero();
    v0001 = Mask4(true, false, false, false);
    v0011 = Mask4(true, true, false, false);
    v0111 = Mask4(true, true, true, false);
    v1111 = Mask4::allTrue();

    v0010 = Mask4(false, true, false, false);
    v0110 = Mask4(false, true, true, false);
    v1110 = Mask4(false, true, true, true);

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

    // Forward logical lane order: Float4(e0, e1, e2, e3).
    lowLeftGainTableVec[0] = Float4(0.f, 1.f, 0.f,    0.f);
    lowLeftGainTableVec[1] = Float4(0.f, 1.f, 0.f,    0.f);
    lowLeftGainTableVec[2] = Float4(0.f, 1.f, 0.5f,   0.f);
    lowLeftGainTableVec[3] = Float4(0.f, 1.f, 0.666f, 0.333f);
    lowLeftGainTableVec[4] = Float4(0.f, 1.f, 0.75f,  0.5f);
    lowLeftGainTableVec[5] = Float4(0.f, 1.f, 0.8f,   0.6f);
    lowLeftGainTableVec[6] = Float4(0.f, 1.f, 0.833f, 0.666f);

    lowRightGainTableVec[0] = Float4(0.f, 1.f, 0.f,    0.f);
    lowRightGainTableVec[1] = Float4(0.f, 0.f, 1.f,    0.f);
    lowRightGainTableVec[2] = Float4(0.f, 0.f, 0.5f,   1.f);
    lowRightGainTableVec[3] = Float4(0.f, 0.f, 0.333f, 0.666f);
    lowRightGainTableVec[4] = Float4(0.f, 0.f, 0.25f,  0.5f);
    lowRightGainTableVec[5] = Float4(0.f, 0.f, 0.2f,   0.4f);
    lowRightGainTableVec[6] = Float4(0.f, 0.f, 0.166f, 0.333f);

    highLeftGainTableVec[0] = Float4(0.f,   0.f,    0.f,    0.f);
    highLeftGainTableVec[1] = Float4(0.f,   0.f,    0.f,    0.f);
    highLeftGainTableVec[2] = Float4(0.f,   0.f,    0.f,    0.f);
    highLeftGainTableVec[3] = Float4(0.f,   0.f,    0.f,    0.f);
    highLeftGainTableVec[4] = Float4(0.25f, 0.f,    0.f,    0.f);
    highLeftGainTableVec[5] = Float4(0.4f,  0.2f,   0.f,    0.f);
    highLeftGainTableVec[6] = Float4(0.5f,  0.333f, 0.166f, 0.f);

    highRightGainTableVec[0] = Float4(0.f,   0.f,    0.f,    0.f);
    highRightGainTableVec[1] = Float4(0.f,   0.f,    0.f,    0.f);
    highRightGainTableVec[2] = Float4(0.f,   0.f,    0.f,    0.f);
    highRightGainTableVec[3] = Float4(1.f,   0.f,    0.f,    0.f);
    highRightGainTableVec[4] = Float4(0.75f, 1.f,    0.f,    0.f);
    highRightGainTableVec[5] = Float4(0.6f,  0.8f,   1.f,    0.f);
    highRightGainTableVec[6] = Float4(0.5f,  0.666f, 0.833f, 1.f);

    lowLeftGainVec = lowLeftGainTableVec[0];
    lowRightGainVec = lowRightGainTableVec[0];
    highLeftGainVec = highLeftGainTableVec[0];
    highRightGainVec = highRightGainTableVec[0];

    zerosVec = Float4::zero();
    leftOutVec = zerosVec;
    rightOutVec = zerosVec;

    for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
        opLowPitchVec[op] = zerosVec;
        opHighPitchVec[op] = zerosVec;
        opLowFreqVec[op] = Float4(440.f);
        opHighFreqVec[op] = Float4(440.f);
    }

    chordNotes = chords[0].getNotes();
    setSampleRate(sampleRate);
}

void DexterEngine::setSampleRate(float sampleRate) {
    coreA.setSampleRate(sampleRate);
    coreB.setSampleRate(sampleRate);
}

void DexterEngine::resetPhase() {
    coreA.resetPhase();
    coreB.resetPhase();
}

void DexterEngine::setResetPhaseInput(bool high) {
    resetPhaseInputHigh = high;
}

void DexterEngine::setMasterLFO(bool enabled) {
    masterLFO = enabled;
}

bool DexterEngine::getMasterLFO() const {
    return masterLFO;
}

void DexterEngine::setSyncSource(DexterCore::OpSyncSource source) {
    opSyncSource = source;
}

DexterCore::OpSyncSource DexterEngine::getSyncSource() const {
    return opSyncSource;
}

void DexterEngine::setIndivBOutputs(bool enabled) {
    indivBOutputs = enabled;
}

bool DexterEngine::getIndivBOutputs() const {
    return indivBOutputs;
}

void DexterEngine::setVoiceAPitch(int octaveKnob, float coarseKnob, float fineKnob, float voctCV) {
    octaveAKnob = octaveKnob;
    coreACoarseKnob = coarseKnob;
    coreAFineKnob = fineKnob;
    aVOctCV = voctCV;
}

void DexterEngine::setVoiceBPitch(int octaveKnob, float coarseKnob, float fineKnob, float voctCV) {
    octaveBKnob = octaveKnob;
    coreBCoarseKnob = coarseKnob;
    coreBFineKnob = fineKnob;
    bVOctCV = voctCV;
}

void DexterEngine::setChord(int newChordKnob, float newChordCV, float newChordDepthKnob) {
    chordKnob = newChordKnob;
    chordCV = newChordCV;
    chordDepthKnob = newChordDepthKnob;
}

void DexterEngine::setInversion(int newInvertKnob, float newInvertCV, float newInvertDepthKnob,
                                bool fullInversionEnabled) {
    invertKnob = newInvertKnob;
    invertCV = newInvertCV;
    invertDepthKnob = newInvertDepthKnob;
    buttonFullInversion = fullInversionEnabled ? 1 : 0;
}

void DexterEngine::setDetune(float newDetuneKnob, float newDetuneCV, float newDetuneDepthKnob) {
    detuneKnob = newDetuneKnob;
    detuneCV = newDetuneCV;
    detuneDepthKnob = newDetuneDepthKnob;
}

void DexterEngine::setAlgorithm(float newAlgoKnob, float newAlgoCV, float newAlgoDepthKnob) {
    algoKnob = newAlgoKnob;
    algoCV = newAlgoCV;
    algoDepthKnob = newAlgoDepthKnob;
}

int DexterEngine::getAlgorithm() const {
    return algo;
}

int DexterEngine::getCurrentChord() const {
    return currentChord;
}

size_t DexterEngine::getChordSize() const {
    return chordNotes.size();
}

void DexterEngine::setFeedback(float newFeedbackKnob, float newFeedbackCV, float newFeedbackDepthKnob) {
    feedbackKnob = newFeedbackKnob;
    feedbackCV = newFeedbackCV;
    feedbackDepthKnob = newFeedbackDepthKnob;
}

void DexterEngine::setBrightness(float newBrightnessKnob, float newBrightnessCV, float newBrightnessDepthKnob) {
    brightnessKnob = newBrightnessKnob;
    brightnessCV = newBrightnessCV;
    brightnessDepthKnob = newBrightnessDepthKnob;
}

void DexterEngine::setAllShape(float newAllShapeKnob, float newShapeCV, float newAllShapeDepthKnob) {
    allShapeKnob = newAllShapeKnob;
    shapeCV = newShapeCV;
    allShapeDepthKnob = newAllShapeDepthKnob;
}

void DexterEngine::setOpPitch(size_t op, float coarseKnob, float fineKnob,
                              float pitchCV1, float pitchCV1Depth,
                              float pitchCV2, float pitchCV2Depth) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opCoarseKnob[op] = coarseKnob;
    opFineKnob[op] = fineKnob;
    opPitchCV1[op] = pitchCV1;
    opPitchCV1Knob[op] = pitchCV1Depth;
    opPitchCV2[op] = pitchCV2;
    opPitchCV2Knob[op] = pitchCV2Depth;
}

void DexterEngine::setOpMultiple(size_t op, int multipleKnob) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opMultipleKnob[op] = multipleKnob;
}

void DexterEngine::setOpWaveBank(size_t op, int bankKnob) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opWaveBankKnob[op] = bankKnob;
}

void DexterEngine::setOpWave(size_t op, float waveKnob,
                             float waveCV1, float waveCV1Atten,
                             float waveCV2, float waveCV2Atten) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opWaveKnob[op] = waveKnob;
    opWaveCV1[op] = waveCV1;
    opWaveCV1Atten[op] = waveCV1Atten;
    opWaveCV2[op] = waveCV2;
    opWaveCV2Atten[op] = waveCV2Atten;
}

void DexterEngine::setOpShape(size_t op, float shapeKnob,
                              float shapeCV1, float shapeCV1Atten,
                              float shapeCV2, float shapeCV2Atten) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opShapeKnob[op] = shapeKnob;
    opShapeCV1[op] = shapeCV1;
    opShapeCV1Atten[op] = shapeCV1Atten;
    opShapeCV2[op] = shapeCV2;
    opShapeCV2Atten[op] = shapeCV2Atten;
}

void DexterEngine::setOpLevel(size_t op, float levelKnob,
                              float levelCV1, float levelCV1Atten,
                              float levelCV2, float levelCV2Atten) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opLevelKnob[op] = levelKnob;
    opLevelCV1[op] = levelCV1;
    opLevelCV1Atten[op] = levelCV1Atten;
    opLevelCV2[op] = levelCV2;
    opLevelCV2Atten[op] = levelCV2Atten;
}

void DexterEngine::setOpShapeMode(size_t op, int menuShapeMode) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opMenuShapeMode[op] = menuShapeMode;
}

void DexterEngine::setOpSyncMode(size_t op, int menuSyncMode) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opMenuSyncMode[op] = menuSyncMode;
}

void DexterEngine::setOpPostShape(size_t op, bool enabled) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opButtonPostShape[op] = enabled ? 1.f : 0.f;
}

void DexterEngine::setOpSync(size_t op, bool enabled) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opButtonSync[op] = enabled ? 1.f : 0.f;
}

void DexterEngine::setOpWeakSync(size_t op, bool enabled) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opButtonWeakSync[op] = enabled ? 1.f : 0.f;
}

void DexterEngine::setOpLFO(size_t op, bool enabled) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opButtonLFO[op] = enabled ? 1.f : 0.f;
}

void DexterEngine::setOpPreFade(size_t op, bool enabled) {
    if (op >= DexterCore::kNumOperators) {
        return;
    }
    opButtonPreFade[op] = enabled ? 1.f : 0.f;
}

void DexterEngine::setOpModSlot(size_t op, int slot,
                                DexterRoutingMatrix::Destination dest,
                                float depth, float cvVolts, bool connected) {
    if (op >= DexterCore::kNumOperators || slot < 0 || slot >= kNumModSlots) {
        return;
    }
    const int clampedDest = clip(static_cast<int>(dest), 0,
                                 static_cast<int>(DexterRoutingMatrix::NUM_DESTS) - 1);
    opModAssign[op][slot] = static_cast<DexterRoutingMatrix::Destination>(clampedDest);
    opModDepth[op][slot] = depth;
    opModCV[op][slot] = cvVolts;
    opModConnected[op][slot] = connected;
}

void DexterEngine::makeChord(float chord, float invert) {
    currentChord = clip(static_cast<int>(static_cast<Chords>(chord)), 0, static_cast<int>(NUM_CHORDS) - 1);
    invDepth = static_cast<int>(invert);

    chordNotes = chords[currentChord].getNotes();
    invertNotes(chordNotes, static_cast<int>(invert), fullInversion != 0);
    detuneNotes(chordNotes, chordDetune);

    for (auto& n : chordNotes) {
        n /= 12.f;
    }
}

void DexterEngine::process(bool aRightConnected) {
    chordParam = static_cast<float>(chordKnob) +
                 (chordCV * chordDepthKnob * static_cast<float>(NUM_CHORDS - 1));
    chordParam = clip(chordParam, 0.f, static_cast<float>(NUM_CHORDS) - 1.f);

    chordDetuneParam = detuneKnob + detuneCV * detuneDepthKnob;
    chordDetuneParam = clip(chordDetuneParam, 0.f, 1.f) * -0.1f;

    invDepthParam = invertKnob + static_cast<int>(invertCV * invertDepthKnob) - 10;
    invDepthParam = clip(invDepthParam, -10, 10);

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
        for (int r = 0; r < kNumModSlots; ++r) {
            modMatrix[op].setRowDestination(r, opModAssign[op][r]);
            modMatrix[op].setRowDepth(r, opModDepth[op][r]);
        }
    }

    if (resetPhaseInputHigh) {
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

    brightness = clip(brightnessKnob + brightnessCV * brightnessDepthKnob, -1.f, 1.f);
    allShape = allShapeKnob + shapeCV * allShapeDepthKnob;

    const float aPitch = static_cast<float>(octaveAKnob - 3) + coreACoarseKnob + coreAFineKnob + aVOctCV;
    const float bPitch = static_cast<float>(octaveBKnob - 3) + coreBCoarseKnob + coreBFineKnob + bVOctCV;

    for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
        for (int r = 0; r < kNumModSlots; ++r) {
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
        multiple = clip(multiple, 0, kNumMultiples - 1);

        pOpPitches[0] = opPitch[op] + bPitch;
        for (size_t i = 0; i < chordNotes.size(); ++i) {
            pOpPitches[i + 1] = opPitch[op] + aPitch + chordNotes[i];
        }

        opLowPitchVec[op] = Float4::load(pOpPitches);
        opHighPitchVec[op] = Float4::load(pOpPitches + 4);
        opLowFreqVec[op] = valley::simd::pitchToFreq(opLowPitchVec[op]);
        opHighFreqVec[op] = valley::simd::pitchToFreq(opHighPitchVec[op]);
        opLowFreqVec[op] = opLowFreqVec[op] * Float4(multiples[multiple]);
        opHighFreqVec[op] = opHighFreqVec[op] * Float4(multiples[multiple]);

        if (masterLFO || opButtonLFO[op] > 0.f) {
            opLowFreqVec[op] = opLowFreqVec[op] * Float4(0.01f);
            opHighFreqVec[op] = opHighFreqVec[op] * Float4(0.01f);
        }
    }

    for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
        opWaveBank[op] = static_cast<int>(
            static_cast<float>(opWaveBankKnob[op]) +
            modMatrix[op].getDestinationValue(DexterRoutingMatrix::WAVE_BANK_DEST));
        opWaveBank[op] = clip(opWaveBank[op], 0, valley::rom::kNumDexterWavetables - 1);

        opWave[op] = opWaveKnob[op];
        opWave[op] += opWaveCV1[op] * (opWaveCV1Atten[op] * 0.1f);
        opWave[op] += opWaveCV2[op] * (opWaveCV2Atten[op] * 0.1f);
        opWave[op] += modMatrix[op].getDestinationValue(DexterRoutingMatrix::WAVE_POS_DEST);
        opWave[op] = clip(opWave[op], 0.f, 1.f);

        opShape[op] = opShapeKnob[op] + allShape;
        opShape[op] += opShapeCV1[op] * (opShapeCV1Atten[op] * 0.1f);
        opShape[op] += opShapeCV2[op] * (opShapeCV2Atten[op] * 0.1f);
        opShape[op] += modMatrix[op].getDestinationValue(DexterRoutingMatrix::SHAPE_DEST);
        opShape[op] = clip(opShape[op], -1.f, 1.f);

        opLevel[op] = opLevelKnob[op] + opLevelCV1[op] * (opLevelCV1Atten[op] * 0.1f);
        opLevel[op] += opLevelCV2[op] * (opLevelCV2Atten[op] * 0.1f);
        opLevel[op] += modMatrix[op].getDestinationValue(DexterRoutingMatrix::LEVEL_DEST);
        opLevel[op] = clip(opLevel[op], 0.f, 1.0f);
    }

    for (size_t op = 0; op < DexterCore::kNumOperators; ++op) {
        coreA.setFrequency(op, opLowFreqVec[op]);
        coreB.setFrequency(op, opHighFreqVec[op]);

        coreA.setWavebank(op, opWaveBank[op]);
        coreB.setWavebank(op, opWaveBank[op]);
        coreA.setWavePosition(op, opWave[op]);
        coreB.setWavePosition(op, opWave[op]);

        const int sm = clip(
            static_cast<int>(static_cast<float>(opMenuShapeMode[op]) +
                             modMatrix[op].getDestinationValue(DexterRoutingMatrix::SHAPE_MODE_DEST)),
            0, static_cast<int>(kNumShapeModes) - 1);
        opShapeMode[op] = sm;
        coreA.setShapeMode(op, opShapeMode[op]);
        coreB.setShapeMode(op, opShapeMode[op]);
        coreA.setShape(op, opShape[op]);
        coreB.setShape(op, opShape[op]);

        // Preserved quirk: apply previous sample's opPostShape[op] before updating it.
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

        const int syncM = clip(
            static_cast<int>(static_cast<float>(opMenuSyncMode[op]) +
                             modMatrix[op].getDestinationValue(DexterRoutingMatrix::SYNC_MODE_DEST)),
            0, static_cast<int>(kNumSyncModes) - 1);
        opSyncMode[op] = syncM;
        coreA.setSyncMode(op, opSyncMode[op]);
        coreB.setSyncMode(op, opSyncMode[op]);

        // Enable sync if any external mod jack is connected, regardless of the sync button state.
        const bool modJackState = opModConnected[op][0] || opModConnected[op][1] ||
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

        // Preserved quirk: setOpPreFade is applied on coreA only.
        coreA.setOpPreFade(op, opButtonPreFade[op] > 0.f);
        coreA.setLevel(op, opLevel[op]);
        coreB.setLevel(op, opLevel[op]);
    }

    auto round_int = [](double r) -> int {
        return static_cast<int>((r > 0.0) ? (r + 0.5) : (r - 0.5));
    };

    algo = round_int(algoKnob + algoCV * algoDepthKnob *
                                    static_cast<float>(DexterCore::kNumAlgorithms - 1.f));
    algo = clip(algo, 0, static_cast<int>(DexterCore::kNumAlgorithms) - 1);
    coreA.setAlgorithm(algo);
    coreB.setAlgorithm(algo);

    feedback = clip(feedbackKnob + feedbackCV * 0.025f * feedbackDepthKnob, 0.f, 0.25f);
    coreA.setFeedback(feedback);
    coreB.setFeedback(feedback);
    coreA.setBrightness(brightness);
    coreB.setBrightness(brightness);

    coreA.process();
    if (chordNotes.size() > 3) {
        coreB.process();
    }

    (coreA.getBOutput() & bOutMaskVec).store(pBOut);
    outputs[B_OUTPUT] = pBOut[0];

    if (aRightConnected) {
        leftOutVec = coreA.getMainOutput() * lowLeftGainVec;
        leftOutVec = leftOutVec + (coreB.getMainOutput() * highLeftGainVec);
        rightOutVec = coreA.getMainOutput() * lowRightGainVec;
        rightOutVec = rightOutVec + (coreB.getMainOutput() * highRightGainVec);
        leftOutVec.store(pLeftOut);
        rightOutVec.store(pRightOut);
    } else {
        ((coreA.getMainOutput() & lowChordMaskVec) +
         (coreB.getMainOutput() & highChordMaskVec))
            .store(pLeftOut);
        zerosVec.store(pRightOut);
    }

    if (indivBOutputs) {
        (coreA.getOpOutput(0) & v0001).store(pOP1);
        (coreA.getOpOutput(1) & v0001).store(pOP2);
        (coreA.getOpOutput(2) & v0001).store(pOP3);
        (coreA.getOpOutput(3) & v0001).store(pOP4);
    } else {
        ((coreA.getOpOutput(0) & lowChordMaskVec) +
         (coreB.getOpOutput(0) & highChordMaskVec))
            .store(pOP1);
        ((coreA.getOpOutput(1) & lowChordMaskVec) +
         (coreB.getOpOutput(1) & highChordMaskVec))
            .store(pOP2);
        ((coreA.getOpOutput(2) & lowChordMaskVec) +
         (coreB.getOpOutput(2) & highChordMaskVec))
            .store(pOP3);
        ((coreA.getOpOutput(3) & lowChordMaskVec) +
         (coreB.getOpOutput(3) & highChordMaskVec))
            .store(pOP4);
    }

    outputs[A_LEFT_OUTPUT] = 0.f;
    outputs[A_RIGHT_OUTPUT] = 0.f;
    outputs[OP_1_OUTPUT] = 0.f;
    outputs[OP_2_OUTPUT] = 0.f;
    outputs[OP_3_OUTPUT] = 0.f;
    outputs[OP_4_OUTPUT] = 0.f;

    for (int i = 0; i < 4; ++i) {
        outputs[A_LEFT_OUTPUT] += pLeftOut[i];
        outputs[A_RIGHT_OUTPUT] += pRightOut[i];
        outputs[OP_1_OUTPUT] += pOP1[i];
        outputs[OP_2_OUTPUT] += pOP2[i];
        outputs[OP_3_OUTPUT] += pOP3[i];
        outputs[OP_4_OUTPUT] += pOP4[i];
    }

    const float chordGain = outputLevels[chordIdx];
    outputs[A_LEFT_OUTPUT] *= chordGain;
    outputs[A_RIGHT_OUTPUT] *= chordGain;
    outputs[OP_1_OUTPUT] *= chordGain;
    outputs[OP_2_OUTPUT] *= chordGain;
    outputs[OP_3_OUTPUT] *= chordGain;
    outputs[OP_4_OUTPUT] *= chordGain;
}

float DexterEngine::getOutput(int outputId) const {
    if (outputId < 0 || outputId >= NUM_OUTPUTS) {
        return 0.f;
    }
    return outputs[outputId];
}

float DexterEngine::getALeftOutput() const {
    return outputs[A_LEFT_OUTPUT];
}

float DexterEngine::getARightOutput() const {
    return outputs[A_RIGHT_OUTPUT];
}

float DexterEngine::getOpOutput(size_t op) const {
    if (op >= DexterCore::kNumOperators) {
        return 0.f;
    }
    return outputs[OP_1_OUTPUT + static_cast<int>(op)];
}

float DexterEngine::getBOutput() const {
    return outputs[B_OUTPUT];
}
