---
id: queries
title: Traiter une file ou un impact isolé
description: Choisissez l’accumulation par lot ou appelez le module Slang depuis votre shader.
section: Rendu
parent: vulkan
order: 4
sourceRevision: 1
---

## File de requêtes {#queue}

Après [le début de l’image](doc:vulkan#frame), écrivez un `NccQuery` par impact diffus dans `queryBuffer()` et indiquez le nombre de requêtes dans `queryCountBuffer()`. Définissez `pixelIndex = y * width + x` et renseignez la position dans le monde, la normale, l’albédo diffus et le poids du trajet. Initialisez `hdr` comme tampon de stockage avec un `float4` par pixel.

```cpp
auto status = session.recordQueryIndirect(cmd, hdr, width * height, true);
if (!status.ok()) return status;
```

Le troisième argument donne la capacité de la sortie en pixels. Le quatrième sélectionne la moyenne mobile exponentielle (EMA) des poids. La passe écarte les impacts hors du volume et ajoute les contributions valides aux canaux RVB en préservant l’alpha.

```callout
{"type":"warning","title":"Une seule écriture par pixel","body":"Le shader de composition lit et écrit chaque pixel sans addition atomique. Même si `useAtomicAccum` est activé, regroupez les indices identiques en amont ou séparez-les en passes synchronisées."}
```

## Appel direct en Slang {#inline}

Ajoutez les dossiers `shaders/public` des deux projets au chemin de recherche des modules Slang. Si les adresses GPU sont activées, passez `session.deviceDataAddress()` au shader après le remplissage des données par `recordBeginFrame`. Vérifiez que l’adresse est non nulle.

```hlsl
import cyncc;

float3 sampleCaustic(float3 p, float3 n, float3 albedo, uint64_t address)
{
    NccDeviceData data = cynccLoadDeviceData(address);
    return cynccEvalInlineDevice(p, n, albedo, data);
}
```

Le résultat inclut déjà l’albédo et, par défaut, la division par π. Appliquez seulement le poids restant du trajet. Si votre moteur lie les tampons directement, utilisez `inlineWeights()` et `cynccEvalInline`. Pour évaluer séparément un tableau d’impacts, `recordInlineEval` écrit un `float4` par échantillon. Vérifiez `supportsInlineCoopVec()` avant de choisir `cyncc_coopvec`.
