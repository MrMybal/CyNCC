// Copyright (c) 2026 CyNCC Contributors
// SPDX-License-Identifier: MIT

#include "cyncc/core/caustic_scene.hpp"
#include "cyncc/core/cpu_session.hpp"
#include "cynnl/core/executor.hpp"
#include "cynnl/core/host_allocator.hpp"

#include <doctest/doctest.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>

using namespace cyncc;

TEST_CASE("Negative sampling prevents light leakage (< 1e-3) outside caustic zone") {
    NccSpaceParams space{};
    space.aabbMin = {-2.5f, -0.05f, -2.5f};
    space.aabbMax = {2.5f, 1.5f, 2.5f};
    space.maxCausticIrradiance = 40.0f;

    NccConfig cfg = makePresetConfig(NccPreset::Balanced, space);
    cfg.density.fineCellSize = 0.04f;
    cfg.density.targetNegativeSamples = 4096u;
    cfg.trainBatchSize = 4096u;
    cfg.trainStepsPerFrame = 2u;

    auto sessRes = CpuNccSession::create(cfg);
    REQUIRE(sessRes.ok());
    CpuNccSession& sess = sessRes.value();

    // Compact bright circular caustic spot centered at (0, 0, 0), radius 0.25
    const float spotRadius = 0.25f;
    const float spotArea = kPi * spotRadius * spotRadius;
    const Vec3 spotIrradiance{18.0f, 14.0f, 10.0f};
    constexpr uint32_t kPhotons = 16384u;
    const Vec3 fluxPerPhoton = (spotIrradiance * spotArea) / static_cast<float>(kPhotons);

    std::vector<NccPhotonHit> photons(kPhotons);
    std::vector<NccNegativeSample> negatives(6000u);

    for (uint32_t frame = 0u; frame < 18u; ++frame) {
        uint32_t rng = wangHash(frame * 9187u + 17u);
        for (uint32_t i = 0u; i < kPhotons; ++i) {
            const float r = spotRadius * std::sqrt(rand01(rng));
            const float phi = kTwoPi * rand01(rng);
            photons[i] = {{r * std::cos(phi), 0.0f, r * std::sin(phi)},
                          kPhotonFlagValid, {0.0f, 1.0f, 0.0f}, 0.0f, fluxPerPhoton, 0.0f};
        }
        for (uint32_t i = 0u; i < negatives.size(); ++i) {
            const float x = (rand01(rng) * 2.0f - 1.0f) * 2.2f;
            const float z = (rand01(rng) * 2.0f - 1.0f) * 2.2f;
            negatives[i] = {{x, 0.0f, z}, 1u, {0.0f, 1.0f, 0.0f}, 0.0f};
        }
        auto tr = sess.trainFrame(photons, negatives);
        REQUIRE(tr.ok());
    }

    // Center of caustic must be bright and close to target
    const Vec3 centerIrr = sess.queryIrradiance({0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, /*useEma=*/true);
    CHECK(centerIrr.x > 10.0f);
    CHECK(centerIrr.y > 7.5f);
    CHECK(centerIrr.z > 5.0f);

    // Far outside the caustic spot (r >= 0.8), irradiance MUST be < 1e-3 (zero glowing halo!)
    double sumLeak = 0.0;
    uint32_t probeCount = 0u;
    for (int ix = -4; ix <= 4; ++ix) {
        for (int iz = -4; iz <= 4; ++iz) {
            const float x = static_cast<float>(ix) * 0.45f;
            const float z = static_cast<float>(iz) * 0.45f;
            if (std::sqrt(x * x + z * z) < 0.85f) {
                continue;
            }
            const Vec3 e = sess.queryIrradiance({x, 0.0f, z}, {0.0f, 1.0f, 0.0f}, /*useEma=*/true);
            sumLeak += static_cast<double>(e.x + e.y + e.z) / 3.0;
            ++probeCount;
        }
    }
    REQUIRE(probeCount > 20u);
    const double meanLeak = sumLeak / static_cast<double>(probeCount);
    MESSAGE("Mean far-field caustic leakage: ", meanLeak);
    CHECK(meanLeak < 1e-3);

    // Outside AABB must be strictly 0.0 (culled before MLP)
    const Vec3 outAabb = sess.queryIrradiance({5.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f});
    CHECK(outAabb.x == 0.0f);
    CHECK(outAabb.y == 0.0f);
    CHECK(outAabb.z == 0.0f);
}

TEST_CASE("CpuNccSession converges on dispersive Glass Sphere and Gold Ring cardioid") {
    // 1. Dispersive Glass Sphere
    {
        const CausticSceneParams sp = makeSceneParams(CausticScenePreset::GlassSphere);
        const CausticScene scene(sp);
        NccConfig cfg = makePresetConfig(NccPreset::Balanced, makeSceneSpaceParams(sp));
        cfg.density.fineCellSize = 0.035f;
        cfg.density.targetNegativeSamples = 4096u;
        cfg.trainBatchSize = 4096u;
        cfg.trainStepsPerFrame = 2u;

        auto sessRes = CpuNccSession::create(cfg);
        REQUIRE(sessRes.ok());
        CpuNccSession& sess = sessRes.value();

        std::vector<NccPhotonHit> hits;
        std::vector<NccNegativeSample> negs;
        float firstLoss = 0.0f;
        float lastLoss = 0.0f;
        Vec3 peakPos{0.0f, 0.0f, 0.0f};
        float peakFlux = 0.0f;

        for (uint32_t f = 0u; f < 10u; ++f) {
            scene.traceCausticPhotons(24576u, 100ull + f, hits);
            scene.generateFloorNegativeCandidates(4096u, 200ull + f, negs);
            REQUIRE(hits.size() > 5000u);
            if (f == 0u) {
                // Find centroid of photon hits (rough caustic peak zone)
                Vec3 sumP{0.0f, 0.0f, 0.0f};
                for (const auto& h : hits) {
                    sumP += h.worldPos;
                    peakFlux += h.fluxRGB.x + h.fluxRGB.y + h.fluxRGB.z;
                }
                peakPos = sumP / static_cast<float>(hits.size());
            }
            auto res = sess.trainFrame(hits, negs);
            REQUIRE(res.ok());
            if (f == 0u) firstLoss = res.value().lastLoss;
            lastLoss = res.value().lastLoss;
        }
        MESSAGE("Glass Sphere CPU loss: first=", firstLoss, " last=", lastLoss, " totalFlux=", peakFlux);
        CHECK(lastLoss < firstLoss);

        // Scan around photon centroid to verify strong caustic peak learned
        float maxPredicted = 0.0f;
        for (int dx = -6; dx <= 6; ++dx) {
            for (int dz = -6; dz <= 6; ++dz) {
                const Vec3 p{peakPos.x + dx * 0.04f, 0.0f, peakPos.z + dz * 0.04f};
                const Vec3 e = sess.queryIrradiance(p, {0.0f, 1.0f, 0.0f});
                maxPredicted = std::max(maxPredicted, std::max({e.x, e.y, e.z}));
            }
        }
        MESSAGE("Glass Sphere learned peak irradiance: ", maxPredicted);
        CHECK(maxPredicted > 2.0f);
    }

    // 2. Polished Gold Ring Cardioid
    {
        const CausticSceneParams sp = makeSceneParams(CausticScenePreset::GoldRing);
        const CausticScene scene(sp);
        NccConfig cfg = makePresetConfig(NccPreset::Balanced, makeSceneSpaceParams(sp));
        cfg.density.fineCellSize = 0.035f;
        cfg.density.targetNegativeSamples = 4096u;
        cfg.trainBatchSize = 4096u;
        cfg.trainStepsPerFrame = 2u;

        auto sessRes = CpuNccSession::create(cfg);
        REQUIRE(sessRes.ok());
        CpuNccSession& sess = sessRes.value();

        std::vector<NccPhotonHit> hits;
        std::vector<NccNegativeSample> negs;
        for (uint32_t f = 0u; f < 10u; ++f) {
            scene.traceCausticPhotons(24576u, 500ull + f, hits);
            scene.generateFloorNegativeCandidates(4096u, 600ull + f, negs);
            REQUIRE(hits.size() > 2000u);
            auto res = sess.trainFrame(hits, negs);
            REQUIRE(res.ok());
        }

        // Cardioid sits inside the ring (r < ringInnerRadius) and is golden (R > G > B)
        float maxR = 0.0f, maxG = 0.0f, maxB = 0.0f;
        for (int dx = -8; dx <= 8; ++dx) {
            for (int dz = -8; dz <= 8; ++dz) {
                const Vec3 p{dx * 0.07f, 0.0f, dz * 0.07f};
                if (length(p) > sp.ringInnerRadius) continue;
                const Vec3 e = sess.queryIrradiance(p, {0.0f, 1.0f, 0.0f});
                maxR = std::max(maxR, e.x);
                maxG = std::max(maxG, e.y);
                maxB = std::max(maxB, e.z);
            }
        }
        MESSAGE("Gold Ring cardioid peak RGB: ", maxR, ", ", maxG, ", ", maxB);
        CHECK(maxR > 1.5f);
        CHECK(maxR > maxB); // Gold tint reflected onto floor
    }
}

TEST_CASE("Seeded photon hits keep emission order when chunks finish in reverse") {
    struct ReverseExecutor final : cynnl::IParallelExecutor {
        void run(uint32_t count, TaskFn task, void* context) override {
            for (uint32_t i = count; i > 0u; --i) task(context, i - 1u);
        }
        uint32_t concurrency() const noexcept override { return workers; }
        uint32_t workers = 1u;
    } executor;
    struct RestoreExecutor {
        cynnl::IParallelExecutor* previous = cynnl::parallelExecutor();
        ~RestoreExecutor() { cynnl::setParallelExecutor(previous); }
    } restore;
    cynnl::setParallelExecutor(&executor);

    CausticScene scene;
    std::vector<NccPhotonHit> serial, reversed;
    scene.traceCausticPhotons(4099u, 42u, serial);
    executor.workers = 4u;
    scene.traceCausticPhotons(4099u, 42u, reversed);

    REQUIRE_FALSE(serial.empty());
    REQUIRE(serial.size() == reversed.size());
    const auto sameHit = [](const NccPhotonHit& a, const NccPhotonHit& b) {
        const auto same = [](Vec3 u, Vec3 v) { return u.x == v.x && u.y == v.y && u.z == v.z; };
        return a.flags == b.flags && same(a.worldPos, b.worldPos) &&
               same(a.surfaceNormal, b.surfaceNormal) && same(a.fluxRGB, b.fluxRGB);
    };
    CHECK(std::equal(serial.begin(), serial.end(), reversed.begin(), sameHit));
}

TEST_CASE("Dynamic adaptation when Glass Sphere moves + weightsFrozen + resetCache") {
    CausticSceneParams sp = makeSceneParams(CausticScenePreset::GlassSphere);
    sp.sphereCenter = {-0.8f, 0.52f, 0.1f};
    sp.lightPos = {-0.8f, 2.5f, 0.1f}; // Directly above sphere A -> caustic right below (-0.8, 0, 0.1)

    NccConfig cfg = makePresetConfig(NccPreset::Balanced, makeSceneSpaceParams(sp));
    cfg.density.fineCellSize = 0.04f;
    cfg.density.targetNegativeSamples = 3072u;
    cfg.trainBatchSize = 4096u;
    cfg.trainStepsPerFrame = 2u;
    cfg.emaDecay = 0.80f; // Responsive EMA for dynamic motion test

    auto sessRes = CpuNccSession::create(cfg);
    REQUIRE(sessRes.ok());
    CpuNccSession& sess = sessRes.value();

    std::vector<NccPhotonHit> hits;
    std::vector<NccNegativeSample> negs;

    // Phase A: sphere at (-0.8, 0.52, 0.1)
    CausticScene sceneA(sp);
    for (uint32_t f = 0u; f < 10u; ++f) {
        sceneA.traceCausticPhotons(16384u, 1000ull + f, hits);
        sceneA.generateFloorNegativeCandidates(4096u, 2000ull + f, negs);
        REQUIRE(sess.trainFrame(hits, negs).ok());
    }
    const float peakA_before = luminance(sess.queryIrradiance({-0.8f, 0.0f, 0.1f}, {0.0f, 1.0f, 0.0f}));
    const float peakB_before = luminance(sess.queryIrradiance({0.8f, 0.0f, 0.1f}, {0.0f, 1.0f, 0.0f}));
    CHECK(peakA_before > 3.0f);
    CHECK(peakB_before < 0.05f);

    // Freeze weights check
    sess.setWeightsFrozen(true);
    const uint64_t stepsBeforeFreeze = sess.totalTrainSteps();
    auto frozenRes = sess.trainFrame(hits, negs);
    REQUIRE(frozenRes.ok());
    CHECK(frozenRes.value().stepsExecuted == 0u);
    CHECK(sess.totalTrainSteps() == stepsBeforeFreeze);
    sess.setWeightsFrozen(false);

    // Phase B: smoothly move the glass sphere + light from x = -0.8 to x = +0.8 (dynamic motion!)
    constexpr uint32_t kMoveFrames = 20u;
    constexpr uint32_t kSettleFrames = 15u;
    for (uint32_t f = 0u; f < kMoveFrames + kSettleFrames; ++f) {
        const float alpha = std::min(1.0f, static_cast<float>(f + 1u) / static_cast<float>(kMoveFrames));
        const float curX = -0.8f + 1.6f * alpha;
        sp.sphereCenter = {curX, 0.52f, 0.1f};
        sp.lightPos = {curX, 2.5f, 0.1f};
        CausticScene sceneMove(sp);
        sceneMove.traceCausticPhotons(16384u, 3000ull + f, hits);
        sceneMove.generateFloorNegativeCandidates(4096u, 4000ull + f, negs);
        REQUIRE(sess.trainFrame(hits, negs).ok());
    }
    const float peakA_after = luminance(sess.queryIrradiance({-0.8f, 0.0f, 0.1f}, {0.0f, 1.0f, 0.0f}));
    const float peakB_after = luminance(sess.queryIrradiance({0.8f, 0.0f, 0.1f}, {0.0f, 1.0f, 0.0f}));
    MESSAGE("Motion adaptation: A ", peakA_before, " -> ", peakA_after, " | B ", peakB_before, " -> ", peakB_after);
    CHECK(peakB_after > 3.0f);
    CHECK(peakA_after < peakA_before * 0.15f);

    // Reset cache restores step count to 0
    REQUIRE(sess.resetCache(999ull).ok());
    CHECK(sess.frameIndex() == 0ull);
    CHECK(sess.totalTrainSteps() == 0ull);
}

TEST_CASE("Cyngine host conventions: custom IParallelExecutor and host allocator") {
    struct CountingExecutor final : cynnl::IParallelExecutor {
        std::atomic<uint32_t> calls{0u};
        void run(uint32_t taskCount, TaskFn task, void* context) override {
            calls.fetch_add(1u, std::memory_order_relaxed);
            for (uint32_t i = 0u; i < taskCount; ++i) {
                task(context, i);
            }
        }
        uint32_t concurrency() const noexcept override { return 4u; }
    };

    CountingExecutor exec;
    cynnl::setParallelExecutor(&exec);

    NccConfig cfg = makePresetConfig(NccPreset::Lite);
    auto sessRes = CpuNccSession::create(cfg);
    REQUIRE(sessRes.ok());

    std::vector<NccQuery> queries(4096u);
    for (uint32_t i = 0u; i < 4096u; ++i) {
        queries[i] = {{0.0f, 0.0f, 0.0f}, i, {0.0f, 1.0f, 0.0f}, kQueryFlagValid, {0.8f, 0.8f, 0.8f}, 0.0f, {1.0f, 1.0f, 1.0f}, 0.0f};
    }
    std::vector<Vec3> out(4096u);
    sessRes.value().queryBatch(queries, out);
    CHECK(exec.calls.load() > 0u);

    cynnl::setParallelExecutor(nullptr);
}
