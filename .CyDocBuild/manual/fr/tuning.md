---
id: tuning
title: Régler les détails et le mouvement
description: Ajustez séparément la densité, la capacité du réseau et la réponse temporelle.
section: Qualité d’image
order: 6
sourceRevision: 1
---

## Choisir un préréglage {#presets}

Appelez `makePresetConfig` avec la plus petite boîte qui englobe les récepteurs pendant tout le mouvement. Une boîte qui coupe le sol crée une démarcation nette. Commencez par `Balanced`. Gardez la caméra et le budget de photons identiques pour comparer les tailles de réseau.

| Préréglage | Niveaux × attributs | Taille de hachage | Normale | Couches × largeur | Pas/image | Maille |
| --- | --- | --- | --- | --- | --- | --- |
| `Lite` | 8 × 2 | 2¹³ | XYZ | 2 × 16 | 1 | 0,030 |
| `Balanced` | 10 × 2 | 2¹⁴ | SH | 2 × 32 | 2 | 0,025 |
| `Ultra` | 12 × 2 | 2¹⁵ | SH | 3 × 64 | 2 | 0,022 |

SH désigne les harmoniques sphériques. La taille de maille s’exprime en unités de la scène. La grille de densité des photons et l’encodage appris des positions ont des réglages distincts.

## Retrouver un trait lumineux fin {#detail}

Examinez d’abord les [impacts bruts](doc:overview#inputs). S’ils sont trop espacés, augmentez le budget de photons avant de réduire `density.fineCellSize`. En dessous de `minFinePhotons`, l’estimateur utilise aussi une grille dont la maille est deux fois plus large. Si les pics lumineux plafonnent, comparez le seuil d’entraînement `density.maxIrradianceClamp` et la limite de sortie `space.maxCausticIrradiance`.

## Diagnostiquer les traînées {#motion}

```image
{"id":"waves","src":"assets/cyncc_water_wave_t1.png","compare":"assets/cyncc_water_wave_t2.png","alt":"Deux positions des bandes lumineuses sous la surface de l’eau en mouvement","labels":["0,00 s","1,50 s"],"controls":"minimal"}
```

Suivez la crête lumineuse à gauche du centre lorsque la surface bouge. Si son ancienne position reste éclairée, ajoutez des candidats négatifs à cet endroit et vérifiez que l’entraînement est actif. Comparez une requête CPU avec `useEma=false` au résultat lissé. Si les poids courants réagissent plus vite, réduisez légèrement `emaDecay` et surveillez le scintillement. Gardez la session pendant l’animation et réinitialisez-la si vous changez de scène.
