#pragma once

#include "WavetableROM.hpp"

namespace valley {
namespace rom {

constexpr int kNumTerrorformWavetables = 64;

const BankInfo& getTerrorformBank(int index);

} // namespace rom
} // namespace valley
