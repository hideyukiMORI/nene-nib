# ADR 0165 — commentary・surround・autopairs は engine の操作で、囲みと記号の表は core の 1 つずつ

- 状態: 受理（施主決定 D67・FR-024・2026-10-28。実装は 3 席（commentary → surround → autopairs）・受理は D41 の形）
- 日付: 2026-10-28
- Issue: #1000（commentary）・#1001（surround）・#1004（autopairs）・計画 `docs/plans/2026-10-28-editing-features-roadmap.md` §1 の 2・3・6
- 規則: FR-024、ARC-001 / ARC-003 / ARC-004、CPP-002 / CPP-005 / CPP-011 / CPP-012、QLT-014、ADR 0012（oracle・本機能は oracle 不能）/ 0015（オペレータとレジスタ）/ 0030（`.`）/ 0031（テキストオブジェクトの範囲関数）/ 0033（VISUAL の `.`）/ 0052（undo のキャレット）/ 0154（言語の表）/ 0156（構文の区間）

## 文脈

vim-commentary（`gc`）・vim-surround（`ys` `ds` `cs`）・autopairs は Vim / Neovim で最も使われる編集の plugin で、どれも「範囲（移動かテキストオブジェクト）に対する 1 回の編集」として Nib の engine の形（オペレータ → 範囲関数 → `Edit` 1 つ・`.` の記録・undo 1 単位・ADR 0015 / 0030 / 0031）に載る。本物の Vim に無いので oracle の fixture は作れず（ADR 0012 の外）、契約と性質の試験で守る。D67 の速さの条件: engine の中で完結・範囲の行数に比例・使っていないときの打鍵の道に分岐を足さない。

## 決定

### commentary（#1000）

1. **鍵。** NORMAL の `gc{motion}`（オペレータ・`VimOperator::comment`）・`gcc`（行・回数は行数）・`gcgc` / `gcu`（周りのコメントの行の塊）・VISUAL（3 種）の `gc`（行単位に効く・矩形も行）。`g` の接頭辞の表（`VimPrefix::g`）に `c` を足す。`.` で繰り返す（記録は既存の鍵の列）。undo 1 単位・レジスタは書かない（ADR 0015 の決定 9〜11 と同じ）。
2. **記号の表は core の 1 つ。** `comment_tokens(Language) -> CommentTokens{std::string_view line; std::string_view block_open; std::string_view block_close;}`（`constexpr` の表・`Language` の宣言の順・`LanguageTable` の隣の 1 ファイル）。行コメントの無い言語（HTML / XML / CSS / Markdown / JSON（無し）/ plain）は行の先頭に `block_open` 行末に `block_close`。JSON と plain は「記号が無い」（`std::nullopt`・ビープ）。
3. **付けるか外すかは範囲の全行で決める（vim-commentary と同じ）。** 範囲の空行でない全行が記号で始まっていれば外し、そうでなければ付ける。付けるときは範囲の最小の字下げの位置に `記号 + 空白`（空行は触らない）。外すときは記号と直後の空白 1 つを消す。CRLF は保つ。
4. **範囲は 1 回の `Edit`。** 行ごとの挿入・削除を `VimInsertBlock` と同じく 1 つの束にして controller が 1 単位で写す（矩形の `~` と同じ形・#981）。キャレットは範囲の先頭の行の最初の非空白（vim-commentary の実測に合わせる・契約で固定）。

### surround（#1001）

5. **鍵。** `ys{motion}{char}`（囲む）・`yss{char}`（行）・`yS` `ySS`（囲みを別の行に・後続）・`ds{char}`（外す）・`cs{old}{new}`（替える）・VISUAL の `S{char}`（文字単位と行単位・矩形は後続）。`y` の後の `s` は `VimInputWait` の新しい値（`y` は yank のオペレータなので `ys` は「yank の待ちの `s`」として表に 1 行）。`{char}` は 1 鍵（ASCII）で、`{old}` はテキストオブジェクトの `a{char}` の範囲、`{new}` は囲みの対。`.` で繰り返す（`cs` `ds` は記録に載る・`ys` は motion つきの記録）。undo 1 単位・レジスタは書かない。
6. **対の表は core の 1 つ。** `surround_pair(char32_t) -> std::optional<SurroundPair{std::string_view open; std::string_view close; bool spaced;}>`: `(` `{` `[` `<` は空白つき（`( x )`）・`)` `}` `]` `>` は無し・`b` `B` `r` `a` は `)` `}` `]` `>` の別名・`"` `'` `` ` `` は同じ・`t` はタグ（`<tag>` の入力行・後続の 1 文字の入力行の形を使う・ADR 0163 の決定 4）・**全角の `（` `）` `「` `」` `『` `』` `【` `】` `〈` `〉`** は対のまま（2 バイト対応・開きと閉じのどちらを打っても同じ対）。表に無い文字は「その文字を両側に」（vim-surround と同じ）。
7. **範囲はテキストオブジェクトの 1 本。** `ds` `cs` の `{old}` は `a{char}` の範囲関数（ADR 0031・`vi(` と同じ探索・VISUAL の起点の規則は #982）で、見つからなければビープ。`ys` の motion は既存の `motion_range`。囲みは範囲の両端に挿入する 2 つの編集を 1 つの束に。キャレットは vim-surround の実測（`ys` は範囲の先頭・`ds` `cs` は開きの位置）に合わせて契約で固定。

### autopairs（#1004）

8. **設定で切る・既定オフ。** `autopairs`（設定 v4 の `features` の欄・D68）。`:set autopairs` / `noautopairs` / `autopairs?`。オフのとき INSERT の打鍵の道に分岐を足さない（engine の INSERT の鍵の表を引く前に状態の 1 bit を見るだけ）。
9. **規則（nvim-autopairs の既定の部分集合）。** 開き `(` `[` `{` `"` `'` `` ` `` を打つと閉じを補いキャレットは間・閉じの上で同じ閉じを打つと通り抜け・空の対の間の Backspace は両方消す・空の対の間の Enter は 3 行（閉じを次の次の行へ・字下げは現在行と同じ）・`'` は直前が英数字なら補わない（`don't`）・直後が英数字なら補わない。対の表は決定 6 の表の ASCII の部分を読む（2 本にしない）。
10. **記録と undo。** 補った閉じは同じ打鍵の `Edit` の中（undo 1 単位は INSERT のまま）。`.` の記録は打った鍵のまま（再生時も autopairs の状態で同じに補う）。

### 共通

11. **契約。** `--vim-commentary`（28 言語の記号・付ける / 外す・最小の字下げ・空行・CRLF・`gcc` の回数・`gcgc`・VISUAL・`.`・undo・レジスタ不変）・`--vim-surround`（対の表・`ys` `ds` `cs` `S`・全角の対・見つからない・`.`・undo）・`--vim-autopairs`（9 の規則・オフで分岐なし・`.` の再生）。性質の試験: ランダムな本文と範囲で「付けて外すと元に戻る」（commentary）・「囲んで外すと元に戻る」（surround）・UTF-8 と改行の形の不変。fuzz の語には載せない（oracle 不能）。
12. **費用。** 範囲の行数に比例。表は `constexpr`。任意のベンチは要らない（打鍵の道に常駐しない・autopairs はオフで分岐なし・オンの A/B を PR 本文に）。
13. **限界。** `yS` `ySS`（別の行に囲む）・矩形の `S`・`cst`（タグの替え）・`gcap` の段落の記号の切り替え・autopairs の `fast wrap`・言語ごとの `'` の規則（Lisp）。

## 強制

- engine が純関数・OS に触れない: **active**（`eng/symbols.py`）。
- 記号の表と対の表が 1 つずつ（呼び出し元で記号を書かない）: レビュー事項 ＋ CNF-016（文のリテラルの検査・ADR 0123 の改訂）が記号のリテラルも拾う。
- 使っていないときの打鍵の道の不変と 8 本の速さ: **active**（QLT-014）。
- oracle の fixture: **不能**。

## 結果

得られるもの: `gcc` と `ysiw)` が Vim の plugin と同じ打ち方で効く。全角の括弧も囲める。
失うもの・残る穴: Vim の plugin との細かい差（キャレットの位置・空白の扱い）は契約で固定した値で、本物の plugin と突き合わせる機械は無い。

## 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| 言語ごとの記号を字句器から引く | 字句器は「読む」側で「書く」記号を持たない。表 1 つの方が網羅性で守れる |
| autopairs を既定オン | 好みが分かれる。D67 の「速さ最優先」で既定の打鍵の道を変えない |
| surround を `s` 系の鍵に | `s` は #768 の置換 |

## 追補（2026-12-10・#2150 #1000）: commentary の実装の形と通常モードの Ctrl+/

hide の感想（2026-12-09）「コメントアウトのショートカットが欲しい」を受け、決定 1〜4・11 の commentary を実装し、通常モードの入口（#2150）を足した。新しい ADR にせず、ここに追補する（設計席の裁定 2026-12-10）。決定 1〜4 はそのまま効き、次の細部を足す。

### 決定（追補）

A1. **記号の表は core の 1 つ。** `comment_tokens(Language) -> std::optional<CommentTokens>`（`src/core/CommentTokens.cpp`・決定 2 の形）。`Language` の宣言の順の `constexpr` の表で、行の数は `static_assert` が `language_count()` と照らす（言語を足すと落ちる）。行コメントのある言語は `line`（`//` `#` `--` `;` `REM` など）だけ、無い言語（Markdown・HTML・XML・Vue・Svelte は `<!--` `-->`、CSS は `/*` `*/`）は `block_open` と `block_close` だけを持つ。**記号の無い言語は plain と JSON**（`std::nullopt`・決定 2 のまま）。埋め込みの言語（HTML の中の `<script>`）は見ない。

A2. **付けるか外すかは core の純関数 1 本。** `comment_toggled(lines, tokens) -> std::vector<CommentEdit>`（行の中のバイト区間を文字列で置き換える編集の列）と、本文の行の範囲をそれに渡して本文の位置の編集の列にする `comment_line_edits(text, first, last, tokens)`（`src/core/CommentToggle.cpp`）。通常モードと Vim が同じこの 1 本を読む。
   1. 空の行（空か、空白と Tab だけ）は付けない・外さない・数えない。全部が空の行なら答えは空。
   2. 空でない行が全部コメントなら外し、1 行でもコメントでなければ空でない全部の行に付ける（既にコメントの行にも重ねる）。
   3. コメントの行: 行頭の空白と Tab の後ろが `line` で始まる（`REM` のように英数字で終わる記号は、直後が空白・Tab・行の終わりのときだけ）。ブロックの言語は行頭の空白の後ろが `block_open` で始まり、行が `block_close` で終わり、2 つが重ならない。
   4. 付ける: 記号の後ろに空白を 1 つ。**入れる位置は対象の空でない行の行頭の空白（空白と Tab）のバイト数の最小**で、全部の行の同じバイト数の所（その手前はどの行でも空白なので字下げを壊さない）。ブロックの言語は同じ所に `block_open` と空白を、行の終わりに空白と `block_close` を入れる（**1 行ずつ囲む**・決定 2 と vim-commentary と同じ）。
   5. 外す: 記号と直後の空白 1 つ（空白の無い記号も外せる）。ブロックの言語は `block_close` と直前の空白 1 つも（開きの外す区間と重ならないときだけ）。
   6. 付けてから外すと元のバイト列に戻る（CRLF・Tab の字下げ・全角の字を含む行も）。

A3. **適用は行の中の編集を 1 つの置き換えに畳む**（決定 4）。通常モードも Vim も、行ごとの編集を 1 回の `replace` に畳む（controller の `apply_edits_per_piece`・字下げの作り直し #2231 と共用の 1 本・まとめ枝 58 の取り込みで `apply_comment_edits` から改名・#2186 の選んだ文字のドラッグも同じ 1 本）。undo 1 回で戻る。**マークと分割のもう 1 つの枠は、畳んだ 1 区間でなく編集ごとに写す**（整形の道の `FormattingPieces` と脇に残す単位・ADR 0191 の決定 7 と #1997 の R1。`u` `Ctrl-r` と Ctrl+Z / Ctrl+Y も同じ列で写す）。Vim の効果は `VimReplaceBlock` の写し方 `VimBlockMapping::per_edit` で controller に伝える。共用の矩形の道（`apply_block` と `other_pane_pieces`）は変えない（#2150 のレビュー m3）。**2026-12-17 に `apply_block` も同じ道に載せ、`VimBlockMapping` は外した**（ADR 0148 の 2026-12-17 の追補・#2243）。行の間のバイトに触れないので、CRLF の文書と LF の文書の lone CR はそのまま残る。

A4. **通常モードの入口は F1 の操作 `toggle_comment`「コメントの切り替え」**（ADR 0078）。鍵は **通常モードだけの Ctrl+/**（`OperationKey::slash`・ui は仮想キー `VK_OEM_2` を写す。表の 1 行なので、日本語の配列で届かなければ行を替える）。**Vim の行は置かない**（NORMAL / VISUAL の Ctrl+/ は取らない・Vim のモードの F1 の一覧に出さない。Vim は `gc`）。意図は `ToggleComment`。
   1. 対象の行はキャレットの行、選択があれば選択の掛かる行の全部。**選択の終わりが 2 行目以降の行頭なら、その行は含めない**（行を丸ごと選んだ形）。
   2. 選択は操作の後も同じ行を選んだまま（錨とキャレットを編集に沿って写す）。
   3. 記号の無い言語（plain と JSON）は本文を変えずに 1 行知らせる（`UiMessage::notice_comment_language`）。対象が空の行だけなら何もしない。変換中と入力行が開いている間は何もしない。

A5. **Vim の入口はオペレータ `VimOperator::comment`**（決定 1）。`g` の接頭辞の表に `c`、行単位になる二度打ちの表に `c`（`gcc`）。`gcc`・`{N}gcc`・`gc{motion}`・`gcip`・VISUAL（3 種とも選択の掛かる行の全部）。**決定 1 の `gcgc` / `gcu`（周りのコメントの行の塊）はこの段では作らない**（次の段）。`gc` の二度打ちは行単位にせず、`gcgc` は保留の後ろの知らない鍵として失敗して本文を変えない（`gcc` の別名にしない・#2150 のレビュー M1）。`gcgn` も入れず、同じく失敗する。engine は文書の言語を `VimEditorView.language`（controller が写す）で読む。効果は `VimReplaceBlock`、キャレットは最初の行の最初の非空白、`u` の戻り先は `>` と同じ、`VimStep.change` は changed。`.` は鍵の列の記録、レジスタは書かない。記号の無い言語は鍵の失敗（`refused`・ADR 0153 のとおり音は鳴らさない・決定 2 の「ビープ」はこの失敗のこと）で何もしない。付けた字が文書の上限を越えるなら断る（`too_large`・判定は A7）。

A7. **文書の上限の判定は core の 1 本。** `edits_fit(text, edits, limit)`（`EditsFit`・#2186 で `CommentToggle` の `comment_edits_fit` から共用の名前に移し、選んだ文字の落としも読む）を Vim の `gc`（`view.document_limit`・越えたら `too_large`）と通常モードの Ctrl+/（`maximum_document_bytes`・越えたら本文を変えずに `UiMessage::notice_comment_too_large` の 1 行・入力行の確定ではないので鳴らさない・ADR 0153）が読む（#2150 のレビュー m1）。

A6. **試験。** oracle の fixture は作れないので、`nib_tests --comment`（表・判定の明示の例・付けて外すと戻る性質・通常モードと Vim の契約）で縛る。scope の名前は決定 11 の `--vim-commentary` ではなく `--comment`（通常モードの契約も同じ scope に入れる）。

### 限界（追補）

- **ブロックの言語は 1 行ずつ囲む。** VS Code の HTML / CSS / Markdown の Ctrl+/ は複数行を 1 つの `<!-- -->` / `/* */` で囲むので形が違う（hide に事後に確かめる）。
- **JSON は記号なし**（VS Code の jsonc の `//` とは違う）。
- **`gcgc` と `gcu`（決定 1 の周りのコメントの行の塊）とテキストオブジェクトの `gc` は、この段では作らない（次の段）。** `gcgc` と `gcgn` は失敗して本文を変えない。
- ブロックの言語で行の途中に閉じの記号が在る行（`<!-- a --> b`）は重ねて囲み、HTML の入れ子としては壊れる（往復は戻る）。閉じの後ろに空白が残る行（`<!-- a --> `）はコメントと見ない。
- **囲む形では、混ぜた選択を往復しても元の混ざり方に戻らない。** 囲む形の言語（行コメントの無い言語）で付けるとき、もう囲まれている行には足さない（入れ子を作らない・A2-2 の「既にコメントの行にも重ねる」は行コメントの言語だけ・#2261）。結果は全部の行がコメントなので、もう一度で全部の行が外れる（A2-6 の往復は、空でない行がどれも囲まれていない範囲で成り立つ）。1 行に 2 つのコメントが在って間が生きている行（`<!-- a --> <p>b</p> <!-- c -->`・`/* a */ b {} /* c */`）は、行頭の開きと行末の閉じで囲まれていると読み、足さない（間の `<p>b</p>` は生きたまま残る）。
- 字下げが Tab と空白で混じった行の並びは、バイト数の最小の位置に入れるので見た目の桁は揃わない（往復は戻る）。
- `REM` の判定は大文字だけ（バッチの `rem` は外さない）。
- Shift+Alt+A（ブロックコメントの切り替え）と埋め込みの言語の見分けは後の段。
- 本物の vim-commentary と突き合わせる機械は無い（決定の「結果」のまま）。

## 追補（2026-12-16・#2263）: Visual Basic の記号は `'`

- 記号の表（A1）に Visual Basic の行 `'` を足す（行コメントの言語）。`REM` は字句器（ADR 0156 の決定 23）が文の頭で読むが、切り替えは `'` だけを付け外しし、`REM` の行は外さない（コメントの行と見ない）。
