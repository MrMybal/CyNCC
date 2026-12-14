// Copyright (c) 2026 CyNCC Contributors
// SPDX-License-Identifier: MIT

#include "cyncc/core/density_estimator.hpp"

#include <doctest/doctest.h>
#include <cmath>

using namespace cyncc;

TEST_CASE("Spatial density estimator recovers exact irradiance and clamps fireflies") {
    NccSpaceParams space{};
    space.aabbMin = {-2.0f, -0.1f, -2.0f};
    space.aabbMax = {2.0f, 2.0f, 2.0f};
    space.maxCausticIrradiance = 50.0f;

    NccDensityConfig dcfg{};
    dcfg.fineTableSize = 32768u;
    dcfg.coarseTableSize = 16384u;
    dcfg.fineCellSize = 0.05f;
    dcfg.minFinePhotons = 4u;
    dcfg.maxIrradianceClamp = 50.0f;
    dcfg.maxTrainSamples = 32768u;
    dcfg.targetNegativeSamples = 2048u;
    dcfg.boundaryNegativesPerCell = 2u;

    // Deposit uniform flux over a 1m x 1m square on y = 0 with true irradiance E = 12.0 RGB
    const float patchArea = 1.0f;
    const Vec3 trueE{12.0f, 8.0f, 4.0f};
    constexpr uint32_t kPhotons = 40000u;
    const Vec3 fluxPerPhoton = (trueE * patchArea) / static_cast<float>(kPhotons);

    std::vector<NccPhotonHit> photons;
    photons.reserve(kPhotons);
    uint32_t rng = 12345u;
    for (uint32_t i = 0u; i < kPhotons; ++i) {
        const float x = rand01(rng) - 0.5f;
        const float z = rand01(rng) - 0.5f;
        photons.push_back({{x, 0.0f, z}, kPhotonFlagValid, {0.0f, 1.0f, 0.0f}, 0.0f, fluxPerPhoton, 0.0f});
    }

    // Explicit negative candidates outside the 1m x 1m patch
    std::vector<NccNegativeSample> negCands;
    for (uint32_t i = 0u; i < 1000u; ++i) {
        const float x = 0.8f + rand01(rng) * 0.9f; // well outside [-0.5, 0.5]
        const float z = (rand01(rng) * 2.0f - 1.0f) * 1.5f;
        negCands.push_back({{x, 0.0f, z}, 1u, {0.0f, 1.0f, 0.0f}, 0.0f});
    }

    CpuDensityEstimator est;
    DensityResolveOutput out;
    est.resolve(photons, negCands, space, dcfg, 42ull, out);

    REQUIRE(out.stats.validPhotons == kPhotons);
    REQUIRE(out.stats.positiveSamples > 300u);
    REQUIRE(out.stats.negativeSamples >= 500u);
    CHECK(out.stats.totalSamples == out.stats.positiveSamples + out.stats.negativeSamples);

    // Average positive estimated irradiance should match trueE closely
    double sumR = 0.0, sumG = 0.0, sumB = 0.0;
    for (uint32_t i = 0u; i < out.stats.positiveSamples; ++i) {
        sumR += out.trainTargets[static_cast<size_t>(i) * 3u + 0u];
        sumG += out.trainTargets[static_cast<size_t>(i) * 3u + 1u];
        sumB += out.trainTargets[static_cast<size_t>(i) * 3u + 2u];
    }
    const double meanR = sumR / static_cast<double>(out.stats.positiveSamples);
    const double meanG = sumG / static_cast<double>(out.stats.positiveSamples);
    const double meanB = sumB / static_cast<double>(out.stats.positiveSamples);
    CHECK(meanR == doctest::Approx(trueE.x).epsilon(0.08));
    CHECK(meanG == doctest::Approx(trueE.y).epsilon(0.08));
    CHECK(meanB == doctest::Approx(trueE.z).epsilon(0.08));

    // All negative samples must have target equal to negativeTargetFloor (<= 1e-3)
    for (uint32_t i = out.stats.positiveSamples; i < out.stats.totalSamples; ++i) {
        CHECK(out.trainTargets[static_cast<size_t>(i) * 3u + 0u] == doctest::Approx(dcfg.negativeTargetFloor));
        CHECK(out.trainTargets[static_cast<size_t>(i) * 3u + 1u] == doctest::Approx(dcfg.negativeTargetFloor));
        CHECK(out.trainTargets[static_cast<size_t>(i) * 3u + 2u] == doctest::Approx(dcfg.negativeTargetFloor));
    }

    // Firefly clamp test: inject an extreme outlier photon
    photons.push_back({{0.0f, 0.0f, 0.0f}, kPhotonFlagValid, {0.0f, 1.0f, 0.0f}, 0.0f, {10000.0f, 0.0f, 0.0f}, 0.0f});
    est.resolve(photons, negCands, space, dcfg, 43ull, out);
    CHECK(out.stats.maxEstimatedIrradiance <= dcfg.maxIrradianceClamp + 1e-4f);
}

TEST_CASE("Orientation-compensated voxel surface area is exact on tilted planes") {
    const float s = 0.1f;
    CHECK(voxelSurfaceArea(s, {0.0f, 1.0f, 0.0f}) == doctest::Approx(s * s).epsilon(1e-6f));
    const Vec3 n45 = safeNormalize({1.0f, 1.0f, 0.0f});
    CHECK(voxelSurfaceArea(s, n45) == doctest::Approx((s * s) / std::sqrt(2.0f)).epsilon(1e-5f));
}
