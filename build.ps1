# Configure, build, test.   .\build.ps1 [-Target ChopShop_VST3] [-Test] [-BuildDir E:\chopshop-build]
param(
    [string[]] $Target = @(),
    [switch]   $Test,
    [string]   $BuildDir = 'E:\chopshop-build',
    [string]   $Config = 'Release'
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\env.ps1"

cmake -S $PSScriptRoot -B $BuildDir -G Ninja "-DCMAKE_BUILD_TYPE=$Config" `
      "-DCMAKE_C_COMPILER=cl" "-DCMAKE_CXX_COMPILER=cl" "-DJUCE_DIR=$($env:CHOPSHOP_JUCE -replace '\\','/')"
if ($LASTEXITCODE) { exit $LASTEXITCODE }

$buildArgs = @('--build', $BuildDir)
if ($Target.Count) { $buildArgs += '--target'; $buildArgs += $Target }
cmake @buildArgs
if ($LASTEXITCODE) { exit $LASTEXITCODE }

if ($Test) {
    ctest --test-dir $BuildDir --output-on-failure
    exit $LASTEXITCODE
}
