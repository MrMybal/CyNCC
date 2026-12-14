---
id: cpu
title: Train your first cache
description: Run ten frames of the glass scene and read back RGB irradiance.
section: Start here
parent: overview
order: 2
revision: 1
---

## A complete CPU example {#example}

Link this program to [`cyncc::core`](doc:build#link). The scene provides a light, a glass sphere and a diffuse floor. Keep the session alive across frames and replace the two sample lists each time.

```cpp
#include <cyncc/core/caustic_scene.hpp>
#include <cyncc/core/cpu_session.hpp>
#include <iostream>
#include <vector>

int main() {
    using namespace cyncc;
    auto params = makeSceneParams(CausticScenePreset::GlassSphere);
    CausticScene scene(params);
    auto cfg = makePresetConfig(NccPreset::Balanced, makeSceneSpaceParams(params));
    auto cache = CpuNccSession::create(cfg);
    if (!cache.ok()) return 1;

    auto& session = cache.value();
    std::vector<NccPhotonHit> hits;
    std::vector<NccNegativeSample> candidates;
    for (unsigned frame = 0; frame < 10; ++frame) {
        hits.clear();
        candidates.clear();
        scene.traceCausticPhotons(24576, 100 + frame, hits);
        scene.generateFloorNegativeCandidates(4096, 200 + frame, candidates);
        auto result = session.trainFrame(hits, candidates);
        if (!result.ok() || hits.empty()) return 2;
    }
    const auto& p = hits.front();
    auto e = session.queryIrradiance(p.worldPos, p.surfaceNormal);
    std::cout << session.totalTrainSteps() << " | "
              << e.x << " " << e.y << " " << e.z << '\n';
}
```

The first number is the training step count. With `Balanced`, ten populated frames give 20 steps. The remaining values are the RGB irradiance at the first hit in the last frame. That point can be near the edge of the pattern.

## Trace through glass or metal {#optics}

Include `<cyncc/core/optics.hpp>` to build your own photon tracer. Start a glass test with `cauchyIorRgb(CauchyParams::crownGlass())`. It evaluates `n(λ) = A + B / λ²` at 0.650, 0.550 and 0.450 micrometers for red, green and blue. Set `b` to zero to isolate the effect of dispersion.

For each sampled channel, call `scatterDielectric` with the incoming ray direction, outward normal, refractive index and a uniform random sample. Follow `outDir` for both outcomes. Total internal reflection gives a reflected ray. For a metal, use `reflectRay` and weight the flux with `fresnelConductorSchlick`. Record the hit when the path reaches the diffuse floor.

## Bring your own samples {#samples}

- Each `NccPhotonHit` carries `worldPos`, `surfaceNormal` and `fluxRGB`. Use the same scene units as the cache bounds. Keep `kPhotonFlagValid` set on valid hits.
- Supply optional `NccNegativeSample` candidates across the visible floor, including regions outside the spot. Empty cells teach the network where light should fall away.
- Check `result.ok()` before reading `result.value().stepsExecuted` or `lastLoss`. When `setWeightsFrozen(true)` is active, the session skips updates. Use `resetCache()` when replacing the scene.

## Irradiance or radiance {#output}

`queryIrradiance` returns zero outside the configured box. Inside it, apply the material response to the returned irradiance. For a batch, give `queryBatch` one output vector per `NccQuery` in input order. By default it multiplies irradiance by diffuse albedo, divides by π and applies `throughput`. With `kQueryFlagSkipAlbedo` it still applies throughput. Avoid multiplying by the diffuse response twice.
