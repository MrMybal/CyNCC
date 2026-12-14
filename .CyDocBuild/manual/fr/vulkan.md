---
id: vulkan
title: Enregistrer une image Vulkan
description: Dimensionnez les tampons, initialisez les poids et ordonnez les commandes.
section: Rendu
order: 3
sourceRevision: 1
---

## Créer une session {#create}

Liez `cyncc::vk` et incluez `<cyncc/vk/session.hpp>`. Cet extrait suppose une fonction qui renvoie `cyncc::Status`, un contexte Vulkan CyNNL `ctx`, une file et un pool de commandes, un volume `space` et une image de dimensions non nulles. Conservez le contexte jusqu’à la fin des traitements GPU de la session.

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

Pour le [mode par adresse GPU](doc:queries#inline), définissez `info.deviceAddressBuffers = true` avant la création sur un matériel compatible. Réservez la remise à zéro synchrone à l’initialisation. Pour la programmer ensuite dans un tampon de commandes, réservez une plage `StagingRange` de taille `uploadStagingBytes()` et appelez `recordResetCache`.

## Ordonner les commandes d’une image {#frame}

1. Attendez de pouvoir réutiliser l’emplacement de l’image. Appelez `beginFrame(slot)` puis `recordBeginFrame(cmd)`. Ce dernier remet à zéro les compteurs de photons, de candidats négatifs et de requêtes.
2. Écrivez les `NccPhotonHit` dans `photonBuffer()` et les éventuels candidats dans `negativeBuffer()`. Mettez leurs compteurs à jour. Respectez la capacité de chaque tampon.
3. Rendez les écritures visibles au calcul GPU. Appelez `recordTrain(cmd)` et vérifiez le statut renvoyé. Cet appel calcule les cibles de densité et enregistre les mises à jour du réseau.
4. Choisissez [l’évaluation par lot ou dans le shader](doc:queries#queue) ou [la rastérisation](doc:raster#layout). Soumettez le tampon de commandes depuis le moteur. Synchronisez les accès avant de lire le résultat ou de réutiliser la mémoire.

## Examiner les données intermédiaires {#inspect}

Appelez `recordResolveTargetsOnly` à la place de l’entraînement pour examiner `resolvedTrainCountBuffer()`, `resolvedTrainInputsBuffer()` et `resolvedTrainTargetsBuffer()`. Chaque échantillon comporte six flottants en entrée et trois en sortie. Pour externaliser les shaders, compilez avec `CYNCC_EMBED_SPIRV=OFF`, chargez les fichiers avec `SpirvLibrary::loadDirectory` et passez la bibliothèque à `info.shaderSource`.
