---
id: cpu
title: Entraîner un premier cache
description: Calculez dix images de la scène en verre et lisez l’éclairement RVB.
section: Prise en main
parent: overview
order: 2
sourceRevision: 1
---

## Exemple CPU complet {#example}

Liez ce programme à [`cyncc::core`](doc:build#link). La scène contient une source lumineuse, une sphère de verre et un sol diffus. Conservez la session d’une image à l’autre et remplacez les deux listes d’échantillons à chaque image.

```cpp
#include <cyncc/core/caustic_scene.hpp>
#include <cyncc/core/cpu_session.hpp>
#include <iostream>
#include <vector>

int main() {
    using namespace cyncc;
    auto params = makeSceneParams(CausticScenePreset::GlassSphere);
    CausticScene scene(params);
    auto cfg = makePresetConfig(NccPreset::Balanced, makeSceneSpaceParams(params));
    auto cache = CpuNccSession::create(cfg);
    if (!cache.ok()) return 1;

    auto& session = cache.value();
    std::vector<NccPhotonHit> hits;
    std::vector<NccNegativeSample> candidates;
    for (unsigned frame = 0; frame < 10; ++frame) {
        hits.clear();
        candidates.clear();
        scene.traceCausticPhotons(24576, 100 + frame, hits);
        scene.generateFloorNegativeCandidates(4096, 200 + frame, candidates);
        auto result = session.trainFrame(hits, candidates);
        if (!result.ok() || hits.empty()) return 2;
    }
    const auto& p = hits.front();
    auto e = session.queryIrradiance(p.worldPos, p.surfaceNormal);
    std::cout << session.totalTrainSteps() << " | "
              << e.x << " " << e.y << " " << e.z << '\n';
}
```

Le premier nombre indique le nombre de pas d’entraînement. Avec `Balanced`, dix images contenant des impacts donnent 20 pas. Les trois valeurs suivantes indiquent l’éclairement RVB au premier impact de la dernière image. Ce point peut se trouver en bordure du motif.

## Suivre un rayon dans le verre ou sur le métal {#optics}

Incluez `<cyncc/core/optics.hpp>` pour tracer vos propres photons. Pour le verre, commencez par `cauchyIorRgb(CauchyParams::crownGlass())`. Cette fonction évalue `n(λ) = A + B / λ²` à 0,650, 0,550 et 0,450 micromètre pour le rouge, le vert et le bleu. Passez `b` à zéro pour isoler l’effet de la dispersion.

Pour chaque canal échantillonné, appelez `scatterDielectric` avec la direction incidente, la normale extérieure, l’indice de réfraction et un tirage aléatoire uniforme. Suivez `outDir` dans les deux cas. En cas de réflexion totale interne, le rayon est réfléchi. Pour un métal, utilisez `reflectRay` et pondérez le flux avec `fresnelConductorSchlick`. Enregistrez l’impact lorsque le trajet atteint le sol diffus.

## Fournir vos propres échantillons {#samples}

- Chaque `NccPhotonHit` contient `worldPos`, `surfaceNormal` et `fluxRGB`. Utilisez les mêmes unités que pour les limites du cache. Conservez `kPhotonFlagValid` sur les impacts valides.
- Vous pouvez répartir des candidats `NccNegativeSample` sur le sol visible, y compris hors de la tache. Les cellules vides indiquent au réseau où l’éclairement doit décroître.
- Vérifiez `result.ok()` avant de lire `result.value().stepsExecuted` ou `lastLoss`. La session suspend les mises à jour lorsque `setWeightsFrozen(true)` est actif. Utilisez `resetCache()` quand vous remplacez la scène.

## Éclairement ou luminance énergétique {#output}

`queryIrradiance` renvoie zéro hors de la boîte définie. À l’intérieur, appliquez la réponse du matériau à l’éclairement obtenu. Pour un lot, fournissez à `queryBatch` un vecteur de sortie par `NccQuery`, dans l’ordre des entrées. Par défaut, la fonction multiplie l’éclairement par l’albédo diffus, divise par π puis applique `throughput`. Avec `kQueryFlagSkipAlbedo`, elle applique toujours `throughput`. Évitez de multiplier deux fois par la réponse diffuse.
