#requires -Version 5.1
<#
Build Reader Custom (x64 Release, networkless) with MSBuild / MSVC v143.
Usage: powershell -NoProfile -ExecutionPolicy Bypass -File .\build_reader.ps1
Optional: set MSBUILD_EXE to a full MSBuild.exe path.
Output: x64\Release\Reader.exe ; log: build\build.log
#>
param()

$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$sln = Join-Path $root 'Reader.sln'
$vcx = Join-Path $root 'Reader\Reader.vcxproj'
if (-not (Test-Path -LiteralPath $sln)) { throw "Reader.sln not found: $sln" }
if (-not (Test-Path -LiteralPath $vcx)) { throw "Reader.vcxproj not found: $vcx" }

$candidates = @()
if ($env:MSBUILD_EXE) { $candidates += $env:MSBUILD_EXE }
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (Test-Path -LiteralPath $vswhere) {
    $installs = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' 2>$null
    foreach ($p in $installs) { if ($p) { $candidates += $p.Trim() } }
}
$candidates += @(
    'C:\VSBuildTools\MSBuild\Current\Bin\MSBuild.exe',
    (Join-Path ${env:ProgramFiles} 'Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe'),
    (Join-Path ${env:ProgramFiles} 'Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe')
)
$msbuild = $candidates | Where-Object { $_ -and (Test-Path -LiteralPath $_) } | Select-Object -First 1
if (-not $msbuild) {
    throw 'MSBuild.exe not found. Install Visual Studio Build Tools (MSVC v143) or set MSBUILD_EXE.'
}

$logDir = Join-Path $root 'build'
New-Item -ItemType Directory -Path $logDir -Force | Out-Null
$log = Join-Path $logDir 'build.log'

$original = [IO.File]::ReadAllBytes($vcx)
$hadBom = ($original.Length -ge 3 -and $original[0] -eq 0xEF -and $original[1] -eq 0xBB -and $original[2] -eq 0xBF)
$text = [Text.Encoding]::UTF8.GetString($original)
if ($hadBom -and $text.Length -gt 0 -and $text[0] -eq [char]0xFEFF) { $text = $text.Substring(1) }
$count = ([regex]::Matches($text, 'ENABLE_NETWORK;')).Count
Write-Host "ENABLE_NETWORK; occurrences before: $count"
$enc = New-Object System.Text.UTF8Encoding($hadBom)
[IO.File]::WriteAllText($vcx, $text.Replace('ENABLE_NETWORK;', ''), $enc)

$cleanCode = 1
$buildCode = 1
try {
    & $msbuild $sln /nologo /p:Configuration=Release /p:Platform=x64 /t:Clean /v:minimal *> $log
    $cleanCode = $LASTEXITCODE
    Add-Content -LiteralPath $log -Value "`n=== CLEAN exit $cleanCode; BUILD start $(Get-Date -Format o) ==="
    & $msbuild $sln /nologo /p:Configuration=Release /p:Platform=x64 /t:Build /v:minimal /m *>> $log
    $buildCode = $LASTEXITCODE
    Add-Content -LiteralPath $log -Value "`n=== BUILD exit $buildCode; end $(Get-Date -Format o) ==="
    Write-Host "clean=$cleanCode build=$buildCode"
}
finally {
    [IO.File]::WriteAllBytes($vcx, $original)
    Write-Host 'Reader.vcxproj restored'
}

$exe = Join-Path $root 'x64\Release\Reader.exe'
if (Test-Path -LiteralPath $exe) {
    $f = Get-Item -LiteralPath $exe
    Write-Host ("EXE: {0} bytes, {1}, sha256={2}" -f $f.Length, $f.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'), (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash)
} else {
    Write-Host 'EXE NOT FOUND'
}
Write-Host '--- build log tail ---'
Get-Content -LiteralPath $log -Tail 40
if ($buildCode -ne 0) { exit $buildCode }
