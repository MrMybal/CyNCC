---
id: overview
title: How CyNCC renders caustics
description: Follow the light from a specular surface to the diffuse point you shade.
section: Start here
order: 0
revision: 1
---

Look at the arc inside the gold ring and the thin lines under the water. Light reaches these parts of the floor after a reflection or a refraction. These concentrated patches of light are **caustics**.

```image
{"id":"floor","src":"assets/raw_photons_64k.png","compare":"assets/cyncc_combined_30f.png","alt":"Photon hits and the reconstructed pattern on a checkerboard floor","labels":["Raw photons","CyNCC · frame 30"],"controls":"minimal"}
```

Move the divider across the ring. On one side each colored dot is a photon contribution from a single frame. On the other, the cache has learned the shape of the arc over 30 frames.

## What the renderer supplies {#inputs}

Trace photons from a light through one or more specular events to a diffuse receiver. Store the hit position, surface normal and RGB flux. CyNCC groups hits in space, estimates irradiance and trains a small CyNNL network. At shading time the network takes a world position and a normal. The material can then apply its diffuse response.

```callout
{"type":"tip","title":"Count each light path once","body":"If the path tracer already estimates the same light → specular → diffuse paths, exclude that contribution before adding the cache. Keep direct lighting and unrelated indirect paths."}
```

## Choose a starting point {#paths}

- [Build the library](doc:build#cpu) and [run a glass sphere on the CPU](doc:cpu#example) without a GPU.
- [Record a Vulkan frame](doc:vulkan#frame) and shade [a query queue or a single hit](doc:queries#queue).
- [Use the G-buffer](doc:raster#layout) in a deferred renderer.
- [Compare the images](doc:compare#reference) and [tune the cache](doc:tuning#presets).
