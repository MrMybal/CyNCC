---
id: overview
title: Comment CyNCC restitue les caustiques
description: Suivez la lumière depuis une surface spéculaire jusqu’au point diffus à éclairer.
section: Prise en main
order: 0
sourceRevision: 1
---

Observez l’arc à l’intérieur de l’anneau doré et les lignes fines sous l’eau. La lumière atteint ces zones du sol après une réflexion ou une réfraction. Ces concentrations de lumière sont des **caustiques**.

```image
{"id":"floor","src":"assets/raw_photons_64k.png","compare":"assets/cyncc_combined_30f.png","alt":"Impacts de photons et motif reconstruit sur un sol en damier","labels":["Photons bruts","CyNCC · image 30"],"controls":"minimal"}
```

Déplacez le séparateur sur l’anneau. D’un côté, chaque point coloré correspond à la contribution d’un photon sur une seule image. De l’autre, le cache a appris la forme de l’arc sur 30 images.

## Données fournies par le moteur {#inputs}

Émettez des photons depuis une source et suivez-les jusqu’à une surface diffuse après une ou plusieurs interactions spéculaires. Enregistrez la position de l’impact, la normale et le flux RVB. CyNCC regroupe les impacts dans l’espace, estime l’éclairement et entraîne un petit réseau CyNNL. Pour éclairer un point, interrogez le réseau avec sa position dans le monde et sa normale. Le matériau peut alors appliquer sa réponse diffuse.

```callout
{"type":"tip","title":"Comptez chaque trajet une seule fois","body":"Si le moteur estime déjà les mêmes trajets lumière → spéculaire → diffus, retirez cette contribution avant d’ajouter celle du cache. Conservez l’éclairage direct et les autres trajets indirects."}
```

## Choisir un parcours {#paths}

- [Compilez la bibliothèque](doc:build#cpu) et [essayez une sphère de verre sur CPU](doc:cpu#example) sans carte graphique.
- [Enregistrez une image Vulkan](doc:vulkan#frame) et traitez [une file de requêtes ou un impact isolé](doc:queries#queue).
- [Exploitez le G-buffer](doc:raster#layout) dans un moteur de rendu différé.
- [Comparez les images](doc:compare#reference) et [réglez le cache](doc:tuning#presets).
