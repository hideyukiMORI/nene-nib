# ADR 0209 — 閉じタグの自動挿入は core の純関数 1 本で決め、打った字の入口 1 本から呼び、Vim では入った字として録る

- 状態: 提案（下書き・設計の下書きの席・2026-12-19。決定 4・5・6・7 の一部は hide の答えの前で、採用案の §7 の問いの答えで書き直す。受理は段 2 の PR のレビューの後）
- 日付: 2026-12-19
- Issue: #2128・関係 #2147（入力支援どうしの取り合い）・#2171（対のタグの同時の改名）・#2138 / #2321（Emmet）
- 前提: ADR 0030（`.` は鍵の再生）/ 0050（レジスタの書き手）/ 0052（`Edit.restore`）/ 0139・0140（巨大な行）/ 0181（`VimStep.change`）/ 0190 の 2026-11-23 の追補（打った字の入口 `typed_for_language`）/ 0201 の段 2b・2c の追補（Emmet の Tab の判定・字句の場所）
- 施主決定: D180（2026-12-19・PR #2399 で仕様へ）・D133 の (4)・D177・D110・D82
- 規則: ARC-001 / ARC-003 / ARC-010 / ARC-012、CPP-002 / CPP-005 / CPP-011、CNF-016
- 採用案: [docs/design/2026-12-19-closing-tag.md](../design/2026-12-19-closing-tag.md)

## 文脈

hide の依頼（2026-12-03・#2128）: HTML / XML で開きタグを打ち終えたとき、閉じタグを自動で入れたい。形は D180 で決まった
（`>` の瞬間に入れる・`</` で名前を補う・HTML・XML・PHP の HTML の部分・空要素と自己終了とコメントと文字列の中は入れない・
既定オンで `features=` の名前で切れる・Vim の INSERT でも使う人が打った鍵だけ・1 回目の undo で閉じタグだけ消える）。
残っていたのは、Vim の `.` と録画への載せ方（#2147 の D）・`>` と `/` を誰が取るか（#2147 の B のこの 2 行）・Vim の undo の
単位・細かい場面・切り替えの名前で、採用案が案とおすすめを出した。

## 決定

1. **判定は core の純関数 1 本。** `core::closing_tag_for(ClosingTagRequest) -> std::optional<ClosingTagInsert>`。入力は打った字
   （`>` か `/`）・キャレットの手前の窓（行の頭に揃える・`>` は最大 4,096 バイト・`</` は最大 64 KiB の
   `closing_tag_scan_limit`・`whole_code_points` で字を割らない）・窓の頭の字句の状態・キャレットの後ろの数バイト・形（HTML か
   XML）。出力は入れる字と、入れた後のキャレットの位置。時刻・OS・スレッド・ロケールに触れない。入れないときは値なし
   （失敗ではない）。
2. **Emmet と同じ読みを使う。** 「最後のタグの頭」と「開きタグの中か（引用符を数える）」は `EmmetTab.cpp` から core の共用の
   読み（`MarkupTagScan`）へ移し、Emmet の Tab と閉じタグの両方が呼ぶ。字句の場所（コメント・`<script>` `<style>` の中身と
   CDATA・PHP のコード）は `EmmetTabPlace` / `emmet_tab_place` を共用の名前に改めて両方が読む。空要素は HTML Living Standard の
   13 個の表を core に 1 つ。同じ判定を 2 つ作らない（ARC-001）。
3. **入口は打った字の入口 1 本。** 通常モードの `insert_text` と Vim の `typed_vim_character` が呼ぶ `typed_for_language` の頭に
   閉じタグの段を置き、今の「言語サーバーが起きているか」の見張りはその後ろへ移す（入口の名前は実装で中身に合わせて改める）。
   見るのは、入った字がちょうど `>` か `/` の 1 字のときだけ。IME で確定した字の列・貼り付け・再生（`.` `@`）・`:normal!`・
   `map` の右辺は通らない。Vim の側は `typed_watch_` を立てる条件に「閉じタグの言語でスイッチがオン」を足す。`</` を補った
   打鍵の `/` では言語サーバーの補完の面を開かない。
4. **通常モードの undo。** 閉じタグは `replace(キャレット, 字, EditBoundary::separate)` の 1 回で入れ、キャレットを閉じタグの前
   （`</` の補いは後ろ）に置く。Ctrl+Z の 1 回目で閉じタグだけ消える（D180 の 5）。
5. **Vim の INSERT は鍵の列として engine に流す（採用案の案 A・hide の答えの前）。** 閉じタグを engine の外で書かず、
   `<C-g>u` ＋ 閉じタグの字 ＋ `<C-g>U<Left>` を閉じタグの字の数 ＋ `<C-g>u` の列を、出どころ typed でない鍵として流す
   （閉じタグの中の `/` `>` で判定が再び走らない）。`.` の記録には engine の道でそのまま入り、録画には D110 と同じ書き手
   `vim_macro_typed` で同じ列を足す。再生の中では判定を走らせない（D180 の 4）が、録った字が同じ本文を作る。engine に
   `<C-g>U` の後の同じ行の `<Left>` `<Right>`（INSERT を切らない）を足す（本物の Vim の `i_CTRL-G_U`・oracle で測る）。
6. **Vim の undo の単位（採用案の案 U1・hide の答えの前）。** 閉じタグの前と後ろの `<C-g>u` で単位を切り、「打った開きタグ」
   「閉じタグ」「その後に打った字」を別の単位にする（通常モードと同じ数え方）。本物の Vim（1 回の INSERT が 1 単位）と `u` の
   回数が食い違う所は採用案の §4.3 の表。
7. **切り替えは `features=closetag` の 1 つ（既定オン・hide の答えの前）。** `EditorFeature` に 1 値・`feature_costs` は `listed`・
   設定の面は編集の節の Emmet の行の後ろ・`:set closetag`。名前の無い古い設定ファイルは表の既定（オン）で読み、切ったとき
   だけ `no_closetag` を書く（設定の版を上げない・D91）。対象の言語は HTML・XML・PHP の 3 つの表 1 つ（Markdown はオフ）。
8. **巨大な行では入れない。** 字句器を通さない行なので場所を見分けられない（Emmet の Tab と同じ）。
9. **`>` と `/` の順（#2147 の B のこの 2 行）。** 字を本文に入れた**後**に、閉じタグ → 言語サーバーの順。面・入力行・IME の
   変換中は字が本文に来ないので関わらない。Vim の INSERT では面の確定・穴埋め・自分のスニペット・Emmet の `,`・`map` の
   表・engine の後に閉じタグ。`inoremap >` を書いた人は `map` が勝つ。#2147 の B の純関数 1 本ができたら、この 2 行をそこへ移す。

## 強制

- 網羅: 形（HTML / XML）と場所の enum は `switch` を通る（`default` なし・CPP-002）。言語 → 形は表 1 つ。
- 契約: 新しい scope（`--closing-tag` などの名前は段 2 で決める）に、採用案 §2 の表の全部の行・空要素の 13 個と大文字・
  引用符の中・名前の字（`a:b` `Foo.Bar`）・`</` の積み下ろし・窓の上限の前後・巨大な行。controller の通常モード（undo 1 回・
  切ったときに 1 バイトも変わらない・IME の確定・面と `/`・穴埋めの中）と Vim の INSERT（`.`・`@a`・`:normal!`・`u`・
  `inoremap >`）。engine の `<C-g>U` は oracle の fixture。Emmet の `--emmet` は共用の読みに移した後も期待を変えない。
- 文: `features=closetag` の名前と説明は `UiMessage` の 3 列（CNF-016）。

## 結果

- HTML・XML・PHP の文書で、`<div>` と打つと `</div>` が入り、`</` と打つと閉じていないタグの名前が補われる。Vim の `.` と
  マクロでも同じ本文が出る（決定 5 のとき）。
- 限界: HTML の「閉じタグを省ける要素」（`<li>` `<p>` の暗黙の閉じ）は `</` の補いで数えない。`</` の補いは手前 64 KiB の
  中だけ。テキストの中の `a <b` の `<` はタグの頭と読む（Emmet と同じ）。対のタグの同時の改名（#2171）・JSX / TSX / Vue /
  Svelte は別の段。録ったマクロのレジスタの中身に `<C-g>U<Left>` の列が見える（決定 5 のとき）。
- ほかのエディタの振る舞いの出どころと未確認の所は採用案の §6。

## 追補（2026-12-20・段 1・#2414）— engine の `<C-g>U`

決定 5 の鍵の列が要る engine の `<C-g>U`（Vim の `i_CTRL-G_U`）を作った。閉じタグはまだ知らない。

1. **印は状態に 1 つ。** `<C-g>U` は `VimState.arrow_keeps_insert` を立てる（Vim の `dont_sync_undo` の MAYBE）。印はどの
   鍵の後も 1 鍵で消える（`arrow_keep_settled` の 1 か所・`vim_step` と回数の流し直しが通す）。`input_discarded` と
   `vim_resting_from` は持ち越さない。
2. **INSERT を切らない移動の判定は `arrow_kept` の 1 本。** 印の直後の `<Left>` `<Right>` で、同じ行の中で動くときだけ
   （Vim の `ins_left` の `oneleft` が OK・`ins_right` の `gchar_cursor` が NUL でない枝）。行の端（ビープ）と `whichwrap`
   で行をまたぐ矢印は今のまま INSERT を切る（Vim の `start_arrow`）。始めの位置（Insstart）の印は立てない
   （`insert_started`・`<C-w>` `<C-u>` が戻れる左端が動かない）。
3. **undo は効果の値で伝える。** `VimMoveTo.undo`（`VimMoveUndo::sealed` か `kept`）を足し、controller の
   `perform(VimMoveTo)` は INSERT の中で `sealed` のときだけ単位を切る。`kept` を返すのは `insert_kept_move` だけ。
   移動の後の打鍵は INSERT の単位の外（入れた本文の前後の元の本文）に入り得るので、INSERT の打鍵（absorb）を積む前に
   `EditHistory::bridged` が間の元の本文を両側に付けて `absorbed` の枝へ届かせる（`u` 1 回で INSERT ごと戻る・
   fixture `insert-ctrl-g-big-u-right-then-undo` `insert-ctrl-g-big-u-left-past-the-start-then-undo`）。本文とマークに
   写すのは元の編集で、延ばすのは積む値だけ。
4. **記録は Vim の redo と同じ 3 つ。** `.` の記録と回数の鍵の列に `<C-g>` `U` と矢印を足す（Vim の
   `start_arrow_with_change`）。前の矢印で区切った後なら記録を変えない（次の打鍵が `i` から取り直す）。回数の流し直しは
   待ちの後の `U` を打った鍵と同じ `insert_control_g_step` に通し、移動をキャレットへ写す。置き換えの終わりは流し直しの
   キャレットではなく「元の本文の尾」の始まり（`untouched_tail`）から決める（`<C-g>U<Right>` で尾の中へ入り、
   `<C-g>U<Left>` で入れた字の手前へ戻るため）。矢印の無い列では尾はキャレットと同じ所で、今までと同じ置き換えになる。
5. **実測は採用案の想定どおり。** 本物の Vim 9.1 で、`<C-g>U<Left>` は `.` の記録に入り（`.` が閉じタグの列ごと同じ本文を
   作る）、回数の反復も切らない。undo の単位を切らない事は Vim のヘルプ（`:help i_CTRL-G_U`）と Vim の `ins_left` の
   読みに依り（`:normal!` の oracle は 1 本の中を区切らない）、Nib の側は `u` で INSERT ごと戻る fixture と、`<C-g>u` を
   続けた形で縛る。fixture は `insert-ctrl-g-big-u-` の 22 件（マクロの 1 件を含む）。

限界: 矩形の INSERT（`<C-v>I`）の中の `<C-g>U` の移動は、矩形の覚えを動かさない形で扱い、fixture で測っていない。
前の矢印で区切った後の `<C-g>U<Left>` の後にすぐ Esc したときの Vim の redo（区切りの Esc の後ろに `<C-g>U<Left>` が
付く）は写さない。`:normal!` の oracle は 1 本の中の undo を区切らないので、`u` の fixture は変更が 1 つの鍵列だけで書いた。
