# Componentes de terceiros

O Prisma é distribuído sob a [GPL-3.0](LICENSE). Ele usa os componentes abaixo, todos incluídos em `ThirdParty/JUCE-7.0.12` com a sua licença original, sem alterações. A compilação aplica duas correções de compatibilidade com clang recente numa cópia temporária (veja `build.py`).

| Componente | Onde está | Licença usada pelo Prisma |
|---|---|---|
| JUCE 7.0.12 (Raw Material Software Limited) | `ThirdParty/JUCE-7.0.12` | GPL-3.0, uma das duas opções da [licença do JUCE 7](ThirdParty/JUCE-7.0.12/LICENSE.md) |
| VST3 SDK (Steinberg Media Technologies GmbH) | `modules/juce_audio_processors/format_types/VST3_SDK` | GPL-3.0, uma das duas opções da [licença do SDK](ThirdParty/JUCE-7.0.12/modules/juce_audio_processors/format_types/VST3_SDK/LICENSE.txt) |
| zlib | `modules/juce_core/zip/zlib` | Licença zlib |
| libpng | `modules/juce_graphics/image_formats/pnglib` | PNG Reference Library License v2 |
| libjpeg (Independent JPEG Group) | `modules/juce_graphics/image_formats/jpglib` | Licença IJG |
| FLAC, Ogg Vorbis | `modules/juce_audio_formats/codecs` | BSD |
| Oboe, AudioUnitSDK | `modules/juce_audio_devices/native/oboe`, `modules/juce_audio_plugin_client/AU` | Apache 2.0 (não entram na compilação para Windows) |
| LV2 (lilv, serd, sord, sratom, lv2) | `modules/juce_audio_processors/format_types/LV2_SDK` | ISC (não entra na compilação para Windows) |

Todas as licenças acima são compatíveis com a GPL-3.0. O texto completo de cada uma está junto do componente.

## Marcas

- VST é marca registrada da Steinberg Media Technologies GmbH.
- Os demais nomes de produtos citados pertencem aos seus donos.
- "Prisma" e o logotipo são a identidade do projeto, desenvolvido por OnyxMC.
- A tela inicial do JUCE está desligada, como a GPL-3.0 do JUCE 7 permite.
