# Guia de uso do Prisma

## Comandos comuns a todos

| Ação | Como |
|---|---|
| Ajustar um controle | Arraste para cima ou para baixo. Com **Shift**, o ajuste fica fino |
| Voltar ao padrão | Duplo clique no controle, ou botão direito › "Voltar ao padrão" |
| Digitar um valor | Botão direito › "Digitar valor…". No EQ e no Comp, o botão direito já abre a digitação |
| Ver o que um controle faz | Pare o mouse sobre ele por meio segundo |
| Escolher um preset | Botão **PRESETS** › Produção, Mixagem ou Masterização |
| Desfazer um preset | **PRESETS** › "Desfazer preset" (volta ao som anterior) |
| Comparar dois ajustes | **A** e **B**. Na primeira troca, B começa igual a A |

**Presets** são pontos de partida. Cada um parte do padrão de fábrica e muda só os controles da sua finalidade. Ajuste depois pelo ouvido: o resultado depende do material.

**Até fechar a janela:** a memória do A/B e o "Desfazer preset" duram enquanto a janela do plugin estiver aberta. O projeto salva o ajuste que está tocando.

**Automação:** todo controle pode ser automatizado pelo host. Mudar um controle pela interface também grava a automação, como um arraste.

## Por plugin

### Prisma EQ

- **Bandas:** duplo clique no gráfico vazio cria uma banda. Arraste o ponto para mudar a frequência e o ganho, e use a roda do mouse sobre ele para o Q (Slope, nos cortes). O botão direito no ponto muda o tipo, o canal e a dinâmica, ou exclui a banda.
- **Leitura:** ao passar o mouse pelo gráfico, aparecem a frequência, o dB da curva e a banda.
- **Low cut:** o duplo clique entre 20 e 30 Hz cria um corte de grave, que pode ir até Brickwall.
- **Bandas dinâmicas e sidechain:** os presets "De-esser", "Voz > Beat" e "Kick > 808" são bons exemplos.
- **Latência:** aparece no rodapé, em amostras e em ms.

### Prisma Comp

- **Modelo:** escolha entre Clean, FET e Opto. Depois ajuste Threshold, Ratio, Attack e Release.
- **Release no tempo:** o release pode seguir o andamento do projeto, inclusive em tercina.
- **Sidechain:** a página Sidechain tem os mesmos controles, usando o canal 3/4 como chave.
- **Masterização:** os três presets de master limitam a redução a poucos dB.

### Prisma Limit

- **Ajuste básico:** Gain empurra o sinal contra o teto. Output define o teto, com true peak opcional.
- **Medidores:** M (momentâneo), S (curto), LUFS-I (integrado) e dBTP (pico real).
- **Learn:** clique em LEARN com a música tocando. Em 5 s ele mede a saída e sugere o gain para o alvo de LUFS; clique em "Aplicar gain". Cada passada corrige no máximo 6 dB. Confira o LUFS-I e repita se faltar.
- **Linhas:** o menu "Linhas" salva e abre as linhas de nível do gráfico.

### Prisma Clip

- **Curva:** escolha uma curva (Silk, Classic, Tape, Edge, Hard ou Warm) e ajuste Drive e Threshold.
- **Mix:** mistura o sinal cortado com o original, para clipar em paralelo.
- **Oversampling:** reduz o aliasing em cortes fortes.

### Prisma Saturation / Tape

- **Módulo:** escolha Voz (multibanda), Instrumentos (fita) ou Master (fita, cola e harmônicos).
- **Bandas:** use "+ Banda" e "− Banda" no gráfico. Cada banda tem estilo, Drive e um medidor próprio, e ao lado aparece a curva de transferência da banda escolhida.
- **Fita:** nos módulos Instrumentos e Master, velocidade de 7,5, 15 ou 30 IPS, mais cola, recuperação e brilho.
- **Match:** mantém o volume igual ao da entrada, para comparar só a cor.

### Prisma Reverb

- **Espaço:** escolha o tipo (Plate, Room, Chamber, Hall, Space ou Ambience) e o tamanho.
- **Ajustes:** Pre-delay, Decay e Mix. Low, Mid e High dão o tom da cauda.
- **Duck:** abaixa a reverberação enquanto a voz canta.
- **Medidores:** IN e OUT mostram o nível antes e depois do efeito.

### Prisma Delay

- **Modo:** escolha entre Tape, Clean, Cloud, Even e Odd. O tempo segue o andamento do projeto, ou fica livre em ms.
- **Ajustes:** Feedback, Low cut e High cut, Drive, Duck e Dry/Wet.
- **Ponto de partida:** Slapback, Ping pong e Haas sutil são bons presets para começar.

### Prisma Autotune

- **Afinação:** defina o tom e a escala, ou edite as notas permitidas no teclado.
- **Modos:** Correct Pitch afina de forma natural e preserva vibrato e deslizes. Hard Tune dá o efeito marcado, com ajustes próprios.
- **Presets:** mudam só a correção. Tom, escala e notas ficam como você deixou.
- **Medidores:** IN e OUT, em dBFS.

### Prisma De-Esser

- **Faixa:** ligue **Listen** e arraste as alças Low e High até ouvir só o S. Arrastar o meio move as duas.
- **Threshold e Range:** baixe o Threshold até o medidor GR mexer só nos S; o Range é o máximo que o S pode perder.
- **Split ou Wide:** Split reduz só a faixa; Wide reduz o sinal inteiro, útil quando o S tem corpo.
- **Delta:** toca só o que está sendo tirado. Se aparecer vogal, a faixa está baixa ou o Threshold fundo demais.
- **Posição:** depois do EQ e antes do Comp, ou depois do Comp se ele estiver puxando o agudo.

### Prisma Air

- **Mid Air** (5 kHz) dá presença; **High Air** (11 kHz) dá ar. Com **Link**, os dois andam juntos.
- O reforço de cada região diminui sozinho quando ela já chega forte, para não somar aspereza nos S e nos pratos.
- **Trim** compensa o volume. Com tudo em 0 dB, a saída é igual à entrada.

## Problemas comuns

- **O plugin não aparece:** confira se o `.vst3` está numa pasta que o host varre e faça uma nova varredura.
- **O instalador recusa um arquivo em uso:** feche o projeto que usa o plugin e rode de novo. Nada é trocado pela metade.
- **Voltar à versão anterior:** no Prisma Manager, **Desfazer último**; ou `Installer\atualizar.ps1 -Restaurar ultimo`.
