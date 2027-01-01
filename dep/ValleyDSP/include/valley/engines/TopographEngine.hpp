#pragma once

#include <valley/engines/TopographPatternGenerator.hpp>
#include <valley/timers/Metronome.hpp>
#include <valley/timers/Oneshot.hpp>
#include <valley/utilities/Utilities.hpp>
#include <cstdint>

class TopographEngine {
public:
    enum TriggerOutputMode {
        PULSE,
        GATE
    };

    enum AccOutputMode {
        INDIVIDUAL_ACCENTS,
        ACC_CLK_RST
    };

    enum RunMode {
        TOGGLE,
        MOMENTARY
    };

    explicit TopographEngine(float sampleRate = 44100.f);

    void setSampleRate(float sampleRate);
    void reset();
    void resetPattern();

    void setPatternMode(PatternGeneratorMode mode);
    PatternGeneratorMode getPatternMode() const;

    void setTriggerOutputMode(TriggerOutputMode mode);
    TriggerOutputMode getTriggerOutputMode() const;

    void setAccOutputMode(AccOutputMode mode);
    AccOutputMode getAccOutputMode() const;

    void setExtClockResolution(ClockResolution resolution);
    ClockResolution getExtClockResolution() const;

    void setRunMode(RunMode mode);
    RunMode getRunMode() const;

    void setRunning(bool isRunning);
    void toggleRunning();
    bool isRunning() const;

    void setTempoParam(float value);
    void setSwing(float value);
    void setMapX(float value);
    void setMapY(float value);
    void setChaos(float value);
    void setBDDensity(float value);
    void setSDDensity(float value);
    void setHHDensity(float value);

    void process(bool extClockRisingEdge = false, bool extClockHigh = false);

    float getOutput(int channel) const;
    bool hasDrumTriggered(int channel) const;
    uint8_t getTriggeredMask() const;
    float getTempo() const;
    bool isInExternalClockMode() const;
    long getSeqStep() const;

private:
    Metronome metro;
    PatternGenerator patternGenerator;
    Oneshot drumTriggers[6];

    bool gateState[6] = {false, false, false, false, false, false};
    float outputs[6] = {0.f, 0.f, 0.f, 0.f, 0.f, 0.f};

    uint8_t numTicks = ticks_granularity[2];
    uint8_t triggeredMask = 0;

    bool initExtReset = true;
    bool running = false;
    bool inExternalClockMode = false;
    bool advStep = false;
    long seqStep = 0;
    long elapsedTicks = 0;

    float tempoParam = 0.406f;
    float tempo = 120.f;
    float swing = 0.f;
    float mapX = 0.f;
    float mapY = 0.f;
    float chaos = 0.f;
    float bdDensity = 0.5f;
    float snDensity = 0.5f;
    float hhDensity = 0.5f;

    TriggerOutputMode triggerOutputMode = PULSE;
    AccOutputMode accOutputMode = INDIVIDUAL_ACCENTS;
    ClockResolution extClockResolution = CLOCK_RESOLUTION_24_PPQN;
    RunMode runMode = TOGGLE;
};
