---
id: build
title: Compiler et lier CyNCC
description: Installez CyNNL, choisissez le mode de calcul et liez votre application.
section: Prise en main
parent: overview
order: 1
sourceRevision: 1
---

## Préparer les sources {#source}

Prévoyez une chaîne de compilation C++20 avec un compilateur C, Ninja et CMake 3.25 ou plus récent pour les préréglages au format 6. Sous Windows, ouvrez une invite de commandes développeur x64. Placez CyNNL 0.4.0 et CyNCC côte à côte.

```sh
git clone https://github.com/MrMybal/CyNNL.git
git clone https://github.com/MrMybal/CyNCC.git
cd CyNCC
```

Si vous organisez autrement vos dossiers, ajoutez `-DCYNNL_DIR=...` à la commande de configuration en indiquant le chemin absolu des sources de CyNNL.

## Commencer sur CPU {#cpu}

```sh
cmake --preset cpu-release
cmake --build build/cpu-release --parallel
ctest --test-dir build/cpu-release --output-on-failure
```

CTest doit exécuter `cyncc-tests-cpu`. Ce parcours fonctionne sans GPU ni compilateur de shaders. Avec CMake 3.23 ou 3.24, remplacez la première commande par `cmake -S . -B build/cpu-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCYNCC_ENABLE_VULKAN=OFF`.

## Vulkan et mesures de performances {#gpu}

Utilisez un pilote compatible Vulkan 1.3 et un compilateur `slangc` adapté. Pour choisir un compilateur local, passez `-DCYNNL_SLANGC_PATH=...` et `-DCYNNL_FETCH_SLANG=OFF` à la configuration. Sinon, CyNNL peut télécharger la version prévue du compilateur.

```sh
cmake --preset vk-release
cmake --build build/vk-release --parallel
ctest --test-dir build/vk-release --output-on-failure
./build/vk-release/bench/cyncc-bench --dump-only --dump-images out/ppm
```

Sous Windows, utilisez `cyncc-bench.exe`. Vérifiez [les huit fichiers obtenus](doc:compare#files). Si l’exécutable manque, vérifiez que `CYNCC_BUILD_BENCHMARKS` est actif et que la compilation de CyNNL depuis ses sources fournit `cynnl::vk_headless`.

## Lier une cible du moteur {#link}

Pour une cible existante nommée `my_engine`, placez les deux projets dans `external/`. Configurez le moteur avec `-DCYNCC_ENABLE_VULKAN=OFF` pour utiliser uniquement le CPU.

```cmake
add_subdirectory(external/CyNCC)
target_link_libraries(my_engine PRIVATE cyncc::core)
```

Pour Vulkan, activez cette option et liez `cyncc::vk`, qui inclut `cyncc::core`. Pour utiliser un paquet CyNNL installé, passez `-DCYNCC_USE_INSTALLED_CYNNL=ON` et indiquez son préfixe d’installation dans `CMAKE_PREFIX_PATH`. Sans la cible de calcul sans fenêtre, CMake omet les tests GPU et l’outil de mesure.
