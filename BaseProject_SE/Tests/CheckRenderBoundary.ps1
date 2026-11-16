$ErrorActionPreference = 'Stop'
$sourceRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../SimpleGame'))

function Get-LocalIncludeClosure([string[]] $entryFiles) {
    $visited = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    $pending = [System.Collections.Generic.Stack[string]]::new()
    foreach ($entry in $entryFiles) { $pending.Push((Join-Path $sourceRoot $entry)) }
    while ($pending.Count -gt 0) {
        $path = [System.IO.Path]::GetFullPath($pending.Pop())
        if (-not $visited.Add($path)) { continue }
        $source = Get-Content -LiteralPath $path -Raw
        foreach ($include in [regex]::Matches($source, '(?m)^\s*#include\s+"([^"]+)"')) {
            $pending.Push((Join-Path (Split-Path $path) $include.Groups[1].Value))
        }
    }
    return @($visited)
}

$presentationFiles = Get-LocalIncludeClosure @('CityPresentation.h', 'LevelPresentation.h')
foreach ($path in $presentationFiles) {
    if ((Split-Path $path -Leaf) -match '^(OpenGLRenderer|RenderResources|RenderQueue|ShaderEffects|PerformanceLog|ModelCache)\.' -or $path -match '[\\/]Dependencies[\\/]') {
        throw "Graphics implementation leaked into presentation: $path"
    }
    $source = Get-Content -LiteralPath $path -Raw
    if ($source -match '\b(gl[A-Z]\w*|glut[A-Z]\w*|glewInit)\s*\(' -or $source -match '(?im)^\s*#include\s*<windows\.h>') {
        throw "Graphics/platform call or header in presentation closure: $path"
    }
}

$publicFiles = Get-LocalIncludeClosure @('OpenGLRenderer.h')
foreach ($path in $publicFiles) {
    if ((Split-Path $path -Leaf) -notin @('OpenGLRenderer.h', 'RenderFrame.h')) {
        throw "Renderer public API imports implementation/game code: $path"
    }
}

$backendFiles = Get-LocalIncludeClosure @('OpenGLRenderer.cpp')
foreach ($path in $backendFiles) {
    if ($path -match '[\\/]Dependencies[\\/]') { continue }
    $source = Get-Content -LiteralPath $path -Raw
    if ($source -match '\b(game|tutorial)::|\b(SceneGraph|ActorData|WorldRole|LevelOne|CityPresentation|LevelPresentation)\b') {
        throw "Game dependency in renderer implementation: $path"
    }
}

[xml]$project = Get-Content -LiteralPath (Join-Path $sourceRoot 'SimpleGame.vcxproj') -Raw
foreach ($item in @($project.Project.ItemGroup.ClInclude) + @($project.Project.ItemGroup.ClCompile)) {
    if ($null -ne $item -and $item.Include -and -not (Test-Path -LiteralPath (Join-Path $sourceRoot $item.Include))) {
        throw "Missing project source/header: $($item.Include)"
    }
}
'Render boundary and project reference checks passed (source inspection only; no build or execution).'
