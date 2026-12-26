# モジュール構成と依存規則 — NeNe Nib

> Status: normative（規範）/ 2026-09-15 初版
> パッケージルート（名前空間）: `nenenib`

モジュールグラフはアーキテクチャの一部である。**パッケージの命名規約だけでは依存の境界にならない。**
承認された一覧の機械可読な正本は `eng/architecture.json` で、規約検査がそれと実際のビルドグラフを突き合わせる（ARC-002）。

---

## 1. 承認されたモジュール

置換後に同じモジュールになる区画（時刻と永続化のアダプタ）は 1 つに畳んである。Issue #3（ADR 0007）で 5 層すべてに実ターゲットができた。空の将来用モジュールは作らない（ADR 0003）。

```text
src/app（wWinMain）
    合成ルート。ポートに実装を結び、（SIMD の実装が入ったらそれを選び、）ワーカーを起動し、UI を起動する。端末出力と終了コードを持つ唯一の場所

src/ui/win32
    画面。枠なし窓・自前のタイトルバーとタブ・Direct2D / DirectWrite の描画・DXGI の提示・IME。状態を描き、意図を発行する

src/adapters/win32
    ファイル（メモリマップ・原子的な書き戻し）・設定・履歴・ブックマークの保存・時刻ポート・固定ワーカー 1 本の実装。
    現在時刻・乱数・環境を読め、ファイルに触れ、スレッドを作れる唯一のモジュール

src/application
    ポートの宣言、状態の所有者（EditorState / VimState）、意図を受ける reducer、表示値の生成、結果型

src/core
    値・不変条件・閉じた選択肢。piece table・Vim エンジン・キーマップの表・Ctrl+P の順位付け・文字コード判別・行索引。
    配色トークン（UI の Palette・本文の SyntaxPalette・Theme と組み込み125テーマの表・整数の derive_ui・ADR 0017 / 0117）と、
    タイトルバー／ステータスバーの配置とヒットテストの純関数（DIP と物理画素の幾何・ADR 0008）。
    標準ライブラリ以外に依存しない純関数層。SIMD の組み込み関数を書けるのは src/core/simd だけ（CPP-018・いまは SIMD の実装が 0 件でディレクトリも無い）
```

取り込み依存（ソースを取り込む C のライブラリ）は `third_party/<name>` を独立したモジュールにし、そこにだけ緩い警告集合を当てる（ADR 0003）。
いまあるのは `third_party/md4c`（モジュール `third_party_md4c`・target `nenenib_md4c`・Markdown の parser・[ADR 0151](adr/0151-md4c-vendored-as-third-party-target-with-digest-check.md)）の 1 つ。
モジュールでない生成の入力として `third_party/github-slugger`（`regex.js` と `license` の 2 つ・`eng/heading-slug-table.py` が見出しの名札の表 `src/core/HeadingSlugTable.hpp` を作る入力・JS は実行せず target も作らない・ADR 0151 の段 L3）も置く。
上流のバイト列のまま置き（`.gitattributes` の `-text`）、作るのは `eng/targets.cmake` の `nenenib_third_party_target`（C17・`/W4 /WX /utf-8`・Debug のサニタイザ）だけ。
`third_party/` の下のファイルは全部 `eng/conformance-rules.json` の `thirdPartyDigests` に SHA-256 があり、CNF-013 が git の index の blob と照合する。

---

## 2. 許可された依存グラフ

```text
src/core
    -> 標準ライブラリと third_party/md4c（許可シンボルは eng/symbol-allowlist.json）

third_party/md4c
    -> C の標準ライブラリのみ（許可シンボルは eng/symbol-allowlist.json の third_party_md4c）

src/application
    -> src/core

src/adapters/win32
    -> src/application, src/core

src/ui/win32
    -> src/application, src/core

src/app
    -> すべて（明示的な合成のためだけに）
```

ここに無い依存はすべて禁止である。とくに:

- core / application -> Win32 / DirectX / COM / `<filesystem>` / `<thread>`: **禁止**（`#include` は言語では塞げないので、`eng/symbols.py` のシンボル検査と字句検査で塞ぐ）
- core -> application: 禁止
- application -> アダプタ: 禁止
- ui -> アダプタ: 禁止
- アダプタ -> 別のアダプタ: 禁止
- 何か -> 合成ルート: 禁止

OS ライブラリは `nenenib_system_link` でだけ結び、`eng/architecture.json` の `platformLibraries` に無ければ configure が落ちる:
正本は `eng/architecture.json` の `platformLibraries`（ここに一覧を写さない。shell32 は ADR 0116、prntvpt は ADR 0177）。
gdi32 はどこにも無い（ADR 0002）。

---

## 3. 各モジュールの責務

### `src/core`

意味の正本を持つ。値型・閉じた選択肢・拒否理由と結果型。piece table・Vim エンジン（バッファ・カーソル・レジスタ・モード・オペレータ）・
キー列 → 動作の表・Exの解析/入力編集/補完・Ctrl+P の順位付け・文字コード判別・行索引の**純関数**。UI 状態・ファイル・現在時刻・スレッドを持たない。
実行時依存の許可表は空で、外部シンボルは `eng/symbol-allowlist.json` の固定STL（`operator new` / `delete`・例外・`memcpy` 系・純粋な範囲走査・`from_chars` の不変数値表）だけ（ARC-003・ADR 0022）。
ファイル由来のテーマ名・出典・色は `ThemeDocument` が所有し、既存 `Theme` のviewへ渡す（ADR 0024）。名前の生成は `ThemeName` の一経路。

### `src/core/simd`

SIMD の組み込み関数を書ける唯一の場所（2026-11-15 の時点で SIMD の実装は 0 件で、このディレクトリはまだ無い。最初の実装を置くときに作る）。関数ごとに `[[gnu::target]]` を宣言し、同じ処理の fallback を持つ（CPP-018・ADR 0006）。

### `src/application`

振る舞いの調整を持つ。ポートの宣言・状態の所有者（`EditorState` / `VimState`）・意図を受ける reducer・表示値の生成・結果型。
`EditorState` は本文と独立した任意の `CommandInput`（`CommandLine` / `CommandPalette` の和型）と結果メッセージも所有する。ExとCtrl+Pは入力編集・コマンド候補・`evaluate_ex` を共有し、相対フォント変更もcontrollerの `persist_settings` を共用する（ADR 0022 / 0023）。

Ex の `:e` / `:b` / `:ls` は core の `ExPaletteRequest`（出どころと検索文字）を controller の `run_palette_request` → `open_palette` に写す。記号への変換は `palette_input_for` が `palette_marks` を逆引きし、候補生成・照合・確定は Ctrl+P と同じ経路を使う（ADR 0064）。

Ex の保存・終了は core の `ExDocumentName` の表から `ExDocumentVerb` を返し、controller の `run_document_request` が現在の文書の条件を確認する。GUIとExの保存は `save_document` の一つで、成功したときだけ保存位置を更新する。終了は既存の `CloseTab` を通り、最後のタブの `EditorFrame.closing` はuiの `deliver` の末尾から `finish_tab_action` → `leave` へ一回だけ渡す。通常の閉じる操作と `:tabclose` は従来の確認を保つ（ADR 0066）。

通常モードの結合文字は core の `ordinary_character_boundary` が移動・着地・方向ごとの削除境界を返す。`CaretMoveRequest` の単位で通常と Vim INSERT の code point 移動を区別する。controller は結果を既存の選択と `replace` に渡し、本文・undo の道を増やさない（ADR 0065）。通常モードの語の境（Ctrl+← →・Ctrl+Backspace / Ctrl+Delete）は core の `ordinary_word_boundary` の 1 本で、`moved_caret` の ordinary の単位と `DeleteText` の `unit = word` が引く（ADR 0009 の追補 #1394）。
断りの音は型のある `BellPort`（`ring` の 1 本）で、鳴らすかは controller の `reject` の 1 か所が決め、実装は adapters の `Win32Bell`（`MessageBeep`）（ADR 0153）。
タイプライターの音は型のある `TypingSoundPort` で、どの打鍵で鳴らすかは controller（`EditorControllerTypingSound.cpp`）と core の `TypingSounds` が決め、窓が frame を出した後に `play_typing_sounds` を呼ぶ。実装は `src/adapters/win32` の `Win32TypingSound`（XAudio2 2.9・engine の箱 `TypingSoundDeck` を worker と UI スレッドで 1 つずつ受け渡す）。素材を渡す口は `TypingSoundSource` で、製品は exe の RCDATA を読む `embedded_typing_sounds` を結ぶ。音は `src/adapters/win32/sounds` の WAV 18 本（作るのは `eng/render-typing-sounds.py`・取り込むのは `TypingSounds.rc`・記録と過不足は CNF-018）で、既定はオフ（ADR 0211）。
クリップボードは `ClipboardPort`（`write` / `read` / `html`）。`html` は "HTML Format" の fragment だけを返し、呼ぶのは貼り付けの道だけ。貼り方は application の `paste_kind_of`（文書の言語 × HTML の有無）の 1 か所が決め、HTML → Markdown は core の純関数 `markdown_from_html`、見出しの切り出しは adapters の `html_fragment_of`（ADR 0157）。
ワーカーへの要求値と完了の受け取り（版番号）もここ（ADR 0004）。Win32・永続化・ファイル・スレッドを知らない。
構文の色は frame を作るときに枠ごとに 1 回、見えている行の `LineView.colors` に置く。始めの行の状態は controller の枠の側ごとの覚え `SyntaxStateCache` か 200 行の遡りから `SyntaxLines`（`syntax_begin` / `colored_line`）が求め、字句器は core の `lex_line` / `lex_state`、色は core の `syntax_color` の 1 本（ADR 0156）。
裏の仕事の port は仕事の種類ごとに 1 つ: `FolderPort`（同じフォルダの列挙・ADR 0062）・`AutosavePort`（自動退避・ADR 0137）・`MarkdownPort`（プレビューの解析・券つき・ADR 0155）。どれも頼んですぐ戻り、結果は `WorkCompleted` の合図で `collect()` が引く。

### `src/adapters/win32`

時刻ポート・永続化ポート・ワーカーポートの実装を持つ。🔑 **決定性の禁止とスレッドの禁止を適用しない唯一のモジュール**であり（ARC-007 / CPP-013）、
その差分は `eng/symbols.py` と `eng/conformance.py` の区画判定に明示されている。保存形式の版と移行（ARC-009）も DTO もここに閉じる。
ファイルのメモリマップ・原子的な書き戻し・履歴・OS のテーマ読み取りもここだけが行う（タスクバーのジャンプリストは未実装。足すならここ）。

### `src/ui/win32`

application が作った表示値を Direct2D / DirectWrite で描き、キー・マウス・IME の操作を意図として渡す（ARC-011・CPP-017）。可変性の隔離区画（ARC-005）。

本文の文字組み資源はDirect2DRendererの`layout_of`が所有し、現在/直前の描画で使う全文と幾何が一致するときだけ再利用する。フォント・DPI変更で破棄し、画面を離れた資源は次の描画で手放す。本文の正本や編集状態は持たない（ADR 0069）。

構文の色は `Direct2DRenderer::draw_line_text` が区間を `ColoredRun` の列にし、`BodyTextPainter::draw_colored_body_text` が保持した字形 run を `GlyphPieces` で cluster の境に切って描く（保持できない行は `tint_runs` の切り抜き）。色を layout や保持の鍵に入れない（ADR 0156）。

起動の最初の frame だけは、本窓の client を覆う子窓 `CoverWindow` に WARP の device で描き、本物の device が出来たら本窓へ差し替えて子窓を壊す（ADR 0132）。本窓の HWND には本物の device だけを結ぶ。

### `src/app`

依存を結ぶ。端末出力と終了コードを扱ってよい唯一の場所（ARC-006）。

---

## 4. ソースの置き場

開発用 `performance_tests`（`tests/performance/`・target `nib_perf_probes`）は
core / application / adapters_win32 と unit_tests のヘッダへ依存する（ADR 0082・Issue #329）。
時計と測定ファイルの出力は既存 Win32TimingAdapter のみ。窓を作らず、CTest の既定に登録しない。
unit_tests の cpp や実行 target は借用せず、製品モジュールからこの開発用 module への依存は認めない。

| 種類 | 置き場 |
| --- | --- |
| production | `src/core` / `src/application` / `src/adapters/win32` / `src/ui/win32` / `src/app`（2026-09-15 の最初の縦切りで全層を作った。ADR 0007。Win32 の版 metadata だけを `src/app` の template から build 下へ生成する） |
| テスト | `tests/build`（C++23 基盤のスモーク）/ `tests/unit`（OS 非依存の中核。ASan / UBSan 付き。`--coverage-negative` で失敗系を省く反例。Vim の fixture の再生もここ）/ `tests/vim`（oracle が生成した fixture の json と生成物のヘッダ・ADR 0005 / 0054）/ `tests/adapters`（module `adapter_tests`・adapters/win32 の試験）/ `tests/syntax`（構文の色分けの試験の素材）/ `tests/conformance`（検査器自身の正例・反例。規約検査の対象外だが決定性の禁止は適用する）/ `tests/ui`（module `window_tests`・CTest `nib_window`。ui/win32 の描画の保持の契約を窓を作らずに試す。OS の資源は DirectWrite の factory、WIC のソフトウェアの描画先、メモリ上の DROPFILES・ADR 0077/0116）/ `tests/preview`（module `preview_tests`・exe `nib_preview_capture`・CTest に登録しない。Markdown プレビューを WIC の bitmap に製品と同じ `PreviewPainter` で描いて PNG に落とす確かめの道具・ADR 0151 の決定 18） |
| 検査設定 | `.clang-format` / `.clang-tidy` / `eng/*.json`。参照の一覧は `eng/config-bindings.json`（CNF-007） |
| 実測と証明 | `eng/measure-language.ps1` ＋ `eng/probes/language.json`（Phase 0）/ `eng/prove-gates.py`（ゲートの反例の証明。`check.ps1 -Full` の中で走り、関連する変更のときに選ぶ）/ `eng/protected-diff.py`（base と head の間の保護対象の差分と scope ごとの checks 数を `out/protected/` に記録する。ゲートではない・Issue #130） / `eng/usage-report.py`（transcript の usage を席ごとに turns・文脈の最大・cache read・seat_tokens で集計し `out/usage/` に記録する。読むだけ・ゲートではない・Issue #146）。結果は `docs/quality/` |
| アプリアイコン | 正本は `docs/design/app-icon.svg` の 1 つ。`eng/render-app-icon.py`（設定と SHA-256 は `eng/app-icon.json`）が `src/app/NeNeNib.ico`（exe の resource）・`src/app/msix/`（MSIX のロゴ 25 枚）・`docs/images/store/store-logo-300.png` を作り、生成物は commit する（ADR 0185） |
| Store の MSIX | `eng/package-msix.ps1` → `eng/package-msix.py` が `eng/build-release.ps1` の exe（ZIP と同じバイト列）と `src/app/msix/` のロゴを包み、身元・言語・SDK の版は表 `eng/store-identity.json` の 1 つ。manifest は道具が生成し、リポジトリに置かない。手順は `docs/store/msix.md`（ADR 0186） |
| 生成物 | `build/`（CMake・オブジェクト・検証 exe）/ `out/`（Phase 0 の実測・証明 fixture・測定ビルド・出力）。製品 C++ コードの生成は未採用 |
| 利用者データ | `%LOCALAPPDATA%\NeNeNib\`。設定の正本は `settings.v7`（UTF-8・1.3.0 が読み書きする版・鍵の集合は ADR 0170 決定 3 の v4 の全部と 2026-11-16 の追補の鍵と ADR 0192 の決定 1 の鍵と ADR 0193 の決定 4 と 2026-11-24 の追補 2 の鍵）。v7 が無いときだけ v6（1.2.0 が読み書きする版）→ v5（1.1.0 が読み書きする版）→ v4（1.0.0 が読み書きする版）→ v3 → v2 → v1 の順に旧版を読み、最初の設定変更で v7 だけへ保存する。旧版は残す（ADR 0020 / 0079 / 0114 / 0170 / 0192 / 0193）。`session.v2`（前回のタブ・v1 は v2 が無いときの読み込みだけ・ADR 0059 / 0114）と `history.v1`（閉じたファイルの履歴・ADR 0060）は採用済み。`bookmarks.v1`（明示登録・ADR 0063）も採用済み。リポジトリには入れない |
