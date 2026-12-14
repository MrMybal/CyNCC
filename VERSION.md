# CyNCC 0.1.0

[English](VERSION.md) · [Français](VERSION.fr.md) · [README](README.md)

## Initial source distribution

- The C++20 core estimates photon density at two scales and trains a cache from positive and negative samples. It supports CPU queries, weight freezing, resets and network serialization.
- The Vulkan session supports indirect batches, inline Slang evaluation and G-buffer composition with bilateral upsampling.
- The sample scene combines a dispersive glass sphere, a reflective ring and moving water. The benchmark can export each effect separately.
- The [offline manual](Documentation/Documentation.html#/en/overview) includes a standalone CPU example and interactive image comparisons.

## Integration limits

- Online training takes several frames to adapt. The [example measurements](bench/RESULTS.md) depend on the scene and device.
- In this version the wavefront composite shader does a read followed by a write, even when `useAtomicAccum` is set. Use one query per output pixel per pass.
- Device addresses need `bufferDeviceAddress` and `shaderInt64`. Cooperative vectors depend on device support. GPU tests and benchmarks need the CyNNL headless target.
- The CPU path supports headless builds. The image exporter uses Vulkan.

## Issue tracking

Use [GitHub Issues](https://github.com/MrMybal/CyNCC/issues) to check open reports or share a reproducer. Include the preset, backend, resolution and the steps that trigger the problem.
