# pluginval（Tracktion のプラグイン自動検査ツール）で、ビルドした DF-8 の VST3 を検査する。
# 初回は pluginval を GitHub から取ってきて build\tools\pluginval に置く（リポジトリには入れない）。
# 使い方: powershell -ExecutionPolicy Bypass -File scripts\validate.ps1 [-Config debug|release] [-Strictness 1〜10]
#         [-Plugin <DF-8.vst3 の場所>] [-RequireValidator]
param(
    [ValidateSet("debug", "release")]
    [string]$Config = "release",
    [ValidateRange(1, 10)]
    [int]$Strictness = 10,
    [string]$Plugin,            # 検査する VST3（指定がなければ、ビルドしたもの）
    [switch]$RequireValidator   # validator.exe がなければ止まる（自動リリース用）
)
$ErrorActionPreference = "Stop"

$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$toolDir = Join-Path $root "build\tools\pluginval"
$pluginval = Join-Path $toolDir "pluginval.exe"
if (-not (Test-Path $pluginval)) {
    New-Item -ItemType Directory -Force -Path $toolDir | Out-Null
    $zip = Join-Path $toolDir "pluginval_Windows.zip"
    Invoke-WebRequest -Uri "https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_Windows.zip" -OutFile $zip
    Expand-Archive -Path $zip -DestinationPath $toolDir -Force
    Remove-Item $zip
    # 確かめてある pluginval 1.0.4 と同じものか
    if ((Get-FileHash $pluginval -Algorithm SHA256).Hash -ne "f4ac5c31c5544a434f73e686b816861d92c22ae849d69ad693681cbc9522fcd8") {
        Remove-Item $pluginval
        throw "pluginval.exe is not the expected file"
    }
}

$configDir = if ($Config -eq "release") { "Release" } else { "Debug" }
if (-not $Plugin) { $Plugin = Join-Path $root "build\DF8_artefacts\$configDir\VST3\DF-8.vst3" }
if (-not (Test-Path $Plugin)) { throw "DF-8.vst3 not found. Build the $configDir configuration first." }
$logDir = Join-Path $toolDir "logs"
New-Item -ItemType Directory -Force -Path $logDir | Out-Null

# pluginval は画面を持つアプリとして作られているので、そのまま起動すると PowerShell は終わりを待たず、出力も捨ててしまう。
# 出力をパイプで受け取ると、終わるまで待って表示する。結果は logs にも残す
# Steinberg の VST3 validator (VST3 SDK で組む) が build\tools\pluginval\validator.exe にあれば一緒に走らせる
# 順番と乱数を変えて 3 回: 1 回だけでは見つからない不具合がある（BZ-16 で実際にあった）
$extra = @("--repeat", "3", "--randomise")
$validator = Join-Path $toolDir "validator.exe"
if (Test-Path $validator) { $extra += @("--vst3validator", $validator) }
elseif ($RequireValidator) { throw "validator.exe not found in $toolDir" }
else { Write-Host "validator.exe not found: the VST3 validator is skipped" }
& $pluginval --strictness-level $Strictness @extra --output-dir $logDir --validate (Resolve-Path $Plugin).Path 2>&1 | ForEach-Object { "$_" }
$code = $LASTEXITCODE
Write-Host ""
Write-Host ("DF-8.vst3 (strictness {0}): {1}" -f $Strictness, $(if ($code -eq 0) { "passed" } else { "FAILED" }))
exit $code
