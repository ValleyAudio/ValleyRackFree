#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include <doctest.h>

namespace valley::test {

namespace detail {

inline bool isGenerateGoldenEnabled() {
    const char* env = std::getenv("VALLEY_GENERATE_GOLDEN");
    return env != nullptr && std::strcmp(env, "1") == 0;
}

inline void appendLe32(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>(v & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFFu));
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFFu));
}

inline uint32_t readLe32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

inline uint32_t floatToBits(float v) {
    static_assert(sizeof(float) == sizeof(uint32_t), "IEEE-754 float32 required");
    uint32_t bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    return bits;
}

inline float bitsToFloat(uint32_t bits) {
    static_assert(sizeof(float) == sizeof(uint32_t), "IEEE-754 float32 required");
    float v = 0.0f;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

inline std::string formatHex32(uint32_t bits) {
    std::ostringstream oss;
    oss << "0x" << std::hex << std::setw(8) << std::setfill('0') << bits;
    return oss.str();
}

} // namespace detail

inline bool writeGolden(const std::string& path, const std::vector<float>& data) {
    for (float v : data) {
        if (!std::isfinite(v)) {
            return false;
        }
    }

    std::vector<uint8_t> bytes;
    bytes.reserve(data.size() * sizeof(uint32_t));
    for (float v : data) {
        detail::appendLe32(bytes, detail::floatToBits(v));
    }

    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        return false;
    }
    if (!bytes.empty()) {
        ofs.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
    }
    return ofs.good();
}

inline bool writeGolden(const std::string& path, const std::vector<int32_t>& data) {
    std::vector<uint8_t> bytes;
    bytes.reserve(data.size() * sizeof(uint32_t));
    for (int32_t v : data) {
        detail::appendLe32(bytes, static_cast<uint32_t>(v));
    }

    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        return false;
    }
    if (!bytes.empty()) {
        ofs.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
    }
    return ofs.good();
}

inline bool readGolden(const std::string& path, std::vector<float>& out) {
    out.clear();
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        return false;
    }
    const std::streampos endPos = ifs.tellg();
    if (endPos < 0) {
        return false;
    }
    const size_t byteCount = static_cast<size_t>(endPos);
    if (byteCount % sizeof(uint32_t) != 0) {
        return false;
    }

    std::vector<uint8_t> bytes(byteCount);
    ifs.seekg(0, std::ios::beg);
    if (byteCount > 0) {
        ifs.read(reinterpret_cast<char*>(bytes.data()),
                 static_cast<std::streamsize>(byteCount));
        if (!ifs.good()) {
            return false;
        }
    }

    const size_t count = byteCount / sizeof(uint32_t);
    out.resize(count);
    for (size_t i = 0; i < count; ++i) {
        out[i] = detail::bitsToFloat(detail::readLe32(&bytes[i * sizeof(uint32_t)]));
    }
    return true;
}

inline bool readGolden(const std::string& path, std::vector<int32_t>& out) {
    out.clear();
    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs.is_open()) {
        return false;
    }
    const std::streampos endPos = ifs.tellg();
    if (endPos < 0) {
        return false;
    }
    const size_t byteCount = static_cast<size_t>(endPos);
    if (byteCount % sizeof(uint32_t) != 0) {
        return false;
    }

    std::vector<uint8_t> bytes(byteCount);
    ifs.seekg(0, std::ios::beg);
    if (byteCount > 0) {
        ifs.read(reinterpret_cast<char*>(bytes.data()),
                 static_cast<std::streamsize>(byteCount));
        if (!ifs.good()) {
            return false;
        }
    }

    const size_t count = byteCount / sizeof(uint32_t);
    out.resize(count);
    for (size_t i = 0; i < count; ++i) {
        out[i] = static_cast<int32_t>(detail::readLe32(&bytes[i * sizeof(uint32_t)]));
    }
    return true;
}

inline void checkGolden(const std::string& path,
                        const std::vector<float>& actual,
                        float maxAbsError = 0.0f) {
    REQUIRE_MESSAGE(!actual.empty(), "Golden actual vector is empty for: " << path);

    for (size_t i = 0; i < actual.size(); ++i) {
        if (!std::isfinite(actual[i])) {
            std::ostringstream oss;
            oss << "Non-finite actual value in golden check [" << path
                << "] at index " << i << ": " << actual[i]
                << " (" << detail::formatHex32(detail::floatToBits(actual[i])) << ")";
            FAIL(oss.str());
            return;
        }
    }

    if (detail::isGenerateGoldenEnabled()) {
        const bool wrote = writeGolden(path, actual);
        REQUIRE_MESSAGE(wrote, "Failed to write golden fixture: " << path);

        std::vector<float> roundTrip;
        const bool readBack = readGolden(path, roundTrip);
        REQUIRE_MESSAGE(readBack, "Failed to read back written golden fixture: " << path);
        REQUIRE_MESSAGE(roundTrip.size() == actual.size(),
                        "Round-trip size mismatch for: " << path);
        for (size_t i = 0; i < actual.size(); ++i) {
            REQUIRE_MESSAGE(detail::floatToBits(roundTrip[i]) == detail::floatToBits(actual[i]),
                            "Round-trip bit mismatch at index " << i << " for: " << path);
        }
        return;
    }

    std::vector<float> expected;
    const bool loaded = readGolden(path, expected);
    REQUIRE_MESSAGE(loaded,
                    "Failed to read golden fixture (run with VALLEY_GENERATE_GOLDEN=1 to generate): "
                        << path);

    REQUIRE_MESSAGE(expected.size() == actual.size(),
                    "Golden length mismatch for [" << path << "]: expected "
                        << expected.size() << " samples, got " << actual.size());

    size_t numFailures = 0;
    size_t firstFailIdx = 0;
    float firstExpected = 0.0f;
    float firstActual = 0.0f;
    double firstAbsErr = 0.0;
    double maxObservedAbsErr = 0.0;
    size_t maxErrIdx = 0;

    for (size_t i = 0; i < actual.size(); ++i) {
        if (!std::isfinite(expected[i])) {
            std::ostringstream oss;
            oss << "Non-finite expected value in golden fixture [" << path
                << "] at index " << i << ": " << expected[i]
                << " (" << detail::formatHex32(detail::floatToBits(expected[i])) << ")";
            FAIL(oss.str());
            return;
        }

        const double absErr = std::fabs(static_cast<double>(actual[i]) -
                                        static_cast<double>(expected[i]));
        if (absErr > maxObservedAbsErr) {
            maxObservedAbsErr = absErr;
            maxErrIdx = i;
        }

        bool failed = false;
        if (maxAbsError == 0.0f) {
            failed = detail::floatToBits(actual[i]) != detail::floatToBits(expected[i]);
        } else {
            failed = absErr > static_cast<double>(maxAbsError);
        }

        if (failed) {
            if (numFailures == 0) {
                firstFailIdx = i;
                firstExpected = expected[i];
                firstActual = actual[i];
                firstAbsErr = absErr;
            }
            ++numFailures;
        }
    }

    if (numFailures > 0) {
        std::ostringstream oss;
        oss << std::setprecision(9)
            << "Golden mismatch in [" << path << "]: "
            << numFailures << "/" << actual.size() << " samples exceeded tolerance ("
            << maxAbsError << "). "
            << "First failure at index " << firstFailIdx
            << ": expected=" << firstExpected
            << " (" << detail::formatHex32(detail::floatToBits(firstExpected)) << ")"
            << ", actual=" << firstActual
            << " (" << detail::formatHex32(detail::floatToBits(firstActual)) << ")"
            << ", absErr=" << firstAbsErr
            << ". Max absErr=" << maxObservedAbsErr << " at index " << maxErrIdx << ".";
        FAIL_CHECK(oss.str());
    } else {
        CHECK(numFailures == 0);
    }
}

inline void checkGolden(const std::string& path,
                        const std::vector<int32_t>& actual) {
    REQUIRE_MESSAGE(!actual.empty(), "Golden actual vector is empty for: " << path);

    if (detail::isGenerateGoldenEnabled()) {
        const bool wrote = writeGolden(path, actual);
        REQUIRE_MESSAGE(wrote, "Failed to write golden fixture: " << path);

        std::vector<int32_t> roundTrip;
        const bool readBack = readGolden(path, roundTrip);
        REQUIRE_MESSAGE(readBack, "Failed to read back written golden fixture: " << path);
        REQUIRE_MESSAGE(roundTrip == actual, "Round-trip mismatch for: " << path);
        return;
    }

    std::vector<int32_t> expected;
    const bool loaded = readGolden(path, expected);
    REQUIRE_MESSAGE(loaded,
                    "Failed to read golden fixture (run with VALLEY_GENERATE_GOLDEN=1 to generate): "
                        << path);

    REQUIRE_MESSAGE(expected.size() == actual.size(),
                    "Golden length mismatch for [" << path << "]: expected "
                        << expected.size() << " samples, got " << actual.size());

    size_t numFailures = 0;
    size_t firstFailIdx = 0;
    int32_t firstExpected = 0;
    int32_t firstActual = 0;
    int64_t maxAbsErr = 0;
    size_t maxErrIdx = 0;

    for (size_t i = 0; i < actual.size(); ++i) {
        const int64_t diff = static_cast<int64_t>(actual[i]) - static_cast<int64_t>(expected[i]);
        const int64_t absErr = diff < 0 ? -diff : diff;
        if (absErr > maxAbsErr) {
            maxAbsErr = absErr;
            maxErrIdx = i;
        }
        if (actual[i] != expected[i]) {
            if (numFailures == 0) {
                firstFailIdx = i;
                firstExpected = expected[i];
                firstActual = actual[i];
            }
            ++numFailures;
        }
    }

    if (numFailures > 0) {
        std::ostringstream oss;
        oss << "Golden int32 mismatch in [" << path << "]: "
            << numFailures << "/" << actual.size() << " elements differed. "
            << "First failure at index " << firstFailIdx
            << ": expected=" << firstExpected
            << ", actual=" << firstActual
            << ". Max absErr=" << maxAbsErr << " at index " << maxErrIdx << ".";
        FAIL_CHECK(oss.str());
    } else {
        CHECK(numFailures == 0);
    }
}

} // namespace valley::test
