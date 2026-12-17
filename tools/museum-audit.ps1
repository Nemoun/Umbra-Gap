param(
    [ValidateSet('features', 'route', 'benchmark', 'shots', 'v2-benchmark', 'v2-shots', 'v2-play', 'v2-windows', 'v2-margins', 'v2-play-benchmark', 'v2-play-shots', 'v2-observation-shots', 'v2-look-shots', 'v2-decoration-shots', 'v2-gallery-shots', 'v2-interior-shots', 'v2-reflection-shots', 'v2-ao-shots', 'v2-wood-shots', 'v2-rollout-shots', 'v2-portal-shots', 'v2-lawn-shots', 'v2-lantern-shots', 'v2-fountain-shots', 'v2-motion')][string]$Mode = 'route',
    [string]$Build = 'build',
    [string]$Output = 'docs/audit',
    [ValidateSet('reference', 'short', 'search')][string]$Route = 'short',
    [string]$Candidate = 'inner',
    [ValidateSet('v1', 'v2')][string]$Level = 'v1',
    [int]$Seed = 0,
    [double]$Phase = -1,
    [double]$PhaseStep = .25,
    [ValidateSet('all', 'walk', 'run', 'crouch', 'mixed')][string]$Strategy = 'all',
    [ValidateSet('all', 'none', 'bell', 'shutdown', 'shadow', 'drag', 'lamp', 'box')][string]$Disable = 'all',
    [string]$BeforeLevel
)

$ErrorActionPreference = 'Stop'
if ($Route -eq 'search' -and $Mode -ne 'route') {
    throw 'Use -Mode route for the candidate search.'
}
$repo = Split-Path $PSScriptRoot -Parent
$buildPath = (Resolve-Path (Join-Path $repo $Build)).Path
$outputPath = (New-Item -ItemType Directory -Force (Join-Path $repo $Output)).FullName
$cache = Get-Content (Join-Path $buildPath 'CMakeCache.txt')
function Get-CacheValue([string]$Name) {
    $line = $cache | Where-Object { $_ -match "^${Name}:[^=]+=" } | Select-Object -First 1
    if (!$line) { throw "Configure the game build first. Missing $Name." }
    return ($line -split '=', 2)[1]
}

$compiler = Get-CacheValue 'CMAKE_CXX_COMPILER'
$gl = Get-CacheValue 'GL_LIBS_ROOT'
$objRoot = Join-Path $buildPath 'CMakeFiles/umbra_gap.dir/src'
$objects = Get-ChildItem $objRoot -Recurse -Filter '*.cpp.obj' | Where-Object Name -ne 'main.cpp.obj'
$executable = Join-Path $buildPath 'museum-audit.exe'
& $compiler -std=c++17 -O2 -fno-access-control -DGLEW_STATIC "-I$gl/include" `
    (Join-Path $PSScriptRoot 'museum-audit.cpp') @($objects.FullName) `
    '-Wl,--wrap=glDrawArrays,--wrap=glDrawElements' `
    (Join-Path $buildPath 'libumbra_glew.a') "$gl/lib/libglfw3dll.a" `
    -lopengl32 -lgdi32 -lwinmm -static -o $executable
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if ($Mode -eq 'features') {
    foreach ($version in 'v1', 'v2') {
        & $executable features $outputPath $version
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    exit 0
}

$rawPath = Join-Path $buildPath 'museum-audit-data'
$null = New-Item -ItemType Directory -Force $rawPath
if ($Mode -in 'v2-interior-shots', 'v2-reflection-shots', 'v2-ao-shots', 'v2-wood-shots') {
    & $executable $Mode $rawPath $Candidate
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & node (Join-Path $PSScriptRoot 'museum-audit.js') $Mode $rawPath $outputPath $Candidate
    exit $LASTEXITCODE
}
if ($Mode -eq 'v2-motion') {
    & $executable $Mode $rawPath $Candidate
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & node (Join-Path $PSScriptRoot 'museum-audit.js') $Mode $rawPath $outputPath $Candidate
    exit $LASTEXITCODE
}
if ($Mode -in 'v2-observation-shots', 'v2-decoration-shots', 'v2-gallery-shots', 'v2-rollout-shots', 'v2-portal-shots', 'v2-lawn-shots', 'v2-lantern-shots', 'v2-fountain-shots') {
    if (!$BeforeLevel) { throw 'Pass the pre-change museum-v2-play.json with -BeforeLevel.' }
    $baseline = if ($BeforeLevel -ceq 'M30b') { 'M30b' } else { (Resolve-Path -LiteralPath $BeforeLevel).Path }
    & $executable $Mode $rawPath $baseline
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $imageMode = if ($Mode -eq 'v2-decoration-shots') { 'v2-look-shots' } else { $Mode }
    & node (Join-Path $PSScriptRoot 'museum-audit.js') $imageMode $rawPath $outputPath $BeforeLevel
    exit $LASTEXITCODE
}
if ($Mode -eq 'v2-play') {
    & $executable $Mode $outputPath $Candidate
    exit $LASTEXITCODE
}
if ($Mode -eq 'v2-windows' -or $Mode -eq 'v2-margins') {
    & $executable $Mode $outputPath $Candidate
    exit $LASTEXITCODE
}
if ($Mode -eq 'v2-play-shots') {
    foreach ($phaseName in @('before', 'after')) {
        & $executable "v2-play-$phaseName" $rawPath $Candidate
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    & node (Join-Path $PSScriptRoot 'museum-audit.js') $Mode $rawPath $outputPath
    exit $LASTEXITCODE
}
if ($Mode -eq 'v2-play-benchmark') {
    & $executable $Mode $rawPath $Candidate
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & node (Join-Path $PSScriptRoot 'museum-audit.js') $Mode $rawPath $outputPath
    exit $LASTEXITCODE
}
if ($Mode -eq 'v2-look-shots') {
    & $executable $Mode $rawPath $Candidate
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & node (Join-Path $PSScriptRoot 'museum-audit.js') $Mode $rawPath $outputPath
    exit $LASTEXITCODE
}
if ($Mode -eq 'route' -and $Route -eq 'search' -and $Level -eq 'v2') {
    $culture = [Globalization.CultureInfo]::InvariantCulture
    $config = "$Seed $($Phase.ToString($culture)) $($PhaseStep.ToString($culture)) $Strategy $Disable"
    & $executable v2-search $outputPath $config
    exit $LASTEXITCODE
}
if ($Mode -eq 'v2-benchmark') {
    $replay = Join-Path $rawPath 'museum-v2-route.txt'
    & (Join-Path $buildPath 'tests/museum_v2_geometry.exe') (Join-Path $repo 'assets/levels/museum-v2.json') $replay
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & $executable $Mode $rawPath $replay
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & node (Join-Path $PSScriptRoot 'museum-audit.js') v2-benchmark $rawPath $outputPath
    exit $LASTEXITCODE
}
if ($Mode -eq 'v2-shots') {
    & $executable v2-verify-unlock $rawPath $Route
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    foreach ($phase in @('before', 'after')) {
        & $executable "v2-shots-$phase" $rawPath $Route
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    & node (Join-Path $PSScriptRoot 'museum-audit.js') v2-shots $rawPath $outputPath
    exit $LASTEXITCODE
}
& $executable $Mode $rawPath $Route
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if ($Mode -eq 'shots') {
    & node (Join-Path $PSScriptRoot 'museum-audit.js') shots $rawPath $outputPath
    exit $LASTEXITCODE
}
Copy-Item (Join-Path $rawPath "$Mode-$Route.csv") $outputPath
