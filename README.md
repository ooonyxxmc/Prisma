<p align="center"><img src="docs/marca/prisma.svg" alt="Prisma · Audio Plugins · Developed by OnyxMC" width="560"></p>

<p align="center"><b>Dez plugins de áudio VST3 para produção, mixagem e masterização.</b><br>Windows 64 bits · código aberto sob GPL-3.0 · desenvolvido por <b>OnyxMC</b></p>

---

## Os plugins

| | Plugin | Para quê |
|---|---|---|
| <img src="docs/capturas/EQ/Panel.png" width="260"> | **Prisma EQ** | Equalizador paramétrico com bandas dinâmicas, de-esser, sidechain, grave mono e leitura de frequência e dB sob o cursor. |
| <img src="docs/capturas/Comp/Panel.png" width="260"> | **Prisma Comp** | Compressor com modelos Clean, FET e Opto, release no tempo da música e página de sidechain. |
| <img src="docs/capturas/Limit/Panel.png" width="260"> | **Prisma Limit** | Limitador com true peak, soft clip e medidores de loudness (M, S, LUFS-I, dBTP). O Learn sugere o gain para um alvo de LUFS. |
| <img src="docs/capturas/Clip/Panel.png" width="160"> | **Prisma Clip** | Clipper com as curvas Silk, Classic, Tape, Edge, Hard e Warm, mais drive, mix e oversampling. |
| <img src="docs/capturas/Saturation/Voz.png" width="260"> | **Prisma Saturation / Tape** | Saturação multibanda com válvula (Warm Tube), fita a 7,5, 15 e 30 IPS, cola e curva de transferência desenhada. |
| <img src="docs/capturas/Reverb/Panel.png" width="260"> | **Prisma Reverb** | Plate, Room, Chamber, Hall, Space e Ambience, com duck, phaser e presets pensados para voz. |
| <img src="docs/capturas/Delay/Panel.png" width="260"> | **Prisma Delay** | Tape, Clean, Cloud, Even e Odd, sincronizados ao tempo, com ping pong, drive, filtros e duck. |
| <img src="docs/capturas/Autotune/Correct.png" width="260"> | **Prisma Autotune** | Afinador de voz com tom, escala e notas editáveis. Tem um modo Correct Pitch, natural, e um modo Hard Tune, de efeito. |
| <img src="docs/capturas/De-Esser/Panel.png" width="260"> | **Prisma De-Esser** | Reduz S, CH e chiado sem abafar a voz: faixa ajustável com alças, Split ou Wide, Listen e Delta, histórico da redução. Latência zero. |
| <img src="docs/capturas/Air/Panel.png" width="260"> | **Prisma Air** | Brilho em duas regiões (Mid Air em 5 kHz e High Air em 11 kHz) que se contém quando a região já chega forte. |

Todas as capturas estão em [docs/capturas](docs/capturas). Como usar cada plugin: [docs/USO.md](docs/USO.md).

## Em todos os dez

- **Presets por finalidade:** Produção, Mixagem e Masterização, com "Desfazer preset". Cada preset é um ponto de partida: o resultado depende do material.
- **A/B:** compara dois ajustes durante a reprodução, sem estalo.
- **Dicas:** pare o mouse sobre um controle e aparece uma explicação.
- **Botão direito:** abre "Digitar valor" e "Voltar ao padrão".
- **Medidores em dB**, com retenção de pico.
- **Automação** com gesto, gravada normalmente pelo host. Projetos salvos em versões anteriores abrem iguais.
- **Escala do Windows:** a interface fica nítida de 100% a 200%. EQ, Comp, Limit, Clip e Autotune também podem ser redimensionados.

## Instalação

**Requisitos:** Windows 10 ou 11 de 64 bits e um host com suporte a VST3.

### Com o pacote pronto

1. Baixe o pacote em [Releases](../../releases). O que mudou está em [CHANGELOG.md](CHANGELOG.md).
2. Abra `PrismaManager.exe`, o instalador com janela, ou execute `Atualizar Prisma.cmd`. Ele mostra o que vai mudar e pede confirmação. Troca só os Prisma, faz backup dos arquivos anteriores em `Documentos` e confere cada arquivo por SHA-256.
3. No host, faça uma nova varredura de plugins. Os dez aparecem como **Prisma**, desenvolvedor **OnyxMC**.

A pasta padrão do instalador é `C:\Program Files\VstPlugins`. Para usar a pasta comum de VST3:

```powershell
powershell -ExecutionPolicy Bypass -File Installer\atualizar.ps1 -Destino "C:\Program Files\Common Files\VST3"
```

Para desfazer a última instalação: `Installer\atualizar.ps1 -Restaurar ultimo`.

### Com a sua compilação

Copie os `.vst3` de `build\vst3` para a pasta de plugins do seu host, por exemplo `C:\Program Files\Common Files\VST3`.

## Compilação

**Requisitos:**

- [Python](https://www.python.org) 3.11 ou mais novo;
- [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (testado com clang 23, para x86_64), com o `bin` no PATH, ou o caminho do compilador em `PRISMA_CXX`.

O JUCE 7.0.12 já vem em `ThirdParty/`.

```powershell
python build.py --jobs 8
```

Os plugins saem em `build\vst3`. Para compilar só alguns: `python build.py --only eq,comp`.

## Estrutura

| Pasta | Conteúdo |
|---|---|
| `Plugins/<plugin>/src` | Código de cada plugin: motor de áudio (DSP), interface e configuração |
| `Plugins/Shared` | Código comum: filtros, estado, sistema visual (`ui.h`) e painel (`painel.h`) |
| `ThirdParty/JUCE-7.0.12` | JUCE, com o VST3 SDK, sem alterações |
| `Installer` | Prisma Manager (instalador com janela), atualizador e instalador em PowerShell, todos com backup |
| `docs` | Logotipo, capturas e guia de uso |

O nome das pastas (`OnyxPrisma…`, `OnyxInton1`) é interno e serve para manter a compatibilidade com projetos já salvos.

## Licença e atribuições

O Prisma é software livre sob a [GPL-3.0](LICENSE). As licenças e atribuições dos componentes de terceiros estão em [THIRD-PARTY.md](THIRD-PARTY.md).

VST é marca registrada da Steinberg Media Technologies GmbH.

---

<p align="center">Prisma · desenvolvido por <b>OnyxMC</b></p>
