#include <valley/engines/TerrorformEngine.hpp>

#include <algorithm>
#include <cmath>

using valley::simd::Float4;
using valley::simd::Mask4;
using valley::simd::select;

TerrorformEngine::TerrorformEngine(float sampleRate) {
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
        mainOutDCBlock[i].setCutoffFreq(2.f);
        rawOutDCBlock[i].setCutoffFreq(2.f);
        enhancerOutDCBlock[i].setCutoffFreq(2.f);

        unisonDrifters[i].setSampleRate(sampleRate);
        unisonDrifters[i].phaseOffset = Float4::loadu(drifterPhases + i * kNumVoicesPerGroup);
        unisonDrifters[i].setFrequency(Float4::loadu(drifterFreqs + i * kNumVoicesPerGroup));
    }

    vecNumWavesInTable = Float4(1.f);
    vecPrevSync1 = Float4::zero();
    vecPrevSync2 = Float4::zero();
    vecWeakSync1Flag = Mask4::zero();
    vecWeakSync2Flag = Mask4::zero();
    vecLpgVelocitySensitivityFlag = Mask4::zero();

    clearUserWaveTables();
    numUserWaveTables = 0;
    readFromUserWaves = false;
}

void TerrorformEngine::setSampleRate(float sampleRate) {
    for (int i = 0; i < kMaxNumGroups; ++i) {
        osc[i].setSampleRate(sampleRate);
        enhancer[i].setSampleRate(sampleRate);
        lpg[i].setSampleRate(sampleRate);
        mainOutDCBlock[i].setSampleRate(sampleRate);
        rawOutDCBlock[i].setSampleRate(sampleRate);
        enhancerOutDCBlock[i].setSampleRate(sampleRate);
    }
}

void TerrorformEngine::forceSlowRefreshNextSample() {
    counter = 512;
}

void TerrorformEngine::setNumVoices(int voices) {
    if (voices <= 0) {
        numVoices = 0;
    } else if (voices > kMaxVoices) {
        numVoices = kMaxVoices;
    } else {
        numVoices = voices;
    }
}

int TerrorformEngine::getNumVoices() const {
    return numVoices;
}

int TerrorformEngine::getNumActiveChannels() const {
    return numActiveChannels;
}

int TerrorformEngine::getNumActiveGroups() const {
    return numActiveGroups;
}

void TerrorformEngine::setMinus12dB(bool enabled) {
    minus12dB = enabled;
}

bool TerrorformEngine::getMinus12dB() const {
    return minus12dB;
}

void TerrorformEngine::setOctave(float octave) { octaveParam = octave; }
void TerrorformEngine::setCoarse(float coarse) { coarseParam = coarse; }
void TerrorformEngine::setFine(float fine) { fineParam = fine; }
void TerrorformEngine::setVOct1CVDepth(float depth) { voct1CVParam = depth; }
void TerrorformEngine::setVOct2CVDepth(float depth) { voct2CVParam = depth; }

void TerrorformEngine::setBank(float bank) { bankParam = bank; }
void TerrorformEngine::setBankCV1Depth(float depth) { bankCV1Param = depth; }
void TerrorformEngine::setBankCV2Depth(float depth) { bankCV2Param = depth; }
void TerrorformEngine::setWave(float wave) { waveParam = wave; }
void TerrorformEngine::setWaveCV1Depth(float depth) { waveCV1Param = depth; }
void TerrorformEngine::setWaveCV2Depth(float depth) { waveCV2Param = depth; }

void TerrorformEngine::setShapeType(float shapeType) { shapeTypeParam = shapeType; }
void TerrorformEngine::setShapeTypeCV1Depth(float depth) { shapeTypeCV1Param = depth; }
void TerrorformEngine::setShapeTypeCV2Depth(float depth) { shapeTypeCV2Param = depth; }
void TerrorformEngine::setShapeDepth(float depth) { shapeDepthParam = depth; }
void TerrorformEngine::setShapeDepthCV1Depth(float depth) { shapeDepthCV1Param = depth; }
void TerrorformEngine::setShapeDepthCV2Depth(float depth) { shapeDepthCV2Param = depth; }

void TerrorformEngine::setEnhanceType(float enhanceType) { enhanceTypeParam = enhanceType; }
void TerrorformEngine::setEnhanceTypeCV1Depth(float depth) { enhanceTypeCV1Param = depth; }
void TerrorformEngine::setEnhanceTypeCV2Depth(float depth) { enhanceTypeCV2Param = depth; }
void TerrorformEngine::setEnhanceDepth(float depth) { enhanceDepthParam = depth; }
void TerrorformEngine::setEnhanceDepthCV1Depth(float depth) { enhanceDepthCV1Param = depth; }
void TerrorformEngine::setEnhanceDepthCV2Depth(float depth) { enhanceDepthCV2Param = depth; }

void TerrorformEngine::setLpgAttack(float attack) { lpgAttackParam = attack; }
void TerrorformEngine::setLpgAttackCV1Depth(float depth) { lpgAttackCV1Param = depth; }
void TerrorformEngine::setLpgAttackCV2Depth(float depth) { lpgAttackCV2Param = depth; }
void TerrorformEngine::setLpgDecay(float decay) { lpgDecayParam = decay; }
void TerrorformEngine::setLpgDecayCV1Depth(float depth) { lpgDecayCV1Param = depth; }
void TerrorformEngine::setLpgDecayCV2Depth(float depth) { lpgDecayCV2Param = depth; }

void TerrorformEngine::setLpgMode(int mode) {
    lpgMode = clip(mode, 0, static_cast<int>(VecLPG::Modes::BOTH_MODE));
}

int TerrorformEngine::getLpgMode() const {
    return lpgMode;
}

void TerrorformEngine::setLpgLongTimeSwitch(float value) { lpgLongTimeSwitchParam = value; }
void TerrorformEngine::setLpgVelocitySwitch(float value) { lpgVelocitySwitchParam = value; }
void TerrorformEngine::setLpgTriggerSwitch(float value) { lpgTriggerSwitchParam = value; }

void TerrorformEngine::setSkewKnob(float value) { skewKnobParam = value; }
void TerrorformEngine::setSubOscLevel(float level) { subOscLevelParam = level; }
void TerrorformEngine::setSubOscWave(float wave) { subOscWaveParam = wave; }
void TerrorformEngine::setFmA1Atten(float value) { fmA1AttenParam = value; }
void TerrorformEngine::setFmA2Atten(float value) { fmA2AttenParam = value; }
void TerrorformEngine::setFmAVCAAtten(float value) { fmAVCAAttenParam = value; }
void TerrorformEngine::setFmB1Atten(float value) { fmB1AttenParam = value; }
void TerrorformEngine::setFmB2Atten(float value) { fmB2AttenParam = value; }
void TerrorformEngine::setFmBVCAAtten(float value) { fmBVCAAttenParam = value; }

void TerrorformEngine::setUserBankSwitch(float value) { userBankSwitchParam = value; }
void TerrorformEngine::setWeakSync1Switch(float value) { weakSync1SwitchParam = value; }
void TerrorformEngine::setWeakSync2Switch(float value) { weakSync2SwitchParam = value; }
void TerrorformEngine::setTrueFMSwitch(float value) { trueFMSwitchParam = value; }
void TerrorformEngine::setSwapSwitch(float value) { swapSwitchParam = value; }
void TerrorformEngine::setLfoSwitch(float value) { lfoSwitchParam = value; }
void TerrorformEngine::setZeroSwitch(float value) { zeroSwitchParam = value; }
void TerrorformEngine::setPostPMShapeSwitch(float value) { postPMShapeParam = value; }
void TerrorformEngine::setDisplayCVSwitch(float value) { displayCVSwitchParam = value; }

void TerrorformEngine::setSyncChoice(unsigned long choice) {
    const unsigned long maxSync = static_cast<unsigned long>(ScanningQuadOsc::SyncModes::NUM_SYNC_MODES - 1);
    syncChoice = choice > maxSync ? maxSync : choice;
}

unsigned long TerrorformEngine::getSyncChoice() const {
    return syncChoice;
}

void TerrorformEngine::setBankInput1(float voltage) { bankIn1 = voltage; }
void TerrorformEngine::setBankInput2(float voltage) { bankIn2 = voltage; }
void TerrorformEngine::setShapeTypeInput1(float voltage) { shapeTypeIn1 = voltage; }
void TerrorformEngine::setShapeTypeInput2(float voltage) { shapeTypeIn2 = voltage; }
void TerrorformEngine::setEnhanceTypeInput1(float voltage) { enhanceTypeIn1 = voltage; }
void TerrorformEngine::setEnhanceTypeInput2(float voltage) { enhanceTypeIn2 = voltage; }

void TerrorformEngine::setVOctChannels(int voct1Ch, int voct2Ch) {
    voct1ChannelsInput = clip(voct1Ch, 0, kMaxVoices);
    voct2ChannelsInput = clip(voct2Ch, 0, kMaxVoices);
}

void TerrorformEngine::setSkewConnected(bool connected) { skewConnectedInput = connected; }
void TerrorformEngine::setSync1IsMono(bool isMono) { sync1IsMonoInput = isMono; }
void TerrorformEngine::setSync2IsMono(bool isMono) { sync2IsMonoInput = isMono; }
void TerrorformEngine::setTrigger1IsMono(bool isMono) { gateInput1IsMonoInput = isMono; }
void TerrorformEngine::setTrigger2IsMono(bool isMono) { gateInput2IsMonoInput = isMono; }
void TerrorformEngine::setFmA1IsMono(bool isMono) { fmA1IsMonoInput = isMono; }
void TerrorformEngine::setFmA2IsMono(bool isMono) { fmA2IsMonoInput = isMono; }
void TerrorformEngine::setFmB1IsMono(bool isMono) { fmB1IsMonoInput = isMono; }
void TerrorformEngine::setFmB2IsMono(bool isMono) { fmB2IsMonoInput = isMono; }
void TerrorformEngine::setFmAVCAIsMono(bool isMono) { fmAVCAIsMonoInput = isMono; }
void TerrorformEngine::setFmBVCAIsMono(bool isMono) { fmBVCAIsMonoInput = isMono; }
void TerrorformEngine::setFmAVCAIsConnected(bool connected) { fmAVCAIsConnectedInput = connected; }
void TerrorformEngine::setFmBVCAIsConnected(bool connected) { fmBVCAIsConnectedInput = connected; }

void TerrorformEngine::setVoiceVOct1(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) voct1In[voice] = v;
}
void TerrorformEngine::setVoiceVOct2(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) voct2In[voice] = v;
}
void TerrorformEngine::setVoiceWaveInput1(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) waveIn1[voice] = v;
}
void TerrorformEngine::setVoiceWaveInput2(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) waveIn2[voice] = v;
}
void TerrorformEngine::setVoiceShapeDepthInput1(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) shapeDepthIn1[voice] = v;
}
void TerrorformEngine::setVoiceShapeDepthInput2(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) shapeDepthIn2[voice] = v;
}
void TerrorformEngine::setVoiceEnhanceDepthInput1(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) enhanceDepthIn1[voice] = v;
}
void TerrorformEngine::setVoiceEnhanceDepthInput2(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) enhanceDepthIn2[voice] = v;
}
void TerrorformEngine::setVoiceAttackInput1(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) attackIn1[voice] = v;
}
void TerrorformEngine::setVoiceAttackInput2(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) attackIn2[voice] = v;
}
void TerrorformEngine::setVoiceDecayInput1(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) decayIn1[voice] = v;
}
void TerrorformEngine::setVoiceDecayInput2(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) decayIn2[voice] = v;
}
void TerrorformEngine::setVoiceSkewInput(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) skewIn[voice] = v;
}
void TerrorformEngine::setVoiceSync1Input(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) sync1In[voice] = v;
}
void TerrorformEngine::setVoiceSync2Input(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) sync2In[voice] = v;
}
void TerrorformEngine::setVoiceTrigger1Input(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) trigger1In[voice] = v;
}
void TerrorformEngine::setVoiceTrigger2Input(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) trigger2In[voice] = v;
}
void TerrorformEngine::setVoiceFmA1Input(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) fmA1In[voice] = v;
}
void TerrorformEngine::setVoiceFmA2Input(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) fmA2In[voice] = v;
}
void TerrorformEngine::setVoiceFmB1Input(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) fmB1In[voice] = v;
}
void TerrorformEngine::setVoiceFmB2Input(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) fmB2In[voice] = v;
}
void TerrorformEngine::setVoiceFmAVCAInput(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) fmAVCAIn[voice] = v;
}
void TerrorformEngine::setVoiceFmBVCAInput(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) fmBVCAIn[voice] = v;
}

void TerrorformEngine::setVoiceGroupVOct1(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(voct1In + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupVOct2(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(voct2In + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupWaveInput1(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(waveIn1 + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupWaveInput2(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(waveIn2 + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupShapeDepthInput1(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(shapeDepthIn1 + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupShapeDepthInput2(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(shapeDepthIn2 + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupEnhanceDepthInput1(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(enhanceDepthIn1 + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupEnhanceDepthInput2(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(enhanceDepthIn2 + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupAttackInput1(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(attackIn1 + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupAttackInput2(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(attackIn2 + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupDecayInput1(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(decayIn1 + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupDecayInput2(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(decayIn2 + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupSkewInput(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(skewIn + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupSync1Input(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(sync1In + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupSync2Input(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(sync2In + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupTrigger1Input(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(trigger1In + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupTrigger2Input(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(trigger2In + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupFmA1Input(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(fmA1In + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupFmA2Input(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(fmA2In + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupFmB1Input(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(fmB1In + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupFmB2Input(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(fmB2In + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupFmAVCAInput(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(fmAVCAIn + group * kNumVoicesPerGroup);
}
void TerrorformEngine::setVoiceGroupFmBVCAInput(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumGroups) v.store(fmBVCAIn + group * kNumVoicesPerGroup);
}

void TerrorformEngine::clearBank(int bankNum) {
    if (bankNum < 0 || bankNum >= TFORM_MAX_BANKS) {
        return;
    }
    for (int i = 0; i < TFORM_MAX_NUM_WAVES * TFORM_WAVELENGTH_CAP; ++i) {
        userWaveTableData[bankNum][i] = 0.f;
    }
    userWaveTableFilled[bankNum] = false;
    userWaveTableSizes[bankNum] = 1;
    userWaveTableNames[bankNum] = "EMPTY_" + std::to_string(bankNum + 1);
    userWaveTableWavelengths[bankNum] = TFORM_WAVELENGTH_CAP;
}

void TerrorformEngine::clearUserWaveTables() {
    for (int i = 0; i < TFORM_MAX_BANKS; ++i) {
        clearBank(i);
    }
}

void TerrorformEngine::cloneBank(int sourceBank, int destBank, int startWave, int endWave) {
    if (sourceBank < 0 || sourceBank >= TFORM_MAX_BANKS ||
        destBank < 0 || destBank >= TFORM_MAX_BANKS) {
        return;
    }
    if (startWave < 0) {
        startWave = 0;
    }
    if (endWave >= TFORM_MAX_NUM_WAVES) {
        endWave = TFORM_MAX_NUM_WAVES - 1;
    }
    if (endWave < startWave) {
        endWave = startWave;
    }

    int k = startWave;
    for (int i = 0; i < TFORM_MAX_NUM_WAVES; ++i) {
        const int offsetK = k * TFORM_WAVELENGTH_CAP;
        const int offsetI = i * TFORM_WAVELENGTH_CAP;
        for (int j = 0; j < TFORM_WAVELENGTH_CAP; ++j) {
            const float a = (k <= endWave) ? userWaveTableData[sourceBank][j + offsetK] : 0.f;
            userWaveTableData[destBank][j + offsetI] = a;
        }
        ++k;
    }
    userWaveTableFilled[destBank] = userWaveTableFilled[sourceBank];
    userWaveTableSizes[destBank] = static_cast<char>((endWave - startWave) + 1);
    userWaveTableNames[destBank] = userWaveTableNames[sourceBank];
    userWaveTableWavelengths[destBank] = userWaveTableWavelengths[sourceBank];
}

void TerrorformEngine::moveBank(int sourceBank, int destBank) {
    if (sourceBank < 0 || sourceBank >= TFORM_MAX_BANKS ||
        destBank < 0 || destBank >= TFORM_MAX_BANKS ||
        sourceBank == destBank) {
        return;
    }
    for (int i = 0; i < TFORM_MAX_NUM_WAVES; ++i) {
        const int offsetI = i * TFORM_WAVELENGTH_CAP;
        for (int j = 0; j < TFORM_WAVELENGTH_CAP; ++j) {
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

void TerrorformEngine::defragmentBanks() {
    for (int i = 0; i < TFORM_MAX_BANKS; ++i) {
        if (!userWaveTableFilled[i]) {
            for (int j = i; j < TFORM_MAX_BANKS; ++j) {
                if (userWaveTableFilled[j]) {
                    moveBank(j, i);
                    break;
                }
            }
        }
    }
}

float* TerrorformEngine::getUserWaveTableData(int bank) {
    if (bank < 0 || bank >= TFORM_MAX_BANKS) {
        return nullptr;
    }
    return userWaveTableData[bank];
}

const float* TerrorformEngine::getUserWaveTableData(int bank) const {
    if (bank < 0 || bank >= TFORM_MAX_BANKS) {
        return nullptr;
    }
    return userWaveTableData[bank];
}

char TerrorformEngine::getUserWaveTableSize(int bank) const {
    if (bank < 0 || bank >= TFORM_MAX_BANKS) {
        return 1;
    }
    return userWaveTableSizes[bank];
}

void TerrorformEngine::setUserWaveTableSize(int bank, char size) {
    if (bank < 0 || bank >= TFORM_MAX_BANKS) {
        return;
    }
    userWaveTableSizes[bank] = size;
}

char* TerrorformEngine::getUserWaveTableSizes() {
    return userWaveTableSizes;
}

const char* TerrorformEngine::getUserWaveTableSizes() const {
    return userWaveTableSizes;
}

int TerrorformEngine::getUserWaveTableWavelength(int bank) const {
    if (bank < 0 || bank >= TFORM_MAX_BANKS) {
        return TFORM_WAVELENGTH_CAP;
    }
    return userWaveTableWavelengths[bank];
}

void TerrorformEngine::setUserWaveTableWavelength(int bank, int wavelength) {
    if (bank < 0 || bank >= TFORM_MAX_BANKS) {
        return;
    }
    userWaveTableWavelengths[bank] = wavelength;
}

bool TerrorformEngine::isUserWaveTableFilled(int bank) const {
    if (bank < 0 || bank >= TFORM_MAX_BANKS) {
        return false;
    }
    return userWaveTableFilled[bank];
}

void TerrorformEngine::setUserWaveTableFilled(int bank, bool filled) {
    if (bank < 0 || bank >= TFORM_MAX_BANKS) {
        return;
    }
    userWaveTableFilled[bank] = filled;
}

const std::string& TerrorformEngine::getUserWaveTableName(int bank) const {
    static const std::string kEmpty;
    if (bank < 0 || bank >= TFORM_MAX_BANKS) {
        return kEmpty;
    }
    return userWaveTableNames[bank];
}

void TerrorformEngine::setUserWaveTableName(int bank, const std::string& name) {
    if (bank < 0 || bank >= TFORM_MAX_BANKS) {
        return;
    }
    userWaveTableNames[bank] = name;
}

char TerrorformEngine::getNumUserWaveTables() const {
    return numUserWaveTables;
}

void TerrorformEngine::setNumUserWaveTables(char count) {
    numUserWaveTables = count;
}

void TerrorformEngine::manageVoices() {
    if (numVoices == 0) {
        numActiveChannels = std::max(voct1ChannelsInput, voct2ChannelsInput);
    } else {
        numActiveChannels = numVoices;
    }
    if (numActiveChannels < 1) {
        numActiveChannels = 1;
    } else if (numActiveChannels > kMaxVoices) {
        numActiveChannels = kMaxVoices;
    }
    numActiveGroups = static_cast<int>(std::ceil(static_cast<float>(numActiveChannels) / 4.f));
    if (numActiveGroups < 1) {
        numActiveGroups = 1;
    } else if (numActiveGroups > kMaxNumGroups) {
        numActiveGroups = kMaxNumGroups;
    }
}

void TerrorformEngine::process() {
    const Float4 zeros(0.f);
    const Float4 ones(1.f);

    ++counter;
    if (counter > 512) {
        readFromUserWaves = userBankSwitchParam > 0.5f;
        const int maxNumBanks = readFromUserWaves ? TFORM_MAX_BANKS : valley::rom::kNumTerrorformWavetables;

        displayCV = displayCVSwitchParam > 0.5f;

        const float rootBank = bankParam;
        float bankCV = (bankIn1 * bankCV1Param * 0.1f) + (bankIn2 * bankCV2Param * 0.1f);
        bankCV *= static_cast<float>(maxNumBanks - 1);
        const float bank = clip(bankCV + rootBank, 0.f, static_cast<float>(maxNumBanks - 1));
        bankI = clip(static_cast<int>(bank), 0, maxNumBanks - 1);
        bankDisplay = displayCV ? bank : rootBank;

        const float rootShapeType = shapeTypeParam;
        float shapeTypeCV = (shapeTypeIn1 * shapeTypeCV1Param * 0.1f) +
                            (shapeTypeIn2 * shapeTypeCV2Param * 0.1f);
        shapeTypeCV *= (Shaper::Modes::NUM_MODES - 1.f);
        const float shapeType = clip(shapeTypeCV + rootShapeType, 0.f,
                                     Shaper::Modes::NUM_MODES - 1.f);
        const int shapeIdx = clip(static_cast<int>(shapeType), 0,
                                  static_cast<int>(Shaper::Modes::NUM_MODES) - 1);
        const int shapeTypeI = static_cast<int>(phasorShapeMap[shapeIdx]);
        shapeDisplay = displayCV ? shapeType : rootShapeType;

        postPMShapeEnabled = postPMShapeParam > 0.f;

        const float rootEnhanceType = enhanceTypeParam;
        float enhanceTypeCV = (enhanceTypeIn1 * enhanceTypeCV1Param * 0.1f) +
                              (enhanceTypeIn2 * enhanceTypeCV2Param * 0.1f);
        enhanceTypeCV *= static_cast<float>(VecEnhancer::VecEnhancerModes::NUM_MODES - 1);
        const float enhanceType = clip(
            enhanceTypeCV + rootEnhanceType, 0.f,
            static_cast<float>(VecEnhancer::VecEnhancerModes::NUM_MODES - 1));
        const int enhanceTypeI = clip(static_cast<int>(enhanceType), 0,
                                      static_cast<int>(VecEnhancer::VecEnhancerModes::NUM_MODES) - 1);
        enhanceDisplay = displayCV ? enhanceType : rootEnhanceType;

        lfoModeEnabled = lfoSwitchParam > 0.f;

        weakSync1Enable = weakSync1SwitchParam > 0.5f ? 1 : 0;
        weakSync2Enable = weakSync2SwitchParam > 0.5f ? 1 : 0;
        vecWeakSync1Flag = weakSync1Enable ? Mask4::allTrue() : Mask4::zero();
        vecWeakSync2Flag = weakSync2Enable ? Mask4::allTrue() : Mask4::zero();

        if (!zeroFreqEnabled && (zeroSwitchParam > 0.f)) {
            for (int i = 0; i < kMaxNumGroups; ++i) {
                osc[i].resetPhase();
            }
        }
        zeroFreqEnabled = zeroSwitchParam > 0.f;

        for (int c = 0; c < kMaxNumGroups; ++c) {
            lpg[c].mode = static_cast<VecLPG::Modes>(lpgMode);
            if (readFromUserWaves) {
                osc[c].setWavebank(userWaveTableData[bankI],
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
        vecNumWavesInTable = Float4(numWavesInTable);

        lpgLongTime = lpgLongTimeSwitchParam > 0.f;
        lpgVelocitySensitive = lpgVelocitySwitchParam > 0.f;
        lpgTriggerMode = lpgTriggerSwitchParam > 0.f;
        vecLpgVelocitySensitivityFlag = lpgVelocitySensitive ? Mask4::allTrue() : Mask4::zero();

        gateInput1IsMono = gateInput1IsMonoInput;
        gateInput2IsMono = gateInput2IsMonoInput;
        sync1IsMono = sync1IsMonoInput;
        sync2IsMono = sync2IsMonoInput;
        fmA1IsMono = fmA1IsMonoInput;
        fmA2IsMono = fmA2IsMonoInput;
        fmB1IsMono = fmB1IsMonoInput;
        fmB2IsMono = fmB2IsMonoInput;
        fmAVCAIsMono = fmAVCAIsMonoInput;
        fmBVCAIsMono = fmBVCAIsMonoInput;
        fmAVCAIsConnected = fmAVCAIsConnectedInput;
        fmBVCAIsConnected = fmBVCAIsConnectedInput;

        skewParam = skewConnectedInput ? 0.f : skewKnobParam * 0.18f;
        skewCV = skewConnectedInput ? skewKnobParam : 0.f;

        manageVoices();
        counter = 0;
    }

    const bool swapEnhancerAndLPG = swapSwitchParam > 0.f;
    const float trueFMSwitchValue = trueFMSwitchParam;
    trueFMEnabled = trueFMSwitchValue > 0.f;
    if (trueFMSwitchValue != prevTrueFMSwitchValue) {
        for (int i = 0; i < numActiveGroups; ++i) {
            osc[i].resetPhase();
        }
    }
    prevTrueFMSwitchValue = trueFMSwitchValue;

    float rootPitch = static_cast<float>(static_cast<int>(octaveParam));
    rootPitch += coarseParam;
    rootPitch += fineParam;

    for (int i = 0; i < numActiveChannels; ++i) {
        freqs[i] = pitch2freq(voct1In[i] * voct1CVParam +
                              voct2In[i] * voct2CVParam +
                              rootPitch);

        wavesCV[i] = waveIn1[i] * waveCV1Param * 0.1f;
        wavesCV[i] += waveIn2[i] * waveCV2Param * 0.1f;
        waves[i] = (waveParam + wavesCV[i]) * numWavesInTable;

        shapesCV[i] = shapeDepthIn1[i] * shapeDepthCV1Param * 0.1f;
        shapesCV[i] += shapeDepthIn2[i] * shapeDepthCV2Param * 0.1f;
        shapes[i] = shapeDepthParam + shapesCV[i];

        enhancesCV[i] = enhanceDepthIn1[i] * enhanceDepthCV1Param * 0.1f;
        enhancesCV[i] += enhanceDepthIn2[i] * enhanceDepthCV2Param * 0.1f;
        enhances[i] = enhanceDepthParam + enhancesCV[i];

        attacks[i] = lpgAttackParam;
        attacks[i] += attackIn1[i] * lpgAttackCV1Param * 0.1f;
        attacks[i] += attackIn2[i] * lpgAttackCV2Param * 0.1f;

        decays[i] = lpgDecayParam;
        decays[i] += decayIn1[i] * lpgDecayCV1Param * 0.1f;
        decays[i] += decayIn2[i] * lpgDecayCV2Param * 0.1f;

        skew[i] = skewParam;
        skew[i] += skewIn[i] * skewCV * 0.018f;
    }

    waveAmountDisplay = waveParam + (displayCV ? wavesCV[0] : 0.f);
    shapeAmountDisplay = shapeDepthParam + (displayCV ? shapesCV[0] : 0.f);
    enhanceAmountDisplay = enhanceDepthParam + (displayCV ? enhancesCV[0] : 0.f);

    const Float4 vecFmA1Level(fmA1AttenParam * 0.2f);
    const Float4 vecFmA2Level(fmA2AttenParam * 0.2f);
    const Float4 vecFmB1Level(fmB1AttenParam * 0.2f);
    const Float4 vecFmB2Level(fmB2AttenParam * 0.2f);
    const Float4 vecFmAVCACV(fmAVCAAttenParam * 0.1f);
    const Float4 vecFmBVCACV(fmBVCAAttenParam * 0.1f);
    const Float4 vecSubWave(subOscWaveParam);
    const Float4 vecSubLevel(subOscLevelParam);
    const Float4 vecMainScale(minus12dB ? 1.25f : 5.f);

    for (int c = 0; c < numActiveGroups; ++c) {
        const int g = c * kNumVoicesPerGroup;

        // Dual sync + weak sync (preserving exact per-group vecPrevSync1/vecPrevSync2 update order)
        const Float4 vecSync1 = sync1IsMono ? Float4(sync1In[0]) : Float4::load(sync1In + g);
        const Float4 vecSync2 = sync2IsMono ? Float4(sync2In[0]) : Float4::load(sync2In + g);
        Float4 vecSync1Pls = ones & ((vecPrevSync1 <= zeros) & (vecSync1 > zeros));
        Float4 vecSync2Pls = ones & ((vecPrevSync2 <= zeros) & (vecSync2 > zeros));
        const Mask4 vecQuarterPhase = osc[c].getPhasor() < Float4(0.25f);
        vecSync1Pls = select(vecWeakSync1Flag, vecSync1Pls & vecQuarterPhase, vecSync1Pls);
        vecSync2Pls = select(vecWeakSync2Flag, vecSync2Pls & vecQuarterPhase, vecSync2Pls);
        vecPrevSync1 = vecSync1;
        vecPrevSync2 = vecSync2;
        osc[c].sync(vecSync1Pls + vecSync2Pls);

        // LPG triggers & velocity sensitivity
        Float4 vecTrigger1 = (gateInput1IsMono ? Float4(trigger1In[0]) : Float4::load(trigger1In + g)) * Float4(0.1f);
        Float4 vecTrigger2 = (gateInput2IsMono ? Float4(trigger2In[0]) : Float4::load(trigger2In + g)) * Float4(0.1f);
        vecTrigger1 = select(vecLpgVelocitySensitivityFlag, vecTrigger1, ones & (vecTrigger1 > zeros));
        vecTrigger2 = select(vecLpgVelocitySensitivityFlag, vecTrigger2, ones & (vecTrigger2 > zeros));

        lpg[c].setAttack(Float4::load(attacks + g), lpgLongTime);
        lpg[c].setDecay(Float4::load(decays + g), lpgLongTime);
        lpg[c].setTriggerMode(lpgTriggerMode);

        // FM A & B with optional VCA A/B
        Float4 vecFmA = (fmA1IsMono ? Float4(fmA1In[0]) : Float4::load(fmA1In + g)) * vecFmA1Level;
        vecFmA = vecFmA + ((fmA2IsMono ? Float4(fmA2In[0]) : Float4::load(fmA2In + g)) * vecFmA2Level);
        Float4 vecFmAVCA = (fmAVCAIsMono ? Float4(fmAVCAIn[0]) : Float4::load(fmAVCAIn + g)) * vecFmAVCACV;
        vecFmAVCA = fmAVCAIsConnected ? vecFmAVCA : ones;
        vecFmA = vecFmA * vecFmAVCA;

        Float4 vecFmB = (fmB1IsMono ? Float4(fmB1In[0]) : Float4::load(fmB1In + g)) * vecFmB1Level;
        vecFmB = vecFmB + ((fmB2IsMono ? Float4(fmB2In[0]) : Float4::load(fmB2In + g)) * vecFmB2Level);
        Float4 vecFmBVCA = (fmBVCAIsMono ? Float4(fmBVCAIn[0]) : Float4::load(fmBVCAIn + g)) * vecFmBVCACV;
        vecFmBVCA = fmBVCAIsConnected ? vecFmBVCA : ones;
        vecFmB = vecFmB * vecFmBVCA;

        const Float4 vecFmSum = vecFmA + vecFmB;
        Float4 vecFreq = Float4::load(freqs + g);
        vecFreq = vecFreq * (lfoModeEnabled ? Float4(0.01f) : ones);
        vecFreq = vecFreq * (zeroFreqEnabled ? zeros : ones);
        vecFreq = vecFreq + (trueFMEnabled ? (vecFmSum * Float4(1000.f)) : zeros);

        Float4 vecInputPhase = trueFMEnabled ? zeros : vecFmSum;
        vecInputPhase = vecInputPhase + (osc[c].getOutput() * Float4::load(skew + g));
        osc[c].inputPhase = vecInputPhase;

        const Float4 vecWave = valley::simd::clamp(Float4::load(waves + g), zeros, vecNumWavesInTable);
        const Float4 vecShape = valley::simd::clamp(Float4::load(shapes + g), zeros, ones);
        const Float4 vecEnhance = valley::simd::clamp(Float4::load(enhances + g), zeros, ones);

        osc[c].setFrequency(vecFreq);
        osc[c].mm_setScanPosition(vecWave);
        osc[c].setShape(vecShape);
        osc[c].tick();

        subOsc[c].setWave(vecSubWave);
        const Float4 vecSubOscOut = subOsc[c].process(
            osc[c].getOutput(), osc[c].getPhasor(), osc[c].getEOCPulse(),
            osc[c].getStepSize(), osc[c].getDirection());

        Float4 vecPhasorOutput = ((osc[c].getPhasor() * Float4(-2.f)) + ones) * Float4(-5.f);
        const Float4 vecShapedPhasorOutput = (osc[c].getShapedPhasor() * Float4(2.f)) - ones;

        enhancer[c].insertAuxSignals(
            osc[c].getPhasor(), osc[c].getStepSize(), osc[c].getEOCPulse(), osc[c].getDirection());

        Float4 vecPreEnhancerOutput = osc[c].getOutput();
        Float4 vecMainOutput;
        const Float4 vecTriggerClamped = valley::simd::clamp(vecTrigger1 + vecTrigger2, zeros, ones);

        if (swapEnhancerAndLPG) {
            const Float4 vecLpgInput = vecPreEnhancerOutput + (vecSubOscOut * vecSubLevel);
            vecMainOutput = lpg[c].process(vecLpgInput, vecTriggerClamped);
            vecPreEnhancerOutput = vecPreEnhancerOutput * Float4(5.f);
            vecMainOutput = enhancer[c].process(vecMainOutput, vecEnhance);
        } else {
            vecMainOutput = enhancer[c].process(vecPreEnhancerOutput, vecEnhance);
            vecPreEnhancerOutput = vecPreEnhancerOutput * Float4(5.f);
            const Float4 vecLpgInput = vecMainOutput + (vecSubOscOut * vecSubLevel);
            vecMainOutput = lpg[c].process(vecLpgInput, vecTriggerClamped);
        }

        vecMainOutput = vecMainOutput * vecMainScale;
        vecMainOutput = valley::simd::min(valley::simd::max(vecMainOutput, Float4(-10.f)), Float4(10.f));

        vecPhasorOutput.store(outPhasor + g);
        (osc[c].getEOCPulse() * Float4(5.f)).store(outEoc + g);
        (vecShapedPhasorOutput * Float4(5.f)).store(outShapedPhasor + g);
        rawOutDCBlock[c].process(vecPreEnhancerOutput).store(outRaw + g);
        enhancerOutDCBlock[c].process(enhancer[c].output * Float4(5.f)).store(outEnhancer + g);
        (vecSubOscOut * Float4(5.f)).store(outSubOsc + g);
        mainOutDCBlock[c].process(vecMainOutput).store(outMain + g);
        (lpg[c].env * Float4(10.f)).store(outEnvelope + g);
    }
}

float TerrorformEngine::getOutput(int outputId, int voice) const {
    if (voice < 0 || voice >= kMaxVoices) {
        return 0.f;
    }
    switch (outputId) {
        case PHASOR_OUTPUT: return outPhasor[voice];
        case END_OF_CYCLE_OUTPUT: return outEoc[voice];
        case SHAPED_PHASOR_OUTPUT: return outShapedPhasor[voice];
        case RAW_OUTPUT: return outRaw[voice];
        case ENHANCER_OUTPUT: return outEnhancer[voice];
        case ENVELOPE_OUTPUT: return outEnvelope[voice];
        case SUB_OSC_OUTPUT: return outSubOsc[voice];
        case MAIN_OUTPUT: return outMain[voice];
        default: return 0.f;
    }
}

float TerrorformEngine::getPhasorOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outPhasor[voice] : 0.f;
}
float TerrorformEngine::getEocOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outEoc[voice] : 0.f;
}
float TerrorformEngine::getShapedPhasorOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outShapedPhasor[voice] : 0.f;
}
float TerrorformEngine::getRawOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outRaw[voice] : 0.f;
}
float TerrorformEngine::getEnhancerOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outEnhancer[voice] : 0.f;
}
float TerrorformEngine::getEnvelopeOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outEnvelope[voice] : 0.f;
}
float TerrorformEngine::getSubOscOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outSubOsc[voice] : 0.f;
}
float TerrorformEngine::getMainOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outMain[voice] : 0.f;
}

Float4 TerrorformEngine::getVoiceGroupPhasorOutput(int group) const {
    return (group >= 0 && group < kMaxNumGroups)
               ? Float4::load(outPhasor + group * kNumVoicesPerGroup)
               : Float4::zero();
}
Float4 TerrorformEngine::getVoiceGroupEocOutput(int group) const {
    return (group >= 0 && group < kMaxNumGroups)
               ? Float4::load(outEoc + group * kNumVoicesPerGroup)
               : Float4::zero();
}
Float4 TerrorformEngine::getVoiceGroupShapedPhasorOutput(int group) const {
    return (group >= 0 && group < kMaxNumGroups)
               ? Float4::load(outShapedPhasor + group * kNumVoicesPerGroup)
               : Float4::zero();
}
Float4 TerrorformEngine::getVoiceGroupRawOutput(int group) const {
    return (group >= 0 && group < kMaxNumGroups)
               ? Float4::load(outRaw + group * kNumVoicesPerGroup)
               : Float4::zero();
}
Float4 TerrorformEngine::getVoiceGroupEnhancerOutput(int group) const {
    return (group >= 0 && group < kMaxNumGroups)
               ? Float4::load(outEnhancer + group * kNumVoicesPerGroup)
               : Float4::zero();
}
Float4 TerrorformEngine::getVoiceGroupEnvelopeOutput(int group) const {
    return (group >= 0 && group < kMaxNumGroups)
               ? Float4::load(outEnvelope + group * kNumVoicesPerGroup)
               : Float4::zero();
}
Float4 TerrorformEngine::getVoiceGroupSubOscOutput(int group) const {
    return (group >= 0 && group < kMaxNumGroups)
               ? Float4::load(outSubOsc + group * kNumVoicesPerGroup)
               : Float4::zero();
}
Float4 TerrorformEngine::getVoiceGroupMainOutput(int group) const {
    return (group >= 0 && group < kMaxNumGroups)
               ? Float4::load(outMain + group * kNumVoicesPerGroup)
               : Float4::zero();
}

bool TerrorformEngine::isReadingFromUserWaves() const { return readFromUserWaves; }
bool TerrorformEngine::isDisplayCVEnabled() const { return displayCV; }
bool TerrorformEngine::isLfoModeEnabled() const { return lfoModeEnabled; }
bool TerrorformEngine::isZeroFreqEnabled() const { return zeroFreqEnabled; }
bool TerrorformEngine::isPostPMShapeEnabled() const { return postPMShapeEnabled; }
bool TerrorformEngine::isTrueFMEnabled() const { return trueFMEnabled; }
bool TerrorformEngine::isWeakSync1Enabled() const { return weakSync1Enable != 0; }
bool TerrorformEngine::isWeakSync2Enabled() const { return weakSync2Enable != 0; }
bool TerrorformEngine::isLpgLongTime() const { return lpgLongTime; }
bool TerrorformEngine::isLpgVelocitySensitive() const { return lpgVelocitySensitive; }
bool TerrorformEngine::isLpgTriggerMode() const { return lpgTriggerMode; }

float TerrorformEngine::getBankDisplay() const { return bankDisplay; }
float TerrorformEngine::getShapeDisplay() const { return shapeDisplay; }
float TerrorformEngine::getEnhanceDisplay() const { return enhanceDisplay; }
float TerrorformEngine::getWaveAmountDisplay() const { return waveAmountDisplay; }
float TerrorformEngine::getShapeAmountDisplay() const { return shapeAmountDisplay; }
float TerrorformEngine::getEnhanceAmountDisplay() const { return enhanceAmountDisplay; }
