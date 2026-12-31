#pragma once

#include "WavetableROM.hpp"

namespace valley {
namespace rom {

constexpr int kNumDexterWavetables = 35;

const BankInfo& getDexterBank(int index);

} // namespace rom
} // namespace valley
