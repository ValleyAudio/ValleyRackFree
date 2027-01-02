//
//  QuadOsc.cpp
//  QuadOsc - A syncronous, SIMD optimised oscillator.
//
//  Created by Dale Johnson on 02/02/2018.
//  Copyright © 2018 Dale Johnson. All rights reserved.
//

#include <valley/dsp/generators/QuadOsc.hpp>

using valley::simd::Float4;
using valley::simd::Int4;
using valley::simd::Mask4;

ScanningQuadOsc::ScanningQuadOsc() {
    wavebank = nullptr;
    numWaves = 0;
    tableSize = 0;

    vSamplerate = Float4(44100.f);
    vNyquist = Float4(22050.f);
    inputPhase = Float4(0.f);
    vEndOfCycle = Float4(0.f);
    vSyncOut = Float4(0.f);
    vSyncing = Mask4::zero();
    vSyncSource = Mask4::zero();
    vSyncState = Mask4::zero();
    vOutputLevel = Float4(1.f);
    doPhaseModPostPhasorShaping = false;
    syncIsEnabled = false;

    vNegMask = Mask4::zero();
    vMoreThanMask = Mask4::zero();
    vLessThanMask = Mask4::zero();
    vMask = Mask4::zero();
    vSub = Float4(0.f);
    vShifts = Float4(0.f);
    vShiftsI = Int4(0);
    vTableSize = Float4(0.f);
    vTableSize_1 = Float4(0.f);
    vAInt = Int4(0);
    vBInt = Int4(0);

    shape = 0.0f;
    vShape = Float4(0.f);
    vA = Float4(0.f);
    vB = Float4(0.f);
    vReadPhase = Float4(0.f);
    vPhasorDirection = Float4(1.f);
    vLowerValue = Float4(0.f);
    vUpperValue = Float4(0.f);
    vInterpFraction = Float4(0.f);
    vOutput = Float4(0.f);

    syncMode = 0;
    setFrequency(1.f);
    setShapeMode(0);
    shaper.setShapeMode(0);

    vFade = Float4(0.f);
    vResult1 = Float4(0.f);
    vResult2 = Float4(0.f);
    vLowBank = Int4(0);
    vHighBank = Int4(0);
    vNumWaves = Int4(0);
    vNumWaves_1 = vNumWaves;
}

void ScanningQuadOsc::tick() {
    // Phase modulate
    Mask4 vReadPhaseMask = Mask4::zero();
    if (doPhaseModPostPhasorShaping) {
        // Shape
        vReadPhase = shaper.process(vA, vShape);
        vReadPhase = valley::simd::clamp(vReadPhase, Float4(0.f), Float4(1.f));

        // Phase Mod
        vReadPhase = vReadPhase + inputPhase;

        vNegMask = (vReadPhase < Float4(0.f));
        vShifts = vReadPhase;
        vShiftsI = valley::simd::truncToInt(vShifts);
        vShifts = valley::simd::toFloat(vShiftsI);
        vShifts = vShifts - (Float4(1.f) & vNegMask);
        vReadPhase = vReadPhase - vShifts;
        vReadPhaseMask = (vReadPhase == Float4(1.f));
        vReadPhase = vReadPhase - ((vReadPhaseMask & vNegMask) & Float4(1.f));

        vReadPhase = valley::simd::clamp(vReadPhase, Float4(0.f), Float4(1.f));
    }
    else {
        // Phase Mod
        vReadPhase = vA + inputPhase;

        vNegMask = (vReadPhase < Float4(0.f));
        vShifts = vReadPhase;
        vShiftsI = valley::simd::truncToInt(vShifts);
        vShifts = valley::simd::toFloat(vShiftsI);
        vShifts = vShifts - (Float4(1.f) & vNegMask);
        vReadPhase = vReadPhase - vShifts;
        vReadPhaseMask = (vReadPhase == Float4(1.f));
        vReadPhase = vReadPhase - ((vReadPhaseMask & vNegMask) & Float4(1.f));

        // Shape
        vReadPhase = shaper.process(vReadPhase, vShape);
        vReadPhase = valley::simd::clamp(vReadPhase, Float4(0.f), Float4(1.f));
    }

    Float4 scaledReadPhase = vReadPhase * vTableSize_1;

    // Prepare read positions
    vB = scaledReadPhase + Float4(1.f);
    Mask4 wrapMask = (vB >= vTableSize);
    vB = vB - (vTableSize & wrapMask);
    vAInt = valley::simd::truncToInt(scaledReadPhase);
    vBInt = valley::simd::truncToInt(vB);

    alignas(16) int32_t aPos[4] = {0, 0, 0, 0};
    alignas(16) int32_t bPos[4] = {0, 0, 0, 0};
    vAInt.storeu(aPos);
    vBInt.storeu(bPos);
    vInterpFraction = scaledReadPhase - valley::simd::toFloat(vAInt);

    // Do linear interpolation
    for (auto j = 0; j < 4; ++j) {
        lowSample[j] = wavebank[lowBank[j] * tableSize + aPos[j]];
        lowSample2[j] = wavebank[highBank[j] * tableSize + aPos[j]];
        highSample[j] = wavebank[lowBank[j] * tableSize + bPos[j]];
        highSample2[j] = wavebank[highBank[j] * tableSize + bPos[j]];
    }

    vLowerValue = Float4::loadu(lowSample);
    vUpperValue = Float4::loadu(highSample);
    vResult1 = valley::simd::linterp(vLowerValue, vUpperValue, vInterpFraction);
    vLowerValue = Float4::loadu(lowSample2);
    vUpperValue = Float4::loadu(highSample2);
    vResult2 = valley::simd::linterp(vLowerValue, vUpperValue, vInterpFraction);
    vOutput = valley::simd::linterp(vResult1, vResult2, vFade);
    vOutput = vOutput * vOutputLevel;

    // Advance wave read position
    vA = vA + (vStepSize * vPhasorDirection);

    // Wrap wave position
    vMoreThanMask = (vA >= Float4(1.f));
    vLessThanMask = (vA < Float4(0.f));
    vA = vA + (Float4(1.f) & vLessThanMask);
    vA = vA - (Float4(1.f) & vMoreThanMask);
    vEndOfCycle = (Float4(1.f) & vLessThanMask) | (Float4(1.f) & vMoreThanMask);
}

void ScanningQuadOsc::resetPhase() {
    vA = Float4(0.5f);
}

void ScanningQuadOsc::sync(const Float4& syncSource) {
    vSyncing = vSyncState;
    vSyncState = (syncSource > Float4(0.f));
    vSyncSource = vSyncState & ((~vSyncing) & vSyncState);

    if (!syncIsEnabled) {
        vPhasorDirection = Float4(1.f);
        vOutputLevel = Float4(1.f);
    }
    else {
        switch ((SyncModes)syncMode) {
            case HARD_SYNC: hardSync(vSyncSource);
                break;
            case FIFTH_SYNC: fifthSync(vSyncSource);
                break;
            case OCTAVE_SYNC: octaveSync(vSyncSource);
                break;
            case SUB_OCTAVE_SYNC: subOctaveSync(vSyncSource);
                break;
            case RISE_A_SYNC: riseASync(vSyncSource);
                break;
            case RISE_B_SYNC: riseBSync(vSyncSource);
                break;
            case FALL_A_SYNC: fallASync(vSyncSource);
                break;
            case FALL_B_SYNC: fallBSync(vSyncSource);
                break;
            case PULL_A_SYNC: pullASync(vSyncSource);
                break;
            case PULL_B_SYNC: pullBSync(vSyncSource);
                break;
            case PUSH_A_SYNC: pushASync(vSyncSource);
                break;
            case PUSH_B_SYNC: pushBSync(vSyncSource);
                break;
            case HOLD_SYNC: holdSync(vSyncSource);
                break;
            case ONE_SHOT_SYNC: oneShot(vSyncSource);
                break;
            case LOCK_SHOT_SYNC: lockShot(vSyncSource);
                break;
            case REVERSE_SYNC: reverseSync(vSyncSource);
                break;
            default: hardSync(vSyncSource);
        }
    }
}

float ScanningQuadOsc::getOutput(int channel) const {
    alignas(16) float tempOut[4] = {0.f, 0.f, 0.f, 0.f};
    vOutput.storeu(tempOut);
    return tempOut[channel];
}

const Float4& ScanningQuadOsc::getOutput() const {
    return vOutput;
}

const Float4& ScanningQuadOsc::getPhasor() const {
    return vA;
}

const Float4& ScanningQuadOsc::getStepSize() const {
    return vStepSize;
}

const Float4& ScanningQuadOsc::getShapedPhasor() const {
    return vReadPhase;
}

const Float4& ScanningQuadOsc::getEOCPulse() const {
    return vEndOfCycle;
}

const Float4& ScanningQuadOsc::getDirection() const {
    return vPhasorDirection;
}

void ScanningQuadOsc::setFrequency(float newFrequency) {
    vFrequency = Float4(newFrequency);
    vFrequency = valley::simd::select(vFrequency > vNyquist, vNyquist, vFrequency);
    calcStepSize();
}

void ScanningQuadOsc::setFrequency(float f0, float f1, float f2, float f3) {
    // Preserve exact legacy 4-float setFrequency(f0, f1, f2, f3) lane assignment:
    // lane 0 = f3, lane 1 = f2, lane 2 = f1, lane 3 = f0.
    vFrequency = Float4(f3, f2, f1, f0);
    vFrequency = valley::simd::select(vFrequency > vNyquist, vNyquist, vFrequency);
    calcStepSize();
}

void ScanningQuadOsc::setFrequency(const Float4& newFrequency) {
    vFrequency = newFrequency;
    vFrequency = valley::simd::select(vFrequency > vNyquist, vNyquist, vFrequency);
    calcStepSize();
}

void ScanningQuadOsc::setShape(float newShape) {
    shape = newShape;
    vShape = Float4(shape);
}

void ScanningQuadOsc::setShape(const Float4& vNewShape) {
    vShape = vNewShape;
}

void ScanningQuadOsc::setShapeMode(int shapeMode) {
    shaper.setShapeMode(shapeMode);
}

void ScanningQuadOsc::setPhaseModPostPhasorShaping(bool phaseModShouldBePostPhasorShaping) {
    doPhaseModPostPhasorShaping = phaseModShouldBePostPhasorShaping;
}

void ScanningQuadOsc::setSyncMode(int newSyncMode) {
    if (syncMode != newSyncMode) {
        syncMode = newSyncMode;
        vOutputLevel = Float4(1.f);
        onChangeSyncMode();
    }
}

void ScanningQuadOsc::enableSync(bool enableSync) {
    syncIsEnabled = enableSync;
}

void ScanningQuadOsc::setSampleRate(float sampleRate) {
    vSamplerate = Float4(sampleRate);
    vNyquist = vSamplerate / Float4(2.f);
    calcStepSize();
}

void ScanningQuadOsc::calcStepSize() {
    vStepSize = vFrequency / vSamplerate;
}

void ScanningQuadOsc::setWavebank(const float* newWavebank,
                                  int32_t newWavebankNumWaves,
                                  int32_t newTableSize) {
    wavebank = newWavebank;
    numWaves = newWavebankNumWaves;
    vNumWaves = Int4(numWaves);
    vNumWaves_1 = vNumWaves - Int4(1);
    tableSize = newTableSize;
    vTableSize = Float4(static_cast<float>(tableSize));
    vTableSize_1 = vTableSize - Float4(1.f);
}

void ScanningQuadOsc::setScanPosition(float position) {
    mm_setScanPosition(Float4(position));
}

void ScanningQuadOsc::mm_setScanPosition(const Float4& position) {
    vLowBank = valley::simd::truncToInt(position);
    vHighBank = vLowBank + Int4(1);
    vHighBank = valley::simd::clamp(vHighBank, Int4(0), vNumWaves_1);
    vLowBank.storeu(lowBank);
    vHighBank.storeu(highBank);
    vFade = position - valley::simd::toFloat(vLowBank);
}

int32_t ScanningQuadOsc::getNumwaves() const {
    return numWaves;
}

void ScanningQuadOsc::onChangeSyncMode() {
    vPhasorDirection = Float4(1.f);
}

void ScanningQuadOsc::hardSync(const Mask4& syncSource) {
    vSub = vA & syncSource;
    vA = vA - vSub;
}

void ScanningQuadOsc::softSync(const Mask4& syncSource) {
    vMask = syncSource & (vA < Float4(0.25f));
    vSub = vA & vMask;
    vA = vA - vSub;
}

void ScanningQuadOsc::reverseSync(const Mask4& syncSource) {
    vPhasorDirection = vPhasorDirection * valley::simd::select(syncSource, Float4(-1.f), Float4(1.f));
}

void ScanningQuadOsc::octaveSync(const Mask4& syncSource) {
    vPhasorDirection = vPhasorDirection * valley::simd::select(syncSource, Float4(2.f), Float4(1.f));
    vMask = (vPhasorDirection > Float4(2.f));
    vPhasorDirection = valley::simd::select(vMask, Float4(1.f), vPhasorDirection);
}

void ScanningQuadOsc::fifthSync(const Mask4& syncSource) {
    vPhasorDirection = vPhasorDirection * valley::simd::select(syncSource, Float4(1.5f), Float4(1.f));
    vMask = (vPhasorDirection > Float4(1.5f));
    vPhasorDirection = valley::simd::select(vMask, Float4(1.f), vPhasorDirection);
}

void ScanningQuadOsc::subOctaveSync(const Mask4& syncSource) {
    vPhasorDirection = vPhasorDirection * valley::simd::select(syncSource, Float4(0.5f), Float4(1.f));
    vMask = (vPhasorDirection < Float4(0.5f));
    vPhasorDirection = valley::simd::select(vMask, Float4(1.f), vPhasorDirection);
}

void ScanningQuadOsc::riseASync(const Mask4& syncSource) {
    vPhasorDirection = vPhasorDirection + valley::simd::select(syncSource, Float4(0.5f), Float4(0.f));
    vMask = (vPhasorDirection > Float4(2.f));
    vPhasorDirection = valley::simd::select(vMask, Float4(1.f), vPhasorDirection);
}

void ScanningQuadOsc::riseBSync(const Mask4& syncSource) {
    vPhasorDirection = vPhasorDirection + valley::simd::select(syncSource, Float4(0.5f), Float4(0.f));
    vMask = (vPhasorDirection > Float4(4.f));
    vPhasorDirection = valley::simd::select(vMask, Float4(1.f), vPhasorDirection);
}

void ScanningQuadOsc::fallASync(const Mask4& syncSource) {
    vPhasorDirection = vPhasorDirection - valley::simd::select(syncSource, Float4(0.5f), Float4(0.f));
    vMask = (vPhasorDirection < Float4(1.f));
    vPhasorDirection = valley::simd::select(vMask, Float4(2.f), vPhasorDirection);
}

void ScanningQuadOsc::fallBSync(const Mask4& syncSource) {
    vPhasorDirection = vPhasorDirection - valley::simd::select(syncSource, Float4(0.5f), Float4(0.f));
    vMask = (vPhasorDirection < Float4(1.f));
    vPhasorDirection = valley::simd::select(vMask, Float4(4.f), vPhasorDirection);
}

void ScanningQuadOsc::pullASync(const Mask4& syncSource) {
    vSub = Float4(0.5f) & syncSource;
    vA = vA - vSub;
}

void ScanningQuadOsc::pullBSync(const Mask4& syncSource) {
    vSub = Float4(0.25f) & syncSource;
    vA = vA - vSub;
}

void ScanningQuadOsc::pushASync(const Mask4& syncSource) {
    vSub = Float4(0.25f) & syncSource;
    vA = vA + vSub;
}

void ScanningQuadOsc::pushBSync(const Mask4& syncSource) {
    vSub = Float4(0.5f) & syncSource;
    vA = vA + vSub;
}

void ScanningQuadOsc::holdSync(const Mask4& syncSource) {
    vPhasorDirection = vPhasorDirection - valley::simd::select(syncSource, Float4(1.f), Float4(0.f));
    vMask = (vPhasorDirection < Float4(0.f));
    vPhasorDirection = valley::simd::select(vMask, Float4(1.f), vPhasorDirection);
}

void ScanningQuadOsc::oneShot(const Mask4& syncSource) {
    vOutputLevel = valley::simd::select(vMoreThanMask, Float4(0.f), vOutputLevel);
    vOutputLevel = valley::simd::select(syncSource, Float4(1.f), vOutputLevel);
    vPhasorDirection = valley::simd::select(vMoreThanMask, Float4(0.f), vPhasorDirection);
    vPhasorDirection = valley::simd::select(syncSource, Float4(1.f), vPhasorDirection);
    vA = valley::simd::select(syncSource, Float4(0.f), vA);
    vA = valley::simd::select(vPhasorDirection == Float4(1.f), vA, Float4(0.f));
}

void ScanningQuadOsc::lockShot(const Mask4& syncSource) {
    vOutputLevel = valley::simd::select(vMoreThanMask, Float4(0.f), vOutputLevel);
    vOutputLevel = valley::simd::select(syncSource, Float4(1.f), vOutputLevel);
    vPhasorDirection = valley::simd::select(vMoreThanMask, Float4(0.f), vPhasorDirection);
    vPhasorDirection = valley::simd::select(syncSource, Float4(1.f), vPhasorDirection);
    vA = valley::simd::select(vPhasorDirection == Float4(1.f), vA, Float4(0.f));
}
