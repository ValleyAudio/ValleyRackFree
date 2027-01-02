#include "Terrorform.hpp"

Terrorform::Terrorform() {
    config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
    configParam(Terrorform::OCTAVE_PARAM, -3.0, 3.0, 0.0, "Octave");
    configParam(Terrorform::COARSE_PARAM, -1.0, 1.0, 0.0, "Coarse Tune");
    configParam(Terrorform::FINE_PARAM, -0.041666, 0.041666, 0.0, "Fine Tune");
    configParam(Terrorform::VOCT_1_CV_PARAM, -1.0, 1.0, 1.0, "VOct 1 Atten.");
    configParam(Terrorform::VOCT_2_CV_PARAM, -1.0, 1.0, 1.0, "VOct 2 Atten.");

    configParam(Terrorform::BANK_PARAM, 0.0, valley::rom::kNumTerrorformWavetables - 1.f, 0.0, "Bank");
    configParam(Terrorform::WAVE_PARAM, 0.0, 1.0, 0.0, "Wave");
    configParam(Terrorform::BANK_CV_1_PARAM, -1.0, 1.0, 0.0, "Bank CV Atten. 1");
    configParam(Terrorform::BANK_CV_2_PARAM, -1.0, 1.0, 0.0, "Bank CV Atten. 2");
    configParam(Terrorform::WAVE_CV_1_PARAM, -1.0, 1.0, 0.0, "Wave CV Atten. 1");
    configParam(Terrorform::WAVE_CV_2_PARAM, -1.0, 1.0, 0.0, "Wave CV Atten. 2");

    configParam(Terrorform::SHAPE_TYPE_PARAM, 0.0, Shaper::Modes::NUM_MODES - 1.0, 0.0, "Shape Type");
    configParam(Terrorform::SHAPE_DEPTH_PARAM, 0.0, 1.0, 0.0, "Shape Depth");
    configParam(Terrorform::SHAPE_TYPE_CV_1_PARAM, -1.0, 1.0, 0.0, "Shape Type CV Atten. 1");
    configParam(Terrorform::SHAPE_TYPE_CV_2_PARAM, -1.0, 1.0, 0.0, "Shape Type CV Atten. 2");
    configParam(Terrorform::SHAPE_DEPTH_CV_1_PARAM, -1.0, 1.0, 0.0, "Shape Depth CV Atten. 1");
    configParam(Terrorform::SHAPE_DEPTH_CV_2_PARAM, -1.0, 1.0, 0.0, "Shape Depth CV Atten. 2");

    configParam(Terrorform::ENHANCE_TYPE_PARAM, 0.0, VecEnhancer::VecEnhancerModes::NUM_MODES - 1.f, 0.0, "Enhance Type");
    configParam(Terrorform::ENHANCE_DEPTH_PARAM, 0.0, 1.0, 0.0, "Enhance Depth");
    configParam(Terrorform::ENHANCE_TYPE_CV_1_PARAM, -1.0, 1.0, 0.0, "Enhance Type CV Atten. 1");
    configParam(Terrorform::ENHANCE_TYPE_CV_2_PARAM, -1.0, 1.0, 0.0, "Enhance Type CV Atten. 2");
    configParam(Terrorform::ENHANCE_DEPTH_CV_1_PARAM, -1.0, 1.0, 0.0, "Enhance Depth CV Atten. 1");
    configParam(Terrorform::ENHANCE_DEPTH_CV_2_PARAM, -1.0, 1.0, 0.0, "Enhance Depth CV Atten. 2");

    configParam(Terrorform::LPG_ATTACK_PARAM, 0.0, 1.0, 0.0, "Lowpass Gate Attack");
    configParam(Terrorform::LPG_DECAY_PARAM, 0.0, 1.0, 0.5, "Lowpass Gate Decay");
    configParam(Terrorform::LPG_ATTACK_CV_1_PARAM, -1.0, 1.0, 0.0, "LPG Attack CV1 Atten.");
    configParam(Terrorform::LPG_ATTACK_CV_2_PARAM, -1.0, 1.0, 0.0, "LPG Attack CV2 Atten.");
    configParam(Terrorform::LPG_DECAY_CV_1_PARAM, -1.0, 1.0, 0.0, "LPG Decay CV1 Atten.");
    configParam(Terrorform::LPG_DECAY_CV_2_PARAM, -1.0, 1.0, 0.0, "LPG Decay CV2 Atten.");

    configParam(Terrorform::SKEW_PARAM, 0.0, 1.0, 0.0, "Phasor Feedback Skew");
    configParam(Terrorform::SUB_OSC_LEVEL_PARAM, 0.0, 1.0, 0.0, "Sub Oscillator Main Level");
    configParam(Terrorform::SUB_OSC_WAVE_PARAM, 0.0, 1.0, 0.0, "Sub Oscillator Wave");

    configParam(Terrorform::LPG_MODE_SWITCH_PARAM, 0.0, 1.0, 0.0, "LPG Mode (Hold to toggle)");
    configParam(Terrorform::LPG_LONG_TIME_SWITCH_PARAM, 0.0, 1.0, 0.0, "LPG Time Range");
    configParam(Terrorform::LPG_VELOCITY_SWITCH_PARAM, 0.0, 1.0, 0.0, "LPG Velocity Sensitivity");
    configParam(Terrorform::LPG_TRIGGER_SWITCH_PARAM, 0.0, 1.0, 0.0, "LPG Trigger Mode");

    configParam(Terrorform::FM_A1_ATTEN_PARAM, 0.0, 1.0, 0.0, "FM A1 Level");
    configParam(Terrorform::FM_A2_ATTEN_PARAM, 0.0, 1.0, 0.0, "FM A2 Level");
    configParam(Terrorform::FM_B1_ATTEN_PARAM, 0.0, 1.0, 0.0, "FM B1 Level");
    configParam(Terrorform::FM_B2_ATTEN_PARAM, 0.0, 1.0, 0.0, "FM B2 Level");
    configParam(Terrorform::FM_A_VCA_ATTEN_PARAM, 0.0, 1.0, 0.0, "FM A VCA Gain");
    configParam(Terrorform::FM_B_VCA_ATTEN_PARAM, 0.0, 1.0, 0.0, "FM B VCA Gain");

    configParam(Terrorform::WEAK_SYNC_1_SWITCH_PARAM, 0.0, 1.0, 0.0, "Weak Sync 1");
    configParam(Terrorform::WEAK_SYNC_2_SWITCH_PARAM, 0.0, 1.0, 0.0, "Weak Sync 2");

    configParam(Terrorform::USER_BANK_SWITCH_PARAM, 0.0, 1.0, 0.0, "User Waves");
    configParam(Terrorform::TRUE_FM_SWITCH_PARAM, 0.0, 1.0, 0.0, "FM Mode");
    configParam(Terrorform::SWAP_SWITCH_PARAM, 0.0, 1.0, 0.0, "Enhancer & LPG order");
    configParam(Terrorform::LFO_SWITCH_PARAM, 0.0, 1.0, 0.0, "LFO Mode");
    configParam(Terrorform::ZERO_SWITCH_PARAM, 0.0, 1.0, 0.0, "Zero Frequency Mode");
    configParam(Terrorform::POST_PM_SHAPE_PARAM, 0.0, 1.0, 0.0, "Phasor shaping");
    configParam(Terrorform::DISPLAY_CV_SWITCH_PARAM, 0.0, 1.0, 1.0, "Display CV Offset");

    // Inputs
    std::vector<std::string> inputLabels = {
        "Pitch 1", "Pitch 2", "Bank 1", "Bank 2", "Wave 1", "Wave 2", "Shape Type 1",
        "Shape Type 2", "Shape Depth 1", "Shape Depth 2", "Enhancer Type 1", "Enhancer Type 2",
        "Enhancer Depth 1", "Enhancer Depth 2", "FM A VCA", "FM A 1", "FM A 2", "FM B VCA",
        "FM B 1", "FM B 2", "Sync", "Sync", "Attack", "Attack", "Decay", "Decay", "LPG Trigger",
        "LPG Trigger", "Skew"
    };

    for (size_t i = 0; i < NUM_INPUTS; ++i) {
        configInput(InputIds::VOCT_1_INPUT + i, inputLabels[i] + " CV");
    }

    // Outputs
    std::vector<std::string> outputLabels = {
        "Phasor", "End Of Cycle", "Shaped Phasor", "Raw Wave", "Enhancer", "Envelope",
        "Sub Oscillator", "Main"
    };

    for (size_t i = 0; i < NUM_OUTPUTS; ++i) {
        configOutput(OutputIds::PHASOR_OUTPUT + i, outputLabels[i]);
    }

    engine.setSampleRate(APP->engine->getSampleRate());
}

void Terrorform::process(const ProcessArgs &args) {
    engine.setNumVoices(numVoices);
    engine.setMinus12dB(minus12dB);
    engine.setLpgMode(lpgMode);
    engine.setSyncChoice(syncChoice);

    engine.setOctave(params[OCTAVE_PARAM].getValue());
    engine.setCoarse(params[COARSE_PARAM].getValue());
    engine.setFine(params[FINE_PARAM].getValue());
    engine.setVOct1CVDepth(params[VOCT_1_CV_PARAM].getValue());
    engine.setVOct2CVDepth(params[VOCT_2_CV_PARAM].getValue());

    engine.setBank(params[BANK_PARAM].getValue());
    engine.setBankCV1Depth(params[BANK_CV_1_PARAM].getValue());
    engine.setBankCV2Depth(params[BANK_CV_2_PARAM].getValue());
    engine.setWave(params[WAVE_PARAM].getValue());
    engine.setWaveCV1Depth(params[WAVE_CV_1_PARAM].getValue());
    engine.setWaveCV2Depth(params[WAVE_CV_2_PARAM].getValue());

    engine.setShapeType(params[SHAPE_TYPE_PARAM].getValue());
    engine.setShapeTypeCV1Depth(params[SHAPE_TYPE_CV_1_PARAM].getValue());
    engine.setShapeTypeCV2Depth(params[SHAPE_TYPE_CV_2_PARAM].getValue());
    engine.setShapeDepth(params[SHAPE_DEPTH_PARAM].getValue());
    engine.setShapeDepthCV1Depth(params[SHAPE_DEPTH_CV_1_PARAM].getValue());
    engine.setShapeDepthCV2Depth(params[SHAPE_DEPTH_CV_2_PARAM].getValue());

    engine.setEnhanceType(params[ENHANCE_TYPE_PARAM].getValue());
    engine.setEnhanceTypeCV1Depth(params[ENHANCE_TYPE_CV_1_PARAM].getValue());
    engine.setEnhanceTypeCV2Depth(params[ENHANCE_TYPE_CV_2_PARAM].getValue());
    engine.setEnhanceDepth(params[ENHANCE_DEPTH_PARAM].getValue());
    engine.setEnhanceDepthCV1Depth(params[ENHANCE_DEPTH_CV_1_PARAM].getValue());
    engine.setEnhanceDepthCV2Depth(params[ENHANCE_DEPTH_CV_2_PARAM].getValue());

    engine.setLpgAttack(params[LPG_ATTACK_PARAM].getValue());
    engine.setLpgAttackCV1Depth(params[LPG_ATTACK_CV_1_PARAM].getValue());
    engine.setLpgAttackCV2Depth(params[LPG_ATTACK_CV_2_PARAM].getValue());
    engine.setLpgDecay(params[LPG_DECAY_PARAM].getValue());
    engine.setLpgDecayCV1Depth(params[LPG_DECAY_CV_1_PARAM].getValue());
    engine.setLpgDecayCV2Depth(params[LPG_DECAY_CV_2_PARAM].getValue());
    engine.setLpgLongTimeSwitch(params[LPG_LONG_TIME_SWITCH_PARAM].getValue());
    engine.setLpgVelocitySwitch(params[LPG_VELOCITY_SWITCH_PARAM].getValue());
    engine.setLpgTriggerSwitch(params[LPG_TRIGGER_SWITCH_PARAM].getValue());

    engine.setSkewKnob(params[SKEW_PARAM].getValue());
    engine.setSubOscLevel(params[SUB_OSC_LEVEL_PARAM].getValue());
    engine.setSubOscWave(params[SUB_OSC_WAVE_PARAM].getValue());

    engine.setFmA1Atten(params[FM_A1_ATTEN_PARAM].getValue());
    engine.setFmA2Atten(params[FM_A2_ATTEN_PARAM].getValue());
    engine.setFmAVCAAtten(params[FM_A_VCA_ATTEN_PARAM].getValue());
    engine.setFmB1Atten(params[FM_B1_ATTEN_PARAM].getValue());
    engine.setFmB2Atten(params[FM_B2_ATTEN_PARAM].getValue());
    engine.setFmBVCAAtten(params[FM_B_VCA_ATTEN_PARAM].getValue());

    engine.setUserBankSwitch(params[USER_BANK_SWITCH_PARAM].getValue());
    engine.setWeakSync1Switch(params[WEAK_SYNC_1_SWITCH_PARAM].getValue());
    engine.setWeakSync2Switch(params[WEAK_SYNC_2_SWITCH_PARAM].getValue());
    engine.setTrueFMSwitch(params[TRUE_FM_SWITCH_PARAM].getValue());
    engine.setSwapSwitch(params[SWAP_SWITCH_PARAM].getValue());
    engine.setLfoSwitch(params[LFO_SWITCH_PARAM].getValue());
    engine.setZeroSwitch(params[ZERO_SWITCH_PARAM].getValue());
    engine.setPostPMShapeSwitch(params[POST_PM_SHAPE_PARAM].getValue());
    engine.setDisplayCVSwitch(params[DISPLAY_CV_SWITCH_PARAM].getValue());

    const int voct1Ch = inputs[VOCT_1_INPUT].getChannels();
    const int voct2Ch = inputs[VOCT_2_INPUT].getChannels();
    engine.setVOctChannels(voct1Ch, voct2Ch);

    engine.setBankInput1(inputs[BANK_INPUT_1].getVoltage());
    engine.setBankInput2(inputs[BANK_INPUT_2].getVoltage());
    engine.setShapeTypeInput1(inputs[SHAPE_TYPE_INPUT_1].getVoltage());
    engine.setShapeTypeInput2(inputs[SHAPE_TYPE_INPUT_2].getVoltage());
    engine.setEnhanceTypeInput1(inputs[ENHANCE_TYPE_INPUT_1].getVoltage());
    engine.setEnhanceTypeInput2(inputs[ENHANCE_TYPE_INPUT_2].getVoltage());

    engine.setSkewConnected(inputs[SKEW_INPUT].isConnected());
    engine.setTrigger1IsMono(inputs[TRIGGER_1_INPUT].isMonophonic());
    engine.setTrigger2IsMono(inputs[TRIGGER_2_INPUT].isMonophonic());
    engine.setSync1IsMono(inputs[SYNC_1_INPUT].isMonophonic());
    engine.setSync2IsMono(inputs[SYNC_2_INPUT].isMonophonic());
    engine.setFmA1IsMono(inputs[FM_A1_INPUT].isMonophonic());
    engine.setFmA2IsMono(inputs[FM_A2_INPUT].isMonophonic());
    engine.setFmB1IsMono(inputs[FM_B1_INPUT].isMonophonic());
    engine.setFmB2IsMono(inputs[FM_B2_INPUT].isMonophonic());
    engine.setFmAVCAIsMono(inputs[FM_A_VCA_INPUT].isMonophonic());
    engine.setFmBVCAIsMono(inputs[FM_B_VCA_INPUT].isMonophonic());
    engine.setFmAVCAIsConnected(inputs[FM_A_VCA_INPUT].isConnected());
    engine.setFmBVCAIsConnected(inputs[FM_B_VCA_INPUT].isConnected());

    const int autoCh = std::max(1, std::max(voct1Ch, voct2Ch));
    const int nextCh = (numVoices == 0)
                           ? std::min(autoCh, TerrorformEngine::kMaxVoices)
                           : clip(numVoices, 1, TerrorformEngine::kMaxVoices);
    const int maxCh = std::max(engine.getNumActiveChannels(), nextCh);
    const int maxGroups = (maxCh + 3) / 4;

    auto loadPolyGroup = [&](int inputId, int group) -> valley::simd::Float4 {
        return inputs[inputId].isMonophonic()
                   ? valley::simd::Float4(inputs[inputId].getVoltage(0))
                   : valley::simd::Float4::loadu(inputs[inputId].getVoltages(group * 4));
    };
    auto loadRawGroup = [&](int inputId, int group) -> valley::simd::Float4 {
        return valley::simd::Float4::loadu(inputs[inputId].getVoltages(group * 4));
    };

    for (int c = 0; c < maxGroups; ++c) {
        engine.setVoiceGroupVOct1(c, loadPolyGroup(VOCT_1_INPUT, c));
        engine.setVoiceGroupVOct2(c, loadPolyGroup(VOCT_2_INPUT, c));
        engine.setVoiceGroupWaveInput1(c, loadPolyGroup(WAVE_INPUT_1, c));
        engine.setVoiceGroupWaveInput2(c, loadPolyGroup(WAVE_INPUT_2, c));
        engine.setVoiceGroupShapeDepthInput1(c, loadPolyGroup(SHAPE_DEPTH_INPUT_1, c));
        engine.setVoiceGroupShapeDepthInput2(c, loadPolyGroup(SHAPE_DEPTH_INPUT_2, c));
        engine.setVoiceGroupEnhanceDepthInput1(c, loadPolyGroup(ENHANCE_DEPTH_INPUT_1, c));
        engine.setVoiceGroupEnhanceDepthInput2(c, loadPolyGroup(ENHANCE_DEPTH_INPUT_2, c));
        engine.setVoiceGroupAttackInput1(c, loadPolyGroup(ATTACK_1_INPUT, c));
        engine.setVoiceGroupAttackInput2(c, loadPolyGroup(ATTACK_2_INPUT, c));
        engine.setVoiceGroupDecayInput1(c, loadPolyGroup(DECAY_1_INPUT, c));
        engine.setVoiceGroupDecayInput2(c, loadPolyGroup(DECAY_2_INPUT, c));
        engine.setVoiceGroupSkewInput(c, loadPolyGroup(SKEW_INPUT, c));

        engine.setVoiceGroupSync1Input(c, loadRawGroup(SYNC_1_INPUT, c));
        engine.setVoiceGroupSync2Input(c, loadRawGroup(SYNC_2_INPUT, c));
        engine.setVoiceGroupTrigger1Input(c, loadRawGroup(TRIGGER_1_INPUT, c));
        engine.setVoiceGroupTrigger2Input(c, loadRawGroup(TRIGGER_2_INPUT, c));
        engine.setVoiceGroupFmA1Input(c, loadRawGroup(FM_A1_INPUT, c));
        engine.setVoiceGroupFmA2Input(c, loadRawGroup(FM_A2_INPUT, c));
        engine.setVoiceGroupFmB1Input(c, loadRawGroup(FM_B1_INPUT, c));
        engine.setVoiceGroupFmB2Input(c, loadRawGroup(FM_B2_INPUT, c));
        engine.setVoiceGroupFmAVCAInput(c, loadRawGroup(FM_A_VCA_INPUT, c));
        engine.setVoiceGroupFmBVCAInput(c, loadRawGroup(FM_B_VCA_INPUT, c));
    }

    const int latchedLpgMode = lpgMode;
    engine.process();

    // Perc mode press / hold
    lpgButtonPressed = params[LPG_MODE_SWITCH_PARAM].getValue() > 0.5f;
    if (lpgButtonPressed) {
        if (lpgButtonTimer.time < 0.5f) {
            lpgButtonTimer.process(args.sampleTime);
        }

        if (lpgButtonTimer.time >= 0.5f && !lpgButtonHeldDown) {
            lpgButtonHeldDown = true;
            if (lpgMode > 0) {
                lpgMode = 0;
            }
            else {
                lpgMode = 1;
            }
        }
    }

    // Button has been released
    if (!lpgButtonPressed && lpgButtonPrevState) {
        if (!lpgButtonHeldDown && lpgMode != 0) {
            lpgMode++;
            lpgMode = lpgMode == 4 ? 1 : lpgMode;
        }
        lpgButtonHeldDown = false;
        lpgButtonTimer.reset();
    }
    lpgButtonPrevState = lpgButtonPressed;

    // LED lights
    lights[USER_BANK_LIGHT].value = engine.isReadingFromUserWaves() ? 1.f : 0.f;
    switch (static_cast<VecLPG::Modes>(latchedLpgMode)) {
        case VecLPG::Modes::BYPASS_MODE :
            lights[LPG_RED_LIGHT].value = 0.f;
            lights[LPG_GREEN_LIGHT].value = 0.f;
            lights[LPG_BLUE_LIGHT].value = 0.f;
            break;
        case VecLPG::Modes::VCA_MODE :
            lights[LPG_RED_LIGHT].value = 1.f;
            lights[LPG_GREEN_LIGHT].value = 0.f;
            lights[LPG_BLUE_LIGHT].value = 0.f;
            break;
        case VecLPG::Modes::FILTER_MODE :
            lights[LPG_RED_LIGHT].value = 0.f;
            lights[LPG_GREEN_LIGHT].value = 1.f;
            lights[LPG_BLUE_LIGHT].value = 0.f;
            break;
        case VecLPG::Modes::BOTH_MODE :
            lights[LPG_RED_LIGHT].value = 0.f;
            lights[LPG_GREEN_LIGHT].value = 0.f;
            lights[LPG_BLUE_LIGHT].value = 1.f;
            break;
    }

    const float lpgDim = (latchedLpgMode == 0) ? 0.5f : 1.f;
    lights[LPG_LONG_TIME_LIGHT].value = (engine.isLpgLongTime() ? 1.f : 0.f) * lpgDim;
    lights[LPG_VELOCITY_LIGHT].value = (engine.isLpgVelocitySensitive() ? 1.f : 0.f) * lpgDim;
    lights[LPG_TRIGGER_LIGHT].value = (engine.isLpgTriggerMode() ? 1.f : 0.f) * lpgDim;

    lights[TRUE_FM_LIGHT].value = engine.isTrueFMEnabled() ? 1.f : 0.f;
    lights[POST_PM_SHAPE_LIGHT].value = engine.isPostPMShapeEnabled() ? 1.f : 0.f;
    lights[SWAP_LIGHT].value = params[SWAP_SWITCH_PARAM].getValue();
    lights[WEAK_SYNC_1_LIGHT].value = engine.isWeakSync1Enabled() ? 1.f : 0.f;
    lights[WEAK_SYNC_2_LIGHT].value = engine.isWeakSync2Enabled() ? 1.f : 0.f;
    lights[LFO_LIGHT].value = engine.isLfoModeEnabled() ? 1.f : 0.f;
    lights[ZERO_LIGHT].value = engine.isZeroFreqEnabled() ? 1.f : 0.f;
    lights[DISPLAY_CV_LIGHT].value = engine.isDisplayCVEnabled() ? 1.f : 0.f;

    const int activeGroups = engine.getNumActiveGroups();
    for (int c = 0; c < activeGroups; ++c) {
        const int g = c * 4;
        engine.getVoiceGroupPhasorOutput(c).storeu(outputs[PHASOR_OUTPUT].getVoltages(g));
        engine.getVoiceGroupEocOutput(c).storeu(outputs[END_OF_CYCLE_OUTPUT].getVoltages(g));
        engine.getVoiceGroupShapedPhasorOutput(c).storeu(outputs[SHAPED_PHASOR_OUTPUT].getVoltages(g));
        engine.getVoiceGroupRawOutput(c).storeu(outputs[RAW_OUTPUT].getVoltages(g));
        engine.getVoiceGroupEnhancerOutput(c).storeu(outputs[ENHANCER_OUTPUT].getVoltages(g));
        engine.getVoiceGroupSubOscOutput(c).storeu(outputs[SUB_OSC_OUTPUT].getVoltages(g));
        engine.getVoiceGroupMainOutput(c).storeu(outputs[MAIN_OUTPUT].getVoltages(g));
        engine.getVoiceGroupEnvelopeOutput(c).storeu(outputs[ENVELOPE_OUTPUT].getVoltages(g));
    }

    const int activeChannels = engine.getNumActiveChannels();
    outputs[PHASOR_OUTPUT].setChannels(activeChannels);
    outputs[END_OF_CYCLE_OUTPUT].setChannels(activeChannels);
    outputs[SHAPED_PHASOR_OUTPUT].setChannels(activeChannels);
    outputs[RAW_OUTPUT].setChannels(activeChannels);
    outputs[ENHANCER_OUTPUT].setChannels(activeChannels);
    outputs[SUB_OSC_OUTPUT].setChannels(activeChannels);
    outputs[MAIN_OUTPUT].setChannels(activeChannels);
    outputs[ENVELOPE_OUTPUT].setChannels(activeChannels);
}

void Terrorform::onSampleRateChange() {
    engine.setSampleRate(APP->engine->getSampleRate());
}

void Terrorform::onReset() {
    params[WEAK_SYNC_1_SWITCH_PARAM].setValue(0.f);
    params[WEAK_SYNC_2_SWITCH_PARAM].setValue(0.f);
    params[ZERO_SWITCH_PARAM].setValue(0.f);
    params[POST_PM_SHAPE_PARAM].setValue(0.f);
    params[TRUE_FM_SWITCH_PARAM].setValue(0.f);
    params[SWAP_SWITCH_PARAM].setValue(0.f);

    minus12dB = false;
    lpgMode = 0;
    syncChoice = 0;
    engine.setMinus12dB(false);
    engine.setLpgMode(0);
    engine.setSyncChoice(0);
    engine.forceSlowRefreshNextSample();

    Module::onReset();
}

json_t* Terrorform::dataToJson()  {
    json_t *rootJ = json_object();
    json_object_set_new(rootJ, "version", json_integer(VALLEY_VERSION));
    json_object_set_new(rootJ, "panelStyle", json_integer(panelStyle));
    json_object_set_new(rootJ, "displayStyle", json_integer(displayStyle));
    json_object_set_new(rootJ, "lpgMode", json_integer(lpgMode));
    json_object_set_new(rootJ, "syncChoice", json_integer(syncChoice));
    json_object_set_new(rootJ, "reduceOutputLevel", json_integer(minus12dB));
    json_object_set_new(rootJ, "spreadActive", json_integer(spreadActive));
    json_object_set_new(rootJ, "numVoices", json_integer(numVoices));

    char str[25];
    json_t* userWavesJ = json_array();
    for (auto bank = 0; bank < TFORM_MAX_BANKS; ++bank) {
        json_t* userWaveJ = json_object();
        json_object_set_new(userWaveJ, "bank", json_integer(bank));
        if (engine.isUserWaveTableFilled(bank) == false) {
            continue;
        }

        json_object_set_new(userWaveJ, "shortname", json_string(engine.getUserWaveTableName(bank).c_str()));
        json_t* tableJ = json_array();
        const int bankSize = engine.getUserWaveTableSize(bank);
        const int bankWavelength = engine.getUserWaveTableWavelength(bank);
        const float* bankData = engine.getUserWaveTableData(bank);
        for (auto wave = 0; wave < bankSize; ++wave) {
            json_t* waveJ = json_array();
            auto offset = wave * bankWavelength;
            for (auto i = 0; i < bankWavelength; ++i) {
                sprintf(str, "%e", bankData[i + offset]);
                json_t* valueJ = json_string(str);
                json_array_append_new(waveJ, valueJ);
            }
            json_array_append_new(tableJ, waveJ);
        }
        json_object_set_new(userWaveJ, "waveTableData", tableJ);
        json_array_append_new(userWavesJ, userWaveJ);
    }
    json_object_set_new(rootJ, "userWaves", userWavesJ);
    return rootJ;
}

void Terrorform::dataFromJson(json_t *rootJ) {
    json_t *versionJ = json_object_get(rootJ, "version");
    (void)versionJ;
    json_t *panelStyleJ = json_object_get(rootJ, "panelStyle");
    json_t *displayStyleJ = json_object_get(rootJ, "displayStyle");
    json_t *lpgModeJ = json_object_get(rootJ, "lpgMode");
    json_t *syncChoiceJ = json_object_get(rootJ, "syncChoice");
    json_t *reduceOutputLevelJ = json_object_get(rootJ, "reduceOutputLevel");
    json_t *spreadActiveJ = json_object_get(rootJ, "spreadActive");
    json_t *numVoicesJ = json_object_get(rootJ, "numVoices");

    panelStyle = json_integer_value(panelStyleJ);
    displayStyle = json_integer_value(displayStyleJ);
    lpgMode = json_integer_value(lpgModeJ);
    syncChoice = json_integer_value(syncChoiceJ);
    minus12dB = json_integer_value(reduceOutputLevelJ);

    // Key was not present during late beta testing
    if (spreadActiveJ) {
        spreadActive = json_integer_value(spreadActiveJ);
    }
    if (numVoicesJ) {
        numVoices = json_integer_value(numVoicesJ);
    }

    panelStyle = panelStyle > 1 ? 1 : panelStyle;
    displayStyle = displayStyle > 4 ? 4 : displayStyle;
    lpgMode = lpgMode > 3 ? 3 : lpgMode;
    if (syncChoice > ScanningQuadOsc::SyncModes::NUM_SYNC_MODES - 1) {
        syncChoice = ScanningQuadOsc::SyncModes::NUM_SYNC_MODES - 1;
    }

    engine.setLpgMode(lpgMode);
    engine.setSyncChoice(syncChoice);
    engine.setMinus12dB(minus12dB);
    engine.setNumVoices(numVoices);

    int destBank;
    int numWaves;
    clearUserWaveTables();

    json_t *userWavesJ = json_object_get(rootJ, "userWaves");
    int numUserWaveTables = userWavesJ ? (int) json_array_size(userWavesJ) : 0;
    if (numUserWaveTables > TFORM_MAX_NUM_WAVES) {
        numUserWaveTables = TFORM_MAX_NUM_WAVES;
    }
    engine.setNumUserWaveTables(static_cast<char>(numUserWaveTables));

    for (auto i = 0; i < numUserWaveTables; ++i) {
        json_t* userWaveJ = json_array_get(userWavesJ, i);
        json_t* destBankJ = json_object_get(userWaveJ, "bank");
        json_t* nameJ = json_object_get(userWaveJ, "shortname");
        json_t* tableJ = json_object_get(userWaveJ, "waveTableData");

        destBank = json_integer_value(destBankJ);
        if (destBank < 0 || destBank >= TFORM_MAX_BANKS) {
            continue;
        }
        numWaves = (int) json_array_size(tableJ);
        if (numWaves > TFORM_MAX_NUM_WAVES) {
            numWaves = TFORM_MAX_NUM_WAVES;
        }
        if (numWaves < 0) {
            numWaves = 0;
        }

        engine.setUserWaveTableName(destBank, std::string(json_string_value(nameJ)));
        if (numWaves) {
            engine.setUserWaveTableSize(destBank, static_cast<char>(numWaves));
            engine.setUserWaveTableFilled(destBank, true);
        }
        else {
            engine.setUserWaveTableSize(destBank, 1);
            engine.setUserWaveTableWavelength(destBank, TFORM_WAVELENGTH_CAP);
        }

        json_t *waveJ = json_array_get(tableJ, 0);
        const int wavelength = clip((int) json_array_size(waveJ), 0, TFORM_WAVELENGTH_CAP);
        engine.setUserWaveTableWavelength(destBank, wavelength);

        float* bankData = engine.getUserWaveTableData(destBank);
        for (auto wave = 0; wave < numWaves; ++wave) {
            waveJ = json_array_get(tableJ, wave);
            auto offset = wave * wavelength;
            for (auto s = 0; s < wavelength; ++s) {
                json_t *valueJ = json_array_get(waveJ, s);
                bankData[s + offset] = atof(json_string_value(valueJ));
            }
        }
    }
    engine.forceSlowRefreshNextSample();
}

void Terrorform::clearBank(int bankNum) {
    engine.clearBank(bankNum);
}

void Terrorform::clearUserWaveTables() {
    engine.clearUserWaveTables();
}

void Terrorform::cloneBank(int sourceBank, int destBank, int startWave, int endWave) {
    engine.cloneBank(sourceBank, destBank, startWave, endWave);
}

void Terrorform::moveBank(int sourceBank, int destBank) {
    engine.moveBank(sourceBank, destBank);
}

void Terrorform::defragmentBanks() {
    engine.defragmentBanks();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

void TerrorformManagerItem::onAction(const event::Action &e) {
    openMenu();
}

void TerrorformVoicingValueItem::onAction(const event::Action &e) {
    module->numVoices = numVoices;
}

void TerrorformVoicingValueItem::step() {
    rightText = (module->numVoices == numVoices) ? "✔" : "";
    MenuItem::step();
}

Menu* TerrorformVoicingItem::createChildMenu() {
    Menu* menu = new Menu;
    std::string autoText = "Auto";

    for (size_t i = 0; i < 17; ++i) {
        TerrorformVoicingValueItem* item = new TerrorformVoicingValueItem;
        item->text = (i == 0 ? autoText : std::to_string(i));
        item->module = module;
        item->numVoices = i;
        menu->addChild(item);
    }
    return menu;
}


void TerrorformSpreadVoicesItem::onAction(const event::Action &e) {
    module->spreadActive ^= true;
}


void TerrorformOutputLevelItem::onAction(const event::Action &e) {
    module->minus12dB ^= true;
}


void TerrorformDisplayStyleItem::onAction(const event::Action &e) {
    module->displayStyle = displayStyle;
}

void TerrorformDisplayStyleItem::step() {
    rightText = (module->displayStyle == displayStyle) ? "✔" : "";
    MenuItem::step();
}


void TerrorformPanelStyleItem::onAction(const event::Action &e) {
    module->panelStyle = panelStyle;
}

void TerrorformPanelStyleItem::step() {
    rightText = (module->panelStyle == panelStyle) ? "✔" : "";
    MenuItem::step();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

TerrorformWidget::TerrorformWidget(Terrorform* module) {

    // Welcome to Janksville, the jankiest place on earth
    const std::string panelFilenames[NUM_TRRFORM_PANELS] = {"res/TerrorformDark.svg",
                                                            "res/TerrorformLight.svg",
                                                            "res/TerrorformDarkManager.svg",
                                                            "res/TerrorformLightManager.svg"};

    setModule(module);

    panels[0] = new SvgPanel;
    panels[0]->setBackground(APP->window->loadSvg(asset::plugin(pluginInstance, panelFilenames[0])));
    for(auto i = 1; i < NUM_TRRFORM_PANELS; ++i) {
        panels[i] = new SvgPanel;
        panels[i]->visible = false;
        panels[i]->setBackground(APP->window->loadSvg(asset::plugin(pluginInstance, panelFilenames[i])));
        addChild(panels[i]);
    }
    setPanel(panels[0]);

    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    // Make jacks
    addInput(createInputCentered<PJ301MDarkSmall>(vOct1InputPos, module, Terrorform::VOCT_1_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(vOct2InputPos, module, Terrorform::VOCT_2_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(bankInput1Pos, module, Terrorform::BANK_INPUT_1));
    addInput(createInputCentered<PJ301MDarkSmall>(bankInput2Pos, module, Terrorform::BANK_INPUT_2));
    addInput(createInputCentered<PJ301MDarkSmall>(waveInput1Pos, module, Terrorform::WAVE_INPUT_1));
    addInput(createInputCentered<PJ301MDarkSmall>(waveInput2Pos, module, Terrorform::WAVE_INPUT_2));
    addInput(createInputCentered<PJ301MDarkSmall>(shapeTypeInput1Pos, module, Terrorform::SHAPE_TYPE_INPUT_1));
    addInput(createInputCentered<PJ301MDarkSmall>(shapeTypeInput2Pos, module, Terrorform::SHAPE_TYPE_INPUT_2));
    addInput(createInputCentered<PJ301MDarkSmall>(shapeDepthInput1Pos, module, Terrorform::SHAPE_DEPTH_INPUT_1));
    addInput(createInputCentered<PJ301MDarkSmall>(shapeDepthInput2Pos, module, Terrorform::SHAPE_DEPTH_INPUT_2));
    addInput(createInputCentered<PJ301MDarkSmall>(enhanceTypeInput1Pos, module, Terrorform::ENHANCE_TYPE_INPUT_1));
    addInput(createInputCentered<PJ301MDarkSmall>(enhanceTypeInput2Pos, module, Terrorform::ENHANCE_TYPE_INPUT_2));
    addInput(createInputCentered<PJ301MDarkSmall>(enhanceDepthInput1Pos, module, Terrorform::ENHANCE_DEPTH_INPUT_1));
    addInput(createInputCentered<PJ301MDarkSmall>(enhanceDepthInput2Pos, module, Terrorform::ENHANCE_DEPTH_INPUT_2));
    addInput(createInputCentered<PJ301MDarkSmall>(vcaAInputPos, module, Terrorform::FM_A_VCA_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(fmA1InputPos, module, Terrorform::FM_A1_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(fmA2InputPos, module, Terrorform::FM_A2_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(vcaBInputPos, module, Terrorform::FM_B_VCA_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(fmB1InputPos, module, Terrorform::FM_B1_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(fmB2InputPos, module, Terrorform::FM_B2_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(syncInput1Pos, module, Terrorform::SYNC_1_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(syncInput2Pos, module, Terrorform::SYNC_2_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(attackInput1Pos, module, Terrorform::ATTACK_1_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(attackInput2Pos, module, Terrorform::ATTACK_2_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(decayInput1Pos, module, Terrorform::DECAY_1_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(decayInput2Pos, module, Terrorform::DECAY_2_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(triggerInput1Pos, module, Terrorform::TRIGGER_1_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(triggerInput2Pos, module, Terrorform::TRIGGER_2_INPUT));
    addInput(createInputCentered<PJ301MDarkSmall>(skewInputPos, module, Terrorform::SKEW_INPUT));

    addOutput(createOutputCentered<PJ301MDarkSmallOut>(phasorOutPos, module, Terrorform::PHASOR_OUTPUT));
    addOutput(createOutputCentered<PJ301MDarkSmallOut>(eocOutPos, module, Terrorform::END_OF_CYCLE_OUTPUT));
    addOutput(createOutputCentered<PJ301MDarkSmallOut>(shapedOutPos, module, Terrorform::SHAPED_PHASOR_OUTPUT));
    addOutput(createOutputCentered<PJ301MDarkSmallOut>(rawOutPos, module, Terrorform::RAW_OUTPUT));
    addOutput(createOutputCentered<PJ301MDarkSmallOut>(enhancerOutPos, module, Terrorform::ENHANCER_OUTPUT));
    addOutput(createOutputCentered<PJ301MDarkSmallOut>(subOutPos, module, Terrorform::SUB_OSC_OUTPUT));
    addOutput(createOutputCentered<PJ301MDarkSmallOut>(mainOutPos, module, Terrorform::MAIN_OUTPUT));
    addOutput(createOutputCentered<PJ301MDarkSmallOut>(envOutPos, module, Terrorform::ENVELOPE_OUTPUT));

    // Knobs
    octaveKnob = createParamCentered<RoganMedBlue>(octavePos, module, Terrorform::OCTAVE_PARAM);
    if (module) {
        octaveKnob->getParamQuantity()->smoothEnabled = false;
        octaveKnob->getParamQuantity()->snapEnabled = true;
    }
    addParam(octaveKnob);

    coarseKnob = createParamCentered<RoganMedBlue>(coarsePos, module, Terrorform::COARSE_PARAM);
    addParam(coarseKnob);

    fineKnob = createParamCentered<RoganMedBlue>(finePos, module, Terrorform::FINE_PARAM);
    addParam(fineKnob);

    bankKnob = createParamCentered<RoganMedPurpleWithModeText>(bankPos, module, Terrorform::BANK_PARAM);
    if (module) {
        bankKnob->getParamQuantity()->smoothEnabled = false;
        bankKnob->getParamQuantity()->snapEnabled = true;
    }
    addParam(bankKnob);

    waveKnob = createParamCentered<RoganMedPurple>(wavePos, module, Terrorform::WAVE_PARAM);
    addParam(waveKnob);

    shapeTypeKnob = createParamCentered<RoganMedRedWithModeText>(shapeTypePos, module, Terrorform::SHAPE_TYPE_PARAM);
    if (module) {
        shapeTypeKnob->getParamQuantity()->smoothEnabled = false;
        shapeTypeKnob->getParamQuantity()->snapEnabled = true;
    }
    addParam(shapeTypeKnob);

    shapeDepthKnob = createParamCentered<RoganMedRed>(shapeDepthPos, module, Terrorform::SHAPE_DEPTH_PARAM);
    addParam(shapeDepthKnob);

    enhanceTypeKnob = createParamCentered<RoganMedGreenWithModeText>(enhanceTypePos, module, Terrorform::ENHANCE_TYPE_PARAM);
    if (module) {
        enhanceTypeKnob->getParamQuantity()->smoothEnabled = false;
        enhanceTypeKnob->getParamQuantity()->snapEnabled = true;
    }
    addParam(enhanceTypeKnob);

    enhanceDepthKnob = createParamCentered<RoganMedGreen>(enhanceDepthPos, module, Terrorform::ENHANCE_DEPTH_PARAM);
    addParam(enhanceDepthKnob);

    attackKnob = createParamCentered<RoganMedMustard>(lpgAttackPos, module, Terrorform::LPG_ATTACK_PARAM);
    addParam(attackKnob);
    decayKnob = createParamCentered<RoganMedMustard>(lpgDecayPos, module, Terrorform::LPG_DECAY_PARAM);
    addParam(decayKnob);

    addParam(createParamCentered<RoganSmallWhite>(skewPos, module, Terrorform::SKEW_PARAM));
    addParam(createParamCentered<RoganSmallWhite>(subOscLevelPos, module, Terrorform::SUB_OSC_LEVEL_PARAM));
    addParam(createParamCentered<RoganSmallWhite>(subOscWavePos, module, Terrorform::SUB_OSC_WAVE_PARAM));

    vOct1CV = createParamCentered<RoganSmallBlue>(vOct1CVPos, module, Terrorform::VOCT_1_CV_PARAM);
    vOct2CV = createParamCentered<RoganSmallBlue>(vOct2CVPos, module, Terrorform::VOCT_2_CV_PARAM);
    addParam(vOct1CV);
    addParam(vOct2CV);
    bankCV1 = createParamCentered<RoganSmallPurple>(bankCV1Pos, module, Terrorform::BANK_CV_1_PARAM);
    bankCV2 = createParamCentered<RoganSmallPurple>(bankCV2Pos, module, Terrorform::BANK_CV_2_PARAM);
    waveCV1 = createParamCentered<RoganSmallPurple>(waveCV1Pos, module, Terrorform::WAVE_CV_1_PARAM);
    waveCV2 = createParamCentered<RoganSmallPurple>(waveCV2Pos, module, Terrorform::WAVE_CV_2_PARAM);
    addParam(bankCV1);
    addParam(bankCV2);
    addParam(waveCV1);
    addParam(waveCV2);

    shapeTypeCV1 = createParamCentered<RoganSmallRed>(shapeTypeCV1Pos, module, Terrorform::SHAPE_TYPE_CV_1_PARAM);
    shapeTypeCV2 = createParamCentered<RoganSmallRed>(shapeTypeCV2Pos, module, Terrorform::SHAPE_TYPE_CV_2_PARAM);
    shapeDepthCV1 = createParamCentered<RoganSmallRed>(shapeDepthCV1Pos, module, Terrorform::SHAPE_DEPTH_CV_1_PARAM);
    shapeDepthCV2 = createParamCentered<RoganSmallRed>(shapeDepthCV2Pos, module, Terrorform::SHAPE_DEPTH_CV_2_PARAM);
    addParam(shapeTypeCV1);
    addParam(shapeTypeCV2);
    addParam(shapeDepthCV1);
    addParam(shapeDepthCV2);

    enhanceTypeCV1 = createParamCentered<RoganSmallGreen>(enhanceTypeCV1Pos, module, Terrorform::ENHANCE_TYPE_CV_1_PARAM);
    enhanceTypeCV2 = createParamCentered<RoganSmallGreen>(enhanceTypeCV2Pos, module, Terrorform::ENHANCE_TYPE_CV_2_PARAM);
    enhanceDepthCV1 = createParamCentered<RoganSmallGreen>(enhanceDepthCV1Pos, module, Terrorform::ENHANCE_DEPTH_CV_1_PARAM);
    enhanceDepthCV2 = createParamCentered<RoganSmallGreen>(enhanceDepthCV2Pos, module, Terrorform::ENHANCE_DEPTH_CV_2_PARAM);
    addParam(enhanceTypeCV1);
    addParam(enhanceTypeCV2);
    addParam(enhanceDepthCV1);
    addParam(enhanceDepthCV2);

    lpgAttackCV1 = createParamCentered<RoganSmallMustard>(lpgAttackCV1Pos, module, Terrorform::LPG_ATTACK_CV_1_PARAM);
    lpgAttackCV2 = createParamCentered<RoganSmallMustard>(lpgAttackCV2Pos, module, Terrorform::LPG_ATTACK_CV_2_PARAM);
    lpgDecayCV1 = createParamCentered<RoganSmallMustard>(lpgDecayCV1Pos, module, Terrorform::LPG_DECAY_CV_1_PARAM);
    lpgDecayCV2 = createParamCentered<RoganSmallMustard>(lpgDecayCV2Pos, module, Terrorform::LPG_DECAY_CV_2_PARAM);
    addParam(lpgAttackCV1);
    addParam(lpgAttackCV2);
    addParam(lpgDecayCV1);
    addParam(lpgDecayCV2);

    addParam(createParamCentered<RoganSmallWhite>(vcaAPos, module, Terrorform::FM_A_VCA_ATTEN_PARAM));
    addParam(createParamCentered<RoganSmallWhite>(vcaBPos, module, Terrorform::FM_B_VCA_ATTEN_PARAM));
    addParam(createParamCentered<RoganSmallWhite>(fmA1Pos, module, Terrorform::FM_A1_ATTEN_PARAM));
    addParam(createParamCentered<RoganSmallWhite>(fmA2Pos, module, Terrorform::FM_A2_ATTEN_PARAM));
    addParam(createParamCentered<RoganSmallWhite>(fmB1Pos, module, Terrorform::FM_B1_ATTEN_PARAM));
    addParam(createParamCentered<RoganSmallWhite>(fmB2Pos, module, Terrorform::FM_B2_ATTEN_PARAM));

    // Right Hand VOct Text
    rightHandVOctText = new PlainText;
    rightHandVOctText->box.pos = rightHandVOctTextPos;
    rightHandVOctText->fontPath = "res/din1451alt.ttf";
    rightHandVOctText->text = "VOct";
    rightHandVOctText->size = 12;
    rightHandVOctText->color = nvgRGB(0xFF, 0xFF, 0xFF);
    addChild(rightHandVOctText);

    bool inBrowser = module == nullptr ? true : false;

    // Wave Text
    bankStr = std::make_shared<std::string>(inBrowser ? "NEVER" : bankNames[0]);
    bankText = new DigitalDisplay(10);
    bankText->box.pos = bankTextPos;
    bankText->box.size = Vec(82, 14);
    bankText->size = 10;
    bankText->horzAlignment = NVG_ALIGN_LEFT;
    bankText->setText("NEVER");
    addChild(bankText);

    waveStr = std::make_shared<std::string>("0");
    waveText = new DigitalDisplay(3);
    waveText->box.pos = waveTextPos;
    waveText->box.size = Vec(82,14);
    waveText->size = 10;
    waveText->horzAlignment = NVG_ALIGN_RIGHT;
    waveText->colours = redDisplayNormal;
    addChild(waveText);

    // Shape Text
    shapeTypeStr = make_shared<std::string>(inBrowser ? "GONNA" : shapeNames[0]);
    shapeText = new DigitalDisplay(10);
    shapeText->box.pos = shapeTextPos;
    shapeText->box.size = Vec(82, 14);
    shapeText->size = 10;
    shapeText->horzAlignment = NVG_ALIGN_LEFT;
    shapeText->setText("GONNA");
    addChild(shapeText);

    shapeDepthStr = std::make_shared<std::string>("0");
    shapeDepthText = new DigitalDisplay(3);
    shapeDepthText->box.pos = shapeDepthTextPos;
    shapeDepthText->box.size = Vec(82, 14);
    shapeDepthText->size = 10;
    shapeDepthText->horzAlignment = NVG_ALIGN_RIGHT;
    shapeDepthText->colours = redDisplayNormal;
    addChild(shapeDepthText);

    // Enhance Text
    enhanceTypeStr = make_shared<std::string>(inBrowser ? "LET!YOU" : shapeNames[0]);
    enhanceText = new DigitalDisplay(10);
    enhanceText->box.pos = enhanceTextPos;
    enhanceText->box.size = Vec(82, 14);
    enhanceText->size = 10;
    enhanceText->horzAlignment = NVG_ALIGN_LEFT;
    enhanceText->setText("LET!YOU");
    addChild(enhanceText);

    enhanceDepthStr = std::make_shared<std::string>("0");
    enhanceDepthText = new DigitalDisplay(3);
    enhanceDepthText->box.pos = enhanceDepthTextPos;
    enhanceDepthText->box.size = Vec(82, 14);
    enhanceDepthText->size = 10;
    enhanceDepthText->horzAlignment = NVG_ALIGN_RIGHT;
    enhanceDepthText->colours = redDisplayNormal;
    addChild(enhanceDepthText);

    // Sync Text
    syncText = new DigitalDisplay(10);
    syncText->box.pos = syncTextPos;
    syncText->box.size = Vec(82, 14);
    syncText->size = 10;
    syncText->horzAlignment = NVG_ALIGN_CENTER;
    syncText->colours = redDisplayNormal;
    syncText->setText("DOWN");
    addChild(syncText);

    // Yeaaaahhhh I know all display stuff should be wrapped up in a class.
    // I'll tidy my room later mum!
    if (module) {
        bankMenu = createDynamicMenu(bankTextPos, bankText->box.size,
                                     bankMenuItems, true, false, 16);

        bankMenu->onMouseEnter = [=]() {
            bankText->colours = hoverColours;
            waveText->colours = hoverColours;
        };

        bankMenu->onMouseLeave = [=]() {
            bankText->colours = normalColours;
            waveText->colours = normalColours;
        };

        bankMenu->setChoice = [=](int i) {
            APP->engine->setParamValue(module, Terrorform::BANK_PARAM, static_cast<float>(i));
        };
        addChild(bankMenu);

        shapeMenu = createDynamicMenu(shapeTextPos, shapeText->box.size,
                                      shapeMenuItems, true, false, 0);
        shapeMenu->onMouseEnter = [=]() {
            shapeText->colours = hoverColours;
            shapeDepthText->colours = hoverColours;
        };

        shapeMenu->onMouseLeave = [=]() {
            shapeText->colours = normalColours;
            shapeDepthText->colours = normalColours;
        };

        shapeMenu->setChoice = [=](int i) {
            APP->engine->setParamValue(module, Terrorform::SHAPE_TYPE_PARAM, static_cast<float>(i));
        };
        addChild(shapeMenu);

        enhanceMenu = createDynamicMenu(enhanceTextPos, enhanceText->box.size,
                                        enhanceMenuItems, true, false, 0);
        enhanceMenu->onMouseEnter = [=]() {
            enhanceText->colours = hoverColours;
            enhanceDepthText->colours = hoverColours;
        };

        enhanceMenu->onMouseLeave = [=]() {
            enhanceText->colours = normalColours;
            enhanceDepthText->colours = normalColours;
        };

        enhanceMenu->setChoice = [=](int i) {
            APP->engine->setParamValue(module, Terrorform::ENHANCE_TYPE_PARAM, static_cast<float>(i));
        };
        addChild(enhanceMenu);

        syncMenu = createDynamicMenu(syncTextPos.minus(Vec(syncText->box.size.x / 2.f, 0.f)), syncText->box.size,
                                     syncMenuItems, true, true, 0);
        syncMenu->onMouseEnter = [=]() {
            syncText->colours = hoverColours;
        };

        syncMenu->onMouseLeave = [=]() {
            syncText->colours = normalColours;
        };

        syncMenu->setChoice = [=](int i) {
            module->syncChoice = i;
        };

        addChild(syncMenu);
    }

    // LPG Buttons
    lpgButton = createParamCentered<LightLEDButtonWithModeText>(lpgModeSwitchPos, module, Terrorform::LPG_MODE_SWITCH_PARAM);
    addParam(lpgButton);

    lpgLongTimeButton = createParamCentered<LightLEDButtonWithModeText>(lpgLongTimeSwitchPos, module, Terrorform::LPG_LONG_TIME_SWITCH_PARAM);
    lpgLongTimeButton->momentary = false;
    addParam(lpgLongTimeButton);

    lpgVelocityButton = createParamCentered<LightLEDButtonWithModeText>(lpgVelocitySwitchPos, module, Terrorform::LPG_VELOCITY_SWITCH_PARAM);
    lpgVelocityButton->momentary = false;
    addParam(lpgVelocityButton);

    lpgTrigButton = createParamCentered<LightLEDButtonWithModeText>(lpgTrigSwitchPos, module, Terrorform::LPG_TRIGGER_SWITCH_PARAM);
    lpgTrigButton->momentary = false;
    addParam(lpgTrigButton);

    lpgButtonLight = createLightCentered<MediumLight<RedGreenBlueLight>>(lpgModeSwitchPos, module, Terrorform::LPG_RED_LIGHT);
    addChild(lpgButtonLight);

    lpgLongTimeButtonLight = createLightCentered<MediumLight<RedLight>>(lpgLongTimeSwitchPos, module, Terrorform::LPG_LONG_TIME_LIGHT);
    addChild(lpgLongTimeButtonLight);

    lpgVelocityButtonLight = createLightCentered<MediumLight<RedLight>>(lpgVelocitySwitchPos, module, Terrorform::LPG_VELOCITY_LIGHT);
    addChild(lpgVelocityButtonLight);

    lpgTrigButtonLight = createLightCentered<MediumLight<RedLight>>(lpgTrigSwitchPos, module, Terrorform::LPG_TRIGGER_LIGHT);
    addChild(lpgTrigButtonLight);

    // Sync, FM, and Enhancer Buttons
    weakSync1Button = createParamCentered<LightLEDButtonWithModeText>(weakSyncSwitch1Pos, module, Terrorform::WEAK_SYNC_1_SWITCH_PARAM);
    weakSync1Button->momentary = false;
    addChild(weakSync1Button);

    weakSync2Button = createParamCentered<LightLEDButtonWithModeText>(weakSyncSwitch2Pos, module, Terrorform::WEAK_SYNC_2_SWITCH_PARAM);
    weakSync2Button->momentary = false;
    addChild(weakSync2Button);

    phasorShapingOrderButton = createParamCentered<LightLEDButtonWithModeText>(postPMShapeButtonPos, module, Terrorform::POST_PM_SHAPE_PARAM);
    phasorShapingOrderButton->momentary = false;
    addChild(phasorShapingOrderButton);

    trueFMButton = createParamCentered<LightLEDButtonWithModeText>(trueFMButtonPos, module, Terrorform::TRUE_FM_SWITCH_PARAM);
    trueFMButton->momentary = false;
    addChild(trueFMButton);

    swapButton = createParamCentered<LightLEDButtonWithModeText>(swapButtonPos, module, Terrorform::SWAP_SWITCH_PARAM);
    swapButton->momentary = false;
    addChild(swapButton);

    lfoButton = createParamCentered<LightLEDButtonWithModeText>(lfoButtonPos, module, Terrorform::LFO_SWITCH_PARAM);
    lfoButton->momentary = false;
    addParam(lfoButton);

    zeroFreqButton = createParamCentered<LightLEDButtonWithModeText>(zeroFreqButtonPos, module, Terrorform::ZERO_SWITCH_PARAM);
    zeroFreqButton->momentary = false;
    addChild(zeroFreqButton);

    lfoButtonLight = createLightCentered<MediumLight<RedLight>>(lfoButtonPos, module, Terrorform::LFO_LIGHT);
    addChild(lfoButtonLight);

    zeroFreqLight = createLightCentered<MediumLight<RedLight>>(zeroFreqButtonPos, module, Terrorform::ZERO_LIGHT);
    addChild(zeroFreqLight);

    userBankButton = createParamCentered<LightLEDButtonWithModeText>(userBankSwitchPos, module, Terrorform::USER_BANK_SWITCH_PARAM);
    userBankButton->momentary = false;
    addParam(userBankButton);

    userBankLight = createLightCentered<MediumLight<RedLight>>(userBankSwitchPos, module, Terrorform::USER_BANK_LIGHT);
    addChild(userBankLight);

    displayCVButton = createParamCentered<LightLEDButtonWithModeText>(displayCVSwitchPos, module, Terrorform::DISPLAY_CV_SWITCH_PARAM);
    displayCVButton->momentary = false;
    addParam(displayCVButton);

    displayCVLight = createLightCentered<MediumLight<RedLight>>(displayCVSwitchPos, module, Terrorform::DISPLAY_CV_LIGHT);
    addChild(displayCVLight);

    addChild(createLightCentered<MediumLight<RedLight>>(weakSyncSwitch1Pos, module, Terrorform::WEAK_SYNC_1_LIGHT));
    addChild(createLightCentered<MediumLight<RedLight>>(weakSyncSwitch2Pos, module, Terrorform::WEAK_SYNC_2_LIGHT));
    addChild(createLightCentered<MediumLight<RedLight>>(trueFMButtonPos, module, Terrorform::TRUE_FM_LIGHT));
    addChild(createLightCentered<MediumLight<RedLight>>(postPMShapeButtonPos, module, Terrorform::POST_PM_SHAPE_LIGHT));
    addChild(createLightCentered<MediumLight<RedLight>>(swapButtonPos, module, Terrorform::SWAP_LIGHT));

    auto onExitEditor = [=]() {
        octaveKnob->visible = true;
        coarseKnob->visible = true;
        fineKnob->visible = true;
        bankKnob->visible = true;
        waveKnob->visible = true;
        shapeTypeKnob->visible = true;
        shapeDepthKnob->visible = true;
        enhanceTypeKnob->visible = true;
        enhanceDepthKnob->visible = true;
        attackKnob->visible = true;
        decayKnob->visible = true;

        bankText->visible = true;
        shapeText->visible = true;
        enhanceText->visible = true;
        waveText->visible = true;
        shapeDepthText->visible = true;
        enhanceDepthText->visible = true;

        vOct1CV->visible = true;
        vOct2CV->visible = true;
        bankCV1->visible = true;
        bankCV2->visible = true;
        waveCV1->visible = true;
        waveCV2->visible = true;
        shapeTypeCV1->visible = true;
        shapeTypeCV2->visible = true;
        shapeDepthCV1->visible = true;
        shapeDepthCV2->visible = true;
        enhanceTypeCV1->visible = true;
        enhanceTypeCV2->visible = true;
        enhanceDepthCV1->visible = true;
        enhanceDepthCV2->visible = true;
        lpgAttackCV1->visible = true;
        lpgAttackCV2->visible = true;
        lpgDecayCV1->visible = true;
        lpgDecayCV2->visible = true;

        lfoButton->visible = true;
        zeroFreqButton->visible = true;
        userBankButton->visible = true;
        displayCVButton->visible = true;
        lpgButton->visible = true;
        lpgLongTimeButton->visible = true;

        lfoButtonLight->visible = true;
        zeroFreqLight->visible = true;
        userBankLight->visible = true;
        displayCVLight->visible = true;
        lpgButtonLight->visible = true;
        lpgLongTimeButtonLight->visible = true;
        lpgVelocityButton->visible = true;
        lpgTrigButton->visible = true;
        lpgVelocityButtonLight->visible = true;
        lpgTrigButtonLight->visible = true;

        editor->visible = false;
        inEditorMode = false;
    };

    auto loadWAVFile = [=](char* path) -> std::shared_ptr<std::vector<float>> {
        numChannels = 1;
        drwav_uint64 numSamples = 0;
        unsigned int sampleRate = 44100;

        if(newTable == NULL) {
            drwav_free(newTable);
        }
        newTable = NULL;

        // Open file
        if (path) {
            newTable = drwav_open_file_and_read_f32(path, &numChannels, &sampleRate, &numSamples);
            std::string filepath(path);
            dir = extractDirectoryFromFilePath(filepath);

            DEFER({
                std::free(path);
            });
        }

        // Prepare wave memory
        std::shared_ptr<std::vector<float>> waves = std::make_shared<std::vector<float>>();
        if (newTable == NULL) {
            return waves;
        }
        if (numChannels < 1) {
            drwav_free(newTable);
            return waves;
        }

        drwav_uint64 numFrames = numSamples / numChannels;
        bool needsZeroPadding = numFrames % 2048;
        if (needsZeroPadding) {
             float *newTableTemp = new float[numSamples];
             int padding = 2048 - (numFrames % 2048);
             int newNumSamples = numSamples + padding * numChannels;

             memcpy(newTableTemp, newTable, sizeof(float) * numSamples);
             drwav_free(newTable);
             newTable = new float[newNumSamples];
             memcpy(newTable, newTableTemp, sizeof(float) * numSamples);
             delete[] newTableTemp;

             // Zero pad
             for (int i = numSamples; i < newNumSamples; ++i) {
                 newTable[i] = 0.f;
             }
             numSamples = newNumSamples;
             numFrames = numSamples / numChannels;
        }

        // Copy .wav data into loader
        int readPos = 0;
        waves->resize(numFrames);
        for (drwav_uint64 i = 0; i < numFrames; ++i) {
            (*waves)[i] = newTable[readPos];
            readPos += numChannels;
        }
        return waves;
    };

    auto ingestNewTable = [=](int bank, int startWave, int endWave, int downSampleRatio,
                              const std::string name) -> void {
        int numWaves = (endWave - startWave) + 1;
        numWaves = numWaves > TFORM_MAX_NUM_WAVES ? TFORM_MAX_NUM_WAVES : numWaves;

        int tableLength = numWaves * TFORM_WAVELENGTH_CAP;
        int readPos = 0;
        int startPos = startWave * TFORM_WAVELENGTH_CAP;

        // TODO : Implement better wavetable downsampler.
        // i.e., use dsp::Decimator<N,1> downsampler;

        float* bankData = module->engine.getUserWaveTableData(bank);
        if (bankData) {
            for (int i = 0; i < tableLength; i++) {
                readPos = (startPos + i * downSampleRatio) * numChannels;
                readPos += downSampleRatio / 2;
                bankData[i] = newTable[readPos];
            }
        }

        module->engine.setUserWaveTableSize(bank, static_cast<char>(numWaves));
        module->engine.setUserWaveTableFilled(bank, true);
        module->engine.setUserWaveTableName(bank, name);
        module->engine.setUserWaveTableWavelength(bank, TFORM_WAVELENGTH_CAP);
        module->engine.setNumUserWaveTables(module->engine.getNumUserWaveTables() + 1);
        module->engine.forceSlowRefreshNextSample();
        updateBankNames = true;
        drwav_free(newTable);
    };

    editor = createWidget<TFormEditor>(Vec(31, 28));
    editor->box.size.x = 238;
    editor->box.size.y = 195;
    editor->visible = false;
    editor->addOnExitCallback(onExitEditor);
    editor->addLoadWAVCallback(loadWAVFile);
    editor->addIngestTableCallback(ingestNewTable);
    editor->addExportCallback(std::bind(&TerrorformWidget::exportWavetables, this));
    editor->addImportCallback(std::bind(&TerrorformWidget::importWavetables, this));

    editor->addClearBankCallback([=](int bankNum){
        module->clearBank(bankNum);
        updateBankNames = true;
    });

    if (module) {
        editor->addGetBankCallback([=](int bank, TerrorformWaveBank& waveBank) {
            waveBank.data.resize(module->engine.getUserWaveTableSize(bank));
            const float* bankData = module->engine.getUserWaveTableData(bank);
            for (unsigned long i = 0; i < waveBank.data.size(); ++i) {
                waveBank.data[i].resize(TFORM_WAVELENGTH_CAP);
                if (bankData) {
                    memcpy(waveBank.data[i].data(), bankData + (i * TFORM_WAVELENGTH_CAP), sizeof(float) * TFORM_WAVELENGTH_CAP);
                }
            }
            waveBank.name = module->engine.getUserWaveTableName(bank);
        });
    }

    editor->addRenameBankCallback([=](int bank, const std::string& name) {
        module->engine.setUserWaveTableName(bank, name);
        updateBankNames = true;
    });

    editor->addCloneBankCallback([=](int sourceBank, int destBank, int startWave, int endWave) {
        module->cloneBank(sourceBank, destBank, startWave, endWave);
        updateBankNames = true;
    });

    editor->addMoveBankCallback([=](int sourceBank, int destBank) {
        module->moveBank(sourceBank, destBank);
        updateBankNames = true;
    });

    editor->addDefragmentCallback([=]() {
        module->defragmentBanks();
        updateBankNames = true;
    });

    addChild(editor);
}

////////////////////////////////////////////////////////////////////////////////////////////////////

void TerrorformWidget::appendContextMenu(Menu *menu) {
    Terrorform *module = dynamic_cast<Terrorform*>(this->module);
    assert(module);

    // Manager item
    menu->addChild(construct<MenuLabel>());

    MenuLabel* managerLabel = new MenuLabel;
    managerLabel->text = "User Bank Manager";
    menu->addChild(managerLabel);

    // Yeah, don't ask :')
    TerrorformManagerItem* managerItem = new TerrorformManagerItem;
    managerItem->text = "Open";
    managerItem->openMenu = [=]() {
        octaveKnob->visible = false;
        coarseKnob->visible = false;
        fineKnob->visible = false;
        bankKnob->visible = false;
        waveKnob->visible = false;
        shapeTypeKnob->visible = false;
        shapeDepthKnob->visible = false;
        enhanceTypeKnob->visible = false;
        enhanceDepthKnob->visible = false;
        attackKnob->visible = false;
        decayKnob->visible = false;

        bankText->visible = false;
        shapeText->visible = false;
        enhanceText->visible = false;
        waveText->visible = false;
        shapeDepthText->visible = false;
        enhanceDepthText->visible = false;

        vOct1CV->visible = false;
        vOct2CV->visible = false;
        bankCV1->visible = false;
        bankCV2->visible = false;
        waveCV1->visible = false;
        waveCV2->visible = false;
        shapeTypeCV1->visible = false;
        shapeTypeCV2->visible = false;
        shapeDepthCV1->visible = false;
        shapeDepthCV2->visible = false;
        enhanceTypeCV1->visible = false;
        enhanceTypeCV2->visible = false;
        enhanceDepthCV1->visible = false;
        enhanceDepthCV2->visible = false;
        lpgAttackCV1->visible = false;
        lpgAttackCV2->visible = false;
        lpgDecayCV1->visible = false;
        lpgDecayCV2->visible = false;

        lfoButton->visible = false;
        zeroFreqButton->visible = false;
        userBankButton->visible = false;
        displayCVButton->visible = false;
        lpgButton->visible = false;
        lpgLongTimeButton->visible = false;

        lfoButtonLight->visible = false;
        zeroFreqLight->visible = false;
        userBankLight->visible = false;
        displayCVLight->visible = false;
        lpgButtonLight->visible = false;
        lpgLongTimeButtonLight->visible = false;
        lpgVelocityButton->visible = false;
        lpgTrigButton->visible = false;
        lpgVelocityButtonLight->visible = false;
        lpgTrigButtonLight->visible = false;

        editor->visible = true;
        inEditorMode = true;
    };
    menu->addChild(managerItem);

    // Voicing modes
    menu->addChild(construct<MenuLabel>());

    MenuLabel* voicingLabel = new MenuLabel;
    voicingLabel->text = "Voicing";
    menu->addChild(voicingLabel);

    TerrorformVoicingItem* numVoicesItem = new TerrorformVoicingItem;
    numVoicesItem->text = "Number of voices";
    numVoicesItem->rightText = RIGHT_ARROW;
    numVoicesItem->module = module;
    menu->addChild(numVoicesItem);

    // Output level item
    menu->addChild(construct<MenuLabel>());

    MenuLabel* outputLevelLabel = new MenuLabel;
    outputLevelLabel->text = "Output level";
    menu->addChild(outputLevelLabel);

    TerrorformOutputLevelItem* outputLevelItem = createMenuItem<TerrorformOutputLevelItem>("Reduce level by 12dB", CHECKMARK(module->minus12dB));
    outputLevelItem->module = module;
    menu->addChild(outputLevelItem);

    // Display style items
    menu->addChild(construct<MenuLabel>());

    MenuLabel* displayStyleLabel = new MenuLabel;
    displayStyleLabel->text = "Display style";
    menu->addChild(displayStyleLabel);

    TerrorformDisplayStyleItem* redLEDDisplayStyleItem = new TerrorformDisplayStyleItem;
    redLEDDisplayStyleItem->text = "Red LED";
    redLEDDisplayStyleItem->module = module;
    redLEDDisplayStyleItem->displayStyle = 0;
    menu->addChild(redLEDDisplayStyleItem);

    TerrorformDisplayStyleItem* yellowLEDDisplayStyleItem = new TerrorformDisplayStyleItem;
    yellowLEDDisplayStyleItem->text = "Yellow LED";
    yellowLEDDisplayStyleItem->module = module;
    yellowLEDDisplayStyleItem->displayStyle = 1;
    menu->addChild(yellowLEDDisplayStyleItem);

    TerrorformDisplayStyleItem* greenLEDDisplayStyleItem = new TerrorformDisplayStyleItem;
    greenLEDDisplayStyleItem->text = "Green LED";
    greenLEDDisplayStyleItem->module = module;
    greenLEDDisplayStyleItem->displayStyle = 2;
    menu->addChild(greenLEDDisplayStyleItem);

    TerrorformDisplayStyleItem* blueLEDDisplayStyleItem = new TerrorformDisplayStyleItem;
    blueLEDDisplayStyleItem->text = "Blue LED";
    blueLEDDisplayStyleItem->module = module;
    blueLEDDisplayStyleItem->displayStyle = 3;
    menu->addChild(blueLEDDisplayStyleItem);

    TerrorformDisplayStyleItem* whiteLEDDisplayStyleItem = new TerrorformDisplayStyleItem;
    whiteLEDDisplayStyleItem->text = "White LED";
    whiteLEDDisplayStyleItem->module = module;
    whiteLEDDisplayStyleItem->displayStyle = 4;
    menu->addChild(whiteLEDDisplayStyleItem);

    // Panel style items
    menu->addChild(construct<MenuLabel>());

    MenuLabel* panelStyleLabel = new MenuLabel;
    panelStyleLabel->text = "Panel style";
    menu->addChild(panelStyleLabel);

    TerrorformPanelStyleItem* darkPanelStyleItem = new TerrorformPanelStyleItem;
    darkPanelStyleItem->text = "Dark";
    darkPanelStyleItem->module = module;
    darkPanelStyleItem->panelStyle = 0;
    menu->addChild(darkPanelStyleItem);

    TerrorformPanelStyleItem* lightPanelStyleItem = new TerrorformPanelStyleItem;
    lightPanelStyleItem->text = "Light";
    lightPanelStyleItem->module = module;
    lightPanelStyleItem->panelStyle = 1;
    menu->addChild(lightPanelStyleItem);
 }

void TerrorformWidget::step() {
    if (module == nullptr) {
        Widget::step();
        return;
    }

    Terrorform* tform = dynamic_cast<Terrorform*>(module);

    int panelStyleOffset = tform->panelStyle;
    for (auto i = 0; i < NUM_TRRFORM_PANELS; ++i) {
        panels[i]->visible = false;
    }
    if (inEditorMode) {
        panels[TRRFORM_DARK_PANEL_EDITOR + panelStyleOffset]->visible = true;
    }
    else {
        panels[TRRFORM_DARK_PANEL_NORMAL + panelStyleOffset]->visible = true;
    }

    if (tform->panelStyle) {
        rightHandVOctText->color = nvgRGB(0x1E, 0x1E, 0x1E);
    }
    else {
        rightHandVOctText->color = nvgRGB(0xFF, 0xFF, 0xFF);
    }

    //// Display params
    // Wavetable knobs and Display
    displayStyle = (TerrorformDisplayColourModes)(tform->displayStyle * 2);
    if (displayStyle != prevDisplayStyle) {
        changeDisplayStyle();
    }
    prevDisplayStyle = displayStyle;

    bankChoice = tform->engine.getBankDisplay();
    bankChoice = clamp(bankChoice, 0, valley::rom::kNumTerrorformWavetables - 1);
    // TODO: Why not just query 'module' if it is using the user waves?
    if (userBankButton->getParamQuantity()->getValue() > 0.5f) {
        *bankStr = tform->engine.getUserWaveTableName(bankChoice);
    }
    else {
        *bankStr = bankNames[bankChoice];
    }

    std::replace(bankStr->begin(), bankStr->end(), ' ', '!');
    bankText->setText(*bankStr);

    const bool readingUserWaves = tform->engine.isReadingFromUserWaves();
    if ((readingUserWaves != prevReadUserWavesState)
        && !updateBankNames) {
        updateBankNames = true;
    }
    prevReadUserWavesState = readingUserWaves;

    if (updateBankNames) {
        updateBankNames = false;
        if (readingUserWaves) {
            bankMenu->items.resize(TFORM_MAX_BANKS);
            for (int b = 0; b < TFORM_MAX_BANKS; ++b) {
                bankMenu->items[b] = tform->engine.getUserWaveTableName(b);
            }
        }
        else {
            bankMenu->items = bankMenuItems;
        }
    }

    bankKnobStep = static_cast<int>(APP->engine->getParamValue(module, Terrorform::BANK_PARAM));
    bankKnobTooltipText = std::to_string(bankKnobStep) + " " + bankMenu->items[bankKnobStep];
    bankKnob->setModeText(bankKnobTooltipText);

    float waveValue = (float)(tform->engine.getWaveAmountDisplay());
    wavePercent = (int)(waveValue * 100.f);
    wavePercent = clamp(wavePercent, 0, 100);
    waveText->setText(std::to_string(wavePercent));

    // Shape Knob and Display
    shapeTypeKnobStep = static_cast<int>(APP->engine->getParamValue(module, Terrorform::SHAPE_TYPE_PARAM));
    shapeTypeKnobTooltipText = std::to_string(shapeTypeKnobStep) + " " +
                               shapeMenu->items[shapeTypeKnobStep];
    shapeTypeKnob->setModeText(shapeTypeKnobTooltipText);

    int nameIndex = (int)(tform->engine.getShapeDisplay());
    nameIndex = clamp(nameIndex, 0, shapeNames.size() - 1);

    // TODO : Make display widget that handles this internally
    //if (shapeTypeStr) {
    //    *shapeTypeStr = shapeNames[nameIndex];
    //}
    shapeText->setText(shapeNames[nameIndex]);

    float shapeValue = (float)(tform->engine.getShapeAmountDisplay());
    shapeDepthPercent = (int)(shapeValue * 100.f);
    shapeDepthPercent = clamp(shapeDepthPercent, 0, 100);
    shapeDepthText->setText(std::to_string(shapeDepthPercent));

    // Enhance Knob and Display
    enhanceTypeKnobStep = static_cast<int>(APP->engine->getParamValue(module, Terrorform::ENHANCE_TYPE_PARAM));
    enhanceTypeKnobTooltipText = std::to_string(enhanceTypeKnobStep) + " " +
                                 enhanceMenu->items[enhanceTypeKnobStep];
    enhanceTypeKnob->setModeText(enhanceTypeKnobTooltipText);

    nameIndex = (int)(tform->engine.getEnhanceDisplay());
    nameIndex = clamp(nameIndex, 0, enhanceNames.size() - 1);

    enhanceText->setText(enhanceNames[nameIndex]);

    float enhanceValue = (float)(tform->engine.getEnhanceAmountDisplay());
    enhanceDepthPercent = (int)(enhanceValue * 100.f);
    enhanceDepthPercent = clamp(enhanceDepthPercent, 0, 100);
    enhanceDepthText->setText(std::to_string(enhanceDepthPercent));

    size_t syncChoice = static_cast<size_t>(tform->syncChoice);
    syncText->setText(syncNames[syncChoice]);
    if (syncMenu->choice != syncChoice) {
        syncMenu->choice = syncChoice;
    }

    // Report slots filled to editor
    for (auto i = 0; i < TFORM_MAX_BANKS; ++i) {
        editor->setSlotFilledFlag(i, tform->engine.isUserWaveTableFilled(i));
    }

    // TODO: Use the custom tooltip system available in the v2 API. The
    // following code is janky AF!

    // LFO button tooltip
    if (APP->engine->getParamValue(module, Terrorform::LFO_SWITCH_PARAM)) {
        lfoButton->setModeText("On");
    }
    else {
        lfoButton->setModeText("Off");
    }

    // Zero freq button tooltip
    if (APP->engine->getParamValue(module, Terrorform::ZERO_SWITCH_PARAM)) {
        zeroFreqButton->setModeText("On");
    }
    else {
        zeroFreqButton->setModeText("Off");
    }

    // User bank button tooltip
    if (APP->engine->getParamValue(module, Terrorform::USER_BANK_SWITCH_PARAM)) {
        userBankButton->setModeText("Yes");
    }
    else {
        userBankButton->setModeText("No");
    }

    // Display CV button tooltip
    if (APP->engine->getParamValue(module, Terrorform::DISPLAY_CV_SWITCH_PARAM)) {
        displayCVButton->setModeText("Yes");
    }
    else {
        displayCVButton->setModeText("No");
    }

    // LPG mode button tooltip
    switch (tform->lpgMode) {
        case 1: lpgButton->setModeText("\nVCA"); break;
        case 2: lpgButton->setModeText("\nVCF"); break;
        case 3: lpgButton->setModeText("\nVCA + VCF"); break;
        default: lpgButton->setModeText("\nBypassed"); break;
    }

    // LPG long time button tooltip
    if (APP->engine->getParamValue(module, Terrorform::LPG_LONG_TIME_SWITCH_PARAM)) {
        lpgLongTimeButton->setModeText("Long");
    }
    else {
        lpgLongTimeButton->setModeText("Short");
    }

    // LPG velocity sense button tooltip
    if (APP->engine->getParamValue(module, Terrorform::LPG_VELOCITY_SWITCH_PARAM)) {
        lpgVelocityButton->setModeText("On");
    }
    else {
        lpgVelocityButton->setModeText("Off (Full level)");
    }

    // LPG trigger button tooltip
    if (APP->engine->getParamValue(module, Terrorform::LPG_TRIGGER_SWITCH_PARAM)) {
        lpgTrigButton->setModeText("On (Triggered)");
    }
    else {
        lpgTrigButton->setModeText("Off (Gated)");
    }

    // Phasor shaping order button tooltip
    if (APP->engine->getParamValue(module, Terrorform::POST_PM_SHAPE_PARAM)) {
        phasorShapingOrderButton->setModeText("\nPost phase mod");
    }
    else {
        phasorShapingOrderButton->setModeText("\nPre phase mod");
    }

    // Weak sync button tooltips
    if (APP->engine->getParamValue(module, Terrorform::WEAK_SYNC_1_SWITCH_PARAM)) {
        weakSync1Button->setModeText("On");
    }
    else {
        weakSync1Button->setModeText("Off");
    }

    if (APP->engine->getParamValue(module, Terrorform::WEAK_SYNC_2_SWITCH_PARAM)) {
        weakSync2Button->setModeText("On");
    }
    else {
        weakSync2Button->setModeText("Off");
    }

    // FM mode button tooltip
    if (APP->engine->getParamValue(module, Terrorform::TRUE_FM_SWITCH_PARAM)) {
        trueFMButton->setModeText("True FM");
    }
    else {
        trueFMButton->setModeText("Phase Mod");
    }

    // Enhancer-LPG swap button tooltip
    if (APP->engine->getParamValue(module, Terrorform::SWAP_SWITCH_PARAM)) {
        swapButton->setModeText("\nLPG -> Enhancer");
    }
    else {
        swapButton->setModeText("\nEnhancer -> LPG");
    }

    Widget::step();
}

void TerrorformWidget::changeDisplayStyle() {
    if (displayStyle == CELL_RED_LED_COLOUR) {
        normalColours = redDisplayNormal;
        hoverColours = redDisplayHover;
    }
    else if (displayStyle == CELL_YELLOW_COLOUR) {
        normalColours = yellowDisplayNormal;
        hoverColours = yellowDisplayHover;
    }
    else if (displayStyle == CELL_GREEN_COLOUR) {
        normalColours = greenDisplayNormal;
        hoverColours = greenDisplayHover;
    }
    else if (displayStyle == CELL_VFD_COLOUR) {
        normalColours = blueDisplayNormal;
        hoverColours = blueDisplayHover;
    }
    else {
        normalColours = whiteDisplayNormal;
        hoverColours = whiteDisplayHover;
    }

    bankText->colours = normalColours;
    shapeText->colours = normalColours;
    enhanceText->colours = normalColours;

    waveText->colours = normalColours;
    shapeDepthText->colours = normalColours;
    enhanceDepthText->colours = normalColours;

    syncText->colours = normalColours;
}

void TerrorformWidget::exportWavetables() {
    const char FILE_FILTERS[] = "Valley Wavetable ROM(.vwt):vwt";
    std::string dir = asset::user("");
    std::string filename;

#ifdef USING_CARDINAL_NOT_RACK
    async_dialog_filebrowser(true, dir.c_str(), "Export wavetables", [this](char* path) {
        exportWavetablesPathSelected(path);
    });
#else
    osdialog_filters* filters = osdialog_filters_parse(FILE_FILTERS);
    DEFER({
        osdialog_filters_free(filters);
    });

    char* path = osdialog_file(OSDIALOG_SAVE, dir.c_str(), filename.c_str(), filters);
    exportWavetablesPathSelected(path);
#endif
}

void TerrorformWidget::exportWavetablesPathSelected(char* path) {
    Terrorform* tform = dynamic_cast<Terrorform*>(module);
    std::string filepath;
    std::fstream outFile;

    if (path) {
        filepath = std::string(path);
        DEFER({
            std::free(path);
        });
    }
    else {
        return;
    }

    // Mark empty banks in new table sizes array
    char userWaveTableSizes[TFORM_MAX_BANKS];
    memcpy(userWaveTableSizes, tform->engine.getUserWaveTableSizes(), sizeof(char) * TFORM_MAX_BANKS);
    for (int b = 0; b < TFORM_MAX_BANKS; ++b) {
        userWaveTableSizes[b] = tform->engine.isUserWaveTableFilled(b) ? userWaveTableSizes[b] : 0;
    }

    /** Write data to file, first the header and size, then the names, and then finally the
    data itself.
    */
    outFile.open(filepath, std::ios::out | std::ios::binary);
    if (outFile.is_open()) {
        outFile.seekp(0);
        outFile.write("T401VWT", sizeof(char) * 7);
        outFile.write(" Hello, I see you're looking at my binary ", sizeof(char) * 42);

        char numUserWaveTables = tform->engine.getNumUserWaveTables();
        outFile.write(&numUserWaveTables, sizeof(char));
        outFile.write((char*) &userWaveTableSizes, sizeof(char) * TFORM_MAX_BANKS);

        char wavelength[2];
        for (int b = 0; b < TFORM_MAX_BANKS; ++b) {
            const int bankWavelength = tform->engine.getUserWaveTableWavelength(b);
            wavelength[0] = bankWavelength & 0xFF;
            wavelength[1] = bankWavelength >> 8;
            outFile.write((char*) &wavelength, sizeof(char) * 2);
        }

        for (int b = 0; b < TFORM_MAX_BANKS; ++b) {
            const std::string& bankName = tform->engine.getUserWaveTableName(b);
            for (unsigned long j = 0; j < bankName.size(); ++j) {
                outFile.write(&bankName[j], sizeof(char));
            }
            outFile.put('\0');
        }
        int offset = 0;
        for (int b = 0; b < TFORM_MAX_BANKS; ++b) {
            if (!tform->engine.isUserWaveTableFilled(b)) {
                continue;
            }
            const int bankWavelength = tform->engine.getUserWaveTableWavelength(b);
            const float* bankData = tform->engine.getUserWaveTableData(b);
            for (int w = 0; w < TFORM_MAX_NUM_WAVES; ++w) {
                offset = w * TFORM_WAVELENGTH_CAP;
                for (int j = 0; j < bankWavelength; ++j) {
                    outFile.write(reinterpret_cast<const char*>(&bankData[j + offset]), sizeof(float));
                }
            }
        }
    }
    outFile.close();
}

void TerrorformWidget::importWavetables() {
    const char FILE_FILTERS[] = "Valley Wavetable (.vwt):vwt";
    std::string dir = asset::user("");
    std::string filename;

#ifdef USING_CARDINAL_NOT_RACK
    async_dialog_filebrowser(false, dir.c_str(), "Load wavetables", [this](char* path) {
        importWavetablesPathSelected(path);
    });
#else
    osdialog_filters* filters = osdialog_filters_parse(FILE_FILTERS);
    DEFER({
        osdialog_filters_free(filters);
    });

    char* path = osdialog_file(OSDIALOG_OPEN, dir.c_str(), filename.c_str(), filters);
    importWavetablesPathSelected(path);
#endif
}

void TerrorformWidget::importWavetablesPathSelected(char* path) {
    Terrorform* tform = dynamic_cast<Terrorform*>(module);
    std::string filepath;
    std::fstream inFile;

    if (path) {
        filepath = std::string(path);
        DEFER({
            std::free(path);
        });
    }
    else {
        return;
    }

    char header[8];
    int pos = 0;
    inFile.open(filepath, std::ios::in | std::ios::binary);

    if (!inFile.is_open()) {
        printf("Error opening wavetable ROM\n");
        return;
    }

    inFile.read((char*) &header, sizeof(char) * 7);
    header[7] = '\0';
    if (std::string(header) != "T401VWT") {
        printf("Not a valid Valley Wavetable ROM\n");
        return;
    }
    pos += sizeof(char) * 7; // Jump ahead 7 bytes
    pos += sizeof(char) * 42; // Jump ahead another 42 bytes

    // Get number of tables and their respective sizes
    inFile.seekg(pos);
    char numUserWaveTables = 0;
    inFile.read(&numUserWaveTables, sizeof(char));
    tform->engine.setNumUserWaveTables(numUserWaveTables);
    inFile.read(tform->engine.getUserWaveTableSizes(), sizeof(char) * TFORM_MAX_BANKS);
    pos += sizeof(char) * TFORM_MAX_BANKS; // Jump ahead 64 bytes

    for (int b = 0; b < TFORM_MAX_BANKS; ++b) {
        tform->engine.setUserWaveTableFilled(b, true);
        if (tform->engine.getUserWaveTableSize(b) == 0) {
            tform->engine.setUserWaveTableSize(b, 1);
            tform->engine.setUserWaveTableFilled(b, false);
        }
    }

    // Read in wavetable cycle lengths
    int wavelength;
    for (int b = 0; b < TFORM_MAX_BANKS; ++b) {
        wavelength = inFile.get();
        wavelength |= inFile.get() << 8;
        tform->engine.setUserWaveTableWavelength(b, clip(wavelength, 0, TFORM_WAVELENGTH_CAP));
    }

    // Read in wavetable names (probably not the CS way but it gets around pesky memory errors)
    char letter = ' ';
    std::string name;
    for (int b = 0; b < TFORM_MAX_BANKS; ++b) {
        name.clear();
        letter = ' ';
        while (letter != '\0') {
            letter = inFile.get();
            name.push_back(letter);
        }
        tform->engine.setUserWaveTableName(b, name);
    }

    // Read in the wavetable data
    int offset = 0;
    for (int b = 0; b < TFORM_MAX_BANKS; ++b) {
        if (!tform->engine.isUserWaveTableFilled(b)) {
            continue;
        }
        const int bankWavelength = tform->engine.getUserWaveTableWavelength(b);
        float* bankData = tform->engine.getUserWaveTableData(b);
        for (int w = 0; w < TFORM_MAX_NUM_WAVES; ++w) {
            offset = w * TFORM_WAVELENGTH_CAP;
            for (int j = 0; j < bankWavelength; ++j) {
                inFile.read(reinterpret_cast<char*>(&bankData[j + offset]), sizeof(float));
            }
        }
    }

    tform->engine.forceSlowRefreshNextSample();
    inFile.close();
    printf("Wavetable import successful\n");
    updateBankNames = true;
}

Model *modelTerrorform = createModel<Terrorform, TerrorformWidget>("Terrorform");
