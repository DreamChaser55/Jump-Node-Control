# Run from a Visual Studio x64 developer shell with the game dependencies installed.
param(
    [string]$ImGuiDir = (Join-Path $PSScriptRoot '..\imgui-master'),
    [string]$BoostDir = 'D:\Programming\CPP\Sources\boost'
)

$ErrorActionPreference = 'Stop'
$ImGuiDir = (Resolve-Path -LiteralPath $ImGuiDir).Path
$imguiSources = 'imgui', 'imgui_demo', 'imgui_draw', 'imgui_impl_dx11', 'imgui_impl_win32', 'imgui_tables', 'imgui_widgets' |
    ForEach-Object { Join-Path $ImGuiDir "$_.cpp" }
$build = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ("jnc-tests-" + [guid]::NewGuid()))
Push-Location -LiteralPath $build.FullName
try {
    & cl.exe /nologo /std:c++20 /utf-8 /EHsc /MT /MP4 /DBUILD_CONFIG_RELEASE /DUNICODE /D_UNICODE /D_SILENCE_CXX17_OLD_ALLOCATOR_MEMBERS_DEPRECATION_WARNING /wd4244 /wd4267 /wd4305 "/I$BoostDir" "/I$(Split-Path -Parent $ImGuiDir)" "$PSScriptRoot\regression.cpp" @imguiSources /Fe:regression.exe /link /SUBSYSTEM:CONSOLE user32.lib gdi32.lib ole32.lib shell32.lib imm32.lib
    if ($LASTEXITCODE -ne 0) { throw 'Regression build failed' }
    Copy-Item -LiteralPath "$PSScriptRoot\..\settings.json", "$PSScriptRoot\..\stars.json" -Destination $build.FullName
    & .\regression.exe
    if ($LASTEXITCODE -ne 0) { throw 'Regression tests failed' }
}
finally {
    Pop-Location
    # Delete only the compiler output files in this run's private directory.
    Get-ChildItem -LiteralPath $build.FullName -File | Remove-Item
    Remove-Item -LiteralPath $build.FullName
}
