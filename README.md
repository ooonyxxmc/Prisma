<p align="center"><img src="docs/marca/prisma.svg" alt="Prisma · Audio Plugins · Developed by OnyxMC" width="560"></p>

<p align="center"><b>Onze plugins de áudio VST3 para produção, mixagem e masterização.</b><br>Windows 64 bits · código aberto sob GPL-3.0 · desenvolvido por <b>OnyxMC</b></p>

---

## Os plugins

| | Plugin | Para quê |
|---|---|---|
| <img src="docs/capturas/EQ/Panel.png" width="260"> | **Prisma EQ** | Equalizador paramétrico com bandas dinâmicas, sidechain, grave mono e leitura de frequência e dB sob o cursor. O **SMOOTH** acha e abaixa ressonâncias com um clique, sem latência. |
| <img src="docs/capturas/Comp/Panel.png" width="260"> | **Prisma Comp** | Compressor com três modelos (Clean, OPTO 2A e FET 76), cada um com ataque, volta e memória próprios, release no tempo da música e página de sidechain. |
| <img src="docs/capturas/Limit/Panel.png" width="260"> | **Prisma Limit** | Limitador com oito estilos, true peak, More Volume, Pure, soft clip com as curvas do Prisma Clip e medidores de loudness (M, S, LUFS-I, dBTP). O Learn sugere o gain para um alvo de LUFS. |
| <img src="docs/capturas/Clip/Panel.png" width="260"> | **Prisma Clip** | Clipper com oito curvas (Silk, Classic, Warm, Sine, Edge, Hard, Tape e Custom, desenhada por você), Drive, Threshold como teto, Mix, Protect e oversampling. |
| <img src="docs/capturas/Saturation/Voice.png" width="260"> | **Prisma Saturation** | Saturação de uma a várias bandas, cada uma com estilo, Drive e curva própria. Módulos Voice, Instruments e Master, com fita, cola e harmônicos pares e ímpares. |
| <img src="docs/capturas/Tape/Panel.png" width="260"> | **Prisma Tape** | Três fitas num plugin: SoftTube (estúdio, tipos A, B e C em três velocidades), Ferric (fita como dinâmica) e Moma (quatro cores de harmônicos). |
| <img src="docs/capturas/Reverb/Panel.png" width="260"> | **Prisma Reverb** | Plate, Room, Chamber, Hall, Space e Ambience, com duck, phaser e presets pensados para voz. A tela **REVERSE** grava um trecho e cria o crescendo que termina na primeira sílaba. |
| <img src="docs/capturas/Delay/Panel.png" width="260"> | **Prisma Delay** | Tape, Clean, Cloud, Even e Odd, sincronizados ao tempo, com ping pong, drive, filtros e duck. |
| <img src="docs/capturas/Autotune/Correct.png" width="260"> | **Prisma Autotune** | Afinador de voz com tom, escala e notas editáveis. Tem um modo Correct Pitch, natural, e um modo Hard Tune, de efeito. |
| <img src="docs/capturas/De-Esser/Panel.png" width="260"> | **Prisma De-Esser** | Reduz S, CH e chiado sem abafar a voz: faixa ajustável com alças, detecção Vocal ou Allround, Split ou Wide, Listen e Delta, histórico da redução. Latência zero. |
| <img src="docs/capturas/Air/Panel.png" width="260"> | **Prisma Air** | Brilho em duas regiões, Mid Air e High Air, que se contém quando a região já chega forte. |

| SMOOTH, no Prisma EQ | REVERSE, no Prisma Reverb |
|---|---|
| <img src="docs/capturas/EQ/Smooth.png" width="400"> | <img src="docs/capturas/Reverb/Reverse.png" width="400"> |

Todas as capturas estão em [docs/capturas](docs/capturas). Como usar cada plugin: [docs/USO.md](docs/USO.md).

## Em todos os onze

- **Presets por finalidade:** Produção, Mixagem e Masterização, com "Desfazer preset". Cada preset é um ponto de partida: o resultado depende do material.
- **A/B:** compara dois ajustes durante a reprodução, sem estalo.
- **Dicas:** pare o mouse sobre um controle e aparece uma explicação.
- **Digitar:** clique no número. O botão direito também abre "Digitar valor" e "Voltar ao padrão".
- **Medidores em dB**, com retenção de pico.
- **Automação** com gesto, gravada normalmente pelo host. Projetos salvos em versões anteriores abrem com o som em que foram salvos.
- **Escala do Windows:** a interface fica nítida de 100% a 200%. A janela de todos cresce pelo canto.

## Instalação

**Requisitos:** Windows 10 ou 11 de 64 bits e um host com suporte a VST3.

### Com o pacote pronto

1. Baixe o pacote em [Releases](../../releases). O que mudou está em [CHANGELOG.md](CHANGELOG.md).
2. Abra `PrismaManager.exe`, o instalador com janela, ou execute `Atualizar Prisma.cmd`. Ele mostra o que vai mudar e pede confirmação. Troca só os Prisma, faz backup dos arquivos anteriores em `Documentos` e confere cada arquivo por SHA-256.
3. No host, faça uma nova varredura de plugins. Os onze aparecem como **Prisma**, desenvolvedor **OnyxMC**.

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
