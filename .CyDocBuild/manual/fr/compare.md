---
id: compare
title: Comparer les rendus de démonstration
description: Interprétez les images de référence et reproduisez la scène localement.
section: Qualité d’image
parent: tuning
order: 7
sourceRevision: 1
---

## Lire la référence {#reference}

```image
{"id":"reference","src":"assets/cyncc_combined_30f.png","compare":"assets/gt_caustics_10M.png","alt":"Détail des caustiques apprises et référence par tracé depuis la lumière","labels":["CyNCC · image 30","10 M de photons"],"controls":"minimal"}
```

Déplacez le séparateur pour comparer la largeur des lignes qui se croisent sous l’eau et la courbe à l’intérieur de l’anneau. Les deux vues partagent la même scène et la même exposition. La référence utilise dix millions de photons. Le cache utilise `Ultra` et 65 536 photons par image pendant 30 images.

## Interpréter le rendu de départ {#baseline}

```image
{"id":"baseline","src":"assets/pt_4spp_no_caustics.png","compare":"assets/raw_photons_64k.png","alt":"Tracé de chemins à quatre échantillons par pixel et passe unique de photons","labels":["Tracé · 4 éch./pixel","65 536 photons"],"controls":"minimal"}
```

La vue par tracé de chemins omet les caustiques. Les photons révèlent les zones où se concentre la lumière. Ces deux passes traitent aussi différemment les matériaux des objets. Concentrez-vous sur le sol pour juger les caustiques. Pour comparer précisément le cache, utilisez la référence ci-dessus.

## Reproduire les images {#files}

Lancez la [commande d’export Vulkan](doc:build#gpu). Ouvrez les fichiers PPM de 960 × 640 pixels du dossier `out/ppm` dans une visionneuse compatible.

| Fichiers | Élément à observer |
| --- | --- |
| `pt_4spp_no_caustics.ppm`, `raw_photons_64k.ppm` | Éclairage de base et impacts individuels |
| `cyncc_combined_30f.ppm`, `gt_caustics_10M.ppm` | Lumière reconstruite et référence |
| `cyncc_glass_dispersion.ppm`, `cyncc_cardioid_ring.ppm` | Réfraction et réflexion séparées |
| `cyncc_water_wave_t1.ppm`, `cyncc_water_wave_t2.ppm` | [Mouvement des vagues](doc:tuning#motion) |

Exécutez `cyncc-bench --iters 20` sans `--dump-only` pour chronométrer les étapes GPU. Comparez séparément le tracé, la résolution des cibles, l’entraînement et les requêtes. Modifier la grille de rastérisation agit surtout sur le coût des requêtes.
