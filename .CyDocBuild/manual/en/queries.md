---
id: queries
title: Evaluate a queue or a single hit
description: Choose wavefront accumulation or call the public Slang module from your shader.
section: Rendering
parent: vulkan
order: 4
revision: 1
---

## Wavefront queues {#queue}

After [starting the frame](doc:vulkan#frame), write one `NccQuery` per diffuse hit to `queryBuffer()` and publish the count in `queryCountBuffer()`. Set `pixelIndex = y * width + x` and supply the world position, normal, diffuse albedo and path throughput. Initialize `hdr` as a storage buffer with one `float4` per pixel.

```cpp
auto status = session.recordQueryIndirect(cmd, hdr, width * height, true);
if (!status.ok()) return status;
```

The third argument is the output pixel capacity. The fourth selects the exponential moving average (EMA) of the weights. The pass culls out-of-bounds hits and adds valid contributions to RGB, preserving alpha.

```callout
{"type":"warning","title":"One writer per pixel","body":"The composite shader reads and writes a pixel without an atomic add. Even with `useAtomicAccum` set, merge duplicate indices first or split them into synchronized passes."}
```

## Inline Slang {#inline}

Add both projects’ `shaders/public` folders to the Slang module search path. With device addresses enabled, pass `session.deviceDataAddress()` to the shader after `recordBeginFrame` has populated the device data. Verify that the address is nonzero.

```hlsl
import cyncc;

float3 sampleCaustic(float3 p, float3 n, float3 albedo, uint64_t address)
{
    NccDeviceData data = cynccLoadDeviceData(address);
    return cynccEvalInlineDevice(p, n, albedo, data);
}
```

The result already includes albedo and, by default, division by π. Apply only the remaining path weight. For a renderer with bound buffers, use `inlineWeights()` and `cynccEvalInline`. To evaluate an array of hits separately, `recordInlineEval` writes one `float4` per sample. Check `supportsInlineCoopVec()` before selecting `cyncc_coopvec`.
