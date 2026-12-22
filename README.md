# DF-8

8ボイスのバーチャルアナログ・ポリシンセ（JUCE 9 / VST3・スタンドアロン）。

## 音源の中身
- 発振器 ×3：PolyBLEPで折り返しノイズを抑えたSaw / Pulse / Tri / Saw+Pulse（Cはサイン波も）、サブオシレーター、ノイズ、ハードシンク（AをBに同期）
- フィルター：Moog型の4ポール・ラダー（24/12 dB、遅延なしフィードバック＋tanh飽和、発振可）、Oberheim SEM型のステートバリアブル（LP→ノッチ→HPのモーフ、またはBP）、SEM→ラダーの直列。その前に、カットオフを別に動かせる12 dBのハイパス（レゾナンスなし）
- リングモジュレーター（Yamaha CS型）：オシレーターA×B。和と差の周波数だけが出て、元の音程は消える。金属的な鐘・打楽器・効果音向け
- Poly Mod（Prophet型）：フィルターエンベロープとオシレーターBを、オシレーターAの周波数・パルス幅・カットオフへオーディオレートで送る
- LFO：音程・フィルター・パルス幅・音量（トレモロ）へ。ディレイで、押してからゆっくり効かせられる（ボイスごと）
- Vintage：ボイスごとに部品の個体差を持たせ、ピッチとカットオフをゆっくり揺らす
- ボイス：Poly / Unison（8ボイス重ね、デチューン・ステレオ拡がり付き）/ Mono（レガート・グライド）
- エフェクト：ドライブ → EQ → フェイザー → BBD風コーラス（I / II / I+II）とストリングマシン風の3相アンサンブル（Ensemble）→ ディレイ → リバーブ（Spring：バネ 2 本のモデル、Plate / Hall：8 本のディレイのフィードバック網）の順
  - FX のページ：上の帯の「FX」で、Arp と同じ場所（つまみの上の 3 段）に開きます。上にエフェクトのつながりの図（箱のクリックで、その段を切る / 入れる。切った段は計算もしません）、その下に全部のつまみ
  - ドライブ：Type（Soft：素直に丸める / Tube：片側だけ早く潰れて偶数次の倍音が出る / Fuzz：強く潰れて角ばる）、Amount、Tone（800 Hz を境に高い方と低い方を逆向きに ±6 dB 傾ける）。初期値は Soft・Tone 0 で前と同じ音
  - コーラス：Mode、Rate（揺れの速さを ×0.25〜×4）、Depth（揺れの深さ 0〜200%）、Mix（0% で原音だけ、100% で揺れた音だけ）。Ensemble にも効きます。Mode が Off の間は 3 つのつまみを薄く出します
  - EQ：Low（150 Hz の棚）・Mid（山 / 谷。周波数は 200 Hz〜8 kHz）・High（6 kHz の棚）、それぞれ ±12 dB。初期値はオフ
  - フェイザー：Stages（4 / 6 / 8 段）、Sync（1/16〜8 小節で 1 周。テンポはディレイと同じ）または Rate、Depth、Feedback、Mix。左右で揺れを 1/4 周ずらして広がりを出します。初期値はオフ
  - ディレイ：Mode（Ping-Pong / Stereo / Mono）、Sync（1/32〜1/1、付点・3 連も。テンポは DAW か Arp のページの Tempo）、Hi Cut / Lo Cut（繰り返しを暗く・細く）、Wow（テープの揺れ）。Sync を選んでいる間は Time のつまみを薄く出します
  - リバーブ：Pre-delay（響きが始まるまでの間。部屋ごとの間に足す）、Tone（響きの高い音の減り方）、Lo Cut
  - 鳴らしながら変えてもプチッと鳴りません：つまみの値は 20 ms ほどでなめらかに移り（周波数はオクターブの刻みで）、エフェクトの On / Off は 10 ms（ディレイ・リバーブは 30 ms）でフェードします。種類（Drive の Type、Stages、コーラスの Mode、ディレイの Mode、リバーブの Type）を変えると、いったん原音に下げて切り替え、戻します。ディレイの Mode・リバーブの Type を変えたときは、響きを新しく始めます。音色を切り替えたときも同じです
  - 新しいつまみの初期値は前の固定の値なので、前からある音色は同じ音で鳴ります（ディレイの繰り返しの読み出しだけ、前より細かい位置で読むため、ごくわずかに違います）
- 内部は2倍オーバーサンプリングで、47タップのFIRで間引き
- アルペジエーター：上の帯の「Arp」で、Library と同じ場所（つまみの上の 3 段）にページを開きます。下の段（VOICE・OUTPUT・REVERB）と鍵盤はそのまま使えます。入れている間は「Arp」の字が赤くなります
  - 全体：On、Mode（Up / Down / Up/Down / Played（押した順）/ Random / Chord（押さえた音を全部））、Range（1〜4 オクターブ）、Rate（1/4・1/8・1/8T・1/16・1/16T・1/32）、Latch（離しても鳴らし続け、次に押した和音で入れ替え）、Length（1〜32 拍）、Swing（裏の拍を最大で半拍遅らせる）、Tempo
  - 32 拍の並び：拍ごとに VEL（押したベロシティにかける）・GATE（音の長さ。いちばん上は Tie で次の拍へつなぐ。Mono ならレガートとグライド）・OCT（-2〜+2 オクターブ）・STEP（鳴らす / 休み）。マウスでなぞって描き、ダブルクリックで初期値、番号のクリックでそこまでの長さに。「Reset Steps」で全部の拍を初期値に
  - DAW が再生中なら DAW の拍に合わせ、止まっているときは DAW のテンポで、押した瞬間から刻みます。Standalone では Tempo のつまみで決めます
  - サステインペダルは、アルペジエーターを入れている間は音を伸ばさずに、離した鍵を並びに残します。Panic は Latch で残した和音も止めます
  - 設定は音色（`.df8`）に入ります。前からある音色ファイルは、アルペジエーターが切れた状態で読みます
- 同梱の音色246種（DAWのプログラム一覧にも Init と並んで出ます）。名前が「DF」で始まる36種は DF-8 のための音色で、最初に作った7種と、EQ・フェイザー・ドライブの Type・コーラスの Rate / Mix・ディレイの Sync や Wow などを使った29種です。そのうちタグ「Arp」の14種はアルペジエーターを入れた音色です（和音を押さえたままにすると鳴り続けます）、ランダム生成、元に戻す / やり直し（Ctrl+Z / Ctrl+Y）、MIDI（ノート、ベロシティ、ピッチベンド、モジュレーションホイール、サステイン）
- Mini Keyboard：窓の下の鍵盤（C1〜C8）。上の帯のボタンで出し入れし、隠すとその分だけ窓が低くなります。隠しても PC キーボードで弾けます。DAW では最初は隠し、Standalone では出します（BZ-16 と同じ）。出しているかどうかはプロジェクトに保存します
- Mini Scope：鍵盤の上の帯に、出力の波形（2 周期ぶんを止めて表示）とスペクトル（マウスを重ねるとピークの周波数と音名）を出します（AD-6・BZ-16 と同じ）。上の帯のボタンで出し入れし、隠すとその分だけ窓が低くなります。最初は出しています。出しているかどうかはプロジェクトに保存します
- Scope のページ：上の帯の「Scope」で、つまみの 4 段と Mini Scope の帯の場所に大きな波形とスペクトルを開きます（AD-6・BZ-16 と同じ。開いている間は Mini Scope を隠します。Span・Normalize・Freeze、スペクトルにマウスを重ねるとピーク）。「3D」に切り替えると、過去 3 秒の波形とスペクトルを奥へ重ねて描き（手前が今、奥ほど古い）、音の時間的な変化が見えます。2D / 3D はプロジェクトに保存します

## 音色のライブラリー
AD-6 と同じ作りです。
- 音色は 1 つ 1 ファイルの `.df8`（UTF-8 の JSON）。名前・カテゴリー・タグ・メモと、全パラメーターの値（つまみに出る単位。選択式は表示名）が入ります。パラメーターが増えても古いファイルを読めます（足りない値は初期値、知らない値は無視、範囲外は範囲内に収めて、読み込みの知らせに数を出します）
- 置き場所は `Documents\Etudes ouvertes\DF-8\Voices`。その直下のフォルダー 1 つがバンク 1 つです。Library の「Change Folder」で別のフォルダーも選べます（`%APPDATA%\Etudes ouvertes\DF-8\settings.json` に覚えます）
- 上の帯：音色名（クリックで Library のページ）、Open / Save / Save As / Init、Undo / Redo。音色名の「*」は、読み込み・保存のあとに編集したしるしです。編集中に別の音色を開こうとすると、保存するか確かめます
- Library のページ：バンク・音色の一覧（並べ替え）・検索・カテゴリーとタグでの絞り込み。クリックか上下キーで読み込みます。下の段（VOICE・OUTPUT・REVERB）と鍵盤はそのまま使えます
- Organize：2 列でバンクの間を移動・コピー、カテゴリーやタグをまとめて設定、ごみ箱へ削除、バンクの作成・名前変更・削除、タグの候補（`tags.json`）の管理
- 同梱の音色はリポジトリの `Voices/Factory` にあり、プラグインに埋め込みます。起動時に `Voices\Factory` へ書き出し、更新で版が変わった音色だけ上書きします（消した音色は戻しません）。名前を変えた音色は、前の名前のファイルに手を加えていなければ新しい名前に置き換えます。Factory の音色を直したら、別のバンクに保存してください
- DAW のプロジェクトには、値のほか音色名とファイルの場所、「*」の状態も保存します（開くときに `.df8` は読み直しません）

## ビルド（Windows）
構成は AD-6・BZ-16 と同じです。JUCE 9.0.6 は `external/JUCE` にサブモジュールとして入っています。

```powershell
git submodule update --init
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target DF8_VST3 DF8_Standalone DF8EngineTest DF8LibraryTest
```

`cmake` が見つからないときは、スタートメニューの「Developer PowerShell for VS 2026」から実行します。

成果物は `build/DF8_artefacts/Release/VST3/DF-8.vst3` と `build/DF8_artefacts/Release/Standalone/DF-8.exe` です。
インストールするときは、管理者の PowerShell で `scripts/install_vst3.ps1` を実行します（`VST3\Etudes ouvertes` に写します）。

## テスト
`build/Release/DF8EngineTest.exe` は、どのフィルターモデルとボイスモードでも NaN やクリップが出ないことを確かめ、処理速度も測ります。ディレイ（Mode・Sync・Hi Cut / Lo Cut・Wow）、リバーブ（Pre-delay・Tone・Lo Cut）、EQ、フェイザー、エフェクトを切ったときも確かめます。アルペジエーターの音の順番・拍の時刻・長さ・休み・Tie・Latch・DAW の拍への合わせ方・Swing も確かめます（JUCE を使いません）。

`build/Release/DF8LibraryTest.exe` は、音色のライブラリーを確かめます（ファイル形式、保存と読み込み、「*」、元に戻す、DAW の状態、一覧・絞り込み・整理、同梱の音色の書き出し、画面の確認と保存の流れ、Scope・Arp・FX のページ）。作業フォルダー（`DF8LibraryTest.exe out` のように渡す。省略すると一時フォルダー）だけを使い、本物の `Documents` と `settings.json` には書き込みません。画面の図（PNG）も作業フォルダーに書き出します。全部通れば終了コード 0 です。

## 紹介動画
`python tools/make_promo.py <出力フォルダー>` で、系統ごとの音色めぐりと Scope ページ（2D から 3D への切り替え）の紹介動画（`DF-8_intro.mp4`、約 88 秒）を作ります。始めと終わりは AD-6・BZ-16 と同じ Études ouvertes のマークと製品名で、マークの青い点に合わせてサウンドロゴ（8 声を重ねた A4。音色は `tools/promo/Sound Logo.df8`）が鳴ります。台本どおりに本物の音源と画面で鳴らし（`DF8PromoRender`、BZ-16 の台本と同じ考え方）、ffmpeg で MP4 にまとめます。先に `DF8PromoRender` をビルドし、ffmpeg は `--ffmpeg`・環境変数 `FFMPEG`・imageio-ffmpeg・PATH の順に探します

## ライセンス
DF-8 は [GNU Affero General Public License v3](LICENSE)（AGPLv3）で公開するフリーソフトウェアです。無料で使え、改変・再配布もできます。改変したものを配るときは、同じ AGPLv3 でソースも公開してください。DF-8 で作った音や音色は、ご自由にお使いください。
Études ouvertes のロゴ（[Resources/Icons](Resources/Icons/README.md)）は AGPLv3 の対象外です（© 2026 Études ouvertes. All rights reserved）。改変版を配るときは、ロゴを外すか差し替えてください。
使っている部品（JUCE・VST3 SDK など）のライセンスは [Packaging/THIRD-PARTY.txt](Packaging/THIRD-PARTY.txt) にあります。部品やその版を変えたら `scripts/make_third_party.ps1` で作り直します。
