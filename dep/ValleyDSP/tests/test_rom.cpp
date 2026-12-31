#include <doctest.h>

#include <valley/rom/WavetableROM.hpp>
#include <valley/rom/DexterWavetableROM.hpp>
#include <valley/rom/TerrorformWavetableROM.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace {

struct RawRomEntry {
    const char* name;
    const float* data;
};

struct ExpectedBankEntry {
    const char* name;
    const float* data;
    std::int32_t numWaves;
    std::int32_t tableLength;
};

std::vector<std::uint8_t> readRomBinFile(const char* bankName) {
    std::string path = std::string(VALLEYDSP_ROM_DIR) + "/" + bankName + ".bin";
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    REQUIRE_MESSAGE(file.is_open(), "Failed to open ROM binary: " << path);

    const std::streampos endPos = file.tellg();
    REQUIRE(endPos > 0);
    const std::size_t fileSize = static_cast<std::size_t>(endPos);

    file.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> bytes(fileSize);
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(fileSize));
    REQUIRE(file.good());
    return bytes;
}

std::size_t getRomBinFileSize(const char* bankName) {
    std::string path = std::string(VALLEYDSP_ROM_DIR) + "/" + bankName + ".bin";
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    REQUIRE_MESSAGE(file.is_open(), "Failed to open ROM binary: " << path);

    const std::streampos endPos = file.tellg();
    REQUIRE(endPos > 0);
    return static_cast<std::size_t>(endPos);
}

} // namespace

TEST_CASE("All 64 wavetable ROM banks are 16-byte aligned and 0-ULP bit-exact with .bin files") {
    static_assert(valley::rom::kNumRomBanks == 64, "Expected 64 canonical ROM banks");

    using namespace valley::rom;
    const RawRomEntry kAllRomBanks[kNumRomBanks] = {
        { "ADD_BANK1", valley_rom_ADD_BANK1 },
        { "ADD_BANK2", valley_rom_ADD_BANK2 },
        { "ADD_BANK3", valley_rom_ADD_BANK3 },
        { "ADD_BANK4", valley_rom_ADD_BANK4 },
        { "ADD_SAW", valley_rom_ADD_SAW },
        { "ADD_SINE", valley_rom_ADD_SINE },
        { "ADD_SQR", valley_rom_ADD_SQR },
        { "ALTOSAX", valley_rom_ALTOSAX },
        { "AM_HARM", valley_rom_AM_HARM },
        { "BASIC", valley_rom_BASIC },
        { "BITCRUSH1", valley_rom_BITCRUSH1 },
        { "BITCRUSH2", valley_rom_BITCRUSH2 },
        { "BI_PULSE", valley_rom_BI_PULSE },
        { "CELLO_1", valley_rom_CELLO_1 },
        { "CELLO_2", valley_rom_CELLO_2 },
        { "CHIP_1", valley_rom_CHIP_1 },
        { "CHIP_2", valley_rom_CHIP_2 },
        { "CHIRP", valley_rom_CHIRP },
        { "DISTORT", valley_rom_DISTORT },
        { "EBASS", valley_rom_EBASS },
        { "FM1", valley_rom_FM1 },
        { "FM2", valley_rom_FM2 },
        { "FM3", valley_rom_FM3 },
        { "FM4", valley_rom_FM4 },
        { "FOLD_SINE", valley_rom_FOLD_SINE },
        { "GMTRY_1", valley_rom_GMTRY_1 },
        { "GMTRY_2", valley_rom_GMTRY_2 },
        { "GMTRY_3", valley_rom_GMTRY_3 },
        { "GRIT", valley_rom_GRIT },
        { "LINEAR", valley_rom_LINEAR },
        { "OBOE", valley_rom_OBOE },
        { "OPAL", valley_rom_OPAL },
        { "OVERTONE1", valley_rom_OVERTONE1 },
        { "OVERTONE2", valley_rom_OVERTONE2 },
        { "PIANO", valley_rom_PIANO },
        { "PLAITS_1", valley_rom_PLAITS_1 },
        { "PLAITS_2", valley_rom_PLAITS_2 },
        { "PLAITS_3", valley_rom_PLAITS_3 },
        { "PLUCK", valley_rom_PLUCK },
        { "PWM", valley_rom_PWM },
        { "REED", valley_rom_REED },
        { "RESO_SAW", valley_rom_RESO_SAW },
        { "RESO_SQR", valley_rom_RESO_SQR },
        { "SAW_GAP1", valley_rom_SAW_GAP1 },
        { "SAW_GAP2", valley_rom_SAW_GAP2 },
        { "SAW_PHASE", valley_rom_SAW_PHASE },
        { "SINE_HARM", valley_rom_SINE_HARM },
        { "SWEEPHARM", valley_rom_SWEEPHARM },
        { "SYMMETRY", valley_rom_SYMMETRY },
        { "TEE_EKS", valley_rom_TEE_EKS },
        { "THEREMIN", valley_rom_THEREMIN },
        { "TWO_OPFM1", valley_rom_TWO_OPFM1 },
        { "TWO_OPFM2", valley_rom_TWO_OPFM2 },
        { "TWO_OP_RAND", valley_rom_TWO_OP_RAND },
        { "VIDEOGAME", valley_rom_VIDEOGAME },
        { "VIOLIN", valley_rom_VIOLIN },
        { "VOICE_1", valley_rom_VOICE_1 },
        { "VOICE_2", valley_rom_VOICE_2 },
        { "VOICE_3", valley_rom_VOICE_3 },
        { "VOICE_4", valley_rom_VOICE_4 },
        { "VOICE_5", valley_rom_VOICE_5 },
        { "VOICE_6", valley_rom_VOICE_6 },
        { "VOX_MACH", valley_rom_VOX_MACH },
        { "XFADE", valley_rom_XFADE }
    };

    for (int i = 0; i < kNumRomBanks; ++i) {
        const RawRomEntry& entry = kAllRomBanks[i];
        CAPTURE(entry.name);

        REQUIRE(entry.data != nullptr);
        CHECK(reinterpret_cast<std::uintptr_t>(entry.data) % 16 == 0);

        const std::vector<std::uint8_t> rawBytes = readRomBinFile(entry.name);
        REQUIRE(rawBytes.size() % sizeof(float) == 0);
        CHECK(std::memcmp(rawBytes.data(), entry.data, rawBytes.size()) == 0);
    }
}

TEST_CASE("Dexter ROM registry preserves exact order, alignment, and bounds for all 35 banks") {
    static_assert(valley::rom::kNumDexterWavetables == 35, "Expected 35 Dexter wavetable banks");

    using namespace valley::rom;
    const ExpectedBankEntry kExpectedDexter[kNumDexterWavetables] = {
        { "OPAL", valley_rom_OPAL, 8, 4096 },
        { "BASIC", valley_rom_BASIC, 256, 1024 },
        { "TEE_EKS", valley_rom_TEE_EKS, 8, 8192 },
        { "SINE_HARM", valley_rom_SINE_HARM, 16, 8192 },
        { "ADD_SINE", valley_rom_ADD_SINE, 16, 8192 },
        { "AM_HARM", valley_rom_AM_HARM, 64, 8192 },
        { "SWEEPHARM", valley_rom_SWEEPHARM, 124, 2048 },
        { "ADD_SAW", valley_rom_ADD_SAW, 16, 8192 },
        { "ADD_SQR", valley_rom_ADD_SQR, 16, 8192 },
        { "ADD_BANK1", valley_rom_ADD_BANK1, 8, 8192 },
        { "OBOE", valley_rom_OBOE, 13, 600 },
        { "ALTOSAX", valley_rom_ALTOSAX, 8, 600 },
        { "CELLO_1", valley_rom_CELLO_1, 8, 600 },
        { "CELLO_2", valley_rom_CELLO_2, 8, 600 },
        { "VIOLIN", valley_rom_VIOLIN, 14, 600 },
        { "PIANO", valley_rom_PIANO, 30, 600 },
        { "THEREMIN", valley_rom_THEREMIN, 8, 600 },
        { "PLUCK", valley_rom_PLUCK, 9, 600 },
        { "OVERTONE1", valley_rom_OVERTONE1, 8, 600 },
        { "OVERTONE2", valley_rom_OVERTONE2, 8, 600 },
        { "SYMMETRY", valley_rom_SYMMETRY, 14, 600 },
        { "CHIP_1", valley_rom_CHIP_1, 8, 600 },
        { "CHIP_2", valley_rom_CHIP_2, 8, 600 },
        { "BITCRUSH1", valley_rom_BITCRUSH1, 8, 600 },
        { "BITCRUSH2", valley_rom_BITCRUSH2, 8, 600 },
        { "VOICE_1", valley_rom_VOICE_1, 8, 600 },
        { "VOICE_2", valley_rom_VOICE_2, 8, 600 },
        { "VOICE_3", valley_rom_VOICE_3, 8, 600 },
        { "VOICE_4", valley_rom_VOICE_4, 8, 600 },
        { "VOICE_5", valley_rom_VOICE_5, 8, 600 },
        { "PWM", valley_rom_PWM, 64, 1024 },
        { "BI_PULSE", valley_rom_BI_PULSE, 64, 1024 },
        { "SAW_GAP1", valley_rom_SAW_GAP1, 64, 1024 },
        { "SAW_GAP2", valley_rom_SAW_GAP2, 128, 1024 },
        { "VIDEOGAME", valley_rom_VIDEOGAME, 8, 600 }
    };

    for (int i = 0; i < kNumDexterWavetables; ++i) {
        const BankInfo& bank = getDexterBank(i);
        const ExpectedBankEntry& expected = kExpectedDexter[i];
        CAPTURE(i);
        CAPTURE(expected.name);

        CHECK(bank.data == expected.data);
        CHECK(bank.numWaves == expected.numWaves);
        CHECK(bank.tableLength == expected.tableLength);
        CHECK(reinterpret_cast<std::uintptr_t>(bank.data) % 16 == 0);
        REQUIRE(bank.numWaves > 0);
        REQUIRE(bank.tableLength > 0);

        const std::size_t fileSize = getRomBinFileSize(expected.name);
        const std::size_t requiredBytes =
            static_cast<std::size_t>(bank.numWaves) *
            static_cast<std::size_t>(bank.tableLength) *
            sizeof(float);
        CHECK(requiredBytes <= fileSize);
        CHECK(requiredBytes == fileSize);
    }

    CHECK(getDexterBank(-1).data == getDexterBank(0).data);
    CHECK(getDexterBank(kNumDexterWavetables).data == getDexterBank(kNumDexterWavetables - 1).data);
}

TEST_CASE("Terrorform ROM registry preserves exact order, alignment, and bounds for all 64 banks") {
    static_assert(valley::rom::kNumTerrorformWavetables == 64, "Expected 64 Terrorform wavetable banks");

    using namespace valley::rom;
    const ExpectedBankEntry kExpectedTerrorform[kNumTerrorformWavetables] = {
        { "BASIC", valley_rom_BASIC, 256, 1024 },
        { "OPAL", valley_rom_OPAL, 8, 4096 },
        { "TEE_EKS", valley_rom_TEE_EKS, 8, 8192 },
        { "SAW_PHASE", valley_rom_SAW_PHASE, 256, 256 },
        { "SAW_GAP1", valley_rom_SAW_GAP1, 64, 1024 },
        { "SAW_GAP2", valley_rom_SAW_GAP2, 128, 1024 },
        { "PWM", valley_rom_PWM, 64, 1024 },
        { "BI_PULSE", valley_rom_BI_PULSE, 64, 1024 },
        { "RESO_SAW", valley_rom_RESO_SAW, 8, 512 },
        { "RESO_SQR", valley_rom_RESO_SQR, 8, 512 },
        { "SINE_HARM", valley_rom_SINE_HARM, 16, 8192 },
        { "AM_HARM", valley_rom_AM_HARM, 64, 8192 },
        { "SWEEPHARM", valley_rom_SWEEPHARM, 124, 2048 },
        { "XFADE", valley_rom_XFADE, 8, 1024 },
        { "CHIRP", valley_rom_CHIRP, 8, 512 },
        { "ADD_SINE", valley_rom_ADD_SINE, 16, 8192 },
        { "ADD_SAW", valley_rom_ADD_SAW, 16, 8192 },
        { "ADD_SQR", valley_rom_ADD_SQR, 16, 8192 },
        { "ADD_BANK1", valley_rom_ADD_BANK1, 8, 8192 },
        { "ADD_BANK2", valley_rom_ADD_BANK2, 8, 1024 },
        { "ADD_BANK3", valley_rom_ADD_BANK3, 8, 1024 },
        { "ADD_BANK4", valley_rom_ADD_BANK4, 8, 1024 },
        { "FOLD_SINE", valley_rom_FOLD_SINE, 30, 1024 },
        { "TWO_OP_RAND", valley_rom_TWO_OP_RAND, 8, 1024 },
        { "TWO_OPFM1", valley_rom_TWO_OPFM1, 128, 1024 },
        { "TWO_OPFM2", valley_rom_TWO_OPFM2, 128, 1024 },
        { "FM1", valley_rom_FM1, 128, 1024 },
        { "FM2", valley_rom_FM2, 128, 1024 },
        { "FM3", valley_rom_FM3, 128, 1024 },
        { "FM4", valley_rom_FM4, 128, 1024 },
        { "OBOE", valley_rom_OBOE, 13, 600 },
        { "ALTOSAX", valley_rom_ALTOSAX, 8, 600 },
        { "REED", valley_rom_REED, 8, 1024 },
        { "CELLO_1", valley_rom_CELLO_1, 8, 600 },
        { "CELLO_2", valley_rom_CELLO_2, 8, 600 },
        { "VIOLIN", valley_rom_VIOLIN, 14, 600 },
        { "PIANO", valley_rom_PIANO, 30, 600 },
        { "EBASS", valley_rom_EBASS, 8, 1024 },
        { "PLUCK", valley_rom_PLUCK, 9, 600 },
        { "THEREMIN", valley_rom_THEREMIN, 8, 600 },
        { "OVERTONE1", valley_rom_OVERTONE1, 8, 600 },
        { "OVERTONE2", valley_rom_OVERTONE2, 8, 600 },
        { "VOICE_1", valley_rom_VOICE_1, 8, 600 },
        { "VOICE_2", valley_rom_VOICE_2, 8, 600 },
        { "VOICE_3", valley_rom_VOICE_3, 8, 600 },
        { "VOICE_4", valley_rom_VOICE_4, 8, 600 },
        { "VOICE_5", valley_rom_VOICE_5, 8, 600 },
        { "VOICE_6", valley_rom_VOICE_6, 8, 512 },
        { "VOX_MACH", valley_rom_VOX_MACH, 8, 1024 },
        { "SYMMETRY", valley_rom_SYMMETRY, 14, 600 },
        { "CHIP_1", valley_rom_CHIP_1, 8, 600 },
        { "CHIP_2", valley_rom_CHIP_2, 8, 600 },
        { "BITCRUSH1", valley_rom_BITCRUSH1, 8, 600 },
        { "BITCRUSH2", valley_rom_BITCRUSH2, 8, 600 },
        { "VIDEOGAME", valley_rom_VIDEOGAME, 8, 600 },
        { "LINEAR", valley_rom_LINEAR, 8, 600 },
        { "DISTORT", valley_rom_DISTORT, 8, 600 },
        { "GRIT", valley_rom_GRIT, 8, 1024 },
        { "GMTRY_1", valley_rom_GMTRY_1, 64, 512 },
        { "GMTRY_2", valley_rom_GMTRY_2, 8, 512 },
        { "GMTRY_3", valley_rom_GMTRY_3, 8, 1024 },
        { "PLAITS_1", valley_rom_PLAITS_1, 8, 512 },
        { "PLAITS_2", valley_rom_PLAITS_2, 8, 512 },
        { "PLAITS_3", valley_rom_PLAITS_3, 8, 512 }
    };

    for (int i = 0; i < kNumTerrorformWavetables; ++i) {
        const BankInfo& bank = getTerrorformBank(i);
        const ExpectedBankEntry& expected = kExpectedTerrorform[i];
        CAPTURE(i);
        CAPTURE(expected.name);

        CHECK(bank.data == expected.data);
        CHECK(bank.numWaves == expected.numWaves);
        CHECK(bank.tableLength == expected.tableLength);
        CHECK(reinterpret_cast<std::uintptr_t>(bank.data) % 16 == 0);
        REQUIRE(bank.numWaves > 0);
        REQUIRE(bank.tableLength > 0);

        const std::size_t fileSize = getRomBinFileSize(expected.name);
        const std::size_t requiredBytes =
            static_cast<std::size_t>(bank.numWaves) *
            static_cast<std::size_t>(bank.tableLength) *
            sizeof(float);
        CHECK(requiredBytes <= fileSize);
        CHECK(requiredBytes == fileSize);
    }

    CHECK(getTerrorformBank(-1).data == getTerrorformBank(0).data);
    CHECK(getTerrorformBank(kNumTerrorformWavetables).data == getTerrorformBank(kNumTerrorformWavetables - 1).data);
}
