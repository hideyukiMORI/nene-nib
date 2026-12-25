# ADR 0196 — Vim の字下げの値（shiftwidth・expandtab・shiftround）は窓の記憶の 1 組を engine が view で受け、`>` `<` と autoindent は「桁 → 作り直し」の 1 本を共用する

- 状態: 提案（段 1 の実装は #2088。値の置き場・保存・推し当て・`softtabstop`・`tabstop` は hide が 2026-12-01 に決めた（下の「決めた」の節）。入れるのは次の段から）
- 日付: 2026-12-01
- Issue: #1991（親）・#2088（段 1）・下調べ `D:/NeNeNib/outputs/20261201/plan-vim-indent-1991.md`（main `8232f90f`・本物の Vim 9.1 の実測 1,719 件は `D:/NeNeNib/temp/a3-1991/`）と ADR の下書き `D:/NeNeNib/outputs/20261201/adr-draft-vim-indent-settings.md`
- 前提: ADR 0012（oracle と fixture）/ 0015 の決定 11（`>` `<`）/ 0019（`VimEditorView`）/ 0034（仮想桁）/ 0035 の追補 #1042（矩形の `>` `<`）/ 0045（Tab の止まり）/ 0159 の決定 7（文書の上限・#1341）/ 0170（設定の版）/ 0193 の決定 7・8（`indent_cells` と推し当て）
- 規則: D82 / D91、ARC-001 / ARC-012、CPP-002 / CPP-003 / CPP-011、CNF-010

## 文脈

Vim の字下げは幅 8 の Tab に固定してあった。`vim_shift_width` と `vim_tab_stop` は `src/core/VirtualColumn.hpp` の定数で、`>` `<`・矩形の `>` `<`・autoindent の作り直しは noexpandtab の形だけを書いていた（ADR 0015 の決定 11）。`:set sw=` `ts=` `expandtab` は「今の値と同じなら受け、違えば断る」（#1561）。4 桁の空白で字下げしたコードで `>>` を打つと 8 桁動いて Tab が入る。hide は 2026-11-23 に「次の列に入れる」と決めた。

下調べで分かったこと。

- 本物の Vim の既定（`sw=8 ts=8 sts=0 noet nosr`）は、今の Nib の固定値と全部同じ。既定を変えなければ、既存の fixture は 1 件も動かない。
- Vim の字下げは、`>` `<` も autoindent も「桁の数を数えて作り直す」形で、noet なら `ts` ごとの Tab と残りの空白、et なら全部空白になる。`shiftround` は行単位の `>` `<` だけに効き、矩形の `>` `<` には効かない。
- `sw=0` は `ts` に従う。負の `sw`（`sw=-1`・`sw-=100`）と 32 ビットの long に収まらない `sw=2147483648` は E487 で断ったうえで、sw を `ts`（8）に置き直す（`check_num_option_bounds`）。数でない値（`sw=` `sw=4x`）は E521 で、値は変えない。Windows の Vim 9.1 は `sw=99999999999` を 32 ビットで巻いた 1215752191 として受ける（Nib は 2147483647 を超える数を E487 の形で断って 8 に戻す・ここだけ Vim と違う）。
- `sw` `et` を読むのは本文を書き換える engine の関数 5 つ（`shifted_line` `shift_fits` `blank_between` `shifted_block` `auto_indent_of`）と言語サーバーの整形の値だけで、表示と仮想桁には響かない（#2194 で関数の名前と数が変わった・下の追補）。

値をどこに持つか（窓全体か文書ごとか）・保存するか・推し当てを効かせるかは hide の 5 問（下調べ §6）で決める。段 1 は、その答えに依らない部分だけを入れる（答えは下の「決めた」の節・次の段で入れる）。

## 決定（段 1・#2088）

1. **値は core の `VimIndent{shift_width, expand_tab, shift_round}` の 1 組。** 既定は本物の Vim の既定（`sw=8`・`noexpandtab`・`noshiftround`）で、今までの固定の振る舞いと同じ。1 段の桁は `vim_shift_columns`（`sw=0` は `vim_tab_stop`）の 1 本で、読む側で 0 を読み替えない。
2. **持つのは application の窓の記憶の 1 組（`EditorState::vim_indent()`）。保存しない。** 窓に 1 つで、タブの切り替えでは変わらない（`display_language` と同じ置き方）。`settings.v6` にも `settings.v7` にも鍵を足さない・設定の codec と設定の画面に触らない・一覧 `session.v2` と自動退避にも書かない。起動し直すと既定に戻る（段 1 の限界）。
3. **engine は値を `VimEditorView.indent` で受ける**（`autoindent` と同じ道・新しい経路を作らない）。controller が view を作る 1 か所（`EditorControllerVim.cpp`）で `state_.vim_indent()` を写す。engine は設定も窓の記憶も知らないまま。定数 `vim_shift_width` は既定値の名前としてだけ残り、engine の関数は読まない。
4. **`>` `<` と autoindent は「桁 → 作り直し」の 1 本を共用する。** 桁の数から字下げのバイト列を作るのは `vim_indent_text(桁, indent)`（noet は `ts` ごとの Tab と残りの空白、et は全部空白）で、`shifted_line` と `auto_indent_of`（#2194 で `opened_indent` に置き換え・下の追補）がここを通る。矩形の `>` が割った空白を作り直す `blank_between` も et なら全部空白にする。
   - `shiftround` は行単位の `>` `<`（`>>` `<<`・VISUAL の `>` `<`・`>ip` など）だけに効く（Vim の `shift_line` の round: 今の桁を sw の倍数へ丸めてから残りの回数ぶん動かす。`<` は端数があれば丸めが 1 段に数える）。矩形の `>` `<` には効かない（実測）。
   - 行単位の `c`（`cc` `S`）が残す 1 行目の字下げは今までどおり元のバイトのまま（実測・設定に依らない）。
   - 回数つきの INSERT（`3o` `3A<CR>…`）が 2 周目からを流し直す view（`replayed_rounds` の `replay_view`）にも `indent` を写す（#2091 のレビュー M2）。
5. **文書の上限（#1341）。** VISUAL と矩形の `>` は、作る前の見積もり `shift_fits` で noet なら 1 行に `sw × 回数 / ts + ts + 1` バイト、et なら `sw × 回数 + 1` バイトを数える（`Vj999999999>` は et でも作る前に断る）。行単位の `>` `<`（NORMAL の `>>` `3>>` `>ip` `.` は見積もりを通らない）は、`shifted` が行ごとに**作る前に**「作り直した字下げのバイト数 ＋ 行の残り」を「元の行 ＋ 文書の上限の残り」と比べ、超えるなら確保せずに `too_large` で断る（`:set sw=2147483647 et` の後の `>>` も約 2 GiB を作らない・#2091 のレビュー M1）。et は `<` でも元の Tab を空白に開いて本文を増やす（`\t\t\tx` の sw=4 の `<<` は 4 バイト → 21 バイト）ので、`<` も同じ道で数える。矩形は作った置き換えごとに増えた分を足して見る。
6. **`:set` の表。** `shiftwidth`（`sw`）・`expandtab`（`et`）・`shiftround`（`sr`）を「変えられる」行にし、値は `ExWindowState.indent` から読む（`sw+=` の計算・`et!` `inv` の反転・`?`・`&`・`<` は表の今の読みのまま乗る）。置いた値は `ExResult.indent` に載り、複数の引数の `:set sw=4 et` は左から順に重ねる（`wrapscan` と同じ形）。controller は保存せずに窓の記憶へ写す。数でない値は今の数の option の形（`invalid_argument`）で断る。負・範囲の外の `sw` は Vim と同じく断ったうえで sw を 8 に戻す（答えは sw=8 の `indent` と止まった理由 `stopped` を持ち、controller は値を写してから知らせて断る・`shift_width_refusal`・#2091 のレビュー R3）。`tabstop` と `magic` は今までどおり「同じ値なら受け、違えば断る」。`:` の一覧の候補に `set shiftwidth=` `set expandtab` `set noexpandtab` `set shiftround` `set noshiftround` を足す。`:setlocal` `:setglobal` は今までどおり `:set` と同じに読む（分けて読むのは次の段・決めた 1）。
7. **言語サーバーの整形の値。** `FormattingOptions` の `insertSpaces` は `expandtab`、`tabSize` は expandtab なら `vim_shift_columns`、そうでなければ `vim_tab_stop`（8）を渡す。
8. **通常モード（Vim でないモード）の Tab と Enter は変えない**（D82）。値が効くのは Vim のモードの engine と、整形の値だけ。（D144 と 2026-12-10 の追補 #2250 で改めた: 通常モードの Tab / Shift+Tab / Backspace は VS Code の形で、この値が効く。Enter は変えない）

## 強制

- fixture（`tests/vim/fixtures.json` の `indent-` で始まる 93 件）: `settings` の欄に `set sw=4 et` `set sw=4 noet` `set sw=2 et` `set sw=0` `set sw=4 shiftround` `set shiftwidth=4 expandtab sr` と `set autoindent` を書いて、`>>` `<<`・`3>>`・`>ip`・VISUAL の `>` `<`・`.`・矩形の `>` `<`・マルチバイトの行・autoindent の `o` `O` と Enter（回数つきの `3o` `3A<CR>` も）を本物の Vim と照らす。負の `sw` の後の値は fixture で測れない（Vim は `:set sw=-1` の E487 で後ろの鍵を流さず、`-es` は終了コード 1 を返す）ので、Nib の試験（`verify_ex_set_indent_options`）がレビュー R17 の実測（`D:/NeNeNib/temp/r17-2091/measured.md`）の値を縛る。再生（nib_tests・窓の道・`nib_vim_replay`）は設定の行を `:` の行として流す。既存の fixture の differing は 0 のまま。`NIB_FIXED_SETTINGS` と oracle の測定コードは変えない。
- `:set` の形の表（`tests/unit/ExSetFormTable.hpp`）: Vim 9.1 の実測のまま、Nib が断る形の表から `expandtab` `et` `shiftwidth` `sw` の行を外した（受ける形が実測と一致する）。生成元は `D:/NeNeNib/scripts/20261201/v9/gen_set_forms.py`（#1561 と #1086 の実測を同じ形で合わせ、今の Nib の POLICY を書く。表の行は前の生成物とバイト一致）。
- 文書の上限: `verify_huge_count_shift_refused` の et の組（`V12>` は通り `V13>` は断る・元の Tab を開く分・`V999999999>`・sw=2147483647 et の `>>` `3>>`・et の `<<`）。

## 結果

- `:set sw=4 et` で、`>>` `<<`・VISUAL と矩形の `>` `<`・autoindent が 4 桁の空白で動く。値は窓を閉じるまで。
- `VirtualColumn.hpp` の「shiftwidth は設定にしない」・ADR 0015 の決定 11・ADR 0193 の決定 8 に追補で合わせた。

## 失うもの

- 値は保存されないので、起動のたびに `:set sw=4 et` を打つ（次の段で既定を保存する・決めた 2）。
- `expandtab` でも INSERT の `Tab` キーは Tab の 1 文字を入れ、BS は 1 文字ずつ消す（段 2 の `softtabstop` まで）。
- 4 桁の空白のファイルと Tab のファイルを並べて開くと、どちらかで `:set` し直す（窓に 1 組・次の段で文書ごとの上書きと推し当てを入れる・決めた 1・3）。

## 決めた（2026-12-01・hide・下調べ §6 の 5 問）・次の段で入れる

段 1（この ADR の決定 1〜8・#2088）は保存も推し当ても入れない。次の段は下の答えに従い、入れるときにこの ADR に追補で決定を足す。

1. **値の置き場**: 「設定の既定 ＋ ファイルごとの上書き」。`:set` は今の文書と既定の両方、`:setlocal` は今の文書だけ、`:setglobal` は既定だけを変える。
2. **既定値は今のまま**（`sw=8`・Tab・Vim の既定）。既定は設定の鍵（`settings.v7`・D91）に保存する。
3. **推し当て**（`Document::indent_unit`・ADR 0193 の決定 8）は最初からオン。`>>` と Tab のキーに効き、`:set` で明示した値がいつも勝つ。
4. **通常モード（Vim でないモード）の Tab は今のまま**（Tab の 1 文字・D82）。（D144 と 2026-12-10 の追補 #2250 で改めた）
5. **`tabstop` は後の段で入れる**（表示と仮想桁の索引と速さのゲート）。`:retab` は入れない。

段 2 の `softtabstop` と INSERT の `<Tab>` `<BS>` `<C-t>` `<C-d>`（`KEY_TABLE` に `<C-t>` の 1 行）は、下調べの段の切り方のまま。

## 追補（2026-12-08・#2194 の段 1・INSERT の `Ctrl-t` `Ctrl-d` と `smartindent`）

- autoindent の字下げを作る `auto_indent_of` は消え、`opened_indent`（`src/core/VimStepIndent.cpp`・Vim の open_line の ai と si を 1 か所で決める）に置き換えた。`sw` `et` `sr` を読む engine の関数は `shifted_line` `shift_fits` `blank_between` `shifted_block` `opened_indent` `insert_shifted` `reindented_typed` の 7 つで、どれも桁は `indent_cells`、作り直しは `vim_indent_text`、桁の移し方は `shifted_columns` の 1 本を通る。
- INSERT の `Ctrl-t` `Ctrl-d`（`insert_shifted`）は `shifted_columns` を `shift_round=true` で呼ぶ（Vim の `change_indent(..., round=TRUE)`・`shiftround` に依らず丸める・実測）。
- `smartindent` の 1 段深く・浅くは `deepened` / `shallower` の小さな式（Vim の open_line の did_si と ins_try_si の式・sr なら先に切り下げる）で、`shifted_columns` の丸めとは別の意味（Vim でも別の式）。
- 'smartindent' の値は `VimIndent.smart_indent`（窓の記憶・保存しない・決めた 2 の段で保存を決める）。印（Vim の `can_si` `did_si` `can_si_back` `old_indent`）は `VimState.indent_marks` で、新しい行に入るときの印を作るのは `opened_marks` の 1 本（open_line と行単位の `c` が呼ぶ）。

## 追補（2026-12-09・#2231・字下げをまとめて Tab ⇔ 空白に変える：F1 の操作 2 つと `:retab`）

hide の求め（2026-12-09・「一括でインデントをタブに変更したりスペースに変更したりする機能が欲しい」）で、決めた 5 の「`:retab` は入れない」を改め、1.4.0 に入れる。`tabstop` は今までどおり 8 の固定（`vim_tab_stop`）で、`:retab {N}` の 8 以外は入れない。

1. **作り直しは core の純関数**（`src/core/Retab.hpp`）。Vim の `:retab` の 1 行は `vim_retabbed_line(行, bang, expandtab)`、F1 の操作の行頭の字下げは `indent_reformed(字下げ, IndentReform{form, shift_columns})`、F1 の操作の編集の列は `indent_reform_edits`。`:retab` の Tab の止まりは `vim_tab_stop`、1 文字の桁は `column_advance` を通る（新しい桁の数え方を作らない）。F1 の操作は桁でなく段で数え、数え方は `indent_levels` の 1 本（下の 2）。
2. **F1 の操作「字下げを空白にする」「字下げを Tab にする」**（`EditorOperation::indent_to_spaces` / `indent_to_tabs`・意図 `RetabIndent{IndentForm}`・`EditorControllerRetab.cpp`）。鍵なしで、通常モードと Vim の両方の F1 の一覧に出る。
   - 変えるのは**行頭の字下げだけ**（行の途中の Tab と空白には触らない）。選択があれば選択の掛かる行（Vim の VISUAL は Vim の規則の範囲・矩形は覆う行・選択が次の行の頭で終わるならその行は含めない）、無ければ文書の全部。
   - **段で数える**（#2231 のレビュー M1 の裁定・2026-12-10）。字下げの中の Tab は位置に依らず 1 つで 1 段、空白は並びの位置に依らず全部の数を字下げの幅（`vim_shift_columns`・`sw=0` は 8）で割った商が段で、余りは空白のまま残す（`indent_levels(字下げ, 幅)` の 1 本・Tab の前の空白も同じ数え方・例は scope `--retab`）。Tab にする: 段の数の Tab ＋ 余りの空白。空白にする: 段 × 幅 ＋ 余りの空白。どちらも 2 回掛けても変わらず、空白 → Tab と Tab → 空白の行き来で段の数を保つ（試験で縛る）。
   - **見た目の桁は変わり得る**。Tab の表示の幅は 8 の固定（`tabstop` は入れていない）なので、幅が 8 でなければ Tab 1 つ（表示 8 桁）と空白の 1 段（幅の桁）の見た目が違う（`sw=4` で空白 4 つ → Tab 1 つは 4 桁から 8 桁へ・Tab 1 つ → 空白 4 つは 8 桁から 4 桁へ）。段の数を保つ変換で、Tab の表示の幅を変えられる版（`tabstop`）までの限界。
   - 本文は変わる行の字下げだけを 1 回の置き換え（undo 1 単位）で写し、マークともう 1 つの枠は整形と同じ `FormattingPieces` の道で編集ごとに直す（行コメントの `gc` と共用の `apply_pieces` の 1 本・F1 の操作は `apply_edits_per_piece`、`:retab` は矩形と同じ `VimReplaceBlock` から `apply_block` でここを通る・`u` と `Ctrl-r` も同じ列・ADR 0148 の 2026-12-17 の追補・#2243）。Vim の VISUAL は NORMAL へ戻す（整形と同じ）。キャレットと選択の端は同じ行の同じ所へ写し、字下げの中（頭を除く）にあった端は作り直した字下げの終わりへ寄せる。
   - 知らせは「N 行の字下げを変えました」。変わる行が無ければ本文に触れず（undo の単位を作らず）「変える字下げがありません」。
   - 字下げの幅を読むのは `EditorController::retab_shift_columns` の 1 か所で、値は engine の view・整形と同じ `EditorState::vim_indent()`（正本は `settings.v8` の `shiftwidth`・#1991 の段 A）から読み、幅は `vim_shift_columns` で写す（まとめ枝 58 の取り込みで寄せた）。文書ごとの上書き（段 C）は `vim_indent()` の中で効く値を返す形にし、ここは変えない。
3. **Vim の `:[range]ret[ab][!] [8]`**（`ExLineVerb::retab_lines`・`VimStepRetab.cpp` の `ex_retabbed`）。範囲が無ければ本文の全体（Vim の EX_DFLALL）。振る舞いは Vim 9.1.0004 の実測（`D:/NeNeNib/temp/2231-retab/probe.py`）に合わせる。
   - noexpandtab は Tab を含む空白の並び（行頭・途中・行末）を Tab ＋ 空白に作り直す。`!` は 2 つ以上の空白だけの並びも、短くなるときだけ Tab にする。expandtab は Tab を含む並びを全部空白にする（`:retab!` も同じ）。
   - 本文は変わった行の変わった区間だけを編集の列にして 1 回の効果（undo 1 単位）で写す（全文を写さない）。Vim は同じバイト列に作り直した行も置き換えて変更に数えるので、変わった区間が無くても印は `VimChange::changed`（空の単位・ADR 0181 の決定 3）で、未保存になり `u` 1 回で戻る。
   - 後のカーソルは Vim の `coladvance(curswant)`（行は変わらない・Tab の上は Tab の最後の桁・`$` の後なら行末）で、`curswant` は変えない。`u` の後のカーソル（`VimStep.restore`）は Vim の `u_undoredo` の式（下の行の単位から「覚えた行が前後 1 行に入るか・本当に変わった最初の行」）を `retab_restore` が写す。
   - 字面: `:ret` `:reta` `:retab` は retab（`:re` は read）。`:retab 0` `:retab 8` は `:retab` と同じ。ほかの数と `4,8` の列は tabstop を変える形なので `unsupported_argument` で断る。数でない値（`x` `-1` `8x`）は Nib の `invalid_argument`（E474 の文）。`:g` の中の `:retab` は断る。
   - 文書の上限（ADR 0159 の決定 7）: 行ごとに作りながら増えた分を数え、上限を超えたら本文を変えずに断る（`shift_fits` の見積もりは使わない・却下の表の 4 行目と同じ理由）。F1 の操作も同じ数え方で、知らせ「字下げを変えた後の文書は {上限} までです」。
4. **限界（Vim と違う所）。**
   - `:retab` は知らせを出さない（Vim と同じ）。「N 行の字下げを変えました」は F1 の操作だけ。
   - `:retab | cmd` は Nib では断る（Vim は続けて流す・`|` の後の命令を流す道がまだ無い）。
   - `:retab x` の文は Nib の E474（Vim は E475・`-1` は E487）。
   - 全部の行が同じバイト列に作り直されたときの `'.` と `g;` は Vim と同じ最初の行の桁 0（空の単位の道 `push_empty_unit` が engine の印の位置 `VimStep.change.at` に置く・fixture `retab-same-bytes-then-` ・#2231 のレビュー m3）。
   - `:retab` は `:%s` `:g` と同じ道で、編集の区間を写す（最初から最後の編集までを 1 つの `Edit` に畳む）。1 行目と最後の行が変わる 100 MB の文書では、写しが同時に約 500 MB、履歴に 200 MB ＋ add buffer に 100 MB が残る（レビューの読んだ見積もり・実測は無し・#2231 のレビュー m4）。
   - Tab にする F1 の操作は見た目の桁を変え得る（上の 2）。
   - F1 の操作と `:retab` は整形と同じく、積んだ単位に編集の列の形を持たせる（`u` `Ctrl-r` でマークともう 1 つの枠を編集の列で直すため。2026-12-22 までは controller の脇の表 `formatted_units_`、今は履歴の件の `EditTrace`・ADR 0148 の 2026-12-17 の追補の 4・#2384）。持たせるのは編集ごとの区間と入れた長さだけで（可変長の数で 1 編集に数バイト・本文は単位の removed と inserted から切る・#2243）、列は単位と一緒に履歴に残る。
   - 「空白にする」は作る前に段 × 幅の大きさを数え、文書の上限を超えるなら作らずに断る（`:set sw=` の大きな幅・`>` の `shift_fits` と同じ形・同じ知らせ・#2231 の 2 回目のレビュー m2）。
5. **強制。** fixture `retab-` の 24 件（noet・`!`・et・範囲・`:retab 8`・幅の広い字・後のカーソルと `$`（上の行が変わる形も）・`u` の後のカーソル・同じバイト列の行と後の `'.` `g;`・`:ret`）。scope `--retab`（純関数の答え・段の数え方の例と 2 回掛け・行き来・上限・巨大な字下げの窓・字面・知らせ・F1 の操作の両モードと選択・空の行の `V`・2 枠のもう 1 つの枠と `u` `Ctrl-r`・undo 1 回）。件数の検査（`--shell-registration` `--context-menu` `--ui-texts`）。

## 却下した選択肢

| 案 | 却下の理由 |
|---|---|
| 値を `VimState` に置く（`wrapscan` と同じ） | engine が状態から直に読む第 2 の道ができる（決定 3 は view で受ける）。`vim_resting_from` の持ち越しも要る |
| 段 1 で値を `EditorSettings` に置いて保存する | 段 1 は答えに依らない部分だけを入れる（保存は決めた 2 の段で入れる）。`settings.v6` は閉じている |
| `shift_fits` の見積もりだけで et の Tab の開きも上界にする | 上界は文書の大きさの 7 倍に比例し、大きな文書の正しい `>` まで断る。作りながら数える方が正確で安い |
| `shiftround` を矩形にも効かせる | 本物の Vim は矩形で丸めない（実測） |

## 追補（2026-12-09・#1991 の段 A・`settings.v8` に保存する）

hide の決め（2026-12-09・1.4.0 に入れる）:「窓を閉じても覚えていてほしい」。決めた 2（既定は設定の鍵に保存する）を、D129 のとおり `settings.v8` で入れる。値の置き場の決定 2（窓の記憶・保存しない）を次の形に改める。文書ごとの上書きと推し当て（決めた 1・3）は段 C で足す。

1. **既定の正本は設定 `EditorSettings`。** 字下げの 1 組は `EditorSettings.indent`（`VimIndent` の `shift_width` `expand_tab` `shift_round` `smart_indent` と、段 B で engine が読む `soft_tab_stop`・既定 0）、'whichwrap' は `EditorSettings.whichwrap`（Vim の文字列・既定 `b,s`）。窓の記憶 `EditorState::vim_indent_` と `vim_whichwrap_` は消し、`EditorState::vim_indent()` `vim_whichwrap()` は設定の値を返す（段 C で「文書の上書き → 推し当て → 既定」を決める純関数 1 本に替える）。`ExWindowState.indent` と `.whichwrap` は今までどおり Ex の読みの口で、値は設定から来る。
2. **`:set` は保存する**（`autoindent` と同じ道）。`ExResult.indent` と `ExResult.whichwrap` は今の形のまま（段 C で `:setlocal` を分けて読むので、`settings` の欄に畳まない）。controller の `ran_ex_result` は `settings` の欄（あれば）か今の設定に `indent` と `whichwrap` を重ね、`persist_settings` を 1 回だけ通す。保存できなければ今までどおり「Settings could not be saved」で断り、値は変えない。負・範囲の外の `sw` の断り（決定 6・`stopped`）は sw=8 を保存してから知らせて断る（今までの「値を写してから知らせて断る」のまま）。
3. **鍵は `settings.v8`**（ADR 0170 の 2026-12-09 の追補）: `shiftwidth` `expandtab` `shiftround` `softtabstop` `smartindent` `whichwrap`（と ADR 0051 の追補の `clipboard`）。v7 以前を読んだときは今の既定（`sw=8`・`noet`・`nosr`・`sts=0`・`nosi`・`ww=b,s`）を補う。
4. **設定の面**: 「編集」の節の最後（設計席の裁定 2026-12-10・その後ろに ADR 0051 の追補のクリップボードの行）に「Vim の字下げの幅」（段の上下・1〜16 の 1 ずつ・範囲の外の値（`:set sw=0` や 32）から送ると範囲の端へ）と「Vim の字下げ（空白 / Tab）」（選ぶ欄）。名前に「Vim の」を付けるのは、表示の節に同じ「字下げの幅」（インデントガイドの段の幅・`indent_guide_width`）が既に在り、値が効くのは Vim のモードだけ（決定 8・D124 の (4)）だから。（2026-12-10 の追補 #2250 で名前を改めた: 値が通常モードにも効くので「Vim の」を外し、幅はインデントガイドの行と分けて「編集の字下げの幅」・もう 1 つは「字下げ（空白 / Tab）」）`:set` の名前は `shiftwidth` `expandtab`（探す欄が照らす）。
5. **一覧 `session.v2` と自動退避には書かない**（今までどおり）。

強制: `nib_adapter_tests`（v8 の往復・v7 以前の補い・v7 に v8 の鍵が在れば拒む）・`--ex-settings`（`:set sw=4 et` が設定を変えて保存する・保存できなければ値を変えない）・`--settings-panel` と `--settings-choice`（2 つの行）。

## 追補（2026-12-10・#1991 の段 B・`softtabstop` と INSERT の `<Tab>` `<BS>`）

本物の Vim 9.1 の `ins_tab` と `ins_bs`（`edit.c`）と実測（下調べ §2-4 と段 B の測り）に合わせる。

1. **値**: `VimIndent.soft_tab_stop`（段 A で保存の鍵 `softtabstop` は在る・符号つき 32 ビット）。効く幅は `vim_soft_tab_columns`（Vim の get_sts_value: 負なら `vim_shift_columns`・0 なら効かない）の 1 本。`:set softtabstop=N`（短い名前 `sts`・負も受ける・上限は 32 ビット・`+=` `-=` `^=` `&` `<` と問い）は `sw` と同じく `ExResult.indent` で返し、段 A の道で保存する。
2. **INSERT の `<Tab>`**（鍵は Tab の 1 文字 `VimCharacter{'\t'}`）: `noexpandtab` で `sts=0` なら今までどおり Tab の 1 文字。それ以外は、キャレットの桁から次の止まり（`sts` が効けばその幅、効かなければ tabstop の 8）までを空白で埋め、`noexpandtab` ならキャレットの手前の空白と Tab の連なり全体を「Tab を入れられるだけ入れて残りを空白」に書き直す（Vim の ins_tab の後半）。作るのは `detail::soft_tab_inserted` の 1 本。
3. **INSERT の `<BS>`**: `sts` が効いていて、キャレットの直前が Tab か、「この挿入で打ったばかり」でない空白なら、直前の文字の最後の桁を `sts` の幅で切り下げた桁まで、手前の空白と Tab を消し、足りなければ空白で埋める（Vim の ins_bs の softtabstop の枝・`noexpandtab` でも Tab に畳み直さない）。作るのは `detail::soft_tab_erased` の 1 本で、当たらなければ今までの 1 文字消し。
4. **「打ったばかりの空白」の印**は `VimState.typed_space`（Vim の inserted_space）。立てるのは打った空白（効果が `VimInsertString{" "}` の空白の鍵）、消すのは `<Tab>`・改行・`<C-t>` `<C-d>`・`<C-u>`・`<C-r>`・矢印と Home / End / PageUp / PageDown（Vim の arrow_used）・`softtabstop` の枝を通った `<BS>`、保つのはほかの文字・1 文字消しの `<BS>`・`<C-w>`・`<Del>`。鍵の後に決めるのは `detail::typed_space_noted` の 1 か所（`auto_indent_noted` と並べて vim_step と回数の流し直しが呼ぶ）で、`softtabstop` の枝の `<BS>` だけは `detail::soft_tab_erased` が消す。INSERT を離れるときと、組み立て中の入力を捨てる割り込み（`input_discarded`・Vim の start_arrow）でも消える（`vim_resting_from` と `input_discarded` は持ち越さない）。
5. **回数と `.`**: 鍵の列に `<Tab>` があり Tab が空白になる設定では、打った本文を回数だけ続ける近道（`typed_text`）を使わず、鍵を 1 つずつ流し直す（autoindent の改行と同じ）。
6. **挿入の始めの桁（`insert_start`）**: `noexpandtab` の `<Tab>` が畳んだ連なりが挿入を始めた桁より左から始まるなら、始めの桁を連なりの始めへ下げる（Vim の ins_tab の `Insstart.col = fpos.col`・`detail::soft_tab_inserted` の `started_before`）。`ab  ` で `A<Tab><C-w>x` は Vim で `abx`（畳んだ Tab を消して `ab` の後ろで止まる・fixture `soft-tab-fold-then-ctrl-w` `-ctrl-u` `soft-tab-fold-in-insert-then-ctrl-w`）。`softtabstop` の枝の `<BS>` は始めの桁を動かさない: `abc<Tab>` で `A<BS><C-w>x` は Vim で `x`（`backspace=start` で行頭まで消す・fixture `soft-tab-bs-then-ctrl-w` `-ctrl-u` `soft-tab-two-bs-then-ctrl-w`・#1991 のレビュー m3 で実測）。
7. **`<C-r>` で入れた Tab**: レジスタの本文の Tab も打った `<Tab>` と同じく `soft_tab_inserted` で空白にする（Vim はレジスタの本文を打った文字として流す・`detail::register_soft_tabbed`）。畳みが挿入の始めの桁を下げるのも打った `<Tab>` と同じ（`ab      ` で a=`\t` の `A<C-r>a<C-u>x` は Vim で `abx`・fixture `soft-tab-register-fold-then-ctrl-u` `-ctrl-w`・レビュー 2 回目の m1）。本文は Tab と改行で切り、その間の文字の連なりは 1 回で入れる（`vim_register_typed_pieces`・写しを編集する回数は Tab と改行の数に比例・レビュー 2 回目の m2）。Tab が文書の上限を越えるなら何も入れず、ほかの上限と同じ `too_large` で断る。`.` と回数の記録には空白ではなくレジスタの本文（Tab のまま）を残し、繰り返すたびに桁から数え直す（fixture `soft-tab-register-tab*`・レビュー m2）。
8. **文書の上限**: 空白で埋める `<Tab>` と、空白で埋め直す `<BS>` は、足すバイト数が文書の上限の残り（`count_room`・`<C-t>` と同じ）を超えるなら何もしない（レビュー m4）。Tab の幅は `column_advance` の 1 本で数える。打った `<Tab>` と `<BS>` の断りは `<C-t>` と同じく知らせを出さない。
9. **限界**: 回数と `.` の流し直し（`recounted_per_round`）は鍵を 1 つずつ流すので、仕事は打った本文の長さに比例する（autoindent の改行と同じ前からの形）。
10. **入れないもの**: `smarttab`（下調べ §2-4 の勧め）・REPLACE の Tab（`R` は今のまま）。
11. **矢印で区切った後の `<BS>`**: `A   <Left><Right>x<BS><BS>y`（`sts=4 et`）は Vim で `ay`（矢印が印を消し、2 つ目の `<BS>` が止まりまで消す）。Nib も同じ（fixture `soft-tab-bs-after-arrow-then-letter`・レビューの n で 1 回測った）。
12. **測った違い（直さない）**: 畳んだ後の `'[` は Vim では畳んだ Tab の頭（`ab  ` で `A<Tab>x<Esc>`[` は桁 3）、Nib は打った文字の頭（桁 4）。Vim は `'[` を下げた `Insstart` から決める。fixture にはせず、#1991 の報告に残す（レビュー 2 回目の n4）。矩形の `$A<Tab>` で始めの桁より左を畳む形（`ab  \nab  ` で `<C-v>j$A<Tab>x<Esc>`）は Vim も Nib も 1 行目だけが変わる（fixture `soft-tab-block-append-fold`）。

強制: fixture（`settings` の欄に `set sw=… sts=… et` を書いて oracle で測る・`u`・全角・`noexpandtab` の回数・`sts` > 8・矩形の挿入も）・`--ex-settings`（`sts` の読みと保存・割り込みが印を消す・文書の上限）。

## 追補（2026-12-10・#2250・通常モードの Tab / Shift+Tab / Backspace を VS Code に合わせる）

hide の決め（2026-12-10 夜・Issue #2250）: 通常モード（Vim でないモード）の編集の助けは VS Code を手本にする。仕様の **D144**（「通常モードの編集の助けは VS Code を手本にする。基本の操作は Windows の標準のまま。D82 と D124 の (4) を一部改める」・2026-12-10）による。決定 8 と「決めた 4」（通常モードの Tab は Tab の 1 文字）を次の形に改める。Vim のモードは 1 つも変えない。

### VS Code と並べた表

出どころは microsoft/vscode の main `e4a7ad52`（2026-12-10 に取得・`D:/NeNeNib/temp/2250-vscode/`）のソース。「確かめた」はソースを読んで式を写した物、「推し量り」は実機の VS Code で測っていない物（どれもソースの式から導いた答えで、実機での実測はしていない）。VS Code の `tabSize`（Tab の表示の幅）は Nib の 8 の固定（`vim_tab_stop`）、`indentSize` は字下げの幅（`vim_shift_columns`）、`insertSpaces` は「空白で字下げ」（`expandtab`）、`editor.useTabStops` は既定のオンに当てる。

| 場面 | VS Code（出どころ） | Nib | 確かさ |
|---|---|---|---|
| 選択なしの Tab・空白で字下げ | キャレットの桁から次の `indentSize` の倍数まで空白（`TabOperation._replaceJumpToNextIndent`） | 同じ | 確かめた |
| 選択なしの Tab・Tab で字下げ | Tab の 1 文字（同上） | 同じ（今の `InsertText` の道のまま・1 バイトも変えない） | 確かめた |
| 空白と Tab だけの行（空の行も）の選択なしの Tab | 行が「1 段の字下げ」（`normalizeIndentation('\t')`）で始まらなければ行の全体をそれに置き換える。言語の字下げの規則（`indentationRules`・`onEnterRules`）があれば前の行から継いだ字下げ（`_goodIndentForLine`） | 空白で字下げだけ、規則の無い言語の形（行の全体を 1 段の空白に）。Tab で字下げは Issue の決め（今のまま）で Tab の 1 文字（VS Code は `  ` の行を `\t` に置き換える） | 確かめた（言語の規則は Nib に無い） |
| 1 行の中の選択（行の全体でない）の Tab | 選択を「次の字下げの位置まで」の字で置き換える（選択の始まりの桁から数える） | 同じ | 確かめた |
| 2 行以上にまたがる選択・1 行の全体の選択の Tab | 選んだ行を 1 段深く（`ShiftCommand`） | 同じ | 確かめた |
| Shift+Tab（選択の有無に依らない） | いつも行を 1 段浅く（`TypeOperations.outdent` → `ShiftCommand`）。選択なしはキャレットの行 | 同じ（今までは Tab の 1 文字を入れていた） | 確かめた |
| 1 段の動かし方 | 字下げの桁を止まりへ丸めて 1 段（深く: `nextIndentTabStop`・浅く: `prevIndentTabStop`）。空白で字下げは `indentSize` の止まりで全部空白、Tab で字下げは `tabSize` の止まりで Tab だけ（`shiftIndent` / `unshiftIndent`） | 同じ式（Vim の `shiftround` の `>` `<` と同じ丸めなので `shifted_columns` の 1 本・作り直しは `vim_indent_text`）。Tab で字下げの 1 段は Tab 1 つ（表示の幅 8）で、字下げの幅は効かない | 確かめた |
| 空の行 | 2 行以上なら深くしない・浅くは字下げの無い行と空の行を飛ばす。1 行だけ（選択の終わりの調整の後）なら空の行も深くする。空白だけの行は深くする | 同じ | 確かめた |
| 選択の端が行頭にあるとき | 2 行目以降の行頭で終わる選択はその行を含めない（`endColumn === 1`） | 同じ（行コメント #2150 と共用の `ordinary_selected_lines`） | 確かめた |
| Tab と空白が混ざった行頭 | 桁で数える（Tab は `tabSize` の止まりまで）。作り直すと、空白で字下げは全部空白、Tab で字下げは Tab だけになる | 同じ（`indent_cells`・Tab は 8 の止まり） | 確かめた |
| 前の行の続きの字下げ（JSDoc の ` * ` など） | 前の行の `onEnterRules` の `appendText` の空白を字下げに数えない | 入れない（Nib に言語の Enter の規則が無い・規則の無い言語の VS Code と同じ） | 確かめた |
| 字下げの後の選択の形 | 追跡の規則（`nodeAcceptEdit`・選択は端が広がらない `NeverGrowsWhenTypingAtEdges`、選択なしは行末なら前の字・ほかは後ろの字に付く）。始まりの行の字下げの中（直後も含む）から始まる選択の始まりは右へ動かさない（`_selectionStartColumnStaysPut`）。空白だけの行の選択なしの Shift+Tab は作り直した字下げの終わり（`_useLastEditRangeForCursorEndPosition`） | 同じ規則を `ordinary_shifted_selection` に写した（例: 行頭から次の行頭までの選択は同じ行を選んだまま・字下げの後ろのキャレットは同じ字の前・字下げの中で消えた所のキャレットは新しい字下げの終わり） | 確かめた |
| Backspace（空白で字下げ） | キャレットが行頭でなく行頭の字下げの中（字下げの直後も含む）なら、前の `indentSize` の止まりにいちばん近い字の境（等しければ手前）まで消す（`DeleteOperations.getDeleteLeftRange`・`columnFromVisibleColumn`）。`insertSpaces` に依らない | 空白で字下げのときだけ同じ。消す区間が空になる形（幅 2 で行頭の Tab の直後: 止まりが Tab の後ろの端に近い）は VS Code は何もしないが、Nib は 1 文字消しに戻す | 確かめた |
| Backspace（Tab で字下げ） | 同上（字下げの中の空白も止まりまで消す） | Issue の決め（既定で今と変えない）で今までどおり 1 文字消し | 確かめた（Issue の決めで違える） |
| 行の途中の空白の中の Backspace | 字下げの外なので 1 文字（書記素）消し | 今までどおり（通常モードの 1 文字消し） | 確かめた |
| Tab が入れた空白の自動の削除 | 選択なしの Tab が入れた空白は「自動の空白」で、次の編集で行が空白だけなら消す（`trimAutoWhitespace`・Enter の後の自動の字下げと同じ仕組み） | 入れない（Enter の後の自動の字下げの変更は範囲の外） | 確かめた（範囲の外） |
| undo | 1 回で戻る | 1 回で戻る（行の編集は `apply_edits_per_piece` の 1 単位・Tab の空白は打った文字と同じく `InsertText` の単位） | 確かめた |
| 空白だけの行の判定 | `/^\s*$/`（全角空白 U+3000 なども空白） | 空白と Tab だけ（Nib の字下げは空白と Tab・ADR 0193 の決定 7） | 確かめた（違える） |

### 決定

1. **入口は今の鍵の道**（`press_plain_key` の `VK_TAB` が意図 `ShiftIndent{IndentShift}`・Shift で浅く）。操作の表（`EditorOperation`）には載せない（Tab は `OperationKey` に無く、面の入力・補完の面の Tab の確定・Emmet・ゴーストテキストの受け入れより後ろの順を変えない）。Backspace は今の `DeleteText` のまま、controller の `accept(DeleteText)` の入口で「空白で字下げ」の字下げの中だけ `indent_erase_range` が区間を決める。
2. **形は core の純関数**（`src/core/OrdinaryIndent.hpp`）: `ordinary_selected_lines`・`ordinary_tab_spaces`・`ordinary_blank_line_indent`・`ordinary_shift_edits`・`ordinary_shifted_selection`・`ordinary_indent_erased`。行頭の字下げを読むのは F1 の操作と共用の `leading_indent`（`Retab.hpp` へ出した・窓で読む）、桁は `indent_cells` と `column_advance`、1 段の丸めは Vim の `shifted_columns`（`shift_round` の 1 本）、作り直しは `vim_indent_text`。Vim の engine の状態（`VimState.typed_space` など）は読まない。`softtabstop` は通常モードには効かない（VS Code に無い・幅は `shiftwidth`）。
3. **値は `EditorState::vim_indent()` の 1 本**（engine の view・整形・Emmet・F1 の操作と同じ・正本は `settings.v8`）。通常モード用の別の設定を作らない。設定の面の名前は「Vim の」を外して「編集の字下げの幅」「字下げ（空白 / Tab）」（英 "Editing Indent Width" "Indent: Spaces / Tabs"・中 「编辑缩进宽度」「缩进（空格 / Tab）」）に改める（設計席の裁定 2026-12-10・`UiMessage` の列挙子と表の順は変えない）。幅に「編集の」を付けるのは、表示の節のインデントガイドの「字下げの幅」と同じ名前にしないため（上の 2026-12-09 の追補の決定 4 の理由の半分）。
4. **写し方**: 行を動かす編集は `apply_edits_per_piece` の 1 回の置き換え（undo 1 単位・マークともう 1 つの枠は編集ごと・`Edit.restore` は `replace` が書く）。Tab の空白は `InsertText` の道（打った文字と同じ単位・打ったときの粒と言語サーバーの打鍵の入口もそのまま）、空白だけの行の置き換えは `replace` の 1 回。変わる行が無ければ何もしない（知らせない・VS Code と同じ）。入れた後の文書が上限を超えるなら本文を変えずに F1 の操作と同じ知らせ「字下げを変えた後の文書は {上限} までです」。
5. **今のまま**: 変換中（IME）と格子表示（巨大な行の文書で「はい」と答えた形）の 2 つだけは Tab / Shift+Tab が今までの Tab の 1 文字、Backspace が 1 文字消し（`keeps_plain_indent_keys`）。巨大な行の問いに「いいえ」と答えた文書（折り返さず窓で見せる形）は新しい形で動く。どの道も行を全部は写さない: 行頭の字下げは `leading_indent` が 4 KiB の窓で読んで最初の字下げでない字で止まり、Tab の桁は行頭からキャレットまでだけ（`virtual_columns_before`・索引を持つ本文は索引から引く・Vim の INSERT の Tab と共用の 1 本）、Backspace は直前の 1 バイトが空白か Tab でなければ字下げを読まない。行の全体が空白の巨大な行だけは字下げとして行の全体を読む。全面プレビューは新しい意図を通さない（`passes_full_preview` に書かない・今の `InsertText` の Tab と同じく断る）。入力行・エクスプローラーの面は今までどおり先に鍵を取る。起動と開く道には何も足さない（D67）。

強制: scope `--ordinary-indent`（純関数の答え・選択の形・Backspace の区間・既定の Tab と Backspace のバイト列とキャレットを起点 `aa7edda7` の振る舞いの定数と比べる・空白で字下げの鍵・CRLF・最後の行・全角の後の Tab・選んだ行と undo / redo・`Edit.restore`・マーク・もう 1 つの枠・上限の知らせ・Tab で字下げの選択の追跡・巨大な行の窓の形・Vim のモードと変換中と格子表示）と nib_window_tests の `--completion`（Tab が深く・Shift+Tab が浅く: `tab_indent_shift`）。Vim のモードの fixture（`indent-` `soft-tab-`）は変えない。

## 追補（2026-12-24・#2463・施主決定 D185 / D186）: `tabstop` を効かせ、`:setlocal` の層を足す

段 1 の決定 2 の「窓に 1 つ」を「設定の既定 1 組 ＋ 文書ごとの上書き」に改める。

1. **値**: `VimIndent` に `tab_stop`（ADR 0034 の同日の追補の `TabStop`）を足す。設定の鍵は `settings.v9` の `tabstop`（ADR 0170 の 2026-12-23 の追補）。
2. **文書の上書きは `core::IndentOverride`**（`tabstop` `shiftwidth` `expandtab` `softtabstop` の 4 つ・どれも「無い」がある）で、`Document` が持つ。効く値は `indent_for(既定, 上書き)` の純関数 1 本で決め、engine・整形・Emmet・通常モードの字下げは今までどおり `EditorState::vim_indent()` を読む。`shiftround` `smartindent` は上書きを持たず、`:setlocal` でも設定の値を変える（今までと同じ）。
3. **`:set` `:setlocal` `:setglobal`**（`ExSetScope`）:
   - `:setlocal x=` は今の文書の上書きだけを置く。保存しない。一覧 `session.v2` と自動退避にも書かない（タブを閉じるか終わると消える）。
   - `:set x=` は設定の既定を変えて保存し、今の文書のその項目の上書きを外す。保存に失敗したら 2 つとも変えない。
   - `:setglobal x=` は設定の既定だけを変える。
   - 問いと `+=` `-=` `^=` `!` は、`:set` `:setlocal` では今の文書に効く値、`:setglobal` では既定を読む。`:setlocal x<` は既定の値を上書きに写し、`:set x<` は上書きを外す。
4. **Vim との違い**: Vim の `:set` は、もう開いているほかのバッファの値を変えない。Nib は、上書きの無いほかの文書も新しい既定に従う（D124 の (1)「設定の既定 ＋ ファイルごと」・設定の面で変えたときと同じ）。
5. **断り**（Vim 9.1 の実測）: `ts=0` `ts=-1` `ts=10000` `ts-=9`（4 から）は断り、値は 8 になる（`:setlocal` なら今の文書だけ）。`ts=x` は断って値を変えない。`sw=-1` は断って `sw` を今の `ts` にする。
6. **持ち越し**: 上書きは `Document` の値なので、編集・undo / redo・タブの往復・分割の枠・保存・読み直し・自動退避で変わらない。本文の幅を合わせるのは `EditorState::fit_tab_stop`（今の文書）と `fitted`（脇の束）で、呼ぶ側は合わせ方を書かない。undo は幅を戻さない（Vim と同じ・`:retab N` の後の `u` も N のまま）。
7. **`:retab N`** は幅 N で作り直し、今の文書の `tabstop` の上書きを N にする（既定は変えない・Vim と同じくバッファの値だけ）。`:retab 0` と数なしは今の幅のまま。幅の列（`4,8`・`vartabstop`）は持たないので断る。
8. **`.nibrc`** の `set ts=N` は効く（「変えられない」の表は `magic` だけになる）。文書が無いので `setlocal` は `set` と同じに読む。
9. **LSP** の `tabSize` は、`expandtab` なら 1 段の桁、そうでなければ文書の `tabstop`。
10. **設定の面**: 「字下げ（空白 / Tab）」の下に「Tab の幅」（1〜16・「編集の字下げの幅」と同じ段）。面で変えるのは既定で、上書きのある文書の幅は変わらない。
11. **インデントガイド**（ADR 0193）と F1 の「字下げを空白にする / Tab にする」は、文書の Tab の幅で桁を数える。段の幅の推し当ては変えない（Tab を 8 桁に数えて票を取る・`tabstop` で推し当ての答えが変わらない）。

強制: scope `--tab-stop`（層・断り・保存の回数・持ち越し・幅 1・16・17・9999 の折り返しと格子とガイド）・`ts-` の fixture・`nib_window_tests` の本文の文字組み。
