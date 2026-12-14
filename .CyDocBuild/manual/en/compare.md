---
id: compare
title: Compare the benchmark renders
description: Read the reference images and reproduce the scene locally.
section: Image quality
parent: tuning
order: 7
revision: 1
---

## Read the reference {#reference}

```image
{"id":"reference","src":"assets/cyncc_combined_30f.png","compare":"assets/gt_caustics_10M.png","alt":"Caustic detail in the trained cache and a light tracing reference","labels":["CyNCC · frame 30","10M photons"],"controls":"minimal"}
```

Use the divider to compare the width of the crossing lines under the water and the curve inside the ring. Both views use the same scene and exposure. The reference uses ten million photons. The cache uses `Ultra` and 65,536 photons per frame for 30 frames.

## Interpret the baseline {#baseline}

```image
{"id":"baseline","src":"assets/pt_4spp_no_caustics.png","compare":"assets/raw_photons_64k.png","alt":"Path tracing at four samples per pixel and a single photon pass","labels":["Path tracing · 4 spp","65,536 photons"],"controls":"minimal"}
```

The path tracing view omits caustics. The photon view reveals where light concentrates. These two passes also shade the objects differently, so use the floor to judge the caustics. For a closer comparison with the cache, use the reference above.

## Reproduce the images {#files}

Run the [Vulkan dump command](doc:build#gpu). Open the 960 × 640 PPM files in `out/ppm` with a PPM viewer.

| Files | What to inspect |
| --- | --- |
| `pt_4spp_no_caustics.ppm`, `raw_photons_64k.ppm` | Base lighting and individual hits |
| `cyncc_combined_30f.ppm`, `gt_caustics_10M.ppm` | Reconstructed light and reference |
| `cyncc_glass_dispersion.ppm`, `cyncc_cardioid_ring.ppm` | Refraction and reflection separately |
| `cyncc_water_wave_t1.ppm`, `cyncc_water_wave_t2.ppm` | [Movement of the waves](doc:tuning#motion) |

Run `cyncc-bench --iters 20` without `--dump-only` to time the GPU stages. Compare trace, resolve, training and query times separately. Changing the raster grid mainly affects the query stage.
