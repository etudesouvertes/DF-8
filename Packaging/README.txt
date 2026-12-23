Études ouvertes DF-8 @VERSION@

(English follows Japanese.)

==============================================================================
日本語
==============================================================================

DF-8 は、昔のアナログ・ポリシンセの音作りを計算で再現する、8 ボイスのシンセサイザーです。
261 の音色を同梱しています。

■ 動く環境
- Windows 10 / 11（64 ビット）
- VST3 プラグインを使える DAW（Reaper、Ableton Live、Cubase、FL Studio、Bitwig など）
  DAW がなくても、Standalone 版（DF-8.exe）で単体で鳴らせます。
- MIDI キーボード（なくても、画面の鍵盤や PC のキーボードで弾けます）

■ 入れ方（インストーラー: DF-8-@VERSION@-win64-setup.exe）
1. DAW を閉じます。
2. インストーラーを開き、画面の案内に沿って進めます。
   VST3 プラグインと Standalone 版の、片方だけを入れることもできます。
   Windows の警告が出たときは、下の「Windows の警告」をご覧ください。
3. DAW を起動して、プラグインを探し直します（DAW によっては「再スキャン」が必要です）。
   インストゥルメント（音源）の扱いで、「Etudes ouvertes」の「DF-8」として表示されます。
Standalone 版とマニュアルは、スタートメニューの「Etudes ouvertes」から開けます。
新しい版は、そのまま上から入れられます。

■ 入れ方（zip: DF-8-@VERSION@-win64.zip）
zip を展開する前に、zip を右クリック →「プロパティ」→「全般」タブの下にある「セキュリティ」欄の
「許可する」にチェック →「OK」としてください（この欄がなければ不要です）。

VST3 プラグイン:
1. DAW を閉じて、zip を展開します。
2. 「VST3」の中の「Etudes ouvertes」フォルダーを、中身ごと次のフォルダーにコピーします
   （管理者の許可を求められたら許可してください）。
     C:\Program Files\Common Files\VST3
   コピーした後は、次のようになります。
     C:\Program Files\Common Files\VST3\Etudes ouvertes\DF-8.vst3
   「DF-8.vst3」はフォルダーです。中に同じ名前のファイルがありますが、VST3 の決まりの形なので、
   フォルダーのまま動かさずにお使いください。
3. DAW を起動して、プラグインを探し直します。

Standalone 版:
- 「Standalone」の中の DF-8.exe を、好きな場所に置いて起動します。

■ 音の出力と MIDI（Standalone 版）
ウィンドウ左上の「Options」→「Audio/MIDI Settings...」で選びます。

■ 最初に起動したとき
同梱の音色が、次のフォルダーの「Factory」に書き出されます。
  ドキュメント\Etudes ouvertes\DF-8\Voices\Factory
「Library」のページで、一覧から選んで鳴らせます。

■ 大事なこと
- Factory の音色は、新しい版で同梱の音色が変わったときに上書きされます。
  手を加えた音色は、「Save As」で別のバンクに保存してください。
- DF-8 の画面を選んでいる間は、次のキーを DF-8 が受け取り、DAW には届きません。
  DAW のショートカットを使うときは、DAW の画面をクリックしてから押してください。
  - Z の列・Q の列と、その上の列の一部（Z S X D C … / Q 2 W 3 E …）: 鍵盤として音を鳴らす
  - ← →: PC キーボードで鳴らす音のオクターブを上下（Mini Keyboard を出しているとき）
  - ↑ ↓: Library のページで音色を選ぶ
  - Ctrl+Z / Ctrl+Y: 元に戻す / やり直し
  - Esc: 開いている画面を閉じる

■ Windows の警告
DF-8 は個人の無料配布のため、コード署名をしていません。
そのため、インストーラーや Standalone 版を開くと「Windows によって PC が保護されました」と出たり、
管理者の許可の画面に「不明な発行元」と出たりします。
下の「ソースと問い合わせ」の GitHub から落としたものであれば、「詳細情報」→「実行」で開けます。
Windows 11 の「スマート アプリ コントロール」がオンだと、開けないことや、
DAW がプラグインを読み込めないことがあります。

■ 外し方
- インストーラーで入れたとき: Windows の「設定」→「アプリ」→「インストールされているアプリ」で
  DF-8 をアンインストールします。音色と設定は残ります。
- zip から入れたとき: C:\Program Files\Common Files\VST3\Etudes ouvertes の「DF-8.vst3」フォルダーと、
  置いた DF-8.exe を削除します。
設定も消すときは、次のフォルダーも削除します。
  %APPDATA%\Etudes ouvertes\DF-8
  %APPDATA%\DF-8（Standalone 版の音の出力と MIDI の設定）
音色も消すときは、次のフォルダーを削除します。ご自分で保存した音色も消えるので、ご注意ください。
  ドキュメント\Etudes ouvertes\DF-8

■ 使い方
同梱の「DF-8 Manual (日本語).html」をブラウザーで開いてください。
画面のつまみにマウスを重ねると、そのつまみの説明が出ます。右上の「JA / EN」で英語の表示に切り替えられます。

■ ソースと問い合わせ
DF-8 は、GNU Affero General Public License 第 3 版（AGPLv3）で公開しているフリーソフトウェアです。
ソース、最新版、不具合の報告や要望（Issues）は、次の場所です。
  https://github.com/etudesouvertes/DF-8
個別のご質問への回答や、不具合の修正の時期はお約束できません。

■ ライセンス
DF-8 Copyright (C) 2026 Études ouvertes
- DF-8: AGPLv3（LICENSE.txt）。無料で使え、改変・再配布もできます。
  改変したものを配るときは、同じ AGPLv3 でソースも公開してください。
- 本ソフトウェアは無保証です。使ったことによる損害について、作者は責任を負いません。
- DF-8 で作った音や音色ファイルは、ご自由にお使いください（AGPLv3 は、作った音には及びません）。
- 使っている部品（JUCE、VST3 SDK など）のライセンスは THIRD-PARTY.txt にあります。
- Études ouvertes のロゴ（Standalone 版のアイコンと About の画面）は AGPLv3 の対象外です。
  (C) 2026 Études ouvertes. All rights reserved. 改変版を配るときは、ロゴを外すか差し替えてください。

■ 商標など
- VST は Steinberg Media Technologies GmbH の商標です。
- Windows は Microsoft Corporation の商標です。
- マニュアルに出てくる Moog、Oberheim、Prophet などの名前は、音の系統を説明するために使っています。
  各社の商標であり、DF-8 は各社と関係ありません。

==============================================================================
English
==============================================================================

DF-8 is an eight-voice synthesizer that models the sound of classic analog polysynths.
It comes with 261 voices.

■ Requirements
- Windows 10 / 11 (64-bit)
- A DAW that hosts VST3 plug-ins (Reaper, Ableton Live, Cubase, FL Studio, Bitwig, etc.)
  Without a DAW, you can play the Standalone version (DF-8.exe) on its own.
- A MIDI keyboard (optional; you can also play with the on-screen keyboard or your computer keyboard)

■ Installation (installer: DF-8-@VERSION@-win64-setup.exe)
1. Close your DAW.
2. Open the installer and follow the steps. You can install only the VST3 plug-in or only the Standalone version.
   If Windows shows a warning, see "Windows warnings" below.
3. Start your DAW and let it rescan plug-ins (some DAWs need a manual "rescan").
   It appears as an instrument: "DF-8" by "Etudes ouvertes".
The Standalone version and the manual are in the Start menu under "Etudes ouvertes".
Install a new version over the old one.

■ Installation (zip: DF-8-@VERSION@-win64.zip)
Before extracting the zip, right-click it -> Properties -> on the General tab, tick "Unblock" next to
"Security" at the bottom -> OK (if there is no such option, skip this step).

VST3 plug-in:
1. Close your DAW and extract the zip.
2. Copy the "Etudes ouvertes" folder inside "VST3", with its contents, into the folder below
   (allow administrator access if asked).
     C:\Program Files\Common Files\VST3
   After copying, you should have:
     C:\Program Files\Common Files\VST3\Etudes ouvertes\DF-8.vst3
   "DF-8.vst3" is a folder. It contains a file with the same name; this is the standard VST3 layout,
   so keep the folder as it is.
3. Start your DAW and let it rescan plug-ins.

Standalone version:
- Put DF-8.exe from the "Standalone" folder anywhere you like and run it.

■ Audio output and MIDI (Standalone)
Choose them under "Options" -> "Audio/MIDI Settings..." at the top left of the window.

■ First launch
The bundled voices are written to the "Factory" folder here:
  Documents\Etudes ouvertes\DF-8\Voices\Factory
Pick and play them on the "Library" page.

■ Important
- Factory voices are overwritten when a new version changes the bundled voice.
  Save any voice you edit to another bank with "Save As".
- While the DF-8 window has keyboard focus, DF-8 receives the keys below and your DAW does not.
  To use a DAW shortcut on these keys, click the DAW window first.
  - The Z row and Q row and part of the rows above them (Z S X D C ... / Q 2 W 3 E ...): play notes
  - Left / Right: move the computer keyboard's octave (while the Mini Keyboard is shown)
  - Up / Down: choose a voice on the Library page
  - Ctrl+Z / Ctrl+Y: undo / redo
  - Esc: close the open dialog

■ Windows warnings
DF-8 is distributed free by an individual and is not code-signed.
When you open the installer or the Standalone version, Windows may show "Windows protected your PC",
and the administrator prompt may show "Unknown publisher".
If you downloaded it from the GitHub page under "Source code and contact", click "More info" -> "Run anyway".
With Windows 11 Smart App Control turned on, it may not open, or your DAW may be unable to load the plug-in.

■ Uninstalling
- If you used the installer: uninstall DF-8 in Windows Settings -> Apps -> Installed apps.
  Your voices and settings are kept.
- If you used the zip: delete the "DF-8.vst3" folder from
  C:\Program Files\Common Files\VST3\Etudes ouvertes, and delete DF-8.exe.
To remove the settings too, delete these folders:
  %APPDATA%\Etudes ouvertes\DF-8
  %APPDATA%\DF-8 (audio and MIDI settings of the Standalone version)
To remove the voices too, delete this folder. Note that this also deletes voices you saved yourself.
  Documents\Etudes ouvertes\DF-8

■ How to use
Open "DF-8 Manual (English).html" in your web browser.
Hover over any knob to see what it does. Switch the display language with "JA / EN" at the top right.

■ Source code and contact
DF-8 is free software released under the GNU Affero General Public License, version 3 (AGPLv3).
The source code, the latest version, bug reports and requests (Issues) are here:
  https://github.com/etudesouvertes/DF-8
Individual replies and the timing of fixes cannot be promised.

■ License
DF-8 Copyright (C) 2026 Études ouvertes
- DF-8: AGPLv3 (LICENSE.txt). You may use it free of charge, and modify and redistribute it.
  If you distribute a modified version, publish its source code under the same AGPLv3.
- This software comes with no warranty. The author is not liable for any damage arising from its use.
- Sounds and voice files you make with DF-8 are yours to use freely (the AGPLv3 does not cover them).
- Licenses of the components used (JUCE, VST3 SDK, etc.) are in THIRD-PARTY.txt.
- The Études ouvertes logo (the Standalone icon and the About window) is not covered by the AGPLv3.
  (C) 2026 Études ouvertes. All rights reserved. Remove or replace it if you distribute a modified version.

■ Trademarks
- VST is a trademark of Steinberg Media Technologies GmbH.
- Windows is a trademark of Microsoft Corporation.
- Names such as Moog, Oberheim and Prophet in the manual are used only to describe families of sound.
  They are trademarks of their owners, who are not connected with DF-8.
