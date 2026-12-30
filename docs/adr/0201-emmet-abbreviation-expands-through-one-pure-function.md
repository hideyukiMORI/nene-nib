# ADR 0201 — Emmet の省略記法は core の純関数 1 本で展開し、段 1 は鍵なしの F1 の操作で入れる

- 状態: 提案（実装席・2026-12-05。鍵・既定のオン / オフ・#2128 との順は hide が決めた・2026-12-06・D133。受理は段 1 の PR のレビューの後）
- 日付: 2026-12-05
- Issue: #2138・関係 #2128（閉じタグの自動挿入）
- 前提: ADR 0078（操作の表と追補 #1188）/ 0154（文書の言語）/ 0157（一覧から選ぶ貼り付け）/ 0175（F5 の日時の挿入）/ 0196（Vim の字下げの値）/ 0052（`Edit.restore`）
- 規則: ARC-001 / ARC-003 / ARC-007 / ARC-010、CPP-002 / CPP-005 / CPP-011 / CPP-012、CNF-016、D71 / D82
- 採用案: [docs/design/2026-12-05-emmet.md](../design/2026-12-05-emmet.md)

## 文脈

hide の願い（2026-12-05）: 「emmet とかも」。HTML を書くときに `ul>li.item*3` のような省略記法を展開したい。Nib には近い物が無い（閉じタグの自動挿入 #2128 は未着手）。上流の Emmet（`emmetio/emmet`・MIT）は VS Code に入っていて、出力の形は事実上の標準になっている。鍵（Tab で展開するか）と既定のオン / オフは hide が決めた（2026-12-06・仕様の D133・決定 8）。段 1 は鍵を付けず、F1 の一覧の操作だけで入れる。

## 決定

1. **展開は core の純関数 1 本。** 入口は `core::emmet_expanded(EmmetRequest) -> std::expected<EmmetExpansion, EmmetFailure>`。中は読む（`emmet_parsed`）→ 解く（`emmet_resolved`）→ 書く（`emmet_rendered`）の 3 段で、時刻・OS・スレッド・ロケールに触れない。失敗は閉じた enum `EmmetFailure{unreadable, too_large}`。上限は省略記法 4,096 バイト（`emmet_abbreviation_limit`）・要素 10,000（`emmet_node_limit`）・深さ 64（`emmet_depth_limit`。`>` と組 `( )` の入れ子を 1 段ずつ数える。木を再帰で歩くので呼び出しの積み上げを有界にする）・展開した本文 1 MiB（`emmet_output_limit`。書く段が書きながら数え、越えたら残りを書かずに断る。その前に、読んだ木から必ず書かれるバイト数の下限 `emmet_output_floor`（文字のうち跳び先・番号・逃がしで変わり得る字を除いた字の数 × 回数）が同じ上限を越えれば、解く段が回数を広げた写しを作る前に断る。下限なので通る列の出力は変わらない）。
2. **段 1 の記法と期待値。** 子 `>`・兄弟 `+`・上る `^`・回数 `*N`・組 `( )`・`#id`・`.class`・`[attr=value]`・`{text}`・番号 `$` `$$`・閉じる印 `/`・省いたタグ（`.a` → `div`・`ul>.a` → `li`・行内の親の下は `span`）・別名（`a` `img` `input:text` `link:css` `!` など。表は `EmmetSnippets.cpp` の 1 つで、値は上流の `snippets/html.json` の全部の行の写し・名前 202）・逃がし `\x`（上流と同じく `x` の字として読み、番号 `$` と `{ }` の数えから外す。名前は番号を置いた後、値と文字は書く段で外す）。**期待値は上流の出力**: `emmet` 2.4.11 の `expand` に打って写した物を試験（`--emmet`）に置き、出どころを試験の頭に書く。上流のコードは入れない（`third_party` の決まりの外・同じ振る舞いを自分で書いた）。
3. **出力の形は上流の HTML の書き方と同じ。** 行内の要素（上流の `inlineElements`）は同じ行に並べ、3 つ以上続けば行を分ける（`output.inlineBreak`）。`html` の子は字下げしない（`formatSkip`）。空の `body` は中に空の行を置く（`formatForce`）。値の無い真偽の属性は名前を値にする。出力の形 `EmmetSyntax` は `html`（HTML・PHP・Markdown）と `xml`（XML・空要素を `<br/>`）の 2 つ。
4. **切り出しと字下げ。** 省略記法はキャレットの左から、上流の `extract` と同じ考えで切る（使える文字と対応の取れた括弧が続く限り・`[ ]` `{ }` の中はどの文字でも・HTML のタグの終わりの `>` で止まる（タグは `<` の次が上流の `isIdent` と同じ英字・数字・`-`・`:` か `/` の物・`<2>` `<:a>` もタグ）・頭の演算子は外す）。controller は左の 4,096 バイトの窓だけを読み、窓の頭まで続く列は断る。2 行目からの各行に展開した行の字下げを付け、1 段は Vim の字下げの値（`state.vim_indent()`・`:set shiftwidth` `expandtab`。整形と同じく通常モードも同じ値で、既定は Tab 1 つ＝上流の既定 `\t` と同じ）。改行は本文の形（`TextBuffer` の `LineEnding`）。
5. **適用は 1 回の編集。** `replace(区間, 展開, EditBoundary::separate)` の 1 回で、undo 1 回で省略記法に戻る（戻り先は `replace` が書く `Edit.restore`）。キャレットは最初の跳び先（上流の番号が最も小さいタブ止まり）: 空の属性の値か空の要素の中は空の区間、仮の値（`input` の `text`・`!` の `device-width`）はその文字の区間。通常モードは仮の値を選んだ形（打てば置き換わる）、Vim の INSERT は仮の値の頭。跳び先の無い展開（`br`）は終わり。Tab で次の跳び先へ巡るのは段 2。
6. **操作 `expand_abbreviation`「Emmet の省略記法を展開」。** `EditorOperation` の末尾に 1 値・鍵なし（両方のモードの F1 の一覧）・意図 `ExpandAbbreviation`（使う人の操作・本文を書くので全面のプレビューの間は通さない）。通常モードと Vim の INSERT で展開し、Vim の INSERT では F1 の一覧から選ぶ貼り付け（ADR 0157）と同じく engine を通さない（`.` と録画には載らない）。Vim の NORMAL / VISUAL は F5（ADR 0175）と同じく展開せず 1 行知らせ、待ちの途中なら Esc の道で取り消す。選択があれば段 1 では断る（選択を包むのは段 2）。
7. **知らせは 4 つ。** 対象でない言語・展開できる省略記法が無い（読めない・大きすぎるも同じ文）・選択がある・INSERT でない。どれも本文を変えない（ARC-010）。
8. **段。** 段 1 = 決定 1〜7。段 2 = 鍵と切り替え（下の hide の答え・D133）・Tab の跳び先の巡回・選択を包む・`@-` `@N`・`a{http://…}` の href・JSX / TSX / Vue / Svelte。段 3 = CSS の省略（`m10` → `margin: 10px;`）。段 2 の鍵と切り替えは hide が決めた（2026-12-06・D133・採用案の「hide の答え」）:
   1. 通常モードの鍵は Tab と Ctrl+E を設定で選べるようにし、何も設定していない時は Tab（展開できる記法がキャレットの左にあるときだけ展開し、無ければ今までどおり Tab を入れる）。
   2. Vim の INSERT の鍵は Ctrl+Y のあと `,`（emmet-vim の既定と同じ）。Ctrl+E は補完の一覧を閉じる鍵（ADR 0190）で、本物の Vim では下の行の文字を写す鍵なので使わない。
   3. 既定は HTML・XML・PHP がオン、Markdown がオフ（Markdown でも F1 の一覧からは展開できる）。切り替えは `features=` の名前で、設定の版を上げない。
   4. Emmet を先に入れ、閉じタグの自動挿入（#2128）は `>` を打った瞬間だけに効かせる。

## 強制

- 網羅: 出力の形と失敗の enum は `switch` を通る所が無い（表と `==`）。言語 → 形は表 `emmet_languages` の 4 行。
- 契約: `nib_tests --emmet`（上流の出力 190 件・逃がし 23 件・別名の表の全部の名前 193 件と断る 9 件・字下げ / 基準の字下げ / 改行 3 件・切り出し 44 件・失敗と上限（要素・深さ・組の入れ子・長さ・本文 1 MiB の前後・下限が上流の全部の通る列で本文を越えない事と 1 MiB の境・`span*10000`）・controller の通常モード / Vim の INSERT と `u` / 窓の頭 / 断る道）。
- 文: `UiMessage` の 6 値（CNF-016）。操作の表の行（`operation_texts` `operation_bindings` `operation_readings` `runner_of`）。

## 結果

- HTML・XML・PHP・Markdown の文書で、VS Code と同じ出力の省略記法が F1 の一覧から使える。
- 限界: 鍵が無い（毎回 F1 から選ぶ）。上流の一部（`lorem`・BEM・`label` の変換・`markup.href`・値と子を持つ文字の節の差し込み）は段 2 以降。`!` の最初の跳び先は上流どおり `device-width`（`Document` ではない）。別名の表のうち値が真偽の印 `[disabled.]`（段 1 に無い記法）を使う 9 つの名前 `select:d` `select:disabled` `btn:d` `button:d` `button:disabled` `fst:d` `fset:d` `fieldset:d` `fieldset:disabled` は、黙って別のタグにせず「読めない」で断る（書いた `[x.]` も同じ）。上流は閉じていない `[` `{`（`a[b` `p{x`）を閉じた物として読むが、段 1 は読めないで断る。値が真偽の印と、値と子を持つ文字の節は追補（2026-12-25・#2431）で上流と同じにした（閉じていない `[` `{` は断るまま）。
- 別名の表の値は上流（MIT）の写しなので、`THIRD_PARTY_NOTICES.txt` に上流の著作権表示と MIT の全文を足した（設計席の答え・2026-12-06）。

## 追補（2026-12-17・#2321 の段 2a・展開の後の跳び先）

段 2 の採用案（`docs/design/2026-12-17-emmet-keys.md`・枝 `docs/2321-emmet-stage2-design` の PR #2345）の 6 章のうち、段 2a で入れた所だけ。鍵・スイッチ・誤爆の線（2b）と Vim の `Ctrl+Y ,`（2c）は入れていない（展開は F1 の一覧からだけ）。

1. **core は跳び先の列も返す。** `EmmetExpansion` に `stops`（`core::LspSnippetStop` の列）を足した。番号は上流の `state.field` と同じ数え方（空の属性の値・空の要素の中の `${0}` と別名の値の `${N}` に、その値を書く時の起点を足す）で、回る順は番号の小さい順、最後は番号 0 の最後の場所。最後の場所は VS Code と同じで、上流の emmet の出力に `$0` は無く、VS Code の `addFinalTabStop`（[vscode-emmet-helper の src/emmetHelper.ts](https://github.com/microsoft/vscode-emmet-helper/blob/main/src/emmetHelper.ts)）が最大の番号の跳び先を、仮の値を持たないときだけ `$0` に書き換える（持つとき・`input` は書き換えず、VS Code のスニペットの決まりで本文の終わりが最後の場所になる）。Nib も最大の番号の跳び先が空ならそれを最後の場所にし、仮の値を持つなら本文の終わりに置く。`p` `li` `ul>li` `div` は跳び先が最後の場所 1 つだけになり、`ul>li*3` は 3 つ目の `li` で終わる（#2353 のレビュー 1。最初の版は本文の終わりをいつも足し、`p` の中の Tab が字下げにならず `</p>` の後へ跳んだ）。`*N` の写しは写しごとに別の番号になり、別々の跳び先になる。1 つの値の中の同じ番号（`p{${1}x${1}}`・上流の VS Code では鏡の連動）は最初の 1 つだけを跳び先にし、ほかは字のまま（スニペットの穴埋めの限界と同じ）。最初の要素は段 1 の `jump_begin` `jump_end` と同じ区間で、段 1 の期待値は 1 件も変えていない。
2. **上限。** 列が最後の場所を含めて `lsp_snippet_stop_limit`（64）を越えるなら `stops` は空。書く段は 65 個目を書いた所で列を捨てて足すのをやめる（`span*10000` で 1 万の跳び先を持たない）。
3. **穴埋めは D168 の仕組みの 1 本。** controller の `expand_abbreviation` は段 1 の `replace` の後に `enter_snippet` で穴埋めの状態を作り、キャレットは段 1 と同じ所に置く（通常モードは仮の値を選ぶ・Vim の INSERT は頭）。`begin_snippet` を通さないのは、Vim で最初の場所に着く道（`land_snippet_field`）が INSERT の単位を切り、展開の直後の打鍵の `.` と `u` が段 1 と変わるため。`insert_placed_snippet` も通さない（Emmet は字下げと改行をもう書いている）。巡る・ずれる・終わるは穴埋めの既存の道のまま（Tab / Shift+Tab・最後の場所に着く・通常モードの Esc・Vim の Esc・場所の外の編集）。最後の場所に着いた後と場所の外へ出た後の Tab は字下げ（段 2b では再展開も）。Emmet のための巡回は持たない。
4. **穴埋めを始めない時は段 1 のまま。** 列が 2 つ未満（最後の場所だけ・`br` `p{hi}` `p` `ul>li`）・上限を越えて空・スイッチ `snippets` がオフ・Vim のマクロの録画中・矩形の INSERT（`snippets_on()` の 1 本）。
5. **試験。** `--emmet` に、上流の例 441 件（upstream・escape・snippet の表の全部）の跳び先の列を上流の出力の `${N}` の位置から写した期待値（`tests/unit/EmmetStopCases.hpp`・道具は `D:/NeNeNib/scripts/20261217/emmet-stops-expectations.py`）と、通常モードと Vim の INSERT の Tab / Shift+Tab / Esc、undo 1 回、`.` と録画と Vim の INSERT の `u` の段の数がスイッチ `snippets` を切った時（段 1）と同じ事、`p` `ul>li` の中の Tab と「Enter → Tab」と場所の外の Tab が字下げのままの事、入れ子を縛る筋を足した。

限界: 外側の穴埋め（言語サーバーの補完・自分で登録したスニペット）の場所の中で跳び先が 2 つ以上の Emmet を広げると、外側の穴埋めは捨てる（入れ子は持たない・最後の場所 1 つだけの展開は外側の場所の中の編集で外側が続く）。Vim の INSERT で Tab で次の場所へ移ると INSERT の単位と `.` の記録はそこで切れる（穴埋めの既存の限界）。仮の値は Vim の INSERT でも打てば置き換わる（穴埋めの決まり・段 1 では値の頭に字が足された）。

## 追補（2026-12-17・#2321 の段 2c・Vim の INSERT の `Ctrl+Y ,`）

段 2 の採用案（`docs/design/2026-12-17-emmet-keys.md` の 2 章の Vim の INSERT の表と 5 章）のうち、段 2c で入れた所だけ。D133 の 2（Vim の INSERT の鍵は Ctrl+Y のあと `,`・emmet-vim の既定と同じ）。

1. **窓は面の無い INSERT でも Ctrl+Y を送る。** `vim_completion_key`（`src/ui/win32/VimSpecialKeys.hpp`）は INSERT で修飾が Ctrl だけの Ctrl+Y を、面が見えていなくても `control_y` にする。engine は補完が閉じていれば今までどおり何もしない（`completion_accepted`）ので、engine・oracle・fixture は変えない。ADR 0019 の #1232 の追補の決定 3 の `<C-y>` の限界が解け、`imap <C-y>…` が効く（ADR 0019 の 2026-12-17 の追補）。
2. **印は 1 つ。** 打った鍵の入口（`typed_vim_key_with_language`）は、鍵を流す前の状態で「鍵で広げる言語・INSERT・面（自動で開いた面と engine の補完）が見えていない・`map` の左辺の待ちが空で、この Ctrl+Y が `map` の左辺の頭でない（`key_map_step` が `KeyMapPass`）・engine が次の鍵を待っていない」を満たす Ctrl+Y（`vim_emmet_leads`）なら、流した後に印 `emmet_leader_` を立てる。印は次に打った Vim の鍵の入口（`accept(VimKeyPress)` の頭）と、使う人のほかの操作（`forget_unkept_marks`）で倒す。タイマーは持たない（Ctrl+Y は面が無ければ何もしない鍵なので、待つ間に見える物は変わらない）。
3. **`,` を取る所は 1 か所。** 入口の順は 面の確定 → 穴埋め → 自分のスニペットの prefix → **Emmet の `,`（`vim_emmet_took`）** → `map` の表 → engine。印の直後の `,` を、INSERT のまま・矩形の INSERT でない・変換中でない・面が無い・`map` の待ちが空・engine が鍵を待っていない・再生の中でないときに取り、F1 と同じ `expanded_abbreviation` の 1 本で展開する（置き換えの `replace` が INSERT の単位を切る・跳び先が 2 つ以上なら段 2a の穴埋め）。`imap <C-y>…` を書いた人は Ctrl+Y が `map` に入るので印が立たず、その人の `map` が勝つ。`,` で始まる `imap`（`inoremap ,, …`）は直前が Ctrl+Y のときだけ Emmet が先（emmet-vim の `<C-y>,` という長い左辺が先に当たるのと同じ結果）。
4. **取らない `,` は字。** 鍵で広げる言語でない（鍵の言語は HTML・XML・PHP の 3 つ・`emmet_key_languages`。Markdown は D133 の 3 の既定オフで、切り替えの `features=` は段 2b）・展開できる省略記法がキャレットの左に無い・上の条件に当たらない `,` は engine へ流れて字として入る（打った字を黙って捨てない・知らせも出さない）。
5. **録画中は広げない。** Vim のマクロの録画中は `,` を字として入れ、1 行「マクロの記録中は Emmet の省略記法を展開しません」（`UiMessage::notice_emmet_recording`・3 列）。録った `<C-y>,` の再生も `,` が入るので、録画と再生が食い違わない。
6. **入口の費用。** 入口の「通るかどうか」の `||` に `emmet_key_language()`（言語の表の 3 つとの比べ）を 1 つ足した。鍵で広げる言語の文書の鍵は `typed_vim_key_with_language` を通るが、言語サーバー・粒・穴埋め・スニペットがどれも無ければ、足すのは真偽の読みと Ctrl+Y / `,` の比べだけ。
7. **試験。** `nib_tests --emmet` の `EmmetVimKeyTests.cpp`（HTML・XML・PHP で広がる・`u` 1 回・印の無い `,`・間の鍵とクリックで印が消える・テキストと Markdown・省略記法が無い・`inoremap <C-y>x` が勝つ・`inoremap ,,` との前後・engine の補完の確定・`Ctrl-R` の後・矩形の INSERT・録画の知らせと再生・`.` と `u` が F1 の展開と同じ）。`nib_window_tests --completion` の `verify_vim_completion_keys`（面の無い INSERT の Ctrl+Y・INSERT の外と修飾つきは送らない）。

限界: `.` は展開を繰り返さない（展開は engine の外の 1 回の置き換えで、`.` は展開の後に打った字だけを繰り返す・段 1 の決定 6 のまま）。本物の Vim の `i_CTRL-Y`（上の行の字を写す）は入れていない。入れるときは、Ctrl+Y を engine へ流さずに待つ形（emmet-vim の `<C-y>,` という 1 本の `imap`）に変える。

## 追補（2026-12-18・#2366・#2321 の段 2b・通常モードの Tab と Ctrl+E）

段 2 の採用案（`docs/design/2026-12-17-emmet-keys.md` の 2 章・3 章・8 章の答え）のうち、段 2b で入れた所。D133 の (1)(3)・D177 の (1)(2)。D177 の (3)（Vue・Svelte・JSX・TSX）は段 2f。

1. **切り替えは `features=` の名前 5 つ（設定の版を上げない・D91）。** `emmet`（既定オン・HTML・XML・PHP で鍵で広げる）・`emmettab`（既定オン・通常モードの Tab でも広げる）・`emmetmarkdown`（既定オフ・Markdown でも鍵で広げる）・`emmetstrict`（既定オフ・Tab の厳しい線）・`emmetfirst`（既定オフ・補完の面より記号を含む省略記法を先）。`EditorFeature` の最後に 5 値・`feature_costs` は `listed`・設定の面は編集の節の `snippettabvim` の後ろ・`:set` の真偽の option も同じ名前。既定オンの 2 つは今までの既定オンの名前（`quicksuggest` など）と同じく、名前の無い古い設定ファイル（1.4.0 までの v8・v7 以前）では表の既定（オン）で読み、切ったときだけ `no_emmet` `no_emmettab` を書く。鍵で広げる言語は `EditorController::emmet_key_language` の 1 か所（HTML・XML・PHP は `emmet`、Markdown は `emmet` と `emmetmarkdown`）で、Vim の INSERT の `Ctrl+Y ,`（段 2c）も同じ 1 本を読む（`emmet` を切ると `Ctrl+Y ,` は `,` を字として入れる）。F1 の操作はスイッチに依らず表 `emmet_languages` の全部で広げる。
2. **通常モードの Tab の順は 面 → 穴埋め → 自分のスニペットの prefix → Emmet → 字下げ。** Emmet の段は `accept(ShiftIndent)` の並びの 1 段（`emmet_tab_took`・#2147 の純関数 1 本は作らない）で、IME の変換中と格子表示（`keeps_plain_indent_keys`）の後・字下げの前。Shift+Tab と選択のある Tab（1 行の中の選択も・D144）と Vim のモードは Emmet を見ない。広げた後は段 2a の穴埋めが始まり、次の Tab は跳び先へ。判定は Tab の時だけ走り、ふつうの字の打鍵に仕事を足さない。
3. **Tab で広げる場面は core の純関数 1 本 `core::emmet_tab_claim(EmmetTabRequest)`。** 既定は VS Code（`emmet.triggerExpansionOnTab`）の `expandEmmetAbbreviation`・`isValidLocationForEmmetAbbreviation`・vscode-emmet-helper の `isAbbreviationValid` を写した線（直前が空白・行頭は Tab・HTML の `<name` は `<` から置き換える・記法の形の検査・省略記法の手前を最大 500 バイト遡って最初の `<` の前に空白があればタグの中）。VS Code の HTML の木の代わりに、controller が構文の色の字句器から読んだ場所（`EmmetTabPlace`・`emmet_tab_place`・行頭からキャレットまでを 1 回・安い断りの後だけ）を渡し、コメント・`<script>` `<style>` の中身・CDATA・PHP の `<?php` から `?>` までのコード（コメントと文字列も）は既定でも Tab にする。属性の値と開きタグの中（行をまたぐ開きタグも）は、遡る字の最後のタグの頭から引用符を数えて読み、引用符の外の `>` に会わずに終われば Tab（属性の値の中の `>` で遡りが止まらない）。`<?` の直後と巨大な行（しきい値を超える行・F1 と Ctrl+E は広げる）も Tab。`emmetstrict` はその上に設計の §2 の「Tab で広げる条件」（直後が行の終わり・空白・`<`・字句器で text の所だけ・行の最初の字か `>` の直後・ただの名前は HTML の要素の名前（`emmet_html_element`・HTML Living Standard の索引）か別名か `-` を含む名前・XML の `>` の直後のただの名前は広げない・記法が `. # > + ^ * @ ( [ {` で終わる形は広げない）を重ねる。展開できなければ字下げ。VS Code と違う所は設計の §2 の表の後ろに書いた。
4. **Ctrl+E は操作の表の通常モードの行（ADR 0078）。** `{expand_abbreviation, ordinary, Ctrl+E}` を鍵なしの行の前に置き、F1 の一覧に鍵が見える。実行は F1 と同じ `run_operation` → 意図 `ExpandAbbreviation` の 1 本。鍵の口で今は何もしない操作かは controller の問い `takes_operation_key` の 1 本が決め（Ctrl+E は鍵で広げる言語でスイッチ `emmet` がオンのときだけ取る）、偽なら窓は表に無い鍵と同じに後ろへ流して意図を送らない（前の Ctrl+E と同じ・出ていた知らせ・補完の面・Ctrl+Tab の歩きに触れない）。鍵で広げる言語では F1 と同じ道で、厳しい線を掛けず、広げられなければ段 1 と同じ 1 行の知らせ。Vim の Ctrl+E（画面の送り）と Ctrl+Shift+E（エクスプローラー）は変えない。
5. **補完の面が見えている間の Tab は既定で面の確定（D110 のまま・D177 の (2)）。** `emmetfirst` をオンにすると、窓の面の Tab の問い（`completion_commits(tab)`）が、Tab の Emmet が取れて省略記法が記号（`> + ^ * ( ) . # [ ] { } $ @ !`・`core::emmet_symbolic`）を含むときだけ偽を返し、窓は面を閉じて Tab を `ShiftIndent` へ流す。
6. **試験。** `nib_tests --emmet` の `EmmetTabTests.cpp`: 設計の §2 の表（1〜24・JSX の 25 26 は段 2f）と表の外の 9 行を既定と `emmetstrict` の 2 通りで（広げる行は F1 の本文・広げない行は `no_emmettab` の Tab と 1 バイトも違わない）、`<div|`・Markdown と `emmetmarkdown`・undo 1 回・穴埋めが先・IME の変換中・格子表示・1 行と複数行の選択・Shift+Tab・自分のスニペットの prefix が先・面の確定と `emmetfirst`・Ctrl+E の口（言語・`no_emmet`・F1 はスイッチに依らない）・純関数の遡りの上限・レビュー #2377 の場面（属性の値の中の `>`・行をまたぐ開きタグ・句点で終わる文・PHP のコード・`<!--note`・`emmetmarkdown` の文の語・巨大な行・字句器を安い断りの後に 1 回だけ通す回数 `emmet_place_lexes`）。

限界: VS Code の HTML の木が無いので、テキストの中の `a <b` のような `<`（Nib はタグの頭と読んで Tab）・`<script type="text/html">` の中・`<style>` と `style="…"` の中（CSS の Emmet は段 3）は VS Code と違う結果になりうる（設計の §2）。省略記法の後ろのフィルタ（`|c`）は無い。

## 追補（2026-12-22・#2426・#2321 の段 2e・番号の修飾と `a{…}` の href）

段 2 の採用案（`docs/design/2026-12-17-emmet-keys.md` の §7 の 2e）のうち、上流 2.4.11 の出力に合わせて入れた所。期待値は決定 2 のとおり上流の出力の写し。

1. **番号の修飾は上流の `repeaterNumber` と同じ。** `$` の並びの直後の `@` に続く `^` の並び・`-`・数字 N を読む（読むのは `EmmetParse` の `read_name` と、値と文字の中の `EmmetResolve` の `numbered` の 2 か所で、名前の中の `@` は逃がしていない `$` の直後だけ）。番号は、回数の無い所は修飾によらず 1、ある所は最も近い回数（0 から数えた `round` と回数の数 `count`）から `@-` なら `N + count - round - 1`、ほかは `N + round`（N を書かなければ 1・`$@-` は逆順・`$@3` は 3 から・`$@-3` は逆に 3 で終わる）。`$$@-` の桁埋めも同じ。
2. **`*1` と `*`（数なし）と `*0` も自分の番号を持つ。** 節に `counted`（回数 `*` を書いたか）を足し、番号は「最も近い、回数を書いた祖先」の物を使う。段 1 は `*1` の節が親の番号を継いでいた（`ul*2>li.x$*1` が `x1` `x2`）が、上流は `x1` `x1`。段 1 の試験にこの形は無く、既存の期待は 1 件も変わらない。
3. **`$@^`（上った祖先の番号を足す）も上流どおり入れた。** 採用案の行は `@-` `@N` `@-N` だけだが、名前の中の `^` を読まないと `ul>li.a$@^p` が「上る」演算子として黙って別の木になるため。番号に「`^` の数だけ上った回数の番号（0 から）× 最も近い回数の数」を足す（上流の `RepeaterNumber` の式・上りすぎは一番外の回数）。
4. **N の上限は `emmet_number_limit`（10^15 未満）。** 上流は JavaScript の数で 2^53 を越えると桁が丸まる（`$@9007199254740993` は `…992`）ので、足した番号がそこへ届かない範囲だけを読み、越えれば `too_large`。先頭の 0 は値に数えない（`$@-07` は 7）。逃がした `\$` の後の `@` は上流と同じく読めない。
5. **`a{http://…}` の href は上流どおり埋めない。** 上流の `markup.href`（既定オン）は、包む文字（wrap の `options.text`・段 2d）が URL・メールのときだけ `insertHref` で `href` を埋め、`{}` の文字は見ない（2.4.11 の `convert`）。`a{http://x.com}` `a{https://…}` `a{www.…}` `a{mail@…}` の上流の出力は `<a href="">…</a>` なので、段 2e はその出力を試験に固定するだけで、製品のコードは変えない。href の自動は段 2d（包む）で `insertHref` の写しとして入れる。
6. **試験。** `nib_tests --emmet` に `numbering_cases`（53 件: 修飾・回数・入れ子の `*`・組・`$$` との組・`@^`・上限の際）と `href_cases`（19 件: 4 形・`{}` の中の逃がし・既に `href` がある `a[href=x]{http://y}`・`a:link` `a:mail`）を上流の出力ごと、跳び先の列（`EmmetStopCases.hpp`）に同じ 72 件、切り出し 3 件、上限と読めない列の 5 件を足した。道具は `D:/NeNeNib/scripts/20261222/emmet-2e-expectations.py`（上流は `D:/NeNeNib/temp/2321-2e` の npm の `emmet@2.4.11`・リポジトリに入れない）。

限界: 上流の暗黙の回数（`li*` を wrap の行の数で回す）は段 2d。N が 10^15 以上は上流と違って断る。上流は回数の後ろにも `#` `.` `[ ]` `{ }` を書ける（`li*3.x`）が、段 1 から Nib は読めないで断る（この段では変えていない・試験の例は回数を後ろに書いた・#2431 の追補で読むようにした）。

## 追補（2026-12-23・#2446・#2321 の段 2f・JSX / TSX / Vue / Svelte）

段 2 の採用案（`docs/design/2026-12-17-emmet-keys.md` の §2 の 25・26 行・§3・§7 の 2f・§8 の問い 3）のうち、段 2f で入れた所。D177 の (3)（Vue・Svelte はオン、JSX・TSX はオフ）。JSX・TSX の Tab の線（下の 4）は D184（VS Code と同じ・案 A）。

1. **文書の表は languageId で引く。** 鍵で広げる文書と出力の形の表 `emmet_languages`（`EditorControllerEditing.cpp`）は、言語サーバーの languageId（`core::lsp_language_id` の 1 本・`.jsx` `.tsx` は拡張子で `javascriptreact` `typescriptreact`）の 8 行（html・php・xml・markdown・vue・svelte・javascriptreact・typescriptreact）で、行ごとに `features=emmet` のほかに要るスイッチを持つ（markdown は `emmetmarkdown`、vue は `emmetvue`、svelte は `emmetsvelte`、2 つの react は `emmetjsx`）。`Language` の値と言語の表は足していない。`.js` `.ts` の文書は表に無い（F1 も広げない）。Tab・Ctrl+E・`Ctrl+Y ,` は `emmet_key_language` の 1 本、F1 は表の全部でスイッチに依らない（今までどおり）。
2. **切り替えは `features=` の名前 3 つ（設定の版を上げない・D91）。** `emmetjsx`（既定オフ）・`emmetvue`（既定オン）・`emmetsvelte`（既定オン）。`EditorFeature` の最後（`close_tag` の後ろ）に 3 値・`feature_costs` は `listed`・設定の面は編集の節の `emmetfirst` の後ろ・`:set` の真偽の option も同じ名前。名前の無い古い設定ファイルは表の既定で読み、既定と違うときだけ `emmetjsx` `no_emmetvue` `no_emmetsvelte` を書く。
3. **出力の形 `jsx`（`EmmetSyntax` に 1 値）。** 期待値は上流 2.4.11 の `expand` の syntax `jsx` の出力（決定 2）。`class` → `className`・`for` → `htmlFor`（`[class=…]` と別名 `label` の `for` も）・続けた印 `..a` → `styleName={styles.a}`（名前が `/^[a-zA-Z_$][\w_$]*$/` でないか予約語なら `styles['a b']`・上流の markup.valuePrefix）・`##a` → `id={a}`・印の直後の `{式}`（`.{cls}` → `className={cls}`）・大文字で始まる部品の名前 `Foo.Bar.Baz`（`Foo.bar` の `bar` はクラス）。読むのは `emmet_parsed(…, EmmetSyntax::jsx)` だけで、別名の表の値は html として読む（上流の parseSnippets と同じ）。空要素の閉じ方だけは上流の `expand` の既定（syntax `jsx` は `html` の `<br>`）ではなく、VS Code が jsx に渡す `output.selfClosingStyle: 'xhtml'`（`extensions/emmet/src/util.ts` の `getEmmetConfiguration`）の `<br />` にした（依頼書の「自己終了 `<br />`」・JSX では `<br>` は構文の誤り）。期待値はこの 1 つの設定を足した上流の出力で、設計席の確認を待つ。
   - 属性の値 `{式}`（`[href={url}]`）は上流ではどの syntax でも引用符の代わりに `{ }` で書く（valueType `expression`）。段 1 は html でも `href="{url}"` と書いていたので、上流に合わせて全部の形で直した（段 1〜2e の期待値は 1 件も変わらない・試験に html と xml の 16 件を足した）。まとめ方も上流どおり（class は最初の物の印と式のまま値をつなぐ・ほかは後の値でどちらかが式なら式）。
4. **JSX・TSX の Tab の線（D184・VS Code と同じ・案 A）。** VS Code（commit `66c071268b3393fa6cf8b093c3ec88d342594911` の `extensions/emmet/src/abbreviationActions.ts` の `expandEmmetAbbreviation` と `isValidLocationForEmmetAbbreviation`・`util.ts` の `getEmmetMode` と `getEmmetConfiguration`、vscode-emmet-helper の commit `d0bd6dd63dc4b9da2816d892a24f3277d78e75da` の `src/emmetHelper.ts` の `isAbbreviationValid` と `jsxAbbreviationStartRegex`）をソースで読むと、JSX の文書にも HTML の木と同じ遡りを掛け、遡って `<` にも `>` にも当たらなければ広げる（`const x = foo|` → `<foo></foo>`・`console.log|` → `<console className="log"></console>`）。JSX だけの区別は記法の頭に `{` を許さない 1 つだけ。VS Code の実機では確かめていない（HTML の木 `@emmetio/html-matcher` が JSX の閉じていない `<ul>` をどう読むかも）。採用案 §2 の 25 行（`const x = foo|` は広げない）と食い違ったので hide に確かめ、D184 で VS Code と同じ線（案 A）に決めた（設計席のおすすめはタグの終わりの `>` の後ろだけの案 B だった）。遡りは html と同じ 1 本（`EmmetTab.cpp` の `location_valid`・JSX のための旗や分岐は持たない）で、`<` にも `>` にも当たらない所と遡る字が空白だけの所は広げる（`const x = foo|` → `<foo></foo>`・`console.log|` → `<console className="log"></console>`・マークアップの外の行頭の `ul>li*3|`・`const f = () => li|` → `<li></li>`）。D184 の 4 例はどれも上のソースから一意に決まる（4 例とも文書にタグが無ければ `currentNode` が無く、遡りの始まりは文書の頭・`=>` の `>` は `=` の後ろなので飛ばす）。JSX だけの違いは頭の `{` を断る所と厳しい線の部品の名前。それ以外の線（`<` の前の空白・開きタグの中・`<?`・字句器のコメント（JavaScript の `/* */`）・頭の `{`）は html と同じ道。厳しい線（`emmetstrict`）は html と同じ線（行の頭か `>` の直後だけ・コードの文の途中の `const x = foo|` は Tab）で、ただの名前に大文字で始まる部品の名前（`MyCard`）を足した。Ctrl+E・`Ctrl+Y ,`・F1 は使う人が名指しで頼む道なので、Tab の線を掛けない（`emmetjsx` を入れた JSX の `const x = foo|` の Ctrl+E は `<foo></foo>`）。
5. **Vue・Svelte はテンプレートの部分だけで Tab。** 出力は html の形（上流の syntax `vue` の `..a` → `:class` と `svelte` の `jsx.enabled` は入れていない・依頼書の「HTML の形」）。2 つの言語には字句器が無いので、Tab の場所は `core::markup_section_place` が、キャレットの手前で最後の区画のタグ（`core::markup_section_mark`・`<script` `<style` の開きは embedded、`</script` `</style` は text・大小を問わない）を本文の片（`TextBuffer::segments`）から後ろへ探して決める。行を写さず（`<` ごとに名前の分の最大 16 バイトだけを写す）、巨大な行も写さないので、遡りに上限を持たず文書の頭まで見る（上限で答えが変わる形にしない）。呼ぶのは Tab の Emmet（`ShiftIndent` と補完の面の Tab が読む `emmet_tab_span`）の安い断りの後だけで、打鍵の道には載らない（#2448 のレビュー）。Svelte は頭の `{` が式（`{count}`）なので、jsx と同じく頭が `{` の記法を Tab で断る（`EmmetTabRequest.brace_expression`・`<p>{count}|` の Tab は字下げ・`span{x}` は広げる）。Vue の `{x}` は Vue の記法でない（Vue の式は二重の波括弧で書き、`{{` で始まる記法は既に断る）ので html のまま広げる。`<script>` `<style>` の中の Tab は字下げ。コメント（`<!--`）は字句器が無いので、同じ行の遡り（`<` の前の空白）で断る所だけ。Ctrl+E・`Ctrl+Y ,`・F1 は場所を見ない（HTML の `<script>` の中と同じ・依頼書の「`<script>` `<style>` の中では広げない」は Tab の線だけに当てた）。
6. **閉じタグ（ADR 0209）の対象は広げていない**（D180 の 2）。
7. **試験。** `nib_tests --emmet` の `EmmetJsxTests.cpp`: 上流の jsx の出力 91 件（名前の無い印 `div..` `div##` `Foo.` `Foo.Bar.` と `p..a..a` を含む）（`select:d` はこの段では断り、#2431 の追補で広げるようにした）と `{式}` の値の 16 件・html と xml は jsx の記法を読まない事・JSX・TSX の Tab の表 14 行 `jsx_tab_cases`（既定は VS Code の線・厳しい線・`emmetjsx` を切った Tab は 1 バイトも変わらない）・純関数の線・Ctrl+E と F1 と `.js`・Vue と Svelte の表 18 行（テンプレート・`<script>`・`<style>`・コメント・開きタグ・区画のタグの大小・Svelte の `{式}`・マルチバイトの字のある行）と 60 行を遡る区画・片をまたぐ区画のタグ・スイッチ・`Ctrl+Y ,`（`no_emmetvue` では広げない）。VS Code の線は `@emmetio/html-matcher` 0.3.3 に VS Code の `getFlatNode` と遡りの写しを掛けて 20 例を確かめ、表の 206・208・212 行を含めて Nib と同じ答えだった（閉じの無い節の `!close` で断るのは開きタグの中だけで、Nib も断る）。

限界: VS Code と同じく、JavaScript のコードの中の語（`const x = foo|`・`console.log|`）も Tab で広げる。字下げのままにしたい人は `emmetstrict` を入れる（行の頭の記号を含む記法 `console.log|` は厳しい線でも広げる）。遡りは字だけを見るので、文字列の中の `>`（`const s = "<p>" + em|`）や TypeScript の型引数の `>`（`const list: Array<string> = foo|`）の後ろも広げる。VS Code の実機では確かめていない（HTML の木 `@emmetio/html-matcher` が JSX の閉じていない `<ul>` や前にある部品をどう読むかで、遡りの始まりが変わり得る）。JSX の `{/* */}` の中は字句器のコメントの所だけ断る。Vue・Svelte の `<template>` の外のマークアップの所・`<svelte:head>` の中も text として広げる。字句器が無いので、コメントの中の `<script>` `<style>`（`<!-- <script> -->`）も区画のタグと読む。JSX の厳しい線は大文字で始まる語（`<p>Hello|`）を部品の名前として通す。行頭のメソッドの続き `.then|` は `<div className="then">` に広がる（VS Code も記法 `.then` を正しいと読み、手前に `<` も `>` も無いので広げる・厳しい線でも行の頭なので広げる）。

## 追補（2026-12-25・#2473・#2321 の段 2d・選択を包む）

段 2 の採用案（`docs/design/2026-12-17-emmet-keys.md` の §7 の 2d）を入れた。期待値は決定 2 のとおり上流 2.4.11 の `expand` の出力（`text` に行の列を渡した物）。

1. **展開は `emmet_expanded` の 1 本のまま、頼みに包む行 `EmmetRequest.wrapped` を足す。** 空なら今までの展開で、包む文字を置くのは解く段（`EmmetResolve.cpp`・途中の値は `EmmetUnrolling`）だけ。上流の `convert` と同じ順で、(a) `$#` は一番内側の暗黙の回数の行（外なら全部の行）、(b) 数の無い `*`（`EmmetNode.implicit`）は空白でない行の数だけ回し、中に `$#` が無ければ写しごとの一番深い節の文字の終わりに行を足す（最初の暗黙の回数だけ・2 つ目の `p*` は回るだけ）、(c) どちらも無ければ最後の一番深い節に全部の行を足す。包まない展開の `$#` は上流と同じく空で、`.a$#` の `#` を id と読まない（今までは `1` と `#`）。`li*` を包まないときの 1 回は変えない。
2. **包む文字は字のまま。** `\` `$` `{` `}` を逃がした形で木に置くので、選んだ `${1}` や `$` は跳び先にも番号にもならない。本文の中の改行は書く段が文書の改行と今の字下げにする（上流の `pushString`・空の行にも字下げが付く・要素と属性の名前に置いた `$#` の改行も同じ）。
3. **href の自動は `core::emmet_href` の 1 本。** 上流の `insertHref` の写しで、(c) の道で包んだ節の名前が `a` のときだけ（`a*` と `ul>li*>a` では上流も埋めない）。URL はそのまま、`www.` `ftp.` は `http://` を足し、メールは `mailto:`、ほかは空の値（跳び先にならない）。書いた `href` の値は残す。
4. **複数行を包むときは行内の要素もいつも行を分ける。** VS Code の `wrapWithAbbreviation`（commit `66c07126` の `abbreviationActions.ts`）が複数行のときだけ渡す `output.inlineBreak: 1` と同じ（無いと `span*` の結果が 1 行につながる）。jsx の `<br />`（段 2f）と同じく、VS Code が渡す設定を足した上流の出力を期待値にした。
5. **包む区間と行は core の純関数（`EmmetWrap`）。** VS Code と同じく、2 行目以降の行頭で終わる選択は前の行の終わりまで、1 行目の字下げは区間から外す。基準の字下げは 1 行目の行の字下げで、2 行目からは同じ頭だけを外して深い字下げを残す。2 行以上なら行の終わりの空白を落とす。VS Code は 1 行目より浅い行を前の行とつないで 1 つの `<li>` にするが、Nib はどの行も 1 行と数える。
6. **操作 `wrap_abbreviation`「Emmet で包む」と入力行「包む省略記法: 」。** 操作は `EditorOperation` の末尾に 1 値・鍵なし（両方のモードの F1 の一覧）。意図 `WrapAbbreviation` が入力行（名前の変更と同じ `SearchLine` の 1 本・`InputLinePrompt::wrap_abbreviation`）を空で開き、確定が今の選択を 1 回の `replace`（`EditBoundary::separate`）で包む。通常モードは展開と同じ `expand_emmet` で跳び先を巡り、Vim は VISUAL（字）と VISUAL LINE から包んで NORMAL に戻り、最初の跳び先に置く（穴埋めは始めない）。言語は `emmet_languages` の表の全部で、スイッチには依らない（F1 の展開と同じ）。
7. **包まない所は入力行を開かずに 1 行知らせる。** 選択が無い・Vim の NORMAL と INSERT・矩形（VISUAL BLOCK・1 つの区間で表せず、包み方が決まっていない）・表に無い言語・Vim のマクロの録画中（`Ctrl+Y ,` と同じ文 `notice_emmet_recording`・包みは録画に載らないので、録った鍵の再生と食い違わせない）・1 MiB を越える選択。全面のプレビューの間は開かず、開いた後に全面へ入った確定も断る。Esc と空の省略記法は何も変えず、読めない省略記法は 1 行知らせて本文と選択を残す。
8. **上限。** 置いた包む文字の合計が `emmet_output_limit`（1 MiB）を越えれば解く段で断る（`p{$#}*9999`）。書く段は改行ごとにも同じ上限を見る。出力の下限 `emmet_output_floor` は、消え得る字に `#` `@` `^` `-` を足した（`$#` と `$@-` は書かれない）。
9. **上流に合わせた直し。** 要素の文字が塊の要素のタグで始まるかは上流の `htmlTagRegex` のとおりに読む（`<!--` と `</p>` は当たらない・名前の大小を問わない）。包む文字で起きやすくなるので同じ PR で直した。
10. **試験。** `nib_tests --emmet` の `EmmetWrapTests.cpp`（上流の出力 227 件 `EmmetWrapCases.hpp`・`$#`・上限・区間・行の分け方）と `EmmetWrapCommandTests.cpp`（通常モードの表・Vim の表・undo 1 回・跳び先・Esc と読めない記法・断る所・全面のプレビュー）。道具は `D:/NeNeNib/scripts/20261225/emmet-2d-expectations.py`。

限界: VS Code は、選択が無ければキャレットの行を包み、選択の端がタグの中にあればその要素の全体へ広げ、打つ間に結果を見せる（どれも入れていない）。上流と同じく、`a` で複数行を包むと、1 行目が URL で空白を含まなければ改行ごと `href` に入る。`.` は包むのを繰り返さず、`gv` は包む前の選択を覚えない（VISUAL を engine の外で終える・整形と同じ）。マクロの録画中は包めない。`li*3.x` などの上流だけが読む記法は次の追補（#2431）。

## 追補（2026-12-25・#2431・包まない展開を上流の記法にそろえる）

#2473 の独立レビューが挙げた「包まない形で上流と違う記法」と、回数の後ろの修飾を直した。期待値は決定 2 のとおり上流 2.4.11 の `expand` の出力。

1. **回数はどこにでも書ける。** `li*3.x` `li*3#a` `li*3[x]` `li*3{t}` は `li.x*3` などと同じで、最後に書いた回数が勝つ。群の回数は `)` の後ろだけ。`li/*` のように `/` の後ろの回数も読む。
2. **演算子の無い続きは兄弟。** 2 つ目の `{ }`（`p{a}{b}`）と `)` の後ろの名前は、`+` があるのと同じに読む。
3. **名前の無い属性と真偽の印。** `[]` と `["a"]` は節を要素にするだけで書かない。`[x.]` は値の無い属性、`[!x]` は値があるときだけ書く属性。`[a=]` は値の無い `[a]` と同じ。値の中の `[ ]` `{ }` は入れ子で数える。別名の表の 9 つの名前（`select:d` `select:disabled` `btn:d` `button:d` `button:disabled` `fst:d` `fset:d` `fieldset:d` `fieldset:disabled`）は断るのをやめ、上流と同じに広げる。
4. **穴と変数は `EmmetField` の 1 本で読む。** `${1}` `${1:x}` のほか、`${lang}` `${locale}` `${charset}` `${indentation}` `${newline}` は上流の既定の値、表に無い名前 `${foo}` は名前の字、`${}` は空。`$${1}` は番号と `{1}`。穴の仮の値は字のまま書く（中の `$` `$#` `${lang}` `\` を読まない・上流の Field）。
5. **名前の無い文字の節の子。** `{a}>p` は、文字に穴があれば最初の穴に子を入れ、無ければ文字の後ろに子を並べる。`c>p`（コメントの別名）も同じ道で中に入る。
6. **名前の字。** `w-1/2` の `/` と `Ä Ö Ü ä ö ü` を上流と同じく名前に数える。

**突き合わせ。** 乱数で作った省略記法を上流・main（`26bd25b7`）・この枝の 3 つで展開して比べた（道具 `D:/NeNeNib/temp/2431/fuzz.py`・html と jsx と xml・種ごとに 60,000 件）。main で上流と同じだった形がこの枝で違った物は 0 件。「狭い」は文書にある記法だけ、「広い」は字と印を乱雑に混ぜた物。

| 種 | main が同じ | この枝が同じ | 数の無い `*` | 別名の class の重なり | 属性の中の `)` | 跳び先 64 超 | ほか |
|---|---|---|---|---|---|---|---|
| 狭い（101） | 19,146 | 45,820 | 14,098 | 78 | 0 | 1 | 3 |
| 狭い・数の無い `*` を除く（102） | 27,848 | 59,717 | 0 | 265 | 0 | 16 | 2 |
| 広い（101） | 16,997 | 42,877 | 16,531 | 60 | 524 | 1 | 7 |
| 広い・数の無い `*` を除く（102） | 23,410 | 57,817 | 0 | 236 | 1,925 | 12 | 10 |
| 包む・広い（103） | 32,427 | 57,656 | 0 | 238 | 1,804 | 271 | 31 |
| 包む・狭い（104） | 51,233 | 59,408 | 0 | 245 | 0 | 305 | 42 |

包む 2 行は main に包む形が無いので、#2473 の枝（`561e07db`）を「main」の代わりにした。「数の無い `*`」は、`*1` に置き換えると違いが無くなるか、ほかの列（class の重なり・`)`・64 超）だけになる事を同じ道具で確かめてから数えた。「ほか」は自動の仕分けに当たらなかった物で、`!` を含まない分を全部読むと (vi) の全角の空白と `styles.a$` だけだった。`!` を含む分は (ii) の形が重なった物と見て、1 件ずつは読んでいない。

上の表の種は、仮の値に `$` を書いた形（`${1:$#}` `${2:a$}` `${1:${lang}}`）を作っていなかった。それを足した道具（`fuzz_final.py`・種 201〜206・15,000 件ずつ）で流し直し、上流が書ける形で前と同じだったのに崩れた物は 0 件。main と上流がどちらも断り、今は読む形が 141 件あり、全部 `$${2:a$}` の形（(v) の `{a{$}b}` と同じ、波括弧の中の `$`）だった。この類では main が別の字を書いていた物も変わる（`p{$${2:a$}}` は main が `<p>1a1</p>`、今は `<p>01{2:a1}</p>`、上流は断る。独立レビューの乱数 40,000 件で 249 件）。上流が書く隣の形と揃う向きなので、そのままにする。

**残した違いと理由。**

- (i) 包まない `li*`: 上流は空の文字を足すので、中の跳び先が無くなり `c*` と `!*` は中身が空になる。使う人に得が無いので、1 回として読む今の形のまま。
- (ii) 頂の節が 2 つの別名（`!.a.b`）: 上流は同じ属性の物を 2 つの節で共有して書き換えるので、class が `a b b` のように重なる。写さない。
- (iii) 引用符の無い属性の中の `)`（`[(click)=x]`）: 上流は `)` を `}` と書く（閉じの字の取り違え）。Angular の記法が壊れるので写さない。
- (iv) 跳び先が 64 を越える出力: 字は同じで、Nib は跳び先を持たない（段 1 の上限）。
- (v) 受ける範囲の違い: 上流が断る `[t=it's]` `[a=x=y]` `{*a}` `[a=*]`・二重の波括弧で囲んだ `$`・`{a{$}b}` `{${1x}}` `[a)=b]` `p+$#` は今までどおり読む。上流が読む閉じていない `p{a` `p[a`（段 1 の決め）と `()` `()+p` `(a]b` は断る。
- (vi) ごく小さな残り: `li*3/2`・名前に穴を書いた `[${1}]`（上流は `}` を落とす）・`[a=b"c"]`（上流は後ろを落とす）・子を入れた穴の直後の `\ ` と全角の空白（上流は落とす）・包んだ文字が `$` で終わる jsx の `..a$#`（上流は `styles.a$`、Nib は同じ意味の `styles['a$']`）。

**包んだ本文が消えない事（レビューの M1）。** 最初の版は `p{${1:$#}}>b` で包むと、仮の値の `$#` を「置いた」と数えた後に子が仮の値を消し、選んだ文字が無くなった。仮の値を字のまま写すように直した。`$#` を置ける場所（要素と属性の名前・引用符の有無と式の値・文字・仮の値・変数・繰り返しと組の内外）を乱雑に組んで包み、選んだ行が出力に残るかを上流と比べた（道具 `D:/NeNeNib/temp/2431/loss.py`）。80,000 件（種 11・12）のうち、Nib だけで消えた物は 0 件、上流と両方で消えた物は 763 件。 両方で消える形を縮めると、次の 3 種類だけだった。どれも上流が書かない属性に置いたときで、上流と同じままにする。

- 値の無い `!` の属性の名前: `[!$#]`
- 引用符だけの、名前の無い属性: `["$#"]`
- 同じ名前の属性を後で書き直した物: `[t=$# t=1]` `[t=$#][t]` `#$##x`

**Tab で広がる場面（レビューの M2）。** Tab の判定（`EmmetTab.cpp`）は変えていないが、読める記法が増えたので広がる場面も増えた。HTML の文章の `and/or` `km/h` `n/a` `path/to/file` `w*h` `price*2.5` `img/logo.png` の後の Tab は、前は字下げ、今は展開になる（`and/or` → `<and>` と `<or></or>`）。VS Code に合わせる D177 のとおりなので、このままにする。`emmetstrict` では、文の途中の語と、記号と数えない `/` だけの語（行の頭の `and/or`・`>` の直後の `n/a`）は字下げのままで、行の頭か `>` の直後の `w*h` `price*2.5` `img/logo.png` は広がる。`foo(bar)` は `stray_parens` が断るので、今までどおり字下げ。

**試験。** `nib_tests --emmet` の `EmmetFormTests.cpp`（上流の出力 162 件 `EmmetFormCases.hpp`・残した違いのうち 10 件・出力の下限）。断る事を期待していた別名の行（`EmmetTests.cpp` の `refused_snippets` と `EmmetJsxTests.cpp` の `select:d`）は、上流の出力の行に置き換えた。仮の値と、`$#` を 27 か所 × 14 の形に置いて本文が残る事は `EmmetWrapTests.cpp`、`/` と `*` を挟む語の Tab は `EmmetTabTests.cpp` の表の 123〜131。道具は `D:/NeNeNib/scripts/20261225/emmet-forms-expectations.py`。

限界: `lorem` と BEM は範囲の外のまま。

## 追補（2026-12-27・#2507・「Windows に合わせる」の INSERT の Ctrl+E）

施主決定 D189 の (1)。「Windows に合わせる」（ADR 0210）を選ぶと Ctrl+Y がやり直しになり、`Ctrl+Y ,` が打てない。その人だけ、D133 の 2 の例外として Vim の INSERT の `Ctrl+E` で展開する。「Vim に合わせる」と、まだ答えていない人のキーは変えない。

1. **キーは操作の表の 1 行。** `{expand_abbreviation, vim_windows_insert, Ctrl+E}` をキーの無い行の前に置く。`vim_windows_insert`（Vim のモードで答えが `windows`・INSERT のときだけ効く）は ADR 0210 の 2026-12-27 の追補。NORMAL と VISUAL の Ctrl+E は表に当たらず、今までどおり画面の送り。F1 の一覧は、INSERT から開いたときだけ `Ctrl+E` を見せる（NORMAL から開いた一覧では働かないキーなので見せない）。
2. **取る場面は `Ctrl+Y ,` と同じ 1 本。** 場面の条件は `vim_emmet_ready`（INSERT・矩形の INSERT でない・変換中でない・補完の面が無い・`map` の左辺とエンジンの待ちが無い・再生の中でない）、展開は `expanded_abbreviation`。`,` とキーの両方が `vim_emmet_expanded` を通る。REPLACE も同じ道なので `Ctrl+Y ,` と同じ結果になる。補完の面が見えている間の Ctrl+E は、窓が先に面へ渡して閉じる。
3. **取らないとき・展開できないときは何もしない。** `Ctrl+Y ,` の `,` は字として残るので知らせを出さない。Ctrl+E も知らせを出さない。言語が表に無い・`no_emmet`・場面が違うときは `takes_operation_key` が偽を返し、窓は意図を送らない。
4. **録画中は `Ctrl+Y ,` と同じ 1 行を知らせて広げない。** 一覧から選んだ展開（段 1 の決定 6）は録画中も広げるので、意図 `ExpandAbbreviation` に出どころ `OperationOrigin{list, key}` を足して分けた。窓は `run_operation_key` の 1 か所で `key` を付ける。Ctrl+E はエンジンを通らず録画にも載らないので、再生でも何も起きない。`.` と `u` は `Ctrl+Y ,` と同じ。
5. **試験。** `nib_tests --emmet` の `EmmetVimKeyTests.cpp` の後半（展開・`u`・REPLACE・取らない 7 つの場面・`no_emmet`・ほかの答え・面・変換中・録画と再生・`.`）、`--vim-keys-question`（表の行が効くモードと答え・問いの 9 行に入らない・一覧のキー）、`nib_window_tests --vim-keys-question`（面が見えている間だけエンジンへ渡る）。

限界: `imap <C-e>…` は、面の無い INSERT の Ctrl+E がもともと `map` の表に届かないので、今も効かない。キーを変える仕組みは #2511。

## 追補 2（2026-12-27・#2509・選択なしの「Emmet で包む」は今の行）

施主決定 D188 の (2)。2026-12-25 の追補（#2473）の決定 7 のうち「選択が無い・Vim の NORMAL と INSERT は断る」をやめる。動きは VS Code の `extensions/emmet/src/abbreviationActions.ts` の `wrapWithAbbreviation`（2026-12-27 の `main`・そのファイルの最後の commit `0cff08fc`・公開版は 1.151.1）と、同じ頼みを渡した `emmet` 2.4.11 の `expand` の出力で決めた。VS Code を動かして確かめてはいない。

1. **包む区間は core の純関数 `emmet_wrap_line`。** キャレットの行の、行頭の字下げと改行を除いた中身。行の終わりの空白は VS Code と同じく残す。選択があるときの区間と出力は変えない。
2. **空の行は空のタグ、空白だけの行は字下げを残して空のタグ。** 空の行は `<div></div>`、Tab 1 つの行は `（Tab）<div></div>`。VS Code は空白だけの行の全部を置き換えて空白をタグの中に入れる（`<div>（Tab）</div>`）。Nib は、ほかの行の「行頭の字下げは残す」と揃えるため変えた（施主の決め・2026-12-27）。2 行目からの字下げも、その行の字下げを基準にする。空白だけ・空の行の `li*` のように結果が空になる形は、上流が例外で止まり本文を変えないので、読めない省略記法と同じ 1 行を知らせて何もしない。字下げに数えるのは半角の空白と Tab（全角の空白は中身）。
3. **Vim の NORMAL と INSERT も今の行。** VS Code には Vim のモードが無く、選択の有無だけで決まるので同じにする。NORMAL は VISUAL と同じく NORMAL のまま最初の跳び先に置く（打ちかけの命令は Esc の道で取り消す）。INSERT は INSERT のまま、F1 の展開と同じく跳び先を巡る。矩形（VISUAL BLOCK）と録画中は今までどおり断る。断る矩形は選んでいる間だけで、矩形の INSERT（`<C-v>jI` など）の途中に F1 から包むと断らずに今の行を包み、その後に Esc しても、打った字は残りの行に写らない（F1 の展開と同じ動き・限界）。
4. **表に無い言語は断る。** VS Code は CSS などのスタイルの文書だけを断り、ほかの言語は `html` として包む。Nib は選択があるときと同じ表（`emmet_languages`）のまま。
5. **文。** 使わなくなった `notice_wrap_visual_only` を 3 列から消した。`notice_wrap_selection` は、行頭の字下げだけを選んだときのために残る。
6. **試験。** `nib_tests --emmet` の `EmmetWrapCommandTests.cpp`（行の表 14 行・結果が空になる形・NORMAL と INSERT・断る所）と `EmmetWrapTests.cpp`（区間・空の行の跳び先）。
7. **空の行を包んだ後のキャレットはタグの中**（施主の決め・2026-12-27）。空の行と空白だけの行を包むと、上流の出力は空の要素に跳び先を置かない（包む文字が空でも「文字のある要素」になる）ので、そのままではキャレットが閉じタグの後ろに来る。書く段は、包む行が空の 1 行だけ・ほかに跳び先が無い・空の要素が 1 つだけのとき、その要素の中の位置を `EmmetExpansion` の `blank` に返し、controller（`wrapped_expansion`）がそこを跳び先にする（`<div>|</div>`・`ul>li` は `li` の中・`a` は `<a href="">|</a>`）。書く字と `stops` は上流と同じままで、上流の出力の表（227 件）は変えない。空の属性など上流の跳び先があればそこへ行く。Vim の NORMAL は字の上に乗るので、閉じタグの `<` の上に来る（`i` で中に打てる）。中身のある行と、選択を包んだ形は変えない。

VS Code と違う所は 2 の空白だけの行と、次の点。VS Code は、選択が無くてもキャレットが開きタグか閉じタグの中にあれば、行ではなくその要素の全体（複数行でも）を包む。Nib は hide の決め（今の行）のとおり、いつも行だけを包む。キャレットが `<ul>` だけの行にあれば、その 1 行だけが `<div>` と `</div>` の間に入る（`<ul>` は塊の要素なので、上流と同じく行を分ける）。

限界: 空の要素ができない形（`div{x}`）は結果の終わり。空の要素が 2 つ以上の形は追補 3。

## 追補 3（2026-12-29・#2551・空の要素が 2 つ以上なら最初の中）

施主決定 D200。空の行と空白だけの行を包んで空の要素が 2 つ以上できたら、キャレットは文書の順で最初の空の要素の中（`p{$#}*2` は `<p>|</p>` の中・`ul>li{$#}*2` は最初の `<li>` の中）。`p*2` は先の要素の跳び先で前からこうなる。`p{$#}+p` のように上流の跳び先が後ろの空の要素の中にある形も手前へ移し、その跳び先は持たない（Tab では移れない）。属性の跳び先（`p{$#}+a`）は追補 2 の 7 のとおり残す。書く字と上流の出力の表は変えない。
