<#
Instala, restaura ou remove os plugins Prisma, sempre com backup conferido por SHA-256.

  instalar.ps1                          instala os .vst3 de -Origem em -Destino
  instalar.ps1 -Restaurar <pasta>       devolve os arquivos de um backup
  instalar.ps1 -Remover                 tira de -Destino so os plugins listados em -Origem
Qualquer erro desfaz a operacao inteira. O que sai de -Destino fica guardado em -Backup, e -Restaurar devolve.
Cada plugin pode ser arquivo .vst3 ou pasta no formato da Steinberg (Contents\x86_64-win\<nome>.vst3); o hash e o do binario.
#>
param(
    [string]$Origem = (Join-Path $PSScriptRoot 'vst3'),
    [string]$Destino = 'C:\Program Files\VstPlugins',
    [string]$Backup = (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Onyx Backup'),
    [string]$Restaurar,
    [switch]$Remover
)
$ErrorActionPreference = 'Stop'
function Get-Sha($f) { (Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash }
# Binario do plugin: o proprio arquivo, ou o de dentro da pasta (mesma regra de atualizar.ps1).
function Get-Bin($p) {
    if (-not (Test-Path -LiteralPath $p -PathType Container)) { return $p }
    $nome = Split-Path $p -Leaf; $bin = Join-Path $p "Contents\x86_64-win\$nome"
    if (-not (Test-Path -LiteralPath $bin -PathType Leaf)) { throw "$nome e uma pasta sem o binario em Contents\x86_64-win" }
    foreach ($x in Get-ChildItem -LiteralPath $p -Recurse -Force) {
        if ($x.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "$nome tem atalho dentro da pasta" }
        $r = $x.FullName.Substring($p.Length + 1)
        if ($x.PSIsContainer) { if ($r -notin 'Contents', 'Contents\x86_64-win', 'Contents\Resources' -and $r -notlike 'Contents\Resources\*') { throw "$nome tem pasta inesperada: $r" } }
        elseif ($r -ne "Contents\x86_64-win\$nome" -and $r -notlike 'Contents\Resources\*' -and $r -notin 'desktop.ini', 'PlugIn.ico') { throw "$nome tem arquivo inesperado: $r" }
    }
    $bin
}
function Copy-Checked($from, $to) {
    if (Test-Path -LiteralPath $to) { Remove-Item -LiteralPath $to -Recurse -Force }
    Copy-Item -LiteralPath $from -Destination $to -Recurse -Force
    if ((Get-Sha (Get-Bin $from)) -ne (Get-Sha (Get-Bin $to))) { throw "Copia diferente do original: $to" }
}

if ($Restaurar -and $Remover) { throw "Use -Restaurar ou -Remover, nao os dois" }
if ($Restaurar) { $Origem = $Restaurar }
$novos = @(Get-ChildItem -LiteralPath $Origem -Filter 'Onyx*.vst3')
if (-not $novos -and -not $Remover) { throw "Nenhum plugin Prisma em $Origem" }
if (-not (Test-Path -LiteralPath $Destino)) { throw "Pasta de plugins nao encontrada: $Destino" }
$lista = Join-Path $Origem 'SHA256SUMS.txt'
if (-not (Test-Path -LiteralPath $lista)) { throw "Falta $lista" }
$soma = @{}
foreach ($l in Get-Content -LiteralPath $lista) { if ($l -match '^([0-9A-Fa-f]{64})\s+(.+)$') { $soma[$Matches[2].Trim()] = $Matches[1] } }
if ($Remover) {
    # So nomes simples da lista: nunca um caminho, nunca plugin de outra marca.
    $novos = @($soma.Keys | Where-Object { $_ -match '^Onyx\w+\.vst3$' -and (Test-Path -LiteralPath (Join-Path $Destino $_)) } | Sort-Object | ForEach-Object { [pscustomobject]@{ Name = $_ } })
    if (-not $novos) { throw "Nenhum plugin Prisma instalado em $Destino" }
} else {
    foreach ($n in $novos) { if ($soma[$n.Name] -ne (Get-Sha (Get-Bin $n.FullName))) { throw "SHA-256 nao confere: $($n.Name)" } }
}

# Arquivo em uso por REAPER, FL ou outro host: para antes de tocar em qualquer coisa.
foreach ($n in $novos) {
    $d = Join-Path $Destino $n.Name
    if (Test-Path -LiteralPath $d) {
        try { $s = [IO.File]::Open((Get-Bin $d), 'Open', 'ReadWrite', 'None'); $s.Close() }
        catch [UnauthorizedAccessException] { throw "Sem permissao para escrever em $Destino. Execute como administrador." }
        catch { throw "$($n.Name) esta em uso. Feche o REAPER e o FL Studio." }
    }
}

$base = Join-Path $Backup (Get-Date -Format 'yyyy-MM-dd_HHmmss'); $pasta = $base; $vez = 1
while (Test-Path -LiteralPath $pasta) { $vez++; $pasta = "${base}_$vez" } # duas operacoes no mesmo segundo nao dividem backup
New-Item -ItemType Directory -Path $pasta -Force | Out-Null
$antigos = @($novos | Where-Object { Test-Path -LiteralPath (Join-Path $Destino $_.Name) } | ForEach-Object { $_.Name })
foreach ($a in $antigos) { Copy-Checked (Join-Path $Destino $a) (Join-Path $pasta $a) }
$antigos | ForEach-Object { "$(Get-Sha (Get-Bin (Join-Path $pasta $_)))  $_" } | Set-Content -LiteralPath (Join-Path $pasta 'SHA256SUMS.txt') -Encoding ascii

$feitos = @()
try {
    foreach ($n in $novos) {
        $feitos += $n.Name
        if ($Remover) { Remove-Item -LiteralPath (Join-Path $Destino $n.Name) -Recurse -Force }
        else { Copy-Checked $n.FullName (Join-Path $Destino $n.Name) }
    }
} catch {
    $erro = $_
    foreach ($f in $feitos) {
        $d = Join-Path $Destino $f
        if ($antigos -contains $f) { Copy-Checked (Join-Path $pasta $f) $d }
        elseif (Test-Path -LiteralPath $d) { Remove-Item -LiteralPath $d -Recurse -Force }
    }
    throw "Troca desfeita, plugins anteriores de volta. Causa: $erro"
}
foreach ($n in $novos) {
    if ($Remover) { "$($n.Name) removido" }
    else { '{0,-32} {1}' -f $n.Name, (Get-Item -LiteralPath (Get-Bin (Join-Path $Destino $n.Name))).VersionInfo.FileVersion }
}
"Backup: $pasta"
