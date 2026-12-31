#include <valley/rom/WavetableROM.hpp>
#include <valley/rom/DexterWavetableROM.hpp>
#include <valley/rom/TerrorformWavetableROM.hpp>

namespace valley {
namespace rom {

const BankInfo& getDexterBank(int index) {
    static constexpr BankInfo kBanks[kNumDexterWavetables] = {
        { valley_rom_OPAL, 8, 4096 },
        { valley_rom_BASIC, 256, 1024 },
        { valley_rom_TEE_EKS, 8, 8192 },
        { valley_rom_SINE_HARM, 16, 8192 },
        { valley_rom_ADD_SINE, 16, 8192 },
        { valley_rom_AM_HARM, 64, 8192 },
        { valley_rom_SWEEPHARM, 124, 2048 },
        { valley_rom_ADD_SAW, 16, 8192 },
        { valley_rom_ADD_SQR, 16, 8192 },
        { valley_rom_ADD_BANK1, 8, 8192 },
        { valley_rom_OBOE, 13, 600 },
        { valley_rom_ALTOSAX, 8, 600 },
        { valley_rom_CELLO_1, 8, 600 },
        { valley_rom_CELLO_2, 8, 600 },
        { valley_rom_VIOLIN, 14, 600 },
        { valley_rom_PIANO, 30, 600 },
        { valley_rom_THEREMIN, 8, 600 },
        { valley_rom_PLUCK, 9, 600 },
        { valley_rom_OVERTONE1, 8, 600 },
        { valley_rom_OVERTONE2, 8, 600 },
        { valley_rom_SYMMETRY, 14, 600 },
        { valley_rom_CHIP_1, 8, 600 },
        { valley_rom_CHIP_2, 8, 600 },
        { valley_rom_BITCRUSH1, 8, 600 },
        { valley_rom_BITCRUSH2, 8, 600 },
        { valley_rom_VOICE_1, 8, 600 },
        { valley_rom_VOICE_2, 8, 600 },
        { valley_rom_VOICE_3, 8, 600 },
        { valley_rom_VOICE_4, 8, 600 },
        { valley_rom_VOICE_5, 8, 600 },
        { valley_rom_PWM, 64, 1024 },
        { valley_rom_BI_PULSE, 64, 1024 },
        { valley_rom_SAW_GAP1, 64, 1024 },
        { valley_rom_SAW_GAP2, 128, 1024 },
        { valley_rom_VIDEOGAME, 8, 600 }
    };

    if (index < 0) {
        index = 0;
    }
    else if (index >= kNumDexterWavetables) {
        index = kNumDexterWavetables - 1;
    }
    return kBanks[index];
}

const BankInfo& getTerrorformBank(int index) {
    static constexpr BankInfo kBanks[kNumTerrorformWavetables] = {
        { valley_rom_BASIC, 256, 1024 },
        { valley_rom_OPAL, 8, 4096 },
        { valley_rom_TEE_EKS, 8, 8192 },
        { valley_rom_SAW_PHASE, 256, 256 },
        { valley_rom_SAW_GAP1, 64, 1024 },
        { valley_rom_SAW_GAP2, 128, 1024 },
        { valley_rom_PWM, 64, 1024 },
        { valley_rom_BI_PULSE, 64, 1024 },
        { valley_rom_RESO_SAW, 8, 512 },
        { valley_rom_RESO_SQR, 8, 512 },
        { valley_rom_SINE_HARM, 16, 8192 },
        { valley_rom_AM_HARM, 64, 8192 },
        { valley_rom_SWEEPHARM, 124, 2048 },
        { valley_rom_XFADE, 8, 1024 },
        { valley_rom_CHIRP, 8, 512 },
        { valley_rom_ADD_SINE, 16, 8192 },
        { valley_rom_ADD_SAW, 16, 8192 },
        { valley_rom_ADD_SQR, 16, 8192 },
        { valley_rom_ADD_BANK1, 8, 8192 },
        { valley_rom_ADD_BANK2, 8, 1024 },
        { valley_rom_ADD_BANK3, 8, 1024 },
        { valley_rom_ADD_BANK4, 8, 1024 },
        { valley_rom_FOLD_SINE, 30, 1024 },
        { valley_rom_TWO_OP_RAND, 8, 1024 },
        { valley_rom_TWO_OPFM1, 128, 1024 },
        { valley_rom_TWO_OPFM2, 128, 1024 },
        { valley_rom_FM1, 128, 1024 },
        { valley_rom_FM2, 128, 1024 },
        { valley_rom_FM3, 128, 1024 },
        { valley_rom_FM4, 128, 1024 },
        { valley_rom_OBOE, 13, 600 },
        { valley_rom_ALTOSAX, 8, 600 },
        { valley_rom_REED, 8, 1024 },
        { valley_rom_CELLO_1, 8, 600 },
        { valley_rom_CELLO_2, 8, 600 },
        { valley_rom_VIOLIN, 14, 600 },
        { valley_rom_PIANO, 30, 600 },
        { valley_rom_EBASS, 8, 1024 },
        { valley_rom_PLUCK, 9, 600 },
        { valley_rom_THEREMIN, 8, 600 },
        { valley_rom_OVERTONE1, 8, 600 },
        { valley_rom_OVERTONE2, 8, 600 },
        { valley_rom_VOICE_1, 8, 600 },
        { valley_rom_VOICE_2, 8, 600 },
        { valley_rom_VOICE_3, 8, 600 },
        { valley_rom_VOICE_4, 8, 600 },
        { valley_rom_VOICE_5, 8, 600 },
        { valley_rom_VOICE_6, 8, 512 },
        { valley_rom_VOX_MACH, 8, 1024 },
        { valley_rom_SYMMETRY, 14, 600 },
        { valley_rom_CHIP_1, 8, 600 },
        { valley_rom_CHIP_2, 8, 600 },
        { valley_rom_BITCRUSH1, 8, 600 },
        { valley_rom_BITCRUSH2, 8, 600 },
        { valley_rom_VIDEOGAME, 8, 600 },
        { valley_rom_LINEAR, 8, 600 },
        { valley_rom_DISTORT, 8, 600 },
        { valley_rom_GRIT, 8, 1024 },
        { valley_rom_GMTRY_1, 64, 512 },
        { valley_rom_GMTRY_2, 8, 512 },
        { valley_rom_GMTRY_3, 8, 1024 },
        { valley_rom_PLAITS_1, 8, 512 },
        { valley_rom_PLAITS_2, 8, 512 },
        { valley_rom_PLAITS_3, 8, 512 }
    };

    if (index < 0) {
        index = 0;
    }
    else if (index >= kNumTerrorformWavetables) {
        index = kNumTerrorformWavetables - 1;
    }
    return kBanks[index];
}

} // namespace rom
} // namespace valley
