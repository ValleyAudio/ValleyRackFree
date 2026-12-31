#pragma once

#include <cstdint>

namespace valley {
namespace rom {

struct BankInfo {
    const float* data;
    std::int32_t numWaves;
    std::int32_t tableLength;
};

constexpr int kNumRomBanks = 64;

alignas(16) extern const float valley_rom_ADD_BANK1[];
alignas(16) extern const float valley_rom_ADD_BANK2[];
alignas(16) extern const float valley_rom_ADD_BANK3[];
alignas(16) extern const float valley_rom_ADD_BANK4[];
alignas(16) extern const float valley_rom_ADD_SAW[];
alignas(16) extern const float valley_rom_ADD_SINE[];
alignas(16) extern const float valley_rom_ADD_SQR[];
alignas(16) extern const float valley_rom_ALTOSAX[];
alignas(16) extern const float valley_rom_AM_HARM[];
alignas(16) extern const float valley_rom_BASIC[];
alignas(16) extern const float valley_rom_BITCRUSH1[];
alignas(16) extern const float valley_rom_BITCRUSH2[];
alignas(16) extern const float valley_rom_BI_PULSE[];
alignas(16) extern const float valley_rom_CELLO_1[];
alignas(16) extern const float valley_rom_CELLO_2[];
alignas(16) extern const float valley_rom_CHIP_1[];
alignas(16) extern const float valley_rom_CHIP_2[];
alignas(16) extern const float valley_rom_CHIRP[];
alignas(16) extern const float valley_rom_DISTORT[];
alignas(16) extern const float valley_rom_EBASS[];
alignas(16) extern const float valley_rom_FM1[];
alignas(16) extern const float valley_rom_FM2[];
alignas(16) extern const float valley_rom_FM3[];
alignas(16) extern const float valley_rom_FM4[];
alignas(16) extern const float valley_rom_FOLD_SINE[];
alignas(16) extern const float valley_rom_GMTRY_1[];
alignas(16) extern const float valley_rom_GMTRY_2[];
alignas(16) extern const float valley_rom_GMTRY_3[];
alignas(16) extern const float valley_rom_GRIT[];
alignas(16) extern const float valley_rom_LINEAR[];
alignas(16) extern const float valley_rom_OBOE[];
alignas(16) extern const float valley_rom_OPAL[];
alignas(16) extern const float valley_rom_OVERTONE1[];
alignas(16) extern const float valley_rom_OVERTONE2[];
alignas(16) extern const float valley_rom_PIANO[];
alignas(16) extern const float valley_rom_PLAITS_1[];
alignas(16) extern const float valley_rom_PLAITS_2[];
alignas(16) extern const float valley_rom_PLAITS_3[];
alignas(16) extern const float valley_rom_PLUCK[];
alignas(16) extern const float valley_rom_PWM[];
alignas(16) extern const float valley_rom_REED[];
alignas(16) extern const float valley_rom_RESO_SAW[];
alignas(16) extern const float valley_rom_RESO_SQR[];
alignas(16) extern const float valley_rom_SAW_GAP1[];
alignas(16) extern const float valley_rom_SAW_GAP2[];
alignas(16) extern const float valley_rom_SAW_PHASE[];
alignas(16) extern const float valley_rom_SINE_HARM[];
alignas(16) extern const float valley_rom_SWEEPHARM[];
alignas(16) extern const float valley_rom_SYMMETRY[];
alignas(16) extern const float valley_rom_TEE_EKS[];
alignas(16) extern const float valley_rom_THEREMIN[];
alignas(16) extern const float valley_rom_TWO_OPFM1[];
alignas(16) extern const float valley_rom_TWO_OPFM2[];
alignas(16) extern const float valley_rom_TWO_OP_RAND[];
alignas(16) extern const float valley_rom_VIDEOGAME[];
alignas(16) extern const float valley_rom_VIOLIN[];
alignas(16) extern const float valley_rom_VOICE_1[];
alignas(16) extern const float valley_rom_VOICE_2[];
alignas(16) extern const float valley_rom_VOICE_3[];
alignas(16) extern const float valley_rom_VOICE_4[];
alignas(16) extern const float valley_rom_VOICE_5[];
alignas(16) extern const float valley_rom_VOICE_6[];
alignas(16) extern const float valley_rom_VOX_MACH[];
alignas(16) extern const float valley_rom_XFADE[];

} // namespace rom
} // namespace valley
