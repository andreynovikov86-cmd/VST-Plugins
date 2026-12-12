param(
    [string] $BuildDirectory = (Join-Path $PSScriptRoot '../build-windows')
)

$ErrorActionPreference = 'Stop'
$project = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$arguments = @('-S', $project, '-B', $BuildDirectory, '-G', 'Visual Studio 17 2022', '-A', 'x64')
if ($env:MIXCOMP_JUCE_PATH) {
    $arguments += "-DMIXCOMP_JUCE_PATH=$env:MIXCOMP_JUCE_PATH"
}

cmake @arguments
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build $BuildDirectory --config Release --parallel 3
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ctest --test-dir $BuildDirectory -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$tests = Join-Path $BuildDirectory 'MixCompTests_artefacts/Release/MixCompTests.exe'
$plugin = Join-Path $BuildDirectory 'MixComp_artefacts/Release/VST3/MixComp.vst3'
$module = Join-Path $plugin 'Contents/x86_64-win/MixComp.vst3'
if (-not (Test-Path -LiteralPath $module -PathType Leaf)) {
    throw "The Windows x64 VST3 module was not built at $module"
}
& $tests --host (Resolve-Path -LiteralPath $plugin).Path
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
