# CyNCC 0.1.0

[English](VERSION.md) · [Français](VERSION.fr.md) · [README](README.fr.md)

## Première distribution des sources

- Le cœur C++20 estime la densité de photons à deux échelles et entraîne le cache avec des échantillons positifs et négatifs. Il permet d’interroger le réseau sur CPU, de figer les poids, de réinitialiser le cache et de sérialiser le réseau.
- La session Vulkan prend en charge les lots indirects, l’évaluation dans un shader Slang et la composition à partir du G-buffer avec reconstruction bilatérale.
- La scène de démonstration réunit une sphère de verre dispersive, un anneau réfléchissant et de l’eau en mouvement. L’outil de mesure peut exporter chaque effet séparément.
- Le [manuel hors ligne](Documentation/Documentation.html#/fr/overview) inclut un exemple CPU autonome et des comparaisons interactives d’images.

## Limites d’intégration

- Le cache s’adapte en plusieurs images. Les [exemples de mesures](bench/RESULTS.md) dépendent de la scène et du matériel.
- Dans cette version, le shader de composition par lot effectue une lecture suivie d’une écriture, même avec `useAtomicAccum` activé. Utilisez une seule requête par pixel de sortie et par passe.
- Les adresses GPU demandent `bufferDeviceAddress` et `shaderInt64`. Les vecteurs coopératifs dépendent du matériel. Les tests GPU et l’outil de mesure nécessitent la cible de calcul sans fenêtre de CyNNL.
- Le calcul CPU fonctionne sans interface graphique. L’export des images utilise Vulkan.

## Suivi des problèmes

Consultez les signalements ouverts ou partagez un exemple reproductible dans [GitHub Issues](https://github.com/MrMybal/CyNCC/issues). Précisez le préréglage, le mode de calcul, la résolution et les étapes qui déclenchent le problème.
