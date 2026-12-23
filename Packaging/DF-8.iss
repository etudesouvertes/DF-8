; DF-8 のインストーラー（Inno Setup 6）。scripts\package.ps1 が、版と集めたファイルの場所を渡して作る:
;   ISCC.exe /DAppVersion=1.0.0 "/DStage=...\dist\DF-8 1.0.0" /O...\dist Packaging\DF-8.iss
; 同梱の音色は DF-8 の中に埋め込んであり、使う人が最初に開いたときに、その人の Documents へ書き出す。
; ここでは置かない（管理者として動くので、別の人の Documents に入ることがあるため）

#ifndef AppVersion
  #error AppVersion is not set (use scripts\package.ps1)
#endif
#ifndef Stage
  #error Stage is not set (use scripts\package.ps1)
#endif

[Setup]
; AppId は変えない（変えると、新しい版が別の製品として入る）
AppId={{8D0C3B52-6E1F-4C8A-9B7D-2F5A41E0DF08}
AppName=DF-8
AppVersion={#AppVersion}
AppVerName=DF-8 {#AppVersion}
AppPublisher=Études ouvertes
AppCopyright=(C) 2026 Études ouvertes
AppPublisherURL=https://github.com/etudesouvertes/DF-8
AppSupportURL=https://github.com/etudesouvertes/DF-8/issues
AppUpdatesURL=https://github.com/etudesouvertes/DF-8/releases
VersionInfoVersion={#AppVersion}
PrivilegesRequired=admin
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
DefaultDirName={autopf}\Etudes ouvertes\DF-8
DisableProgramGroupPage=yes
OutputBaseFilename=DF-8-{#AppVersion}-win64-setup
SetupIconFile=..\build\DF8_artefacts\JuceLibraryCode\icon.ico
UninstallDisplayIcon={uninstallexe}
UninstallDisplayName=DF-8
WizardStyle=modern
ShowLanguageDialog=auto
Compression=lzma2
SolidCompression=yes
; 使用中の DAW を勝手に閉じない（保存していない曲を失わないように）。下の WaitUntilFree で、閉じてもらうよう案内する
CloseApplications=no
RestartApplications=no

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"

[Messages]
en.ConfirmUninstall=Remove %1 from this computer?%n%nYour voices (Documents\Etudes ouvertes\DF-8) and settings are kept.
ja.ConfirmUninstall=%1 をこのパソコンから削除しますか？%n%n音色（ドキュメント\Etudes ouvertes\DF-8）と設定は残ります。

[CustomMessages]
en.TypeFull=VST3 plug-in and Standalone
ja.TypeFull=VST3 プラグインと Standalone 版
en.TypeCustom=Choose what to install
ja.TypeCustom=入れるものを選ぶ
en.CompVst3=VST3 plug-in (for use in a DAW)
ja.CompVst3=VST3 プラグイン（DAW の中で使う）
en.CompStandalone=Standalone (runs without a DAW)
ja.CompStandalone=Standalone 版（DAW なしで動く）
en.Manual=DF-8 Manual
ja.Manual=DF-8 マニュアル
en.InUse=DF-8 is in use. Save your work, close your DAW and DF-8, then click Retry.
ja.InUse=DF-8 が使われています。作業を保存して DAW と DF-8 を閉じてから、「再試行」を押してください。
en.InUseStop=DF-8 is in use, so nothing was changed. Close your DAW and DF-8, then try again.
ja.InUseStop=DF-8 が使われているため、何も変更していません。DAW と DF-8 を閉じてから、もう一度お試しください。

[Types]
Name: "full"; Description: "{cm:TypeFull}"
Name: "custom"; Description: "{cm:TypeCustom}"; Flags: iscustom

[Components]
Name: "vst3"; Description: "{cm:CompVst3}"; Types: full
Name: "standalone"; Description: "{cm:CompStandalone}"; Types: full

[InstallDelete]
; 前の版の VST3 のうち、新しい版にないファイルが残らないように
Type: filesandordirs; Name: "{commoncf64}\VST3\Etudes ouvertes\DF-8.vst3"; Components: vst3

[Files]
Source: "{#Stage}\VST3\Etudes ouvertes\DF-8.vst3\*"; DestDir: "{commoncf64}\VST3\Etudes ouvertes\DF-8.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Stage}\Standalone\DF-8.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#Stage}\*.html"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Stage}\*.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Etudes ouvertes\DF-8"; Filename: "{app}\DF-8.exe"; Components: standalone
Name: "{autoprograms}\Etudes ouvertes\{cm:Manual}"; Filename: "{app}\DF-8 Manual (日本語).html"; Languages: ja
Name: "{autoprograms}\Etudes ouvertes\{cm:Manual}"; Filename: "{app}\DF-8 Manual (English).html"; Languages: en

[Run]
; 管理者ではなく、元のユーザーとして起動する（音色がその人の Documents に入るように）
Filename: "{app}\DF-8.exe"; Description: "{cm:LaunchProgram,DF-8}"; Components: standalone; Flags: nowait postinstall skipifsilent runasoriginaluser

[Code]
function IsFree(const Path: String): Boolean;
var
  Stream: TFileStream;
begin
  Result := True;
  if FileExists(Path) then
  try
    Stream := TFileStream.Create(Path, fmOpenReadWrite or fmShareExclusive);
    Stream.Free;
  except
    Result := False;
  end;
end;

{ DAW か Standalone が DF-8 を使っている間は待つ。やめるなら False }
function WaitUntilFree: Boolean;
begin
  Result := True;
  while not (IsFree(ExpandConstant('{commoncf64}\VST3\Etudes ouvertes\DF-8.vst3\Contents\x86_64-win\DF-8.vst3'))
             and IsFree(ExpandConstant('{app}\DF-8.exe'))) do
    if SuppressibleMsgBox(CustomMessage('InUse'), mbError, MB_RETRYCANCEL, IDCANCEL) <> IDRETRY then
    begin
      Result := False;
      Exit;
    end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  if WaitUntilFree then
    Result := ''
  else
    Result := CustomMessage('InUseStop');
end;

function InitializeUninstall: Boolean;
begin
  Result := WaitUntilFree;
end;
