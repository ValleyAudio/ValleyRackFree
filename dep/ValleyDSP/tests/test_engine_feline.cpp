#include <doctest.h>

#include "golden_io.hpp"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include <valley/engines/FelineEngine.hpp>

namespace {

std::string goldenPath(const char* filename) {
    return std::string(VALLEYDSP_GOLDEN_DIR) + "/" + filename;
}

double computeMaxAbsError(const std::string& path, const std::vector<float>& actual) {
    std::vector<float> expected;
    REQUIRE(valley::test::readGolden(path, expected));
    REQUIRE(expected.size() == actual.size());
    double maxErr = 0.0;
    for (size_t i = 0; i < actual.size(); ++i) {
        const double err = std::fabs(static_cast<double>(actual[i]) - static_cast<double>(expected[i]));
        if (err > maxErr) {
            maxErr = err;
        }
    }
    return maxErr;
}

} // namespace

TEST_CASE("Engine Feline: Golden parity against Slice 2.3 engine_feline.bin") {
    std::vector<float> out;
    out.reserve(528);

    auto fel = std::make_unique<FelineEngine>(44100.0f);

    // All 4 pole/type combinations (LP2, LP4, BP2, BP4) x spacing/polarity/resonance/drive/CV1/CV2
    for (int type = 0; type < 2; ++type) {
        for (int poles = 0; poles < 2; ++poles) {
            fel->setMode(poles + type * 2);
            CHECK(fel->getMode() == (poles + type * 2));
            fel->setCutoff(4.2f + 1.1f * static_cast<float>(type));
            fel->setResonance(2.0f + 3.2f * static_cast<float>(poles));
            fel->setSpacing((type == 0) ? 0.65f : -0.55f);
            fel->setSpacingPolarity((poles == 0) ? 0.0f : 1.0f);
            fel->setDrive(0.25f + 0.35f * static_cast<float>(poles + type));

            fel->setCV(0, 0, 1.5f);  fel->setCVDepth(0, 0, 0.5f);   // Cutoff CV1
            fel->setCV(1, 1, 2.0f);  fel->setCVDepth(1, 1, 0.4f);   // Resonance CV2
            fel->setCV(0, 2, 3.0f);  fel->setCVDepth(0, 2, 0.3f);   // Drive CV1
            fel->setCV(1, 3, -2.5f); fel->setCVDepth(1, 3, 0.5f);   // Spacing CV2

            for (int s = 0; s < 128; ++s) {
                const float t = static_cast<float>(s);
                const float leftIn = 4.5f * std::sin(0.18f * t) + 1.8f * std::sin(0.61f * t);
                const float rightIn = 4.2f * std::cos(0.23f * t) - 1.6f * std::sin(0.49f * t);
                fel->process(leftIn, rightIn, true, true);
                if ((s % 4) == 0) {
                    out.push_back(fel->getLeftOutput());
                    out.push_back(fel->getRightOutput());
                    out.push_back(fel->getSumOutput());
                }
            }
        }
    }

    // Mono-left normalling, mono-right normalling, fractional spacingPolarity=0.5f, high Q & drive at 48 kHz
    fel->setSampleRate(48000.0f);
    fel->setMode(VecOTAFilter::LP4_MODE);
    fel->setCutoff(5.5f);
    fel->setResonance(8.6f);
    fel->setSpacing(0.8f);
    fel->setSpacingPolarity(0.5f);
    fel->setDrive(1.0f);

    for (int normCase = 0; normCase < 2; ++normCase) {
        const bool leftConn = (normCase == 0);
        const bool rightConn = (normCase == 1);
        for (int s = 0; s < 96; ++s) {
            const float sig = 5.0f * std::sin(0.21f * static_cast<float>(s));
            const float leftIn = leftConn ? sig : -9.0f;
            const float rightIn = rightConn ? sig : 9.0f;
            fel->process(leftIn, rightIn, leftConn, rightConn);
            if ((s % 4) == 0) {
                out.push_back(fel->getLeftOutput());
                out.push_back(fel->getRightOutput());
                out.push_back(fel->getSumOutput());
            }
        }
    }

    const std::string path = goldenPath("engine_feline.bin");
    const double maxErr = computeMaxAbsError(path, out);
    MESSAGE("engine_feline.bin max abs error = ", maxErr);
    CHECK(maxErr <= 1e-6);
    valley::test::checkGolden(path, out, 1e-6f);
}

TEST_CASE("Engine Feline: Routing, SUM law, and boundary safety") {
    auto fel = std::make_unique<FelineEngine>(44100.0f);

    // Out-of-range CV indices are safely ignored
    fel->setCV(-1, 0, 5.0f);
    fel->setCV(2, 0, 5.0f);
    fel->setCV(0, -1, 5.0f);
    fel->setCV(0, 5, 5.0f);
    fel->setCVDepth(-1, 0, 1.0f);
    fel->setCVDepth(2, 0, 1.0f);
    fel->setCVDepth(0, -1, 1.0f);
    fel->setCVDepth(0, 5, 1.0f);

    // Mono-left normalling with zero spacing produces identical L/R and SUM == L == R
    fel->setMode(VecOTAFilter::LP4_MODE);
    fel->setCutoff(6.0f);
    fel->setResonance(1.5f);
    fel->setSpacing(0.0f);
    fel->setSpacingPolarity(0.0f);
    fel->setDrive(0.5f);

    for (int s = 0; s < 32; ++s) {
        const float sig = 3.0f * std::sin(0.2f * static_cast<float>(s));
        fel->process(sig, -7.0f, true, false);
        const float l = fel->getLeftOutput();
        const float r = fel->getRightOutput();
        const float sum = fel->getSumOutput();
        CHECK(std::isfinite(l));
        CHECK(std::isfinite(r));
        CHECK(std::isfinite(sum));
        CHECK(l == doctest::Approx(r).epsilon(1e-6));
        CHECK(sum == doctest::Approx((l + r) * 0.5f).epsilon(1e-6));
    }

    // Both disconnected with zero voltages stays finite
    for (int s = 0; s < 16; ++s) {
        fel->process(0.0f, 0.0f, false, false);
        CHECK(std::isfinite(fel->getLeftOutput()));
        CHECK(std::isfinite(fel->getRightOutput()));
        CHECK(std::isfinite(fel->getSumOutput()));
    }
}
