# Guia de uso do Prisma

## Comandos comuns a todos

| Ação | Como |
|---|---|
| Ajustar um controle | Arraste para cima ou para baixo; nas barras, para os lados. Com **Shift**, o ajuste fica fino |
| Voltar ao padrão | Duplo clique no controle, ou botão direito › "Voltar ao padrão" |
| Digitar um valor | Clique no número, ou botão direito › "Digitar valor…" |
| Ver o que um controle faz | Pare o mouse sobre ele por meio segundo |
| Escolher um preset | Botão **PRESETS** › Produção, Mixagem ou Masterização |
| Desfazer um preset | **PRESETS** › "Desfazer preset" (volta ao som anterior) |
| Comparar dois ajustes | **A** e **B**. Na primeira troca, B começa igual a A |

**Presets** são pontos de partida. Cada um parte do padrão de fábrica e muda só os controles da sua finalidade. Ajuste depois pelo ouvido: o resultado depende do material.

**Até fechar a janela:** a memória do A/B e o "Desfazer preset" duram enquanto a janela do plugin estiver aberta. O projeto salva o ajuste que está tocando.

**Projeto antigo:** abre com o som em que foi salvo. Em Clip, Comp, De-Esser, Delay e EQ, **PRESETS** › "Projeto antigo: usar o som 2.2" passa para o som atual.

**Automação:** todo controle pode ser automatizado pelo host. Mudar um controle pela interface também grava a automação, como um arraste.

## Por plugin

### Prisma EQ

- **Bandas:** duplo clique no gráfico vazio cria uma banda. Arraste o ponto para mudar a frequência e o ganho, e use a roda do mouse sobre ele para o Q (Slope, nos cortes). O botão direito no ponto muda o tipo, o canal e a dinâmica, ou exclui a banda.
- **Leitura:** ao passar o mouse pelo gráfico, aparecem a frequência, o dB da curva e a banda.
- **Low cut:** o duplo clique entre 20 e 30 Hz cria um corte de grave, que pode ir até Brickwall.
- **Banda dinâmica:** a seta ao lado do ponto mostra quanto a banda comprime naquele momento.
- **SMOOTH:** acha e abaixa ressonâncias sozinho, sem latência. **DEPTH** diz quanto abaixa e **SHARP** quão estreito é o corte; a área laranja mostra o que está saindo. Não ligue em som de uma nota pura, como assobio ou flauta: ele pode abaixar a própria nota.
- **Bandas dinâmicas e sidechain:** os presets "De-esser", "Voz > Beat" e "Kick > 808" são bons exemplos.
- **Latência:** aparece no rodapé, em amostras e em ms.

### Prisma Comp

- **Modelo:** escolha entre **CLEAN** (transparente), **OPTO 2A** (volta em dois estágios, com memória) e **FET 76** (rápido e firme). Depois ajuste Threshold, Ratio, Attack e Release.
- **Release no tempo:** o release pode seguir o andamento do projeto, inclusive em tercina.
- **Sidechain:** a página Sidechain tem os mesmos controles, usando o canal 3/4 como chave.
- **Masterização:** os três presets de master limitam a redução a poucos dB.

### Prisma Limit

- **Estilo:** STYLE escolhe entre Clean, Punch, Smooth, Fast, Dense, Adaptive, Bass e Open.
- **More Volume e Pure:** ligados em instância nova. More Volume usa um ganho lento no trecho sustentado e um rápido só nos picos, para não abaixar o resto; Pure segura a redução por 10 ms depois do pico, para o grave não distorcer.
- **Soft Clip:** corta os picos antes do limitador, com as mesmas curvas do Prisma Clip.
- **Ajuste básico:** Gain empurra o sinal contra o teto, de 0 dB para cima. Output define o teto, com true peak opcional.
- **Medidores:** M (momentâneo), S (curto), LUFS-I (integrado) e dBTP (pico real).
- **Learn:** clique em LEARN com a música tocando. Em 5 s ele mede a saída e sugere o gain para o alvo de LUFS; clique em **APPLY GAIN**. Cada passada corrige no máximo 6 dB. Confira o LUFS-I e repita se faltar.
- **Linhas:** o menu **Lines** salva e abre as linhas de nível do gráfico.

### Prisma Clip

- **Curva:** escolha entre Silk, Classic, Warm, Sine, Edge, Hard, Custom e Tape. Na Custom, arraste os pontos do gráfico.
- **Drive e Threshold:** Drive empurra o sinal; Threshold é o teto, e a curva mantém o mesmo som em qualquer teto.
- **Hardness:** em 0% a curva arredonda; em 100% é corte reto no teto. **Protect** abaixa o ganho antes do corte em trechos fortes e longos, com menos distorção.
- **Mix:** mistura o sinal cortado com o original, para clipar em paralelo.
- **Oversampling:** reduz o aliasing em cortes fortes.

### Prisma Saturation

- **Módulo:** escolha **Voice** (bandas), **Instruments** (fita) ou **Master** (fita, cola e harmônicos).
- **Bandas:** abre com uma só. Use "+ Band" e "- Band" no gráfico para dividir. Cada banda tem estilo, Drive e um medidor próprio, e ao lado aparece a curva de transferência da banda escolhida.
- **Fita:** nos módulos Instruments e Master, velocidade de 7,5, 15 ou 30 IPS, mais cola, recuperação e brilho.
- **Air:** o mesmo High Air do Prisma Air. Projetos antigos abrem com o Air de antes, com o nome "LEGACY AIR".
- **Mix:** proporção entre o som original e o processado do plugin inteiro.
- **GAIN MATCH:** mantém o volume igual ao da entrada, para comparar só a cor.

### Prisma Tape

- **SoftTube:** fita de estúdio. O tipo A satura o grave primeiro, o B deixa o grave cheio e o C satura os médios. Velocidade em 7,5 (mais fechado), 15 (padrão) ou 30 IPS (topo mais aberto). Até a metade do Amount é quase só a resposta da fita.
- **Ferric:** fita usada como dinâmica. Dynamics sobe o que está baixo e segura o que está alto, Saturation satura o grave e Limiter segura os picos.
- **Moma:** quatro cores de harmônicos. Glue é aberto e colado, Mojo é escuro e grosso, Even é quente (pares) e Odd é firme (ímpares).
- **More:** mostra os controles menos usados, como entrada, saída, chiado e parada da fita.
- **Level Match:** compara a cor sem a diferença de volume.

### Prisma Reverb

- **Espaço:** escolha o tipo (Plate, Room, Chamber, Hall, Space ou Ambience) e o tamanho.
- **Ajustes:** Pre-delay, Decay e Mix. Low, Mid e High dão o tom da cauda.
- **Dense:** enche a cauda, que fica mais lisa e menos metálica.
- **Return:** para canal de envio: sai só o reverb, sem repetir a voz seca.
- **REVERSE:** abre outra tela. Grave o trecho com **RECORD**, escolha a parte com as alças e ajuste DECAY, TONE, OVERLAP e LEVEL. Com **SYNC**, o crescendo toca no lugar certo da música; **DRAG WAV** leva o áudio para fora do plugin.
- **Duck:** abaixa a reverberação enquanto a voz canta.
- **Medidores:** IN e OUT mostram o nível antes e depois do efeito.

### Prisma Delay

- **Modo:** escolha entre Clean, Tape, Even, Odd, Radio e Cloud. Instância nova abre no Clean, sem perder agudo a cada eco. O tempo segue o andamento do projeto, ou fica livre em ms.
- **Ajustes:** Feedback, Low cut e High cut, Drive, Duck e Dry/Wet.
- **Ponto de partida:** Slapback, Ping pong e Haas sutil são bons presets para começar.

### Prisma Autotune

- **Afinação:** defina o tom e a escala, ou edite as notas permitidas no teclado.
- **Modos:** Correct Pitch afina de forma natural e preserva vibrato e deslizes. Hard Tune dá o efeito marcado, com ajustes próprios.
- **Notas curtas:** no Correct Pitch, a correção acelera sozinha quando as notas são rápidas.
- **Presets:** mudam só a correção. Tom, escala e notas ficam como você deixou.
- **Medidores:** IN e OUT, em dBFS.

### Prisma De-Esser

- **Faixa:** ligue **Listen** e arraste as alças Low e High até ouvir só o S. Arrastar o meio move as duas.
- **Threshold e Range:** baixe o Threshold até o medidor GR mexer só nos S; o Range é o máximo que o S pode perder.
- **Vocal ou Allround:** Vocal só reage quando o agudo domina, como num S. Allround reage a qualquer som da faixa, como pratos e guitarra.
- **Split ou Wide:** Split reduz só a faixa; Wide reduz o sinal inteiro, útil quando o S tem corpo.
- **Delta:** toca só o que está sendo tirado. Se aparecer vogal, a faixa está baixa ou o Threshold fundo demais.
- **Posição:** depois do EQ e antes do Comp, ou depois do Comp se ele estiver puxando o agudo.

### Prisma Air

- **Mid Air** dá presença; **High Air** dá ar. Com **Link**, os dois andam juntos.
- O reforço de cada região diminui sozinho quando ela já chega forte, para não somar aspereza nos S e nos pratos.
- **Output** compensa o volume. Com tudo em 0 dB, a saída é igual à entrada.

## Problemas comuns

- **O plugin não aparece:** confira se o `.vst3` está numa pasta que o host varre e faça uma nova varredura.
- **O instalador recusa um arquivo em uso:** feche o projeto que usa o plugin e rode de novo. Nada é trocado pela metade.
- **Voltar à versão anterior:** no Prisma Manager, **Desfazer último**; ou `Installer\atualizar.ps1 -Restaurar ultimo`.
