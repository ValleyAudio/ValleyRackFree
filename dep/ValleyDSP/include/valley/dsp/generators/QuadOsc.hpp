//
//  QuadOsc.hpp
//  QuadOsc - A syncronous, SIMD optimised oscillator.
//
//  Created by Dale Johnson on 02/02/2018.
//  Copyright © 2018 Dale Johnson. All rights reserved.
//

#pragma once

#include <cmath>
#include <cstdint>
#include <valley/simd/Simd.hpp>
#include <valley/simd/SimdUtilities.hpp>
#include <valley/utilities/Utilities.hpp>
#include <valley/dsp/shaping/Shaper.hpp>

class ScanningQuadOsc {
public:
    valley::simd::Float4 inputPhase;

    enum SyncModes {
        HARD_SYNC = 0,
        FIFTH_SYNC,
        OCTAVE_SYNC,
        SUB_OCTAVE_SYNC,
        RISE_A_SYNC,
        RISE_B_SYNC,
        FALL_A_SYNC,
        FALL_B_SYNC,
        PULL_A_SYNC,
        PULL_B_SYNC,
        PUSH_A_SYNC,
        PUSH_B_SYNC,
        HOLD_SYNC,
        ONE_SHOT_SYNC,
        LOCK_SHOT_SYNC,
        REVERSE_SYNC,
        NUM_SYNC_MODES
    };

    ScanningQuadOsc();
    ScanningQuadOsc(const ScanningQuadOsc&) = delete;
    ScanningQuadOsc& operator=(const ScanningQuadOsc&) = delete;

    void tick();
    void resetPhase();
    void sync(const valley::simd::Float4& syncSource);

    float getOutput(int channel) const;
    const valley::simd::Float4& getOutput() const;
    const valley::simd::Float4& getPhasor() const;
    const valley::simd::Float4& getStepSize() const;
    const valley::simd::Float4& getShapedPhasor() const;
    const valley::simd::Float4& getEOCPulse() const;
    const valley::simd::Float4& getDirection() const;

    void setFrequency(float newFrequency);
    void setFrequency(float f0, float f1, float f2, float f3);
    void setFrequency(const valley::simd::Float4& newFrequency);

    void setShape(float newShape);
    void setShape(const valley::simd::Float4& vNewShape);
    void setShapeMode(int shapeMode);
    void setPhaseModPostPhasorShaping(bool phaseModShouldBePostPhasorShaping);

    void setSyncMode(int newSyncMode);
    void enableSync(bool enableSync);

    void setSampleRate(float sampleRate);

    void setWavebank(const float* newWavebank,
                     int32_t newWavebankNumWaves,
                     int32_t tableSize);
    void setScanPosition(float position);
    void mm_setScanPosition(const valley::simd::Float4& position);
    int32_t getNumwaves() const;

private:
    const float* wavebank = nullptr;
    int32_t numWaves = 0;
    valley::simd::Int4 vNumWaves, vNumWaves_1;

    alignas(16) int32_t lowBank[4] = {0, 0, 0, 0};
    alignas(16) int32_t highBank[4] = {0, 0, 0, 0};
    alignas(16) float lowSample2[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float highSample2[4] = {0.f, 0.f, 0.f, 0.f};
    valley::simd::Float4 vFade, vResult1, vResult2;
    valley::simd::Int4 vLowBank, vHighBank;

    alignas(16) float lowSample[4] = {0.f, 0.f, 0.f, 0.f};
    alignas(16) float highSample[4] = {0.f, 0.f, 0.f, 0.f};
    int32_t tableSize = 0;
    float shape = 0.f;
    bool doPhaseModPostPhasorShaping = false;
    int32_t syncMode = 0;
    bool syncIsEnabled = false;

    valley::simd::Float4 vFrequency, vSamplerate, vNyquist;

    valley::simd::Float4 vReadPhase;
    valley::simd::Mask4 vNegMask = valley::simd::Mask4::zero();
    valley::simd::Mask4 vSyncSource = valley::simd::Mask4::zero();
    valley::simd::Mask4 vSyncState = valley::simd::Mask4::zero();
    valley::simd::Mask4 vSyncing = valley::simd::Mask4::zero();
    valley::simd::Float4 vShifts;
    valley::simd::Int4 vShiftsI;

    valley::simd::Float4 vShape;
    valley::simd::Float4 vA, vB, vStepSize, vTableSize, vTableSize_1;
    valley::simd::Float4 vPhasorDirection;
    valley::simd::Mask4 vMoreThanMask = valley::simd::Mask4::zero();
    valley::simd::Mask4 vLessThanMask = valley::simd::Mask4::zero();
    valley::simd::Mask4 vMask = valley::simd::Mask4::zero();
    valley::simd::Float4 vSub, vEndOfCycle, vSyncOut;
    valley::simd::Int4 vAInt;
    valley::simd::Int4 vBInt;

    valley::simd::Float4 vLowerValue, vUpperValue, vInterpFraction, vOutput, vOutputLevel;
    Shaper shaper;
    void calcStepSize();
    void onChangeSyncMode();
    void hardSync(const valley::simd::Mask4& syncSource);
    void softSync(const valley::simd::Mask4& syncSource);
    void reverseSync(const valley::simd::Mask4& syncSource);
    void octaveSync(const valley::simd::Mask4& syncSource);
    void fifthSync(const valley::simd::Mask4& syncSource);
    void subOctaveSync(const valley::simd::Mask4& syncSource);
    void riseASync(const valley::simd::Mask4& syncSource);
    void riseBSync(const valley::simd::Mask4& syncSource);
    void fallASync(const valley::simd::Mask4& syncSource);
    void fallBSync(const valley::simd::Mask4& syncSource);
    void pullASync(const valley::simd::Mask4& syncSource);
    void pullBSync(const valley::simd::Mask4& syncSource);
    void pushASync(const valley::simd::Mask4& syncSource);
    void pushBSync(const valley::simd::Mask4& syncSource);
    void holdSync(const valley::simd::Mask4& syncSource);
    void oneShot(const valley::simd::Mask4& syncSource);
    void lockShot(const valley::simd::Mask4& syncSource);
};
