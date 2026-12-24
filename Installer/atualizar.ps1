<#
Atualiza os plugins Prisma por lote. Troca so o que mudou, com backup conferido e volta automatica em caso de falha.

  atualizar.ps1 -Origem <pasta>         aplica os .vst3 listados em SHA256SUMS.txt
  atualizar.ps1 -Restaurar <lote>       devolve o que havia antes daquele lote (ou "ultimo")
  atualizar.ps1 -Janela                 pergunta antes, com resumo em uma janela
Codigos de saida: 0 feito ou nada a mudar, 1 erro com tudo como antes, 4 pendente porque um arquivo esta em uso.
So toca nos nomes Prisma abaixo e so dentro de -Destino.

Cada plugin pode ser um arquivo .vst3 (formato antigo) ou uma pasta .vst3 no formato da Steinberg
(Contents\x86_64-win\<nome>.vst3). O hash e sempre o do binario. Trocar arquivo por pasta, ou pasta por arquivo,
conta como mudanca mesmo com o binario igual; o backup guarda a forma anterior e -Restaurar a devolve.
Recusa instalar se o mesmo Prisma existir em outra pasta de plugins (-OutrasPastas): o host veria dois.
#>
param(
    [string]$Origem = (Join-Path $PSScriptRoot 'vst3'),
    [string]$Destino = 'C:\Program Files\VstPlugins',
    [string]$Backup = (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Onyx Backup'),
    [string]$Restaurar,
    [string]$Verificador,          # programa de teste que abre o .vst3 instalado em processo limpo
    [string[]]$OutrasPastas = @((Join-Path $env:CommonProgramFiles 'VST3'), (Join-Path ${env:CommonProgramFiles(x86)} 'VST3')),
    [switch]$Janela,
    [int]$FalharNoItem = 0,        # so para os testes: erro depois de trocar o item N
    [int]$InterromperNoItem = 0    # so para os testes: encerra no item N sem desfazer
)
$ErrorActionPreference = 'Stop'
$produtos = [ordered]@{
    'OnyxInton1.vst3' = 'Prisma Autotune'; 'OnyxPrismaComp14.vst3' = 'Prisma Comp'; 'OnyxPrismaEQ14.vst3' = 'Prisma EQ'; 'OnyxPrismaDelay1.vst3' = 'Prisma Delay'
    'OnyxPrismaLimit1.vst3' = 'Prisma Limit'; 'OnyxPrismaClip1.vst3' = 'Prisma Clip'; 'OnyxPrismaReverb1.vst3' = 'Prisma Reverb'; 'OnyxPrismaSaturationTape1.vst3' = 'Prisma Saturation'
    'OnyxPrismaAir1.vst3' = 'Prisma Air'
    'OnyxPrismaDeEsser1.vst3' = 'Prisma De-Esser'
    'OnyxPrismaTape1.vst3' = 'Prisma Tape'
}
function Get-Sha($f) { (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash }
function Test-Link($p) { (Test-Path -LiteralPath $p) -and ((Get-Item -LiteralPath $p -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) }
function Get-Forma($p) { if (Test-Path -LiteralPath $p -PathType Container) { 'pasta' } elseif (Test-Path -LiteralPath $p -PathType Leaf) { 'arquivo' } }
# Binario do plugin: o proprio arquivo, ou o de dentro da pasta. Pasta com qualquer coisa alem do binario e de Resources e recusada.
function Get-Bin($p) {
    if ((Get-Forma $p) -ne 'pasta') { return $p }
    $nome = (Split-Path $p -Leaf) -replace '\.(novo|velho)$', ''; $bin = Join-Path $p "Contents\x86_64-win\$nome"
    if (-not (Test-Path -LiteralPath $bin -PathType Leaf)) { throw "$nome e uma pasta sem o binario em Contents\x86_64-win" }
    foreach ($x in Get-ChildItem -LiteralPath $p -Recurse -Force) {
        if ($x.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "$nome tem atalho dentro da pasta: $($x.FullName)" }
        $r = $x.FullName.Substring($p.Length + 1)
        if ($x.PSIsContainer) { if ($r -notin 'Contents', 'Contents\x86_64-win', 'Contents\Resources' -and $r -notlike 'Contents\Resources\*') { throw "$nome tem pasta inesperada: $r" } }
        elseif ($r -ne "Contents\x86_64-win\$nome" -and $r -notlike 'Contents\Resources\*' -and $r -notin 'desktop.ini', 'PlugIn.ico') { throw "$nome tem arquivo inesperado: $r" }
    }
    $bin
}
function Get-Ver($p) { (Get-Item -LiteralPath (Get-Bin $p)).VersionInfo.FileVersion }
function Remove-Plugin($p) { if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force } }
function Save-Lote($pasta, $lote) {
    $t = Join-Path $pasta 'lote.tmp'
    [IO.File]::WriteAllText($t, ($lote | ConvertTo-Json -Depth 5)); Move-Item -LiteralPath $t -Destination (Join-Path $pasta 'lote.json') -Force
}
function Read-Lote($pasta) { [IO.File]::ReadAllText((Join-Path $pasta 'lote.json')) | ConvertFrom-Json }
# Copia ao lado, com extensao que nenhum host le (.novo), confere e so entao troca. O antigo fica como .velho ate o novo estar no lugar.
function Set-Plugin($de, $para, $hash) {
    $t = "$para.novo"; $v = "$para.velho"
    Remove-Plugin $t
    Copy-Item -LiteralPath $de -Destination $t -Recurse -Force
    if ((Get-Sha (Get-Bin $t)) -ne $hash) { Remove-Plugin $t; throw "copia diferente do original: $para" }
    if ((Get-Forma $t) -eq 'arquivo' -and (Get-Forma $para) -eq 'arquivo') { [IO.File]::Replace($t, $para, [NullString]::Value) }
    elseif (Test-Path -LiteralPath $para) {
        Remove-Plugin $v; Move-Item -LiteralPath $para -Destination $v
        try { Move-Item -LiteralPath $t -Destination $para } catch { Move-Item -LiteralPath $v -Destination $para; throw }
        Remove-Plugin $v
    } else { Move-Item -LiteralPath $t -Destination $para }
    if ((Get-Sha (Get-Bin $para)) -ne $hash) { throw "SHA-256 nao confere depois da troca: $para" }
}
function Undo-Lote($pasta, $lote) {
    foreach ($i in $lote.itens) {
        $d = Join-Path $Destino $i.arquivo
        Remove-Plugin "$d.novo"
        if ((Test-Path -LiteralPath "$d.velho") -and -not (Test-Path -LiteralPath $d)) { Move-Item -LiteralPath "$d.velho" -Destination $d }
        Remove-Plugin "$d.velho"
        $fa = if ($i.formaAntes) { $i.formaAntes } elseif ($i.antes) { 'arquivo' }
        if ($i.antes) {
            $ok = (Get-Forma $d) -eq $fa -and (Get-Sha (Get-Bin $d)) -eq $i.antes
            if (-not $ok) { Set-Plugin (Join-Path $pasta $i.arquivo) $d $i.antes }
        } elseif ((Get-Forma $d) -and (Get-Sha (Get-Bin $d)) -eq $i.depois) { Remove-Plugin $d }
    }
    $lote.estado = 'desfeito'; Save-Lote $pasta $lote
}
function Get-Lotes { if (Test-Path -LiteralPath $Backup) { Get-ChildItem -LiteralPath $Backup -Directory | Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'lote.json') } | Sort-Object Name } }

function Update-Prisma([switch]$SoResumo) {
    if (-not (Test-Path -LiteralPath $Destino -PathType Container)) { throw "Pasta de plugins nao encontrada: $Destino" }
    if (Test-Link $Destino) { throw "A pasta de plugins e um atalho para outro lugar: $Destino" }
    if (-not $SoResumo) {
        foreach ($p in @(Get-Lotes)) {
            $l = Read-Lote $p.FullName
            if ($l.estado -eq 'aplicando' -and $l.destino -eq $Destino) { Undo-Lote $p.FullName $l; "Lote interrompido desfeito: $($p.Name)" }
        }
    }
    $plano = @()
    if ($Restaurar) {
        $alvo = if ($Restaurar -eq 'ultimo') { @(Get-Lotes | Where-Object { $x = Read-Lote $_.FullName; $x.estado -eq 'concluido' -and $x.destino -eq $Destino })[-1].FullName } else { $Restaurar }
        if (-not $alvo -or -not (Test-Path -LiteralPath (Join-Path $alvo 'lote.json'))) { throw 'Nenhum lote para restaurar' }
        $l = Read-Lote $alvo
        if ($l.destino -ne $Destino) { throw "Esse lote e de outra pasta: $($l.destino)" }
        foreach ($i in $l.itens) {
            if (-not $produtos.Contains($i.arquivo)) { throw "Arquivo fora da lista Prisma: $($i.arquivo)" }
            $f = Join-Path $alvo $i.arquivo
            if ($i.antes -and (Get-Sha (Get-Bin $f)) -ne $i.antes) { throw "Backup alterado: $f" }
            $plano += [pscustomobject]@{ arquivo = $i.arquivo; de = $(if ($i.antes) { $f }); depois = $i.antes; forma = $(if ($i.antes) { Get-Forma $f }) }
        }
    } else {
        $lista = Join-Path $Origem 'SHA256SUMS.txt'
        if (-not (Test-Path -LiteralPath $lista)) { throw "Falta $lista" }
        foreach ($linha in [IO.File]::ReadAllLines($lista)) {
            if (-not $linha.Trim()) { continue }
            if ($linha -notmatch '^([0-9A-Fa-f]{64})\s+\*?(\S.*?)\s*$') { throw "Linha invalida na lista: $linha" }
            $hash, $nome = $Matches[1].ToUpper(), $Matches[2]
            if (-not $produtos.Contains($nome)) { throw "Arquivo fora da lista Prisma: $nome" }
            $f = Join-Path $Origem $nome
            if (-not (Get-Forma $f) -or (Test-Link $f)) { throw "Falta $f" }
            if ((Get-Sha (Get-Bin $f)) -ne $hash) { throw "SHA-256 nao confere: $nome" }
            $plano += [pscustomobject]@{ arquivo = $nome; de = $f; depois = $hash; forma = Get-Forma $f }
        }
        if (-not $plano) { throw "Nenhum plugin Prisma em $Origem" }
        # O mesmo Prisma em outra pasta de plugins faria o host ver dois: nao instala, e nao mexe la.
        $dup = foreach ($o in $OutrasPastas) { if ($o -and (Test-Path -LiteralPath $o) -and $o.TrimEnd('\') -ne $Destino.TrimEnd('\')) { foreach ($q in $plano) { Get-ChildItem -LiteralPath $o -Recurse -Depth 2 -Force -ErrorAction SilentlyContinue | Where-Object { $_.Name -eq $q.arquivo } | ForEach-Object FullName } } }
        if ($dup) { throw "O mesmo Prisma ja esta em outra pasta de plugins; o host veria dois. Remova antes: $(@($dup) -join '; ')" }
    }
    # Fica so o que muda de verdade: outro binario, ou o mesmo em outra forma (arquivo ou pasta).
    $itens = @()
    foreach ($q in $plano) {
        $d = Join-Path $Destino $q.arquivo; $antes = $null; $va = $null; $fa = Get-Forma $d
        if ($fa) {
            if (Test-Link $d) { throw "$($q.arquivo) e um atalho para outro lugar" }
            $antes = Get-Sha (Get-Bin $d); $va = Get-Ver $d
            if ($antes -ne $q.depois -and (Get-Item -LiteralPath (Get-Bin $d)).VersionInfo.CompanyName -notin @('OnyxMC', 'Onyx MC Producoes')) { throw "$($q.arquivo) instalado nao foi feito por este projeto" }
        }
        if ($antes -eq $q.depois -and $fa -eq $q.forma) { continue }
        $vn = if ($q.de) { Get-Ver $q.de }
        if (-not $Restaurar -and $va -and $vn -and ([version]$vn -lt [version]$va)) { throw "$($q.arquivo): a versao instalada ($va) e mais nova que $vn" }
        $itens += [pscustomobject]@{ arquivo = $q.arquivo; de = $q.de; antes = $antes; depois = $q.depois; versaoAntes = $va; versaoDepois = $vn; formaAntes = $fa; formaDepois = $q.forma }
    }
    $script:resumo = @($itens | ForEach-Object {
        $f = if ($_.formaAntes -and $_.formaDepois -and $_.formaAntes -ne $_.formaDepois) { " ($($_.formaAntes) -> $($_.formaDepois))" } else { '' }
        '{0}: {1} -> {2}{3}' -f $produtos[$_.arquivo], $(if ($_.versaoAntes) { $_.versaoAntes } else { 'ausente' }), $(if ($_.versaoDepois) { $_.versaoDepois } else { 'removido' }), $f })
    if ($SoResumo) { return }
    if (-not $itens) { 'Nada a mudar: os arquivos ja sao estes.'; return }
    foreach ($i in $itens) {
        $d = Join-Path $Destino $i.arquivo
        if (Get-Forma $d) {
            $b = Get-Bin $d
            try { $s = [IO.File]::Open($b, 'Open', 'ReadWrite', 'None'); $s.Close() }
            catch [UnauthorizedAccessException] { throw "Sem permissao para escrever em $Destino. Execute como administrador." }
            catch { $script:pendente = $true; throw "$($i.arquivo) esta em uso. Feche o REAPER e o FL Studio e rode de novo." }
        }
    }
    $base = Join-Path $Backup (Get-Date -Format 'yyyy-MM-dd_HHmmss'); $pasta = $base; $vez = 1
    while (Test-Path -LiteralPath $pasta) { $vez++; $pasta = "${base}_$vez" }
    New-Item -ItemType Directory -Path $pasta -Force | Out-Null
    foreach ($i in $itens) {
        if ($i.antes) {
            $k = Join-Path $pasta $i.arquivo
            Copy-Item -LiteralPath (Join-Path $Destino $i.arquivo) -Destination $k -Recurse
            if ((Get-Forma $k) -ne $i.formaAntes -or (Get-Sha (Get-Bin $k)) -ne $i.antes) { throw 'O backup saiu diferente do original. Nada foi trocado.' }
        }
    }
    $lote = [pscustomobject]@{ estado = 'aplicando'; data = (Get-Date -Format s); destino = $Destino; itens = @($itens | Select-Object arquivo, antes, depois, versaoAntes, versaoDepois, formaAntes, formaDepois) }
    Save-Lote $pasta $lote
    try {
        $n = 0
        foreach ($i in $itens) {
            $n++; $d = Join-Path $Destino $i.arquivo
            if ($InterromperNoItem -eq $n) { 'Interrompido pelo teste'; $script:interrompido = $true; return }
            if ($i.de) { Set-Plugin $i.de $d $i.depois } else { Remove-Plugin $d }
            if ($FalharNoItem -eq $n) { throw 'falha pedida pelo teste' }
            if ($Verificador -and $i.de) {
                $r = Join-Path $pasta 'verificacao.csv'; & $Verificador (Get-Bin $d) params $r | Out-Null
                if ($LASTEXITCODE -ne 0) { throw "$($i.arquivo) nao abriu no teste depois de instalado" }
                Remove-Item -LiteralPath $r -Force -ErrorAction SilentlyContinue
            }
        }
    } catch { $erro = $_; Undo-Lote $pasta $lote; throw "Troca desfeita, plugins anteriores de volta. Causa: $erro" }
    $lote.estado = 'concluido'; Save-Lote $pasta $lote
    $script:resumo; "Backup: $pasta"
}

$script:pendente = $false; $script:interrompido = $false; $script:resumo = @()
try {
    if ($Janela) {
        Add-Type -AssemblyName System.Windows.Forms
        $box = [System.Windows.Forms.MessageBox]
        Update-Prisma -SoResumo
        $texto = if ($resumo) { "Destino: $Destino`n`n" + ($resumo -join "`n") + "`n`nSim: atualizar com backup`nNao: voltar ao que havia antes da ultima atualizacao" } else { "Os plugins ja estao atualizados.`n`nSim: fechar`nNao: voltar ao que havia antes da ultima atualizacao" }
        $r = $box::Show($texto, 'Atualizar Prisma', 'YesNoCancel', 'Question')
        if ($r -eq 'Cancel' -or ($r -eq 'Yes' -and -not $resumo)) { exit 0 }
        if ($r -eq 'No') { $Restaurar = 'ultimo' }
        $box::Show(((Update-Prisma) -join "`n"), 'Atualizar Prisma') | Out-Null
    } else { Update-Prisma }
    if ($interrompido) { exit 9 }
    exit 0
} catch {
    if ($Janela) { [System.Windows.Forms.MessageBox]::Show("$_", 'Atualizar Prisma', 'OK', 'Warning') | Out-Null } else { "ERRO: $_" }
    exit $(if ($pendente) { 4 } else { 1 })
}
