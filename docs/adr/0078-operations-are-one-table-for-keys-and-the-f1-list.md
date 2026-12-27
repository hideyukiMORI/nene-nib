# ADR 0078 — 操作は core の 1 つの表に持ち、鍵と F1 の一覧が同じ 1 本の道で実行する

- 状態: 受理
- 日付: 2026-10-06
- Issue: #303
- 影響する規則: FR-006 / FR-018 / D5 / D10 / D12 / D29 / D43 / ARC-001 / ARC-004 / ARC-012 / CPP-002 / CPP-012 / ADR 0056（決定 10）/ ADR 0060 / ADR 0063 / ADR 0064

## 文脈

施主は 2026-10-06 に、F1 で開くヘルプを「操作の一覧」に決めた（D43・[採用案](../design/2026-10-06-guide.md)）。Ctrl+P と同じ面に操作の名前・短い説明・鍵が並び、打って絞れて、Enter でその場で実行する。

いまのコードには、そのための正本が無い（`out/reports/probe-commands.md`）。

- 鍵 → 操作は、core の 2 つの表（`TabKeyTable`・`BookmarkKey`）と、ui の `press_control_key` の `switch` と `FontShortcut` に分かれている。「Ctrl+Shift+S」のような表示名はどこにも無い。
- 面の候補が運べるのは Ex の文字列かファイルのパスだけで、操作そのものを運ぶ型が無い。
- OS のダイアログ（開く・名前を付けて保存）と「保存しますか」は ui の関数に閉じていて、application から頼む道は `close_request` の「1 意図だけ立つ frame の欄」の形だけ。

一覧のための表を別に足すと、鍵の割り当てと一覧の表示が 2 本の正本になり、片方だけ直して食い違う（ARC-001）。

## 決定

1. **操作は core の閉じた enum `EditorOperation`。** 最初の値は、ファイルを開く・保存・名前を付けて保存・新しいタブ・タブを閉じる・前に使ったタブへ・その逆向き・ファイルとタブの一覧・操作の一覧・ブックマークに付ける / 外す・元に戻す・やり直す・文字を大きく・小さく・戻す・通常 / Vim の切り替え。操作を足すのはここに 1 値で、落ちた `switch` を直す（CPP-002）。
2. **鍵は core の値 `KeyChord`（Ctrl・Shift・`OperationKey`）。** `OperationKey` は使う鍵だけの閉じた enum（文字の鍵・F1・F4・Tab・`+`・`-`・`0`）。仮想キー → `KeyChord` の写しは ui の 1 つの関数で、主キーとテンキーの `+` `-` `0` は同じ値にする。
3. **割り当ての表は 1 つ。** core の `operation_bindings` は「操作・効くモード（通常 / Vim / 両方）・鍵（無くてもよい）」の行の `constexpr` の列。読む口は 3 つ: 鍵とモード → 操作（`operation_for`）、操作とモード → 見せる鍵（その操作の、そのモードで効く最初の行）、操作がそのモードで使えるか（行が 1 つでもあるか）。鍵の無い行は「一覧からだけ実行できる」操作で、通常 / Vim の切り替えがそれ（鍵は D10 で未定）。今の ui が Shift を見ていなかった鍵は、Shift つきの行を表に明示して振る舞いを保つ。
4. **いまある 2 つの表は、この表を読む口になる。** `tab_command_for(TabKey, EditMode)` と `toggles_bookmark(BookmarkKey, EditMode)` は署名を変えずに、`operation_bindings` を引いて答える。「Ctrl+W は通常モードでだけ閉じる」（ADR 0056 決定 10）・「ブックマークは通常 Ctrl+D / Vim Ctrl+Shift+D」（ADR 0063）の正本は表の行に移る。既存の試験と契約はそのまま通ること。
5. **操作の名前・読み・短い説明は core の 1 つの表 `operation_texts`。** 読みはひらがなで、絞り込みにだけ使う（「ほぞん」→ 保存）。鍵の表示名（`Ctrl+Shift+S`）は `KeyChord` から作る関数 1 つで、文字列を表に書かない。
6. **一覧は面の出どころの 1 つ。** `PaletteScope` に値を 1 つ足し、記号の表 `palette_marks` に `?` の行を足す（案内の文字列も同じ表から出る）。候補は core の関数が「操作の表のうち、いまのモードで使える操作」から作り、絞り込みは名前・読み・鍵の表示名に `match_score` を当てる（説明は照合しない）。入力が空なら表の順、入力があれば当たりの良い順（同点は表の順）で並べる。`std::stable_sort` は使わない（ARC-003・`listed_positions` と同じ書き方）。`CommandChoice` に「操作」と「鍵の表示名」の欄を足し、`CommandChoiceKind` に値を 1 つ足す。
7. **実行の道は 1 本: ui の `run_operation(EditorOperation)`。** 鍵で押したときも一覧で Enter を押したときも、この関数が今までと同じ意図（`NewTab` `HistoryAction` `AdjustFontSize` `ToggleBookmark` `OpenCommandPalette` `SelectEditMode` …）を送り、OS のダイアログと「保存しますか」は今の ui の関数（`open_document` `save_document` `save_document_as` `close_tab`）を呼ぶ。controller に操作ごとの実行の分岐を書かない。
8. **一覧から ui へ渡すのは、1 意図だけ立つ frame の欄。** 一覧で操作を選ぶと、controller は面を閉じて、状態に「頼まれた操作」を 1 つ立てる（`close_request` と同じ形・`begin_intent` が次の意図の頭で消す）。ui は `deliver` の終わりにそれを読んで `run_operation` を呼ぶ。`run_operation` の中の `send` はもう頼みが空なので、再入は 1 段で止まる。
9. **F1 は意図 `OpenOperationList`。** controller は `:ls` と同じ口（`run_palette_request`）で、入力が `?` の面を開く。通常モードでも Vim のどのモードでも、入力行や面が開いていても効く（開いていれば `?` の面に置き換える）。IME の変換中は送らない。この意図は `OpenCommandPalette` `OpenTabList` と同じ側（Ctrl+Tab の歩きを確定し、1 行の知らせを消す）。
10. **「前に使ったタブへ」は、Ctrl を押しているかで確定が変わる。** `run_operation` は `WalkRecentTab` を送り、Ctrl が押されていなければ続けて `SettleRecentTab` を送る。鍵（Ctrl+Tab）では今までどおり Ctrl を離したときに確定し、一覧からは 1 歩で確定する。
11. **一覧に載る操作は、いまのモードで使えるものだけ。** 元に戻す・やり直す（Ctrl+Z / Ctrl+Y）は通常モードの行だけを持つので、Vim の一覧には出ない（Vim では `u` と Ctrl-r）。タブを閉じるの鍵は、通常モードでは `Ctrl+W`、Vim では `Ctrl+F4` と見える。
12. **行の右端は鍵。** 面の行の右端の欄（112 DIP）に、鍵の表示名を等幅 12 DIP・角丸 5 の枠（`panel_border`）と面（本文の地）で描く。本文の大きさの倍率は掛けない。行の名前・説明と右端の欄が本文の大きさに追従しないため（#312 で実装のずれを直した）。鍵の無い操作は何も描かない。枠の幅は文字の幅を測って決め、右寄せの書式で測らない（#258 の二重の右寄せを繰り返さない）。この描画は保持しない（ADR 0069 / 0070 の保持に入れない）。脚の「Enter 決定」は今の文字のまま変えない。
13. **この Issue で表に移す鍵は、一覧に載せる操作の分だけ。** Ctrl+O・Ctrl+S・Ctrl+Shift+S・Ctrl+P・Ctrl+Z・Ctrl+Y・文字の大きさの 3 つ・F1 は、ui が `KeyChord` → `operation_for` → `run_operation` で受ける（`press_control_key` の該当の `case` と `FontShortcut` の写しは消す）。タブとブックマークの鍵は決定 4 の口のまま（ui の経路は変えない）。コピー・切り取り・貼り付け・すべて選択・Vim の鍵は今のまま。

## 工程

| 工程 | 範囲 | 受け入れ |
| --- | --- | --- |
| 1 | core: `EditorOperation` `OperationKey` `KeyChord`・`operation_bindings`・`operation_texts`・鍵の表示名・決定 4 の読み替え・`?` の記号・一覧の候補の関数 | 既存の `--tabs` `--bookmarks` `--command-palette` の scope が通る。新しい scope で表の全行（モードごとの鍵・使える操作・表示名・読みの絞り込み）を確かめる |
| 2 | application: `CommandChoice` の欄と種類・面の `?`・意図 `OpenOperationList`・頼まれた操作の欄 | 契約: 一覧で選ぶと面が閉じて頼みが 1 意図だけ立つ・次の意図で消える・`OpenOperationList` が歩きを確定し知らせを消す |
| 3 | ui: `KeyChord` の写し・F1・`run_operation`・決定 13 の鍵の移し替え・`deliver` の終わりで頼みを読む・行の右端の鍵の描画 | Debug / Release のビルド。実機の画と鍵の確認は設計席 |
| 4 | 検証の記録・PR の本文 | — |

## 実装で決めたこと（2026-10-07）

- **Alt と組んだ鍵は操作にしない。** 鍵の写し（`operation_chord` を呼ぶ `held_chord`）は Alt が押されているとき何も返さない。前は Ctrl+Alt+O・S・Z・Y が効いていたが、AltGr で文字を打つ配列で保存や undo が誤って走るので、文字の大きさ・タブ・ブックマークの鍵の今の守りに揃えた。
- **`?` の面での Ctrl+D は何もしない。** `:` の面と同じ扱い（`bookmark_toggle_allowed`）。
- **面がモードを持つ。** 一覧は開いたときのモードで作る。`CommandPalette::opened` は引数が 5 つになるので `selected` を外し、呼ぶ側が `selected_at` を付ける（結果は同じ）。
- **鍵の文字の書式を 1 つ足した。** 本文の字体・UI の 12 DIP の左寄せ（`key_format_`）。gutter の書式は右寄せなので流用しない。
- 検証は [gate-proofs 5-cu](../quality/gate-proofs.md)。

## 判定の限界

- 「一覧からの実行が鍵と同じ」は、ui の関数が 1 つであることで保つ。ui の試験は無いので、実機で操作ごとに確かめる（QLT-013）。
- 表に移すのは決定 13 の鍵だけ。ui に残る鍵（コピーなど）を一覧に足すときは、その鍵も表に移す。

## 却下

| 選択肢 | 却下の理由 |
| --- | --- |
| 一覧のための表を別に持ち、鍵の割り当ては今のまま | 鍵と表示が 2 本の正本になる。片方だけ直して食い違う（ARC-001） |
| controller が操作ごとに意図を実行し、ダイアログの要る操作だけ ui に頼む | 実行の道が 2 本になる。鍵の道（ui）と一覧の道（controller）で同じ操作の中身を 2 回書く |
| 一覧の候補を Ex の文字列で運ぶ（`:w` など） | Ex の `:w` は無題で E32 を返し、ダイアログを出さない（ADR 0066 決定 4）。鍵の Ctrl+S と結果が違う |
| ui の全部の鍵をこの Issue で表に移す | Vim の鍵・矢印・コピーの経路まで動かすと、確かめる範囲が一覧の範囲を越える。一覧に載せる分から移す |
| 読みを持たず、確定した漢字だけで絞る | 「保存」を探すのに変換が要る。操作は十数個で、読みの欄は安い |
| 早見表の 1 枚・ヘルプの文書をタブで開く | 施主が採らなかった（D43） |

## 追補（2026-10-29・#1051・D71）: 右クリックのメニューは操作の表の列

1. 本文の右クリック（`WM_CONTEXTMENU`・Shift+F10・メニューキー）で、OS の `TrackPopupMenu` ではなく **Ctrl+P の面の部品**を本文の上に小さく出す（配色は `panel` / `panel_border` / `current_line`・行の layout は `PaletteRowLayouts` の保持・ADR 0150）。項目は操作の表の行から: `operation_texts` の表に列 `context_menu`（`std::optional<std::uint8_t>`・載る順）を足し、初版は 切り取り・コピー・貼り付け・削除・すべて選択・検索・置換・行へ移動（ADR 0174）・Markdown プレビュー。コピーと貼り付けと削除と全選択はこの追補で `EditorOperation` に値を足して表に移す（決定 13 の「後続」の一部を前倒し・ui の既存の分岐は `run_operation` に畳む）。
2. 行の右端の鍵の表示は `key_chord_label`（通常モード）。Vim モードでは同じ項目で、鍵の表示を Vim の鍵の列（`y` `d` `p` `ggVG` `/`）に替える: 表に `vim_hint`（`std::string_view`・無ければ空）の列を足す。文字列を別に書かない。
3. 選ぶと `run_operation` の 1 本。Esc・外のクリック・ホイールで閉じる。面が出ている間の鍵は面へ（Ctrl+P と同じ奪い方・IME は閉じる）。意図は `OpenContextMenu{point}` と既存の面の選択の意図。
4. 契約 `--context-menu`（開く・項目の列と順が表のとおり・通常 / Vim で鍵の表示が違う・選ぶと操作が 1 回・Esc と外のクリックで閉じる）。`nib_window_tests` の画素（位置と 1 行目）。速さ: 打鍵の道に載らない。

## 追補（2026-10-30・#1122）: 空の文書の案内の鍵の箱の幅は鍵の表示名の幅から

1. 空の文書の案内（D42・画 B）の鍵の列は、固定の 64 DIP（`core::operation_guide_layout` の中の定数）だったため、#1037（D71）で Vim モードの「開く」が `Ctrl+Shift+O` になると箱が足りず「Ctrl+Shi」で切れた。列の幅は **3 行の鍵の表示名（`key_chord_label` から作った `GuideEntry::key`）の幅**から決める。
2. 字の幅は ui が測る。`ui/win32` の `guide_key_width` が描画と同じ書式 `guide_key_format_` の DirectWrite の layout で各行を測り、最も広い字の幅に左右の余白（採用の 9 DIP・描く側と同じ定数 `guide_key_padding_dips`）を足して切り上げた物理画素を、`core::GuideRequest{context, key_width}` で core に渡す。core は字の幅の表や定数を持たず、受け取った幅と採用の 64 DIP の広いほうを 3 行に共通の鍵の列にする。箱はこれまでどおり各行の字の幅で列の右端に揃える（右寄せ）。
3. 説明の列（144 DIP）と間（20 DIP）は変えない。鍵の列が広がった分だけ全体の幅が増え、本文の横中央に置き直す。広がって本文の左右の余白に収まらなければ、これまでの規則のとおりステータスの案内へ回る（ADR 0079）。
4. 測るのは文脈が `untouched_untitled` の frame だけ（ふだんの frame は layout を作らない）。通常モードの鍵（`Ctrl+P` `Ctrl+O` `F1`）は 64 DIP に収まるので配置は変わらない。ステータスバーの案内（ADR 0079）の枠はこの追補の外。
5. 試験: `nib_tests` の `GuideTests` が列の幅・間・中央・収まらないときの切り替えを、`nib_window_tests --guide` が本物の DirectWrite とメモリの bitmap で「箱で切った画素と切らない画素が同じ」（Vim の 3 行・通常の 3 行）と「64 DIP の列だけでは `Ctrl+Shift+O` が切れる」を確かめる。

## 追補（2026-11-03・#1188）: ui の入口は操作 → メンバ関数の表

1. `EditorWindow::run_operation` は `constexpr` の表（操作 → 引数なしのメンバ関数）を引いて呼ぶだけにする。表は `EditorWindowOperations.cpp` の private static `runner_of` の中の `std::array<std::pair<EditorOperation, void (EditorWindow::*)()>, operation_texts.size()>` で、行は `EditorOperation` の順（private の関数を指すので `EditorWindow` のメンバの中に置く・行の型は `std::pair` の別名で CPP-011 の型を増やさない）。
2. 群の関数（`run_document_operation` `run_tab_operation` `run_edit_operation` `run_sent_operation` `run_pane_operation`）と、そこにあった「何もしない `case` の列」は置かない。操作ごとの本体は 1 操作 1 つの小さな private メンバ関数 `run_<operation>`（引数の要らない既存の `open_document` `save_document` `save_document_as` `toggle_mode` `choose_explorer_root` は表から直に引く）。
3. 網羅性は `static_assert` 1 つ（`runners_in_order`）で守る: 全行の `first` が行の番号の値で `second` が空でないこと（`OperationTexts.cpp` の `texts_in_order` と同じ形）。表の大きさは配列の型の `operation_texts.size()`（`OperationTexts.cpp` が値の数と照合済み）なので、行の書き忘れは `{open_file, nullptr}` で埋まり `runners_in_order` が落とす。行が多すぎれば初期化子の数でコンパイルが落ちる。
4. 操作を足すときの ui の差分は、表に 1 行と小さなメンバ関数 1 つ（と `EditorWindow.hpp` の宣言 1 行）。決定 1〜7 は変えない。

## 追補（2026-11-14・#1658）: 行の右端の鍵の欄は枠の幅に合わせて広げる

1.0.0 の前の撮影で、F1 の一覧の `Ctrl+Shift+Space` の枠の右端が切れて `Ctrl+Shift+Spac` になっていた（3 言語とも）。右端の欄が 112 DIP の固定で、等幅 12 DIP の `Ctrl+Shift+Space`（16 字）に左右 9 DIP を足した枠（Cascadia Code の実測で 96 DPI は 131 px・120 DPI は 164 px。操作の表の全部の鍵で最も広い）が入らず、`paint_keycap` が欄の幅で切っていた。

1. 鍵の欄の幅は core の `palette_row_note(row, dpi, content)` が決める。`content` は ui が描画と同じ文字組みで測った枠の幅（字の幅 ＋ 左右の `palette_key_padding_dips`・切り上げの物理画素）。112 DIP 以下なら今までと同じ欄（同じ式・同じ丸め）で、広ければ欄をその幅に広げ、名前と説明の欄（`palette_row_label(row, dpi, note)`）はその左 12 DIP まで縮む。説明は今の文字単位の省略（`…`）のまま。
2. 広げた欄 ＋ すき間 12 ＋ 名前の最小 120 DIP が行の内側に入らなければ、欄は幅 0 で鍵を出さない（枠を途中で切らない・今までの「狭い行は補足を出さない」と同じ形）。
3. 欄の幅は行ごと（右寄せの枠なので、行ごとに名前の欄の右端が違ってもそろって見える）。印の補足（決定 9 の `palette_origin_label`）は 112 DIP のまま。
4. 鍵の文字組みは行の矩形を箱にして面の保持から引く（行はどれも同じ寸法・左寄せで折り返さないので幅は箱に依らない）。枠の余白は幅の試験も読むので `UiTextSizes.hpp` に移した。
5. 幅は `nib_window_tests --language` が操作の表の全部の鍵（通常と Vim の `shown_chord` → `key_chord_label`）の最も広い枠で、96 / 120 DPI × 窓 3 通り（360 DIP・1280 px・1920 px）について測り、1280 px 以上で丸ごと出ることと、どの窓でも丸ごとか出さないかを守る。実測では 6 つの形（2 DPI × 3 窓）のどれでも欄が枠と同じ幅で丸ごと出て、名前の欄は最小の窓で 153 px（96 DPI）・191 px（120 DPI）残る。直す前の欄（112 DIP の固定）では、この試験は 10 件落ちる（1280 px 以上の 4 形で「丸ごと出る」・最小を含む 6 形で「丸ごとか出さない」）。

## 追補（2026-11-14・#1677・施主決定 D90）: 操作「バージョン情報」と `:version`

1. `EditorOperation::show_version` を最後に 1 値足す（名前は日本語「バージョン情報」・英語 `About NeNe Nib`・中国語 `关于 NeNe Nib`・読み「ばーじょんじょうほう」・鍵なしで両方のモード）。ui は表 `runner_of` に 1 行と `run_show_version` 1 つで、意図 `ShowVersion` を送るだけ。controller は `core::app_about_line()` の 1 行（`NeNe Nib 1.0.0 · © 2026 Hideyuki Mori · github.com/hideyukiMORI/nene-nib`）をステータスバーの知らせにし、port を呼ばない。使う人の操作なので `keeps_tab_walk` と `begin_intent` の表には書かない。
2. Vim の `:ve[rsion]`（最短 `ve`・Vim と同じ）は Ex の表 `command_parsers` に 1 行（`version_command`）で、答えの文が同じ 1 行（同じ `app_about_line`）。Vim の `:version` は版と機能の一覧を複数行で出すが、Nib は 1 行の知らせ（違いとしてここに書く）。引数・`!`・範囲は `unsupported_argument`。Ctrl+P の面の `:` の候補にも `version` が出る（`fixed_candidates`）。再生の中では知らせを置くだけ。
3. 文は訳さない（名前・版・`©`・名前・場所）。訳すのは操作の名前と説明だけ（`UiMessage` に 2 値・3 列に 1 行ずつ・最後の値は動かない）。

## 追補（2026-11-17・#1051・下書き: 実装席 C・設計席の受理待ち）: 本文の右クリックのメニュー

2026-10-29 の追補を、設計席の依頼書（2026-11-17）と段 1 の後の決め（Vim のモードでも項目を使える）の形で実装した。

1. `EditorOperation` の最後に `cut` `copy` `paste` `delete_selection` `select_all` の 5 値を足す（`UiMessage` に名前と説明の 10 値を `operation_search_project_description` の後ろに・3 列に 1 行ずつ・最後の値は動かない・読み「きりとり」「こぴー」「はりつけ」「さくじょ」「すべてせんたく」）。F1 の一覧にも載る（通常 45・Vim 43 件）。
2. 鍵の行は通常モードの Ctrl+X / Ctrl+C / Ctrl+V・Delete・Ctrl+A（`OperationKey` に `x` `c` `a` `delete_key` を足す・`key_chord_label` は表引きにした）、Vim は鍵の無い行。**ui の `operation_chord` はこの鍵を写さない**（Shift なしの Ctrl+V も写さなくした）。鍵を受ける道は今の `press_control_key` と `press_plain_key` のままで、そこから `run_operation` の 1 本へ渡す。写すと表の引きが Vim の Ctrl の表（INSERT の Ctrl+V / A / X と NORMAL の数の増減・矩形）とエクスプローラーの焦点より前に来て振る舞いが変わるため（Ctrl+T / W / D / Tab を `TabShortcut` と `BookmarkKey` の道で受けるのと同じ形）。表の鍵は一覧とメニューの表示に使う。
3. `operation_texts` の行に列 `context_menu`（`std::optional<ContextMenuSlot>`・群・群の中の順・通常モードで使えるために要るもの `ContextMenuNeed`）と、Vim の NORMAL と VISUAL の鍵の列 `vim_normal_keys` `vim_visual_keys`（鍵の記法の `std::string_view`・空はそのモードで使えない）を足す。2026-10-29 の追補の `std::optional<std::uint8_t>` と `vim_hint` は、区切り線と使えるかの条件と Vim のモードの実行を同じ表に持つためにこの形にした。載るのは次の 7 つ（「行へ移動」と「Markdown プレビュー」は載せない）。

   | 項目 | 通常の鍵 | 通常で要るもの | Vim NORMAL | Vim VISUAL |
   | --- | --- | --- | --- | --- |
   | 切り取り | Ctrl+X | 選択と書き換え | （薄い） | `"+d` |
   | コピー | Ctrl+C | 選択 | （薄い） | `"+y` |
   | 貼り付け | Ctrl+V | 書き換え | `"+p` | `"+p` |
   | 削除 | Delete | 選択と書き換え | `x` | `d` |
   | すべて選択 | Ctrl+A | 書き換え | `ggVG` | `<Esc>ggVG` |
   | 検索 | Ctrl+F | なし | `/` | `/` |
   | 置換 | Ctrl+H | なし | `:%s/` | `:s` |

4. 開いた所の種類 `ContextMenuMode` は 5 つ: 通常モード・全面プレビュー（`reading`・選択の要る項目＝コピーだけ）・Vim の INSERT（通常モードと同じ意図と鍵の表示・検索と置換の鍵は出さない）・Vim の NORMAL・VISUAL（3 つの VISUAL）。項目の列は core の `context_menu_items(ContextMenuSituation{mode, selected})` の 1 本、鍵の表示は `context_menu_key`、流す鍵は `context_menu_vim_keys`。クリップボードは開くたびに読まない。
5. 実行: Vim の NORMAL と VISUAL は表の鍵の列を `vim_keys_of_notation`（map の行と同じ読み手を公開した）で鍵にし、map の右辺と同じ `delivered_keys` で engine に流す（`"+` は `step_vim` の直前に `ClipboardPort` から写す・ADR 0051・失敗は知らせ・ADR 0134）。流す前に待ちの状態（回数・オペレータ・1 鍵の引数待ち・`"` のレジスタ・`q` の名前待ち）を `vim_operator_cleared` で捨てる（VISUAL と INSERT の Ctrl-o の印は保つ・ADR 0182 の決定 8・V-1791b の N1・Vim の `:amenu` が先に `<C-C>` を入れるのと同じ・V-1791 の M1）。`.` と録画は Vim で同じ鍵を打ったときと同じ（打った鍵として録画に積まれる。Vim 本体のメニューの鍵は typebuf に nottyped で入って録画されないので、ここは違う）。NORMAL の置換は Ctrl+H と F1 と同じ範囲（`:%s/`）。ほかのモードは `operation_request` を立て、ui の `run_operation` の 1 本（鍵と F1 の一覧と同じ）。
6. 配置は core の `context_menu_layout(ContextMenuRequest)` の 1 本で、描画と当たりが同じ矩形を読む（renderer が描いた配置を覚え、窓は `context_menu_row_at` と `context_menu_covers` で引く）。行 30 DIP・左右の余白 12 DIP・最小の幅 200 DIP・区切り線は 1 DIP で上下 4 DIP の空き・面の上下の内側の空き 4 DIP・名前と鍵の間の空き 24 DIP。幅は描画と同じ書式で測った名前と鍵の最も広い幅から。開く点から右下へ開き、収まらなければ点から左・上へ、どちらにも入らなければ遠い端に寄せる。見た目は `ContextMenuPainter`（地 `panel`・縁 1 DIP の `panel_border`・角丸 10 DIP・選んだ行は `selection` の 6 DIP の角丸を行の左右 4 DIP の内側に・使えない名前と鍵の表示は `muted`・名前は面の行の書式・鍵は面の右端の鍵の書式で右寄せ・影なし）。
7a. F1 の一覧（V-1791 の M2・設計席の決め）: Vim の NORMAL / VISUAL で一覧を開くと、切り取り・コピー・貼り付け・削除・すべて選択（メニューで通常モードの条件を持つ 5 つ・`listed_vim_routed`）の鍵の表示はそのモードの Vim の鍵の列で、列の無い組み合わせ（NORMAL のコピーと切り取り）は一覧に出さない（NORMAL 41 件・VISUAL 43 件）。選ぶとメニューと同じ実行の入口 `run_operation_keys` から Vim の鍵の列を流し、engine を通らずに ClipboardAction / DeleteText / SelectAll を走らせない。面のモードは `PaletteMode{edit, menu}`（Ctrl+P・F1・文字コードと改行の選択の面の 3 つの口が同じ形・編集モードだけを知る口は Vim を INSERT と同じ扱い）。決定 11（undo / redo は Vim の一覧に出さない）との関係: undo / redo は Vim では `u` と `Ctrl-r` に任せて一覧に出さないが、この 5 つは Vim の鍵の列に写せるので出す。検索と置換は今までの一覧の道（`/` と `:%s/` の入力行）のまま。一覧の「削除」は選択が無くても選べる（通常モードの Delete と同じ・右の 1 文字）。
7. 開く・閉じる: 本文の右の押しと離しが操作中の枠の本文の中のとき離しで開く（`OpenContextMenu{x, y, pointed}`）。通常モードで点が選択の外なら開く前にクリックと同じ道（`pointed_caret` を `accept(PointText)` と共用）でキャレットを置き、選択の中と Vim のモードは動かさない。Shift+F10 とメニューキーは `WM_CONTEXTMENU`（lParam が -1）で、キャレットの矩形の左下に開く。開いている間の鍵は上下（使える行を回り込む）・Enter・Esc だけで、ほかの鍵と文字は捨てる（Alt+Space・F10・Alt 単独の窓のメニューのモード `SC_KEYMENU` も捨て、Shift+F10 の F10 の離しの `SC_KEYMENU` も捨てて 1 回目の Esc で閉じる）。マウスは載せた行（`PointContextMenu`）・メニューの上の左の離しで実行・外の押しは閉じるだけ（本文へ渡さない）。焦点を失うと閉じ、クライアントの外（帯の空き・窓の操作）の左と右の押しでも閉じる（右は閉じてから窓のメニューへ）。右の押しと離しが別々の枠のときは開かない（ADR 0056 の決定 9 と同じ考え）。もう 1 つの枠（プレビューの枠を除く）の上の右クリックは、左クリックと同じくその枠へ移ってから開く。`WM_CONTEXTMENU` は自前のメニューを開いたとき（鍵の分）だけ飲み込み、開かなかった分（帯の空きの右クリックの窓のメニュー・面や入力行の間の Shift+F10）は `DefWindowProcW` へ渡す（V-1791 の M3）。本文の右クリックは右の離しを窓が受けて既定の処理へ渡さないので、`WM_CONTEXTMENU` は来ず 2 回開かない。右の押しは捕まえない（窓の外で離した押しは残り得る・害は小さい）。開く・載せる・上下・閉じるは狙いの横位置を保ち（`keeps_wanted_x`）、開くときにキャレットを置く分だけ左クリックと同じく捨てる。ほかの使う人の操作の意図（ホイール・タブ…）は controller の入口の 1 か所 `close_context_menu_before` が写す前に閉じる（使う人の操作でない意図は保つ）。メニューの 5 つの意図は使う人の操作なので `keeps_tab_walk` と `begin_intent` の表には書かず、全面プレビューの間も通す（`passes_full_preview`）。
8. 試験: `nib_tests --context-menu`（core: 項目の順と区切り・使える / 使えないの 9 つの状況・4 つのモードの鍵の表示と流す鍵・寸法と DPI・収め方・当たり。application: 開く・選択の外のキャレット・選択を保つ・選ぶと operation_request が 1 意図・上下と載せ・閉じる意図・入力行の間は開かない・Vim NORMAL の `"+p` と `x` と `ggVG`・VISUAL の `"+y` と `"+d`・INSERT・表の列が全部読める）と `--operations` の表の期待値。`nib_window_tests --context-menu`（画素・ダークとライト）と `--standard-keys`（表の鍵を写さない）。

## 追補（2026-11-17・#1790・下書き: 実装席 T・設計席の受理待ち）: タブの右クリックのメニュー

施主決定 D98 の (2) を、本文の右クリックのメニュー（上の追補 #1051）の部品を広げて実装した。

1. `EditorOperation` の最後に `reveal_in_explorer` `copy_path` `copy_file_name` `close_other_tabs` `close_right_tabs` の 5 値を足す（`UiMessage` に名前と説明の 10 値を操作の群の最後 `operation_open_settings_description` の後ろに（2026-11-19 に main の補完・言語サーバーの問い・設定の面の 8 値の後ろへ移した）・知らせ 3 値 `notice_tab_untitled` `notice_reveal_not_found` `notice_reveal_failed` を `notice_clipboard_unwritten` の後ろに・3 列に 1 行ずつ・最後の値は動かない・読み「えくすぷろーらーでばしょをひらく」「ぱすをこぴー」「ふぁいるめいをこぴー」「ほかのたぶをとじる」「みぎのたぶをとじる」）。鍵は無く両方のモードの F1 の一覧に載り、アクティブなタブに効く。
2. `operation_texts` の行に列 `tab_menu`（`std::optional<ContextMenuSlot>`）を足す。載るのは D98 の 8 つで、群は「エクスプローラーで場所を開く・パスをコピー・ファイル名をコピー｜保存・名前を付けて保存｜タブを閉じる・ほかのタブを閉じる・右のタブを閉じる」。保存・名前を付けて保存・タブを閉じるは既にある行に列を足した（名前は表の名前のまま「タブを閉じる」）。`ContextMenuNeed` にタブの 4 値 `named`（パスがある）・`loaded`（読んである）・`other_tabs`・`right_tabs` を足し、本文の行はタブの値を、タブの行は本文の値（`nothing` を除く）を持たない（`static_assert`）。項目の列は core の `tab_menu_items(TabMenuSituation{named, loaded, others, right})` の 1 本、鍵の表示は `tab_menu_key(operation, EditMode)`（そのモードの `shown_chord` だけ: 通常は Ctrl+S・Ctrl+Shift+S・Ctrl+W、Vim は Ctrl+S・Ctrl+Shift+S・Ctrl+F4）。Vim のモードでも同じ項目・同じ振る舞い（engine に鍵を流さない）。
3. 部品の広げ方: メニューの種類 `ContextMenuKind{body, tab}` を足し、配置 `context_menu_layout` は `ContextMenuRequest.kind` の行と区切り線の並びで置く（`ContextMenuLayout` の行と区切り線は 2 つの種類が入る大きさの配列と `row_count` `separator_count`）。controller の `ContextMenuOpen` と表示値 `ContextMenuView` は `kind` と行の `std::vector` を持つ。寸法・見た目・選び方（上下・載せ・Enter・クリック）・閉じ方（Esc・外の押し・焦点・入口の 1 か所 `close_context_menu_before`）は本文のメニューと同じで、描画は同じ `ContextMenuPainter`。
4. 開く: 帯のタブ（× の上を含む）の上の右の押しと離しが同じタブのとき、離しで `OpenTabMenu{x, y, tab}` を送る（ADR 0056 の決定 9 と同じ `title_bar_released`）。置き場は離した点の横位置と帯のすぐ下（`title_bar().band.bottom`）で、窓の右端と下端に収まらなければ `context_menu_layout` が寄せる。Shift+F10 とメニューキーは今までどおり本文のメニュー（タブのメニューは鍵では開かない）。「＋」「∨」・窓の操作・帯の空きの右クリックは変えない。開く意図は使う人の操作の側（`keeps_tab_walk` と `begin_intent` の表に書かない・全面プレビューの間も通す）。入力行・面・変換の間は開かない。
5. 対象のタブ: controller は開いたときにタブを退避番号（`autosave_ids`）で覚え、帯（退避番号の並び）を写しておく。開いている間の使う人の操作は今までどおり入口で閉じ、合図で帯が変わったとき（読めないタブが外れた など）は意図の出口の `settle_context_menu` が閉じる。
6. 実行（`tab_menu_runner` の表・操作 → タブの帯の位置を取る関数）:
   - エクスプローラーで場所を開く: 新しい port `RevealPort`（`reveal(FilePath)` は頼んですぐ戻る・`collect()` は終わった頼みの結果を返す・ADR 0004 の仕事の種類ごとの port）。adapters の `Win32RevealAdapter` はワーカーの仕事の中で STA を作って `SHParseDisplayName` と `SHOpenFolderAndSelectItems` を呼ぶ（UI スレッドを止めない）。失敗は WorkCompleted の後に 1 行の知らせ（見つからない・ほか）。controller は頼んだ数を数え、頼んでいなければ `collect` を呼ばない。まだ読んでいないタブも読まずにパスで頼む。切り替えない。シェルへは `FilePath` の経路をそのまま渡し、`\\?\` は付けない（シェルの名前の解釈は付けた形を受けない）。経路が既に `\\?\` で始まる・MAX_PATH を超えるときはシェルが受けず `failed` の知らせになる見込み（読んだ限り・実機のシェルでは確かめていない）。
   - パスをコピー・ファイル名をコピー: `clipboard_written`（失敗は知らせ・ADR 0134）。切り替えない。無題のタブでは薄く、F1 の一覧から選んだときは写さずに知らせる（「無題」に当たる題名を写さない）。
   - 保存・名前を付けて保存: 対象へ切り替えてから `operation_request`（ui の `run_operation` の 1 本）。まだ読んでいないタブでは薄い。
   - タブを閉じる: `close_request`（`:tabclose` と同じ・ui が × と同じ閉じる流れ）。
   - ほかのタブを閉じる・右のタブを閉じる: 1 意図だけ立つ頼み `TabSweep{keep, side}`（`EditorDelivery.tab_sweep`）。ui の `close_tabs_beside` が 1 歩ずつ送り、次の一歩は application の純関数 `tab_sweep_step(帯, sweep, アクティブ)` が毎回決める（2026-11-19 のレビューの推奨 2 で順を決め直した）。順は「アクティブでない相手を帯の左から先に名指しの `CloseTab` で閉じる（切り替えない・まだ読んでいないタブは読まずに閉じる）→ 相手がアクティブだけになったら最後に `SwitchTab{keep}` → 閉じる」。残すタブへの切り替えが成り立たなければ（`reach_tab` が `TabReach::reading` で裏で読んでいる・読めずに外れた）、アクティブのタブは閉じずにそこで止める。知らせは controller が出す既存の 1 行（「読み込み中: <名前>」か、読めなかったタブの知らせ）で、新しい文は足さない。未保存のタブは見せて `confirm_discard`（`ask_save` の 1 本）で確かめてから元のアクティブへ戻り、取消・保存の失敗で止める（残りは閉じず、確かめたタブを見せたまま止まる・× の `close_tab` と同じ）。履歴と session は 1 つずつ閉じる今の道のまま（1 本閉じるたびに `history.v1` を「読む → 足す → 書く」・× を N 回押すのと同じ。D ドライブの profile では 1 回 30〜40 ms なので、10 本で数百 ms 窓が止まりうる）。F1 の一覧の 2 つはアクティブなタブを残す同じ `close_tabs_beside`。
7. 試験: `nib_tests --context-menu` の続き `verify_tab_menu_contracts`（core: 項目の順と区切り・使える / 使えないの 5 つの様子・鍵の表示・寸法と当たり。application: `swept_tab` と `tab_sweep_step`（アクティブでない相手が先・アクティブは最後）。controller: 開く・切り替えずに写す・保存は切り替えてから・閉じる 3 つの頼み・まだ読んでいないタブを読まない・port の失敗の知らせと collect の回数・閉じる意図・一歩の列を流して脇のまだ読んでいないタブを読まないこと・残すタブを裏で読む間はアクティブを閉じずに止まること）。`verify_quiet_paths` に `RevealPort` を足した（起動・開く・切り替え・保存・打鍵の道で 0 回）。`nib_window_tests --context-menu` にタブのメニューの画素（8 行・2 本目の区切り線・薄い行）と、右の押しの覚え `tab_right_press_kept`（面とメニューが取った押しは覚えを消し、窓の外で離した古いタブの押しで開かない・レビューの推奨 1）。
8. 操作の数（2026-11-19・main への追いつき）: `OperationTexts.cpp` の `operation_count` は、網羅の switch `is_operation` で値を数える形をやめ、最後の値の名指し `std::to_underlying(EditorOperation::close_right_tabs) + 1U` にした（`UiMessage` の `ui_message_count` と同じ形）。main の 4 つとこの追補の 5 つで 55 値になり、switch が関数の長さの上限（60 行）を超えたため。守りは弱めない: 名指しが最後の列挙子か・`operation_texts` と `operation_readings` の行の数と順は `eng/conformance.py` の CNF-016（`enum_table_checks`・規則の `enumTables` に `UiMessage` と並べた 1 本の照合）が確かめ、C++ の `static_assert`（大きさと順）はそのまま残す。値を最後に足したら名指しも移す。
   同じ commit で、`TabKeyTable.cpp` の `tab_command_of`（操作 → 帯の操作）も網羅の switch から 4 行の表（`tab_commands`）にした（関数の長さの上限のため・CPP-012 の形）。表に無い操作は「帯の操作でない」（`std::nullopt`）と決めるので、`EditorOperation` に値を足してもここはコンパイルで落ちなくなった（CPP-002 の網羅の守りがこの関数から外れた）。代わりの守り: 帯の操作は新しいタブ・最近使った順の 2 つ・タブを閉じるの 4 つに閉じていて、足した操作が帯の操作かは `operation_bindings` の鍵と `tab_command_for` の試験（`nib_tests --tabs`）で決まる。足した値が表と文に行を持つかは上の CNF-016 と `static_assert` が守る。
9. 限界（施主に確かめる・直さない）: エクスプローラーで場所を開くは共用のワーカー 1 本（ADR 0004 / 0062）で走る。届かないネットワークの経路（`\\server\share\…`）では `SHParseDisplayName` の名前の解決が OS の待ちの時間だけ戻らないことがあり、その間は同じワーカーの自動退避・裏の読み・フォルダの一覧が待つ。フォルダの一覧と同じ形で新しい種類の害ではないが、使う人が 1 回押しただけで退避が止まりうる（実機では確かめていない）。

## 追補（2026-11-22・#1942・LSP 段 S8）: 操作「言語サーバーの記録を開く」と `:LspLog`

1. `EditorOperation` の最後に `open_language_server_log` を足す（`UiMessage` は名前と説明の 2 値を操作の群の最後 `operation_close_right_tabs_description` の後ろに・3 列に 1 行ずつ（操作の文は enum の頭に表の順で並ぶ決まりを `nib_tests` の UiTexts の検査が守る）・知らせ 2 値は 3 列の末尾に・読み「げんごさーばーのきろくをひらく」）。鍵は無く両方のモードの F1 の一覧に載る。ui は `runner_of` の表に 1 行と `run_open_language_server_log`（意図 `OpenLanguageServerLog` を送るだけ）。Ex の `:LspLog` も controller の同じ 1 本（`open_language_server_log`）を通る。中身は ADR 0160 の同じ日の追補。

## 追補（2026-12-25・#2476）: 行のモードに `vim_windows` を足す

決定 3 のモードに「Vim のモードで、重なる鍵を Windows に合わせると答えたときだけ」の `vim_windows` を足し、7 行を同じ操作の Vim の行より前に置いた。鍵を引く関数は答えを引数に取る。正本は [ADR 0210](0210-overlapping-vim-keys-follow-one-answer-through-the-key-table.md)。

## 追補（2026-12-27・#2507）: INSERT だけの行と、キーか一覧かの出どころ

行のモードに `vim_windows_insert`（ADR 0210 の 2026-12-27 の追補）を足した。`EditorWindow::press_key` が操作の表を引いて当たったキー（`takes_operation_key` が受けた物）は `EditorWindow::run_operation_key` を通る。Emmet の展開だけ意図に出どころ `OperationOrigin::key` を添え（録画中の断り方が一覧と違う・ADR 0201 の 2026-12-27 の追補 4）、ほかは一覧と同じ `run_operation` の 1 本に渡す。別の関数が受けるキーは `run_operation_key` を通らず、`run_operation` を直に呼ぶ: F1 / F5 / F11（`press_function_key`）・モードの切り替え（`press_mode_key`）・Ctrl+A / C / X / V（`press_control_key`）・通常モードの Delete（`press_plain_key`）・Ctrl+P の面の Ctrl+Shift+P（`press_command_control_p`）。どれも Emmet の展開ではないので、出どころは要らない。
