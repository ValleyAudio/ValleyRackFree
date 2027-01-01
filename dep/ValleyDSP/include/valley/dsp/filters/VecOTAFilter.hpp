//
//  VecOTAFilter.hpp
//
//  Created by Dale Johnson on 13/02/2018.
//  Copyright © 2018 Dale Johnson. All rights reserved.
//

#ifndef VEC_OTA_FILTER_HPP
#define VEC_OTA_FILTER_HPP

#include <cmath>
#include <cstdint>
#define G_TABLE_SIZE 1100000
#define TANH_TABLE_SIZE 8192
#include <valley/simd/Simd.hpp>
#include <valley/utilities/Utilities.hpp>
#include <valley/dsp/shaping/NonLinear.hpp>
#include <valley/dsp/shaping/VecNonLinear.hpp>

class VecTPTOnePoleStage {
public:
  VecTPTOnePoleStage();
  inline valley::simd::Float4 process(const valley::simd::Float4& in) {
    valley::simd::Float4 v = (vecDriveSignal(in, ones) - z) * G;
    valley::simd::Float4 out = vecDriveSignal(v + z, ones);
    z = out + v;
    return out;
  }

  inline void calcG(const valley::simd::Float4& g) {
      G = g / (ones + g);
  }

  inline void setG(const valley::simd::Float4& g) {
      G = g;
  }

  void setSampleRate(float newSampleRate);
  float getSampleRate() const;
  float getZ() const;
  valley::simd::Float4 G;
  valley::simd::Float4 z;

protected:
  float sampleRate = 44100.f;

  valley::simd::Float4 ones, zeros;
};

////////////////////////////////////////////////////////////////////////////////////////////////////

class VecOTAFilter {
public:
  VecOTAFilter();

  inline valley::simd::Float4 process(const valley::simd::Float4& in) {
      sigma = G3 * stage1.z;
      sigma = sigma + G2 * stage2.z;
      sigma = sigma + G * stage3.z;
      sigma = (sigma + stage4.z) * hRecip;

      u = in * valley::simd::Float4(0.5f);
      u = u - (k * vecDriveSignal(sigma, ones)) * valley::simd::Float4(tanhRecip);
      u = u / (ones + k * gamma);
      lp1Result = stage1.process(u);
      lp2Result = stage2.process(lp1Result);
      lp3Result = stage3.process(lp2Result);
      lp4Result = stage4.process(lp3Result);
      out = lp1Result * pole1Coeff;
      out = out + lp2Result * pole2Coeff;
      out = out + lp3Result * pole3Coeff;
      out = out + lp4Result * pole4Coeff;
      return out;
  }

  void setSampleRate(float sampleRate);
  void setCutoff(const valley::simd::Float4& pitch);
  void setQ(const valley::simd::Float4& Q);

    inline void setMode(int mode) {
        if(this->mode == mode) {
            return;
        }

        this->mode = mode;
        pole0Coeff = zeros;
        pole1Coeff = zeros;
        pole2Coeff = zeros;
        pole3Coeff = zeros;
        pole4Coeff = zeros;

        switch(this->mode) {
            case LP2_MODE:
                pole2Coeff = ones;
                break;
            case LP4_MODE:
                pole4Coeff = ones;
                break;
            case BP2_MODE:
                pole1Coeff = valley::simd::Float4(2.f);
                pole2Coeff = valley::simd::Float4(-2.f);
                break;
            case BP4_MODE:
                pole2Coeff = valley::simd::Float4(4.f);
                pole3Coeff = valley::simd::Float4(-8.f);
                pole4Coeff = valley::simd::Float4(4.f);
                break;
          default :
                pole4Coeff = ones;
        }
    }

    valley::simd::Float4 out;
    enum Modes {
      LP2_MODE = 0,
      LP4_MODE,
      BP2_MODE,
      BP4_MODE,
      HP2_MODE,
      HP4_MODE
    };

protected:
    VecTPTOnePoleStage stage1;
    VecTPTOnePoleStage stage2;
    VecTPTOnePoleStage stage3;
    VecTPTOnePoleStage stage4;
    valley::simd::Float4 k;

    valley::simd::Float4 ones, zeros;
    valley::simd::Float4 pitch, cutoff, g , h, hRecip;
    valley::simd::Float4 G, G2, G3;
    valley::simd::Float4 sigma, gamma, u;
    valley::simd::Float4 lp1Result, lp2Result, lp3Result, lp4Result;

    int mode = -1;
    valley::simd::Float4 pole0Coeff, pole1Coeff, pole2Coeff, pole3Coeff, pole4Coeff;

    alignas(16) int32_t pos[4] = {0, 0, 0, 0};

    float tanhRecip = 1.f;

    float kGTable[G_TABLE_SIZE];
    float kHTable[G_TABLE_SIZE];
    float sampleRate = 44100.f;

    void calcInternalGTable();
};

#endif /* VEC_OTA_FILTER_HPP */
