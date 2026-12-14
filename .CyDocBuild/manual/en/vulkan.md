---
id: vulkan
title: Record a Vulkan frame
description: Size the buffers, initialize the weights and order the commands.
section: Rendering
order: 3
revision: 1
---

## Create a session {#create}

Link `cyncc::vk` and include `<cyncc/vk/session.hpp>`. The following excerpt assumes a function returning `cyncc::Status`, an existing CyNNL Vulkan context `ctx`, a queue and command pool, a scene volume `space` and a nonzero image extent. Keep the context alive through the session's last GPU use.

```cpp
cyncc::vk::VkNccCreateInfo info{};
info.config = cyncc::makePresetConfig(cyncc::NccPreset::Balanced, space);
info.maxPhotons = 65536;
info.maxNegatives = 16384;
info.maxQueries = width * height;
info.maxRasterWidth = width;
info.maxRasterHeight = height;
auto cache = cyncc::vk::VkNccSession::create(ctx, info);
if (!cache.ok()) return cache.status();
auto& session = cache.value();
if (auto st = session.resetCache(queue, pool); !st.ok()) return st;
```

Set `info.deviceAddressBuffers = true` before creation for the [device address path](doc:queries#inline) on compatible hardware. The synchronous reset belongs at initialization. To schedule a later reset in a command buffer, reserve a `StagingRange` using `uploadStagingBytes()` and call `recordResetCache`.

## Order one frame {#frame}

1. Wait until the frame slot is reusable. Call `beginFrame(slot)` and then `recordBeginFrame(cmd)`. The latter clears the photon, negative and query counters.
2. Write `NccPhotonHit` records to `photonBuffer()` and optional candidates to `negativeBuffer()`. Update their count buffers. Keep each write inside its allocation.
3. Make the producer writes visible to compute. Call `recordTrain(cmd)` and check the returned status. This resolves the density targets and records the network updates.
4. Choose [queued or inline evaluation](doc:queries#queue) or [raster evaluation](doc:raster#layout). Submit the command buffer through the host. Synchronize before consuming the output or reusing storage.

## Inspect intermediate data {#inspect}

Use `recordResolveTargetsOnly` in place of training to examine `resolvedTrainCountBuffer()`, `resolvedTrainInputsBuffer()` and `resolvedTrainTargetsBuffer()`. Each sample has six input floats and three target floats. For external shaders, build with `CYNCC_EMBED_SPIRV=OFF`, load the runtime files with `SpirvLibrary::loadDirectory` and supply the library through `info.shaderSource`.
