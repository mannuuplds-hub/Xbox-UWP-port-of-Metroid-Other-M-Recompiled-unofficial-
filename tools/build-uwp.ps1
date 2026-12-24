# Compila el port UWP en la PC. Necesita: Build Tools 2022, generated\ (build-otherm.ps1 -TranslateOnly)
# y el artefacto dawn-uwp-x64 descomprimido.
param(
    [string]$VS = 'D:\VS2022\BuildTools',
    [string]$Dawn = 'D:\OtherM-build\dawn-uwp',
    [string]$Build = 'D:\OtherM-build\b',
    [int]$Jobs = 0
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
foreach ($p in "$VS\VC\Auxiliary\Build\vcvars64.bat", "$Dawn\lib\cmake\Dawn\DawnConfig.cmake",
               "$root\generated\build_shards\shards.cmake") {
    if (-not (Test-Path -LiteralPath $p)) { throw "Falta: $p" }
}
if ($Jobs -le 0) {
    $ram = (Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB
    $Jobs = [Math]::Max(1, [Math]::Min([Environment]::ProcessorCount, [int][Math]::Floor($ram / 2.5)))
}
cmd /c "`"$VS\VC\Auxiliary\Build\vcvars64.bat`" && set" | ForEach-Object {
    if ($_ -match '^(.*?)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
}
$clang = "$VS\VC\Tools\Llvm\x64\bin\clang-cl.exe".Replace('\', '/')
$logs = "$root\build-logs"
New-Item -ItemType Directory $logs -Force | Out-Null
$ErrorActionPreference = 'Continue'

cmake -S "$root\runtime" -B $Build -G Ninja `
    "-DCMAKE_BUILD_TYPE=Release" "-DCMAKE_SYSTEM_PROCESSOR=AMD64" `
    "-DCMAKE_C_COMPILER=$clang" "-DCMAKE_CXX_COMPILER=$clang" `
    "-DOTHERM_UWP=ON" "-DOTHERM_BUILD_PRODUCTS=ON" "-DOTHERM_TRANSLATED_COMPILE_JOBS=$Jobs" `
    "-DAURORA_DAWN_PROVIDER=system" "-DCMAKE_PREFIX_PATH=$($Dawn.Replace('\', '/'))" 2>&1 |
    ForEach-Object { "$_" } | Tee-Object "$logs\uwp-configurar.log"
if ($LASTEXITCODE -ne 0) { Write-Host "FALLA al configurar: $logs\uwp-configurar.log"; exit 1 }

cmake --build $Build --target OtherMRecompiled --parallel $Jobs -- -k 0 2>&1 |
    ForEach-Object { "$_" } | Tee-Object "$logs\uwp-compilar.log"
if ($LASTEXITCODE -ne 0) { Write-Host "FALLA al compilar: $logs\uwp-compilar.log"; exit 1 }
Write-Host "COMPILADO: $Build\MetroidOtherM.exe"
