#pragma once

#include <string>
#include <valley/dsp/filters/VecLPG.hpp>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>
#include <valley/dsp/generators/QuadOsc.hpp>
#include <valley/dsp/generators/TFormSubOsc.hpp>
#include <valley/dsp/generators/VecSineLFO.hpp>
#include <valley/dsp/shaping/Enhancer.hpp>
#include <valley/dsp/shaping/Shaper.hpp>
#include <valley/rom/TerrorformWavetableROM.hpp>
#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>
#include <valley/utilities/Utilities.hpp>

#ifndef TFORM_MAX_BANKS
#define TFORM_MAX_BANKS 64
#endif

#ifndef TFORM_MAX_NUM_WAVES
#define TFORM_MAX_NUM_WAVES 64
#endif

#ifndef TFORM_MAX_WAVELENGTH
#define TFORM_MAX_WAVELENGTH 256
#endif

#ifndef TFORM_WAVELENGTH_CAP
#define TFORM_WAVELENGTH_CAP 256
#endif

class TerrorformEngine {
public:
    static constexpr int kMaxNumGroups = 4;
    static constexpr int kNumVoicesPerGroup = 4;
    static constexpr int kMaxVoices = kMaxNumGroups * kNumVoicesPerGroup;
    static constexpr int kMaxBanks = TFORM_MAX_BANKS;
    static constexpr int kMaxNumWaves = TFORM_MAX_NUM_WAVES;
    static constexpr int kMaxWavelength = TFORM_MAX_WAVELENGTH;
    static constexpr int kWavelengthCap = TFORM_WAVELENGTH_CAP;

    enum OutputIds {
        PHASOR_OUTPUT,
        END_OF_CYCLE_OUTPUT,
        SHAPED_PHASOR_OUTPUT,
        RAW_OUTPUT,
        ENHANCER_OUTPUT,
        ENVELOPE_OUTPUT,
        SUB_OSC_OUTPUT,
        MAIN_OUTPUT,
        NUM_OUTPUTS
    };

    explicit TerrorformEngine(float sampleRate = 44100.f);
    TerrorformEngine(const TerrorformEngine&) = delete;
    TerrorformEngine& operator=(const TerrorformEngine&) = delete;

    void setSampleRate(float sampleRate);
    void forceSlowRefreshNextSample();

    // Voicing & output level
    void setNumVoices(int voices);
    int getNumVoices() const;
    int getNumActiveChannels() const;
    int getNumActiveGroups() const;

    void setMinus12dB(bool enabled);
    bool getMinus12dB() const;

    // Pitch parameters
    void setOctave(float octave);
    void setCoarse(float coarse);
    void setFine(float fine);
    void setVOct1CVDepth(float depth);
    void setVOct2CVDepth(float depth);

    // Bank & wave parameters
    void setBank(float bank);
    void setBankCV1Depth(float depth);
    void setBankCV2Depth(float depth);
    void setWave(float wave);
    void setWaveCV1Depth(float depth);
    void setWaveCV2Depth(float depth);

    // Shape parameters
    void setShapeType(float shapeType);
    void setShapeTypeCV1Depth(float depth);
    void setShapeTypeCV2Depth(float depth);
    void setShapeDepth(float depth);
    void setShapeDepthCV1Depth(float depth);
    void setShapeDepthCV2Depth(float depth);

    // Enhance parameters
    void setEnhanceType(float enhanceType);
    void setEnhanceTypeCV1Depth(float depth);
    void setEnhanceTypeCV2Depth(float depth);
    void setEnhanceDepth(float depth);
    void setEnhanceDepthCV1Depth(float depth);
    void setEnhanceDepthCV2Depth(float depth);

    // LPG parameters & mode
    void setLpgAttack(float attack);
    void setLpgAttackCV1Depth(float depth);
    void setLpgAttackCV2Depth(float depth);
    void setLpgDecay(float decay);
    void setLpgDecayCV1Depth(float depth);
    void setLpgDecayCV2Depth(float depth);
    void setLpgMode(int mode);
    int getLpgMode() const;
    void setLpgLongTimeSwitch(float value);
    void setLpgVelocitySwitch(float value);
    void setLpgTriggerSwitch(float value);

    // Skew, Sub Osc & FM attenuators
    void setSkewKnob(float value);
    void setSubOscLevel(float level);
    void setSubOscWave(float wave);
    void setFmA1Atten(float value);
    void setFmA2Atten(float value);
    void setFmAVCAAtten(float value);
    void setFmB1Atten(float value);
    void setFmB2Atten(float value);
    void setFmBVCAAtten(float value);

    // Mode switches & sync mode
    void setUserBankSwitch(float value);
    void setWeakSync1Switch(float value);
    void setWeakSync2Switch(float value);
    void setTrueFMSwitch(float value);
    void setSwapSwitch(float value);
    void setLfoSwitch(float value);
    void setZeroSwitch(float value);
    void setPostPMShapeSwitch(float value);
    void setDisplayCVSwitch(float value);
    void setSyncChoice(unsigned long choice);
    unsigned long getSyncChoice() const;

    // Mono CV inputs
    void setBankInput1(float voltage);
    void setBankInput2(float voltage);
    void setShapeTypeInput1(float voltage);
    void setShapeTypeInput2(float voltage);
    void setEnhanceTypeInput1(float voltage);
    void setEnhanceTypeInput2(float voltage);

    // Port connection & monophonic routing flags
    void setVOctChannels(int voct1Ch, int voct2Ch);
    void setSkewConnected(bool connected);
    void setSync1IsMono(bool isMono);
    void setSync2IsMono(bool isMono);
    void setTrigger1IsMono(bool isMono);
    void setTrigger2IsMono(bool isMono);
    void setFmA1IsMono(bool isMono);
    void setFmA2IsMono(bool isMono);
    void setFmB1IsMono(bool isMono);
    void setFmB2IsMono(bool isMono);
    void setFmAVCAIsMono(bool isMono);
    void setFmBVCAIsMono(bool isMono);
    void setFmAVCAIsConnected(bool connected);
    void setFmBVCAIsConnected(bool connected);

    // Per-voice polyphonic inputs (voice in [0, kMaxVoices - 1])
    void setVoiceVOct1(int voice, float v);
    void setVoiceVOct2(int voice, float v);
    void setVoiceWaveInput1(int voice, float v);
    void setVoiceWaveInput2(int voice, float v);
    void setVoiceShapeDepthInput1(int voice, float v);
    void setVoiceShapeDepthInput2(int voice, float v);
    void setVoiceEnhanceDepthInput1(int voice, float v);
    void setVoiceEnhanceDepthInput2(int voice, float v);
    void setVoiceAttackInput1(int voice, float v);
    void setVoiceAttackInput2(int voice, float v);
    void setVoiceDecayInput1(int voice, float v);
    void setVoiceDecayInput2(int voice, float v);
    void setVoiceSkewInput(int voice, float v);
    void setVoiceSync1Input(int voice, float v);
    void setVoiceSync2Input(int voice, float v);
    void setVoiceTrigger1Input(int voice, float v);
    void setVoiceTrigger2Input(int voice, float v);
    void setVoiceFmA1Input(int voice, float v);
    void setVoiceFmA2Input(int voice, float v);
    void setVoiceFmB1Input(int voice, float v);
    void setVoiceFmB2Input(int voice, float v);
    void setVoiceFmAVCAInput(int voice, float v);
    void setVoiceFmBVCAInput(int voice, float v);

    // Per-voice-group polyphonic inputs (group in [0, kMaxNumGroups - 1])
    void setVoiceGroupVOct1(int group, const valley::simd::Float4& v);
    void setVoiceGroupVOct2(int group, const valley::simd::Float4& v);
    void setVoiceGroupWaveInput1(int group, const valley::simd::Float4& v);
    void setVoiceGroupWaveInput2(int group, const valley::simd::Float4& v);
    void setVoiceGroupShapeDepthInput1(int group, const valley::simd::Float4& v);
    void setVoiceGroupShapeDepthInput2(int group, const valley::simd::Float4& v);
    void setVoiceGroupEnhanceDepthInput1(int group, const valley::simd::Float4& v);
    void setVoiceGroupEnhanceDepthInput2(int group, const valley::simd::Float4& v);
    void setVoiceGroupAttackInput1(int group, const valley::simd::Float4& v);
    void setVoiceGroupAttackInput2(int group, const valley::simd::Float4& v);
    void setVoiceGroupDecayInput1(int group, const valley::simd::Float4& v);
    void setVoiceGroupDecayInput2(int group, const valley::simd::Float4& v);
    void setVoiceGroupSkewInput(int group, const valley::simd::Float4& v);
    void setVoiceGroupSync1Input(int group, const valley::simd::Float4& v);
    void setVoiceGroupSync2Input(int group, const valley::simd::Float4& v);
    void setVoiceGroupTrigger1Input(int group, const valley::simd::Float4& v);
    void setVoiceGroupTrigger2Input(int group, const valley::simd::Float4& v);
    void setVoiceGroupFmA1Input(int group, const valley::simd::Float4& v);
    void setVoiceGroupFmA2Input(int group, const valley::simd::Float4& v);
    void setVoiceGroupFmB1Input(int group, const valley::simd::Float4& v);
    void setVoiceGroupFmB2Input(int group, const valley::simd::Float4& v);
    void setVoiceGroupFmAVCAInput(int group, const valley::simd::Float4& v);
    void setVoiceGroupFmBVCAInput(int group, const valley::simd::Float4& v);

    // User wavetable bank management
    void clearBank(int bankNum);
    void clearUserWaveTables();
    void cloneBank(int sourceBank, int destBank, int startWave, int endWave);
    void moveBank(int sourceBank, int destBank);
    void defragmentBanks();

    float* getUserWaveTableData(int bank);
    const float* getUserWaveTableData(int bank) const;
    char getUserWaveTableSize(int bank) const;
    void setUserWaveTableSize(int bank, char size);
    char* getUserWaveTableSizes();
    const char* getUserWaveTableSizes() const;
    int getUserWaveTableWavelength(int bank) const;
    void setUserWaveTableWavelength(int bank, int wavelength);
    bool isUserWaveTableFilled(int bank) const;
    void setUserWaveTableFilled(int bank, bool filled);
    const std::string& getUserWaveTableName(int bank) const;
    void setUserWaveTableName(int bank, const std::string& name);
    char getNumUserWaveTables() const;
    void setNumUserWaveTables(char count);

    // Advance synthesis by one audio sample
    void process();

    // Per-voice outputs (voice in [0, kMaxVoices - 1])
    float getOutput(int outputId, int voice) const;
    float getPhasorOutput(int voice) const;
    float getEocOutput(int voice) const;
    float getShapedPhasorOutput(int voice) const;
    float getRawOutput(int voice) const;
    float getEnhancerOutput(int voice) const;
    float getEnvelopeOutput(int voice) const;
    float getSubOscOutput(int voice) const;
    float getMainOutput(int voice) const;

    // Per-voice-group outputs (group in [0, kMaxNumGroups - 1])
    valley::simd::Float4 getVoiceGroupPhasorOutput(int group) const;
    valley::simd::Float4 getVoiceGroupEocOutput(int group) const;
    valley::simd::Float4 getVoiceGroupShapedPhasorOutput(int group) const;
    valley::simd::Float4 getVoiceGroupRawOutput(int group) const;
    valley::simd::Float4 getVoiceGroupEnhancerOutput(int group) const;
    valley::simd::Float4 getVoiceGroupEnvelopeOutput(int group) const;
    valley::simd::Float4 getVoiceGroupSubOscOutput(int group) const;
    valley::simd::Float4 getVoiceGroupMainOutput(int group) const;

    // Display & light telemetry
    bool isReadingFromUserWaves() const;
    bool isDisplayCVEnabled() const;
    bool isLfoModeEnabled() const;
    bool isZeroFreqEnabled() const;
    bool isPostPMShapeEnabled() const;
    bool isTrueFMEnabled() const;
    bool isWeakSync1Enabled() const;
    bool isWeakSync2Enabled() const;
    bool isLpgLongTime() const;
    bool isLpgVelocitySensitive() const;
    bool isLpgTriggerMode() const;

    float getBankDisplay() const;
    float getShapeDisplay() const;
    float getEnhanceDisplay() const;
    float getWaveAmountDisplay() const;
    float getShapeAmountDisplay() const;
    float getEnhanceAmountDisplay() const;

private:
    void manageVoices();

    // DSP subcomponents
    ScanningQuadOsc osc[kMaxNumGroups];
    VecEnhancer enhancer[kMaxNumGroups];
    VecLPG lpg[kMaxNumGroups];
    TFormSubOsc subOsc[kMaxNumGroups];
    VecOnePoleHPFilter mainOutDCBlock[kMaxNumGroups];
    VecOnePoleHPFilter rawOutDCBlock[kMaxNumGroups];
    VecOnePoleHPFilter enhancerOutDCBlock[kMaxNumGroups];
    VecSineLFO unisonDrifters[kMaxNumGroups];

    float drifterPhases[kMaxVoices] = {
        0.f, 0.0625f, 0.125f, 0.1875f, 0.25f, 0.3125f, 0.375f, 0.4375f,
        0.5f, 0.5625f, 0.625f, 0.6875f, 0.75f, 0.8125f, 0.875f, 0.9375f
    };
    float drifterFreqs[kMaxVoices] = {
        0.00625f, 0.0125f, 0.01875f, 0.025f, 0.03125f, 0.0375f, 0.04375f, 0.05f,
        0.05625f, 0.0625f, 0.06875f, 0.075f, 0.08125f, 0.0875f, 0.09375f, 0.1f
    };

    Shaper::Modes phasorShapeMap[Shaper::Modes::NUM_MODES] = {
        Shaper::Modes::BEND_MODE,
        Shaper::Modes::TILT_MODE,
        Shaper::Modes::LEAN_MODE,
        Shaper::Modes::TWIST_MODE,
        Shaper::Modes::WRAP_MODE,
        Shaper::Modes::SINEWRAP_MODE,
        Shaper::Modes::MIRROR_MODE,
        Shaper::Modes::HARMONICS_MODE,
        Shaper::Modes::WARBLE_MODE,
        Shaper::Modes::REFLECT_MODE,
        Shaper::Modes::PULSE_MODE,
        Shaper::Modes::STEP4_MODE,
        Shaper::Modes::STEP8_MODE,
        Shaper::Modes::STEP16_MODE,
        Shaper::Modes::VARSTEP_MODE,
        Shaper::Modes::BUZZ_X2_MODE,
        Shaper::Modes::BUZZ_X4_MODE,
        Shaper::Modes::BUZZ_X8_MODE,
        Shaper::Modes::WRINKLE_X2_MODE,
        Shaper::Modes::WRINKLE_X4_MODE,
        Shaper::Modes::WRINKLE_X8_MODE,
        Shaper::Modes::SINE_DOWN_X2_MODE,
        Shaper::Modes::SINE_DOWN_X4_MODE,
        Shaper::Modes::SINE_DOWN_X8_MODE,
        Shaper::Modes::SINE_UP_X2_MODE,
        Shaper::Modes::SINE_UP_X4_MODE,
        Shaper::Modes::SINE_UP_X8_MODE
    };

    // User wavetable bank storage (zero heap alloc/free)
    alignas(16) float userWaveTableData[TFORM_MAX_BANKS][TFORM_MAX_NUM_WAVES * TFORM_WAVELENGTH_CAP] = {};
    char userWaveTableSizes[TFORM_MAX_BANKS] = {};
    int userWaveTableWavelengths[TFORM_MAX_BANKS] = {};
    bool userWaveTableFilled[TFORM_MAX_BANKS] = {};
    char numUserWaveTables = 0;
    std::string userWaveTableNames[TFORM_MAX_BANKS];

    // 10 aligned scratch buffers for per-voice modulation parameters
    alignas(16) float freqs[kMaxVoices] = {};
    alignas(16) float waves[kMaxVoices] = {};
    alignas(16) float wavesCV[kMaxVoices] = {};
    alignas(16) float shapes[kMaxVoices] = {};
    alignas(16) float shapesCV[kMaxVoices] = {};
    alignas(16) float enhances[kMaxVoices] = {};
    alignas(16) float enhancesCV[kMaxVoices] = {};
    alignas(16) float attacks[kMaxVoices] = {};
    alignas(16) float decays[kMaxVoices] = {};
    alignas(16) float skew[kMaxVoices] = {};

    // Parameter state (defaults match Terrorform::Terrorform())
    float octaveParam = 0.f;
    float coarseParam = 0.f;
    float fineParam = 0.f;
    float voct1CVParam = 1.f;
    float voct2CVParam = 1.f;

    float bankParam = 0.f;
    float bankCV1Param = 0.f;
    float bankCV2Param = 0.f;
    float waveParam = 0.f;
    float waveCV1Param = 0.f;
    float waveCV2Param = 0.f;

    float shapeTypeParam = 0.f;
    float shapeTypeCV1Param = 0.f;
    float shapeTypeCV2Param = 0.f;
    float shapeDepthParam = 0.f;
    float shapeDepthCV1Param = 0.f;
    float shapeDepthCV2Param = 0.f;

    float enhanceTypeParam = 0.f;
    float enhanceTypeCV1Param = 0.f;
    float enhanceTypeCV2Param = 0.f;
    float enhanceDepthParam = 0.f;
    float enhanceDepthCV1Param = 0.f;
    float enhanceDepthCV2Param = 0.f;

    float lpgAttackParam = 0.f;
    float lpgAttackCV1Param = 0.f;
    float lpgAttackCV2Param = 0.f;
    float lpgDecayParam = 0.5f;
    float lpgDecayCV1Param = 0.f;
    float lpgDecayCV2Param = 0.f;

    float skewKnobParam = 0.f;
    float subOscLevelParam = 0.f;
    float subOscWaveParam = 0.f;

    float fmA1AttenParam = 0.f;
    float fmA2AttenParam = 0.f;
    float fmAVCAAttenParam = 0.f;
    float fmB1AttenParam = 0.f;
    float fmB2AttenParam = 0.f;
    float fmBVCAAttenParam = 0.f;

    float userBankSwitchParam = 0.f;
    float weakSync1SwitchParam = 0.f;
    float weakSync2SwitchParam = 0.f;
    float trueFMSwitchParam = 0.f;
    float swapSwitchParam = 0.f;
    float lfoSwitchParam = 0.f;
    float zeroSwitchParam = 0.f;
    float postPMShapeParam = 0.f;
    float displayCVSwitchParam = 1.f;
    float lpgLongTimeSwitchParam = 0.f;
    float lpgVelocitySwitchParam = 0.f;
    float lpgTriggerSwitchParam = 0.f;

    int lpgMode = 0;
    unsigned long syncChoice = 0;
    int numVoices = 0;
    bool minus12dB = false;

    // Raw port routing flags & mono CV inputs
    int voct1ChannelsInput = 1;
    int voct2ChannelsInput = 0;
    float bankIn1 = 0.f;
    float bankIn2 = 0.f;
    float shapeTypeIn1 = 0.f;
    float shapeTypeIn2 = 0.f;
    float enhanceTypeIn1 = 0.f;
    float enhanceTypeIn2 = 0.f;

    bool skewConnectedInput = false;
    bool sync1IsMonoInput = true;
    bool sync2IsMonoInput = true;
    bool gateInput1IsMonoInput = true;
    bool gateInput2IsMonoInput = true;
    bool fmA1IsMonoInput = true;
    bool fmA2IsMonoInput = true;
    bool fmB1IsMonoInput = true;
    bool fmB2IsMonoInput = true;
    bool fmAVCAIsMonoInput = true;
    bool fmBVCAIsMonoInput = true;
    bool fmAVCAIsConnectedInput = false;
    bool fmBVCAIsConnectedInput = false;

    // Polyphonic input buffers (16-byte aligned)
    alignas(16) float voct1In[kMaxVoices] = {};
    alignas(16) float voct2In[kMaxVoices] = {};
    alignas(16) float waveIn1[kMaxVoices] = {};
    alignas(16) float waveIn2[kMaxVoices] = {};
    alignas(16) float shapeDepthIn1[kMaxVoices] = {};
    alignas(16) float shapeDepthIn2[kMaxVoices] = {};
    alignas(16) float enhanceDepthIn1[kMaxVoices] = {};
    alignas(16) float enhanceDepthIn2[kMaxVoices] = {};
    alignas(16) float attackIn1[kMaxVoices] = {};
    alignas(16) float attackIn2[kMaxVoices] = {};
    alignas(16) float decayIn1[kMaxVoices] = {};
    alignas(16) float decayIn2[kMaxVoices] = {};
    alignas(16) float skewIn[kMaxVoices] = {};
    alignas(16) float sync1In[kMaxVoices] = {};
    alignas(16) float sync2In[kMaxVoices] = {};
    alignas(16) float trigger1In[kMaxVoices] = {};
    alignas(16) float trigger2In[kMaxVoices] = {};
    alignas(16) float fmA1In[kMaxVoices] = {};
    alignas(16) float fmA2In[kMaxVoices] = {};
    alignas(16) float fmB1In[kMaxVoices] = {};
    alignas(16) float fmB2In[kMaxVoices] = {};
    alignas(16) float fmAVCAIn[kMaxVoices] = {};
    alignas(16) float fmBVCAIn[kMaxVoices] = {};

    // Latched control-rate & DSP state
    int numActiveChannels = 1;
    int numActiveGroups = 1;
    bool readFromUserWaves = false;
    bool displayCV = true;
    int bankI = -1;
    float numWavesInTable = 1.f;
    valley::simd::Float4 vecNumWavesInTable = valley::simd::Float4(1.f);
    valley::simd::Float4 vecPrevSync1 = valley::simd::Float4::zero();
    valley::simd::Float4 vecPrevSync2 = valley::simd::Float4::zero();
    valley::simd::Mask4 vecWeakSync1Flag = valley::simd::Mask4::zero();
    valley::simd::Mask4 vecWeakSync2Flag = valley::simd::Mask4::zero();
    valley::simd::Mask4 vecLpgVelocitySensitivityFlag = valley::simd::Mask4::zero();

    int weakSync1Enable = 0;
    int weakSync2Enable = 0;
    bool lpgLongTime = false;
    bool lpgVelocitySensitive = false;
    bool lpgTriggerMode = false;
    bool lfoModeEnabled = false;
    bool zeroFreqEnabled = false;
    bool postPMShapeEnabled = false;
    bool trueFMEnabled = false;
    float prevTrueFMSwitchValue = 0.f;
    float skewParam = 0.f;
    float skewCV = 0.f;

    bool sync1IsMono = true;
    bool sync2IsMono = true;
    bool gateInput1IsMono = true;
    bool gateInput2IsMono = true;
    bool fmA1IsMono = true;
    bool fmA2IsMono = true;
    bool fmB1IsMono = true;
    bool fmB2IsMono = true;
    bool fmAVCAIsMono = true;
    bool fmBVCAIsMono = true;
    bool fmAVCAIsConnected = false;
    bool fmBVCAIsConnected = false;

    float bankDisplay = 0.f;
    float shapeDisplay = 0.f;
    float enhanceDisplay = 0.f;
    float waveAmountDisplay = 0.f;
    float shapeAmountDisplay = 0.f;
    float enhanceAmountDisplay = 0.f;

    int counter = 512;

    // 8 polyphonic output buffers (16-byte aligned)
    alignas(16) float outPhasor[kMaxVoices] = {};
    alignas(16) float outEoc[kMaxVoices] = {};
    alignas(16) float outShapedPhasor[kMaxVoices] = {};
    alignas(16) float outRaw[kMaxVoices] = {};
    alignas(16) float outEnhancer[kMaxVoices] = {};
    alignas(16) float outSubOsc[kMaxVoices] = {};
    alignas(16) float outMain[kMaxVoices] = {};
    alignas(16) float outEnvelope[kMaxVoices] = {};
};
