# Monta o zip portátil e o instalador do ArtLab a partir de um build Release já compilado.
#
# Uso: packaging/windows/make-packages.ps1 -BuildDir build/release -OutDir dist
# Precisa do ambiente do MSVC (para o runtime do Visual C++) e do Inno Setup 6 (iscc).
param(
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [Parameter(Mandatory = $true)][string]$OutDir
)
$ErrorActionPreference = 'Stop'

$BuildDir = (Resolve-Path $BuildDir).Path
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$OutDir = (Resolve-Path $OutDir).Path

$match = Select-String -Path (Join-Path $BuildDir 'CMakeCache.txt') -Pattern '^CMAKE_PROJECT_VERSION:STATIC=(.+)$'
if (-not $match) { throw "Não achei a versão em $BuildDir\CMakeCache.txt (o build foi configurado?)." }
$version = $match.Matches[0].Groups[1].Value

# Pasta do programa: artlab.exe, DLLs do Qt (windeployqt), runtime do Visual C++ e licenças.
$stage = Join-Path $BuildDir 'stage'
Remove-Item -Recurse -Force $stage -ErrorAction SilentlyContinue
$appDir = Join-Path $stage 'ArtLab'
cmake --install $BuildDir --prefix $appDir
if ($LASTEXITCODE -ne 0) { throw 'cmake --install falhou.' }

$zip = Join-Path $OutDir "ArtLab-$version-windows-x64.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path $appDir -DestinationPath $zip

$iscc = (Get-Command iscc.exe -ErrorAction SilentlyContinue).Source
if (-not $iscc) { $iscc = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe' }
if (-not (Test-Path $iscc)) { throw 'Inno Setup 6 (ISCC.exe) não encontrado.' }
& $iscc "/DAppVersion=$version" "/DSourceDir=$appDir" "/O$OutDir" (Join-Path $PSScriptRoot 'artlab.iss')
if ($LASTEXITCODE -ne 0) { throw 'ISCC falhou.' }

Get-ChildItem $OutDir | ForEach-Object { Write-Host $_.FullName }
