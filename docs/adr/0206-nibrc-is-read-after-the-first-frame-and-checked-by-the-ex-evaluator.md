# ADR 0206 — 手で書くカスタマイズのファイル `.nibrc` は最初の frame の後に 1 回読んで設定の上に重ね、各行は `:` の行と同じ Ex の評価 1 本で検査する

- 状態: 提案（設計の席 N・2026-12-17。採用案 [`docs/design/2026-12-17-nibrc.md`](../design/2026-12-17-nibrc.md) の §9 の 5 問は 2026-12-17 におすすめどおりに決まった・D175）
- 日付: 2026-12-17
- Issue: #2200
- 前提: 仕様の D72・D91・D143・D158・D159・D161・D167・D173・D174。ADR 0020（置き場はファイル）/ 0022（Ex の評価）/ 0114（設定の版と lock）/ 0135（一時ファイル）/ 0161（診断の見せ方）/ 0170（設定の面）/ 0172（`FirstFramePresented`）/ 0176（map は設定の行）/ 0186（MSIX）/ 0202（外で変わったファイル）
- 規則: ARC-001 / ARC-007 / ARC-010、CPP-002 / CPP-005 / CPP-011、CNF-016、QLT-014

## 文脈

hide は `map` などをテキストで持ち、間違いを丁寧に教えてほしい（#2200）。設定ファイル `settings.vN` は版ごとに厳密に読む（D91）ので、コメントや知らない行を入れられない。D143 で「別のファイルを設定の上に重ねる」、D167 で「最初の frame の後・最初の鍵の前に読む」、D173 で「設定の画面で変えたら同じ行も書き直す」、D174 で名前と置き場が決まった。この ADR は中の形を決める。

## 決定

1. **置き場は 2 つ・読むのは 1 枚。** adapter `Win32NibrcAdapter` が `%USERPROFILE%\.nibrc`、無ければ `%USERPROFILE%\.config\nib\nibrc` を探し、先に在った 1 枚だけを読む（D174）。環境変数を読むのは adapter だけ（ARC-007）。`XDG_CONFIG_HOME` は読まない（置き場を 1 つの決まりに固定する）。上限は 64 KiB（定数 1 つ）。新しく作るのは直下だけ。
2. **port は型のある `NibrcPort`。** `read()` は `std::expected<std::optional<NibrcSource>, NibrcFailure>`（`NibrcSource{core::FilePath path; std::string bytes;}`・無いときは値なし）。`write(path, bytes)` は保存と書き直しの 1 本で、書く直前に読んだバイト列に当て、lock は設定の置き場の `nibrc.lock`（ホームに作らない）、シンボリックリンクは実体のパスを求めて実体を置き換える（リンクを壊さない）。一時ファイルの名前と回収は ADR 0135 の 1 か所。
3. **読む時点は `EditorWindow::create` の終わり（最初の frame を描いた後・窓のループの前）で同期に 1 回。** ループが回る前なので、起動の途中の鍵は OS の列に残り、必ず後に流れる（D167）。最初の frame が `frame_wait` で飛ばされた起動でも順は変わらない（`FirstFramePresented` に結ぶと、その時だけ鍵が先に流れ得る・#2368）。最初の frame までの道（`frame_presented` の節目）に仕事を足さない。見た目の値が変われば `adopt_settings` の 1 本で 1 回描き直す。起動では `settings.vN` も `.nibrc` も書かない（契約 `verify_quiet_paths` に「起動で `read` 1 回・`write` 0 回」を足す）。
4. **文法は `core::evaluate_ex` の 1 本。** core の `nibrc_lines` が行を分け（BOM・LF / CRLF・空の行・行の頭の `"` のコメント・行の頭の空白と `:`）、各行を `evaluate_ex` に渡す。`.nibrc` のための字句や構文木を作らない（ARC-001）。評価の答えを `.nibrc` で許すかは core の `nibrc_refusal` の表 1 つ（`:set` 系の設定と窓の記憶・`colorscheme`・`map` 系・`let mapleader` を許し、文書ごとの値・問い・一覧・文書と窓とタブと編集の命令・範囲を断る。今の値から動かす `:set` は、起動のたびに値が動くので断り、2 回あてても 1 回と同じになる列と旗の足し算は許す。固定の値と同じ値の行は何も置かずに通す）。網羅の `switch` で書く（CPP-002）。
5. **答えを設定へ写すのは 1 本。** 今の controller の `saved_ex_settings`（`EditorControllerCommand.cpp:1628`）と、controller が答える `:set`（言語・`lsp`・`clipboard`・`root`）の設定の欄への写しを、core の純関数 `ex_settings_of(result, settings, window)` に上げる。打った `:set` と `.nibrc` が同じ関数を通る。`.nibrc` は行を上から順に重ねた `NibrcOverlay{settings; window; issues}` を作り、controller はそれを 1 回採る。
6. **誤りは行つきの値。** `NibrcIssue{line; range; severity; problem}`（`problem` は閉じた和型で、打った名前・上限・候補を持つ）。文は `UiMessage` の行（3 言語・CNF-016）で、`:` の入力行の知らせ（Vim の形の英語）は変えない。候補は core の `closest_name` 1 本（名前の表との編集の距離・2 以下・同点は表の順）。見せ方は ADR 0161 の診断の部品（`core::Diagnostic` への写しは 1 本）。誤り（error）は Nib の中の保存を断り、警告（warning）は断らない。起動では誤りの行だけを飛ばして 1 行知らせる（D143）。
7. **Nib の中の保存は検査してから書き、その場で効かせる。** 誤りが無ければ打った本文をそのまま書き（`NibrcPort::write`）、`NibrcOverlay` を採って `persist_settings` で `settings.vN` に効いている値を書く（D167）。誤りが在れば書かず、最初の誤りの行へキャレットを置いて 1 行知らせる。
8. **書き直しは `write_settings` の 1 か所から。** 設定を書く全部の道（設定の面を閉じる・`:set`・`:map`・幅のドラッグなど）は `write_settings`（`EditorController.cpp`）を通る。ここで前後の設定の差を取り、core の `nibrc_rewritten(bytes, before, after)` で、変わった値を決めている**最後の誤りの無い行**の、その引数の字だけを書き換える。行が無い値は足さない（D173）。コメント・空の行・順・BOM・改行・誤りの行はバイトのまま。画面の行と `:set` の名前の対応は `settings_row_set_name` の 1 本。`:set` と `:map` からも同じ道で書き直す（D175 の (1)）。
9. **書けなかったときは `settings.vN` だけ書いて覚える。** `.nibrc` を書けなければ 1 行知らせ、窓を閉じるとき（`EndSession`）に 1 回だけ再び試す（`settings_unsaved_` と同じ形）。ファイルを新しく作らない。読み取り専用の属性を外さない。
10. **外で書き換わった `.nibrc` はその場では効かせない。** 次の起動で重なる。Nib のタブで開いていれば ADR 0202 の道。2 つ目の Nib には知らせない（段の外）。

## 強制

- 文法が `evaluate_ex` の 1 本であること・許す表が 1 つであること・書き直しが行を保つこと: **planned**（段 1 の契約 `nib_tests --nibrc`）。
- 起動で `NibrcPort` の `read` 1 回・`write` 0 回: **planned**（段 2 で `verify_quiet_paths` に足す）。
- `.nibrc` の文が 3 列に在ること: **active**（CNF-016 は `UiMessage` を足した時点で効く）。
- 最初の frame までの速さに退行なし: **active**（QLT-014・読みは節目の後なので、今の起動のベンチがそのまま守る）。最初の鍵までの費用は測る道具が無い: **planned**（段 2 で `--measure` の節目を足すかを決める）。

## 結果

得られるもの: vimrc の写しに近い 1 枚を dotfiles で持ち運べる。`settings.vN` の版を上げずに、コメントと丁寧な検査を入れられる。古い版の Nib は読まないので壊さない。窓の記憶だけの値（`hlsearch` など）も起動のたびに置ける。
失うもの・残る穴: 行を消しても値は `settings.vN` に残る（採用案 §9 の問 3）。2 つの Nib の間の連動は無い。外の道具で書いた変更は次の起動まで効かない。ハードリンクは置き換えで切れる。

## 却下した選択肢

- **`settings.vN` にコメントを許す（2026-12-09 の最初の備え）。** 1.0.0〜1.3.0 の厳密な読みが断る（D91）。D143 で取り消した。
- **`.nibrc` 専用の文法（`鍵=値`・JSON・TOML）。** 2 つ目の文法になり、`:` の行と覚える事が 2 つになる（答え B・ARC-001）。
- **worker で読んで、読み終わるまで鍵を留める。** 鍵を留める仕組みが新しく要る。読みは 64 KiB 以下の 1 ファイルで、窓のループの前の同期の読みで鍵の順が保てる。
- **最初の frame の前に読む。** 最初の frame までの基準に仕事を足す（D167）。
- **lock を `.nibrc` の隣に置く。** ホームに `.nibrc.lock` が散らかる。
- **画面の変更で、行が無い値を書き足す。** 「変えたい行だけを書く」（D143）が崩れ、画面を触るたびにファイルが育つ（D173）。
- **行の途中のコメント。** map の右辺の `"`（`"_x`）と取り違える。Vim も map の行の途中の `"` をコメントにしない。
