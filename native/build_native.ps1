$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$ImGuiDir = Join-Path $ScriptDir 'imgui'
$AbiHeader = Join-Path $ScriptDir 'blood_engine_abi.h'
$HlslHeader = Join-Path $ScriptDir 'shaders_abi.hlsli'
$BuildDir = Join-Path $ScriptDir 'build_win'
$LibPath = Join-Path $ScriptDir 'd3d12_backend.lib'

if (-not (Test-Path $AbiHeader)) {
    throw "Missing '$AbiHeader'. Run 'blood run blood_abi_gen.main' from the repository root first."
}
if (-not (Test-Path $HlslHeader)) {
    throw "Missing '$HlslHeader'. Run 'blood run blood_abi_gen.main' from the repository root first."
}

$RequiredImGuiFiles = @(
    'imgui.cpp',
    'imgui_draw.cpp',
    'imgui_tables.cpp',
    'imgui_widgets.cpp',
    'backends\imgui_impl_win32.cpp',
    'backends\imgui_impl_dx12.cpp'
)

if (-not (Test-Path $ImGuiDir)) {
    throw "Missing Dear ImGui (docking branch) at '$ImGuiDir'. Clone it with: git clone -b docking https://github.com/ocornut/imgui.git native/imgui"
}

foreach ($rel in $RequiredImGuiFiles) {
    $full = Join-Path $ImGuiDir $rel
    if (-not (Test-Path $full)) {
        throw "Missing required Dear ImGui file '$full'. Ensure '$ImGuiDir' uses the docking branch of ocornut/imgui."
    }
}

if (-not (Get-Command 'cl.exe' -ErrorAction SilentlyContinue)) {
    throw "MSVC 'cl.exe' not found on PATH. Run this script from Visual Studio's x64 Native Tools Command Prompt."
}
if (-not (Get-Command 'lib.exe' -ErrorAction SilentlyContinue)) {
    throw "MSVC 'lib.exe' not found on PATH. Run this script from Visual Studio's x64 Native Tools Command Prompt."
}

New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null

$Sources = @(
    (Join-Path $ScriptDir 'd3d12_backend.cpp')
)
foreach ($rel in $RequiredImGuiFiles) {
    $Sources += (Join-Path $ImGuiDir $rel)
}

$ObjFiles = @()
foreach ($src in $Sources) {
    $base = [System.IO.Path]::GetFileNameWithoutExtension($src)
    $obj = Join-Path $BuildDir "$base.obj"
    Write-Host "[native] Compiling $base.cpp"
    & cl.exe /nologo /std:c++17 /O2 /MD /EHsc /W4 /D_CRT_SECURE_NO_WARNINGS `
        "/I$ScriptDir" "/I$ImGuiDir" "/I$(Join-Path $ImGuiDir 'backends')" `
        /c $src "/Fo$obj"
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to compile '$src' (exit code $LASTEXITCODE)."
    }
    $ObjFiles += $obj
}

Write-Host "[native] Archiving $LibPath"
& lib.exe /nologo "/OUT:$LibPath" @ObjFiles
if ($LASTEXITCODE -ne 0) {
    throw "Failed to archive '$LibPath' (exit code $LASTEXITCODE)."
}

Write-Host "[native] Built $LibPath"

$VendorLibDir = Join-Path (Split-Path -Parent $ScriptDir) 'packages\editor\vendor\lib'
New-Item -ItemType Directory -Force -Path $VendorLibDir | Out-Null
$VendorLibPath = Join-Path $VendorLibDir 'd3d12_backend.lib'
Copy-Item -Force $LibPath $VendorLibPath
Write-Host "[native] Copied $VendorLibPath"
Write-Host "[native] Windows link libs: d3d12.lib dxgi.lib d3dcompiler.lib user32.lib gdi32.lib ole32.lib"
