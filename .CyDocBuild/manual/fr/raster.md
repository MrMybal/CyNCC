---
id: raster
title: Composer à partir du G-buffer
description: Préparez trois plages de données et choisissez l’espacement des échantillons.
section: Rendu
parent: vulkan
order: 5
sourceRevision: 1
---

## Disposition des entrées {#layout}

Chaque plage de `RasterCausticsInputs` contient `largeur × hauteur` valeurs `float4` consécutives, ligne par ligne. Les trois tableaux décrivent les mêmes pixels. Utilisez le même repère que pour les photons.

| Tampon | xyz | w |
| --- | --- | --- |
| `gbufferPosRough` | Position dans le monde | Rugosité |
| `gbufferNormalValid` | Normale dans le monde | 1 pour un récepteur diffus, 0 pour l’ignorer |
| `gbufferAlbedoDepth` | Albédo diffus RVB | Profondeur linéaire positive |

Prévoyez une sortie `float4` en pleine résolution. Pour ajouter les caustiques à l’éclairage direct, initialisez ce tampon avec l’éclairage direct. Pour obtenir une couche de caustiques séparée, laissez `additiveComposite` à sa valeur par défaut `false`.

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

## Coût d’échantillonnage {#stride}

| Résolution | Pas en x et en y | Grille à 1920 × 1080 |
| --- | --- | --- |
| `Full` | 1 pixel | 1920 × 1080 |
| `Half` | 2 pixels | 960 × 540 |
| `Quarter` | 4 pixels | 480 × 270 |

Le shader échantillonne près du centre de chaque bloc. Il écarte les récepteurs invalides et les positions hors de la boîte. Pour les grilles réduites, une passe bilatérale reconstruit la pleine résolution. Si un contour fin disparaît, comparez avec `Full`. Si la lumière déborde sur un autre plan, vérifiez la profondeur linéaire avant de réduire `bilateralDepthSigma`. Augmentez `bilateralNormalPower` pour favoriser les normales proches.
