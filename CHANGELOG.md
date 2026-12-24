# Changelog

## Prisma 2.2 (2026-12-24)

Projeto salvo antes da 2.2 abre com o som antigo. Para passar ao novo: menu de presets, "Projeto antigo: usar o som 2.2" (Clip, Comp, De-Esser, Delay e EQ).

### Som

- **Air:** curva e reação ao nível refeitas pela referência medida, com erro médio de 0,12 dB.
- **Clip:** o Threshold passa a ser o teto e cada curva mantém o seu som em qualquer ajuste. Antes, em 0 dB, todas viravam Hard.
- **Comp:** Clean, OPTO 2A e FET 76 com ataque, volta e memória próximos das referências.
- **De-Esser:** redução proporcional entre o Threshold e 0 dBFS, volta rápida, modos Vocal e Allround. Sem latência.
- **Delay:** instância nova não perde agudo nem grave a cada eco.
- **EQ:** o Q, as prateleiras, os cortes íngremes e a banda dinâmica seguem a referência. A banda dinâmica usa a forma da própria banda. Analog HF ligado em instância nova.
- **EQ, SMOOTH (novo):** acha e abaixa ressonâncias com um clique, sem latência, com Depth e Sharp.
- **Limit:** instância nova abre com More Volume e Pure ligados. Com More Volume, cada estilo ganhou tempos próprios; antes os oito soavam quase iguais.
- **Reverb, REVERSE (novo):** outra tela, que grava um trecho, aplica reverb, inverte e toca no ponto certo ou exporta em WAV.
- **Saturation:** instância nova com uma banda.
- **Tape:** modos SoftTube, Ferric e Moma.

### Correções

- Bypass alinhado com a latência e sem estalo nos onze.
- Amostra inválida na entrada não trava mais nenhum plugin.
- **Comp:** trocar de OPTO 2A para Clean com a música tocando não solta mais o volume de uma vez.

### Interface

- Só o nome no painel, sem a versão. Janela maior ao abrir. Títulos em inglês e explicações em português.

### Limites

- Projeto do Reverb com trecho gravado no REVERSE não abre na 2.1.
- O SMOOTH do EQ pode abaixar sons de uma nota pura, como assobio ou flauta.
- Exportar o REVERSE em WAV arrastando para o host ainda não foi conferido em todos os hosts.

### Versões

Autotune 1.7.0, Clip 1.3.0, Comp 1.8.0, De-Esser 1.2.0, Delay 1.4.0, EQ 1.8.0, Limit 1.5.0, Reverb 1.7.0, Saturation 1.6.0, Air 1.2.0, Tape 1.1.0.

### Testes e limites

- Regressão sem falha pendente e pluginval nível 10, sem janela, aprovado nos onze.
- Três comparações do Autotune seguem sem referência externa.
- Na troca A/B tocando, alguns presets de Tape, Delay, Reverb e EQ baixam o nível por até 50 ms.
- Ainda não testado em sessão real de REAPER e FL Studio, e o som ainda não foi aprovado por escuta.

## Prisma 2.1 (2026-12-24)

### Novo

- **Prisma Tape 1.0.0.** Três gravadores num plugin:
  - **Studio:** fita de estúdio com tipos A, B e C, em 7.5, 15 e 30 IPS, com Amount, High, Flutter e Crosstalk.
  - **Ferrite:** fita usada como dinâmica, com Density, Saturation, Limiter e Recovery.
  - **Momo:** harmônicos à escolha, do par ao ímpar, com Harmonics, Color, Body e Tone.

  Todos com Input, Mix, Output e Volume igual. Latência de 24 amostras. Sem cor, a saída é igual à entrada.

### Som

- **Autotune:**
  - **Correct Pitch:** acompanha o ritmo do canto. Em notas curtas a correção encurta por dentro, sem mexer nos botões.
  - **Instância nova:** abre em 5 / 40 ms (antes 15 / 120). Projetos antigos mantêm o ajuste gravado.
  - **Hard Tune:** sem o tremor que aparecia nas notas agudas.
  - **Voz com os lados em fase oposta:** volta a ser corrigida.
  - **Formant e Formant fino:** sempre ligados no Correct em instância nova.
- **Saturation:** o Air agora é o High Air do Prisma Air. Projetos antigos abrem com o Air de antes.
- **De-Esser:** a faixa desce até 20 Hz.
- Os outros plugins não mudaram de som.

### Interface

- Janela que cresce pelo canto em todos, com o mesmo tamanho inicial de antes ou próximo dele.
- Knobs maiores, com o corpo girando junto com o ponteiro.
- Barras horizontais seguem o mouse na horizontal.
- Clique no número para digitar.
- **EQ:** uma seta na banda dinâmica mostra quanto ela comprime naquele momento.
- **Limit:** o Gain do painel só aumenta; para baixar, use o Output. O Soft Clip interno tem os mesmos controles do Prisma Clip.
- **Reverb:** a linha que subia no fim do envelope foi corrigida.
- **Delay:** "Center" virou "Centro" e o tempo se chama "Tempo do eco".
- **Air:** "Trim" virou "Output".

### Versões

Autotune 1.6.0, Clip 1.2.0, Comp 1.7.0, De-Esser 1.1.0, Delay 1.3.0, EQ 1.7.0, Limit 1.4.0, Reverb 1.6.0, Saturation 1.5.0, Air 1.1.0, Tape 1.0.0.

## Prisma 2.0 (2026-12-23)

### Novos

- **Prisma De-Esser 1.0.0.** Reduz S, CH, X e chiado de prato sem abafar a voz.
  - **Detector:** faixa Low a High com Butterworth de 4ª ordem e RMS de 2 ms, ligado entre canais.
  - **Lei de redução:** razão 4:1 com joelho de 6 dB, limitada pelo Range.
  - **Modos:** Split (sino dinâmico só na faixa) e Wide (sinal inteiro).
  - **Escuta:** Listen toca só a faixa, Delta toca só o que está sendo tirado.
  - **Latência:** zero.
- **Prisma Air 1.0.0.** Brilho em duas regiões:
  - **Mid Air:** sino largo em 5 kHz.
  - **High Air:** prateleira em 11 kHz.

  O reforço de cada região diminui quando ela já chega forte. Tem Link e Trim. Com os controles em 0 dB, a saída é idêntica à entrada.
- **Prisma Manager 1.0.0.** Instalador com janela que instala, atualiza, repara, desfaz e desinstala os Prisma.
  - **Mesmas regras do `atualizar.ps1`:** só os nomes Prisma, só em `C:\Program Files\VstPlugins`, backup conferido por SHA-256 em `Documentos\Onyx Backup`, lote desfeito por inteiro em caso de erro e recuperação depois de queda de energia.
  - **Administrador:** abre sem permissão de administrador e só pede o UAC na hora da troca.

### Interface

- Nova família visual **Prisma Analog** em nove plugins (o EQ segue na skin anterior nesta versão): painéis, knobs e medidores redesenhados.
- Os controles continuam no mesmo lugar e com as mesmas funções.
- As áreas de clique foram conferidas de 125% a 200% de escala do Windows.

### Versões

| Plugin | Antes | Agora | O que mudou |
|---|---|---|---|
| Prisma Autotune | 1.5.0 | 1.5.1 | Teclado em marfim com LED nas notas ativas; skin Prisma Analog |
| Prisma Comp | 1.6.5 | 1.6.6 | Skin Prisma Analog; página P3 refinada; correção do Opto 2A com Sync |
| Prisma EQ | 1.6.5 | 1.6.5 | Mantido: a 1.6.6, com a skin Prisma Analog, ainda não completou a regressão da interface |
| Prisma Limit | 1.3.7 | 1.3.8 | Skin Prisma Analog |
| Prisma Clip | 1.1.10 | 1.1.11 | Skin Prisma Analog, painel horizontal |
| Prisma Saturation / Tape | 1.4.8 | 1.4.9 | Skin Prisma Analog com bobinas de alumínio |
| Prisma Reverb | 1.5.7 | 1.5.8 | Skin Prisma Analog |
| Prisma Delay | 1.2.8 | 1.2.9 | Skin Prisma Analog |
| Prisma De-Esser | — | 1.0.0 | Novo |
| Prisma Air | — | 1.0.0 | Novo |

O som aprovado de Delay, Reverb, EQ, Limit e Saturation não mudou. Os identificadores VST3, os parâmetros, os presets, a automação e os projetos antigos continuam compatíveis.

### Limites conhecidos

- O Prisma EQ fica na 1.6.5. A 1.6.6 passou nos testes de som e estado, mas a conferência de que cada controle da interface nova muda o som ainda não terminou.
- A CPU do Air e do De-Esser ainda não foi medida com o computador ocioso.

- A comparação do detector do Autotune com uma referência externa de altura (Essentia) em voz real ainda não foi feita, porque as referências não existem neste ambiente.
- Só Windows 64 bits e VST3.
