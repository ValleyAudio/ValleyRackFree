#pragma once

#include <valley/dsp/filters/OnePoleFilters.hpp>
#include <valley/dsp/filters/VecOTAFilter.hpp>
#include <valley/dsp/filters/VecOnePoleFilters.hpp>
#include <valley/dsp/generators/Noise.hpp>
#include <valley/dsp/generators/VecDirectOsc.hpp>
#include <valley/dsp/modulation/DLFO.hpp>
#include <valley/dsp/modulation/VecLoopingADSR.hpp>
#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>
#include <valley/utilities/Utilities.hpp>

class InterzoneEngine {
public:
    static constexpr int kMaxNumVoiceGroups = 4;
    static constexpr int kNumVoicesPerGroup = 4;
    static constexpr int kMaxVoices = kMaxNumVoiceGroups * kNumVoicesPerGroup;

    enum PWMSources {
        EXTERNAL_PWM = 0,
        LFO_PWM,
        ENVELOPE_PWM
    };

    explicit InterzoneEngine(float sampleRate = 44100.f);
    InterzoneEngine(const InterzoneEngine&) = delete;
    InterzoneEngine& operator=(const InterzoneEngine&) = delete;

    void setSampleRate(float newSampleRate);

    void setNumVoices(int numVoices);
    int getNumVoices() const;
    int getNumActiveVoiceGroups() const;

    // VCO / Pitch / PWM / Sub / Noise parameters
    void setGlide(float glide);
    void setPitchMod(float pitchMod);
    void setPulseWidth(float pulseWidth);
    void setPwmDepth(float pwmDepth);
    void setOctave(float octave);
    void setCoarse(float coarse);
    void setFine(float fine);
    void setPitchModEnvPolarity(float polarity);
    void setPitchModSource(float source);
    void setPwmEnvPolarity(float polarity);
    void setCoarseMode(float mode);
    void setPwmSource(float source);
    void setSubOctave(float subOctave);
    void setSubWave(float subWave);
    void setNoiseType(float noiseType);

    // Mixer parameters
    void setSawLevel(float level);
    void setPulseLevel(float level);
    void setSubLevel(float level);
    void setNoiseLevel(float level);
    void setExtLevel(float level);

    // Filter parameters
    void setFilterCutoff(float cutoff);
    void setFilterQ(float q);
    void setFilterHpf(float hpf);
    void setFilterPoles(float poles);
    void setFilterEnvDepth(float depth);
    void setFilterLfoDepth(float depth);
    void setFilterVOct(float voct);
    void setFilterEnvPolarity(float polarity);
    void setFilterCV1Depth(float depth);
    void setFilterCV2Depth(float depth);

    // Envelope parameters
    void setEnvAttack(float attack);
    void setEnvDecay(float decay);
    void setEnvSustain(float sustain);
    void setEnvRelease(float release);
    void setEnvLength(float length);
    void setEnvCycle(float cycle);
    void setEnvManualGate(float manualGate);

    // LFO & VCA parameters
    void setLfoRate(float rate);
    void setLfoFine(float fine);
    void setLfoSlew(float slew);
    void setLfoWave(float wave);
    void setVcaSource(float source);
    void setVcaLevelCVDepth(float depth);

    // Mono LFO inputs
    void setLfoRateInput(float voltage);
    void setLfoTrigInput(float voltage);
    void setLfoSyncInput(float voltage);

    // Per-voice-group polyphonic inputs (group in [0, kMaxNumVoiceGroups - 1])
    void setVoiceGroupVOct1(int group, const valley::simd::Float4& v);
    void setVoiceGroupVOct2(int group, const valley::simd::Float4& v);
    void setVoiceGroupPwMod(int group, const valley::simd::Float4& v);
    void setVoiceGroupGate(int group, const valley::simd::Float4& v);
    void setVoiceGroupTrigger(int group, const valley::simd::Float4& v);
    void setVoiceGroupExtInput(int group, const valley::simd::Float4& v);
    void setVoiceGroupFilterCutoffCV1(int group, const valley::simd::Float4& v);
    void setVoiceGroupFilterCutoffCV2(int group, const valley::simd::Float4& v);
    void setVoiceGroupFilterResCV(int group, const valley::simd::Float4& v);
    void setVoiceGroupVcaLevelCV(int group, const valley::simd::Float4& v);

    // Per-voice polyphonic inputs (voice in [0, kMaxVoices - 1])
    void setVoiceVOct1(int voice, float v);
    void setVoiceVOct2(int voice, float v);
    void setVoicePwMod(int voice, float v);
    void setVoiceGate(int voice, float v);
    void setVoiceTrigger(int voice, float v);
    void setVoiceExtInput(int voice, float v);
    void setVoiceFilterCutoffCV1(int voice, float v);
    void setVoiceFilterCutoffCV2(int voice, float v);
    void setVoiceFilterResCV(int voice, float v);
    void setVoiceVcaLevelCV(int voice, float v);

    // Refresh control-rate parameter vectors (invoked on clock-divided updates)
    void updateControlParameters();

    // Advance engine by one audio sample.
    // If deterministicNoiseOverride is non-null, its value substitutes for the
    // live White/Pink noise sample (including the 8e-5f filter starter noise)
    // for deterministic testing without altering normal plugin operation.
    void process(bool refreshParams = false, const float* deterministicNoiseOverride = nullptr);

    // Per-voice outputs (voice in [0, kMaxVoices - 1])
    float getSawOutput(int voice) const;
    float getPulseOutput(int voice) const;
    float getSubOutput(int voice) const;
    float getMixOutput(int voice) const;
    float getFilterOutput(int voice) const;
    float getVcaOutput(int voice) const;
    float getEnvPositiveOutput(int voice) const;
    float getEnvNegativeOutput(int voice) const;

    // Per-voice-group outputs (group in [0, kMaxNumVoiceGroups - 1])
    valley::simd::Float4 getVoiceGroupSawOutput(int group) const;
    valley::simd::Float4 getVoiceGroupPulseOutput(int group) const;
    valley::simd::Float4 getVoiceGroupSubOutput(int group) const;
    valley::simd::Float4 getVoiceGroupMixOutput(int group) const;
    valley::simd::Float4 getVoiceGroupFilterOutput(int group) const;
    valley::simd::Float4 getVoiceGroupVcaOutput(int group) const;
    valley::simd::Float4 getVoiceGroupEnvPositiveOutput(int group) const;
    valley::simd::Float4 getVoiceGroupEnvNegativeOutput(int group) const;

    // Mono LFO outputs & telemetry
    float getLfoSineOutput() const;
    float getLfoTriOutput() const;
    float getLfoSawUpOutput() const;
    float getLfoSawDownOutput() const;
    float getLfoPulseOutput() const;
    float getLfoSHOutput() const;
    float getLfoNoiseOutput() const;
    float getLfoValue() const;

private:
    // Raw parameter values (defaults match Interzone::Interzone())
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
    float subWaveSwitch = 1.f;
    float noiseTypeSwitch = 0.f;

    float sawLevelSlider = 0.8f;
    float pulseLevelSlider = 0.f;
    float subLevelSlider = 0.f;
    float noiseLevelSlider = 0.f;
    float extLevelSlider = 0.f;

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

    // Mono LFO CV inputs
    float lfoRateIn = 0.f;
    float lfoTrigIn = 0.f;
    float lfoSyncIn = 0.f;

    // Polyphonic inputs (16-byte aligned for Float4::load)
    alignas(16) float voct1[kMaxVoices] = {};
    alignas(16) float voct2[kMaxVoices] = {};
    alignas(16) float pwModIn[kMaxVoices] = {};
    alignas(16) float gateIn[kMaxVoices] = {};
    alignas(16) float trigIn[kMaxVoices] = {};
    alignas(16) float extIn[kMaxVoices] = {};
    alignas(16) float filterCutoffIn1[kMaxVoices] = {};
    alignas(16) float filterCutoffIn2[kMaxVoices] = {};
    alignas(16) float filterResIn[kMaxVoices] = {};
    alignas(16) float vcaLevelCVIn[kMaxVoices] = {};

    // Cached control-rate parameter vectors (all cleanly initialized)
    float pitchParam = 0.f;
    float glideParam = 0.f;
    int subOctave = 3;
    int filterMode = 1;

    valley::simd::Float4 vPitchParam = valley::simd::Float4::zero();
    valley::simd::Float4 vPitchModParam = valley::simd::Float4::zero();
    valley::simd::Mask4 vPitchModSource = valley::simd::Mask4::allTrue();
    valley::simd::Float4 vPitchModEnvPol = valley::simd::Float4(1.f);

    valley::simd::Float4 vPwmDepth = valley::simd::Float4::zero();
    valley::simd::Float4 vPulseWidth = valley::simd::Float4(0.5f);
    valley::simd::Float4 vSubWidth = valley::simd::Float4(0.5f);
    valley::simd::Float4 vPwmSource = valley::simd::Float4(1.f);
    valley::simd::Float4 vPwmEnvPol = valley::simd::Float4(1.f);

    valley::simd::Float4 vSawLevel = valley::simd::Float4(0.8f);
    valley::simd::Float4 vPulseLevel = valley::simd::Float4::zero();
    valley::simd::Float4 vSubLevel = valley::simd::Float4::zero();
    valley::simd::Float4 vNoiseLevel = valley::simd::Float4::zero();
    valley::simd::Float4 vExtInLevel = valley::simd::Float4::zero();

    valley::simd::Float4 vFilterKeyTrack = valley::simd::Float4::zero();
    valley::simd::Float4 vFilterCV1Depth = valley::simd::Float4::zero();
    valley::simd::Float4 vFilterCV2Depth = valley::simd::Float4::zero();
    valley::simd::Float4 vFilterLFODepth = valley::simd::Float4::zero();
    valley::simd::Float4 vFilterEnvParam = valley::simd::Float4::zero();
    valley::simd::Float4 vFilterEnvPol = valley::simd::Float4(1.f);
    valley::simd::Float4 vFilterCutoffParam = valley::simd::Float4::zero();
    valley::simd::Float4 vFilterCutoff = valley::simd::Float4::zero();
    valley::simd::Float4 vFilterQParam = valley::simd::Float4::zero();
    valley::simd::Float4 vHpfCutoff = valley::simd::Float4(440.f / 32.f);
    valley::simd::Float4 vVCACVParam = valley::simd::Float4::zero();

    valley::simd::Float4 vAttack = valley::simd::Float4::zero();
    valley::simd::Float4 vDecay = valley::simd::Float4::zero();
    valley::simd::Float4 vSustain = valley::simd::Float4(1.f);
    valley::simd::Float4 vRelease = valley::simd::Float4::zero();

    float lfoValue = 0.f;
    valley::simd::Float4 vLfoValue = valley::simd::Float4::zero();
    float noise = 0.f;
    valley::simd::Float4 vNoise = valley::simd::Float4::zero();

    int numActiveVoices = 1;
    int numActiveVoiceGroups = 1;

    // DSP subcomponents
    VecOnePoleLPFilter vGlide[kMaxNumVoiceGroups];
    VecDirectOsc vOsc[kMaxNumVoiceGroups];
    VecOTAFilter vFilter[kMaxNumVoiceGroups];
    VecOnePoleHPFilter vHighpass[kMaxNumVoiceGroups];
    valley::simd::Float4 vOutputLevel[kMaxNumVoiceGroups] = {
        valley::simd::Float4::zero(),
        valley::simd::Float4::zero(),
        valley::simd::Float4::zero(),
        valley::simd::Float4::zero()
    };

    DLFO lfo;
    PinkNoise pink;
    OnePoleLPFilter lfoSlew;
    VecOnePoleLPFilter vGateSlew[kMaxNumVoiceGroups];
    VecLoopingADSR vEnv[kMaxNumVoiceGroups];

    // Outputs (16-byte aligned for Float4::store / Float4::load)
    alignas(16) float outSaw[kMaxVoices] = {};
    alignas(16) float outPulse[kMaxVoices] = {};
    alignas(16) float outSub[kMaxVoices] = {};
    alignas(16) float outMix[kMaxVoices] = {};
    alignas(16) float outFilter[kMaxVoices] = {};
    alignas(16) float outVca[kMaxVoices] = {};
    alignas(16) float outEnvPos[kMaxVoices] = {};
    alignas(16) float outEnvNeg[kMaxVoices] = {};

    float outLfoSine = 0.f;
    float outLfoTri = 0.f;
    float outLfoSawUp = 0.f;
    float outLfoSawDown = 0.f;
    float outLfoPulse = 0.f;
    float outLfoSH = 0.f;
    float outLfoNoise = 0.f;
};
