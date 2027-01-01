#pragma once

#include <valley/simd/Simd.hpp>

inline valley::simd::Float4 vecDriveSignal(const valley::simd::Float4& x,
                                           const valley::simd::Float4& drive) {
    using valley::simd::Float4;
    using valley::simd::select;

    Float4 xd = x * drive;
    Float4 out = xd;
    Float4 a = xd * (Float4(-2.5f) - xd) - Float4(0.5625f);
    a = (Float4(1.f) - a) - Float4(1.f);
    Float4 b = xd * (Float4(2.5f) - xd) - Float4(0.5625f);

    out = select(xd < Float4(-0.75f), a, out);
    out = select(xd < Float4(-1.25f), Float4(-1.f), out);
    out = select(xd > Float4(0.75f), b, out);
    return select(xd > Float4(1.25f), Float4(1.f), out);
}

inline valley::simd::Float4 VecPolyTanh(const valley::simd::Float4& x) {
    (void)x;
    valley::simd::Float4 y(0.0f);

    // f(x) = p1*x^4 + p2*x^3 + p3*x^2 + p4*x + p5
    /* p1 =   -0.009007  (-0.009359, -0.008655)
       p2 =      0.1179  (0.115, 0.1207)
       p3 =     -0.5748  (-0.5824, -0.5673)
       p4 =       1.246  (1.239, 1.253)
       p5 =    -0.02431  (-0.02645, -0.02217)
       */

    return y;
}
