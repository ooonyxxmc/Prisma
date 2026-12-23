# Changelog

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
