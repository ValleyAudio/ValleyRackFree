#pragma once

#include <cstdint>
#include <cstring>
#include <type_traits>

#if defined(VALLEY_SIMD_SCALAR)
    #define VALLEY_SIMD_INTERNAL_SCALAR 1
#elif defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && (_M_IX86_FP >= 2))
    #define VALLEY_SIMD_INTERNAL_SSE2 1
    #include <emmintrin.h>
#elif defined(__ARM_NEON) || defined(__ARM_NEON__) || defined(__aarch64__) || defined(_M_ARM64)
    #define VALLEY_SIMD_INTERNAL_NEON 1
    #include <arm_neon.h>
#else
    #define VALLEY_SIMD_INTERNAL_SCALAR 1
#endif

namespace valley::simd {

// =============================================================================
// SSE2 Backend (Pure <emmintrin.h> — Zero SSE4.1 / AVX)
// =============================================================================
#if defined(VALLEY_SIMD_INTERNAL_SSE2)

struct alignas(16) Mask4 {
    __m128 v;

    Mask4() = default;

    Mask4(bool b0, bool b1, bool b2, bool b3) noexcept
        : v(_mm_castsi128_ps(_mm_setr_epi32(
              b0 ? -1 : 0,
              b1 ? -1 : 0,
              b2 ? -1 : 0,
              b3 ? -1 : 0))) {}

    static Mask4 zero() noexcept {
        Mask4 r;
        r.v = _mm_setzero_ps();
        return r;
    }

    static Mask4 allTrue() noexcept {
        Mask4 r;
        r.v = _mm_castsi128_ps(_mm_set1_epi32(-1));
        return r;
    }
};

struct alignas(16) Int4 {
    __m128i v;

    Int4() = default;

    Int4(std::int32_t s) noexcept : v(_mm_set1_epi32(s)) {}

    Int4(std::int32_t e0, std::int32_t e1, std::int32_t e2, std::int32_t e3) noexcept
        : v(_mm_setr_epi32(e0, e1, e2, e3)) {}

    static Int4 zero() noexcept {
        Int4 r;
        r.v = _mm_setzero_si128();
        return r;
    }

    static Int4 load(const std::int32_t* aligned16Ptr) noexcept {
        Int4 r;
        r.v = _mm_load_si128(reinterpret_cast<const __m128i*>(aligned16Ptr));
        return r;
    }

    static Int4 loadu(const std::int32_t* ptr) noexcept {
        Int4 r;
        std::memcpy(&r.v, ptr, sizeof(r.v));
        return r;
    }

    void store(std::int32_t* aligned16Ptr) const noexcept {
        _mm_store_si128(reinterpret_cast<__m128i*>(aligned16Ptr), v);
    }

    void storeu(std::int32_t* ptr) const noexcept {
        std::memcpy(ptr, &v, sizeof(v));
    }
};

struct alignas(16) Float4 {
    __m128 v;

    Float4() = default;

    Float4(float s) noexcept : v(_mm_set1_ps(s)) {}

    Float4(float e0, float e1, float e2, float e3) noexcept
        : v(_mm_setr_ps(e0, e1, e2, e3)) {}

    static Float4 zero() noexcept {
        Float4 r;
        r.v = _mm_setzero_ps();
        return r;
    }

    static Float4 load(const float* aligned16Ptr) noexcept {
        Float4 r;
        r.v = _mm_load_ps(aligned16Ptr);
        return r;
    }

    static Float4 loadu(const float* ptr) noexcept {
        Float4 r;
        r.v = _mm_loadu_ps(ptr);
        return r;
    }

    void store(float* aligned16Ptr) const noexcept {
        _mm_store_ps(aligned16Ptr, v);
    }

    void storeu(float* ptr) const noexcept {
        _mm_storeu_ps(ptr, v);
    }
};

// Float4 arithmetic
inline Float4 operator+(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_add_ps(a.v, b.v);
    return r;
}

inline Float4 operator-(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_sub_ps(a.v, b.v);
    return r;
}

inline Float4 operator*(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_mul_ps(a.v, b.v);
    return r;
}

inline Float4 operator/(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_div_ps(a.v, b.v);
    return r;
}

inline Float4 operator-(Float4 a) noexcept {
    Float4 r;
    r.v = _mm_xor_ps(a.v, _mm_castsi128_ps(_mm_set1_epi32(static_cast<int>(0x80000000u))));
    return r;
}

inline Float4 min(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_min_ps(a.v, b.v);
    return r;
}

inline Float4 max(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_max_ps(a.v, b.v);
    return r;
}

inline Float4 abs(Float4 a) noexcept {
    Float4 r;
    r.v = _mm_and_ps(a.v, _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF)));
    return r;
}

// Int4 arithmetic
inline Int4 operator+(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = _mm_add_epi32(a.v, b.v);
    return r;
}

inline Int4 operator-(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = _mm_sub_epi32(a.v, b.v);
    return r;
}

//Float4 comparisons
inline Mask4 operator==(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = _mm_cmpeq_ps(a.v, b.v);
    return r;
}

inline Mask4 operator!=(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = _mm_cmpneq_ps(a.v, b.v);
    return r;
}

inline Mask4 operator<(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = _mm_cmplt_ps(a.v, b.v);
    return r;
}

inline Mask4 operator<=(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = _mm_cmple_ps(a.v, b.v);
    return r;
}

inline Mask4 operator>(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = _mm_cmpgt_ps(a.v, b.v);
    return r;
}

inline Mask4 operator>=(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = _mm_cmpge_ps(a.v, b.v);
    return r;
}

// Int4 comparisons
inline Mask4 operator==(Int4 a, Int4 b) noexcept {
    Mask4 r;
    r.v = _mm_castsi128_ps(_mm_cmpeq_epi32(a.v, b.v));
    return r;
}

inline Mask4 operator<(Int4 a, Int4 b) noexcept {
    Mask4 r;
    r.v = _mm_castsi128_ps(_mm_cmplt_epi32(a.v, b.v));
    return r;
}

inline Mask4 operator>(Int4 a, Int4 b) noexcept {
    Mask4 r;
    r.v = _mm_castsi128_ps(_mm_cmpgt_epi32(a.v, b.v));
    return r;
}

// Selection (pure SSE2 — no SSE4.1 _mm_blendv_ps)
inline Float4 select(Mask4 mask, Float4 ifTrue, Float4 ifFalse) noexcept {
    Float4 r;
    r.v = _mm_or_ps(_mm_and_ps(mask.v, ifTrue.v), _mm_andnot_ps(mask.v, ifFalse.v));
    return r;
}

inline Int4 select(Mask4 mask, Int4 ifTrue, Int4 ifFalse) noexcept {
    const __m128i m = _mm_castps_si128(mask.v);
    Int4 r;
    r.v = _mm_or_si128(_mm_and_si128(m, ifTrue.v), _mm_andnot_si128(m, ifFalse.v));
    return r;
}

// Int4 min / max via pure SSE2 comparisons + select (no SSE4.1 _mm_min_epi32 / _mm_max_epi32)
inline Int4 min(Int4 a, Int4 b) noexcept {
    return select(a < b, a, b);
}

inline Int4 max(Int4 a, Int4 b) noexcept {
    return select(a > b, a, b);
}

// Mask4 bitwise
inline Mask4 operator~(Mask4 a) noexcept {
    Mask4 r;
    r.v = _mm_xor_ps(a.v, _mm_castsi128_ps(_mm_set1_epi32(-1)));
    return r;
}

inline Mask4 operator&(Mask4 a, Mask4 b) noexcept {
    Mask4 r;
    r.v = _mm_and_ps(a.v, b.v);
    return r;
}

inline Mask4 operator|(Mask4 a, Mask4 b) noexcept {
    Mask4 r;
    r.v = _mm_or_ps(a.v, b.v);
    return r;
}

inline Mask4 operator^(Mask4 a, Mask4 b) noexcept {
    Mask4 r;
    r.v = _mm_xor_ps(a.v, b.v);
    return r;
}

// Int4 bitwise
inline Int4 operator~(Int4 a) noexcept {
    Int4 r;
    r.v = _mm_xor_si128(a.v, _mm_set1_epi32(-1));
    return r;
}

inline Int4 operator&(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = _mm_and_si128(a.v, b.v);
    return r;
}

inline Int4 operator|(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = _mm_or_si128(a.v, b.v);
    return r;
}

inline Int4 operator^(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = _mm_xor_si128(a.v, b.v);
    return r;
}

// Float4 bitwise
inline Float4 operator&(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_and_ps(a.v, b.v);
    return r;
}

inline Float4 operator&(Float4 a, Mask4 b) noexcept {
    Float4 r;
    r.v = _mm_and_ps(a.v, b.v);
    return r;
}

inline Float4 operator&(Mask4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_and_ps(a.v, b.v);
    return r;
}

inline Float4 operator|(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_or_ps(a.v, b.v);
    return r;
}

inline Float4 operator|(Float4 a, Mask4 b) noexcept {
    Float4 r;
    r.v = _mm_or_ps(a.v, b.v);
    return r;
}

inline Float4 operator|(Mask4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_or_ps(a.v, b.v);
    return r;
}

inline Float4 operator^(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_xor_ps(a.v, b.v);
    return r;
}

inline Float4 operator^(Float4 a, Mask4 b) noexcept {
    Float4 r;
    r.v = _mm_xor_ps(a.v, b.v);
    return r;
}

inline Float4 operator^(Mask4 a, Float4 b) noexcept {
    Float4 r;
    r.v = _mm_xor_ps(a.v, b.v);
    return r;
}

inline Float4 andNot(Mask4 maskToInvert, Float4 val) noexcept {
    Float4 r;
    r.v = _mm_andnot_ps(maskToInvert.v, val.v);
    return r;
}

inline Float4 andNot(Float4 maskToInvert, Float4 val) noexcept {
    Float4 r;
    r.v = _mm_andnot_ps(maskToInvert.v, val.v);
    return r;
}

// Bitcasts
inline Int4 bitcastToInt(Float4 a) noexcept {
    Int4 r;
    r.v = _mm_castps_si128(a.v);
    return r;
}

inline Float4 bitcastToFloat(Int4 a) noexcept {
    Float4 r;
    r.v = _mm_castsi128_ps(a.v);
    return r;
}

inline Mask4 bitcastToMask(Int4 a) noexcept {
    Mask4 r;
    r.v = _mm_castsi128_ps(a.v);
    return r;
}

// Numeric conversions
inline Int4 truncToInt(Float4 a) noexcept {
    Int4 r;
    r.v = _mm_cvttps_epi32(a.v);
    return r;
}

inline Float4 toFloat(Int4 a) noexcept {
    Float4 r;
    r.v = _mm_cvtepi32_ps(a.v);
    return r;
}

// Compile-time bit shifts (for Slice 3.2 IEEE-754 transcendentals)
template <int N>
inline Int4 shiftLeft(Int4 a) noexcept {
    static_assert(N >= 0 && N < 32, "shiftLeft count N must be in [0, 31]");
    if constexpr (N == 0) {
        return a;
    } else {
        Int4 r;
        r.v = _mm_slli_epi32(a.v, N);
        return r;
    }
}

template <int N>
inline Int4 shiftRightLogical(Int4 a) noexcept {
    static_assert(N >= 0 && N < 32, "shiftRightLogical count N must be in [0, 31]");
    if constexpr (N == 0) {
        return a;
    } else {
        Int4 r;
        r.v = _mm_srli_epi32(a.v, N);
        return r;
    }
}

// =============================================================================
// ARM NEON Backend (<arm_neon.h>)
// =============================================================================
#elif defined(VALLEY_SIMD_INTERNAL_NEON)

struct alignas(16) Mask4 {
    uint32x4_t v;

    Mask4() = default;

    Mask4(bool b0, bool b1, bool b2, bool b3) noexcept {
        alignas(16) const std::uint32_t tmp[4] = {
            b0 ? 0xFFFFFFFFu : 0u,
            b1 ? 0xFFFFFFFFu : 0u,
            b2 ? 0xFFFFFFFFu : 0u,
            b3 ? 0xFFFFFFFFu : 0u
        };
        v = vld1q_u32(tmp);
    }

    static Mask4 zero() noexcept {
        Mask4 r;
        r.v = vdupq_n_u32(0u);
        return r;
    }

    static Mask4 allTrue() noexcept {
        Mask4 r;
        r.v = vdupq_n_u32(0xFFFFFFFFu);
        return r;
    }
};

struct alignas(16) Int4 {
    int32x4_t v;

    Int4() = default;

    Int4(std::int32_t s) noexcept : v(vdupq_n_s32(s)) {}

    Int4(std::int32_t e0, std::int32_t e1, std::int32_t e2, std::int32_t e3) noexcept {
        alignas(16) const std::int32_t tmp[4] = {e0, e1, e2, e3};
        v = vld1q_s32(tmp);
    }

    static Int4 zero() noexcept {
        Int4 r;
        r.v = vdupq_n_s32(0);
        return r;
    }

    static Int4 load(const std::int32_t* aligned16Ptr) noexcept {
        Int4 r;
        r.v = vld1q_s32(aligned16Ptr);
        return r;
    }

    static Int4 loadu(const std::int32_t* ptr) noexcept {
        Int4 r;
        r.v = vld1q_s32(ptr);
        return r;
    }

    void store(std::int32_t* aligned16Ptr) const noexcept {
        vst1q_s32(aligned16Ptr, v);
    }

    void storeu(std::int32_t* ptr) const noexcept {
        vst1q_s32(ptr, v);
    }
};

struct alignas(16) Float4 {
    float32x4_t v;

    Float4() = default;

    Float4(float s) noexcept : v(vdupq_n_f32(s)) {}

    Float4(float e0, float e1, float e2, float e3) noexcept {
        alignas(16) const float tmp[4] = {e0, e1, e2, e3};
        v = vld1q_f32(tmp);
    }

    static Float4 zero() noexcept {
        Float4 r;
        r.v = vdupq_n_f32(0.0f);
        return r;
    }

    static Float4 load(const float* aligned16Ptr) noexcept {
        Float4 r;
        r.v = vld1q_f32(aligned16Ptr);
        return r;
    }

    static Float4 loadu(const float* ptr) noexcept {
        Float4 r;
        r.v = vld1q_f32(ptr);
        return r;
    }

    void store(float* aligned16Ptr) const noexcept {
        vst1q_f32(aligned16Ptr, v);
    }

    void storeu(float* ptr) const noexcept {
        vst1q_f32(ptr, v);
    }
};

// Float4 arithmetic
inline Float4 operator+(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vaddq_f32(a.v, b.v);
    return r;
}

inline Float4 operator-(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vsubq_f32(a.v, b.v);
    return r;
}

inline Float4 operator*(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vmulq_f32(a.v, b.v);
    return r;
}

inline Float4 operator/(Float4 a, Float4 b) noexcept {
    Float4 r;
#if defined(__aarch64__) || defined(_M_ARM64)
    r.v = vdivq_f32(a.v, b.v);
#else
    alignas(16) float al[4];
    alignas(16) float bl[4];
    vst1q_f32(al, a.v);
    vst1q_f32(bl, b.v);
    alignas(16) const float rl[4] = {
        al[0] / bl[0], al[1] / bl[1], al[2] / bl[2], al[3] / bl[3]
    };
    r.v = vld1q_f32(rl);
#endif
    return r;
}

inline Float4 operator-(Float4 a) noexcept {
    Float4 r;
    r.v = vnegq_f32(a.v);
    return r;
}

inline Float4 min(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vminq_f32(a.v, b.v);
    return r;
}

inline Float4 max(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vmaxq_f32(a.v, b.v);
    return r;
}

inline Float4 abs(Float4 a) noexcept {
    Float4 r;
    r.v = vabsq_f32(a.v);
    return r;
}

// Int4 arithmetic
inline Int4 operator+(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = vaddq_s32(a.v, b.v);
    return r;
}

inline Int4 operator-(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = vsubq_s32(a.v, b.v);
    return r;
}

inline Int4 min(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = vminq_s32(a.v, b.v);
    return r;
}

inline Int4 max(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = vmaxq_s32(a.v, b.v);
    return r;
}

// Float4 comparisons
inline Mask4 operator==(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = vceqq_f32(a.v, b.v);
    return r;
}

inline Mask4 operator!=(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = vmvnq_u32(vceqq_f32(a.v, b.v));
    return r;
}

inline Mask4 operator<(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = vcltq_f32(a.v, b.v);
    return r;
}

inline Mask4 operator<=(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = vcleq_f32(a.v, b.v);
    return r;
}

inline Mask4 operator>(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = vcgtq_f32(a.v, b.v);
    return r;
}

inline Mask4 operator>=(Float4 a, Float4 b) noexcept {
    Mask4 r;
    r.v = vcgeq_f32(a.v, b.v);
    return r;
}

// Int4 comparisons
inline Mask4 operator==(Int4 a, Int4 b) noexcept {
    Mask4 r;
    r.v = vceqq_s32(a.v, b.v);
    return r;
}

inline Mask4 operator<(Int4 a, Int4 b) noexcept {
    Mask4 r;
    r.v = vcltq_s32(a.v, b.v);
    return r;
}

inline Mask4 operator>(Int4 a, Int4 b) noexcept {
    Mask4 r;
    r.v = vcgtq_s32(a.v, b.v);
    return r;
}

// Selection
inline Float4 select(Mask4 mask, Float4 ifTrue, Float4 ifFalse) noexcept {
    Float4 r;
    r.v = vbslq_f32(mask.v, ifTrue.v, ifFalse.v);
    return r;
}

inline Int4 select(Mask4 mask, Int4 ifTrue, Int4 ifFalse) noexcept {
    Int4 r;
    r.v = vbslq_s32(mask.v, ifTrue.v, ifFalse.v);
    return r;
}

// Mask4 bitwise
inline Mask4 operator~(Mask4 a) noexcept {
    Mask4 r;
    r.v = vmvnq_u32(a.v);
    return r;
}

inline Mask4 operator&(Mask4 a, Mask4 b) noexcept {
    Mask4 r;
    r.v = vandq_u32(a.v, b.v);
    return r;
}

inline Mask4 operator|(Mask4 a, Mask4 b) noexcept {
    Mask4 r;
    r.v = vorrq_u32(a.v, b.v);
    return r;
}

inline Mask4 operator^(Mask4 a, Mask4 b) noexcept {
    Mask4 r;
    r.v = veorq_u32(a.v, b.v);
    return r;
}

// Int4 bitwise
inline Int4 operator~(Int4 a) noexcept {
    Int4 r;
    r.v = vmvnq_s32(a.v);
    return r;
}

inline Int4 operator&(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = vandq_s32(a.v, b.v);
    return r;
}

inline Int4 operator|(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = vorrq_s32(a.v, b.v);
    return r;
}

inline Int4 operator^(Int4 a, Int4 b) noexcept {
    Int4 r;
    r.v = veorq_s32(a.v, b.v);
    return r;
}

// Float4 bitwise (via vreinterpretq_u32_f32 / vreinterpretq_f32_u32)
inline Float4 operator&(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(a.v), vreinterpretq_u32_f32(b.v)));
    return r;
}

inline Float4 operator&(Float4 a, Mask4 b) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(a.v), b.v));
    return r;
}

inline Float4 operator&(Mask4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(vandq_u32(a.v, vreinterpretq_u32_f32(b.v)));
    return r;
}

inline Float4 operator|(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(vorrq_u32(vreinterpretq_u32_f32(a.v), vreinterpretq_u32_f32(b.v)));
    return r;
}

inline Float4 operator|(Float4 a, Mask4 b) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(vorrq_u32(vreinterpretq_u32_f32(a.v), b.v));
    return r;
}

inline Float4 operator|(Mask4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(vorrq_u32(a.v, vreinterpretq_u32_f32(b.v)));
    return r;
}

inline Float4 operator^(Float4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(a.v), vreinterpretq_u32_f32(b.v)));
    return r;
}

inline Float4 operator^(Float4 a, Mask4 b) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(a.v), b.v));
    return r;
}

inline Float4 operator^(Mask4 a, Float4 b) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(veorq_u32(a.v, vreinterpretq_u32_f32(b.v)));
    return r;
}

// Note: NEON vbicq_u32(x, y) computes x & (~y) — operand order is reversed vs SSE _mm_andnot_ps!
inline Float4 andNot(Mask4 maskToInvert, Float4 val) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(val.v), maskToInvert.v));
    return r;
}

inline Float4 andNot(Float4 maskToInvert, Float4 val) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(val.v), vreinterpretq_u32_f32(maskToInvert.v)));
    return r;
}

// Bitcasts
inline Int4 bitcastToInt(Float4 a) noexcept {
    Int4 r;
    r.v = vreinterpretq_s32_f32(a.v);
    return r;
}

inline Float4 bitcastToFloat(Int4 a) noexcept {
    Float4 r;
    r.v = vreinterpretq_f32_s32(a.v);
    return r;
}

inline Mask4 bitcastToMask(Int4 a) noexcept {
    Mask4 r;
    r.v = vreinterpretq_u32_s32(a.v);
    return r;
}

// Numeric conversions
inline Int4 truncToInt(Float4 a) noexcept {
    Int4 r;
    r.v = vcvtq_s32_f32(a.v);
    return r;
}

inline Float4 toFloat(Int4 a) noexcept {
    Float4 r;
    r.v = vcvtq_f32_s32(a.v);
    return r;
}

// Compile-time bit shifts (for Slice 3.2 IEEE-754 transcendentals)
template <int N>
inline Int4 shiftLeft(Int4 a) noexcept {
    static_assert(N >= 0 && N < 32, "shiftLeft count N must be in [0, 31]");
    if constexpr (N == 0) {
        return a;
    } else {
        Int4 r;
        r.v = vreinterpretq_s32_u32(vshlq_n_u32(vreinterpretq_u32_s32(a.v), N));
        return r;
    }
}

template <int N>
inline Int4 shiftRightLogical(Int4 a) noexcept {
    static_assert(N >= 0 && N < 32, "shiftRightLogical count N must be in [0, 31]");
    if constexpr (N == 0) {
        return a;
    } else {
        Int4 r;
        r.v = vreinterpretq_s32_u32(vshrq_n_u32(vreinterpretq_u32_s32(a.v), N));
        return r;
    }
}

// =============================================================================
// Portable Scalar Backend (VALLEY_SIMD_SCALAR or non-SSE2/non-NEON fallback)
// Strictly std::memcpy for all float bitwise ops & bitcasts (zero reinterpret_cast UB)
// =============================================================================
#else

struct alignas(16) Mask4 {
    std::uint32_t v[4];

    Mask4() = default;

    Mask4(bool b0, bool b1, bool b2, bool b3) noexcept
        : v{
              b0 ? 0xFFFFFFFFu : 0u,
              b1 ? 0xFFFFFFFFu : 0u,
              b2 ? 0xFFFFFFFFu : 0u,
              b3 ? 0xFFFFFFFFu : 0u} {}

    static Mask4 zero() noexcept {
        Mask4 r;
        r.v[0] = 0u;
        r.v[1] = 0u;
        r.v[2] = 0u;
        r.v[3] = 0u;
        return r;
    }

    static Mask4 allTrue() noexcept {
        Mask4 r;
        r.v[0] = 0xFFFFFFFFu;
        r.v[1] = 0xFFFFFFFFu;
        r.v[2] = 0xFFFFFFFFu;
        r.v[3] = 0xFFFFFFFFu;
        return r;
    }
};

struct alignas(16) Int4 {
    std::int32_t v[4];

    Int4() = default;

    Int4(std::int32_t s) noexcept : v{s, s, s, s} {}

    Int4(std::int32_t e0, std::int32_t e1, std::int32_t e2, std::int32_t e3) noexcept
        : v{e0, e1, e2, e3} {}

    static Int4 zero() noexcept {
        Int4 r;
        r.v[0] = 0;
        r.v[1] = 0;
        r.v[2] = 0;
        r.v[3] = 0;
        return r;
    }

    static Int4 load(const std::int32_t* aligned16Ptr) noexcept {
        Int4 r;
        std::memcpy(r.v, aligned16Ptr, sizeof(r.v));
        return r;
    }

    static Int4 loadu(const std::int32_t* ptr) noexcept {
        Int4 r;
        std::memcpy(r.v, ptr, sizeof(r.v));
        return r;
    }

    void store(std::int32_t* aligned16Ptr) const noexcept {
        std::memcpy(aligned16Ptr, v, sizeof(v));
    }

    void storeu(std::int32_t* ptr) const noexcept {
        std::memcpy(ptr, v, sizeof(v));
    }
};

struct alignas(16) Float4 {
    float v[4];

    Float4() = default;

    Float4(float s) noexcept : v{s, s, s, s} {}

    Float4(float e0, float e1, float e2, float e3) noexcept
        : v{e0, e1, e2, e3} {}

    static Float4 zero() noexcept {
        Float4 r;
        r.v[0] = 0.0f;
        r.v[1] = 0.0f;
        r.v[2] = 0.0f;
        r.v[3] = 0.0f;
        return r;
    }

    static Float4 load(const float* aligned16Ptr) noexcept {
        Float4 r;
        std::memcpy(r.v, aligned16Ptr, sizeof(r.v));
        return r;
    }

    static Float4 loadu(const float* ptr) noexcept {
        Float4 r;
        std::memcpy(r.v, ptr, sizeof(r.v));
        return r;
    }

    void store(float* aligned16Ptr) const noexcept {
        std::memcpy(aligned16Ptr, v, sizeof(v));
    }

    void storeu(float* ptr) const noexcept {
        std::memcpy(ptr, v, sizeof(v));
    }
};

// Float4 arithmetic
inline Float4 operator+(Float4 a, Float4 b) noexcept {
    Float4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = a.v[i] + b.v[i];
    }
    return r;
}

inline Float4 operator-(Float4 a, Float4 b) noexcept {
    Float4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = a.v[i] - b.v[i];
    }
    return r;
}

inline Float4 operator*(Float4 a, Float4 b) noexcept {
    Float4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = a.v[i] * b.v[i];
    }
    return r;
}

inline Float4 operator/(Float4 a, Float4 b) noexcept {
    Float4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = a.v[i] / b.v[i];
    }
    return r;
}

inline Float4 operator-(Float4 a) noexcept {
    std::uint32_t bits[4];
    std::memcpy(bits, a.v, sizeof(bits));
    for (int i = 0; i < 4; ++i) {
        bits[i] ^= 0x80000000u;
    }
    Float4 r;
    std::memcpy(r.v, bits, sizeof(r.v));
    return r;
}

inline Float4 min(Float4 a, Float4 b) noexcept {
    Float4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] < b.v[i]) ? a.v[i] : b.v[i];
    }
    return r;
}

inline Float4 max(Float4 a, Float4 b) noexcept {
    Float4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] > b.v[i]) ? a.v[i] : b.v[i];
    }
    return r;
}

inline Float4 abs(Float4 a) noexcept {
    std::uint32_t bits[4];
    std::memcpy(bits, a.v, sizeof(bits));
    for (int i = 0; i < 4; ++i) {
        bits[i] &= 0x7FFFFFFFu;
    }
    Float4 r;
    std::memcpy(r.v, bits, sizeof(r.v));
    return r;
}

// Int4 arithmetic (via uint32_t + std::memcpy for two's-complement wraparound without signed overflow UB)
inline Int4 operator+(Int4 a, Int4 b) noexcept {
    std::uint32_t ua[4];
    std::uint32_t ub[4];
    std::uint32_t ur[4];
    std::memcpy(ua, a.v, sizeof(ua));
    std::memcpy(ub, b.v, sizeof(ub));
    for (int i = 0; i < 4; ++i) {
        ur[i] = ua[i] + ub[i];
    }
    Int4 r;
    std::memcpy(r.v, ur, sizeof(r.v));
    return r;
}

inline Int4 operator-(Int4 a, Int4 b) noexcept {
    std::uint32_t ua[4];
    std::uint32_t ub[4];
    std::uint32_t ur[4];
    std::memcpy(ua, a.v, sizeof(ua));
    std::memcpy(ub, b.v, sizeof(ub));
    for (int i = 0; i < 4; ++i) {
        ur[i] = ua[i] - ub[i];
    }
    Int4 r;
    std::memcpy(r.v, ur, sizeof(r.v));
    return r;
}

inline Int4 min(Int4 a, Int4 b) noexcept {
    Int4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] < b.v[i]) ? a.v[i] : b.v[i];
    }
    return r;
}

inline Int4 max(Int4 a, Int4 b) noexcept {
    Int4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] > b.v[i]) ? a.v[i] : b.v[i];
    }
    return r;
}

// Float4 comparisons
inline Mask4 operator==(Float4 a, Float4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] == b.v[i]) ? 0xFFFFFFFFu : 0u;
    }
    return r;
}

inline Mask4 operator!=(Float4 a, Float4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] != b.v[i]) ? 0xFFFFFFFFu : 0u;
    }
    return r;
}

inline Mask4 operator<(Float4 a, Float4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] < b.v[i]) ? 0xFFFFFFFFu : 0u;
    }
    return r;
}

inline Mask4 operator<=(Float4 a, Float4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] <= b.v[i]) ? 0xFFFFFFFFu : 0u;
    }
    return r;
}

inline Mask4 operator>(Float4 a, Float4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] > b.v[i]) ? 0xFFFFFFFFu : 0u;
    }
    return r;
}

inline Mask4 operator>=(Float4 a, Float4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] >= b.v[i]) ? 0xFFFFFFFFu : 0u;
    }
    return r;
}

// Int4 comparisons
inline Mask4 operator==(Int4 a, Int4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] == b.v[i]) ? 0xFFFFFFFFu : 0u;
    }
    return r;
}

inline Mask4 operator<(Int4 a, Int4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] < b.v[i]) ? 0xFFFFFFFFu : 0u;
    }
    return r;
}

inline Mask4 operator>(Int4 a, Int4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = (a.v[i] > b.v[i]) ? 0xFFFFFFFFu : 0u;
    }
    return r;
}

// Selection (std::memcpy bit-exact, preserves arbitrary NaN/mask bit-patterns in Float4)
inline Float4 select(Mask4 mask, Float4 ifTrue, Float4 ifFalse) noexcept {
    std::uint32_t tb[4];
    std::uint32_t fb[4];
    std::uint32_t rb[4];
    std::memcpy(tb, ifTrue.v, sizeof(tb));
    std::memcpy(fb, ifFalse.v, sizeof(fb));
    for (int i = 0; i < 4; ++i) {
        rb[i] = (mask.v[i] & tb[i]) | ((~mask.v[i]) & fb[i]);
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Int4 select(Mask4 mask, Int4 ifTrue, Int4 ifFalse) noexcept {
    std::uint32_t tb[4];
    std::uint32_t fb[4];
    std::uint32_t rb[4];
    std::memcpy(tb, ifTrue.v, sizeof(tb));
    std::memcpy(fb, ifFalse.v, sizeof(fb));
    for (int i = 0; i < 4; ++i) {
        rb[i] = (mask.v[i] & tb[i]) | ((~mask.v[i]) & fb[i]);
    }
    Int4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

// Mask4 bitwise
inline Mask4 operator~(Mask4 a) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = ~a.v[i];
    }
    return r;
}

inline Mask4 operator&(Mask4 a, Mask4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = a.v[i] & b.v[i];
    }
    return r;
}

inline Mask4 operator|(Mask4 a, Mask4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = a.v[i] | b.v[i];
    }
    return r;
}

inline Mask4 operator^(Mask4 a, Mask4 b) noexcept {
    Mask4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = a.v[i] ^ b.v[i];
    }
    return r;
}

// Int4 bitwise
inline Int4 operator~(Int4 a) noexcept {
    std::uint32_t ub[4];
    std::memcpy(ub, a.v, sizeof(ub));
    for (int i = 0; i < 4; ++i) {
        ub[i] = ~ub[i];
    }
    Int4 r;
    std::memcpy(r.v, ub, sizeof(r.v));
    return r;
}

inline Int4 operator&(Int4 a, Int4 b) noexcept {
    std::uint32_t ua[4];
    std::uint32_t ub[4];
    std::uint32_t ur[4];
    std::memcpy(ua, a.v, sizeof(ua));
    std::memcpy(ub, b.v, sizeof(ub));
    for (int i = 0; i < 4; ++i) {
        ur[i] = ua[i] & ub[i];
    }
    Int4 r;
    std::memcpy(r.v, ur, sizeof(r.v));
    return r;
}

inline Int4 operator|(Int4 a, Int4 b) noexcept {
    std::uint32_t ua[4];
    std::uint32_t ub[4];
    std::uint32_t ur[4];
    std::memcpy(ua, a.v, sizeof(ua));
    std::memcpy(ub, b.v, sizeof(ub));
    for (int i = 0; i < 4; ++i) {
        ur[i] = ua[i] | ub[i];
    }
    Int4 r;
    std::memcpy(r.v, ur, sizeof(r.v));
    return r;
}

inline Int4 operator^(Int4 a, Int4 b) noexcept {
    std::uint32_t ua[4];
    std::uint32_t ub[4];
    std::uint32_t ur[4];
    std::memcpy(ua, a.v, sizeof(ua));
    std::memcpy(ub, b.v, sizeof(ub));
    for (int i = 0; i < 4; ++i) {
        ur[i] = ua[i] ^ ub[i];
    }
    Int4 r;
    std::memcpy(r.v, ur, sizeof(r.v));
    return r;
}

// Float4 bitwise (strictly std::memcpy — never reinterpret_cast)
inline Float4 operator&(Float4 a, Float4 b) noexcept {
    std::uint32_t ab[4];
    std::uint32_t bb[4];
    std::uint32_t rb[4];
    std::memcpy(ab, a.v, sizeof(ab));
    std::memcpy(bb, b.v, sizeof(bb));
    for (int i = 0; i < 4; ++i) {
        rb[i] = ab[i] & bb[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Float4 operator&(Float4 a, Mask4 b) noexcept {
    std::uint32_t ab[4];
    std::uint32_t rb[4];
    std::memcpy(ab, a.v, sizeof(ab));
    for (int i = 0; i < 4; ++i) {
        rb[i] = ab[i] & b.v[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Float4 operator&(Mask4 a, Float4 b) noexcept {
    std::uint32_t bb[4];
    std::uint32_t rb[4];
    std::memcpy(bb, b.v, sizeof(bb));
    for (int i = 0; i < 4; ++i) {
        rb[i] = a.v[i] & bb[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Float4 operator|(Float4 a, Float4 b) noexcept {
    std::uint32_t ab[4];
    std::uint32_t bb[4];
    std::uint32_t rb[4];
    std::memcpy(ab, a.v, sizeof(ab));
    std::memcpy(bb, b.v, sizeof(bb));
    for (int i = 0; i < 4; ++i) {
        rb[i] = ab[i] | bb[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Float4 operator|(Float4 a, Mask4 b) noexcept {
    std::uint32_t ab[4];
    std::uint32_t rb[4];
    std::memcpy(ab, a.v, sizeof(ab));
    for (int i = 0; i < 4; ++i) {
        rb[i] = ab[i] | b.v[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Float4 operator|(Mask4 a, Float4 b) noexcept {
    std::uint32_t bb[4];
    std::uint32_t rb[4];
    std::memcpy(bb, b.v, sizeof(bb));
    for (int i = 0; i < 4; ++i) {
        rb[i] = a.v[i] | bb[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Float4 operator^(Float4 a, Float4 b) noexcept {
    std::uint32_t ab[4];
    std::uint32_t bb[4];
    std::uint32_t rb[4];
    std::memcpy(ab, a.v, sizeof(ab));
    std::memcpy(bb, b.v, sizeof(bb));
    for (int i = 0; i < 4; ++i) {
        rb[i] = ab[i] ^ bb[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Float4 operator^(Float4 a, Mask4 b) noexcept {
    std::uint32_t ab[4];
    std::uint32_t rb[4];
    std::memcpy(ab, a.v, sizeof(ab));
    for (int i = 0; i < 4; ++i) {
        rb[i] = ab[i] ^ b.v[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Float4 operator^(Mask4 a, Float4 b) noexcept {
    std::uint32_t bb[4];
    std::uint32_t rb[4];
    std::memcpy(bb, b.v, sizeof(bb));
    for (int i = 0; i < 4; ++i) {
        rb[i] = a.v[i] ^ bb[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Float4 andNot(Mask4 maskToInvert, Float4 val) noexcept {
    std::uint32_t vb[4];
    std::uint32_t rb[4];
    std::memcpy(vb, val.v, sizeof(vb));
    for (int i = 0; i < 4; ++i) {
        rb[i] = (~maskToInvert.v[i]) & vb[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

inline Float4 andNot(Float4 maskToInvert, Float4 val) noexcept {
    std::uint32_t mb[4];
    std::uint32_t vb[4];
    std::uint32_t rb[4];
    std::memcpy(mb, maskToInvert.v, sizeof(mb));
    std::memcpy(vb, val.v, sizeof(vb));
    for (int i = 0; i < 4; ++i) {
        rb[i] = (~mb[i]) & vb[i];
    }
    Float4 r;
    std::memcpy(r.v, rb, sizeof(r.v));
    return r;
}

// Bitcasts (strictly std::memcpy — zero reinterpret_cast)
inline Int4 bitcastToInt(Float4 a) noexcept {
    Int4 r;
    std::memcpy(r.v, a.v, sizeof(r.v));
    return r;
}

inline Float4 bitcastToFloat(Int4 a) noexcept {
    Float4 r;
    std::memcpy(r.v, a.v, sizeof(r.v));
    return r;
}

inline Mask4 bitcastToMask(Int4 a) noexcept {
    Mask4 r;
    std::memcpy(r.v, a.v, sizeof(r.v));
    return r;
}

// Numeric conversions (truncToInt truncates toward zero — never floor/round)
inline Int4 truncToInt(Float4 a) noexcept {
    Int4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = static_cast<std::int32_t>(a.v[i]);
    }
    return r;
}

inline Float4 toFloat(Int4 a) noexcept {
    Float4 r;
    for (int i = 0; i < 4; ++i) {
        r.v[i] = static_cast<float>(a.v[i]);
    }
    return r;
}

// Compile-time bit shifts (via uint32_t + std::memcpy to prevent signed-shift UB)
template <int N>
inline Int4 shiftLeft(Int4 a) noexcept {
    static_assert(N >= 0 && N < 32, "shiftLeft count N must be in [0, 31]");
    if constexpr (N == 0) {
        return a;
    } else {
        std::uint32_t ub[4];
        std::memcpy(ub, a.v, sizeof(ub));
        for (int i = 0; i < 4; ++i) {
            ub[i] <<= N;
        }
        Int4 r;
        std::memcpy(r.v, ub, sizeof(r.v));
        return r;
    }
}

template <int N>
inline Int4 shiftRightLogical(Int4 a) noexcept {
    static_assert(N >= 0 && N < 32, "shiftRightLogical count N must be in [0, 31]");
    if constexpr (N == 0) {
        return a;
    } else {
        std::uint32_t ub[4];
        std::memcpy(ub, a.v, sizeof(ub));
        for (int i = 0; i < 4; ++i) {
            ub[i] >>= N;
        }
        Int4 r;
        std::memcpy(r.v, ub, sizeof(r.v));
        return r;
    }
}

#endif // Backend selection

// =============================================================================
// Backend-Agnostic Compound Assignments, Scalar Overloads & Clamp
// =============================================================================

static_assert(sizeof(Float4) == 16 && alignof(Float4) == 16, "Float4 must be 16-byte sized and aligned");
static_assert(sizeof(Int4) == 16 && alignof(Int4) == 16, "Int4 must be 16-byte sized and aligned");
static_assert(sizeof(Mask4) == 16 && alignof(Mask4) == 16, "Mask4 must be 16-byte sized and aligned");
static_assert(std::is_trivially_copyable_v<Float4>, "Float4 must be trivially copyable");
static_assert(std::is_trivially_copyable_v<Int4>, "Int4 must be trivially copyable");
static_assert(std::is_trivially_copyable_v<Mask4>, "Mask4 must be trivially copyable");

// Float4 scalar arithmetic overloads
inline Float4 operator+(Float4 a, float b) noexcept {
    return a + Float4(b);
}

inline Float4 operator+(float a, Float4 b) noexcept {
    return Float4(a) + b;
}

inline Float4 operator-(Float4 a, float b) noexcept {
    return a - Float4(b);
}

inline Float4 operator-(float a, Float4 b) noexcept {
    return Float4(a) - b;
}

inline Float4 operator*(Float4 a, float b) noexcept {
    return a * Float4(b);
}

inline Float4 operator*(float a, Float4 b) noexcept {
    return Float4(a) * b;
}

inline Float4 operator/(Float4 a, float b) noexcept {
    return a / Float4(b);
}

inline Float4 operator/(float a, Float4 b) noexcept {
    return Float4(a) / b;
}

// Float4 compound assignments
inline Float4& operator+=(Float4& a, Float4 b) noexcept {
    a = a + b;
    return a;
}

inline Float4& operator-=(Float4& a, Float4 b) noexcept {
    a = a - b;
    return a;
}

inline Float4& operator*=(Float4& a, Float4 b) noexcept {
    a = a * b;
    return a;
}

inline Float4& operator/=(Float4& a, Float4 b) noexcept {
    a = a / b;
    return a;
}

inline Float4& operator+=(Float4& a, float b) noexcept {
    a = a + Float4(b);
    return a;
}

inline Float4& operator-=(Float4& a, float b) noexcept {
    a = a - Float4(b);
    return a;
}

inline Float4& operator*=(Float4& a, float b) noexcept {
    a = a * Float4(b);
    return a;
}

inline Float4& operator/=(Float4& a, float b) noexcept {
    a = a / Float4(b);
    return a;
}

// Int4 compound assignments
inline Int4& operator+=(Int4& a, Int4 b) noexcept {
    a = a + b;
    return a;
}

inline Int4& operator-=(Int4& a, Int4 b) noexcept {
    a = a - b;
    return a;
}

// Clamp
inline Float4 clamp(Float4 x, Float4 lo, Float4 hi) noexcept {
    return min(max(x, lo), hi);
}

inline Int4 clamp(Int4 x, Int4 lo, Int4 hi) noexcept {
    return min(max(x, lo), hi);
}

} // namespace valley::simd

#undef VALLEY_SIMD_INTERNAL_SSE2
#undef VALLEY_SIMD_INTERNAL_NEON
#undef VALLEY_SIMD_INTERNAL_SCALAR
