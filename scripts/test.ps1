# DF-8 の検査（音源・音色のライブラリーと画面・メモリの確保）を全部走らせる（CPU の数まで同時に）。1 つでも失敗したら、終了コード 1 で終わる。
# 使い方: powershell -ExecutionPolicy Bypass -File scripts\test.ps1 [-NoBuild]
# 結果は build\test-logs に残る。pluginval は scripts\validate.ps1
param([switch]$NoBuild)
$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Set-Location $root

$suites = "Engine", "Library", "Realtime"
$targets = $suites | ForEach-Object { "DF8${_}Test" }
if (-not $NoBuild) {
    $cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
    if (-not $cmake) {
        $cmake = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -ErrorAction SilentlyContinue |
            Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName
    }
    if (-not $cmake) { throw "cmake.exe not found" }
    & $cmake --build build --config Release --target $targets --parallel
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
}
foreach ($target in $targets) { if (-not (Test-Path "build\Release\$target.exe")) { throw "$target.exe not found. Build it first." } }

$logDir = Join-Path $root "build\test-logs"
New-Item -ItemType Directory -Force $logDir | Out-Null
$limitMinutes = 15
$running = @()
foreach ($suite in $suites) {
    while (@($running | Where-Object { -not $_.Process.HasExited }).Count -ge [Environment]::ProcessorCount) { Start-Sleep -Milliseconds 200 }
    $out = Join-Path $logDir $suite
    New-Item -ItemType Directory -Force $out | Out-Null
    $p = Start-Process (Join-Path $root "build\Release\DF8${suite}Test.exe") -ArgumentList "`"$out`"" -WorkingDirectory $root -NoNewWindow -PassThru `
        -RedirectStandardOutput "$out.txt" -RedirectStandardError "$out.err.txt"
    $null = $p.Handle  # これがないと、終わったあとで ExitCode が読めない
    $running += [pscustomobject]@{ Suite = $suite; Process = $p; Log = "$out.txt" }
}

$failed = @()
$deadline = (Get-Date).AddMinutes($limitMinutes)
foreach ($r in $running) {
    $left = [Math]::Max(1, [int]($deadline - (Get-Date)).TotalMilliseconds)
    $inTime = $r.Process.WaitForExit($left)
    if (-not $inTime) { $r.Process.Kill(); $r.Process.WaitForExit() }
    $lines = @([IO.File]::ReadAllLines($r.Log))
    $ok = @($lines | Where-Object { $_ -cmatch '^OK\b|\bok$' }).Count
    $ng = @($lines | Where-Object { $_ -cmatch '^NG\b|\bFAIL$' })
    # 1 つも結果が出ていないのも失敗にする（何も確かめずに通らないように）
    $good = $inTime -and $r.Process.ExitCode -eq 0 -and $ok -gt 0 -and $ng.Count -eq 0
    $note = if (-not $inTime) { "stopped after $limitMinutes minutes" } else { "exit $($r.Process.ExitCode)" }
    Write-Host ("{0}  {1,-12} OK {2,4}  NG {3,3}  {4}" -f $(if ($good) { "passed" } else { "FAILED" }), $r.Suite, $ok, $ng.Count, $note)
    if (-not $good) {
        $failed += $r.Suite
        $shown = if ($ng.Count) { $ng } else { $lines | Select-Object -Last 15 }
        $shown | ForEach-Object { Write-Host "    $_" }
        # GitHub では、落ちた検査を実行結果のページにも出す（ログインしなくても読める）
        if ($env:GITHUB_ACTIONS) { Write-Host "::error title=$($r.Suite) test failed ($note)::$(($shown -join '%0A'))" }
    }
}
if ($failed) { Write-Host "FAILED: $($failed -join ', ')"; exit 1 }
Write-Host "All tests passed"
exit 0
