#include <doctest.h>

#include <valley/simd/Simd.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

namespace {

using valley::simd::Float4;
using valley::simd::Int4;
using valley::simd::Mask4;

std::uint32_t floatToBits(float f) noexcept {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}

float bitsToFloat(std::uint32_t bits) noexcept {
    float f = 0.0f;
    std::memcpy(&f, &bits, sizeof(f));
    return f;
}

std::array<float, 4> unpackFloat(Float4 v) noexcept {
    std::array<float, 4> out{};
    v.storeu(out.data());
    return out;
}

std::array<std::uint32_t, 4> unpackFloatBits(Float4 v) noexcept {
    const auto lanes = unpackFloat(v);
    return {
        floatToBits(lanes[0]),
        floatToBits(lanes[1]),
        floatToBits(lanes[2]),
        floatToBits(lanes[3])
    };
}

std::array<std::int32_t, 4> unpackInt(Int4 v) noexcept {
    std::array<std::int32_t, 4> out{};
    v.storeu(out.data());
    return out;
}

std::array<std::uint32_t, 4> unpackMaskBits(Mask4 m) noexcept {
    const Int4 asInt = valley::simd::bitcastToInt(
        m & valley::simd::bitcastToFloat(Int4(-1)));
    const auto lanes = unpackInt(asInt);
    std::array<std::uint32_t, 4> bits{};
    std::memcpy(bits.data(), lanes.data(), sizeof(bits));
    return bits;
}

void checkFloatBitsExact(Float4 actual, float e0, float e1, float e2, float e3) {
    const auto got = unpackFloatBits(actual);
    CHECK(got[0] == floatToBits(e0));
    CHECK(got[1] == floatToBits(e1));
    CHECK(got[2] == floatToBits(e2));
    CHECK(got[3] == floatToBits(e3));
}

void checkRawBitsExact(Float4 actual,
                       std::uint32_t b0,
                       std::uint32_t b1,
                       std::uint32_t b2,
                       std::uint32_t b3) {
    const auto got = unpackFloatBits(actual);
    CHECK(got[0] == b0);
    CHECK(got[1] == b1);
    CHECK(got[2] == b2);
    CHECK(got[3] == b3);
}

void checkIntExact(Int4 actual,
                   std::int32_t e0,
                   std::int32_t e1,
                   std::int32_t e2,
                   std::int32_t e3) {
    const auto got = unpackInt(actual);
    CHECK(got[0] == e0);
    CHECK(got[1] == e1);
    CHECK(got[2] == e2);
    CHECK(got[3] == e3);
}

void checkMaskExact(Mask4 actual, bool b0, bool b1, bool b2, bool b3) {
    const auto got = unpackMaskBits(actual);
    CHECK(got[0] == (b0 ? 0xFFFFFFFFu : 0x00000000u));
    CHECK(got[1] == (b1 ? 0xFFFFFFFFu : 0x00000000u));
    CHECK(got[2] == (b2 ? 0xFFFFFFFFu : 0x00000000u));
    CHECK(got[3] == (b3 ? 0xFFFFFFFFu : 0x00000000u));
}

} // namespace

TEST_CASE("valley::simd type layout, size, and 16-byte alignment invariants") {
    static_assert(sizeof(Float4) == 16 && alignof(Float4) == 16,
                  "Float4 must have sizeof == 16 and alignof == 16");
    static_assert(sizeof(Int4) == 16 && alignof(Int4) == 16,
                  "Int4 must have sizeof == 16 and alignof == 16");
    static_assert(sizeof(Mask4) == 16 && alignof(Mask4) == 16,
                  "Mask4 must have sizeof == 16 and alignof == 16");
    static_assert(std::is_trivially_copyable_v<Float4>);
    static_assert(std::is_trivially_copyable_v<Int4>);
    static_assert(std::is_trivially_copyable_v<Mask4>);

    char padA = 1;
    Float4 f = Float4::zero();
    char padB = 2;
    Int4 i = Int4::zero();
    char padC = 3;
    Mask4 m = Mask4::zero();
    CHECK(padA + padB + padC == 6);

    CHECK(reinterpret_cast<std::uintptr_t>(&f) % 16 == 0);
    CHECK(reinterpret_cast<std::uintptr_t>(&i) % 16 == 0);
    CHECK(reinterpret_cast<std::uintptr_t>(&m) % 16 == 0);

    Float4 fArr[3] = {Float4(1.0f), Float4(2.0f), Float4(3.0f)};
    Int4 iArr[3] = {Int4(1), Int4(2), Int4(3)};
    Mask4 mArr[3] = {Mask4::zero(), Mask4::allTrue(), Mask4(true, false, true, false)};
    for (int k = 0; k < 3; ++k) {
        CHECK(reinterpret_cast<std::uintptr_t>(&fArr[k]) % 16 == 0);
        CHECK(reinterpret_cast<std::uintptr_t>(&iArr[k]) % 16 == 0);
        CHECK(reinterpret_cast<std::uintptr_t>(&mArr[k]) % 16 == 0);
    }
}

TEST_CASE("valley::simd construction, forward lane ordering, aligned and unaligned load/store") {
    // Float4 zero, broadcast, and distinct non-symmetric forward lane order
    checkFloatBitsExact(Float4::zero(), 0.0f, 0.0f, 0.0f, 0.0f);
    checkFloatBitsExact(Float4(-2.75f), -2.75f, -2.75f, -2.75f, -2.75f);

    const Float4 fLanes(-3.25f, 0.125f, 7.5f, -42.875f);
    checkFloatBitsExact(fLanes, -3.25f, 0.125f, 7.5f, -42.875f);

    // Float4 aligned load & store
    alignas(16) const float fAlignedIn[4] = {10.5f, -20.25f, 30.75f, -40.125f};
    alignas(16) float fAlignedOut[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    const Float4 fLoadedAligned = Float4::load(fAlignedIn);
    checkFloatBitsExact(fLoadedAligned, 10.5f, -20.25f, 30.75f, -40.125f);
    fLoadedAligned.store(fAlignedOut);
    for (int k = 0; k < 4; ++k) {
        CHECK(floatToBits(fAlignedOut[k]) == floatToBits(fAlignedIn[k]));
    }

    // Float4 unaligned loadu & storeu at offsets +1, +2, +3 floats (+4, +8, +12 bytes)
    alignas(16) const float fUnalignedSrc[8] = {
        -1.5f, 2.25f, -3.75f, 4.125f, -5.5f, 6.875f, -7.25f, 8.5f
    };
    for (int offset = 1; offset <= 3; ++offset) {
        CAPTURE(offset);
        CHECK(reinterpret_cast<std::uintptr_t>(fUnalignedSrc + offset) % 16 != 0);
        const Float4 fu = Float4::loadu(fUnalignedSrc + offset);
        checkFloatBitsExact(
            fu,
            fUnalignedSrc[offset + 0],
            fUnalignedSrc[offset + 1],
            fUnalignedSrc[offset + 2],
            fUnalignedSrc[offset + 3]);

        alignas(16) float fUnalignedDst[8] = {99.f, 99.f, 99.f, 99.f, 99.f, 99.f, 99.f, 99.f};
        CHECK(reinterpret_cast<std::uintptr_t>(fUnalignedDst + offset) % 16 != 0);
        fu.storeu(fUnalignedDst + offset);
        for (int k = 0; k < 4; ++k) {
            CHECK(floatToBits(fUnalignedDst[offset + k]) == floatToBits(fUnalignedSrc[offset + k]));
        }
        CHECK(fUnalignedDst[0] == 99.f);
        CHECK(fUnalignedDst[7] == 99.f);
    }

    // Int4 zero, broadcast, and distinct non-symmetric forward lane order
    checkIntExact(Int4::zero(), 0, 0, 0, 0);
    checkIntExact(Int4(-123456789), -123456789, -123456789, -123456789, -123456789);

    const Int4 iLanes(
        std::numeric_limits<std::int32_t>::min(),
        -42,
        1337,
        std::numeric_limits<std::int32_t>::max());
    checkIntExact(
        iLanes,
        std::numeric_limits<std::int32_t>::min(),
        -42,
        1337,
        std::numeric_limits<std::int32_t>::max());

    // Int4 aligned load & store
    alignas(16) const std::int32_t iAlignedIn[4] = {-9001, 2048, -33, 777777};
    alignas(16) std::int32_t iAlignedOut[4] = {0, 0, 0, 0};
    const Int4 iLoadedAligned = Int4::load(iAlignedIn);
    checkIntExact(iLoadedAligned, -9001, 2048, -33, 777777);
    iLoadedAligned.store(iAlignedOut);
    for (int k = 0; k < 4; ++k) {
        CHECK(iAlignedOut[k] == iAlignedIn[k]);
    }

    // Int4 unaligned loadu & storeu at offsets +1, +2, +3 ints (+4, +8, +12 bytes)
    alignas(16) const std::int32_t iUnalignedSrc[8] = {
        11, -22, 333, -4444, 55555, -666666, 7777777, -88888888
    };
    for (int offset = 1; offset <= 3; ++offset) {
        CAPTURE(offset);
        CHECK(reinterpret_cast<std::uintptr_t>(iUnalignedSrc + offset) % 16 != 0);
        const Int4 iu = Int4::loadu(iUnalignedSrc + offset);
        checkIntExact(
            iu,
            iUnalignedSrc[offset + 0],
            iUnalignedSrc[offset + 1],
            iUnalignedSrc[offset + 2],
            iUnalignedSrc[offset + 3]);

        alignas(16) std::int32_t iUnalignedDst[8] = {77, 77, 77, 77, 77, 77, 77, 77};
        CHECK(reinterpret_cast<std::uintptr_t>(iUnalignedDst + offset) % 16 != 0);
        iu.storeu(iUnalignedDst + offset);
        for (int k = 0; k < 4; ++k) {
            CHECK(iUnalignedDst[offset + k] == iUnalignedSrc[offset + k]);
        }
        CHECK(iUnalignedDst[0] == 77);
        CHECK(iUnalignedDst[7] == 77);
    }

    // Mask4 zero, allTrue, and all 16 forward-order boolean combinations
    checkMaskExact(Mask4::zero(), false, false, false, false);
    checkMaskExact(Mask4::allTrue(), true, true, true, true);
    for (int pattern = 0; pattern < 16; ++pattern) {
        const bool b0 = (pattern & 1) != 0;
        const bool b1 = (pattern & 2) != 0;
        const bool b2 = (pattern & 4) != 0;
        const bool b3 = (pattern & 8) != 0;
        checkMaskExact(Mask4(b0, b1, b2, b3), b0, b1, b2, b3);
    }
}

TEST_CASE("valley::simd Float4 arithmetic, scalar overloads, min, max, clamp, and abs") {
    using valley::simd::abs;
    using valley::simd::clamp;
    using valley::simd::max;
    using valley::simd::min;

    const Float4 a(1.5f, -4.0f, 9.25f, -16.5f);
    const Float4 b(0.5f, 2.0f, -0.25f, -3.0f);

    checkFloatBitsExact(a + b, 2.0f, -2.0f, 9.0f, -19.5f);
    checkFloatBitsExact(a - b, 1.0f, -6.0f, 9.5f, -13.5f);
    checkFloatBitsExact(a * b, 0.75f, -8.0f, -2.3125f, 49.5f);
    checkFloatBitsExact(a / b, 3.0f, -2.0f, -37.0f, 5.5f);
    checkFloatBitsExact(-a, -1.5f, 4.0f, -9.25f, 16.5f);

    // Scalar overloads on both sides
    checkFloatBitsExact(a + 2.5f, 4.0f, -1.5f, 11.75f, -14.0f);
    checkFloatBitsExact(2.5f + a, 4.0f, -1.5f, 11.75f, -14.0f);
    checkFloatBitsExact(a - 0.5f, 1.0f, -4.5f, 8.75f, -17.0f);
    checkFloatBitsExact(10.0f - a, 8.5f, 14.0f, 0.75f, 26.5f);
    checkFloatBitsExact(a * 2.0f, 3.0f, -8.0f, 18.5f, -33.0f);
    checkFloatBitsExact(2.0f * a, 3.0f, -8.0f, 18.5f, -33.0f);
    checkFloatBitsExact(a / 2.0f, 0.75f, -2.0f, 4.625f, -8.25f);
    checkFloatBitsExact(33.0f / Float4(3.0f, -6.0f, 11.0f, -33.0f), 11.0f, -5.5f, 3.0f, -1.0f);

    // Compound assignments (vector and scalar)
    Float4 acc = a;
    acc += b;
    checkFloatBitsExact(acc, 2.0f, -2.0f, 9.0f, -19.5f);
    acc -= Float4(1.0f, -3.0f, 4.0f, -9.5f);
    checkFloatBitsExact(acc, 1.0f, 1.0f, 5.0f, -10.0f);
    acc *= Float4(2.0f, -3.0f, 0.5f, -0.25f);
    checkFloatBitsExact(acc, 2.0f, -3.0f, 2.5f, 2.5f);
    acc /= Float4(4.0f, 1.5f, 0.5f, -2.5f);
    checkFloatBitsExact(acc, 0.5f, -2.0f, 5.0f, -1.0f);

    acc += 1.5f;
    checkFloatBitsExact(acc, 2.0f, -0.5f, 6.5f, 0.5f);
    acc -= 0.5f;
    checkFloatBitsExact(acc, 1.5f, -1.0f, 6.0f, 0.0f);
    acc *= 2.0f;
    checkFloatBitsExact(acc, 3.0f, -2.0f, 12.0f, 0.0f);
    acc /= 4.0f;
    checkFloatBitsExact(acc, 0.75f, -0.5f, 3.0f, 0.0f);

    // min, max, clamp, abs across distinct lanes
    const Float4 x(-5.5f, -0.25f, 0.75f, 12.0f);
    const Float4 y(-2.0f, -1.5f, 0.75f, 4.25f);
    checkFloatBitsExact(min(x, y), -5.5f, -1.5f, 0.75f, 4.25f);
    checkFloatBitsExact(max(x, y), -2.0f, -0.25f, 0.75f, 12.0f);

    const Float4 lo(-1.0f, -1.0f, 0.0f, -10.0f);
    const Float4 hi(1.0f, 0.5f, 0.5f, 10.0f);
    checkFloatBitsExact(clamp(Float4(-3.5f, -1.0f, 0.25f, 25.0f), lo, hi),
                        -1.0f, -1.0f, 0.25f, 10.0f);
    checkFloatBitsExact(clamp(x, -1.0f, 1.0f), -1.0f, -0.25f, 0.75f, 1.0f);

    checkFloatBitsExact(abs(Float4(-3.5f, 0.25f, -100.125f, 42.0f)),
                        3.5f, 0.25f, 100.125f, 42.0f);
}

TEST_CASE("valley::simd Int4 arithmetic, overflow wrap, min, max, clamp, and compile-time shifts") {
    using valley::simd::clamp;
    using valley::simd::max;
    using valley::simd::min;
    using valley::simd::shiftLeft;
    using valley::simd::shiftRightLogical;

    const Int4 a(10, -25, 1000, -50000);
    const Int4 b(3, 40, -250, -10000);

    checkIntExact(a + b, 13, 15, 750, -60000);
    checkIntExact(a - b, 7, -65, 1250, -40000);

    Int4 acc = a;
    acc += b;
    checkIntExact(acc, 13, 15, 750, -60000);
    acc -= Int4(3, 20, -250, -60000);
    checkIntExact(acc, 10, -5, 1000, 0);

    // Two's-complement wraparound parity (must not trigger UBSan in Scalar!)
    const std::int32_t iMin = std::numeric_limits<std::int32_t>::min();
    const std::int32_t iMax = std::numeric_limits<std::int32_t>::max();
    checkIntExact(Int4(iMax, -1, 0, iMin) + Int4(1, 1, -1, iMin),
                  iMin, 0, -1, 0);
    checkIntExact(Int4(iMin, 0, -1, iMax) - Int4(1, 1, -1, -1),
                  iMax, -1, 0, iMin);

    // Signed Int4 min / max / clamp (tests pure SSE2 _mm_cmplt_epi32/_mm_cmpgt_epi32 + select)
    const Int4 p(iMin, -10, 0, iMax);
    const Int4 q(-1, -20, 0, 100);
    checkIntExact(min(p, q), iMin, -20, 0, 100);
    checkIntExact(max(p, q), -1, -10, 0, iMax);
    checkIntExact(clamp(Int4(iMin, -5, 42, iMax), Int4(-10, -10, 0, -100), Int4(10, 10, 30, 500)),
                  -10, -5, 30, 500);

    // Compile-time shifts: N = 0, 1, 8, 23 (IEEE-754 exponent shift), 31 (sign-bit shift)
    const Int4 sIn(
        0x0000007F,
        static_cast<std::int32_t>(0x80000001u),
        -1,
        0x12345678);

    checkIntExact(shiftLeft<0>(sIn),
                  0x0000007F,
                  static_cast<std::int32_t>(0x80000001u),
                  -1,
                  0x12345678);
    checkIntExact(shiftLeft<1>(sIn),
                  0x000000FE,
                  0x00000002,
                  static_cast<std::int32_t>(0xFFFFFFFEu),
                  0x2468ACF0);
    checkIntExact(shiftLeft<8>(sIn),
                  0x00007F00,
                  0x00000100,
                  static_cast<std::int32_t>(0xFFFFFF00u),
                  0x34567800);
    checkIntExact(shiftLeft<23>(Int4(0, 127, 128, 255)),
                  0x00000000,
                  0x3F800000,
                  0x40000000,
                  0x7F800000);
    checkIntExact(shiftLeft<31>(Int4(0, 1, 2, 3)),
                  0,
                  static_cast<std::int32_t>(0x80000000u),
                  0,
                  static_cast<std::int32_t>(0x80000000u));

    checkIntExact(shiftRightLogical<0>(sIn),
                  0x0000007F,
                  static_cast<std::int32_t>(0x80000001u),
                  -1,
                  0x12345678);
    checkIntExact(shiftRightLogical<1>(sIn),
                  0x0000003F,
                  0x40000000,
                  0x7FFFFFFF,
                  0x091A2B3C);
    checkIntExact(shiftRightLogical<8>(sIn),
                  0x00000000,
                  0x00800000,
                  0x00FFFFFF,
                  0x00123456);
    checkIntExact(shiftRightLogical<23>(Int4(
                      0x3F800000,
                      static_cast<std::int32_t>(0xBF800000u),
                      0x40490FDB,
                      -1)),
                  0x0000007F,
                  0x0000017F,
                  0x00000080,
                  0x000001FF);
    checkIntExact(shiftRightLogical<31>(sIn), 0, 1, 1, 0);
}

TEST_CASE("valley::simd Float4 and Int4 comparisons return exact 0xFFFFFFFF / 0x00000000 masks") {
    const Float4 fa(-2.5f, 1.25f, 4.0f, -10.0f);
    const Float4 fb(-1.0f, 1.25f, 2.0f, -20.0f);

    checkMaskExact(fa == fb, false, true, false, false);
    checkMaskExact(fa != fb, true, false, true, true);
    checkMaskExact(fa < fb, true, false, false, false);
    checkMaskExact(fa <= fb, true, true, false, false);
    checkMaskExact(fa > fb, false, false, true, true);
    checkMaskExact(fa >= fb, false, true, true, true);

    const std::int32_t iMin = std::numeric_limits<std::int32_t>::min();
    const std::int32_t iMax = std::numeric_limits<std::int32_t>::max();
    const Int4 ia(iMin, -5, 42, iMax);
    const Int4 ib(-1, -5, 10, 0);

    checkMaskExact(ia == ib, false, true, false, false);
    checkMaskExact(ia < ib, true, false, false, false);
    checkMaskExact(ia > ib, false, false, true, true);
}

TEST_CASE("valley::simd select, bitwise ops, VecAmalgam IEEE-754 interleaving, andNot, and bitcasts") {
    using valley::simd::andNot;
    using valley::simd::bitcastToFloat;
    using valley::simd::bitcastToInt;
    using valley::simd::bitcastToMask;
    using valley::simd::select;

    const Float4 fT(10.0f, -20.0f, 30.5f, -40.25f);
    const Float4 fF(-1.0f, 2.0f, -3.5f, 4.25f);
    const Int4 iT(100, -200, 300, -400);
    const Int4 iF(-11, 22, -33, 44);

    const Mask4 mTFTF(true, false, true, false);
    const Mask4 mFTFT(false, true, false, true);
    const Mask4 mAllT = Mask4::allTrue();
    const Mask4 mAllF = Mask4::zero();

    checkFloatBitsExact(select(mTFTF, fT, fF), 10.0f, 2.0f, 30.5f, 4.25f);
    checkFloatBitsExact(select(mFTFT, fT, fF), -1.0f, -20.0f, -3.5f, -40.25f);
    checkFloatBitsExact(select(mAllT, fT, fF), 10.0f, -20.0f, 30.5f, -40.25f);
    checkFloatBitsExact(select(mAllF, fT, fF), -1.0f, 2.0f, -3.5f, 4.25f);

    checkIntExact(select(mTFTF, iT, iF), 100, 22, 300, 44);
    checkIntExact(select(mFTFT, iT, iF), -11, -200, -33, -400);
    checkIntExact(select(mAllT, iT, iF), 100, -200, 300, -400);
    checkIntExact(select(mAllF, iT, iF), -11, 22, -33, 44);

    // Mask4 bitwise: ~, &, |, ^
    const Mask4 mA(true, true, false, false);
    const Mask4 mB(true, false, true, false);
    checkMaskExact(~mA, false, false, true, true);
    checkMaskExact(mA & mB, true, false, false, false);
    checkMaskExact(mA | mB, true, true, true, false);
    checkMaskExact(mA ^ mB, false, true, true, false);

    // Int4 bitwise: ~, &, |, ^
    const Int4 bitsA(
        0x12345678,
        static_cast<std::int32_t>(0xF0F0F0F0u),
        0x55555555,
        static_cast<std::int32_t>(0xAAAAAAAAu));
    const Int4 bitsB(
        static_cast<std::int32_t>(0xFFFF0000u),
        0x0F0F0F0F,
        static_cast<std::int32_t>(0xAAAAAAAAu),
        static_cast<std::int32_t>(0xFFFFFFFFu));

    checkIntExact(~bitsA,
                  static_cast<std::int32_t>(0xEDCBA987u),
                  0x0F0F0F0F,
                  static_cast<std::int32_t>(0xAAAAAAAAu),
                  0x55555555);
    checkIntExact(bitsA & bitsB,
                  0x12340000,
                  0x00000000,
                  0x00000000,
                  static_cast<std::int32_t>(0xAAAAAAAAu));
    checkIntExact(bitsA | bitsB,
                  static_cast<std::int32_t>(0xFFFF5678u),
                  static_cast<std::int32_t>(0xFFFFFFFFu),
                  static_cast<std::int32_t>(0xFFFFFFFFu),
                  static_cast<std::int32_t>(0xFFFFFFFFu));
    checkIntExact(bitsA ^ bitsB,
                  static_cast<std::int32_t>(0xEDCB5678u),
                  static_cast<std::int32_t>(0xFFFFFFFFu),
                  static_cast<std::int32_t>(0xFFFFFFFFu),
                  0x55555555);

    // Bitcasts (Float4 <-> Int4 -> Mask4) including raw 0xFFFFFFFF NaN mask pattern
    const Float4 rawF = bitcastToFloat(bitsA);
    checkIntExact(bitcastToInt(rawF),
                  0x12345678,
                  static_cast<std::int32_t>(0xF0F0F0F0u),
                  0x55555555,
                  static_cast<std::int32_t>(0xAAAAAAAAu));

    // VecAmalgam::bitInterleaveFloat exact IEEE-754 0x55555555 / 0xAAAAAAAA pattern
    const Float4 sigX(-0.85f, 0.12345f, 0.98765f, -0.33333f);
    const Float4 sigY(0.42f, -0.77777f, -0.0625f, 0.65432f);
    const Float4 mask55 = bitcastToFloat(Int4(0x55555555));
    const Float4 maskAA = bitcastToFloat(Int4(static_cast<std::int32_t>(0xAAAAAAAAu)));
    const Float4 interleaved = (sigX & mask55) | (sigY & maskAA);

    const auto xBits = unpackFloatBits(sigX);
    const auto yBits = unpackFloatBits(sigY);
    checkRawBitsExact(
        interleaved,
        (xBits[0] & 0x55555555u) | (yBits[0] & 0xAAAAAAAAu),
        (xBits[1] & 0x55555555u) | (yBits[1] & 0xAAAAAAAAu),
        (xBits[2] & 0x55555555u) | (yBits[2] & 0xAAAAAAAAu),
        (xBits[3] & 0x55555555u) | (yBits[3] & 0xAAAAAAAAu));

    // Float4 ^ Float4 and VecAmalgam highVec (0xFFFFFFFF) preservation through select & bitwise ops
    const Float4 highVec = bitcastToFloat(Int4(-1));
    checkRawBitsExact(select(mTFTF, highVec, Float4::zero()),
                      0xFFFFFFFFu, 0x00000000u, 0xFFFFFFFFu, 0x00000000u);
    checkRawBitsExact(sigX ^ highVec, ~xBits[0], ~xBits[1], ~xBits[2], ~xBits[3]);
    checkRawBitsExact(sigX ^ sigY,
                      xBits[0] ^ yBits[0],
                      xBits[1] ^ yBits[1],
                      xBits[2] ^ yBits[2],
                      xBits[3] ^ yBits[3]);

    // (Float4, Mask4) and (Mask4, Float4) &, |, ^
    checkRawBitsExact(sigX & mTFTF, xBits[0], 0u, xBits[2], 0u);
    checkRawBitsExact(mTFTF & sigX, xBits[0], 0u, xBits[2], 0u);
    checkRawBitsExact(sigX | mTFTF, 0xFFFFFFFFu, xBits[1], 0xFFFFFFFFu, xBits[3]);
    checkRawBitsExact(mTFTF | sigX, 0xFFFFFFFFu, xBits[1], 0xFFFFFFFFu, xBits[3]);
    checkRawBitsExact(sigX ^ mTFTF, ~xBits[0], xBits[1], ~xBits[2], xBits[3]);
    checkRawBitsExact(mTFTF ^ sigX, ~xBits[0], xBits[1], ~xBits[2], xBits[3]);

    // bitcastToMask with partial per-bit mask used in select
    const Mask4 perBitMask = bitcastToMask(Int4(
        0x55555555,
        static_cast<std::int32_t>(0xAAAAAAAAu),
        static_cast<std::int32_t>(0xFFFF0000u),
        0x0000FFFF));
    checkRawBitsExact(
        select(perBitMask, sigX, sigY),
        (xBits[0] & 0x55555555u) | (yBits[0] & 0xAAAAAAAAu),
        (xBits[1] & 0xAAAAAAAAu) | (yBits[1] & 0x55555555u),
        (xBits[2] & 0xFFFF0000u) | (yBits[2] & 0x0000FFFFu),
        (xBits[3] & 0x0000FFFFu) | (yBits[3] & 0xFFFF0000u));

    // andNot operand-order verification: andNot(maskToInvert, val) == (~maskToInvert) & val
    // Ensure non-symmetric inputs so (~a)&b != a&(~b) in every lane!
    checkRawBitsExact(andNot(mTFTF, sigX), 0u, xBits[1], 0u, xBits[3]);
    checkRawBitsExact((~mTFTF) & sigX, 0u, xBits[1], 0u, xBits[3]);

    const Float4 fMaskToInvert = bitcastToFloat(Int4(
        static_cast<std::int32_t>(0xF0F00F0Fu),
        0x11112222,
        static_cast<std::int32_t>(0xAAAA5555u),
        0x00FF00FF));
    const Float4 fVal = bitcastToFloat(Int4(
        static_cast<std::int32_t>(0xFF00FF00u),
        0x33336666,
        static_cast<std::int32_t>(0xCCCCCCCCu),
        0x0F0F0F0F));
    checkRawBitsExact(
        andNot(fMaskToInvert, fVal),
        (~0xF0F00F0Fu) & 0xFF00FF00u,
        (~0x11112222u) & 0x33336666u,
        (~0xAAAA5555u) & 0xCCCCCCCCu,
        (~0x00FF00FFu) & 0x0F0F0F0Fu);
}

TEST_CASE("valley::simd truncToInt (truncate toward zero) and toFloat conversions") {
    using valley::simd::toFloat;
    using valley::simd::truncToInt;

    // Required contract edge vector: {-1.9f, -1.0f, 0.0f, 1.9f} -> {-1, -1, 0, 1}
    checkIntExact(truncToInt(Float4(-1.9f, -1.0f, 0.0f, 1.9f)), -1, -1, 0, 1);

    // Additional fractional & large in-range vectors verifying truncation toward zero (never floor/round)
    checkIntExact(truncToInt(Float4(-0.9999f, -0.0001f, 0.0001f, 0.9999f)), 0, 0, 0, 0);
    checkIntExact(truncToInt(Float4(-42.875f, -100.01f, 100.01f, 42.875f)), -42, -100, 100, 42);
    checkIntExact(truncToInt(Float4(-2147483648.0f, -16777215.0f, 16777215.0f, 2147483520.0f)),
                  std::numeric_limits<std::int32_t>::min(),
                  -16777215,
                  16777215,
                  2147483520);

    // Exact integer-to-float conversion
    checkFloatBitsExact(toFloat(Int4(-16777216, -1, 0, 16777216)),
                        -16777216.0f, -1.0f, 0.0f, 16777216.0f);
    checkFloatBitsExact(toFloat(Int4(-1234567, -42, 42, 1234567)),
                        -1234567.0f, -42.0f, 42.0f, 1234567.0f);
    checkFloatBitsExact(toFloat(Int4(std::numeric_limits<std::int32_t>::min())),
                        -2147483648.0f, -2147483648.0f, -2147483648.0f, -2147483648.0f);
}

TEST_CASE("valley::simd -0.0f and +0.0f signed-zero IEEE-754 edge cases") {
    using valley::simd::abs;
    using valley::simd::bitcastToInt;
    using valley::simd::max;
    using valley::simd::min;
    using valley::simd::select;
    using valley::simd::truncToInt;

    const float negZero = bitsToFloat(0x80000000u);
    const float posZero = bitsToFloat(0x00000000u);

    const Float4 mixedZeros(negZero, posZero, negZero, posZero);
    checkRawBitsExact(mixedZeros, 0x80000000u, 0x00000000u, 0x80000000u, 0x00000000u);
    checkRawBitsExact(Float4(negZero), 0x80000000u, 0x80000000u, 0x80000000u, 0x80000000u);

    // Unary negation flips sign bit of +0.0f <-> -0.0f
    checkRawBitsExact(-mixedZeros, 0x00000000u, 0x80000000u, 0x00000000u, 0x80000000u);

    // abs clears sign bit of -0.0f -> +0.0f
    checkRawBitsExact(abs(mixedZeros), 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u);

    // bitcastToInt preserves exact sign bit
    checkIntExact(bitcastToInt(mixedZeros),
                  static_cast<std::int32_t>(0x80000000u),
                  0,
                  static_cast<std::int32_t>(0x80000000u),
                  0);

    // IEEE-754 comparisons treat -0.0f and +0.0f as equal
    const Float4 flippedZeros(posZero, negZero, negZero, posZero);
    checkMaskExact(mixedZeros == flippedZeros, true, true, true, true);
    checkMaskExact(mixedZeros != flippedZeros, false, false, false, false);
    checkMaskExact(mixedZeros < flippedZeros, false, false, false, false);
    checkMaskExact(mixedZeros <= flippedZeros, true, true, true, true);
    checkMaskExact(mixedZeros > flippedZeros, false, false, false, false);
    checkMaskExact(mixedZeros >= flippedZeros, true, true, true, true);

    // select preserves -0.0f vs +0.0f bit-exact
    const Mask4 pick(true, false, false, true);
    checkRawBitsExact(select(pick, Float4(negZero), Float4(posZero)),
                      0x80000000u, 0x00000000u, 0x00000000u, 0x80000000u);

    // min / max on (-0.0f, +0.0f) evaluate to numeric zero in all lanes
    const auto minZ = unpackFloat(min(mixedZeros, flippedZeros));
    const auto maxZ = unpackFloat(max(mixedZeros, flippedZeros));
    for (int k = 0; k < 4; ++k) {
        CHECK(minZ[k] == 0.0f);
        CHECK(maxZ[k] == 0.0f);
    }

    // truncToInt(-0.0f) == 0
    checkIntExact(truncToInt(mixedZeros), 0, 0, 0, 0);
}
