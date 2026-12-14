---
id: tuning
title: Tune detail and motion
description: Adjust density, model capacity and temporal response one variable at a time.
section: Image quality
order: 6
revision: 1
---

## Start with a preset {#presets}

Call `makePresetConfig` with the smallest box enclosing the receivers throughout the motion. A box that clips the floor produces a hard boundary. Start with `Balanced`. Compare the same camera and photon budget before changing model size.

| Preset | Levels × features | Hash size | Normal | Layers × width | Steps/frame | Cell size |
| --- | --- | --- | --- | --- | --- | --- |
| `Lite` | 8 × 2 | 2¹³ | XYZ | 2 × 16 | 1 | 0.030 |
| `Balanced` | 10 × 2 | 2¹⁴ | SH | 2 × 32 | 2 | 0.025 |
| `Ultra` | 12 × 2 | 2¹⁵ | SH | 3 × 64 | 2 | 0.022 |

SH denotes spherical harmonics. Cell size uses world units. The grid for photon density and the learned position encoding have separate settings.

## Recover a thin highlight {#detail}

First inspect the [raw hits](doc:overview#inputs). If the pattern is sparse, increase the photon budget before shrinking `density.fineCellSize`. Below `minFinePhotons`, the estimator draws on a coarser grid with twice the cell width. If bright peaks flatten, compare the training clamp `density.maxIrradianceClamp` and the output limit `space.maxCausticIrradiance`.

## Diagnose trails {#motion}

```image
{"id":"waves","src":"assets/cyncc_water_wave_t1.png","compare":"assets/cyncc_water_wave_t2.png","alt":"Two positions of the caustic bands beneath moving water","labels":["0.00 s","1.50 s"],"controls":"minimal"}
```

Follow the bright ridge left of center as the surface moves. If an old position remains lit, supply negative candidates there and check that training is active. Compare a CPU query with `useEma=false` to the smoothed result. If the current weights react faster, try lowering `emaDecay` slightly and watch for flicker. Keep the session across ordinary animation. Reset it on a scene replacement.
