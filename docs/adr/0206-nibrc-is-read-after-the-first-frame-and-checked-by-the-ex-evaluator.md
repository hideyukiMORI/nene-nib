# ADR 0206 — 手で書くカスタマイズのファイル `.nibrc` は最初の frame の後に 1 回読んで設定の上に重ね、各行は `:` の行と同じ Ex の評価 1 本で検査する

- 状態: 提案（設計の席 N・2026-12-17。採用案 [`docs/design/2026-12-17-nibrc.md`](../design/2026-12-17-nibrc.md) の §9 の 5 問は 2026-12-17 におすすめどおりに決まった・D175）。段 1（core・#2326）と段 2（起動の 1 回の読み・#2373）、段 3（開く操作と診断 #2443・保存の検査と断り #2472）、段 4（行の書き直しと札・#2483）は実装済み
- 日付: 2026-12-17
- Issue: #2200（段 1 #2326・段 2 #2373・段 3 #2443 #2472）
- 前提: 仕様の D72・D91・D143・D158・D159・D161・D167・D173・D174。ADR 0020（置き場はファイル）/ 0022（Ex の評価）/ 0114（設定の版と lock）/ 0135（一時ファイル）/ 0161（診断の見せ方）/ 0170（設定の面）/ 0172（`FirstFramePresented`）/ 0176（map は設定の行）/ 0186（MSIX）/ 0202（外で変わったファイル）
- 規則: ARC-001 / ARC-007 / ARC-010、CPP-002 / CPP-005 / CPP-011、CNF-016、QLT-014

## 文脈

hide は `map` などをテキストで持ち、間違いを丁寧に教えてほしい（#2200）。設定ファイル `settings.vN` は版ごとに厳密に読む（D91）ので、コメントや知らない行を入れられない。D143 で「別のファイルを設定の上に重ねる」、D167 で「最初の frame の後・最初の鍵の前に読む」、D173 で「設定の画面で変えたら同じ行も書き直す」、D174 で名前と置き場が決まった。この ADR は中の形を決める。

## 決定

1. **置き場は 2 つ・読むのは 1 枚。** adapter `Win32NibrcAdapter` が `%USERPROFILE%\.nibrc`、無ければ `%USERPROFILE%\.config\nib\nibrc` を探し、先に在った 1 枚だけを読む（D174）。環境変数を読むのは adapter だけ（ARC-007）。`XDG_CONFIG_HOME` は読まない（置き場を 1 つの決まりに固定する）。上限は 64 KiB（定数 1 つ）。新しく作るのは直下だけ。
2. **port は型のある `NibrcPort`。** `read()` は `std::expected<std::optional<NibrcSource>, NibrcFailure>`（`NibrcSource{core::FilePath path; std::string bytes;}`・無いときは値なし・`NibrcFailure` は `too_large` と `unreadable`）。段 2 の port は `read()` だけを持つ（書く口は段 3 で足す）。`write(path, bytes)` は保存と書き直しの 1 本で、書く直前に読んだバイト列に当て、lock は設定の置き場の `nibrc.lock`（ホームに作らない）、シンボリックリンクは実体のパスを求めて実体を置き換える（リンクを壊さない）。一時ファイルの名前と回収は ADR 0135 の 1 か所。
3. **読む時点は `EditorWindow::create` の終わり（最初の frame を描いた後・窓のループの前）で同期に 1 回。** 窓は最初の frame の後の段の列 `opening_steps`（`src/ui/win32/OpeningSteps.hpp`）の先頭で、使う人の操作ではない合図 `ReadNibrc` を 1 回送る（`detail::is_signal` の側・Ctrl+Tab の歩きを続け、知らせを消さない）。列の中のモーダルの箱（起動引数の失敗の箱・巨大な行の問い）は中で窓メッセージを回すので、読みはそれより前に置く。 ループが回る前なので、起動の途中の鍵は OS の列に残り、必ず後に流れる（D167）。最初の frame が `frame_wait` で飛ばされた起動でも順は変わらない（`FirstFramePresented` に結ぶと、その時だけ鍵が先に流れ得る・#2368）。最初の frame までの道（`frame_presented` の節目）に仕事を足さない。見た目の値が変われば `adopt_settings` の 1 本で 1 回描き直す。起動では `settings.vN` も `.nibrc` も書かない（契約 `verify_quiet_paths` に「起動で `read` 1 回・`write` 0 回」を足す）。
4. **文法は `core::evaluate_ex` の 1 本。** core の `nibrc_lines` が行を分け（BOM・LF / CRLF・空の行・行の頭の `"` のコメント・行の頭の空白と `:`）、各行を `evaluate_ex` に渡す。`.nibrc` のための字句や構文木を作らない（ARC-001）。評価の答えを `.nibrc` で許すかは core の `nibrc_refusal` の表 1 つ（`:set` 系の設定と窓の記憶・`colorscheme`・`map` 系・`let mapleader` を許し、文書ごとの値・問い・一覧・文書と窓とタブと編集の命令・範囲を断る。今の値から動かす `:set` は、起動のたびに値が動くので断り、2 回あてても 1 回と同じになる列と旗の足し算は許す。固定の値と同じ値の行は何も置かずに通す）。網羅の `switch` で書く（CPP-002）。
5. **答えを設定へ写すのは 1 本。** 今の controller の `saved_ex_settings`（`EditorControllerCommand.cpp:1628`）と、controller が答える `:set`（言語・`lsp`・`clipboard`・`root`）の設定の欄への写しを、core の純関数 `ex_settings_of(result, settings, window)` に上げる。打った `:set` と `.nibrc` が同じ関数を通る。`.nibrc` は行を上から順に重ねた `NibrcOverlay{settings; window; issues}` を作り、controller はそれを 1 回採る。
6. **誤りは行つきの値。** `NibrcIssue{line; range; severity; problem}`（`problem` は閉じた和型で、打った名前・上限・候補を持つ）。文は `UiMessage` の行（3 言語・CNF-016）で、`:` の入力行の知らせ（Vim の形の英語）は変えない。候補は core の `closest_name` 1 本（名前の表との編集の距離・2 以下・同点は表の順）。見せ方は ADR 0161 の診断の部品（`core::Diagnostic` への写しは 1 本）。誤り（error）は Nib の中の保存を断り、警告（warning）は断らない。起動では誤りの行だけを飛ばして 1 行知らせる（D143）。
7. **Nib の中の保存は検査してから書き、その場で効かせる。** 誤りが無ければ打った本文をそのまま書き（`NibrcPort::write`）、`NibrcOverlay` を採って `persist_settings` で `settings.vN` に効いている値を書く（D167）。誤りが在れば書かず、最初の誤りの行へキャレットを置いて 1 行知らせる。
8. **書き直しは `write_settings` の 1 か所から。** 設定を書く全部の道（設定の面を閉じる・`:set`・`:map`・幅のドラッグなど）は `write_settings`（`EditorController.cpp`）を通る。ここで前後の設定の差を取り、core の `nibrc_rewritten(bytes, before, after)` で、変わった値を決めている**最後の誤りの無い行**の、その引数の字だけを書き換える。行が無い値は足さない（D173）。コメント・空の行・順・BOM・改行・誤りの行はバイトのまま。画面の行と `:set` の名前の対応は `settings_row_set_name` の 1 本。`:set` と `:map` からも同じ道で書き直す（D175 の (1)）。
9. **書けなかったときは `settings.vN` だけ書いて覚える。** `.nibrc` を書けなければ 1 行知らせ、窓を閉じるとき（`EndSession`）に 1 回だけ再び試す（`settings_unsaved_` と同じ形）。ファイルを新しく作らない。読み取り専用の属性を外さない。
10. **外で書き換わった `.nibrc` はその場では効かせない。** 次の起動で重なる。Nib のタブで開いていれば ADR 0202 の道。2 つ目の Nib には知らせない（段の外）。

## 強制

- 文法が `evaluate_ex` の 1 本であること・許す表が 1 つであること・書き直しが行を保つこと: **active**（`nib_tests --nibrc` の `verify_nibrc_rewrite_contracts`）。
- 変えた値だけが行に書かれ、行も `.nibrc` も増えず、`.nibrc` の無い窓は口を呼ばない: **active**（`nib_tests --nibrc` の `verify_nibrc_write_back_contracts`）。
- 札の矩形・当たり・絵・押した後: **active**（`nib_tests --settings-panel` と `--nibrc`、`nib_window_tests` の設定の面の群）。
- 外で変わった中身に書かない・消えたファイルを作らない・lock・リンクの実体・読み取り専用・一時ファイルの残り: **active**（CTest `nib_adapters_nibrc`）。
- 起動で `NibrcPort` の `read` 1 回・設定の書き 0 回、開く・切り替え・保存・打鍵の道で 0 回: **active**（`nib_tests --history` の `verify_quiet_paths`・#2373。書き直しの口 `rewrite` も同じ替え玉が数える・段 4）。
- 読みが最初の鍵より前（モーダルの箱より前・最初の frame が飛ばされた起動でも同じ列）: **active**（`nib_window_tests --opening`・#2373）。
- 置き場の順・上限・読めない・バイト列をそのまま返す: **active**（CTest `nib_adapters_nibrc`・#2373）。
- 誤りの行を飛ばす・重ね・知らせ・描き直しは絵に効く値が違うときだけ: **active**（`nib_tests --nibrc` の `verify_nibrc_startup_contracts`・#2373）。
- `.nibrc` の文が 3 列に在ること: **active**（CNF-016 は `UiMessage` を足した時点で効く）。
- 最初の frame までの速さに退行なし: **active**（QLT-014・読みは節目の後なので、今の起動のベンチがそのまま守る）。最初の鍵までの費用は測る道具が無い: **planned**（段 2 では `--measure` の節目を足さなかった・設計席が A/B で測ってから決める）。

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

## 2026-12-18 の追補（段 2・#2373 の実装に合わせた決め）

1. **置き場の名前は合成ルートで作るだけ。** `home_nibrc_places()`（`src/adapters/win32/Win32NibrcAdapter.cpp`）が `%USERPROFILE%` を読み、`<home>\.nibrc` と `<home>\.config\nib\nibrc` の 2 つを作る。USERPROFILE が無いか絶対の経路でなければ空の列で、ファイルの無い起動と同じ（知らせない）。読みは `FilePort::read` の 1 本（上限 `core::nibrc_byte_limit`・シンボリックリンクは実体を追う）。開けて無いと分かった置き場（指す先の無いシンボリックリンクも「無い」に入る・CTest `nib_adapters_nibrc`）は次へ進み、在るのに読めない（フォルダ・拒否・共有違反）ならそこで止まって `unreadable`（次の置き場へ逃げない・どちらを読むかは `FilePort::read` が「無い」と答えたかだけで決まる）。改行は core の `nibrc_lines` が CRLF と LF で分けるので、CR だけで改行したファイルは全体が 1 行になり、その 1 行の誤りとして知らせる。
2. **ファイルが無い起動は今と同じ仕事の数。** `adopt_settings` を通さず、描き直しも頼まない（`EditorDelivery.repaint` が偽）。
3. **値の層は採用案 §3.1。** 重ねた設定は設定の面と同じ `preview_settings` の 1 本（`adopt_settings`・wrap の変化の `follow_window_setting`・表示言語の解決し直し `resolve_display_language`・言語サーバー）で効かせ、起動では書かない。窓の記憶は Vim の状態の `hlsearch` `incsearch` `wrapscan` を写す（字下げと `whichwrap` は設定の写しなので設定の側で効く）。表示言語の希望値が変われば、`:set language=` と同じく解決し直す（OS を観測するのは `system` を選んだときだけ）。言語サーバーのオンオフは意図の出口の `reconcile_language_server` が合わせる。後で `:set` や設定の面が保存するときは、今の `persist_settings` のとおり効いている値（重ねた値を含む）を `settings.vN` に書く（採用案 §3.1 と §3.2 の表のとおり。`.nibrc` の行の書き直しは段 4）。
4. **`restorewindow` は起動では写さない。** 値は window.v1 にあり、写すには window.v1 を書く要るが、起動は書かない（決定 3）。窓も読む前に置き終えている。黙って捨てずに、core の重ねが誤り `window_value`（「窓の記憶の値なので `.nibrc` では効かない」・`nibrc_window_value`）として行を飛ばし、起動の知らせの数に入れる。段 4 で `.nibrc` を保存して効かせる道に入れるかを決める。
5. **描き直しは絵に効く値が違うときだけ。** 判定は core の `affects_look(before, after)` の 1 本。振る舞いだけの値（map・mapleader・言語サーバーの命令・検索の大小・`autoindent`・字下げ・`whichwrap`・クリップボード・探して見る面の見せ方・枠の幅の刻み・キャレットの動きの時間）だけが違えば描き直さず、ほかの欄は全部「絵に効く」に数える（欄を足すと既定で描き直す側に入る）。`hlsearch` の変化と知らせも描き直す。
6. **起動の知らせは 1 行・誤りだけ。** core の `nibrc_skipped_text` が、最初の誤りの行の番号とその行の文（`nibrc_problem_text`）と、ほかに飛ばした行の数（上限 100 件を超えて数だけ数えた誤りも含む・`NibrcOverlay.dropped_errors`）を `ui_text` の行（`nibrc_skipped` `nibrc_skipped_more`）に差し込む。警告（上書き・効かない名前）は起動では知らせない（段 3 の診断で見せる）。読めない（`nibrc_unreadable`）・大きすぎる（`nibrc_too_large`）・UTF-16 か UTF-32 の BOM で始まる（`nibrc_wide_encoding`・core の `nibrc_wide_encoding`）は行に分けずに 1 行。起動の途中で立った知らせ（前回のタブ・配色）があればステータスにはそれを残し、`.nibrc` の知らせは捨てずに `:messages` の履歴へ載せる（`remember_message` の 1 本・古い順）。上限 100 件が警告で埋まり誤りが数だけの側にしか無いときも、飛ばした行の数を `nibrc_skipped_count` で知らせる（誤りが 1 つでもあれば必ず知らせる）。UTF-16 と UTF-32 の BOM の文は「UTF-8 で保存されていないので読まない・UTF-8 で保存する」の向き。
7. **道具は使う人の `.nibrc` を読まない。** `eng/window_driver.py` の `start` は、道具の profile（LOCALAPPDATA を差し替えた起動）の子の環境で `USERPROFILE` も同じ profile にする（`tool_home`）。製品に道具のための口は足さない（製品は文書どおり `%USERPROFILE%` を読むだけ）。profile に `.nibrc` は無いので、検査と速さのベンチは今と同じ起動になる。使う人の LOCALAPPDATA のままの起動は環境を変えない（`eng/test-window-driver.py`）。USERPROFILE を変えるので、言語サーバーを探す置き場（`ServerSearch.cpp` の `system_search_places` が USERPROFILE の下の `.cargo\bin` `go\bin` `.dotnet\tools` `.vscode\extensions` を足す）と、言語サーバーの子の環境も道具の profile を指す。いまの道具とベンチは偽の server を経路で名指しするので、意味は変わらない。
8. **2 回作る物は今のまま。** #2368 の §6 の「鍵の表を最初の鍵で作る」「木の読みと言語サーバーを合図の後へ」はこの段では入れない（別の Issue で A/B を測ってから）。`.nibrc` が値を変えたときだけ `adopt_settings` が鍵の表などを作り直す。
9. **読みは UI スレッドで同期のまま（設計席の判断）。** worker へ出す案は却下した（読んだ値で最初の鍵を受けたいので）。限界: OneDrive の placeholder やネットワークの場所を指す `.nibrc` では、最初の frame の後で読みが止まり得る。段 3 の診断で読みに掛かった時間を見せる案を残る事にする。
10. **限界: 最初の frame が飛ばされた起動**（frame の待ちが立たない・#2368 の §7.2）では、読みは最初に見える frame より前に来る（列の先頭の読みは最初の鍵より前のまま）。
11. **保存で値が焼き付く事**（`.nibrc` の値が後の `:set` の保存で `settings.vN` にも書かれる）は採用案 §9 の問 3 のまま。

## 2026-12-23 の追補（段 3a・#2443: 「カスタマイズを開く」と `.nibrc` のタブの診断）

1. **port に 2 つの口を足した。** `NibrcPort::places()`（置き場の列・読む順・ファイルに触れない）と `found()`（「カスタマイズを開く」が開く置き場）。`found` は `read` と同じ決め（`Win32NibrcAdapter::first_present` の 1 本: 読みが「無い」と答えなかった最初の置き場）なので、効いている方と開く方はずれない。在るのに読めない・64 KiB を超える置き場もそこで止まって開く（直すために開く・CTest `nib_adapters_nibrc`）。呼ぶのはその操作だけ（`verify_quiet_paths` は `found` 0 回も数える）。
2. **雛形は開くだけで、ファイルは保存まで作らない。** どちらの置き場にも無ければ、直下（`places().front()`）の名前で雛形（core の `nibrc_template`・説明 2 行と例 2 行のコメントだけ・CRLF・3 言語の表の行）のタブを開く。開く道と同じ `place_opened` の 1 本で、まだ在らないファイルなので未保存の印が付き、閉じるときは「保存しますか」を聞く。同じ名前のタブが開いていればそこへ切り替える。置き場が無い（USERPROFILE が分からない）ときは 1 行知らせる（`nibrc_no_place`）。採用案は「直下に雛形」の時点を決めていなかったので、起動と開く道でファイルを書かない決めに合わせた。
3. **診断は ADR 0161 の部品のまま、出どころを状態で持つ。** 文書の値に `DiagnosticsOrigin`（`language_server` | `nibrc`）を診断の列と一緒に置く（`EditorState` と脇の束 `DocumentState`・1 バイトで既存の詰め物に入る）。`.nibrc` の診断を持つ文書には言語サーバーの診断を置かない（アクティブは `place_diagnostics`、脇は `with_parked_diagnostics` が断る）。波線・件数・`[d` `]d`・F8・一覧・キャレットの上の文は部品をそのまま読む（公開の形は変えない）。写しは core の `nibrc_diagnostics(overlay, language)` の 1 本（範囲・重さはそのまま、文は `nibrc_problem_text`、上限を超えた分は件数に `+`）。検査は起動と同じ `nibrc_overlay` の 1 本で、土台は今の設定と窓の状態。
4. **いつ作り直すか: 落ち着いたとき。** 意図の出口の `settle_nibrc_diagnostics` の 1 か所が決める。`.nibrc` のタブか（`places()` と `core::same_folder` の畳み方・無題は経路を読むだけで抜ける）を見て、初めて見た（開いた・切り替えた・名前を付けた）か表示言語が変わったらすぐ作り、本文だけが変わったら ui に 300 ms の 1 回のタイマー（`WindowTimer::nibrc_check`・`EditorDelivery.nibrc_check_timer`・本文の改訂番号が変わった意図でだけ張り直し、本文を変えない合図（`PreviewTick` など）では張らない）を頼み、切れた合図 `NibrcCheckTick`（`is_signal` の側）で作り直す。待ちの間の古い診断は編集の 1 本（`language_server_edit`）がずらして見せる。打鍵のたびに全文（最大 64 KiB）を検査しない形にしたのは、64 KiB の全文の検査の費用を測っていないため（行ごとに Ex の評価と設定の写しが走る）。`.nibrc` でない文書の打鍵に足した仕事は確保の無い比べだけ（出口で経路の有無を読み、名前のある文書は置き場の 2 つと畳んだ文字を比べる）で、`nib_probe_expectations` の確保の数とバイト数は変わらない。`.nibrc` でなくなった文書（別の名前で保存）は `.nibrc` の診断を消す。64 KiB を超える本文は全文を写さず検査もせず、起動の読み（`NibrcPort::read` の `too_large`）と同じ 1 件（core の `nibrc_too_large_issue`・1 行目の頭・`nibrc_too_large` の文）だけを置く。
5. **やらないこと（段 3 の後半へ）。** 保存の検査と断り・保存で効かせて `settings.vN` を揃える・閉じるときの 2 択（D175 の (5)）。雛形のタブを保存したときの作り方は今の保存の道のまま（段 3 の後半で検査を挟む）。

## 2026-12-25 の追補（段 3b・#2472: 保存の検査と断り・保存で効かせる）

1. **断るのは、書いた後に効く `.nibrc` への保存だけ。** 判定は `EditorController::nibrc_refusal` の 1 本で、保存先の経路が置き場の 1 つ（`core::same_folder` の畳み方）で、読む順で先の置き場が無いとき（`NibrcPort::found`）だけ検査する。直下が在る間の `~/.config/nib/nibrc`・ほかのファイル・`.nibrc` を別の名前へ保存するときは断らない。置き場でない保存は比べだけで抜け、`NibrcPort` の `read` も `found` も呼ばない（`verify_quiet_paths` と `--nibrc`）。名前を付けて `.nibrc` へ保存するとき（無題の本文・ほかのタブの本文・`:w <path>`）は検査する。
2. **検査は起動・タブの診断と同じ `nibrc_overlay` の 1 本で、見るのは実際に書くバイト列**（`encoded_parts` の答え）。本文が正しくても、起動が読まない形（UTF-16・64 KiB 超）なら断る。UTF-8 の BOM は通る。誤り（error）だけが断り、警告は断らない。文字コードで書けない本文は検査で断らず、今の失敗の道（UTF-8 で保存するかの問い）が理由を出す。
3. **断ったとき**: 書かない・`settings.vN` も書かない・未保存のまま。最初の誤りへキャレットを置き（`]d` と同じ `land_caret` の 1 本・跳ぶ前の位置は `''`）、タブの診断を落ち着きを待たずに作り直し、1 行「`.nibrc` に誤りが 2 つあるので保存しませんでした（3, 9 行目）: <最初の誤りの文>」を鐘つきで出す（`reject`・マクロと map の残りの鍵は打ち切る）。採用案 §2 の文に最初の誤りの文を足したのは、知らせが出ている間は診断の文が隠れることと、名前を付けて保存ではタブの診断が無いため（D143 の「何が悪いかとヒント」）。行の番号は先頭の 3 つまで。箱は出さない。
4. **`:w!` でも書かない。** `!` は外の変更の確かめ（ADR 0202）を飛ばす印で、D143 の断りに例外は無い。外で変わった誤りのある `.nibrc` は、上書きするかを聞く前に断る。
5. **保存が通った後は、起動と同じ「読んで重ねる」道**（`NibrcPort::read` → `nibrc_overlay` → `adopt_nibrc`）で効かせ、`settings.vN` に効いている値を書く（D167）。起動で重ねた値はまだ書かれていないことがあるので、値が今と同じでも書く。書けなければ設定の面と同じ知らせを出し、値は効いたまま、窓を閉じるときにもう 1 回だけ試す（`settings_unsaved_`）。
6. **閉じるときの問い**（D175 の (5)）は `SaveQuestion::nibrc_errors`（`ask_save` の 1 本）: 「戻って直す」（既定・Esc と × と箱を出せなかったときも）／「変更を捨てて閉じる」。ui は `EditorController::nibrc_save_refused` で形を選ぶ。
7. **書く口 `NibrcPort::write` は足さない。** 決定 2・7 は保存と書き直しの両方の口を想定していたが、Nib のタブの保存は今の保存の道（`FilePort::write`）のまま検査だけを前に挟む。印・文字コード・改行・保存時点・リンクの実体への書き込みを 2 本目に写さないため（ARC-001）。書き直し（段 4）の口は段 4 で決める。
8. **描画の喪失では、退避に残せたと確かめてから閉じる。** `EditorController::keep_active_draft` が見ているタブだけを退避に頼み、`flush` で待って結果を引く。置き場が無い・書けない・時間切れ・上限を超えて書かない本文なら、`SaveQuestion::nibrc_errors_lost`（別の名前で保存…（既定）／変更を捨てて閉じる・取消は無い）を、保存するか捨てるまで聞く。この待ちが増えるのは描画の喪失で誤りが残った `.nibrc` のタブだけで、普段の終わりの道は変えない。描けない窓ではステータスが見えないので、保存を断った理由（`EditorDelivery.nibrc_refused`）は箱で見せる。どの問いを出すかは `ClosingConfirm` の 2 つの関数が決め、`nib_window_tests --closing-confirm` が縛る。

保存できる道と、誤りが残った（今効く）`.nibrc` の振る舞い:

| 道 | 通る所 | 誤りがあるとき |
| --- | --- | --- |
| Ctrl+S・F1 の「保存」・タブのメニュー | `accept(SaveDocument)` | 断る（3 のとおり） |
| 名前を付けて保存（`.nibrc` へ） | 同上 | 断る。別の名前へは今のまま書ける（本文の逃がし先） |
| UTF-8 で保存し直す箱・外の変更の問いの答え | 同上 | 断る |
| `:w` `:w!` `:up` `:saveas` `:w <path>` | `write_ex_path` | 断る |
| `:wq` `:x` `ZZ` | 同上 | 断り、閉じない |
| `:q` | `refuse_modified_quit` | 今のまま E37。`:q!` は捨てて閉じる |
| すべて保存・`:wa` `:wqa` `:xa`（見ている・脇） | `write_active_tab` `write_parked_tab` | そのタブだけ残して 1 行で知らせ、ほかは書く。`:wqa` は閉じない。見ているタブではキャレットも誤りへ |
| タブを閉じる・ほかを閉じる・窓を閉じる | `confirm_discard` | 「戻って直す」「変更を捨てて閉じる」の 2 つ |
| OS の終了 | `query_session_end` → `EndSession` | 今のまま未保存があれば止め、戻ったら上の問い。強行されたら捨てた扱いにせず自動退避に残す |
| 描画の喪失 | `confirm_lost_rendering_tab` | 戻る先が無いので先に自動退避へ残し、残せたら聞かずに閉じる（次の起動で戻せる）。残せなければ「別の名前で保存」「変更を捨てて閉じる」を聞く（8） |
| 自動退避 | `AutosavePort` | 検査しない（下書きは誤りがあっても残す） |

限界: `:set` や設定の画面で変えた後に `.nibrc` を保存すると、`.nibrc` に行がある値はその行の値に戻る（行の書き直しは段 4）。置き場でない名前（リンクの実体 `D:\dotfiles\nibrc` など）で開いて保存したときは検査しない（起動の読みが誤りの行を飛ばして知らせる）。`restorewindow` の行は段 2 の決めのまま誤りなので、在ると保存を断る（段 4 で決める）。
強制: `nib_tests --nibrc`（`verify_nibrc_save_contracts`）と `nib_window_tests` の保存の問いの群。**active**。

## 2026-12-25 の追補（段 4・#2483: 変えた値の行の書き直しと札）

1. **口は「比べて置く」`NibrcPort::rewrite(seen, bytes)` の 1 つ。** 段 3b の 7 で送った口の形をここで決める。adapter は lock（設定の置き場の `nibrc.lock`・ホームには作らない）を取り、読み直して `seen`（経路とバイト列）と同じときだけ、`FilePort::write` で置く。違えば `NibrcWriteFailure::changed`、lock か置き換えが通らなければ `unwritable`。リンクの実体・一時ファイルの名前と回収・読み取り専用の扱いは `FilePort::write` の 1 本のままで、`.nibrc` のための 2 本目の書く道を持たない（ARC-001）。本文を知らない口なので、文字コード・改行・保存時点を扱うタブの保存とは重ならない。lock の取り方は設定の保存と同じ `held_lock_file` の 1 つに上げた。
2. **書くのは `write_settings` が `settings.vN` に書けた後だけ**（決定 8）。控え `nibrc_settled_`（`.nibrc` の行と揃っている設定）との差を取り、差が無ければ口を呼ばない。控えを置くのは起動の重ねと `.nibrc` の保存の後だけで、`.nibrc` が無い・読めなかった窓では値なしのまま何も呼ばない。値を戻したときも差に入る。
3. **当てる先は書く直前に読んだバイト列。** 置く間に変わっていたら読み直して当て直し、3 回で諦めて書けなかった扱いにする。`.nibrc` が在る窓では、行の無い値を変えたときも 1 回読む（起動の後に外で足した行を見落とさないため）。読むのは設定を書くときだけで、起動・開く・切り替え・打鍵の道では読まない。
4. **書き直した行は、もう一度評価して狙いの値になる物だけを書く。** 知らせの文から値を作るので、切り詰めた経路などを書かないため。行が在るのに書けない値は、行を残し 1 行「`.nibrc` の N 行目を書き直せませんでした。次の起動では `.nibrc` の値に戻ります」と知らせる。いま当たるのは次の 2 つ: 配色の「Windows に合わせる」（`.nibrc` に書き方が無い）、`:map` の行が受け持つモードの一部だけを変えたとき（行を割ると行が増える）。
5. **`:map`**: 同じ左辺とモードを決めている最後の行の右辺（要れば noremap の別と命令の名前）を替える。`let mapleader` は文字列として書く。**`:unmap` は、その割り当てを `.nibrc` の行が決めていれば断り、行の番号を知らせる**（採用案 §3.1）。
6. **書けなかったとき**（決定 9）は `settings.vN` だけ書き、控えを動かさない。次に設定を書くときと、窓を閉じるとき（`EndSession`）の 1 回に同じ差をもう一度当てる。
7. **`.nibrc` のタブを開いているとき**は、書いた後に ADR 0202 の外の変更の確かめを 1 回頼む。未保存の変更が無ければ読み直し、在ればいつもの「外で変わった」の問いになる。タブの本文を直接書き換えない。
8. **`restorewindow` は誤りのまま**（段 2 の 4・段 3b の限界）。写す先が window.v1 で、書き直しの元の設定の差に現れないため。窓の記憶だけの値（`hlsearch` `incsearch` `wrapscan`）も設定のファイルに書かないので、`:set` で変えても行は動かない。
9. **設定の画面の札 `.nibrc:12`**（D176 の (3)）。面を開いたときに `.nibrc` を 1 回読み、書き直しと同じ「値を決めている最後の誤りの無い行」の番号を core の `nibrc_settings_lines` が行ごとに返す（`:h` つきの `guifont` の行は字の大きさも決める）。面を開いている間は読み直さない。札は名前の右 8 DIP・枠は `panel_border`・字は `muted` で、入り切らなければ `:set` の名前、名前の順に譲る。矩形と当たりは `settings_badge_box` の 1 本。押すと面を閉じて（変えた設定はここで書く）、読んだ `.nibrc` を開き、その行へ着地する（`OpenNibrcLine`・着地は全文検索の当たりと同じ 1 本）。書き直しは行の数を変えないので、閉じるときに書いても番号は動かない。

限界: 札を押す鍵は無い（鍵では F1 の「カスタマイズを開く」）。Nib のタブの保存は `nibrc.lock` を取らないので、別の Nib がタブで `.nibrc` を保存する瞬間と書き直しが重なると、読み直しと置き換えの間の僅かな隙間で後の方が勝つ。読み直しの知らせは「外で変わった」の文のまま。ハードリンクは置き換えで切れる（「結果」のとおり）。
