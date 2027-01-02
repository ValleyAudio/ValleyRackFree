#include "Interzone.hpp"

namespace {
inline valley::simd::Float4 readPolyInput(Input& input, int startChan) {
    return input.isMonophonic()
               ? valley::simd::Float4(input.getVoltage(0))
               : valley::simd::Float4::loadu(input.getVoltages(startChan));
}
} // namespace

Interzone::Interzone() : engine(APP->engine->getSampleRate()) {
    config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
    configParam(Interzone::GLIDE_PARAM, 0.f, 1.f, 0.f, "Glide", "%", 0.f, 100.f);
    configParam(Interzone::PITCH_MOD_PARAM, 0.f, 1.f, 0.f, "Pitch Mod Depth", " Oct", 0.f);
    configParam(Interzone::PW_PARAM, 0.5f, 0.f, 0.5f, "Pulse Width", "% Duty Cycle", 0.f, 100.f);
    configParam(Interzone::PW_MOD_PARAM, 0.f, 0.5f, 0.f, "PWM Depth", "%", 0.f, 200.f);
    configSwitch(Interzone::OCTAVE_PARAM, -2.f, 2.f, 0.f, "Octave", {"32'", "16'", "8'", "4'", "2'"});

    configParam(Interzone::COARSE_PARAM, 0.f, 2.f, 1.f, "Coarse Tune", " Semitones", 0.f, 12.f, -12.f);
    configParam(Interzone::FINE_PARAM, -0.0833333f, 0.0833333f, 0.f, "Fine Tune");
    configSwitch(Interzone::PITCH_MOD_ENV_POL_PARAM, 0.f, 1.f, 1.f, "Pitch Mod Envelope Polarity", {"Negative", "Positive"});
    configSwitch(Interzone::PITCH_MOD_SOURCE_PARAM, 0.0f, 1.f, 0.f, "Pitch Mod Source", {"LFO", "Envelope"});
    configSwitch(Interzone::PW_MOD_ENV_POL_PARAM, 0.f, 1.f, 0.f, "PWM Envelope Polarity", {"Negative", "Positive"});
    configSwitch(Interzone::COARSE_MODE_PARAM, 0.f, 1.f, 0.f, "Coarse Tune Quantisation", {"Continuous", "Semitone"});
    configSwitch(Interzone::PW_MOD_SOURCE_PARAM, 0.0f, 2.f, 1.f, "PWM Source", {"External", "LFO", "Envelope"});
    configParam(Interzone::SUB_OCTAVE_PARAM, 0.f, 6.f, 3.f, "Sub Wave Octave");

    configParam(Interzone::SAW_LEVEL_PARAM, 0.f, 1.f, 0.8f, "Saw Wave Level", "%", 0.f, 100.f);
    configParam(Interzone::PULSE_LEVEL_PARAM, 0.f, 1.f, 0.f, "Pulse Wave Level", "%", 0.f, 100.f);
    configParam(Interzone::SUB_LEVEL_PARAM, 0.f, 1.f, 0.f, "Sub Wave Level", "%", 0.f, 100.f);
    configParam(Interzone::NOISE_LEVEL_PARAM, 0.f, 1.f, 0.f, "Noise Level", "%", 0.f, 100.f);
    configParam(Interzone::EXT_LEVEL_PARAM, 0.f, 1.f, 0.f, "External Input Level", "%", 0.f, 100.f);
    configSwitch(Interzone::SUB_WAVE_PARAM, 0.0f, 2.f, 1.f, "Sub Wave Type", {"Pulse", "Square", "Saw"});
    configSwitch(Interzone::NOISE_TYPE_PARAM, 0.0f, 1.f, 0.0f, "Noise Type", {"White", "Pink"});

    configParam(Interzone::FILTER_CUTOFF_PARAM, 0.f, 10.0f, 10.f, "Filter Cutoff", "%", 0.f, 10.f);
    configParam(Interzone::FILTER_Q_PARAM, 0.f, 10.f, 0.f, "Filter Resonance", "%", 0.f, 10.f);
    configParam(Interzone::FILTER_HPF_PARAM, 0.f, 10.0f, 0.f, "High Pass Filter Cutoff", "%", 0.f, 10.f);
    configSwitch(Interzone::FILTER_POLES_PARAM, 0.f, 1.f, 1.f, "Filter Poles", {"2", "4"});
    configParam(Interzone::FILTER_ENV_PARAM, 0.f, 1.f, 0.f, "Filter Envelope Depth", "%", 0.f, 100.f);
    configParam(Interzone::FILTER_MOD_PARAM, 0.f, 1.f, 0.f, "Filter LFO Mod Depth", "%", 0.f, 100.f);
    configParam(Interzone::FILTER_VOCT_PARAM, 0.f, 1.f, 0.f, "Filter V/Oct Tracking", "%", 0.f, 100.f);
    configSwitch(Interzone::FILTER_ENV_POL_PARAM, 0.f, 1.f, 1.f, "Filter Envelope Polarity", {"Negative", "Positive"});
    configParam(Interzone::FILTER_CV_1_PARAM, -1.0f, 1.f, 0.f, "Filter Cutoff CV 1 Depth", "x");
    configParam(Interzone::FILTER_CV_2_PARAM, -1.0f, 1.f, 0.f, "Filter Cutoff CV 2 Depth", "x");

    configParam(Interzone::ENV_ATTACK_PARAM, 0.f, 1.f, 0.f, "Attack Time", "%", 0.f, 100.f);
    configParam(Interzone::ENV_DECAY_PARAM, 0.f, 1.f, 0.f, "Decay Time", "%", 0.f, 100.f);
    configParam(Interzone::ENV_SUSTAIN_PARAM, 0.f, 1.f, 1.f, "Sustain Level", "%", 0.f, 100.f);
    configParam(Interzone::ENV_RELEASE_PARAM, 0.f, 1.f, 0.f, "Release Time", "%", 0.f, 100.f);
    configSwitch(Interzone::ENV_LENGTH_PARAM, 0.0f, 1.f, 0.f, "Envelope Time Scale", {"Short", "Long"});
    configSwitch(Interzone::ENV_CYCLE_PARAM, 0.0f, 1.f, 0.f, "Envelope Loop Mode", {"Single Gate", "Cycle"});
    configSwitch(Interzone::ENV_MANUAL_PARAM, 0.f, 1.f, 0.f, "Envelope Manual Gate", {"Off", "On"});

    configParam(Interzone::LFO_RATE_PARAM, 0.f, 11.f, 0.f, "LFO Rate", "%", 0.f, 9.090909f);
    configParam(Interzone::LFO_FINE_PARAM, -0.5f, 0.5f, 0.f, "LFO Fine Tune");
    configParam(Interzone::LFO_SLEW_PARAM, 0.f, 1.f, 0.f, "LFO Slew", "%", 0.f, 100.f);
    configSwitch(Interzone::LFO_WAVE_PARAM, 0.f, 6.f, 0.f, "LFO Wave", {"Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Sample + Hold", "Noise"});
    configSwitch(Interzone::VCA_SOURCE_PARAM, 0.0f, 1.f, 0.0f, "VCA Source", {"Envelope", "Gate"});
    configParam(Interzone::VCA_LEVEL_CV_PARAM, -1.f, 1.f, 0.f, "VCA Level CV Depth", "x");

    configInput(VOCT_INPUT_1, "V/Oct / pitch");
    configInput(VOCT_INPUT_2, "V/Oct / pitch");
    configInput(PW_MOD_INPUT, "Pulse width modulation");
    configInput(GATE_INPUT, "Gate");
    configInput(TRIG_INPUT, "Trigger");
    configInput(EXT_INPUT, "Mixer external");
    configInput(FILTER_CUTOFF_INPUT_1, "Filter cutoff CV");
    configInput(FILTER_CUTOFF_INPUT_2, "Filter cutoff CV");
    configInput(FILTER_RES_INPUT, "Filter resonance CV");
    configInput(FILTER_INPUT, "Filter external");
    configInput(LFO_RATE_INPUT, "LFO rate CV");
    configInput(LFO_TRIG_INPUT, "LFO S+H trigger");
    configInput(LFO_SYNC_INPUT, "LFO sync");
    configInput(VCA_LEVEL_CV_INPUT, "VCA level CV");

    configOutput(SAW_OUTPUT, "Sawtooth");
    configOutput(PULSE_OUTPUT, "Pulse");
    configOutput(SUB_OUTPUT, "Sub oscillator");
    configOutput(MIX_OUTPUT, "Mixer");
    configOutput(FILTER_OUTPUT, "Filter");
    configOutput(VCA_OUTPUT, "VCA");
    configOutput(LFO_SINE_OUTPUT, "LFO sine");
    configOutput(LFO_TRI_OUTPUT, "LFO triangle");
    configOutput(LFO_SAW_UP_OUTPUT, "LFO rising sawtooth");
    configOutput(LFO_SAW_DOWN_OUTPUT, "LFO falling ramp");
    configOutput(LFO_PULSE_OUTPUT, "LFO pulse");
    configOutput(LFO_SH_OUTPUT, "LFO sample and hold");
    configOutput(LFO_NOISE_OUTPUT, "LFO noise");
    configOutput(ENV_POSITIVE_OUTPUT, "Envelope positive");
    configOutput(ENV_NEGATIVE_OUTPUT, "Envelope negative");

    cvDivider.setDivision(16);
}

void Interzone::process(const ProcessArgs &args) {
    (void)args;

    int numActiveVoices = std::max(inputs[VOCT_INPUT_1].getChannels(),
                                   inputs[VOCT_INPUT_2].getChannels());
    numActiveVoices = numActiveVoices < 1 ? 1 : numActiveVoices;
    engine.setNumVoices(numActiveVoices);
    const int numActiveVoiceGroups = engine.getNumActiveVoiceGroups();

    outputs[SAW_OUTPUT].setChannels(numActiveVoices);
    outputs[PULSE_OUTPUT].setChannels(numActiveVoices);
    outputs[SUB_OUTPUT].setChannels(numActiveVoices);
    outputs[MIX_OUTPUT].setChannels(numActiveVoices);
    outputs[FILTER_OUTPUT].setChannels(numActiveVoices);
    outputs[VCA_OUTPUT].setChannels(numActiveVoices);
    outputs[ENV_POSITIVE_OUTPUT].setChannels(numActiveVoices);
    outputs[ENV_NEGATIVE_OUTPUT].setChannels(numActiveVoices);

    if (cvDivider.process()) {
        engine.setLfoRate(params[LFO_RATE_PARAM].getValue());
        engine.setLfoFine(params[LFO_FINE_PARAM].getValue());
        engine.setLfoRateInput(inputs[LFO_RATE_INPUT].getVoltage());
        engine.setLfoSlew(params[LFO_SLEW_PARAM].getValue());
        engine.setGlide(params[GLIDE_PARAM].getValue());

        engine.setCoarseMode(params[COARSE_MODE_PARAM].getValue());
        engine.setCoarse(params[COARSE_PARAM].getValue());
        engine.setOctave(params[OCTAVE_PARAM].getValue());
        engine.setFine(params[FINE_PARAM].getValue());

        engine.setPulseWidth(params[PW_PARAM].getValue());
        engine.setPwmDepth(params[PW_MOD_PARAM].getValue());
        engine.setPwmEnvPolarity(params[PW_MOD_ENV_POL_PARAM].getValue());
        engine.setPwmSource(params[PW_MOD_SOURCE_PARAM].getValue());
        engine.setSubOctave(params[SUB_OCTAVE_PARAM].getValue());

        engine.setSawLevel(params[SAW_LEVEL_PARAM].getValue());
        engine.setPulseLevel(params[PULSE_LEVEL_PARAM].getValue());
        engine.setSubLevel(params[SUB_LEVEL_PARAM].getValue());
        engine.setNoiseLevel(params[NOISE_LEVEL_PARAM].getValue());
        engine.setExtLevel(params[EXT_LEVEL_PARAM].getValue());

        engine.setFilterCV1Depth(params[FILTER_CV_1_PARAM].getValue());
        engine.setFilterCV2Depth(params[FILTER_CV_2_PARAM].getValue());
        engine.setFilterLfoDepth(params[FILTER_MOD_PARAM].getValue());
        engine.setFilterEnvDepth(params[FILTER_ENV_PARAM].getValue());
        engine.setFilterEnvPolarity(params[FILTER_ENV_POL_PARAM].getValue());
        engine.setFilterCutoff(params[FILTER_CUTOFF_PARAM].getValue());
        engine.setFilterQ(params[FILTER_Q_PARAM].getValue());
        engine.setFilterPoles(params[FILTER_POLES_PARAM].getValue());
        engine.setFilterVOct(params[FILTER_VOCT_PARAM].getValue());
        engine.setFilterHpf(params[FILTER_HPF_PARAM].getValue());
        engine.setVcaLevelCVDepth(params[VCA_LEVEL_CV_PARAM].getValue());

        engine.setEnvAttack(params[ENV_ATTACK_PARAM].getValue());
        engine.setEnvDecay(params[ENV_DECAY_PARAM].getValue());
        engine.setEnvSustain(params[ENV_SUSTAIN_PARAM].getValue());
        engine.setEnvRelease(params[ENV_RELEASE_PARAM].getValue());
        engine.setEnvCycle(params[ENV_CYCLE_PARAM].getValue());
        engine.setEnvLength(params[ENV_LENGTH_PARAM].getValue());

        engine.updateControlParameters();
    }

    engine.setLfoSyncInput(inputs[LFO_SYNC_INPUT].getVoltage());
    engine.setLfoTrigInput(inputs[LFO_TRIG_INPUT].getVoltage());
    engine.setLfoWave(params[LFO_WAVE_PARAM].getValue());
    engine.setLfoSlew(params[LFO_SLEW_PARAM].getValue());
    engine.setNoiseType(params[NOISE_TYPE_PARAM].getValue());

    engine.setEnvManualGate(params[ENV_MANUAL_PARAM].getValue());
    engine.setPitchModEnvPolarity(params[PITCH_MOD_ENV_POL_PARAM].getValue());
    engine.setPitchModSource(params[PITCH_MOD_SOURCE_PARAM].getValue());
    engine.setPitchMod(params[PITCH_MOD_PARAM].getValue());
    engine.setSubWave(params[SUB_WAVE_PARAM].getValue());
    engine.setVcaSource(params[VCA_SOURCE_PARAM].getValue());

    for (int i = 0; i < numActiveVoiceGroups; ++i) {
        const int startChan = i * InterzoneEngine::kNumVoicesPerGroup;
        engine.setVoiceGroupVOct1(i, readPolyInput(inputs[VOCT_INPUT_1], startChan));
        engine.setVoiceGroupVOct2(i, readPolyInput(inputs[VOCT_INPUT_2], startChan));
        engine.setVoiceGroupGate(i, readPolyInput(inputs[GATE_INPUT], startChan));
        engine.setVoiceGroupTrigger(i, readPolyInput(inputs[TRIG_INPUT], startChan));
        engine.setVoiceGroupVcaLevelCV(i, readPolyInput(inputs[VCA_LEVEL_CV_INPUT], startChan));
        engine.setVoiceGroupFilterCutoffCV1(i, readPolyInput(inputs[FILTER_CUTOFF_INPUT_1], startChan));
        engine.setVoiceGroupFilterCutoffCV2(i, readPolyInput(inputs[FILTER_CUTOFF_INPUT_2], startChan));
        engine.setVoiceGroupFilterResCV(i, readPolyInput(inputs[FILTER_RES_INPUT], startChan));
        engine.setVoiceGroupPwMod(i, readPolyInput(inputs[PW_MOD_INPUT], startChan));
        engine.setVoiceGroupExtInput(i, readPolyInput(inputs[EXT_INPUT], startChan));
    }

    engine.process(false);

    lights[LFO_LIGHT].value = engine.getLfoValue();
    const float gateLevel = (inputs[GATE_INPUT].getVoltageSum() + params[ENV_MANUAL_PARAM].getValue()) > 0.5f ? 1.f : 0.f;
    lights[ENV_LIGHT].value = clamp(gateLevel, 0.f, 1.f);

    for (int i = 0; i < numActiveVoiceGroups; ++i) {
        const int startChan = i * InterzoneEngine::kNumVoicesPerGroup;
        engine.getVoiceGroupEnvPositiveOutput(i).storeu(outputs[ENV_POSITIVE_OUTPUT].getVoltages(startChan));
        engine.getVoiceGroupEnvNegativeOutput(i).storeu(outputs[ENV_NEGATIVE_OUTPUT].getVoltages(startChan));
        engine.getVoiceGroupSawOutput(i).storeu(outputs[SAW_OUTPUT].getVoltages(startChan));
        engine.getVoiceGroupPulseOutput(i).storeu(outputs[PULSE_OUTPUT].getVoltages(startChan));
        engine.getVoiceGroupSubOutput(i).storeu(outputs[SUB_OUTPUT].getVoltages(startChan));
        engine.getVoiceGroupMixOutput(i).storeu(outputs[MIX_OUTPUT].getVoltages(startChan));
        engine.getVoiceGroupFilterOutput(i).storeu(outputs[FILTER_OUTPUT].getVoltages(startChan));
        engine.getVoiceGroupVcaOutput(i).storeu(outputs[VCA_OUTPUT].getVoltages(startChan));
    }

    outputs[LFO_SINE_OUTPUT].setVoltage(engine.getLfoSineOutput());
    outputs[LFO_TRI_OUTPUT].setVoltage(engine.getLfoTriOutput());
    outputs[LFO_SAW_UP_OUTPUT].setVoltage(engine.getLfoSawUpOutput());
    outputs[LFO_SAW_DOWN_OUTPUT].setVoltage(engine.getLfoSawDownOutput());
    outputs[LFO_PULSE_OUTPUT].setVoltage(engine.getLfoPulseOutput());
    outputs[LFO_SH_OUTPUT].setVoltage(engine.getLfoSHOutput());
    outputs[LFO_NOISE_OUTPUT].setVoltage(engine.getLfoNoiseOutput());
}

void Interzone::onSampleRateChange() {
    engine.setSampleRate(APP->engine->getSampleRate());
}

json_t* Interzone::dataToJson()  {
    json_t *rootJ = json_object();
    json_object_set_new(rootJ, "panelStyle", json_integer(panelStyle));
    return rootJ;
}

void Interzone::dataFromJson(json_t *rootJ) {
    json_t *panelStyleJ = json_object_get(rootJ, "panelStyle");
    panelStyle = json_integer_value(panelStyleJ);
}

////////////////////////////////////////////////////////////////////////////////////////////////////

void InterzonePanelStyleItem::onAction(const event::Action &e) {
    module->panelStyle = panelStyle;
}

void InterzonePanelStyleItem::step() {
    rightText = (module->panelStyle == panelStyle) ? "✔" : "";
    MenuItem::step();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

InterzoneWidget::InterzoneWidget(Interzone* module) {
    setModule(module);

    darkPanel = new SvgPanel;
    darkPanel->setBackground(APP->window->loadSvg(asset::plugin(pluginInstance, "res/InterzonePanelDark.svg")));
    if(module) {
        lightPanel = new SvgPanel;
        lightPanel->setBackground(APP->window->loadSvg(asset::plugin(pluginInstance, "res/InterzonePanelLight.svg")));
        lightPanel->visible = false;
        addChild(lightPanel);
    }
    setPanel(darkPanel);

    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    // Params

    addParam(createParam<OrangeSlider>(VCOGlideSliderPos, module, Interzone::GLIDE_PARAM));
    addParam(createParam<OrangeSlider>(VCOModSliderPos, module, Interzone::PITCH_MOD_PARAM));
    addParam(createParam<OrangeSlider>(VCOWidthSliderPos, module, Interzone::PW_PARAM));
    addParam(createParam<OrangeSlider>(VCOPWMSliderPos, module, Interzone::PW_MOD_PARAM));

    RoganMedOrange* VCOOctaveKnob = createParam<RoganMedOrange>(VCOOctavePos, module, Interzone::OCTAVE_PARAM);
    if (module) {
        VCOOctaveKnob->smooth = false;
        VCOOctaveKnob->getParamQuantity()->snapEnabled = true;
        VCOOctaveKnob->minAngle = octaveMinAngle;
        VCOOctaveKnob->maxAngle = octaveMaxAngle;
    }
    addParam(VCOOctaveKnob);

    addParam(createParam<RoganSmallOrange>(VCOCoarsePos, module, Interzone::COARSE_PARAM));
    addParam(createParam<RoganSmallOrange>(VCOFinePos, module, Interzone::FINE_PARAM));
    addParam(createParam<CKSS>(VCOModEnvPolPos, module, Interzone::PITCH_MOD_ENV_POL_PARAM));
    addParam(createParam<CKSS>(VCOModSourcePos, module, Interzone::PITCH_MOD_SOURCE_PARAM));
    addParam(createParam<CKSS>(VCOPWMEnvPolPos, module, Interzone::PW_MOD_ENV_POL_PARAM));
    addParam(createParam<CKSS>(VCOCoarseModePos, module, Interzone::COARSE_MODE_PARAM));
    addParam(createParam<CKSSThree>(VCOPWMSourcePos, module, Interzone::PW_MOD_SOURCE_PARAM));
    addParam(createParam<YellowStepSlider>(VCOSubOctPos, module, Interzone::SUB_OCTAVE_PARAM));

    addParam(createParam<GreenSlider>(MixerSawLevelPos, module, Interzone::SAW_LEVEL_PARAM));
    addParam(createParam<GreenSlider>(MixerPulseLevelPos, module, Interzone::PULSE_LEVEL_PARAM));
    addParam(createParam<GreenSlider>(MixerSubLevelPos, module, Interzone::SUB_LEVEL_PARAM));
    addParam(createParam<CKSSThree>(MixerSubWavePos, module, Interzone::SUB_WAVE_PARAM));
    addParam(createParam<CKSS>(MixerNoiseTypePos, module, Interzone::NOISE_TYPE_PARAM));
    addParam(createParam<GreenSlider>(MixerNoiseLevelPos, module, Interzone::NOISE_LEVEL_PARAM));
    addParam(createParam<GreenSlider>(MixerExtInLevelPos, module, Interzone::EXT_LEVEL_PARAM));

    addParam(createParam<BlueSlider>(FilterCutoffPos, module, Interzone::FILTER_CUTOFF_PARAM));
    addParam(createParam<BlueSlider>(FilterResPos, module, Interzone::FILTER_Q_PARAM));
    addParam(createParam<BlueSlider>(FilterHPFPos, module, Interzone::FILTER_HPF_PARAM));
    addParam(createParam<CKSS>(FilterPolesPos, module, Interzone::FILTER_POLES_PARAM));
    addParam(createParam<OrangeSlider>(FilterEnvPos, module, Interzone::FILTER_ENV_PARAM));
    addParam(createParam<OrangeSlider>(FilterLFOPos, module, Interzone::FILTER_MOD_PARAM));
    addParam(createParam<OrangeSlider>(FilterVOctPos, module, Interzone::FILTER_VOCT_PARAM));
    addParam(createParam<CKSS>(FilterEnvPolPos, module, Interzone::FILTER_ENV_POL_PARAM));
    addParam(createParam<RoganSmallBlue>(FilterCV1Pos, module, Interzone::FILTER_CV_1_PARAM));
    addParam(createParam<RoganSmallBlue>(FilterCV2Pos, module, Interzone::FILTER_CV_2_PARAM));

    addParam(createParam<RedSlider>(EnvAttackPos, module, Interzone::ENV_ATTACK_PARAM));
    addParam(createParam<RedSlider>(EnvDecayPos, module, Interzone::ENV_DECAY_PARAM));
    addParam(createParam<RedSlider>(EnvSustainPos, module, Interzone::ENV_SUSTAIN_PARAM));
    addParam(createParam<RedSlider>(EnvReleasePos, module, Interzone::ENV_RELEASE_PARAM));
    addParam(createParam<CKSS>(EnvLengthPos, module, Interzone::ENV_LENGTH_PARAM));
    addParam(createParam<CKSS>(EnvCyclePos, module, Interzone::ENV_CYCLE_PARAM));
    addParam(createParam<LightLEDButton>(EnvManualPos, module, Interzone::ENV_MANUAL_PARAM));
    addChild(createLight<MediumLight<RedLight>>(EnvManualPos.plus(Vec(2.5f, 2.5f)), module, Interzone::ENV_LIGHT));

    addParam(createParam<GreenSlider>(LFORatePos, module, Interzone::LFO_RATE_PARAM));
    addParam(createParam<RoganSmallOrange>(LFOFinePos, module, Interzone::LFO_FINE_PARAM));
    addParam(createParam<RoganSmallOrange>(LFOSlewPos, module, Interzone::LFO_SLEW_PARAM));

    RoganMedOrange* LFOWaveKnob = createParam<RoganMedOrange>(LFOWavePos, module, Interzone::LFO_WAVE_PARAM);
    if (module) {
        LFOWaveKnob->smooth = false;
        LFOWaveKnob->getParamQuantity()->snapEnabled = true;
        LFOWaveKnob->minAngle = lfoWaveMinAngle;
        LFOWaveKnob->maxAngle = lfoWaveMaxAngle;
    }
    addParam(LFOWaveKnob);

    addParam(createParam<CKSS>(VCASourcePos, module, Interzone::VCA_SOURCE_PARAM));
    addParam(createParam<RoganSmallOrange>(VCALevelPos, module, Interzone::VCA_LEVEL_CV_PARAM));

    // Lights
    addChild(createLight<SmallLight<RedLight>>(Vec(249.244, 155.875), module, Interzone::LFO_LIGHT));

    // IO
    addInput(createInput<PJ301MDarkSmall>(VOctIn1Pos, module, Interzone::VOCT_INPUT_1));
    addInput(createInput<PJ301MDarkSmall>(VOctIn2Pos, module, Interzone::VOCT_INPUT_2));
    addInput(createInput<PJ301MDarkSmall>(PWMInPos, module, Interzone::PW_MOD_INPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(SawOutPos, module, Interzone::SAW_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(PulseOutPos, module, Interzone::PULSE_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(SubOutPos, module, Interzone::SUB_OUTPUT));

    addInput(createInput<PJ301MDarkSmall>(MixerExtInPos, module, Interzone::EXT_INPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(MixerOutPos, module, Interzone::MIX_OUTPUT));

    addInput(createInput<PJ301MDarkSmall>(LFORateInPos, module, Interzone::LFO_RATE_INPUT));
    addInput(createInput<PJ301MDarkSmall>(LFOTrigInPos, module, Interzone::LFO_TRIG_INPUT));
    addInput(createInput<PJ301MDarkSmall>(LFOSyncInPos, module, Interzone::LFO_SYNC_INPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(LFOSineOutPos, module, Interzone::LFO_SINE_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(LFOTriOutPos, module, Interzone::LFO_TRI_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(LFOSawUpPos, module, Interzone::LFO_SAW_UP_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(LFOSawDownPos, module, Interzone::LFO_SAW_DOWN_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(LFOPulseOutPos, module, Interzone::LFO_PULSE_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(LFOSHOutPos, module, Interzone::LFO_SH_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(LFONoiseOutPos, module, Interzone::LFO_NOISE_OUTPUT));

    addInput(createInput<PJ301MDarkSmall>(FilterCutoffIn1Pos, module, Interzone::FILTER_CUTOFF_INPUT_1));
    addInput(createInput<PJ301MDarkSmall>(FilterCutoffIn2Pos, module, Interzone::FILTER_CUTOFF_INPUT_2));
    addInput(createInput<PJ301MDarkSmall>(FilterResInPos, module, Interzone::FILTER_RES_INPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(FilterOutPos, module, Interzone::FILTER_OUTPUT));

    addInput(createInput<PJ301MDarkSmall>(EnvGateInPos, module, Interzone::GATE_INPUT));
    addInput(createInput<PJ301MDarkSmall>(EnvTrigInPos, module, Interzone::TRIG_INPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(EnvPositiveOutPos, module, Interzone::ENV_POSITIVE_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(EnvNegativeOutPos, module, Interzone::ENV_NEGATIVE_OUTPUT));

    addOutput(createOutput<PJ301MDarkSmallOut>(VCAOutPos, module, Interzone::VCA_OUTPUT));
    addInput(createInput<PJ301MDarkSmall>(VCALevelCVPos, module, Interzone::VCA_LEVEL_CV_INPUT));
}

void InterzoneWidget::appendContextMenu(Menu *menu) {
    Interzone *module = dynamic_cast<Interzone*>(this->module);
    assert(module);

    menu->addChild(construct<MenuLabel>());
    menu->addChild(construct<MenuLabel>(&MenuLabel::text, "Panel style"));
    menu->addChild(construct<InterzonePanelStyleItem>(&MenuItem::text, "Dark", &InterzonePanelStyleItem::module,
                                                    module, &InterzonePanelStyleItem::panelStyle, 0));
    menu->addChild(construct<InterzonePanelStyleItem>(&MenuItem::text, "Light", &InterzonePanelStyleItem::module,
                                                      module, &InterzonePanelStyleItem::panelStyle, 1));
}

void InterzoneWidget::step() {
    if(module) {
        if(dynamic_cast<Interzone*>(module)->panelStyle == 1) {
            darkPanel->visible = false;
            lightPanel->visible = true;
        }
        else {
            darkPanel->visible = true;
            lightPanel->visible = false;
        }
    }
    Widget::step();
}

Model *modelInterzone = createModel<Interzone, InterzoneWidget>("Interzone");
