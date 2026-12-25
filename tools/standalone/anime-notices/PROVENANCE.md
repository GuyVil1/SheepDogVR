# Composants Anime ×4 du paquet Windows

## Exécutable

Le binaire Windows `realesrgan-ncnn-vulkan.exe` est extrait sans modification de la release [Real-ESRGAN ncnn Vulkan v0.2.0](https://github.com/xinntao/Real-ESRGAN-ncnn-vulkan/releases/tag/v0.2.0). Il est identique octet pour octet au binaire de l’archive Windows du 24 avril 2022 publiée avec [Real-ESRGAN v0.2.5.0](https://github.com/xinntao/Real-ESRGAN/releases/tag/v0.2.5.0) et à celui qui a servi à HD-v0.1. SHA-256 `07e49f7cbb4ede01ae4dd4c399d3a7e5846e3d2085c3128eff881e55cb7b1a0c`.

Le tag v0.2.0 résout au commit `37026f49824c5cf84062e7c6a5dd71445dcf610f`. Son workflow Windows récupère les sous-modules récursivement et construit en Release x64. Le code Real-ESRGAN ncnn Vulkan et le code repris de realsr-ncnn-vulkan sont sous MIT. Les deux notices figurent dans `Real-ESRGAN-ncnn-vulkan-MIT.txt`. [Workflow de la release](https://github.com/xinntao/Real-ESRGAN-ncnn-vulkan/blob/v0.2.0/.github/workflows/release.yml)

- ncnn `6125c9f47cd14b589de0521350668cf9d3d37e3c`. BSD 3 clauses et notices des composants tiers de ncnn dans `ncnn-LICENSE.txt`. [Source ncnn](https://github.com/Tencent/ncnn/tree/6125c9f47cd14b589de0521350668cf9d3d37e3c)
- glslang `4afd69177258d0636f78d2c4efb823ab6382a187` via le sous-module de ncnn. L’ensemble des licences et exceptions du projet figure dans `glslang-LICENSE.txt`. ncnn configure la génération SPIR-V en temps réel et désactive la liaison de l’optimiseur SPIR-V externe dans ce build. [Source glslang](https://github.com/KhronosGroup/glslang/tree/4afd69177258d0636f78d2c4efb823ab6382a187)
- libwebp `8ea81561d2fdd382da60f57958741a7c23a18eb6`. Licence BSD et concession de brevets d’origine conservées dans `libwebp-COPYING.txt` et `libwebp-PATENTS.txt`. L’exécutable Windows utilise aussi WIC du système pour les PNG. [Source libwebp](https://github.com/webmproject/libwebp/tree/8ea81561d2fdd382da60f57958741a7c23a18eb6)
- `vcomp140.dll` x64 `14.44.35211.0`, copié sans modification de `VC/Redist/MSVC/14.44.35112/x64/Microsoft.VC143.OpenMP`. SHA-256 `55aba23cdcd6484fbb06f4155b8ca75adfce7a881f10afd0c49457165e677164`. Les conditions de redistribution des fichiers Visual C++ Release s’appliquent. [Liste REDIST Microsoft](https://learn.microsoft.com/en-us/visualstudio/releases/2022/redistribution#visual-c-runtime-files)

## Poids

Les deux fichiers du modèle Anime ×4 proviennent sans modification de l’archive Windows officielle du 24 avril 2022. La licence BSD 3 clauses de la release du projet qui distribue les poids est fournie dans `Real-ESRGAN-model-release-BSD.txt`. Les empreintes correspondent au modèle utilisé pour HD-v0.1. [Licence de la release Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN/blob/v0.2.5.0/LICENSE)

| Fichier | SHA-256 |
| --- | --- |
| `realesrgan-x4plus-anime.param` | `2b8fb6e0ae4d2d85704ca08c119a2f5ea40add4f2ecd512eb7f4cd44b6127ed4` |
| `realesrgan-x4plus-anime.bin` | `fe01c269cfd10cdef8e018ab66ebe750cf79c7af4d1f9c16c737e1295229bacc` |

Le pack Windows utilise le chargeur Vulkan x64 et le pilote de la carte graphique fournis par le système. Les images et vidéos de démonstration amont, les autres modèles, les DLL Debug et les textures du jeu restent hors du paquet.
