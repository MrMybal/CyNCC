---
id: build
title: Build and link CyNCC
description: Set up CyNNL, select a backend and link your application.
section: Start here
parent: overview
order: 1
revision: 1
---

## Prepare the source trees {#source}

Use a C++20 toolchain with a C compiler, Ninja and CMake 3.25 or newer for the version 6 presets. On Windows, open an x64 developer prompt. Place CyNNL 0.4.0 and CyNCC next to one another.

```sh
git clone https://github.com/MrMybal/CyNNL.git
git clone https://github.com/MrMybal/CyNCC.git
cd CyNCC
```

For another layout, append `-DCYNNL_DIR=...` to the configure command with the absolute path to the CyNNL source directory.

## CPU first {#cpu}

```sh
cmake --preset cpu-release
cmake --build build/cpu-release --parallel
ctest --test-dir build/cpu-release --output-on-failure
```

CTest should run `cyncc-tests-cpu`. This route needs neither a GPU nor a shader compiler. With CMake 3.23 or 3.24, replace the first command with `cmake -S . -B build/cpu-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCYNCC_ENABLE_VULKAN=OFF`.

## Vulkan and benchmark {#gpu}

Use a Vulkan 1.3 capable driver and a compatible `slangc`. To select a local compiler, pass `-DCYNNL_SLANGC_PATH=...` and `-DCYNNL_FETCH_SLANG=OFF` at configure time. CyNNL can otherwise download its pinned compiler.

```sh
cmake --preset vk-release
cmake --build build/vk-release --parallel
ctest --test-dir build/vk-release --output-on-failure
./build/vk-release/bench/cyncc-bench --dump-only --dump-images out/ppm
```

On Windows, use `cyncc-bench.exe`. Check [the eight output files](doc:compare#files). If the executable is missing, verify that `CYNCC_BUILD_BENCHMARKS` is on and `cynnl::vk_headless` is available from the source build.

## Link a host target {#link}

For an existing target named `my_engine`, place both checkouts inside `external/`. Configure the host with `-DCYNCC_ENABLE_VULKAN=OFF` for CPU only.

```cmake
add_subdirectory(external/CyNCC)
target_link_libraries(my_engine PRIVATE cyncc::core)
```

For Vulkan, enable the option and link `cyncc::vk`, which brings in `cyncc::core`. To consume an installed CyNNL package, use `-DCYNCC_USE_INSTALLED_CYNNL=ON` and set `CMAKE_PREFIX_PATH` to its installation prefix. A package without the headless target skips GPU tests and benchmarks.
