---
id: raster
title: Composite a G-buffer
description: Pack three buffer slices and select the spacing between samples.
section: Rendering
parent: vulkan
order: 5
revision: 1
---

## Input layout {#layout}

Each slice of `RasterCausticsInputs` holds `width × height` consecutive `float4` values in row-major order. The three arrays describe the same pixels. Use the same coordinate system as the photons.

| Buffer | xyz | w |
| --- | --- | --- |
| `gbufferPosRough` | World position | Roughness |
| `gbufferNormalValid` | World normal | 1 for a diffuse receiver, 0 to skip |
| `gbufferAlbedoDepth` | Diffuse RGB albedo | Positive linear depth |

Start with a full-size `float4` output. To add caustics over direct light, initialize that buffer with direct light first. For a separate caustics layer leave `additiveComposite` at its default value of `false`.

```cpp
cyncc::vk::RasterCausticsInputs inputs{};
inputs.width = width;
inputs.height = height;
inputs.gbufferPosRough = positions;
inputs.gbufferNormalValid = normals;
inputs.gbufferAlbedoDepth = materials;
inputs.resolution = cyncc::vk::RasterCausticsResolution::Half;
inputs.additiveComposite = true;
auto status = session.recordRasterCaustics(cmd, inputs, hdr);
if (!status.ok()) return status;
```

## Sampling cost {#stride}

| Resolution | Spacing in x and y | Grid at 1920 × 1080 |
| --- | --- | --- |
| `Full` | 1 pixel | 1920 × 1080 |
| `Half` | 2 pixels | 960 × 540 |
| `Quarter` | 4 pixels | 480 × 270 |

The shader samples near the center of each block. It discards invalid receivers and positions outside the box. Reduced grids use a bilateral upsampling pass. If a thin edge disappears, compare against `Full`. If light spills across a depth boundary, check linear depth before reducing `bilateralDepthSigma`. Increasing `bilateralNormalPower` gives more weight to similar normals.
