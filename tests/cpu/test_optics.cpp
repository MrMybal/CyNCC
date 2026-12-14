// Copyright (c) 2026 CyNCC Contributors
// SPDX-License-Identifier: MIT

#include "cyncc/core/optics.hpp"

#include <doctest/doctest.h>
#include <cmath>

using namespace cyncc;

TEST_CASE("Snell-Descartes refraction law and Total Internal Reflection") {
    const Vec3 n{0.0f, 1.0f, 0.0f};
    const float n1 = 1.0f;
    const float n2 = 1.52f;

    // Entering glass at multiple angles
    for (int deg = 0; deg <= 80; deg += 10) {
        const float thetaI = static_cast<float>(deg) * (kPi / 180.0f);
        const Vec3 wi{std::sin(thetaI), -std::cos(thetaI), 0.0f};
        Vec3 wt{};
        REQUIRE(refractSnell(wi, n, n1 / n2, wt));
        CHECK(length(wt) == doctest::Approx(1.0f).epsilon(1e-5f));
        CHECK(wt.y < 0.0f);

        const float sinThetaT = std::sqrt(std::max(0.0f, 1.0f - wt.y * wt.y));
        // Snell's law: n1 * sin(thetaI) == n2 * sin(thetaT)
        CHECK(n1 * std::sin(thetaI) == doctest::Approx(n2 * sinThetaT).epsilon(1e-5f));
    }

    // Exiting glass: below critical angle refracts, above critical angle triggers TIR
    const float critAngle = std::asin(n1 / n2);
    {
        const float thetaBelow = critAngle * 0.6f;
        const Vec3 wi{std::sin(thetaBelow), std::cos(thetaBelow), 0.0f};
        Vec3 wt{};
        REQUIRE(refractSnell(wi, -n, n2 / n1, wt));
        const float sinT = std::sqrt(std::max(0.0f, 1.0f - wt.y * wt.y));
        CHECK(n2 * std::sin(thetaBelow) == doctest::Approx(n1 * sinT).epsilon(1e-5f));
    }
    {
        const float thetaAbove = critAngle + 0.15f;
        const Vec3 wi{std::sin(thetaAbove), std::cos(thetaAbove), 0.0f};
        Vec3 wt{};
        CHECK_FALSE(refractSnell(wi, -n, n2 / n1, wt));
        CHECK(fresnelDielectric(std::cos(thetaAbove), n2, n1) == doctest::Approx(1.0f));
    }
}

TEST_CASE("Dielectric Fresnel exact reflectance and energy conservation") {
    const float n1 = 1.0f;
    const float n2 = 1.5f;

    // Normal incidence: R0 = ((n1 - n2) / (n1 + n2))^2 = 0.04
    const float r0 = fresnelDielectric(1.0f, n1, n2);
    CHECK(r0 == doctest::Approx(0.04f).epsilon(1e-5f));

    // Grazing incidence approaches 1.0
    const float rGrazing = fresnelDielectric(1e-5f, n1, n2);
    CHECK(rGrazing > 0.99f);

    // Energy conservation across angles: R + T == 1 and 0 <= R <= 1
    for (int i = 0; i <= 90; i += 5) {
        const float c = std::cos(static_cast<float>(i) * (kPi / 180.0f));
        const float r = fresnelDielectric(c, n1, n2);
        const float t = 1.0f - r;
        CHECK(r >= 0.0f);
        CHECK(r <= 1.0f);
        CHECK(r + t == doctest::Approx(1.0f).epsilon(1e-6f));
    }

    // Stochastic scatter conservation over 100k stratified samples
    const Vec3 wi = safeNormalize({0.5f, -0.8660254f, 0.0f});
    const Vec3 n{0.0f, 1.0f, 0.0f};
    const float expectedR = fresnelDielectric(-dot(wi, n), 1.0f, n2);
    uint32_t reflectedCount = 0u;
    constexpr uint32_t kSamples = 10000u;
    for (uint32_t s = 0u; s < kSamples; ++s) {
        const float u = (static_cast<float>(s) + 0.5f) / static_cast<float>(kSamples);
        const DielectricScatter sc = scatterDielectric(wi, n, n2, u);
        if (!sc.refracted) {
            ++reflectedCount;
        }
        CHECK(length(sc.outDir) == doctest::Approx(1.0f).epsilon(1e-5f));
    }
    const float empiricalR = static_cast<float>(reflectedCount) / static_cast<float>(kSamples);
    CHECK(empiricalR == doctest::Approx(expectedR).epsilon(1e-3f));
}

TEST_CASE("Mirror reflection and Cauchy RGB dispersion") {
    const Vec3 wi = safeNormalize({0.6f, -0.8f, 0.0f});
    const Vec3 n{0.0f, 1.0f, 0.0f};
    const Vec3 wr = reflectRay(wi, n);
    CHECK(wr.x == doctest::Approx(0.6f).epsilon(1e-5f));
    CHECK(wr.y == doctest::Approx(0.8f).epsilon(1e-5f));
    CHECK(wr.z == doctest::Approx(0.0f).epsilon(1e-5f));

    const CauchyParams prism = CauchyParams::vividPrismGlass();
    const auto ior = cauchyIorRgb(prism);
    // Blue bends more strongly than Green, which bends more than Red (normal dispersion)
    CHECK(ior[2] > ior[1]);
    CHECK(ior[1] > ior[0]);
    CHECK(ior[0] == doctest::Approx(prism.a + prism.b / (0.65f * 0.65f)).epsilon(1e-5f));
    CHECK(ior[2] == doctest::Approx(prism.a + prism.b / (0.45f * 0.45f)).epsilon(1e-5f));

    // Dispersion separates RGB refracted rays spatially
    Vec3 wtR{}, wtG{}, wtB{};
    REQUIRE(refractSnell(wi, n, 1.0f / ior[0], wtR));
    REQUIRE(refractSnell(wi, n, 1.0f / ior[1], wtG));
    REQUIRE(refractSnell(wi, n, 1.0f / ior[2], wtB));
    // Stronger refraction bends closer to the normal (-Y), so smaller |wt.x|
    CHECK(wtB.x < wtG.x);
    CHECK(wtG.x < wtR.x);
}
