// Copyright (c) 2026 CyNCC Contributors
// SPDX-License-Identifier: MIT

#include "cyncc/core/caustic_scene.hpp"
#include "cyncc/core/cpu_session.hpp"
#include "cyncc/vk/session.hpp"
#include "cyncc/vk/shader_source.hpp"
#include "cynnl/core/parity.hpp"
#include "cynnl/vk/headless_host.hpp"

#include <doctest/doctest.h>
#include <cmath>
#include <iostream>
#include <vector>

using namespace cyncc;
using namespace cyncc::vk;

namespace {

cynnl::vk::HeadlessHost& sharedHost() {
    static std::unique_ptr<cynnl::vk::HeadlessHost> host = []() {
        cynnl::vk::HeadlessHostOptions opt{};
        opt.printDeviceSummary = true;
        auto res = cynnl::vk::HeadlessHost::create(opt);
        REQUIRE(res.ok());
        return std::move(res.value());
    }();
    return *host;
}

} // namespace

TEST_CASE("CPU vs GPU parity across FP16, DP4a, CoopMat, CoopVec and Mode 2 Inline BDA") {
    auto& host = sharedHost();
    const auto& ctx = host.ctx();
    const auto& caps = ctx.capabilities();

    // Train a small Balanced CPU session on a localized caustic so weights are non-trivial
    NccSpaceParams space{};
    space.aabbMin = {-2.0f, -0.05f, -2.0f};
    space.aabbMax = { 2.0f,  1.50f,  2.0f};
    space.maxCausticIrradiance = 32.0f;

    NccConfig cfg = makePresetConfig(NccPreset::Balanced, space);
    cfg.density.fineCellSize = 0.05f;
    cfg.density.targetNegativeSamples = 1024u;
    cfg.trainBatchSize = 2048u;
    cfg.trainStepsPerFrame = 2u;

    auto cpuRes = CpuNccSession::create(cfg);
    REQUIRE(cpuRes.ok());
    CpuNccSession& cpu = cpuRes.value();

    const CausticScene scene(makeSceneParams(CausticScenePreset::GlassSphere));
    std::vector<NccPhotonHit> hits;
    std::vector<NccNegativeSample> negs;
    for (uint32_t f = 0u; f < 4u; ++f) {
        scene.traceCausticPhotons(8192u, 10ull + f, hits);
        scene.generateFloorNegativeCandidates(1024u, 20ull + f, negs);
        REQUIRE(cpu.trainFrame(hits, negs).ok());
    }

    // Build test query batch (mix of inside-AABB and outside-AABB points)
    constexpr uint32_t kQueryCount = 256u;
    std::vector<NccQuery> queries(kQueryCount);
    uint32_t rng = 777u;
    for (uint32_t i = 0u; i < kQueryCount; ++i) {
        const bool outside = (i % 16u == 0u);
        const float x = outside ? 4.5f : (rand01(rng) * 3.6f - 1.8f);
        const float z = outside ? -4.5f : (rand01(rng) * 3.6f - 1.8f);
        queries[i] = {
            {x, 0.0f, z}, i,
            {0.0f, 1.0f, 0.0f}, kQueryFlagValid,
            {0.75f, 0.72f, 0.68f}, 0.0f,
            {1.0f, 1.0f, 1.0f}, 0.0f
        };
    }

    std::vector<Vec3> cpuRefFp32(kQueryCount);
    cpu.queryBatch(queries, cpuRefFp32, /*useEma=*/true, cynnl::CpuPrecisionMode::Fp32);

    // Upload query buffer once for Mode 2 tests
    auto qBufRes = cynnl::vk::GpuBuffer::create(
        ctx, kQueryCount * sizeof(NccQuery),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    REQUIRE(qBufRes.ok());
    REQUIRE(qBufRes.value().uploadHost(queries.data(), kQueryCount * sizeof(NccQuery)).ok());

    auto outBufRes = cynnl::vk::GpuBuffer::create(
        ctx, kQueryCount * sizeof(Vec4),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    REQUIRE(outBufRes.ok());

    const cynnl::ExecutionBackend backends[] = {
        cynnl::ExecutionBackend::GpuFp16,
        cynnl::ExecutionBackend::GpuDp4a,
        cynnl::ExecutionBackend::GpuCoopMat,
        cynnl::ExecutionBackend::GpuCoopVec
    };

    for (cynnl::ExecutionBackend reqBackend : backends) {
        if (reqBackend == cynnl::ExecutionBackend::GpuDp4a && !caps.supportsDp4a) continue;
        if (reqBackend == cynnl::ExecutionBackend::GpuCoopMat && !caps.canUseCoopMat16x16x16) continue;
        if (reqBackend == cynnl::ExecutionBackend::GpuCoopVec && !caps.supportsCoopVec) continue;

        VkNccCreateInfo ci{};
        ci.config = cfg;
        ci.maxPhotons = 16384u;
        ci.maxQueries = 4096u;
        ci.maxNegatives = 4096u;
        ci.maxRasterWidth = 256u;
        ci.maxRasterHeight = 256u;
        ci.inferBackend = reqBackend;
        ci.trainBackend = cynnl::ExecutionBackend::Auto;
        ci.deviceAddressBuffers = caps.supportsBufferDeviceAddress && caps.supportsInt64;

        auto vkRes = VkNccSession::create(ctx, ci);
        REQUIRE(vkRes.ok());
        VkNccSession& vkSess = vkRes.value();
        REQUIRE(vkSess.uploadFromCpu(host.queue(), host.commandPool(), cpu).ok());

        // Mode 1 Wavefront Indirect parity
        const Vec4 zeroVec{0.0f, 0.0f, 0.0f, 0.0f};
        std::vector<Vec4> zeros(kQueryCount, zeroVec);
        REQUIRE(outBufRes.value().uploadHost(zeros.data(), kQueryCount * sizeof(Vec4)).ok());

        auto st = host.submitAndWait([&](VkCommandBuffer cmd) {
            vkSess.recordBeginFrame(cmd);
            VkBufferCopy qc{0, 0, kQueryCount * sizeof(NccQuery)};
            ctx.table().vkCmdCopyBuffer(cmd, qBufRes.value().handle(), vkSess.queryBuffer().buffer, 1u, &qc);
            ctx.table().vkCmdUpdateBuffer(cmd, vkSess.queryCountBuffer().buffer, 0, sizeof(uint32_t), &kQueryCount);
            ctx.barrierTransferToCompute(cmd);
            REQUIRE(vkSess.recordQueryIndirect(cmd, outBufRes.value().slice(), kQueryCount, /*useEma=*/true).ok());
            ctx.barrierToHost(cmd);
        });
        REQUIRE(st.ok());

        std::vector<Vec4> gpuMode1(kQueryCount);
        REQUIRE(outBufRes.value().downloadHost(gpuMode1.data(), kQueryCount * sizeof(Vec4)).ok());

        // Tolerance scaled for HDR radiance (DP4a int8 has higher quantization tolerance than FP16/CoopMat/CoopVec)
        const float tol = (vkSess.activeInferBackend() == cynnl::ExecutionBackend::GpuDp4a) ? 0.35f : 0.05f;
        float maxDiffM1 = 0.0f;
        for (uint32_t i = 0u; i < kQueryCount; ++i) {
            const float dx = std::fabs(gpuMode1[i].x - cpuRefFp32[i].x);
            const float dy = std::fabs(gpuMode1[i].y - cpuRefFp32[i].y);
            const float dz = std::fabs(gpuMode1[i].z - cpuRefFp32[i].z);
            maxDiffM1 = std::max(maxDiffM1, std::max({dx, dy, dz}));
            if (i % 16u == 0u) {
                CHECK(gpuMode1[i].x == 0.0f);
                CHECK(gpuMode1[i].y == 0.0f);
                CHECK(gpuMode1[i].z == 0.0f);
            }
        }
        MESSAGE("Parity Mode 1 backend=", std::string(cynnl::executionBackendName(vkSess.activeInferBackend())),
                " maxAbsDiff=", maxDiffM1);
        CHECK(maxDiffM1 < tol);

        // Mode 2 Inline Slang (Bound Buffers + BDA, FP16 & CoopVec)
        const bool testCoopVec = (reqBackend == cynnl::ExecutionBackend::GpuCoopVec && vkSess.supportsInlineCoopVec());
        const bool testBda = vkSess.deviceAddressBuffersEnabled();
        for (bool useBda : {false, true}) {
            if (useBda && !testBda) continue;
            st = host.submitAndWait([&](VkCommandBuffer cmd) {
                vkSess.recordBeginFrame(cmd);
                REQUIRE(vkSess.recordInlineEval(cmd, qBufRes.value().slice(), outBufRes.value().slice(),
                                                kQueryCount, testCoopVec, useBda, /*useEma=*/true).ok());
                ctx.barrierToHost(cmd);
            });
            REQUIRE(st.ok());

            std::vector<Vec4> gpuMode2(kQueryCount);
            REQUIRE(outBufRes.value().downloadHost(gpuMode2.data(), kQueryCount * sizeof(Vec4)).ok());

            float maxDiffM2 = 0.0f;
            for (uint32_t i = 0u; i < kQueryCount; ++i) {
                const float dx = std::fabs(gpuMode2[i].x - cpuRefFp32[i].x);
                const float dy = std::fabs(gpuMode2[i].y - cpuRefFp32[i].y);
                const float dz = std::fabs(gpuMode2[i].z - cpuRefFp32[i].z);
                maxDiffM2 = std::max(maxDiffM2, std::max({dx, dy, dz}));
            }
            MESSAGE("Parity Mode 2 (", std::string(testCoopVec ? "CoopVec" : "FP16"),
                    std::string(useBda ? "+BDA" : "+Buffers"), ") maxAbsDiff=", maxDiffM2);
            CHECK(maxDiffM2 < 0.05f);
        }
    }
}

TEST_CASE("SpirvLibrary external shader loading, StagingRange non-blocking reset & weightsFrozen") {
    auto& host = sharedHost();
    const auto& ctx = host.ctx();

    // Load SPIR-V files from disk (verifies CYNCC_EMBED_SPIRV=OFF workflow)
    SpirvLibrary lib;
    auto loaded = lib.loadDirectory(CYNCC_SPIRV_DIR, /*requireAll=*/true);
    REQUIRE(loaded.ok());
    CHECK(loaded.value() == spirvPrograms().size());

    NccConfig cfg = makePresetConfig(NccPreset::Lite);
    VkNccCreateInfo ci{};
    ci.config = cfg;
    ci.maxPhotons = 8192u;
    ci.maxQueries = 4096u;
    ci.maxNegatives = 2048u;
    ci.maxRasterWidth = 128u;
    ci.maxRasterHeight = 128u;
    ci.shaderSource = &lib;

    auto vkRes = VkNccSession::create(ctx, ci);
    REQUIRE(vkRes.ok());
    VkNccSession& sess = vkRes.value();

    // Test non-blocking StagingRange reset
    const uint64_t upBytes = sess.uploadStagingBytes();
    REQUIRE(upBytes > 0ull);
    auto stageBuf = cynnl::vk::GpuBuffer::create(
        ctx, upBytes,
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    REQUIRE(stageBuf.ok());

    void* mapped = nullptr;
    REQUIRE(ctx.table().vkMapMemory(ctx.device(), stageBuf.value().memory(), 0, upBytes, 0, &mapped) == VK_SUCCESS);
    cynnl::vk::StagingRange range{stageBuf.value().slice(), mapped};
    auto st = host.submitAndWait([&](VkCommandBuffer cmd) {
        REQUIRE(sess.recordResetCache(cmd, range, 7777ull).ok());
    });
    ctx.table().vkUnmapMemory(ctx.device(), stageBuf.value().memory());
    REQUIRE(st.ok());
    CHECK(sess.frameIndex() == 0ull);

    // Test weightsFrozen skips GPU training cleanly
    sess.setWeightsFrozen(true);
    CHECK(sess.weightsFrozen());
    st = host.submitAndWait([&](VkCommandBuffer cmd) {
        sess.recordBeginFrame(cmd);
        REQUIRE(sess.recordTrain(cmd).ok());
    });
    REQUIRE(st.ok());
    auto steps = sess.readTotalTrainSteps(host.queue(), host.commandPool());
    REQUIRE(steps.ok());
    CHECK(steps.value() == 0ull);
}
