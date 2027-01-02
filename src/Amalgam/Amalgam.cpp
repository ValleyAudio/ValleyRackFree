#include "Amalgam.hpp"

Amalgam::Amalgam() : engine(APP->engine->getSampleRate()) {
    config(NUM_PARAMS, NUM_INPUTS, NUM_OUTPUTS, NUM_LIGHTS);
    configParam(Amalgam::X_GAIN, 0.f, 4.f, 1.f, "X Gain");
    configParam(Amalgam::Y_GAIN, 0.f, 4.f, 1.f, "Y Gain");
    configParam(Amalgam::A_PARAM, 0.0f, 1.f, 0.f, "Parameter A");
    configParam(Amalgam::B_PARAM, 0.0f, 1.f, 0.f, "Parameter B");
    configParam(Amalgam::TYPE_PARAM, 0.0f, VecAmalgam::NUM_MODES - 0.9f, 0.f, "Combination Type");
    configParam(Amalgam::TYPE_CV1_PARAM, -1.0f, 1.f, 0.0f, "Combination Type CV 1 Depth");
    configParam(Amalgam::TYPE_CV2_PARAM, -1.0f, 1.f, 0.0f, "Combination Type CV 2 Depth");
    configParam(Amalgam::X_GAIN_CV_PARAM, -1.0f, 1.f, 0.0f, "X Gain CV Depth");
    configParam(Amalgam::Y_GAIN_CV_PARAM, -1.0f, 1.f, 0.0f, "Y Gain CV Depth");
    configParam(Amalgam::PARAM_A_CV1_PARAM, -1.0f, 1.f, 0.0f, "Param. A CV 1 Depth");
    configParam(Amalgam::PARAM_A_CV2_PARAM, -1.0f, 1.f, 0.0f, "Param. A CV 1 Depth");
    configParam(Amalgam::PARAM_B_CV1_PARAM, -1.0f, 1.f, 0.0f, "Param. B CV 1 Depth");
    configParam(Amalgam::PARAM_B_CV2_PARAM, -1.0f, 1.f, 0.0f, "Param. B CV 1 Depth");
    configParam(Amalgam::DC_COUPLE_PARAM, 0.f, 1.f, 0.f, "DC Couple");

    configInput(Amalgam::X_LEFT_INPUT, "X Left");
    configInput(Amalgam::X_RIGHT_INPUT, "X Right");
    configInput(Amalgam::Y_LEFT_INPUT, "Y Left");
    configInput(Amalgam::Y_RIGHT_INPUT, "Y Right");
    configInput(Amalgam::X_GAIN_CV_INPUT, "X Gain CV");
    configInput(Amalgam::Y_GAIN_CV_INPUT, "Y Gain CV");
    configInput(Amalgam::TYPE_CV1_INPUT, "Type CV");
    configInput(Amalgam::TYPE_CV2_INPUT, "Type CV");
    configInput(Amalgam::PARAM_A_CV1_INPUT, "Param A CV");
    configInput(Amalgam::PARAM_A_CV2_INPUT, "Param A CV");
    configInput(Amalgam::PARAM_B_CV1_INPUT, "Param B CV");
    configInput(Amalgam::PARAM_B_CV2_INPUT, "Param B CV");

    configOutput(Amalgam::X_Y_LEFT_AND_OUTPUT, "X left AND Y left");
    configOutput(Amalgam::X_Y_LEFT_XOR_OUTPUT, "X left XOR Y left");
    configOutput(Amalgam::X_Y_RIGHT_AND_OUTPUT, "X left AND Y left");
    configOutput(Amalgam::X_Y_RIGHT_XOR_OUTPUT, "X left XOR Y left");
    configOutput(Amalgam::Z_LEFT_OUTPUT, "Z left");
    configOutput(Amalgam::Z_RIGHT_OUTPUT, "Z right");
    configOutput(Amalgam::Z_AND_OUTPUT, "Z left AND Z right");
    configOutput(Amalgam::Z_XOR_OUTPUT, "Z left XOR Z right");
    configOutput(Amalgam::Z_LEFT_PULSE_1_OUTPUT, "Z left pulse x1");
    configOutput(Amalgam::Z_RIGHT_PULSE_1_OUTPUT, "Z right pulse x1");
    configOutput(Amalgam::Z_LEFT_PULSE_2_OUTPUT, "Z left pulse x2");
    configOutput(Amalgam::Z_RIGHT_PULSE_2_OUTPUT, "Z right pulse x2");

    amalgamType = 0;
}

void Amalgam::process(const ProcessArgs &args) {
    (void)args;
    amalgamType = inputs[TYPE_CV1_INPUT].getVoltage() * params[TYPE_CV1_PARAM].getValue();
    amalgamType += inputs[TYPE_CV2_INPUT].getVoltage() * params[TYPE_CV2_PARAM].getValue();
    amalgamType = rescale(amalgamType, 0.f, 10.f, 0.f, (float)VecAmalgam::NUM_MODES);
    amalgamType += params[TYPE_PARAM].getValue();
    iAmalgamType = (int)clamp(amalgamType, 0.f, (float)VecAmalgam::NUM_MODES - 1);
    engine.setMode(iAmalgamType);

    paramA = params[A_PARAM].getValue();
    paramA += inputs[PARAM_A_CV1_INPUT].getVoltage() * 0.1f * params[PARAM_A_CV1_PARAM].getValue();
    paramA += inputs[PARAM_A_CV2_INPUT].getVoltage() * 0.1f * params[PARAM_A_CV2_PARAM].getValue();
    paramA = clamp(paramA, 0.f, 1.f);
    engine.setParamA(paramA);

    paramB = params[B_PARAM].getValue();
    paramB += inputs[PARAM_B_CV1_INPUT].getVoltage() * 0.1f * params[PARAM_B_CV1_PARAM].getValue();
    paramB += inputs[PARAM_B_CV2_INPUT].getVoltage() * 0.1f * params[PARAM_B_CV2_PARAM].getValue();
    paramB = clamp(paramB, 0.f, 1.f);
    engine.setParamB(paramB);

    dcCoupled = params[DC_COUPLE_PARAM].getValue() > 0.5f ? true : false;
    lights[DC_COUPLE_LIGHT].value = dcCoupled ? 10.f : 0.f;
    engine.setDCCoupled(dcCoupled);

    float xGain = inputs[X_GAIN_CV_INPUT].getVoltage() * params[X_GAIN_CV_PARAM].getValue() * 0.4f;
    xGain += params[X_GAIN].getValue();
    xGain = clamp(xGain, 0.f, 4.f);
    engine.setXGain(xGain);

    float yGain = inputs[Y_GAIN_CV_INPUT].getVoltage() * params[Y_GAIN_CV_PARAM].getValue() * 0.4;
    yGain += params[Y_GAIN].getValue();
    yGain = clamp(yGain, 0.f, 4.f);
    engine.setYGain(yGain);

    engine.process(inputs[X_LEFT_INPUT].getVoltage(),
                   inputs[X_RIGHT_INPUT].getVoltage(),
                   inputs[Y_LEFT_INPUT].getVoltage(),
                   inputs[Y_RIGHT_INPUT].getVoltage(),
                   inputs[X_LEFT_INPUT].isConnected(),
                   inputs[X_RIGHT_INPUT].isConnected(),
                   inputs[Y_LEFT_INPUT].isConnected(),
                   inputs[Y_RIGHT_INPUT].isConnected());

    outputs[X_Y_LEFT_AND_OUTPUT].setVoltage(engine.getXYLeftAndOutput());
    outputs[X_Y_RIGHT_AND_OUTPUT].setVoltage(engine.getXYRightAndOutput());
    outputs[X_Y_LEFT_XOR_OUTPUT].setVoltage(engine.getXYLeftXorOutput());
    outputs[X_Y_RIGHT_XOR_OUTPUT].setVoltage(engine.getXYRightXorOutput());
    outputs[Z_LEFT_OUTPUT].setVoltage(engine.getZLeftOutput());
    outputs[Z_RIGHT_OUTPUT].setVoltage(engine.getZRightOutput());
    outputs[Z_AND_OUTPUT].setVoltage(engine.getZAndOutput());
    outputs[Z_XOR_OUTPUT].setVoltage(engine.getZXorOutput());
    outputs[Z_LEFT_PULSE_1_OUTPUT].setVoltage(engine.getZLeftPulse1Output());
    outputs[Z_RIGHT_PULSE_1_OUTPUT].setVoltage(engine.getZRightPulse1Output());
    outputs[Z_LEFT_PULSE_2_OUTPUT].setVoltage(engine.getZLeftPulse2Output());
    outputs[Z_RIGHT_PULSE_2_OUTPUT].setVoltage(engine.getZRightPulse2Output());
}

void Amalgam::onSampleRateChange() {
    engine.setSampleRate(APP->engine->getSampleRate());
}

json_t* Amalgam::dataToJson()  {
    json_t *rootJ = json_object();
    int dcCoupledI = dcCoupled ? 1 : 0;
    json_object_set_new(rootJ, "panelStyle", json_integer(panelStyle));
    json_object_set_new(rootJ, "dcCoupled", json_integer(dcCoupledI));
    return rootJ;
}

void Amalgam::dataFromJson(json_t *rootJ) {
    json_t *panelStyleJ = json_object_get(rootJ, "panelStyle");
    json_t *dcCoupledJ = json_object_get(rootJ, "dcCoupled");
    panelStyle = json_integer_value(panelStyleJ);
    dcCoupled = json_integer_value(dcCoupledJ) ? true : false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////

void AmalgamPanelStyleItem::onAction(const event::Action &e) {
    module->panelStyle = panelStyle;
}

void AmalgamPanelStyleItem::step() {
    rightText = (module->panelStyle == panelStyle) ? "✔" : "";
    MenuItem::step();
}

////////////////////////////////////////////////////////////////////////////////////////////////////

AmalgamWidget::AmalgamWidget(Amalgam* module) {
    setModule(module);

    darkPanel = new SvgPanel;
    darkPanel->setBackground(APP->window->loadSvg(asset::plugin(pluginInstance, "res/AmalgamPanelDark.svg")));
    if(module) {
        lightPanel = new SvgPanel;
        lightPanel->setBackground(APP->window->loadSvg(asset::plugin(pluginInstance, "res/AmalgamPanelLight.svg")));
        lightPanel->visible = false;
        addChild(lightPanel);
    }
    setPanel(darkPanel);

    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
    addChild(createWidget<ScrewBlack>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
    addChild(createWidget<ScrewBlack>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

    // Make jacks
    addInput(createInput<PJ301MDarkSmall>(xLeftInputPos, module, Amalgam::X_LEFT_INPUT));
    addInput(createInput<PJ301MDarkSmall>(xRightInputPos, module, Amalgam::X_RIGHT_INPUT));
    addInput(createInput<PJ301MDarkSmall>(yLeftInputPos, module, Amalgam::Y_LEFT_INPUT));
    addInput(createInput<PJ301MDarkSmall>(yRightInputPos, module, Amalgam::Y_RIGHT_INPUT));

    addInput(createInput<PJ301MDarkSmall>(xDriveCVInputPos, module, Amalgam::X_GAIN_CV_INPUT));
    addInput(createInput<PJ301MDarkSmall>(yDriveCVInputPos, module, Amalgam::Y_GAIN_CV_INPUT));
    addInput(createInput<PJ301MDarkSmall>(typeCV1InputPos, module, Amalgam::TYPE_CV1_INPUT));
    addInput(createInput<PJ301MDarkSmall>(typeCV2InputPos, module, Amalgam::TYPE_CV2_INPUT));
    addInput(createInput<PJ301MDarkSmall>(paramACV1InputPos, module, Amalgam::PARAM_A_CV1_INPUT));
    addInput(createInput<PJ301MDarkSmall>(paramACV2InputPos, module, Amalgam::PARAM_A_CV2_INPUT));
    addInput(createInput<PJ301MDarkSmall>(paramBCV1InputPos, module, Amalgam::PARAM_B_CV1_INPUT));
    addInput(createInput<PJ301MDarkSmall>(paramBCV2InputPos, module, Amalgam::PARAM_B_CV2_INPUT));


    addOutput(createOutput<PJ301MDarkSmallOut>(leftANDOutputPos, module, Amalgam::X_Y_LEFT_AND_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(leftXOROutputPos, module, Amalgam::X_Y_LEFT_XOR_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(rightANDOutputPos, module, Amalgam::X_Y_RIGHT_AND_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(rightXOROutputPos, module, Amalgam::X_Y_RIGHT_XOR_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(zLeftOutputPos, module, Amalgam::Z_LEFT_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(zRightOutputPos, module, Amalgam::Z_RIGHT_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(zANDOutputPos, module, Amalgam::Z_AND_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(zXOROutputPos, module, Amalgam::Z_XOR_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(zLeftPulseOutputPos, module, Amalgam::Z_LEFT_PULSE_1_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(zRightPulseOutputPos, module, Amalgam::Z_RIGHT_PULSE_1_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(zLeftPulse2OutputPos, module, Amalgam::Z_LEFT_PULSE_2_OUTPUT));
    addOutput(createOutput<PJ301MDarkSmallOut>(zRightPulse2OutputPos, module, Amalgam::Z_RIGHT_PULSE_2_OUTPUT));

    // Knobs

    addParam(createParam<RoganSmallWhite>(xDriveKnobPos, module, Amalgam::X_GAIN));
    addParam(createParam<RoganSmallWhite>(yDriveKnobPos, module, Amalgam::Y_GAIN));
    addParam(createParam<RoganMedGreen>(paramAKnobPos, module, Amalgam::A_PARAM));
    addParam(createParam<RoganMedBlue>(paramBKnobPos, module, Amalgam::B_PARAM));
    addParam(createParam<RoganMedWhite>(typeKnobPos, module, Amalgam::TYPE_PARAM));
    addParam(createParam<RoganSmallWhite>(modeCV1KnobPos, module, Amalgam::TYPE_CV1_PARAM));
    addParam(createParam<RoganSmallWhite>(modeCV2KnobPos, module, Amalgam::TYPE_CV2_PARAM));
    addParam(createParam<RoganSmallWhite>(xDriveCVKnobPos, module, Amalgam::X_GAIN_CV_PARAM));
    addParam(createParam<RoganSmallWhite>(yDriveCVKnobPos, module, Amalgam::Y_GAIN_CV_PARAM));
    addParam(createParam<RoganSmallGreen>(paramACV1KnobPos, module, Amalgam::PARAM_A_CV1_PARAM));
    addParam(createParam<RoganSmallGreen>(paramACV2KnobPos, module, Amalgam::PARAM_A_CV2_PARAM));
    addParam(createParam<RoganSmallBlue>(paramBCV1KnobPos, module, Amalgam::PARAM_B_CV1_PARAM));
    addParam(createParam<RoganSmallBlue>(paramBCV2KnobPos, module, Amalgam::PARAM_B_CV2_PARAM));

    modeDisplay = new DigitalDisplay;
    modeDisplay->box.pos = modeDisplayPos;
    modeDisplay->size = 13;
    modeDisplay->setText("NVRGONNA");
    addChild(modeDisplay);

    paramADisplay = new DigitalDisplay;
    paramADisplay->box.pos = paramADisplayPos;
    paramADisplay->size = 12;
    paramADisplay->setText("GIVE YOU");
    addChild(paramADisplay);

    paramBDisplay = new DigitalDisplay;
    paramBDisplay->box.pos = paramBDisplayPos;
    paramBDisplay->size = 12;
    paramBDisplay->setText("UP");
    addChild(paramBDisplay);

    dcCoupleButton = createParam<LightLEDButton>(DCCoupleLightPos, module, Amalgam::DC_COUPLE_PARAM);
    dcCoupleButton->momentary = false;
    addParam(dcCoupleButton);
    addChild(createLight<MediumLight<RedLight>>(DCCoupleLightPos.plus(Vec(2.5f, 2.5f)), module, Amalgam::DC_COUPLE_LIGHT));
}

void AmalgamWidget::appendContextMenu(Menu *menu) {
    Amalgam *module = dynamic_cast<Amalgam*>(this->module);
    assert(module);

    menu->addChild(construct<MenuLabel>());
    menu->addChild(construct<MenuLabel>(&MenuLabel::text, "Panel style"));
    menu->addChild(construct<AmalgamPanelStyleItem>(&MenuItem::text, "Dark", &AmalgamPanelStyleItem::module,
                                                    module, &AmalgamPanelStyleItem::panelStyle, 0));
    menu->addChild(construct<AmalgamPanelStyleItem>(&MenuItem::text, "Light", &AmalgamPanelStyleItem::module,
                                                      module, &AmalgamPanelStyleItem::panelStyle, 1));
}

void AmalgamWidget::step() {
    if(!module) {
        darkPanel->visible = true;
        return;
    }
    Amalgam* m = reinterpret_cast<Amalgam*>(module);
    modeDisplay->text = modeNames[m->iAmalgamType];
    paramADisplay->text = paramANames[m->iAmalgamType];
    paramBDisplay->text = paramBNames[m->iAmalgamType];

    if (m->panelStyle) {
        darkPanel->visible = false;
        lightPanel->visible = true;
    }
    else {
        darkPanel->visible = true;
        lightPanel->visible = false;
    }
    Widget::step();
}

Model *modelAmalgam = createModel<Amalgam, AmalgamWidget>("Amalgam");
