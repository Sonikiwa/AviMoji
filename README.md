# AviMoji

[![最新版をダウンロード](https://img.shields.io/badge/Download-AviMoji.zip-2ea44f?style=for-the-badge&logo=github)](https://github.com/Sonikiwa/AviMoji/releases/latest/download/AviMoji.zip)

ソースコードではなく完成版を使いたい場合は、上のボタンから`AviMoji.zip`を
ダウンロードしてください。

AviMojiは、AviUtl 1.10＋拡張編集向けの文字デザインツールシリーズです。
選択範囲へ装飾を適用する「AviMoji Decorator」と、文字内部へ画像を合成する
「AviMoji Texture」を収録しています。

## 機能

- 選択範囲の文字色を Windows カラーダイアログから指定
- 選択範囲のフォントを指定
- フォント一覧の各フォント名を実際の書体で表示し、現在位置のフォントを初期選択
- 数値欄と独立したボタンで選択範囲の文字サイズを指定
- 選択範囲内で開始・終了がそろった色・フォント装飾タグを除去
- 標準 Edit と RichEdit、ANSI と Unicode の入力欄に対応
- 1 回の「元に戻す」で挿入した装飾を戻せる
- 文字オブジェクト内で画像をアルファマスク合成するテクスチャ効果

## インストール

1. [最新版のAviMoji.zip](https://github.com/Sonikiwa/AviMoji/releases/latest/download/AviMoji.zip)をダウンロードして展開します。
2. `AviMoji.auf`をAviUtlの`plugins`フォルダへコピーします。
3. ZIP内の`script`フォルダを、`exedit.auf`があるフォルダへコピーします。
4. AviUtlを起動し、`設定` → `AviMoji Decorator の設定`を開きます。
5. 拡張編集でテキストオブジェクトを開き、文字をドラッグ選択します。
6. AviMoji Decoratorのボタンで装飾を選びます。

### 文字内部テクスチャ

`script/AviMojiTexture.anm` と `script/AviMojiTexture.lua` を、`exedit.auf` が
あるフォルダの `script` フォルダへコピーします。文字オブジェクトへ
「アニメーション効果」を追加し、`AviMojiTexture` を選択してください。

アニメーション効果に表示される「ファイル」ボタンから、その文字に使う
PNG/JPG/BMPなどを選択します。選択したパスはアニメーション効果ごとに保存されるため、
文字オブジェクトごとに異なる画像を指定できます。`Scale`、`OffsetX/Y`、`Amount`、
`Repeat` で画像の大きさ・位置・濃度・繰り返しを調整できます。
この効果は入力時点のアルファを文字マスクとして使い、同じ文字オブジェクトの画像を
直接置き換えます。フィルタ順を必ず次のようにしてください。

1. `AviMojiTexture`
2. `なめらか縁取り`などの縁取り効果

この順番ならテクスチャ処理後の文字から縁取りが生成され、縁取り自体にはテクスチャが
入りません。別レイヤーやクリッピング用画像オブジェクトは作成しません。

`Amount=100`では、元の文字色が選択画像の色へ完全に置き換わります。文字の透明部分は
そのまま透明で、画像に透明部分がある場合はその透明度も反映されます。`Amount=0`は
元の文字のまま、途中の値では元の文字色と画像色を混ぜます。LuaJITが利用できる場合は
BGRAバッファを直接処理します。利用できない環境や高速処理に失敗した場合は、同じ結果を
生成する標準ピクセルAPIへ自動的に切り替わります。
更新前から置いてある同名効果はトラック定義がキャッシュされる場合があります。
`Amount` が表示されない場合は、そのアニメーション効果を一度削除して追加し直してください。

対象は 32-bit の AviUtl 1.x です。64-bit バイナリは AviUtl 1.x では読み込めません。

## 更新履歴

### v1.1.0

- `AviMoji.auf`を読み込むだけで動画を再生できなくなる問題を修正
- UI専用プラグインをAviUtlの常時映像処理から分離
- 選択範囲を定期監視するタイマーを廃止し、Windowsのイベント通知方式へ変更
- 動画再生を妨げず、ドラッグ選択した文字へ色・フォント・サイズを適用可能に改善
- ExEditが処理中でも文字欄へのアクセスがAviUtlを停止させないようタイムアウトを追加

## ビルド

MSYS2 MinGW-w64 の **32-bit コンパイラ**を使います。先に mingw32 の DLL が
見つかるよう `PATH` を設定してください。

```powershell
$env:PATH = 'C:\msys64\mingw32\bin;' + $env:PATH
cmake -S . -B build32 -G "MinGW Makefiles" -DCMAKE_CXX_COMPILER=C:\msys64\mingw32\bin\g++.exe -DCMAKE_BUILD_TYPE=Release
cmake --build build32
ctest --test-dir build32 --output-on-failure
```

成果物は `build32/AviMoji.auf` です。AviUtl Plugin SDK は MITライセンスの
ミラーを `vendor/aviutl_plugin_sdk` に同梱しています。

## 注意

- 先に文字を選択してからボタンを押してください。選択なしでは変更しません。
- `<#>` や `<s>` は拡張編集の仕様上、各装飾をテキストオブジェクト既定値へ戻します。
- 画像テクスチャ効果は拡張編集0.92のLuaJITピクセルバッファを使用します。
- AviUtl2 は対象外です。

## 関連ツール

[作者のAviUtlツール一覧](https://sonikiwa.netlify.app/tools.html)から、文字モーション・文字起こし・画像出力などの自作ツールを探せます。
