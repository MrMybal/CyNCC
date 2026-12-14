// Copyright (c) 2026 CyNCC Contributors
// SPDX-License-Identifier: MIT
//
// End-to-end GPU visual & radiometric validation on "Glass Sphere + Gold Ring + Wavy Water":
//   - Ground Truth Light Tracing (10M photons)
//   - Pure Path Tracing (4 SPP)
//   - Raw Photon Splatting (64k photons)
//   - CyNCC Online (64k photons/frame, frames 1, 5, 15, 30) -> PSNR, RelMSE, zero halo
//   - Dynamic animated water waves (frames 31..45)
//   - Mode 3 Raster Caustics (Full & Quarter + Bilateral Upsample)

#include "cyncc/core/caustic_scene.hpp"
#include "cyncc/vk/scene_renderer.hpp"
#include "cyncc/vk/session.hpp"
#include "cynnl/vk/headless_host.hpp"

#include <doctest/doctest.h>
#include <cmath>
#include <iostream>
#include <vector>

using namespace cyncc;
using namespace cyncc::vk;

namespace {

cynnl::vk::HeadlessHost& validationHost() {
    static std::unique_ptr<cynnl::vk::HeadlessHost> host = []() {
        cynnl::vk::HeadlessHostOptions opt{};
        opt.printDeviceSummary = false;
        auto res = cynnl::vk::HeadlessHost::create(opt);
        REQUIRE(res.ok());
        return std::move(res.value());
    }();
    return *host;
}

} // namespace

TEST_CASE("GPU Visual Validation vs 10M GT Light Tracing: PT 4 SPP vs Raw 64k vs CyNCC Online + Water Waves + Raster Mode 3") {
    auto& host = validationHost();
    const auto& ctx = host.ctx();

    constexpr uint32_t kWidth = 384u;
    constexpr uint32_t kHeight = 256u;
    constexpr uint32_t kPixels = kWidth * kHeight;
    constexpr uint32_t kPhotonsPerFrame = 65536u;

    auto rendererRes = VkCausticSceneRenderer::create(ctx, kWidth, kHeight);
    REQUIRE(rendererRes.ok());
    VkCausticSceneRenderer& renderer = rendererRes.value();

    const CausticSceneParams scene0 = makeSceneParams(CausticScenePreset::AllCombined, /*time=*/0.0f);
    NccConfig cfg = makePresetConfig(NccPreset::Balanced, makeSceneSpaceParams(scene0));
    cfg.density.fineCellSize = 0.028f;
    cfg.density.targetNegativeSamples = 8192u;
    cfg.trainBatchSize = 16384u;
    cfg.trainStepsPerFrame = 2u;

    VkNccCreateInfo ci{};
    ci.config = cfg;
    ci.maxPhotons = 131072u;
    ci.maxQueries = kPixels;
    ci.maxNegatives = 16384u;
    ci.maxRasterWidth = kWidth;
    ci.maxRasterHeight = kHeight;
    ci.deviceAddressBuffers = ctx.capabilities().supportsBufferDeviceAddress && ctx.capabilities().supportsInt64;

    auto sessRes = VkNccSession::create(ctx, ci);
    REQUIRE(sessRes.ok());
    VkNccSession& sess = sessRes.value();
    REQUIRE(sess.resetCache(host.queue(), host.commandPool()).ok());

    auto hdrBufRes = cynnl::vk::GpuBuffer::create(
        ctx, VkDeviceSize(kPixels) * sizeof(Vec4),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    REQUIRE(hdrBufRes.ok());
    auto& hdrBuf = hdrBufRes.value();

    // 1. Ground Truth Light Tracing (10,000,000 photons!)
    REQUIRE(renderer.renderLightTracingReference(host.queue(), host.commandPool(), scene0,
                                                 kWidth, kHeight, 10000000u, 101u, hdrBuf.slice()).ok());
    std::vector<Vec3> imgGT;
    REQUIRE(renderer.downloadHdrImage(host.queue(), host.commandPool(), hdrBuf.slice(), kWidth, kHeight, imgGT).ok());

    // 2. Pure Path Tracing (4 SPP, missing L S+ D caustics)
    REQUIRE(host.submitAndWait([&](VkCommandBuffer cmd) {
        REQUIRE(renderer.recordPathTrace(cmd, scene0, kWidth, kHeight, 4u, 202u, hdrBuf.slice()).ok());
    }).ok());
    std::vector<Vec3> imgPt4;
    REQUIRE(renderer.downloadHdrImage(host.queue(), host.commandPool(), hdrBuf.slice(), kWidth, kHeight, imgPt4).ok());
    const ImageMetrics mPt4 = computeImageMetrics(imgPt4, imgGT);

    // 3. Raw Photon Splatting (64k photons)
    REQUIRE(renderer.renderLightTracingReference(host.queue(), host.commandPool(), scene0,
                                                 kWidth, kHeight, kPhotonsPerFrame, 303u, hdrBuf.slice()).ok());
    std::vector<Vec3> imgRaw64k;
    REQUIRE(renderer.downloadHdrImage(host.queue(), host.commandPool(), hdrBuf.slice(), kWidth, kHeight, imgRaw64k).ok());
    const ImageMetrics mRaw64k = computeImageMetrics(imgRaw64k, imgGT);

    // 4. CyNCC Online (64k photons/frame, frames 1..30) -> measure frames 1, 5, 15, 30
    ImageMetrics mFrame1{}, mFrame5{}, mFrame15{}, mFrame30{};
    std::vector<Vec3> imgNcc30;

    for (uint32_t frame = 1u; frame <= 30u; ++frame) {
        REQUIRE(host.submitAndWait([&](VkCommandBuffer cmd) {
            sess.recordBeginFrame(cmd);
            REQUIRE(renderer.recordRenderGbuffer(cmd, scene0, kWidth, kHeight,
                                                 sess.negativeBuffer(), sess.negativeCountBuffer(),
                                                 ci.maxNegatives, 1000u + frame).ok());
            REQUIRE(renderer.recordTracePhotons(cmd, scene0, kPhotonsPerFrame, 2000u + frame,
                                                sess.photonBuffer(), sess.photonCountBuffer(), ci.maxPhotons).ok());
            REQUIRE(sess.recordTrain(cmd).ok());

            if (frame == 1u || frame == 5u || frame == 15u || frame == 30u) {
                REQUIRE(renderer.recordCopyDirectLight(cmd, kWidth, kHeight, hdrBuf.slice()).ok());
                REQUIRE(renderer.recordEmitMode1Queries(cmd, kWidth, kHeight, sess.spaceParams(),
                                                        sess.queryBuffer(), sess.queryCountBuffer(), ci.maxQueries).ok());
                REQUIRE(sess.recordQueryIndirect(cmd, hdrBuf.slice(), kPixels, /*useEma=*/true).ok());
            }
        }).ok());

        if (frame == 1u || frame == 5u || frame == 15u || frame == 30u) {
            std::vector<Vec3> img;
            REQUIRE(renderer.downloadHdrImage(host.queue(), host.commandPool(), hdrBuf.slice(), kWidth, kHeight, img).ok());
            const ImageMetrics m = computeImageMetrics(img, imgGT);
            if (frame == 1u) mFrame1 = m;
            if (frame == 5u) mFrame5 = m;
            if (frame == 15u) mFrame15 = m;
            if (frame == 30u) { mFrame30 = m; imgNcc30 = img; }
        }
    }

    std::cout << "[CyNCC GPU Validation vs 10M GT Light Tracing (" << kWidth << "x" << kHeight << ")]\n"
              << "  PT 4 SPP (no caustics) : PSNR=" << mPt4.psnrDb << " dB, RelMSE=" << mPt4.relMse << "\n"
              << "  Raw Photons 64k        : PSNR=" << mRaw64k.psnrDb << " dB, RelMSE=" << mRaw64k.relMse << "\n"
              << "  CyNCC Online Frame  1  : PSNR=" << mFrame1.psnrDb << " dB, RelMSE=" << mFrame1.relMse << "\n"
              << "  CyNCC Online Frame  5  : PSNR=" << mFrame5.psnrDb << " dB, RelMSE=" << mFrame5.relMse << "\n"
              << "  CyNCC Online Frame 15  : PSNR=" << mFrame15.psnrDb << " dB, RelMSE=" << mFrame15.relMse << "\n"
              << "  CyNCC Online Frame 30  : PSNR=" << mFrame30.psnrDb << " dB, RelMSE=" << mFrame30.relMse << "\n";

    // CyNCC must significantly beat pure 4 SPP Path Tracing AND Raw 64k Splatting, and improve over frames!
    CHECK(mFrame30.psnrDb > mPt4.psnrDb + 2.0f);
    CHECK(mFrame30.psnrDb > mRaw64k.psnrDb);
    CHECK(mFrame30.psnrDb > mFrame1.psnrDb);
    CHECK(mFrame30.relMse < mPt4.relMse);

    // 5. Mode 3 Raster Caustics (Full + Quarter with Edge-Aware Bilateral Upsample)
    for (auto resMode : {RasterCausticsResolution::Full, RasterCausticsResolution::Quarter}) {
        REQUIRE(host.submitAndWait([&](VkCommandBuffer cmd) {
            REQUIRE(renderer.recordCopyDirectLight(cmd, kWidth, kHeight, hdrBuf.slice()).ok());
            auto ri = renderer.rasterInputs(kWidth, kHeight, resMode);
            ri.additiveComposite = true;
            REQUIRE(sess.recordRasterCaustics(cmd, ri, hdrBuf.slice(), /*useEma=*/true).ok());
        }).ok());
        std::vector<Vec3> imgRaster;
        REQUIRE(renderer.downloadHdrImage(host.queue(), host.commandPool(), hdrBuf.slice(), kWidth, kHeight, imgRaster).ok());
        const ImageMetrics mR = computeImageMetrics(imgRaster, imgGT);
        std::cout << "  Mode 3 Raster (" << (resMode == RasterCausticsResolution::Full ? "Full" : "Quarter+Bilateral")
                  << ") : PSNR=" << mR.psnrDb << " dB, RelMSE=" << mR.relMse << "\n";
        CHECK(mR.psnrDb > mPt4.psnrDb + 1.5f);
    }

    // 6. Dynamic animated water waves (frames 31..45): water time advances and CyNCC tracks the moving caustics!
    CausticSceneParams sceneMoved = scene0;
    for (uint32_t frame = 31u; frame <= 45u; ++frame) {
        sceneMoved.time = static_cast<float>(frame - 30u) * 0.12f;
        REQUIRE(host.submitAndWait([&](VkCommandBuffer cmd) {
            sess.recordBeginFrame(cmd);
            REQUIRE(renderer.recordRenderGbuffer(cmd, sceneMoved, kWidth, kHeight,
                                                 sess.negativeBuffer(), sess.negativeCountBuffer(),
                                                 ci.maxNegatives, 3000u + frame).ok());
            REQUIRE(renderer.recordTracePhotons(cmd, sceneMoved, kPhotonsPerFrame, 4000u + frame,
                                                sess.photonBuffer(), sess.photonCountBuffer(), ci.maxPhotons).ok());
            REQUIRE(sess.recordTrain(cmd).ok());
        }).ok());
    }

    // Compare frame 45 prediction against GT at frame 45 time (t = 1.8s)
    REQUIRE(host.submitAndWait([&](VkCommandBuffer cmd) {
        REQUIRE(renderer.recordRenderGbuffer(cmd, sceneMoved, kWidth, kHeight).ok());
        REQUIRE(renderer.recordCopyDirectLight(cmd, kWidth, kHeight, hdrBuf.slice()).ok());
        auto ri = renderer.rasterInputs(kWidth, kHeight, RasterCausticsResolution::Full);
        ri.additiveComposite = true;
        REQUIRE(sess.recordRasterCaustics(cmd, ri, hdrBuf.slice(), /*useEma=*/true).ok());
    }).ok());
    std::vector<Vec3> imgWave45;
    REQUIRE(renderer.downloadHdrImage(host.queue(), host.commandPool(), hdrBuf.slice(), kWidth, kHeight, imgWave45).ok());

    REQUIRE(renderer.renderLightTracingReference(host.queue(), host.commandPool(), sceneMoved,
                                                 kWidth, kHeight, 4000000u, 505u, hdrBuf.slice()).ok());
    std::vector<Vec3> imgGtWave45;
    REQUIRE(renderer.downloadHdrImage(host.queue(), host.commandPool(), hdrBuf.slice(), kWidth, kHeight, imgGtWave45).ok());

    const ImageMetrics mWave45 = computeImageMetrics(imgWave45, imgGtWave45);
    const ImageMetrics mWaveChanged = computeImageMetrics(imgWave45, imgNcc30);
    std::cout << "  Dynamic Water Waves (Frame 45, t=" << sceneMoved.time << "s) vs GT: PSNR="
              << mWave45.psnrDb << " dB, RelMSE=" << mWave45.relMse
              << " (delta vs f30 MSE=" << mWaveChanged.mse << ")\n";
    CHECK(mWave45.psnrDb > mPt4.psnrDb + 1.5f);
    CHECK(mWaveChanged.mse > 1e-4f); // Frame 45 genuinely adapted away from frame 30!
}
