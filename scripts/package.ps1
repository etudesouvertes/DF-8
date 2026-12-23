# DF-8 の配布物（zip とインストーラー）を作る。AD-6 の package.ps1 と同じ形に、インストーラーを足したもの。
# Release でビルドし、マニュアルの HTML を作り、dist\DF-8 <版>\ に集めて、次の 2 つにまとめる。
#   dist\DF-8-<版>-win64-setup.exe   インストーラー（Packaging\DF-8.iss）
#   dist\DF-8-<版>-win64.zip         手で入れる人向け
# 版は CMakeLists.txt の project(DF8 VERSION ...) から取る。
# 使い方: powershell -ExecutionPolicy Bypass -File scripts\package.ps1
# 必要なもの: build フォルダー（CMake で構成済み）、Visual Studio の CMake、Python、pandoc（PATH か環境変数 PANDOC）、
#             Inno Setup 6（winget install JRSoftware.InnoSetup）
$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Set-Location $root

# 版
$cmakeLists = [IO.File]::ReadAllText((Join-Path $root "CMakeLists.txt"))
if ($cmakeLists -notmatch 'project\(\s*DF8\s+VERSION\s+([0-9.]+)') { throw "DF8 VERSION not found in CMakeLists.txt" }
$version = $Matches[1]
Write-Host "DF-8 $version"

# 道具を先に確かめる（ビルドのあとで止まらないように）
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $cmake = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $cmake) { throw "cmake.exe not found" }
if (-not (Test-Path "build\CMakeCache.txt")) { throw "build folder is not configured (run CMake first)" }
if (-not $env:PANDOC -and -not (Get-Command pandoc -ErrorAction SilentlyContinue)) { throw "pandoc not found: install it, or set PANDOC to pandoc.exe" }
$iscc = @("$env:LOCALAPPDATA\Programs", ${env:ProgramFiles(x86)}, $env:ProgramFiles) |
    ForEach-Object { Join-Path $_ "Inno Setup 6\ISCC.exe" } | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw "Inno Setup 6 not found: winget install JRSoftware.InnoSetup" }

# ビルド
& $cmake --build build --config Release --target DF8_VST3 DF8_Standalone
if ($LASTEXITCODE) { exit $LASTEXITCODE }

$vst3 = "build\DF8_artefacts\Release\VST3\DF-8.vst3"
$exe = "build\DF8_artefacts\Release\Standalone\DF-8.exe"

# Visual C++ のランタイムが要る作りになっていないか（入っていない PC で動かないため。CMakeLists.txt の CMAKE_MSVC_RUNTIME_LIBRARY）
foreach ($binary in $exe, "$vst3\Contents\x86_64-win\DF-8.vst3") {
    $bytes = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes((Join-Path $root $binary)))
    if ($bytes -match '(?i)(MSVCP|VCRUNTIME)140[_0-9a-z]*\.dll') { throw "$binary needs $($Matches[0]) (the C++ runtime must be built in)" }
}

# マニュアル（日本語と英語の HTML）と、部品のライセンス
& python -X utf8 tools\build_manual.py build\manual
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& (Join-Path $PSScriptRoot "make_third_party.ps1")

# 作業中の変更があれば知らせる（配布物とリポジトリの中身がずれないように）
$dirty = & git status --porcelain
if ($dirty) {
    Write-Warning "There are uncommitted changes. The package may not match the repository:"
    $dirty | ForEach-Object { Write-Warning "  $_" }
}

# 集める
$stage = "dist\DF-8 $version"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory $stage | Out-Null
$stageFull = (Resolve-Path $stage).Path
# VST3 は会社の名前のフォルダーに入れる（VST3 の置き場所に、このフォルダーごとコピーしてもらう）。
# 英字以外の文字（É）を含むフォルダー名をうまく扱えない DAW や道具があるので、E にする
$vendorDir = Join-Path $stageFull "VST3\Etudes ouvertes"
New-Item -ItemType Directory $vendorDir | Out-Null
Copy-Item $vst3 $vendorDir -Recurse
$standaloneDir = Join-Path $stageFull "Standalone"
New-Item -ItemType Directory $standaloneDir | Out-Null
Copy-Item $exe $standaloneDir
Get-ChildItem "build\manual\DF-8 Manual (*).html" | ForEach-Object { Copy-Item $_.FullName $stageFull }
Copy-Item "Packaging\THIRD-PARTY.txt" $stageFull

# 文書は UTF-8（BOM 付き。古いメモ帳でも文字化けしない）、改行は CRLF
$utf8Bom = New-Object System.Text.UTF8Encoding $true
function Write-Doc([string]$name, [string]$text) {
    $text = ($text -replace "`r`n", "`n") -replace "`n", "`r`n"
    [IO.File]::WriteAllText((Join-Path $stageFull $name), $text, $utf8Bom)
}
Write-Doc "README.txt" ([IO.File]::ReadAllText((Join-Path $root "Packaging\README.txt")).Replace("@VERSION@", $version))
Write-Doc "LICENSE.txt" ([IO.File]::ReadAllText((Join-Path $root "LICENSE")))

# インストーラー
& $iscc /Qp "/DAppVersion=$version" "/DStage=$stageFull" "/O$root\dist" "Packaging\DF-8.iss"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$setup = "dist\DF-8-$version-win64-setup.exe"

# zip。展開すると「DF-8 <版>」のフォルダーが 1 つできるようにする。
# Windows PowerShell 5.1 の Compress-Archive は区切りを \ で書く（zip の決まりは /）ので、.NET で 1 ファイルずつ入れる。
# 名前は UTF-8 で書く（マニュアルの名前の「日本語」が化けないように）
$zip = "dist\DF-8-$version-win64.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open((Join-Path $root $zip), [IO.Compression.ZipArchiveMode]::Create, [Text.Encoding]::UTF8)
try {
    Get-ChildItem $stageFull -Recurse -File | ForEach-Object {
        $entry = "DF-8 $version/" + $_.FullName.Substring($stageFull.Length + 1).Replace("\", "/")
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $_.FullName, $entry, [IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
}
finally { $archive.Dispose() }

Get-ChildItem $stageFull -Recurse -File | ForEach-Object { "  " + $_.FullName.Substring($stageFull.Length + 1) + "  (" + $_.Length + " bytes)" }
foreach ($file in $setup, $zip) {
    Write-Host "Created $file ($([math]::Round((Get-Item $file).Length / 1MB, 1)) MB)"
    Write-Host "  SHA-256 $((Get-FileHash $file -Algorithm SHA256).Hash.ToLower())"
}
