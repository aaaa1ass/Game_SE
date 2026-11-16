param(
    [string]$SourceDirectory = "$env:LOCALAPPDATA\Game_SE\Profiles",
    [string]$OutputDirectory = (Join-Path $PSScriptRoot '..\Diagnostics')
)
$ErrorActionPreference = 'Stop'
$latest = Get-ChildItem -LiteralPath $SourceDirectory -Filter 'performance_*.jsonl' |
    Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (-not $latest)
{
    throw 'No performance JSONL logs found. Run the game with GAME_SE_PROFILE enabled.'
}
$session = $latest.BaseName -replace '_[0-3]$', ''
$destination = Join-Path $OutputDirectory ($session + '_' + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $destination -Force | Out-Null
$files = Get-ChildItem -LiteralPath $SourceDirectory -Filter ($session + '_*.jsonl')
$records = @()
$invalid = 0
foreach ($file in $files)
{
    $copy = Join-Path $destination $file.Name
    Copy-Item -LiteralPath $file.FullName -Destination $copy
    foreach ($line in Get-Content -LiteralPath $copy -Encoding UTF8)
    {
        try
        {
            $records += ($line | ConvertFrom-Json -ErrorAction Stop)
        }
        catch
        {
            ++$invalid
        }
    }
}
$metadata = $records | Where-Object event -EQ 'session_metadata' | Select-Object -First 1
$windows = @($records | Where-Object {
    $_.event -eq 'performance_summary' -and $_.frame_samples -gt 0 -and -not $_.paused
})
$report = @(
    "Session: $session",
    "Build: $($metadata.build)",
    "Renderer: $($metadata.renderer)",
    "GL: $($metadata.gl_version)",
    "Files: $($files.Count); invalid/partial JSON rows skipped: $invalid",
    "Unpaused performance windows: $($windows.Count)",
    'Window p95 values below are per-window statistics, not a pooled session p95.',
    'CPU timers are inclusive; overlapping timers must not be added together.',
    ''
)
foreach ($scene in ($windows | Group-Object scene))
{
    $group = @($scene.Group)
    $frames = ($group | Measure-Object frame_samples -Sum).Sum
    $weightedIntervals = 0.0
    foreach ($row in $group)
    {
        $weightedIntervals += $row.frame_samples * $row.frame_interval_ms.mean
    }
    $mean = $weightedIntervals / $frames
    $report += "Scene: $($scene.Name); frames: $frames; mean interval: $([math]::Round($mean, 3)) ms; observed FPS: $([math]::Round(1000 / $mean, 2))"
    $gpuSamples = 0
    $gpuTotal = 0.0
    foreach ($row in $group)
    {
        if ($row.gpu_render_ms.samples -gt 0)
        {
            $gpuSamples += $row.gpu_render_ms.samples
            $gpuTotal += $row.gpu_render_ms.samples * $row.gpu_render_ms.mean
        }
    }
    if ($gpuSamples -gt 0)
    {
        $report += "GPU mean: $([math]::Round($gpuTotal / $gpuSamples, 3)) ms; delayed samples: $gpuSamples"
    }
    $top = @{}
    foreach ($row in $group)
    {
        foreach ($metric in $row.cpu_inclusive_ms.PSObject.Properties)
        {
            $top[$metric.Name] += $metric.Value.total
        }
    }
    $report += 'Top inclusive CPU timers (total across selected windows, ms):'
    foreach ($entry in ($top.GetEnumerator() | Sort-Object Value -Descending | Select-Object -First 8))
    {
        $report += "  $($entry.Key): $([math]::Round($entry.Value, 3))"
    }
    $report += ''
}
$shaders = @($records | Where-Object event -EQ 'shader_diagnostic')
$report += "Shader diagnostic records: $($shaders.Count)"
if (-not $shaders.Count)
{
    $report += 'This session has no persistent shader diagnostics. Rebuild with the updated logger and reproduce.'
}
foreach ($shader in $shaders)
{
    $report += "  $($shader.label)/$($shader.stage): success=$($shader.success)"
    if ($shader.driver_log)
    {
        $report += $shader.driver_log
    }
}
$report | Set-Content -LiteralPath (Join-Path $destination 'summary.txt') -Encoding UTF8
$report
Write-Output "Saved logs: $destination"
