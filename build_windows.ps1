param(
    [switch]$PackageZip,
    [string]$OutDir = "dist"
)

$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $ScriptDir
try {
    if (-not (Get-Command 'blood' -ErrorAction SilentlyContinue)) {
        throw "'blood' compiler not found on PATH. Install Blood v0.0.26 first."
    }

    Write-Host "[1/7] Generating ABI headers (blood_engine_abi.h & shaders_abi.hlsli)..."
    & blood run blood_abi_gen.main
    if ($LASTEXITCODE -ne 0) {
        throw "blood run blood_abi_gen.main failed (exit code $LASTEXITCODE)."
    }

    Write-Host "[2/7] Building native D3D12 + Dear ImGui static library..."
    & (Join-Path $ScriptDir 'native\build_native.ps1')
    if ($LASTEXITCODE -ne 0) {
        throw "native/build_native.ps1 failed (exit code $LASTEXITCODE)."
    }

    Write-Host "[3/7] Building release binary blood-editor.exe..."
    & blood build blood_editor.main --release -o blood-editor.exe
    if ($LASTEXITCODE -ne 0) {
        throw "blood build blood_editor.main --release failed (exit code $LASTEXITCODE)."
    }

    Write-Host "[4/7] Building release binary blood-hub.exe..."
    & blood build blood_hub.main --release -o blood-hub.exe
    if ($LASTEXITCODE -ne 0) {
        throw "blood build blood_hub.main --release failed (exit code $LASTEXITCODE)."
    }

    Write-Host "[5/7] Building release binary blood-runtime.exe..."
    & blood build blood_runtime.main --release -o blood-runtime.exe
    if ($LASTEXITCODE -ne 0) {
        throw "blood build blood_runtime.main --release failed (exit code $LASTEXITCODE)."
    }

    Write-Host "[6/7] Building hot-reload plugin blood_plugin_sample.dll..."
    & blood build blood_plugin_sample --emit cdylib --state-type blood_plugin_sample.PluginState -o blood_plugin_sample.dll
    if ($LASTEXITCODE -ne 0) {
        throw "blood build blood_plugin_sample --emit cdylib failed (exit code $LASTEXITCODE)."
    }

    Write-Host "[7/7] Staging portable Blood Engine v1.0.0 Windows bundle..."
    $OutRoot = if ([System.IO.Path]::IsPathRooted($OutDir)) {
        $OutDir
    } else {
        Join-Path $ScriptDir $OutDir
    }
    $BundleName = 'blood-engine-win64-v1.0.0'
    $BundleDir = Join-Path $OutRoot $BundleName
    if (Test-Path $BundleDir) {
        Remove-Item -Recurse -Force $BundleDir
    }
    New-Item -ItemType Directory -Force -Path $BundleDir | Out-Null

    $RequiredArtifacts = @(
        'blood-editor.exe',
        'blood-hub.exe',
        'blood-runtime.exe',
        'blood_plugin_sample.dll',
        'blood_plugin_sample.dll.state-abi.json',
        'README.md',
        'ROADMAP.md'
    )
    foreach ($rel in $RequiredArtifacts) {
        $src = Join-Path $ScriptDir $rel
        if (-not (Test-Path $src)) {
            throw "Expected build artifact missing: '$src'."
        }
    }

    Copy-Item -Force (Join-Path $ScriptDir 'blood-editor.exe') $BundleDir
    Copy-Item -Force (Join-Path $ScriptDir 'blood-hub.exe') $BundleDir
    Copy-Item -Force (Join-Path $ScriptDir 'blood-runtime.exe') $BundleDir
    Copy-Item -Force (Join-Path $ScriptDir 'blood_plugin_sample.dll*') $BundleDir
    Copy-Item -Force (Join-Path $ScriptDir 'README.md') $BundleDir
    Copy-Item -Force (Join-Path $ScriptDir 'ROADMAP.md') $BundleDir

    $DocsSrc = Join-Path $ScriptDir 'docs\index.html'
    if (-not (Test-Path $DocsSrc)) {
        throw "Expected offline docs portal missing: '$DocsSrc'."
    }
    $BundleDocsDir = Join-Path $BundleDir 'docs'
    New-Item -ItemType Directory -Force -Path $BundleDocsDir | Out-Null
    Copy-Item -Force $DocsSrc $BundleDocsDir

    Write-Host "Staged bundle: $BundleDir"

    if ($PackageZip) {
        $ZipPath = Join-Path $OutRoot "$BundleName.zip"
        Write-Host "Packaging zip archive: $ZipPath"
        Compress-Archive -Path $BundleDir -DestinationPath $ZipPath -Force
        if (-not (Test-Path $ZipPath)) {
            throw "Failed to create zip archive: '$ZipPath'."
        }
        $ZipSize = (Get-Item $ZipPath).Length
        Write-Host "Packaged zip: $ZipPath ($ZipSize bytes)"
    }
} finally {
    Pop-Location
}
