# Aether-8

8ボイスのバーチャルアナログ・ポリシンセ（JUCE 9 / VST3・スタンドアロン）。

## 音源の中身
- 発振器 ×3：PolyBLEPで折り返しノイズを抑えたSaw / Pulse / Tri / Saw+Pulse（Cはサイン波も）、サブオシレーター、ノイズ、ハードシンク（AをBに同期）
- フィルター：Moog型の4ポール・ラダー（24/12 dB、遅延なしフィードバック＋tanh飽和、発振可）、Oberheim SEM型のステートバリアブル（LP→ノッチ→HPのモーフ、またはBP）、SEM→ラダーの直列
- Poly Mod（Prophet型）：フィルターエンベロープとオシレーターBを、オシレーターAの周波数・パルス幅・カットオフへオーディオレートで送る
- Vintage：ボイスごとに部品の個体差を持たせ、ピッチとカットオフをゆっくり揺らす
- ボイス：Poly / Unison（8ボイス重ね、デチューン・ステレオ拡がり付き）/ Mono（レガート・グライド）
- エフェクト：BBD風コーラス（I / II / I+II）、ピンポン・ディレイ、ドライブ
- 内部は2倍オーバーサンプリングで、47タップのFIRで間引き
- ファクトリープリセット8種（DAWのプログラム一覧に出ます）、ランダム生成、MIDI（ノート、ベロシティ、ピッチベンド、モジュレーションホイール、サステイン）

## ビルド（Windows）
構成は AD-6・BZ-16 と同じです。JUCE 9.0.6 は `external/JUCE` にサブモジュールとして入っています。

```powershell
git submodule update --init
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target Aether8_VST3 Aether8_Standalone Aether8EngineTest
```

成果物は `build/Aether8_artefacts/Release/VST3/Aether-8.vst3` と `build/Aether8_artefacts/Release/Standalone/Aether-8.exe` です。
インストールするときは、管理者の PowerShell で `scripts/install_vst3.ps1` を実行します（`VST3\Etudes ouvertes` に写します）。

## テスト
`build/Release/Aether8EngineTest.exe` は、どのフィルターモデルとボイスモードでも NaN やクリップが出ないことを確かめ、処理速度も測ります（JUCE を使いません）。

## ライセンス
Aether-8 は [GNU Affero General Public License v3](LICENSE)（AGPLv3）で公開するフリーソフトウェアです。無料で使え、改変・再配布もできます。改変したものを配るときは、同じ AGPLv3 でソースも公開してください。Aether-8 で作った音や音色は、ご自由にお使いください。
Études ouvertes のロゴ（[Resources/Icons](Resources/Icons/README.md)）は AGPLv3 の対象外です（© 2026 Études ouvertes. All rights reserved）。改変版を配るときは、ロゴを外すか差し替えてください。
使っている部品（JUCE・VST3 SDK など）のライセンスは [Packaging/THIRD-PARTY.txt](Packaging/THIRD-PARTY.txt) にあります。部品やその版を変えたら `scripts/make_third_party.ps1` で作り直します。
