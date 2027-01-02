#include <valley/engines/InterzoneEngine.hpp>

#include <cmath>

using valley::simd::Float4;
using valley::simd::Mask4;
using valley::simd::clamp;
using valley::simd::pitchToFreq;
using valley::simd::select;

InterzoneEngine::InterzoneEngine(float sampleRate) {
    lfo.setSampleRate(sampleRate);
    lfoSlew.setSampleRate(sampleRate);
    const double initLfoSlewCutoff = 14000.0 < lfoSlew.getMaxCutoffFreq()
                                         ? 14000.0
                                         : lfoSlew.getMaxCutoffFreq();
    lfoSlew.setCutoffFreq(initLfoSlewCutoff);
    pink.setSampleRate(sampleRate);

    for (int i = 0; i < kMaxNumVoiceGroups; ++i) {
        vOsc[i].setSampleRate(sampleRate);
        vFilter[i].setSampleRate(sampleRate);
        vHighpass[i].setSampleRate(sampleRate);
        vEnv[i].setSampleRate(sampleRate);
        vEnv[i].setTimeScale(1.f);
        vGateSlew[i].setSampleRate(sampleRate);
        vGateSlew[i].setCutoffFreq(90.f);
        vGlide[i].setSampleRate(sampleRate);
    }

    vFilterCutoff = Float4::zero();
    vFilterCutoffParam = Float4::zero();
    updateControlParameters();
}

void InterzoneEngine::setSampleRate(float newSampleRate) {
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

    updateControlParameters();
}

void InterzoneEngine::setNumVoices(int numVoices) {
    numActiveVoices = clip(numVoices, 1, kMaxVoices);
    numActiveVoiceGroups = (numActiveVoices + kNumVoicesPerGroup - 1) / kNumVoicesPerGroup;
}

int InterzoneEngine::getNumVoices() const {
    return numActiveVoices;
}

int InterzoneEngine::getNumActiveVoiceGroups() const {
    return numActiveVoiceGroups;
}

void InterzoneEngine::setGlide(float glide) { glideSlider = glide; }
void InterzoneEngine::setPitchMod(float pitchMod) { pitchModSlider = pitchMod; }
void InterzoneEngine::setPulseWidth(float pulseWidth) { pwSlider = pulseWidth; }
void InterzoneEngine::setPwmDepth(float pwmDepth) { pwModSlider = pwmDepth; }
void InterzoneEngine::setOctave(float octave) { octaveSwitch = octave; }
void InterzoneEngine::setCoarse(float coarse) { coarseKnob = coarse; }
void InterzoneEngine::setFine(float fine) { fineKnob = fine; }
void InterzoneEngine::setPitchModEnvPolarity(float polarity) { pitchModEnvPolSwitch = polarity; }
void InterzoneEngine::setPitchModSource(float source) { pitchModSourceSwitch = source; }
void InterzoneEngine::setPwmEnvPolarity(float polarity) { pwModEnvPolSwitch = polarity; }
void InterzoneEngine::setCoarseMode(float mode) { coarseModeSwitch = mode; }
void InterzoneEngine::setPwmSource(float source) { pwModSourceSwitch = source; }
void InterzoneEngine::setSubOctave(float newSubOctave) { subOctaveSlider = newSubOctave; }
void InterzoneEngine::setSubWave(float subWave) { subWaveSwitch = subWave; }
void InterzoneEngine::setNoiseType(float noiseType) { noiseTypeSwitch = noiseType; }

void InterzoneEngine::setSawLevel(float level) { sawLevelSlider = level; }
void InterzoneEngine::setPulseLevel(float level) { pulseLevelSlider = level; }
void InterzoneEngine::setSubLevel(float level) { subLevelSlider = level; }
void InterzoneEngine::setNoiseLevel(float level) { noiseLevelSlider = level; }
void InterzoneEngine::setExtLevel(float level) { extLevelSlider = level; }

void InterzoneEngine::setFilterCutoff(float cutoff) { filterCutoffSlider = cutoff; }
void InterzoneEngine::setFilterQ(float q) { filterQSlider = q; }
void InterzoneEngine::setFilterHpf(float hpf) { filterHpfSlider = hpf; }
void InterzoneEngine::setFilterPoles(float poles) { filterPolesSwitch = poles; }
void InterzoneEngine::setFilterEnvDepth(float depth) { filterEnvSlider = depth; }
void InterzoneEngine::setFilterLfoDepth(float depth) { filterModSlider = depth; }
void InterzoneEngine::setFilterVOct(float voct) { filterVOctSlider = voct; }
void InterzoneEngine::setFilterEnvPolarity(float polarity) { filterEnvPolSwitch = polarity; }
void InterzoneEngine::setFilterCV1Depth(float depth) { filterCV1Knob = depth; }
void InterzoneEngine::setFilterCV2Depth(float depth) { filterCV2Knob = depth; }

void InterzoneEngine::setEnvAttack(float attack) { envAttackSlider = attack; }
void InterzoneEngine::setEnvDecay(float decay) { envDecaySlider = decay; }
void InterzoneEngine::setEnvSustain(float sustain) { envSustainSlider = sustain; }
void InterzoneEngine::setEnvRelease(float release) { envReleaseSlider = release; }
void InterzoneEngine::setEnvLength(float length) { envLengthSwitch = length; }
void InterzoneEngine::setEnvCycle(float cycle) { envCycleSwitch = cycle; }
void InterzoneEngine::setEnvManualGate(float manualGate) { envManualSwitch = manualGate; }

void InterzoneEngine::setLfoRate(float rate) { lfoRateSlider = rate; }
void InterzoneEngine::setLfoFine(float fine) { lfoFineKnob = fine; }
void InterzoneEngine::setLfoSlew(float slew) { lfoSlewKnob = slew; }
void InterzoneEngine::setLfoWave(float wave) { lfoWaveKnob = wave; }
void InterzoneEngine::setVcaSource(float source) { vcaSourceSwitch = source; }
void InterzoneEngine::setVcaLevelCVDepth(float depth) { vcaLevelCVKnob = depth; }

void InterzoneEngine::setLfoRateInput(float voltage) { lfoRateIn = voltage; }
void InterzoneEngine::setLfoTrigInput(float voltage) { lfoTrigIn = voltage; }
void InterzoneEngine::setLfoSyncInput(float voltage) { lfoSyncIn = voltage; }

void InterzoneEngine::setVoiceGroupVOct1(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumVoiceGroups) {
        v.store(voct1 + group * kNumVoicesPerGroup);
    }
}

void InterzoneEngine::setVoiceGroupVOct2(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumVoiceGroups) {
        v.store(voct2 + group * kNumVoicesPerGroup);
    }
}

void InterzoneEngine::setVoiceGroupPwMod(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumVoiceGroups) {
        v.store(pwModIn + group * kNumVoicesPerGroup);
    }
}

void InterzoneEngine::setVoiceGroupGate(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumVoiceGroups) {
        v.store(gateIn + group * kNumVoicesPerGroup);
    }
}

void InterzoneEngine::setVoiceGroupTrigger(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumVoiceGroups) {
        v.store(trigIn + group * kNumVoicesPerGroup);
    }
}

void InterzoneEngine::setVoiceGroupExtInput(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumVoiceGroups) {
        v.store(extIn + group * kNumVoicesPerGroup);
    }
}

void InterzoneEngine::setVoiceGroupFilterCutoffCV1(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumVoiceGroups) {
        v.store(filterCutoffIn1 + group * kNumVoicesPerGroup);
    }
}

void InterzoneEngine::setVoiceGroupFilterCutoffCV2(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumVoiceGroups) {
        v.store(filterCutoffIn2 + group * kNumVoicesPerGroup);
    }
}

void InterzoneEngine::setVoiceGroupFilterResCV(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumVoiceGroups) {
        v.store(filterResIn + group * kNumVoicesPerGroup);
    }
}

void InterzoneEngine::setVoiceGroupVcaLevelCV(int group, const Float4& v) {
    if (group >= 0 && group < kMaxNumVoiceGroups) {
        v.store(vcaLevelCVIn + group * kNumVoicesPerGroup);
    }
}

void InterzoneEngine::setVoiceVOct1(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) { voct1[voice] = v; }
}

void InterzoneEngine::setVoiceVOct2(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) { voct2[voice] = v; }
}

void InterzoneEngine::setVoicePwMod(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) { pwModIn[voice] = v; }
}

void InterzoneEngine::setVoiceGate(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) { gateIn[voice] = v; }
}

void InterzoneEngine::setVoiceTrigger(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) { trigIn[voice] = v; }
}

void InterzoneEngine::setVoiceExtInput(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) { extIn[voice] = v; }
}

void InterzoneEngine::setVoiceFilterCutoffCV1(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) { filterCutoffIn1[voice] = v; }
}

void InterzoneEngine::setVoiceFilterCutoffCV2(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) { filterCutoffIn2[voice] = v; }
}

void InterzoneEngine::setVoiceFilterResCV(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) { filterResIn[voice] = v; }
}

void InterzoneEngine::setVoiceVcaLevelCV(int voice, float v) {
    if (voice >= 0 && voice < kMaxVoices) { vcaLevelCVIn[voice] = v; }
}

void InterzoneEngine::updateControlParameters() {
    lfo.setFrequency(0.1f * std::pow(2.f, lfoRateSlider + lfoFineKnob + lfoRateIn));
    lfoSlew.setCutoffFreq(1760.f * std::pow(2.f, (lfoSlewKnob * 2.f) * -6.f));

    glideParam = 330.f * std::pow(2.f, (glideSlider * 2.f) * -7.f);

    pitchParam = coarseModeSwitch > 0.5f ? semitone(coarseKnob + 0.04f) : coarseKnob;
    pitchParam -= 1.f;
    pitchParam += static_cast<int>(octaveSwitch) + fineKnob;
    vPitchParam = Float4(pitchParam);

    vPulseWidth = Float4(pwSlider);
    vPwmDepth = Float4(pwModSlider);
    vPwmEnvPol = Float4(pwModEnvPolSwitch) * Float4(-2.f) + Float4(1.f);
    vPwmSource = Float4(pwModSourceSwitch);
    subOctave = static_cast<int>(subOctaveSlider);

    vSawLevel = Float4(sawLevelSlider);
    vPulseLevel = Float4(pulseLevelSlider);
    vSubLevel = Float4(subLevelSlider);
    vNoiseLevel = Float4(noiseLevelSlider);
    vExtInLevel = Float4(extLevelSlider);

    vFilterCV1Depth = Float4(filterCV1Knob);
    vFilterCV2Depth = Float4(filterCV2Knob);
    vFilterLFODepth = Float4(filterModSlider);
    vFilterLFODepth = vFilterLFODepth * vFilterLFODepth * Float4(5.f);
    vFilterEnvParam = Float4(filterEnvSlider * 10.f);
    vFilterEnvPol = Float4(filterEnvPolSwitch) * Float4(2.f) - Float4(1.f);
    vFilterCutoffParam = Float4(filterCutoffSlider);
    vFilterQParam = Float4(filterQSlider);
    filterMode = static_cast<int>(filterPolesSwitch);
    vFilterKeyTrack = Float4(filterVOctSlider);

    vHpfCutoff = Float4(440.f * std::pow(2.0f, filterHpfSlider - 5.f));
    vVCACVParam = Float4(vcaLevelCVKnob * 0.1f);

    vAttack = Float4(envAttackSlider);
    vDecay = Float4(envDecaySlider);
    vSustain = Float4(envSustainSlider);
    vRelease = Float4(envReleaseSlider);

    for (int i = 0; i < kMaxNumVoiceGroups; ++i) {
        vGlide[i].setCutoffFreq(glideParam);
        vEnv[i].setADSR(vAttack, vDecay, vSustain, vRelease);
        vEnv[i].looping = envCycleSwitch > 0.5f;
        vEnv[i].setTimeScale(envLengthSwitch > 0.5f ? 10.f : 1.f);
        vHighpass[i].setCutoffFreq(vHpfCutoff);
    }
}

void InterzoneEngine::process(bool refreshParams, const float* deterministicNoiseOverride) {
    if (refreshParams) {
        updateControlParameters();
    }

    // LFO & noise conditioning
    lfo.sync(lfoSyncIn);
    lfo.trigger(lfoTrigIn);
    lfo.process();

    const int lfoWaveIndex = clip(static_cast<int>(lfoWaveKnob), 0, static_cast<int>(DLFO::NUM_WAVES) - 1);
    lfoSlew.input = lfo.out[lfoWaveIndex];
    lfoSlew.process();
    lfoValue = lfoSlewKnob > 0.0001f ? static_cast<float>(lfoSlew.output)
                                     : static_cast<float>(lfoSlew.input);
    vLfoValue = Float4(lfoValue);

    pink.process();
    if (deterministicNoiseOverride != nullptr) {
        noise = *deterministicNoiseOverride;
    } else {
        noise = noiseTypeSwitch > 0.5f ? static_cast<float>(pink.getValue())
                                       : lfo.out[DLFO::NOISE_WAVE];
    }
    vNoise = Float4(noise);

    // Forward lane order: lane 0 (voice 0) receives manual gate, lanes 1..3 receive 0.
    const Float4 vManualGate(envManualSwitch, 0.f, 0.f, 0.f);

    vPitchModEnvPol = Float4(pitchModEnvPolSwitch * 2.f - 1.f);
    vPitchModSource = pitchModSourceSwitch > 0.5f ? Mask4::zero() : Mask4::allTrue();
    vPitchModParam = Float4(pitchModSlider);
    vPitchModParam = vPitchModParam * vPitchModParam;
    vSubWidth = Float4(subWaveSwitch < 1.f ? 0.75f : 0.5f);

    // Tick per-voice-group CV and envelopes
    for (int i = 0; i < numActiveVoiceGroups; ++i) {
        const int startChan = i * kNumVoicesPerGroup;
        Float4 vPitch = Float4::load(voct1 + startChan) + Float4::load(voct2 + startChan);

        Float4 vGate = Float4::load(gateIn + startChan);
        if (i == 0) {
            vGate = vGate + vManualGate;
        }
        const Float4 vTrigger = Float4::load(trigIn + startChan);
        vGateSlew[i].process(vGate);

        vEnv[i].process(vGate, vTrigger);
        const Float4 vEnvVal = vEnv[i].env;
        const Float4 vVCACVInput = Float4::load(vcaLevelCVIn + startChan);
        vOutputLevel[i] = vcaSourceSwitch > 0.5f ? vGateSlew[i].z : vEnvVal;
        vOutputLevel[i] = vOutputLevel[i] + vVCACVInput * vVCACVParam;
        vOutputLevel[i] = clamp(vOutputLevel[i], Float4::zero(), Float4(1.f));
        (vEnvVal * Float4(10.f)).store(outEnvPos + startChan);
        (vEnvVal * Float4(-10.f)).store(outEnvNeg + startChan);

        vPitch = vGlide[i].process(vPitch);
        const Float4 vFilterCV1In = Float4::load(filterCutoffIn1 + startChan) * vFilterCV1Depth;
        const Float4 vFilterCV2In = Float4::load(filterCutoffIn2 + startChan) * vFilterCV2Depth;
        vFilterCutoff = vFilterCutoffParam + (vFilterCV1In + vFilterCV2In);
        vFilterCutoff = vFilterCutoff + vPitch * vFilterKeyTrack;
        vFilterCutoff = vFilterCutoff + vLfoValue * vFilterLFODepth;
        vFilterCutoff = vFilterCutoff + (vEnvVal * vFilterEnvPol) * vFilterEnvParam;
        const Float4 vFilterQ = vFilterQParam + Float4::load(filterResIn + startChan);

        Float4 vOscPitchMod = select(vPitchModSource, vLfoValue, vEnvVal * vPitchModEnvPol);
        vOscPitchMod = vOscPitchMod * vPitchModParam;
        vPitch = vPitch + vPitchParam;
        const Float4 vFreq = pitchToFreq(vPitch + vOscPitchMod);
        vOsc[i].setFrequency(vFreq);
        vOsc[i].setSubOctave(subOctave);

        const Float4 vExternalPwm = Float4::load(pwModIn + startChan) * Float4(-0.1f);
        const Float4 vLfoPwm(lfoValue * -0.5f - 0.5f);
        const Float4 vEnvPwm = vEnvVal * vPwmEnvPol;

        Float4 vPwm = select(vPwmSource == Float4(static_cast<float>(LFO_PWM)), vLfoPwm, vExternalPwm);
        vPwm = select(vPwmSource == Float4(static_cast<float>(ENVELOPE_PWM)), vEnvPwm, vPwm);
        vPwm = vPwm * vPwmDepth + vPulseWidth;
        vOsc[i].pwm = clamp(vPwm, Float4::zero(), Float4(0.5f));
        vOsc[i].setSubWidth(vSubWidth);

        vFilter[i].setCutoff(vFilterCutoff);
        vFilter[i].setQ(vFilterQ);
        vFilter[i].setMode(filterMode);
    }

    // Tick the audio synth chain
    for (int i = 0; i < numActiveVoiceGroups; ++i) {
        const int startChan = i * kNumVoicesPerGroup;
        vOsc[i].process();
        const Float4 vSubWave = subWaveSwitch > 1.f ? vOsc[i].subSaw : vOsc[i].subPulse;
        const Float4 vExtInput = Float4::load(extIn + startChan);

        Float4 vMix = vOsc[i].saw * vSawLevel;
        vMix = vMix + vOsc[i].pulse * vPulseLevel;
        vMix = vMix + vSubWave * vSubLevel;
        vMix = vMix + vNoise * vNoiseLevel;
        vMix = vMix + vExtInput * vExtInLevel;
        const Float4 vFilterInput = vMix * Float4(2.f);

        vFilter[i].process(vFilterInput + vNoise * Float4(8e-5f));
        const Float4 vFilterOutput = vHighpass[i].process(vFilter[i].out * Float4(5.f));
        const Float4 vOutput = clamp(vFilterOutput * vOutputLevel[i], Float4(-10.f), Float4(10.f));

        (vOsc[i].saw * Float4(5.f)).store(outSaw + startChan);
        (vOsc[i].pulse * Float4(5.f)).store(outPulse + startChan);
        (vSubWave * Float4(5.f)).store(outSub + startChan);
        vMix.store(outMix + startChan);
        vFilterOutput.store(outFilter + startChan);
        vOutput.store(outVca + startChan);
    }

    outLfoSine = lfo.out[DLFO::SINE_WAVE] * 5.f;
    outLfoTri = lfo.out[DLFO::TRI_WAVE] * 5.f;
    outLfoSawUp = lfo.out[DLFO::SAW_UP_WAVE] * 5.f;
    outLfoSawDown = lfo.out[DLFO::SAW_DOWN_WAVE] * 5.f;
    outLfoPulse = lfo.out[DLFO::SQUARE_WAVE] * 5.f;
    outLfoSH = lfo.out[DLFO::SH_WAVE] * 5.f;
    outLfoNoise = noise * 5.f;
}

float InterzoneEngine::getSawOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outSaw[voice] : 0.f;
}

float InterzoneEngine::getPulseOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outPulse[voice] : 0.f;
}

float InterzoneEngine::getSubOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outSub[voice] : 0.f;
}

float InterzoneEngine::getMixOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outMix[voice] : 0.f;
}

float InterzoneEngine::getFilterOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outFilter[voice] : 0.f;
}

float InterzoneEngine::getVcaOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outVca[voice] : 0.f;
}

float InterzoneEngine::getEnvPositiveOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outEnvPos[voice] : 0.f;
}

float InterzoneEngine::getEnvNegativeOutput(int voice) const {
    return (voice >= 0 && voice < kMaxVoices) ? outEnvNeg[voice] : 0.f;
}

Float4 InterzoneEngine::getVoiceGroupSawOutput(int group) const {
    return (group >= 0 && group < kMaxNumVoiceGroups)
               ? Float4::load(outSaw + group * kNumVoicesPerGroup)
               : Float4::zero();
}

Float4 InterzoneEngine::getVoiceGroupPulseOutput(int group) const {
    return (group >= 0 && group < kMaxNumVoiceGroups)
               ? Float4::load(outPulse + group * kNumVoicesPerGroup)
               : Float4::zero();
}

Float4 InterzoneEngine::getVoiceGroupSubOutput(int group) const {
    return (group >= 0 && group < kMaxNumVoiceGroups)
               ? Float4::load(outSub + group * kNumVoicesPerGroup)
               : Float4::zero();
}

Float4 InterzoneEngine::getVoiceGroupMixOutput(int group) const {
    return (group >= 0 && group < kMaxNumVoiceGroups)
               ? Float4::load(outMix + group * kNumVoicesPerGroup)
               : Float4::zero();
}

Float4 InterzoneEngine::getVoiceGroupFilterOutput(int group) const {
    return (group >= 0 && group < kMaxNumVoiceGroups)
               ? Float4::load(outFilter + group * kNumVoicesPerGroup)
               : Float4::zero();
}

Float4 InterzoneEngine::getVoiceGroupVcaOutput(int group) const {
    return (group >= 0 && group < kMaxNumVoiceGroups)
               ? Float4::load(outVca + group * kNumVoicesPerGroup)
               : Float4::zero();
}

Float4 InterzoneEngine::getVoiceGroupEnvPositiveOutput(int group) const {
    return (group >= 0 && group < kMaxNumVoiceGroups)
               ? Float4::load(outEnvPos + group * kNumVoicesPerGroup)
               : Float4::zero();
}

Float4 InterzoneEngine::getVoiceGroupEnvNegativeOutput(int group) const {
    return (group >= 0 && group < kMaxNumVoiceGroups)
               ? Float4::load(outEnvNeg + group * kNumVoicesPerGroup)
               : Float4::zero();
}

float InterzoneEngine::getLfoSineOutput() const { return outLfoSine; }
float InterzoneEngine::getLfoTriOutput() const { return outLfoTri; }
float InterzoneEngine::getLfoSawUpOutput() const { return outLfoSawUp; }
float InterzoneEngine::getLfoSawDownOutput() const { return outLfoSawDown; }
float InterzoneEngine::getLfoPulseOutput() const { return outLfoPulse; }
float InterzoneEngine::getLfoSHOutput() const { return outLfoSH; }
float InterzoneEngine::getLfoNoiseOutput() const { return outLfoNoise; }
float InterzoneEngine::getLfoValue() const { return lfoValue; }
