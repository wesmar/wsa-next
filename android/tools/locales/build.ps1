# WSA-Next © 2026 Marek Wesołowski - wesmar
# Builds SetLocales.kt into a self-contained DEX file for Android's app_process.
# Requires Kotlin command-line compiler and Android SDK build-tools (d8).
[CmdletBinding()]
param(
    [string]$AndroidSdk = (Join-Path $env:LOCALAPPDATA 'Android\Sdk'),
    [string]$Output = (Join-Path $PSScriptRoot 'out')
)
$ErrorActionPreference = 'Stop'

$kotlinc = Get-Command kotlinc -ErrorAction SilentlyContinue
if (-not $kotlinc) { throw 'kotlinc was not found. Install the Kotlin command-line compiler and add it to PATH.' }

$buildTools = Get-ChildItem -LiteralPath (Join-Path $AndroidSdk 'build-tools') -Directory -ErrorAction SilentlyContinue |
    Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'd8.bat') } |
    Sort-Object { [version]$_.Name } -Descending |
    Select-Object -First 1
if (-not $buildTools) { throw "Android SDK build-tools with d8.bat were not found under $AndroidSdk." }

New-Item -ItemType Directory -Force -Path $Output | Out-Null
$jar = Join-Path $Output 'locales.jar'
$classes = Join-Path $Output 'dex'
& $kotlinc.Source '-jvm-target' '1.8' '-include-runtime' '-d' $jar (Join-Path $PSScriptRoot 'SetLocales.kt')
if ($LASTEXITCODE -ne 0) { throw "kotlinc failed ($LASTEXITCODE)." }

New-Item -ItemType Directory -Force -Path $classes | Out-Null
& (Join-Path $buildTools.FullName 'd8.bat') '--min-api' '30' '--output' $classes $jar
if ($LASTEXITCODE -ne 0) { throw "d8 failed ($LASTEXITCODE)." }

$dex = Join-Path $classes 'classes.dex'
if (-not (Test-Path -LiteralPath $dex)) { throw 'd8 completed without producing classes.dex.' }
Write-Host "Built $dex" -ForegroundColor Green
