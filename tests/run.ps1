# Build the application and its regression harness with the same project settings.
param(
    [ValidateSet('Debug', 'Profile', 'Release')]
    [string[]]$Configuration = @('Release'),
    [switch]$Rebuild,
    [switch]$Hardware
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

function Test-JncLaunch([string]$Game, [string]$WorkingDirectory, [string]$Log, [string]$ExpectedError, [string]$Option = '--smoke-test') {
    $process = Start-Process -FilePath $Game -ArgumentList $Option -WorkingDirectory $WorkingDirectory `
        -WindowStyle Hidden -PassThru -RedirectStandardError $Log
    if (!$process.WaitForExit(60000)) {
        $process.Kill()
        $process.WaitForExit()
        throw "Timed out waiting for $Game"
    }
    $process.WaitForExit()
    $diagnostic = [IO.File]::ReadAllText($Log)
    if ($ExpectedError) {
        if ($process.ExitCode -ne 1 -or !$diagnostic.Contains($ExpectedError)) {
            throw "Expected a launch error containing $ExpectedError. Exit code $($process.ExitCode). $diagnostic"
        }
    }
    elseif ($process.ExitCode -ne 0) {
        throw "Game launch failed with exit code $($process.ExitCode). $diagnostic"
    }
}

foreach ($config in $Configuration) {
    Write-Host "Building and testing x64 $config"
    Build-Jnc $config $false
    $bin = "$root\Bin\$config"
    $game = "$bin\DirectX_Game_$config.exe"
    foreach ($output in $game, "$bin\Shaders\PixelShader.cso", "$bin\Shaders\VertexShader.cso") {
        if (!(Test-Path -LiteralPath $output -PathType Leaf)) { throw "Missing build output $output" }
    }
    Build-Jnc $config $true
    $work = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ("jnc-tests-" + [guid]::NewGuid()))
    Push-Location -LiteralPath $work.FullName
    try {
        $scratch = $work.FullName
        Test-JncLaunch $game $scratch "$scratch\startup.log"
        if ($Hardware) {
            Test-JncLaunch $game $scratch "$scratch\hardware.log" -Option '--smoke-test-hardware'
            Write-Host "Hardware smoke test passed for $config"
        }
        & "$root\Bin\Tests\$config\JNC_Regression.exe"
        if ($LASTEXITCODE -ne 0) { throw "$config regression tests failed with exit code $LASTEXITCODE" }

        # Leave exactly one texture out of a private copy. The working directory still has a valid one.
        Copy-Item -LiteralPath $game, "$bin\settings.json", "$bin\stars.json" -Destination $scratch
        New-Item -ItemType Directory -Path "$scratch\Shaders", "$scratch\Textures" | Out-Null
        Copy-Item -LiteralPath "$bin\Shaders\VertexShader.cso", "$bin\Shaders\PixelShader.cso" -Destination "$scratch\Shaders"
        Get-ChildItem -LiteralPath "$bin\Textures" -File | Where-Object Name -ne 'warpmap.png' |
            Copy-Item -Destination "$scratch\Textures"
        Test-JncLaunch "$scratch\DirectX_Game_$config.exe" $bin "$scratch\missing.log" "$scratch\Textures\warpmap.png"
        # Invalid settings must fail before loading any textures.
        [IO.File]::WriteAllText("$scratch\settings.json", '{')
        Test-JncLaunch "$scratch\DirectX_Game_$config.exe" $bin "$scratch\invalid.log" "$scratch\settings.json at byte 1"
        Write-Host "Launch checks passed for $config"
    }
    finally {
        Pop-Location
        Get-ChildItem -LiteralPath $work.FullName -File -Recurse | Remove-Item
        Get-ChildItem -LiteralPath $work.FullName -Directory | Remove-Item
        Remove-Item -LiteralPath $work.FullName
    }
}
