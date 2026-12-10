param(
    [ValidateSet('route', 'benchmark', 'shots', 'v2-benchmark', 'v2-shots')][string]$Mode = 'route',
    [string]$Build = 'build',
    [string]$Output = 'docs/audit',
    [ValidateSet('reference', 'short', 'search')][string]$Route = 'short'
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

$rawPath = Join-Path $buildPath 'museum-audit-data'
$null = New-Item -ItemType Directory -Force $rawPath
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
