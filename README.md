# Études ouvertes DF-8

昔のアナログ・ポリシンセの音作りを計算で再現する、8 ボイスのシンセサイザーです（Windows・VST3 / Standalone・無料・オープンソース）。
A free and open-source eight-voice synthesizer for Windows (VST3 / Standalone) that models the sound of classic analog polysynths.

**[日本語](#日本語) · [English](#english)**

<p align="center"><img src="docs/manual/images/main.png" width="720" alt="DF-8"></p>

<p align="center"><a href="https://github.com/etudesouvertes/DF-8/releases/latest"><b>ダウンロード / Download</b></a></p>

---

## 日本語

### できること
- 3 つのオシレーター、サブオシレーター、ノイズ、ハードシンク、リングモジュレーター。
- **3 つの系統のフィルター:** Moog 風のラダー、Oberheim SEM 風のマルチモード、その 2 つの直列。
- **変調:** Prophet 風の Poly Mod、テンポに合う 2 つの LFO、アフタータッチ（鍵ごと・チャンネル）。
- **アナログの揺らぎ:** Vintage つまみで、ボイスごとの部品の個体差と、ゆっくりした音程の揺れを加えます。
- Poly / Unison / Mono の 3 つのモードと、Poly で 1 音に 2〜4 ボイスを重ねる Stack。
- 最大 32 ステップのアルペジエーター。強さ・長さ・オクターブ・休みをステップごとに描けます。
- エフェクト（ドライブ、EQ、フェイザー、コーラス、ディレイ、リバーブ）。
- 音色をバンク・カテゴリー・タグで整理する Library。同梱の音色は 261 種類。
- 波形とスペクトルの表示（2D / 3D）、画面の鍵盤と PC キーボードでの演奏。
- つまみの説明と案内は、日本語と英語で切り替えられます。

### 動く環境
- Windows 10 / 11（64 ビット）
- VST3 プラグインを使える DAW（Reaper、Ableton Live、Cubase、FL Studio、Bitwig など）。DAW がなくても、Standalone 版で鳴らせます。

Mac には対応していません。

### 入れ方
1. [配布ページ](https://github.com/etudesouvertes/DF-8/releases/latest)から `DF-8-<版>-win64-setup.exe` を落とします。
2. DAW を閉じてから開き、画面の案内に沿って進めます。VST3 プラグインと Standalone 版の、片方だけを入れることもできます。
3. DAW を起動して、プラグインを探し直します。インストゥルメント（音源）の扱いで、「Etudes ouvertes」の「DF-8」として表示されます。

コード署名をしていないため、「Windows によって PC が保護されました」と出ることがあります。配布ページから落としたファイルであれば、「詳細情報」→「実行」で開けます。
手で入れたい方には、zip もあります。入れ方は、中の README.txt をご覧ください。

### 使い方
同梱のマニュアル（HTML、日本語と英語）をご覧ください。インストーラーで入れたときは、スタートメニューの「Etudes ouvertes」から開けます。画面のつまみにマウスを重ねても、説明が出ます。

### 不具合の報告と質問
[Issues](https://github.com/etudesouvertes/DF-8/issues) にお願いします（GitHub のアカウントが要ります）。日本語でも英語でも構いません。個別のご質問への回答や、修正の時期はお約束できません。

### ソースからのビルド
[開発メモ](docs/development.md)に、ビルドの手順、音源の作り、テストをまとめています。

### ライセンス
DF-8 は [GNU Affero General Public License v3](LICENSE)（AGPLv3）で公開しているフリーソフトウェアです。無料で使え、改変・再配布もできます。改変したものを配るときは、同じ AGPLv3 でソースも公開してください。DF-8 で作った音や音色ファイルは、ご自由にお使いください。

Études ouvertes のロゴ（[Resources/Icons](Resources/Icons/README.md)）は AGPLv3 の対象外です（© 2026 Études ouvertes. All rights reserved）。改変版を配るときは、ロゴを外すか差し替えてください。

使っている部品（JUCE、VST3 SDK など）のライセンスは [THIRD-PARTY.txt](Packaging/THIRD-PARTY.txt) にあります。

Moog、Oberheim、Prophet などの名前は、音の系統を説明するために使っています。各社の商標であり、DF-8 は各社と関係ありません。

---

## English

### What it does
- Three oscillators, sub oscillator, noise, hard sync and ring modulator.
- **Three kinds of filter:** a Moog-style ladder, an Oberheim SEM-style multimode, or both in series.
- **Modulation:** Prophet-style Poly Mod, two LFOs with tempo sync, and aftertouch (per key or channel).
- **Analog drift:** the Vintage knob gives each voice its own small errors, and lets the pitch wander slowly.
- Poly, Unison and Mono modes, plus Stack, which layers 2 to 4 voices on each note in Poly.
- An arpeggiator with up to 32 steps. Draw the velocity, gate, octave and rests for each step.
- Effects: drive, EQ, phaser, chorus, delay and reverb.
- A Library that organizes voices by bank, category and tag. 261 bundled voices.
- Waveform and spectrum display (2D / 3D); play with the on-screen keyboard or your computer keyboard.
- Knob help and messages in English or Japanese.

### Requirements
- Windows 10 / 11 (64-bit)
- A DAW that hosts VST3 plug-ins (Reaper, Ableton Live, Cubase, FL Studio, Bitwig, etc.). Without a DAW, you can play the Standalone version.

There is no Mac version.

### Installation
1. Download `DF-8-<version>-win64-setup.exe` from the [releases page](https://github.com/etudesouvertes/DF-8/releases/latest).
2. Close your DAW, open the file and follow the steps. You can install only the VST3 plug-in or only the Standalone version.
3. Start your DAW and let it rescan plug-ins. DF-8 appears as an instrument: "DF-8" by "Etudes ouvertes".

DF-8 is not code-signed, so Windows may say "Windows protected your PC". If you downloaded the file from the releases page, click "More info" → "Run anyway".
If you prefer to copy the files yourself, there is also a zip. The README.txt inside explains how.

### How to use
See the included manual (HTML, English and Japanese). If you used the installer, it is in the Start menu under "Etudes ouvertes". You can also hover over any knob to see what it does.

### Bug reports and questions
Please use [Issues](https://github.com/etudesouvertes/DF-8/issues) (you need a GitHub account), in English or Japanese. Individual replies and the timing of fixes cannot be promised.

### Building from source
The [development notes](docs/development.md) (in Japanese) cover the build steps, the engine and the tests.

### License
DF-8 is free software under the [GNU Affero General Public License v3](LICENSE) (AGPLv3). You may use it free of charge, change it and pass it on. If you distribute a changed version, publish its source code under the same AGPLv3. Sounds and voice files you make with DF-8 are yours to use freely.

The Études ouvertes logo ([Resources/Icons](Resources/Icons/README.md)) is not covered by the AGPLv3 (© 2026 Études ouvertes. All rights reserved). Remove or replace it if you distribute a changed version.

Licenses of the components used (JUCE, VST3 SDK, etc.) are in [THIRD-PARTY.txt](Packaging/THIRD-PARTY.txt).

Names such as Moog, Oberheim and Prophet are used only to describe families of sound. They are trademarks of their owners, who are not connected with DF-8.
