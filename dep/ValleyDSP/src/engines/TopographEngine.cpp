#include <valley/engines/TopographEngine.hpp>

TopographEngine::TopographEngine(float sampleRate)
    : metro(120.f, sampleRate, 24.0f, 0.0f) {
    numTicks = ticks_granularity[2];
    for (int i = 0; i < 6; ++i) {
        drumTriggers[i] = Oneshot(0.001f, sampleRate);
        gateState[i] = false;
        outputs[i] = 0.f;
    }
}

void TopographEngine::setSampleRate(float sampleRate) {
    metro.setSampleRate(sampleRate);
    for (int i = 0; i < 6; ++i) {
        drumTriggers[i].setSampleRate(sampleRate);
    }
}

void TopographEngine::reset() {
    patternGenerator.reset();
    metro.reset();
    seqStep = 0;
    elapsedTicks = 0;
}

void TopographEngine::resetPattern() {
    patternGenerator.reset();
}

void TopographEngine::setPatternMode(PatternGeneratorMode mode) {
    patternGenerator.setPatternMode(mode);
}

PatternGeneratorMode TopographEngine::getPatternMode() const {
    return patternGenerator.getPatternMode();
}

void TopographEngine::setTriggerOutputMode(TriggerOutputMode mode) {
    triggerOutputMode = mode;
}

TopographEngine::TriggerOutputMode TopographEngine::getTriggerOutputMode() const {
    return triggerOutputMode;
}

void TopographEngine::setAccOutputMode(AccOutputMode mode) {
    accOutputMode = mode;
    patternGenerator.setAccentAltMode(mode == ACC_CLK_RST);
}

TopographEngine::AccOutputMode TopographEngine::getAccOutputMode() const {
    return accOutputMode;
}

void TopographEngine::setExtClockResolution(ClockResolution resolution) {
    int clamped = clip(static_cast<int>(resolution),
                       static_cast<int>(CLOCK_RESOLUTION_4_PPQN),
                       static_cast<int>(CLOCK_RESOLUTION_24_PPQN));
    extClockResolution = static_cast<ClockResolution>(clamped);
}

ClockResolution TopographEngine::getExtClockResolution() const {
    return extClockResolution;
}

void TopographEngine::setRunMode(RunMode mode) {
    runMode = mode;
}

TopographEngine::RunMode TopographEngine::getRunMode() const {
    return runMode;
}

void TopographEngine::setRunning(bool isRunning) {
    running = isRunning;
}

void TopographEngine::toggleRunning() {
    running = !running;
}

bool TopographEngine::isRunning() const {
    return running;
}

void TopographEngine::setTempoParam(float value) {
    tempoParam = value;
}

void TopographEngine::setSwing(float value) {
    swing = clip(value, 0.f, 0.9f);
}

void TopographEngine::setMapX(float value) {
    mapX = clip(value, 0.f, 1.f);
}

void TopographEngine::setMapY(float value) {
    mapY = clip(value, 0.f, 1.f);
}

void TopographEngine::setChaos(float value) {
    chaos = clip(value, 0.f, 1.f);
}

void TopographEngine::setBDDensity(float value) {
    bdDensity = clip(value, 0.f, 1.f);
}

void TopographEngine::setSDDensity(float value) {
    snDensity = clip(value, 0.f, 1.f);
}

void TopographEngine::setHHDensity(float value) {
    hhDensity = clip(value, 0.f, 1.f);
}

void TopographEngine::process(bool extClockRisingEdge, bool extClockHigh) {
    triggeredMask = 0;

    if (runMode == MOMENTARY && !running) {
        metro.reset();
    }

    // Clock, tempo, and swing
    tempo = scale(tempoParam, 0.01f, 1.f, 40.f, 240.f);
    const float swingHighTempo = tempo / (1.f - swing);
    const float swingLowTempo = tempo / (1.f + swing);
    if (elapsedTicks < 6) {
        metro.setTempo(swingLowTempo);
    } else {
        metro.setTempo(swingHighTempo);
    }

    // External clock select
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

    if (running) {
        if (inExternalClockMode) {
            if (extClockRisingEdge) {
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
        patternGenerator.setBDDensity(bdDensity);
        patternGenerator.setSDDensity(snDensity);
        patternGenerator.setHHDensity(hhDensity);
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
                triggeredMask |= static_cast<uint8_t>(1u << i);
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
            if (extClockHigh && gateState[i]) {
                gateState[i] = false;
                outputs[i] = 10.f;
            }
            if (!extClockHigh) {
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

float TopographEngine::getOutput(int channel) const {
    if (channel < 0 || channel >= 6) {
        return 0.f;
    }
    return outputs[channel];
}

bool TopographEngine::hasDrumTriggered(int channel) const {
    if (channel < 0 || channel >= 6) {
        return false;
    }
    return (triggeredMask & static_cast<uint8_t>(1u << channel)) != 0;
}

uint8_t TopographEngine::getTriggeredMask() const {
    return triggeredMask;
}

float TopographEngine::getTempo() const {
    return tempo;
}

bool TopographEngine::isInExternalClockMode() const {
    return inExternalClockMode;
}

long TopographEngine::getSeqStep() const {
    return seqStep;
}
