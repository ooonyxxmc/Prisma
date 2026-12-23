# Prisma Manager 1.0.0

Instala, atualiza, repara, desfaz e desinstala os Prisma sem PowerShell. Segue as mesmas regras do `Installer/atualizar.ps1` e lê os mesmos backups.

## Uso

1. Extraia o pacote inteiro e abra `PrismaManager.exe`. Ele acha sozinho a pasta `vst3` ao lado. Se não achar, use **Escolher pacote…**.
2. A lista mostra cada Prisma: versão instalada, versão no pacote e o que vai acontecer (Instalar, Atualizar, Atualizado, Diferente do pacote: reparar, Instalado é mais novo, Não é do Prisma).
3. Feche o REAPER e o FL Studio.
4. Clique na ação. O Manager mostra o plano exato e pergunta antes. A permissão de administrador (UAC) só é pedida na hora da troca.

| Botão | O que faz |
|---|---|
| Instalar / Atualizar | Troca só o que mudou. Recusa versão mais velha que a instalada. |
| Reparar | Devolve o arquivo do pacote aos Prisma já instalados que estão diferentes (corrompidos, por exemplo). Não instala nada novo. |
| Desfazer último | Volta ao que havia antes da última troca concluída. |
| Desinstalar seleção | Tira os Prisma selecionados, com backup. |
| Abrir backups | Abre `Documentos\Onyx Backup`. |

## Garantias

- Só toca nos dez nomes Prisma e só em `C:\Program Files\VstPlugins`. Nunca mexe em `Program Files (x86)`, no VST3 comum nem em plugin de terceiros.
- Antes de trocar, guarda o arquivo atual em `Documentos\Onyx Backup\<data-hora>` e confere o SHA-256 da cópia.
- Copia o novo com outra extensão, confere, troca e confere de novo. Qualquer erro desfaz o lote inteiro.
- Se o PC desligar no meio, a próxima execução encontra o lote marcado como "aplicando" e devolve o estado anterior.
- Recusa arquivo de outro fabricante com nome Prisma, atalho no lugar do plugin, pasta `.vst3` com conteúdo estranho, pacote adulterado e o mesmo Prisma em outra pasta de plugins (o host veria dois).
- Com um plugin em uso, nada é trocado e a resposta é "pendente".

## Linha de comando

```
PrismaManager.exe --cli inventario|atualizar|reparar|restaurar [lote|ultimo]|remover <arquivo.vst3>... [--origem P] [--destino D] [--backup B] [--resultado arquivo.txt]
```

Códigos de saída:

| Código | Significado |
|---|---|
| 0 | Feito, ou nada a mudar |
| 1 | Erro; tudo como antes |
| 2 | Uso inválido |
| 4 | Plugin em uso (pendente) |
| 5 | Precisa de administrador |

## Compilar e testar

```
python -I Installer/Manager/compilar.py --saida <pasta> --testar <novo.vst3> <velho.vst3 do mesmo Prisma> <dll de outro fabricante>
```

O teste roda só em pastas temporárias, com acento no caminho, e cobre 33 casos:

- instalar, repetir sem mudança, recusar downgrade e restaurar;
- atualizar com backup, e falha no meio desfeita;
- queda recuperada;
- reparar, desinstalar e restaurar;
- arquivo de outro fabricante, arquivo em uso, duplicado em outra pasta, pacote adulterado, lista inválida;
- troca entre arquivo e pasta bundle, e lote gravado pelo `.ps1`.

Três defeitos plantados no núcleo são pegos pelo teste.

## Fora desta versão

Ainda não fazem parte desta versão:

- aviso de atualização no cabeçalho dos plugins (055);
- modos Avisar, Baixar e Atualizar automaticamente (056);
- manifesto assinado e proteção contra retrocesso do lado do servidor (057);
- matriz em PC limpo e com REAPER e FL (058);
- assinatura de código.

Tudo isso depende de um repositório de distribuição confirmado e de credenciais que não existem aqui.
