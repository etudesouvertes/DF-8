# Packaging/THIRD-PARTY.txt を作る: 部品の一覧 (THIRD-PARTY-header.txt) のあとに、各ライセンスの全文を並べる。
# 全文はサブモジュールのソースに入っているものをそのまま使う (AD-6 の package.ps1 と同じ形)。
# 使い方: リポジトリの最上位で  powershell -ExecutionPolicy Bypass -File scripts\make_third_party.ps1
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$version = (Select-String -Path "CMakeLists.txt" -Pattern 'project\(Aether8 VERSION ([0-9.]+)\)').Matches[0].Groups[1].Value
$juce = "external\JUCE\modules"

function Read-Text([string]$path) { [IO.File]::ReadAllText((Resolve-Path $path)) }
# ソースの先頭のコメントから、行の範囲を取り出す ("// " を外す)
function Read-Comment([string]$path, [int]$from, [int]$to) {
    $lines = [IO.File]::ReadAllLines((Resolve-Path $path))
    ($lines[($from - 1)..($to - 1)] | ForEach-Object { $_ -replace '^//\s?', '' }) -join "`n"
}

$licences = [ordered]@{
    "zlib"                                   = Read-Text "$juce\juce_core\zip\zlib\LICENSE"
    "HarfBuzz"                               = Read-Text "$juce\juce_graphics\fonts\harfbuzz\COPYING"
    "SheenBidi"                              = Read-Text "$juce\juce_graphics\unicode\sheenbidi\LICENSE"
    "LunaSVG"                                = Read-Text "$juce\juce_graphics\drawables\lunasvg\LICENSE"
    "PlutoVG"                                = Read-Text "$juce\juce_graphics\drawables\lunasvg\plutovg\LICENSE"
    "libpng"                                 = Read-Text "$juce\juce_graphics\image_formats\pnglib\LICENSE"
    "Independent JPEG Group's JPEG software" = Read-Text "$juce\juce_graphics\image_formats\jpglib\README"
    "VST3 SDK"                               = Read-Text "$juce\juce_audio_processors_headless\format_types\VST3_SDK\LICENSE.txt"
}

$text = (Read-Text "Packaging\THIRD-PARTY-header.txt").Replace("@VERSION@", $version)
$line = "=" * 78
foreach ($name in $licences.Keys) { $text += "`n`n$line`n$name`n$line`n`n" + $licences[$name].Trim() }
$text = (($text + "`n") -replace "`r`n", "`n") -replace "`n", "`r`n"
# UTF-8 (BOM 付き。古いメモ帳でも文字化けしない)、改行は CRLF
[IO.File]::WriteAllText((Join-Path $root "Packaging\THIRD-PARTY.txt"), $text, (New-Object System.Text.UTF8Encoding $true))
Write-Host "Wrote Packaging\THIRD-PARTY.txt (Aether-8 $version, $($licences.Count) licence texts)"
