$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $ScriptDir
try {
    if (-not (Get-Command 'blood' -ErrorAction SilentlyContinue)) {
        throw "'blood' compiler not found on PATH. Install Blood v0.0.26 first."
    }

    Write-Host "[1/3] Generating ABI headers (blood_engine_abi.h & shaders_abi.hlsli)..."
    & blood run blood_abi_gen.main
    if ($LASTEXITCODE -ne 0) {
        throw "blood run blood_abi_gen.main failed (exit code $LASTEXITCODE)."
    }

    Write-Host "[2/3] Building native D3D12 + Dear ImGui static library..."
    & (Join-Path $ScriptDir 'native\build_native.ps1')
    if ($LASTEXITCODE -ne 0) {
        throw "native/build_native.ps1 failed (exit code $LASTEXITCODE)."
    }

    Write-Host "[3/3] Building release binary blood-editor.exe..."
    & blood build blood_editor.main --release -o blood-editor.exe
    if ($LASTEXITCODE -ne 0) {
        throw "blood build blood_editor.main --release failed (exit code $LASTEXITCODE)."
    }

    Write-Host "Build complete: $(Join-Path $ScriptDir 'blood-editor.exe')"
} finally {
    Pop-Location
}
