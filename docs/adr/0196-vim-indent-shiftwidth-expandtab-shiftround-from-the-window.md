# ADR 0196 — Vim の字下げの値（shiftwidth・expandtab・shiftround）は窓の記憶の 1 組を engine が view で受け、`>` `<` と autoindent は「桁 → 作り直し」の 1 本を共用する

- 状態: 提案（段 1 の実装は #2088。値の置き場・保存・推し当て・`softtabstop`・`tabstop` は下の「未決」の節で hide の答え待ち）
- 日付: 2026-12-01
- Issue: #1991（親）・#2088（段 1）・下調べ `D:/NeNeNib/outputs/20261201/plan-vim-indent-1991.md`（main `8232f90f`・本物の Vim 9.1 の実測 1,719 件は `D:/NeNeNib/temp/a3-1991/`）と ADR の下書き `D:/NeNeNib/outputs/20261201/adr-draft-vim-indent-settings.md`
- 前提: ADR 0012（oracle と fixture）/ 0015 の決定 11（`>` `<`）/ 0019（`VimEditorView`）/ 0034（仮想桁）/ 0035 の追補 #1042（矩形の `>` `<`）/ 0045（Tab の止まり）/ 0159 の決定 7（文書の上限・#1341）/ 0170（設定の版）/ 0193 の決定 7・8（`indent_cells` と推し当て）
- 規則: D82 / D91、ARC-001 / ARC-012、CPP-002 / CPP-003 / CPP-011、CNF-010

## 文脈

Vim の字下げは幅 8 の Tab に固定してあった。`vim_shift_width` と `vim_tab_stop` は `src/core/VirtualColumn.hpp` の定数で、`>` `<`・矩形の `>` `<`・autoindent の作り直しは noexpandtab の形だけを書いていた（ADR 0015 の決定 11）。`:set sw=` `ts=` `expandtab` は「今の値と同じなら受け、違えば断る」（#1561）。4 桁の空白で字下げしたコードで `>>` を打つと 8 桁動いて Tab が入る。hide は 2026-11-23 に「次の列に入れる」と決めた。

下調べで分かったこと。

- 本物の Vim の既定（`sw=8 ts=8 sts=0 noet nosr`）は、今の Nib の固定値と全部同じ。既定を変えなければ、既存の fixture は 1 件も動かない。
- Vim の字下げは、`>` `<` も autoindent も「桁の数を数えて作り直す」形で、noet なら `ts` ごとの Tab と残りの空白、et なら全部空白になる。`shiftround` は行単位の `>` `<` だけに効き、矩形の `>` `<` には効かない。
- `sw=0` は `ts` に従う。負の `sw` は E487、数でない値は E521。上限は Vim の long（`sw=99999` も受ける）。
- `sw` `et` を読むのは本文を書き換える engine の関数 5 つ（`shifted_line` `shift_fits` `blank_between` `shifted_block` `auto_indent_of`）と言語サーバーの整形の値だけで、表示と仮想桁には響かない。

値をどこに持つか（窓全体か文書ごとか）・保存するか・推し当てを効かせるかは hide の 5 問（下調べ §6）の答え待ち。段 1 は、その答えに依らない部分だけを入れる。

## 決定（段 1・#2088）

1. **値は core の `VimIndent{shift_width, expand_tab, shift_round}` の 1 組。** 既定は本物の Vim の既定（`sw=8`・`noexpandtab`・`noshiftround`）で、今までの固定の振る舞いと同じ。1 段の桁は `vim_shift_columns`（`sw=0` は `vim_tab_stop`）の 1 本で、読む側で 0 を読み替えない。
2. **持つのは application の窓の記憶の 1 組（`EditorState::vim_indent()`）。保存しない。** 窓に 1 つで、タブの切り替えでは変わらない（`display_language` と同じ置き方）。`settings.v6` にも `settings.v7` にも鍵を足さない・設定の codec と設定の画面に触らない・一覧 `session.v2` と自動退避にも書かない。起動し直すと既定に戻る（段 1 の限界）。
3. **engine は値を `VimEditorView.indent` で受ける**（`autoindent` と同じ道・新しい経路を作らない）。controller が view を作る 1 か所（`EditorControllerVim.cpp`）で `state_.vim_indent()` を写す。engine は設定も窓の記憶も知らないまま。定数 `vim_shift_width` は既定値の名前としてだけ残り、engine の関数は読まない。
4. **`>` `<` と autoindent は「桁 → 作り直し」の 1 本を共用する。** 桁の数から字下げのバイト列を作るのは `vim_indent_text(桁, indent)`（noet は `ts` ごとの Tab と残りの空白、et は全部空白）で、`shifted_line` と `auto_indent_of` がここを通る。矩形の `>` が割った空白を作り直す `blank_between` も et なら全部空白にする。
   - `shiftround` は行単位の `>` `<`（`>>` `<<`・VISUAL の `>` `<`・`>ip` など）だけに効く（Vim の `shift_line` の round: 今の桁を sw の倍数へ丸めてから残りの回数ぶん動かす。`<` は端数があれば丸めが 1 段に数える）。矩形の `>` `<` には効かない（実測）。
   - 行単位の `c`（`cc` `S`）が残す 1 行目の字下げは今までどおり元のバイトのまま（実測・設定に依らない）。
5. **文書の上限（#1341）。** 作る前の見積もり `shift_fits` は、noet で 1 行に `sw × 回数 / ts + ts + 1` バイト、et で `sw × 回数 + 1` バイトを数える（`Vj999999999>` は et でも作る前に断る）。et が元の Tab を空白に開く分は行に依るので、作る道（`shifted` と `shifted_block`）が作りながら増えた分を数え、文書の上限の残りを超えたら `too_large` で断る。
6. **`:set` の表。** `shiftwidth`（`sw`）・`expandtab`（`et`）・`shiftround`（`sr`）を「変えられる」行にし、値は `ExWindowState.indent` から読む（`sw+=` の計算・`et!` `inv` の反転・`?`・`&`・`<` は表の今の読みのまま乗る）。置いた値は `ExResult.indent` に載り、複数の引数の `:set sw=4 et` は左から順に重ねる（`wrapscan` と同じ形）。controller は保存せずに窓の記憶へ写す。断り方は今の数の option の形（負と数でない値は `invalid_argument`）。`tabstop` と `magic` は今までどおり「同じ値なら受け、違えば断る」。`:` の一覧の候補に `set shiftwidth=` `set expandtab` `set noexpandtab` `set shiftround` `set noshiftround` を足す。`:setlocal` `:setglobal` は今までどおり `:set` と同じに読む（決め直しは未決 1）。
7. **言語サーバーの整形の値。** `FormattingOptions` の `insertSpaces` は `expandtab`、`tabSize` は expandtab なら `vim_shift_columns`、そうでなければ `vim_tab_stop`（8）を渡す。
8. **通常モード（Vim でないモード）の Tab と Enter は変えない**（D82）。値が効くのは Vim のモードの engine と、整形の値だけ。

## 強制

- fixture（`tests/vim/fixtures.json` の `indent-` で始まる 88 件）: `settings` の欄に `set sw=4 et` `set sw=4 noet` `set sw=2 et` `set sw=0` `set sw=4 shiftround` `set shiftwidth=4 expandtab sr` と `set autoindent` を書いて、`>>` `<<`・`>ip`・VISUAL の `>` `<`・`.`・矩形の `>` `<`・autoindent の `o` `O` と Enter を本物の Vim と照らす。再生（nib_tests・窓の道・`nib_vim_replay`）は設定の行を `:` の行として流す。既存の fixture の differing は 0 のまま。`NIB_FIXED_SETTINGS` と oracle の測定コードは変えない。
- `:set` の形の表（`tests/unit/ExSetFormTable.hpp`）: Vim 9.1 の実測のまま、Nib が断る形の表から `expandtab` `et` `shiftwidth` `sw` の行を外した（受ける形が実測と一致する）。
- 文書の上限: `verify_huge_count_shift_refused` の et の組（`V12>` は通り `V13>` は断る・元の Tab を開く分・`V999999999>`）。

## 結果

- `:set sw=4 et` で、`>>` `<<`・VISUAL と矩形の `>` `<`・autoindent が 4 桁の空白で動く。値は窓を閉じるまで。
- `VirtualColumn.hpp` の「shiftwidth は設定にしない」・ADR 0015 の決定 11・ADR 0193 の決定 8 に追補で合わせた。

## 失うもの

- 値は保存されないので、起動のたびに `:set sw=4 et` を打つ（未決 1・2 の答えで直す）。
- `expandtab` でも INSERT の `Tab` キーは Tab の 1 文字を入れ、BS は 1 文字ずつ消す（段 2 の `softtabstop` まで）。
- 4 桁の空白のファイルと Tab のファイルを並べて開くと、どちらかで `:set` し直す（窓に 1 組・未決 1）。

## 未決（hide の答え待ち・下調べ §6 の 5 問）

1. **値の置き場**: 窓全体で 1 つのままか、「窓全体の既定 ＋ 文書ごとの上書き」（下書きのおすすめ・`:setlocal` `:setglobal` を分けて読む）か。
2. **保存**: 既定を `settings.v7` の鍵にするか（v7 は次の公開で閉じる・D91）。既定値は今のまま（Vim の既定）にするか。
3. **推し当て**（`Document::indent_unit`・ADR 0193 の決定 8）を `>>` と Tab のキーに効かせるか、最初からオンにするか。
4. **`softtabstop` と INSERT の `<Tab>` `<BS>` `<C-t>` `<C-d>`**（段 2・`KEY_TABLE` に `<C-t>` の 1 行）。
5. **`tabstop`**（段 3・表示と仮想桁の索引と速さのゲート）と `:retab`。
6. 通常モードの Tab（D82 の例外にするか）。

## 却下した選択肢

| 案 | 却下の理由 |
|---|---|
| 値を `VimState` に置く（`wrapscan` と同じ） | engine が状態から直に読む第 2 の道ができる（決定 3 は view で受ける）。`vim_resting_from` の持ち越しも要る |
| 値を `EditorSettings` に置いて保存する | 置き場と保存は hide の答え待ち（未決 1・2）。`settings.v6` は閉じている・v7 に鍵を足すのは答えの後 |
| `shift_fits` の見積もりだけで et の Tab の開きも上界にする | 上界は文書の大きさの 7 倍に比例し、大きな文書の正しい `>` まで断る。作りながら数える方が正確で安い |
| `shiftround` を矩形にも効かせる | 本物の Vim は矩形で丸めない（実測） |
