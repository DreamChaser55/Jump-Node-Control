# Build the application and its regression harness with the same project settings.
param(
    [ValidateSet('Debug', 'Profile', 'Release')]
    [string[]]$Configuration = @('Release'),
    [switch]$Rebuild
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$msbuild = if (Test-Path -LiteralPath $vswhere) {
    & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\Current\Bin\MSBuild.exe' |
        Select-Object -First 1
}
if (!$msbuild) { $msbuild = (Get-Command MSBuild.exe -ErrorAction SilentlyContinue).Source }
if (!$msbuild) { throw 'Install Visual Studio 2022 with the Desktop development with C++ workload.' }

function Build-Jnc([string]$Config, [bool]$Regression) {
    $target = if ($Rebuild) { 'Rebuild' } else { 'Build' }
    & $msbuild "$root\DirectX_Game.sln" /nologo /v:minimal /clp:ErrorsOnly "/t:$target" "/p:Configuration=$Config" /p:Platform=x64 "/p:JncRegression=$Regression"
    if ($LASTEXITCODE -ne 0) { throw "$Config build failed (JncRegression=$Regression)" }
}

foreach ($config in $Configuration) {
    Write-Host "Building and testing x64 $config"
    Build-Jnc $config $false
    $game = "$root\Bin\$config\DirectX_Game_$config.exe"
    foreach ($output in $game, "$root\Shaders\$config\PixelShader_$config.cso", "$root\Shaders\$config\VertexShader_$config.cso") {
        if (!(Test-Path -LiteralPath $output -PathType Leaf)) { throw "Missing build output $output" }
    }
    Build-Jnc $config $true
    $work = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ("jnc-tests-" + [guid]::NewGuid()))
    Push-Location -LiteralPath $work.FullName
    try {
        Copy-Item -LiteralPath "$root\settings.json", "$root\stars.json" -Destination $work.FullName
        & "$root\Bin\Tests\$config\JNC_Regression.exe"
        if ($LASTEXITCODE -ne 0) { throw "$config regression tests failed with exit code $LASTEXITCODE" }
    }
    finally {
        Pop-Location
        Get-ChildItem -LiteralPath $work.FullName -File | Remove-Item
        Remove-Item -LiteralPath $work.FullName
    }
}
