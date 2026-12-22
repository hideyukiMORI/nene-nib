# ADR 0209 — 閉じタグの自動挿入は core の純関数 1 本で決め、打った字の入口 1 本から呼び、Vim では入った字として録る

- 状態: 受理（2026-12-20・段 2 の PR・#2413。決定 5・6・7 と問い 3 は hide の答え D181 のとおりで、下書きの「hide の答えの前」を外した）
- 日付: 2026-12-19
- Issue: #2128・関係 #2147（入力支援どうしの取り合い）・#2171（対のタグの同時の改名）・#2138 / #2321（Emmet）
- 前提: ADR 0030（`.` は鍵の再生）/ 0050（レジスタの書き手）/ 0052（`Edit.restore`）/ 0139・0140（巨大な行）/ 0181（`VimStep.change`）/ 0190 の 2026-11-23 の追補（打った字の入口 `typed_for_language`）/ 0201 の段 2b・2c の追補（Emmet の Tab の判定・字句の場所）
- 施主決定: D180（2026-12-19・PR #2399 で仕様へ）・D181（2026-12-20・残りの 4 点）・D133 の (4)・D177・D110・D82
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
5. **Vim の INSERT は鍵の列として engine に流す（採用案の案 A・D181 の (1)）。** 閉じタグを engine の外で書かず、
   `<C-g>u` ＋ 閉じタグの字 ＋ `<C-g>U<Left>` を閉じタグの字の数 ＋ `<C-g>u` の列を、出どころ typed でない鍵として流す
   （閉じタグの中の `/` `>` で判定が再び走らない）。`.` の記録には engine の道でそのまま入り、録画には D110 と同じ書き手
   `vim_macro_typed` で同じ列を足す。再生の中では判定を走らせない（D180 の 4）が、録った字が同じ本文を作る。engine に
   `<C-g>U` の後の同じ行の `<Left>` `<Right>`（INSERT を切らない）を足す（本物の Vim の `i_CTRL-G_U`・oracle で測る）。
6. **Vim の undo の単位（採用案の案 U1・D181 の (2)）。** 閉じタグの前と後ろの `<C-g>u` で単位を切り、「打った開きタグ」
   「閉じタグ」「その後に打った字」を別の単位にする（通常モードと同じ数え方）。本物の Vim（1 回の INSERT が 1 単位）と `u` の
   回数が食い違う所は採用案の §4.3 の表。
7. **切り替えは `features=closetag` の 1 つ（既定オン・D181 の (4)）。** `EditorFeature` に 1 値・`feature_costs` は `listed`・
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

## 追補（2026-12-20・段 2・#2413）: core の判定と共用の読み

使う人に見える物は変えない段（application は名前の付け替えだけ）。

1. **判定**: `core::closing_tag_for(ClosingTagRequest) -> std::optional<ClosingTagInsert>`（`src/core/ClosingTag.*`）。
   `ClosingTagRequest` は `before`（窓の頭からキャレットまで・最後の字が打った字）・`begin`（窓の頭の字句の状態・値なしは
   巨大な行などで入れない）・`after`（キャレットの後ろ・最大 `closing_tag_after_limit` = 256 バイト）・`language`。
   打った字は `before` の最後の字で読む（2 つ目の欄を持たない）。答えは閉じた和型 `ClosingTagInsert`
   = `std::variant<ClosingTagClose, ClosingTagName>`。`ClosingTagClose`（`>` の答え・`</div>`）はキャレットを入れた字の頭に、
   `ClosingTagName`（`</` の答え・`div>`・後ろが `>` なら `div`）は入れた字の終わりに置く。
2. **言語 → 形の表**は `closing_tag_syntax(Language)` の 1 つ（HTML・PHP → html・XML → xml）。形の型は Emmet の `EmmetSyntax`
   をそのまま使う（同じ 2 値の enum を作らない）。Emmet の言語の表（Markdown を含む・application）とは対象が違うので別の表。
3. **窓**: 上限は `closing_tag_open_limit`（4,096）と `closing_tag_scan_limit`（64 KiB）の定数、行の頭への揃え方は
   `closing_tag_window_head(read, line_head)` の純関数（改行が無ければ値なしで、呼び出し元はキャレットの行の頭から読む）。
   切り出し（`text_range`・`whole_code_points`・巨大な行の断り）は段 3 の controller。
4. **共用の読み**（`src/core/MarkupTagScan.*`）: Emmet の `EmmetTab.cpp` の `last_tag_head` と `inside_open_tag` を
   `markup_last_tag_head` と `markup_open_tag`（答え `MarkupOpenTag{head, quoted}`）へ移し、引用符を数えて `>` を探す 1 歩を
   `markup_tag_end` にした。Emmet は `markup_open_tag(text).has_value()`、閉じタグの `>` は「値があり引用符の外」、`</` の積み
   下ろしは `markup_tag_end` で開きタグの終わりを読む。名前の字は `markup_name_end`（HTML は空白・`/`・`>` まで、XML は英数字・
   `_` `:` `-` `.`・0x80 以上）、名前の比べは `markup_same_name`（HTML だけ大小を畳む）。
5. **字句の場所**: `EmmetTabPlace` を `MarkupPlace`（`MarkupPlace.hpp`）に、`EditorController::emmet_tab_place` を
   `markup_place` に改めた。字句器の状態 → 場所の写し（application の `lexed_place`）は core の `markup_place_of` へ移し、
   行をまたぐ窓を通す `markup_place(language, begin, text)` を足した（Emmet は今までどおり行の頭からキャレットまでを渡す）。
   Emmet の試験（`--emmet`）は期待を変えずに通る（型の名前の 2 行だけを書き換えた）。数える覚え `emmet_place_lexes_` の名前は
   段 3 で閉じタグも数えるときに改める。
6. **空要素の表**は `markup_void_element` の 13 個の 1 つ（HTML Living Standard の 13.1.2・`constexpr`・名前順の
   `static_assert`）。Emmet の出力の空要素（`EmmetSnippets.cpp` の `br` → `br/` など）は上流の emmet 2.4.11 の snippet の
   データを写した物で、出力の形を決める表なので寄せない（寄せると Emmet の出力が上流と変わる）。`HtmlToMarkdown.cpp` の
   `void_other` は Markdown への写し方の分類（古い `param` を含む）で、これも別の役の表として残す。
7. **`</` の積み下ろし**は字句器の色の区間を使わず、窓を頭から 1 度読む（PHP の `?>` の外の HTML は字句器が区間を作らない
   ため）。窓の頭の字句の状態から、コメント・`<script>` `<style>` の中身・CDATA・PHP のコードの途中で始まる窓はその終わりまで
   飛ばす。数えない物は空要素・自己終了・コメント・CDATA（XML）・宣言 `<!`・処理命令と PHP の `<?` 〜 `?>`・引用符の中・
   `<script>` `<style>` の中身。閉じタグは同じ名前のいちばん内側とその内側を降ろす（無ければ何もしない）。補う場所の断りは
   コメントと PHP のコードと XML の CDATA の中（HTML の `<script>` `<style>` の中身はその名前だけが積まれているので補う）。

追加の限界: タグの頭は Emmet と同じ読み（`<` の後ろに ASCII の英字）なので、XML の `_` `:` 0x80 以上で始まる名前は閉じ
ない。PHP の HTML の部分のコメント（`<!-- <div` の `>`）は字句器が区間を作らないので入れてしまう（Emmet の Tab と同じ）。
`</` の積み下ろしは PHP の文字列の中の `?>` をコードの終わりと読む。

## 追補（2026-12-20・段 3・#2419）: 通常モードの閉じタグと `features=closetag`

使う人に見える最初の段。Vim の INSERT は段 4 で、この段では本文も字句器の回数も変わらない（`--closing-tag` が縛る）。

1. **入口は `typed_character` の 1 本**（`typed_for_language` を改名）。頭に閉じタグの段 `completed_closing_tag` を置き、呼ぶ側
   （`insert_text`）に在った「言語サーバーが起きているか」（`awake`）の見張りをその後ろへ移した。`</` の名前を補ったら真を返し、
   その打鍵の `/` は言語サーバーへ渡さない（`<` で待っていた補完の面は出口の今の決まりで閉じる）。補わなかった `/` と、閉じタグを
   入れた `>` は今までどおり言語サーバーへ渡る。
2. **断りの順**（安い順・前で断れば後ろは走らない）: 打った字がちょうど `>` か `/` の 1 字 → 通常モード → IME の確定でない
   （`typed_by_ime_`）→ 対象の言語 → スイッチ `closetag` → キャレットの行が巨大でない → 手前の字だけで決まる断り →（ここから
   字句器）窓の頭の字句の状態 → `closing_tag_for`。
3. **手前の字だけで決まる断りも core に置く**: `closing_tag_possible(before)`（`</` で終わるか、開きタグの中の `>` で終わるか。
   `after_open` が最初に見る安い条件（引用符の中の `>`・閉じタグの頭 `</name>`・自己終了 `/>`）も同じ補助 `closable_open_tag` で
   見る・設計席のレビューの 3）。偽なら
   `closing_tag_for` は必ず値なしで、PHP の `->` や文章の `>` `/` で窓の頭の字句の状態を遡らない（最大 200 行）ために、状態を
   求める前に問う。決めるのは `closing_tag_for` の 1 本のまま。
4. **窓の切り出し**は `EditorControllerClosingTag.cpp` の `tag_window`。`>` は `closing_tag_open_limit`、`/` は打った字の手前の
   1 バイトが `<` のときだけ（違えば窓を写さずに断る・URL の `//` など）`closing_tag_scan_limit` の手前を読み、頭は
   `closing_tag_window_head` で行の頭に揃え、行の頭が無ければキャレットの行の頭から読む。窓の頭の行が巨大なら頭を次の行の頭へ進める
   （キャレットの行は巨大でないので、進めるのはその行まで・設計席のレビューの 1）。頭は必ず行の頭なので字の途中から始まらず、後ろ（`closing_tag_after_limit`）は `whole_code_points` で切る。窓の頭の行の
   状態は `line_lex_begin` の 1 本で、言語は文書の言語（`:syntax off` でも閉じタグは入る）。キャレットの行が巨大なら窓も切らずに
   断る（core に値なしの `begin` を渡したときと同じ答え・行の頭からの写しを避ける）。
5. **書き込みと undo**は決定 4 のとおり `replace(…, EditBoundary::separate)` の 1 回。穴埋めの場所の中では場所の中の編集と数えられ、
   穴埋めは続く。
6. **切り替え**は `EditorFeature::close_tag`（`closetag`・既定オン・`listed`）。設定の面は編集の節の Emmet の 5 行の後ろ。名前の無い
   設定ファイルはオンで読み、切ったときだけ `no_closetag` を書く（`settings.v8` の鍵の集合は変えない）。
7. **数える覚え**は Emmet と共用の `markup_place_lexes_`（`emmet_place_lexes_` を改名）。
8. **試験**: `nib_tests --closing-tag` に `ClosingTagOrdinaryTests.cpp`（採用案 §2 の表の 28 行を 1 字を打つ道で・表の外の行・
   undo と redo・スイッチのオフ・IME の確定と複数の字と貼り付け・選択の置き換え・字句器の回数・巨大な行・64 KiB の内と外・
   `:syntax off`・2 枠・穴埋め・Vim のモード・言語サーバーの面との順）、`nib_adapter_tests` に `no_closetag` の往復。

追加の限界（採用案 §9 にも同じ言葉で書いた）:
- 窓の頭の行が巨大なら、その行を飛ばした次の行の頭から読む。巨大な行の中の開きタグ（1 行に詰めた minified HTML の `<html>` など）は
  数えず、巨大な行の後ろの行は構文の色と同じくテキストの状態から始まると読む。
- 窓の頭の字句の状態は構文の色と同じ 200 行の遡りで決めるので、200 行より長い `<script>` やコメントの途中から始まる窓は読み違えうる。
- 4 KiB を超え巨大の手前（16,384 字以下）の行では、窓の中に行の頭が無いので、`>` と `</` を打つたびにキャレットの行をその頭から写す
  （最大で巨大の手前の 1 行・断りの `closing_tag_possible` もその写しの上で問う）。

## 追補（2026-12-22・段 4・#2429）: Vim の INSERT の閉じタグ

決定 5 と 6（D181 の 1 と 2）を Vim の INSERT に入れた段。判定・窓・断りの順は段 3 と同じ 1 本（`completed_closing_tag` →
`closing_tag_at_caret` → `closing_tag_for`）で、違うのは答えを本文に入れる所だけ。

1. **見張りの条件**: `accept(VimKeyPress)` の入口と `typed_vim_key_with_language` の `typed_watch_` に「閉じタグが働き得る文書」
   （`closing_tag_watched`・言語が HTML・PHP・XML でスイッチ `closetag` がオン・表の比べ 2 つで、窓も字句器も読まない）を足した。
   入口は増やさない（`typed_watch_` → `watched_vim_key` → `typed_vim_character` → `typed_character` の 1 本）。
2. **ほかの鍵で余計に働かない**: `typed_vim_character(language, closing)` は、言語サーバーが running でなく粒もオフのとき、字が
   `>` か `/` でなければ本文を読まずに終わる（採用案 §5 の速さ・`text_range` の前に断る）。閉じタグだけで見張る文書の打鍵で
   足したのは、鍵ごとの `watched_vim_key`（字とキャレットの覚え）と字の比べ 1 つ。字句器を通すのは段 3 と同じく `>` と `</` の
   打鍵で安い断りを通った 1 回だけ（`--closing-tag` が数える）。
3. **鍵の列は core の純関数** `closing_tag_vim_keys(ClosingTagInsert)`（`ClosingTagVimKeys.cpp`）。`<C-g>u`・入れる字・`>` の閉じタグなら
   入れた字の Vim の 1 文字（`vim_character_end`・結合文字を割らない）ごとに `<C-g>U<Left>`・`<C-g>u`。`</` の名前は戻らない。
4. **流し方**: `vim_closing_tag` が出どころ `mapped` で `deliver_vim_key` へ 1 鍵ずつ流す（`map` の表を引き直さず、`watched_vim_key`
   にも掛からないので閉じタグの中の `/` `>` で判定は再び走らない）。録画中で再生の中でなければ、流した後に同じ列を
   `vim_macro_typed` で足す（engine は mapped の鍵を録らないので 2 重にならない）。`.` の記録には engine の道（`<C-g>u` は記録に
   入らず、`<C-g>U<Left>` は段 1 の `insert_kept_move` が入れる）でそのまま入る。
5. **矩形の INSERT では入れない**: `completed_closing_tag` のモードの断り（`closing_mode`）の 1 か所で、Vim は INSERT で
   `block_insert` が無いときだけ（`<C-v>…I` `A` の字は Esc でほかの行へ写る・Emmet の `Ctrl+Y ,` と自分のスニペットと同じ断り）。
   `>` を含む複数鍵の `imap` の左辺の待ち（`inoremap >> X`）に入った `>` も、待ちが切れて字として流れても入らない（限界）。
6. **通らない道**: 再生（`.` `@a`）・`:normal!`（`press_vim_keys`）・Vim の IME の確定（`type_as_vim_keys`）・`map` の右辺・fixture の
   再生の口（`press_vim_key`）は `typed_watch_` を立てないので、oracle の fixture と fuzz の本文は変わらない。
7. **試験**: `nib_tests --closing-tag` に `ClosingTagVimTests.cpp`（鍵の列の形と結合文字・`>` と `</` と後ろの `>`・キャレットの後ろの字・
   空要素と引用符・切ったスイッチと Markdown・`u` の 3 単位と `<C-r>`・`.` とスイッチを切った後の `.`・録画の中身と `@a` とスイッチを
   切った後の `@a`・切って録ったマクロ・`5@a`・`qA` の追記・`:normal!` の口（`press_vim_keys`・Nib の Ex に `:normal` は無い）・`inoremap >`・Vim の IME の確定・
   `<C-r>` の名前と `<C-o>` の `>>`・矩形の INSERT・戻し切った後の未保存の印・穴埋めの中・開いていた自動の面・字句器の回数・言語サーバーとの順）。
   限界: 回数つきの INSERT と回数つきの `.` は入れ子や崩れた形になる（`3i<li><Esc>` は `<li><li><li></li></li></li>`・`o<li><Esc>3.` は
   `<li>` `<li>` `<li></li></li></li>` の 3 行）。案 A の帰結で、同じ鍵の列を本物の Vim 9.1 に流した結果と同じなので受け、試験で今の形を
   縛った（形は hide の試用で聞く）。Nib の INSERT の `<C-v>` は貼り付けで字を待たないので、`<C-v>>` の `>` でも閉じタグが入る。
