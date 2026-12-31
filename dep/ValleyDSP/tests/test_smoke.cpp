#include <doctest.h>

#include <cstddef>
#include <cstdint>

TEST_CASE("ValleyDSP build harness smoke test") {
    static_assert(__cplusplus >= 201703L, "ValleyDSP requires C++17 or newer");
    static_assert(sizeof(float) == 4, "IEEE-754 32-bit float expected");
    static_assert(sizeof(std::int32_t) == 4, "32-bit signed integer expected");

    struct alignas(16) AlignedFourFloats {
        float v[4];
    };
    static_assert(alignof(AlignedFourFloats) == 16, "16-byte alignment required");
    static_assert(sizeof(AlignedFourFloats) == 16, "16-byte 4-lane size required");

    AlignedFourFloats data{{1.0f, 2.0f, 3.0f, 4.0f}};
    CHECK(reinterpret_cast<std::uintptr_t>(&data) % 16 == 0);
    CHECK(data.v[0] + data.v[3] == doctest::Approx(5.0f));

#ifdef VALLEY_SIMD_SCALAR
    CHECK(VALLEY_SIMD_SCALAR == 1);
#else
    CHECK(true);
#endif
}
