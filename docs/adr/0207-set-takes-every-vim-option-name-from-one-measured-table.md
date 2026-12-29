# ADR 0207 — `:set` は Vim 9.1 から機械で読んだ 1 つの名前の表で全部の名前を受け、効かない物は扱いを分けて 1 行知らせる

- 状態: 受理（2026-12-29・施主決定 D196。起案は実装の席・2026-12-17、実装は #2336 で main に入った。決定 1 の fixed の「違う値も断らずに受けて知らせる」は、hide の 2026-12-10 の答え「逆の値は断る」と違う形だったが、D196 で hide がこの形を選んだ）
- 日付: 2026-12-17
- Issue: #2336（#2196 の段 1）
- 前提: 施主決定 D158・D159・D163、採用案の材料 `docs/design/2026-12-08-set-options.md`、ADR 0022（`:set` と Ex）と追補 #1561（並べた引数・変えられない値の行）、ADR 0153（鐘）、ADR 0206（`.nibrc`・#2326）、ADR 0054（生成物の表と CNF-010）
- 規則: ARC-001 / ARC-010、CPP-002 / CPP-005 / CPP-011、CNF-010 / CNF-016

## 文脈

Nib の `:set` は自分の知る二十数個の名前のほかを全部断り、知らせは古い案内の文（`Use set fontsize=, ...`）だった。Vim の使う人の「いつもの 1 行」（`set laststatus=2` `set noswapfile` `set termguicolors`）が断られ、鐘が鳴り、マクロと map の右辺がそこで止まる。施主決定 D158 は「Vim に実在する名前だけを受け、効き目の無い物（Inert）と予約（Reserved）も受けて 1 行知らせる。表に無い名前は打った名前つきで断る。効き目の無い物でも値の型と列挙は検査する。表は Vim 9.1 から機械で照合する」と決めた。`.nibrc`（ADR 0206）も同じ評価を通るので、同じ表から警告を作る。

## 決定

1. **扱いは 5 つ**（`VimOptionTreatment`）。
   - **active**: 今までの `:set` の道が読む名前（表に行を足すだけで実行は変えない）。`magic` と `tabstop` の「今の値だけ受ける」は今までの道の表（#1561）に残し、active に数える。
   - **fixed**: Nib の振る舞いが 1 つに決まっている（`laststatus=2` `ruler` `hidden` `nocompatible` `mouse=a` `backspace=indent,eol,start` など 47）。その値なら黙って受けて `name=value` と答える。違う値も断らずに受け（値の型と閉じた値は検査する）、`Nib always has laststatus=2` と Nib の値を 1 行知らせる（D158・断るのは refused だけ）。違う値で鍵の結果が Vim と変わる物（`delcombine` `digraph` `cpoptions` `paragraphs` `keymodel` など）もここに置いた。
   - **inert**: Nib では効き目が無い（端末・GUI・プラグインの仕組み・見た目の加減など 274・ほかの版の 38 を含む）。値の型と閉じた値を検査して受け、`No effect in Nib: <長い名前>` と 1 行知らせ、値を覚えない。問い（`x?`）は Vim の既定を `No effect in Nib: name=value` と答える（印を先に置くので、長い既定（`highlight`）が 1 行の上限で切れても印は見える）。Vim の端末の option（`t_vb` など `t_` と英数字 2 つ・`:set all` に並ばないので表に無い）も inert として受ける。
   - **reserved**: 受けるが実装前（D158・D159・D163 と採用案の乙: `history` `undolevels` `textwidth` `startofline` `joinspaces` `showcmd` `belloff` `cursorline` `number` `linebreak` `showbreak` 折りたたみ・スペルなど 58。`autoread` は #2327 が `features=` の名前で入れたので active・まとめ枝 60 の追補）。Nib の今の振る舞いの値（`history=100` `startofline`、行番号をいつも出すので `number`）なら黙って受け、違う値（`nonumber`）は `Not supported yet: <長い名前>` と 1 行知らせる。問いは今の振る舞いの値があればそれを `number=on` と答え（今の Nib はそう動く）、無ければ Vim の既定を `Not supported yet: name=value` と答える。`joinspaces` は今の振る舞い（on）のまま。D159 の前提は聞き直し中。
   - **refused**: 断る（17）。**線の引き方**: 捨てると本文の読み方か保存の形が Vim と変わる物（`encoding` `fileencodings` `fileformats` `ambiwidth` `binary` `bomb` `endofline` `endoffile` `fixendofline` `key` `cryptmethod` `textmode` `textauto`）と、本文を守る旗（`readonly` `modifiable` `write` `modified`）。見た目・鍵の待ち・端末・外の道具は、捨てても本文が失われも読み違えられもしないので断らない（inert か reserved）。Nib の値がある物（`encoding=utf-8`・`ambiwidth=single`・`fileformats=dos,unix`・`nobinary` など）はその値だけ黙って受ける。ほかは新しい `ExFailure::refused_option` で、`:` の行は `Not supported in Nib: <引数> (it changes how the text is read or saved)`。
2. **表は 1 つ**（`src/core/VimOptionTable.hpp` の `vim_option_table`・行は `VimOptionRow`）。列は長い名前・短い名前・型（`VimOptionType`: flag / number / text / choice / list / letters）・扱い・Vim の既定・閉じた値・空を受けるか・Nib の値（`|` で同じ意味の別の書き方）・Nib だけの名前か。Vim の 421 の名前（`:set` が並べる 383 と、ほかの版の 38）と Nib だけの 21 の名前（`guide` `fontsize` `caretmotion` など・`guifont` は Vim の GUI の名前なので Nib の効く物として Vim の行に数える。`features=` の名前は `feature_costs` の 1 つのまま表に写さない）。表は生成物で、手で書かない。
   - 事実（名前・短い名前・型・既定・閉じた値）は `eng/vim-options.py --measure` が本物の Vim 9.1（`eng/vim-oracle.py` と同じ exe・`-u NONE -i NONE -N -n -es`・窓を出さない）から読んで `eng/vim-options.json` に置く。型は `type(&name)` と `:set name?` の答え、閉じているかは作った値（`zzzq`）を Vim が断るか、閉じた値は `:set name=<Tab>` の補完の列で、値の 1 つずつを Vim が受けることを確かめた物だけ（`key:value` の形の物は text）。短い名前は `options.txt` の組を Vim の `:set short?` の答えで確かめた物だけ。この機械の場所を含む既定（パス）は持たない。機械に依る既定（言語の `helplang`・端末の `background` と大きさ・OS とシェルの `fileformat` `grepprg` `shell*`・入っている言語処理系の `*dll`・メモリの `maxmem`・この測りの起動の引数に依る `viminfo` など 35）も、生成器の除外の表 `MACHINE_DEFAULTS` で持たない（レビュー 6）。数の option は負の値を Vim が受けるかも測り、表の列 `negative` に置く（受けない物の負の値は E487・`tw=-1`・レビュー 5）。
   - 扱いは `eng/vim-option-treatments.json`（施主決定と採用案から設計を写した 1 か所）。`--header` が 2 つから C++ の表を書き、全部の Vim の名前にちょうど 1 つの扱いが無ければ断る。CI に Vim は無いので、CNF-010 が「表が 2 つのファイルから作った物と同じ」を照らす（前例: `--key-names`）。
   - **ほかの版の名前**（2026-12-17 の追補）: 表の元の端末の `vim.exe` は GUI など別の版の option を `:set` に並べない（`guioptions` を vimrc に書くと Nib が E518 で断っていた）。gvim は起こさず、同じ導入の Vim の文書から読む: `$VIMRUNTIME/doc/quickref.txt` の option の一覧（`'guioptions'  'go'  …`）にあって `:set` が並べない名前を、`options.txt` の見出し（`boolean` / `number` / `string` と `(default …)`）の型とはっきり書かれた既定で足す（`--documented`・`--measure` も同じ読みをする）。文書の文は写さず、名前・短い名前・型・既定だけを `eng/vim-options.json` の `documented` に持つ。見出しから型か既定がはっきり取れない物は text と既定なしで、値を検査しない。端末の版の表に在る名前は `:set x?` の実測が正のまま。短い名前が別の行の名前と重なる物は短い名前を持たない（`linespace` の `lsp` は Nib の `lsp`）。足した 38: altkeymap antialias ballooneval bioskey browsedir conskey fkmap fsync guifont guifontset guifontwide guiheadroom guiligatures guioptions guipty guitablabel guitabtooltip imactivatekey imstyle linespace macatsui mousefocus mousehide mousemoveevent mouseshape osfiletype printencoding printexpr printmbcharset printmbfont renderoptions scrollfocus shelltype tcldll toolbar toolbariconsize ttymouse winaltkeys（`guifont` は active・ほかは inert）。
3. **書き方は表の型から 1 本**（`detail::ex_table_option`）。今までの道が `unknown_option` を返した引数だけを読む（先に今までの道・表に無い名前は今までどおり）。active の行は、今までの道が読まない Vim の値を置く形（`display=lastline`・Nib の `display` は表示形式 `text` `grid` の名前と重なる）だけを読み、値を検査して reserved と同じに `Not supported yet:` と知らせる（効く名前には、どの書き方でも「効き目が無い」と言わない・閉じた値の 1 つを選ぶ物を動かす形 `ff+=unix` は Vim と同じ E474・再確認 1）。名前だけの問いと設定を 1 行に並べた行（`set ff list`）は、文書の値の問いが controller の道で答えるため 1 行に混ぜられず、問いの答えは出ずに残りが効く（段 1 では作り替えない）。active のほかの形（`set ff&` `set display?`）と Nib だけの名前は、表に在る名前に E518 を出さないよう、Vim の E474 に当たる形はその文、ほかは Nib に無い書き方として今までの案内（`unsupported_argument`）で断る（レビュー 2）。名前だけの引数（`set ff` `set fileencoding`）は Vim と同じく問いとして今までの道に `name?` で聞き直す。`set all` `set all&` `set termcap` と引数の無い `set`（一覧）は reserved として `Not supported yet:` と知らせて受ける（レビュー 4）。`set display?` は今までどおり答えない: Nib の `display` は文書ごとの表示形式（ADR 0140 の決定 3）で、Ex の評価は文書を見ない（答えを作るには controller の側に問いの道が要り、段 1 の範囲を越える）。
   - 真偽: `x` `nox` `invx` `x!` `x&` `x&vim` `x&vi` `x<` `x?` `nox?`。`x=…` `x+=…` は E474。
   - 真偽でない物: `x` と `x?` は問い、`x=v` `x:v` `x+=v` `x-=v` `x^=v` `x&` `x<`。`nox` `invx` は E474、`x!` は E488。数は符号つき（`ttimeoutlen=-1`）、数でなければ E474。並び（list）は項目で足して除き（同じ項目は 2 度足さない）、字の並び（letters）と文字列は字のまま。
   - 値の検査: choice は閉じた値の 1 つ、list は各項目が閉じた値のどれかと字のまま一致する（先頭の一致では通さない・`nf=hexfoo` `ve=allx` は E474・レビュー 1）。閉じた値の外の形は項目の側に持つ: `eng/vim-option-treatments.json` の `item_forms` に `complete` の `k*` `s*`（`k{辞書}`）、`wildmode` の `:`（閉じた値を `:` で繋いだ `longest:full`）、letters は各字が閉じた字か `,`（外れると E539）、空は Vim が空を受ける物だけ。text は検査しない（形は Vim の中の読みが決めるので、Nib が真似て誤って断るより受ける側に倒す）。
   - 比べ方: 数は数で、list と letters は順を問わず、ほかは字のまま。Nib の値と同じかを先に見る（`bs=2` のような同じ意味の書き方を通す）。
4. **答えは効いた / 効き目なし / 予約を区別して届く**。`ExResult.unapplied`（`ExUnapplied{引数の位置, 長い名前, inert|reserved|fixed}`）に受けたが効かない引数を積み、並べた行は引数の位置を書いて重ねる。知らせは `message` に、効いた物の答えの後に種類ごとの印を 1 回だけ置いて名前を「, 」で並べる（`ignorecase=on No effect in Nib: termguicolors Not supported yet: history, textwidth`・長ければ `…` で切る・レビュー 7）。受けた物（fixed・reserved・inert・refused の Nib の値）は断りではないので、鐘は鳴らず（ADR 0153）、マクロ・`.`・map の右辺を打ち切らない。
5. **知らない名前は Vim の E518**: `ExFailure::unknown_option` の文を `E518: Unknown option`、入力つきの文（`ex_failure_message(failure, input)`）は `:set` の行の引数のうち表にも `features=` にも無い名前の最初の引数を添える（`E518: Unknown option: foo=1`・Vim 9.1 の実測と同じく引数のまま）。失敗の型（`ExEvaluationFailure`）は変えない。
6. **`.nibrc`**: 名前と型は表から引く 1 本に寄せた（`nibrc_spelling` と `nibrc_option_type` は表を引き、`NibrcOptionType` は消して `VimOptionType` を読む）。並び・字の並びの `+=` は今までどおり誤りにしない（決定 A）。inert と reserved は警告 `inert_option` `reserved_option`（行は誤りにせず、ほかの引数は効く・例 11 の文と、効き目の無い物の文の 3 言語）、fixed に違う値を置いた行と、今までの道が値を変えられないとして断る効く物（`tabstop` `magic`・`:` の行の答えは今のまま）は警告 `fixed_option`（「Nib の `tabstop` は `8` で、変えられません。この設定は効きません」・値は評価の問い `set tabstop?` が core の `vim_tab_stop` から答える物で、別に持たない・vimrc の定番の行を書いただけで保存できなくなるのは D143 の狙いに反する）、refused は誤り `refused_option`。文書ごとの値（`fileencoding` など・#2326 の document_value）のうち、vimrc の `set fileencoding=utf-8`（`utf8` も）は「新しい文書の既定」の意味で、Nib の新しい文書はいつも UTF-8 なので黙って受ける（ほかの設定と同じ行に並べても、その引数だけ黙って受けて残りは効かせる・ほかの値は今までどおり誤り・`:` の行は変えない）。効かない名前の警告は「この設定は効きません」で、効かない名前は値を決めないので上書きの警告（overridden）を出さず、同じ名前の同じ種類の警告はファイルで最初の 1 つだけ（レビュー 3）。「〜ですか」の候補（`vim_option_suggestions`）は効く物と予約の長い名前・短い名前・真偽の `no` の形と `features=` の名前だけ（inert と fixed と refused は勧めない）。
7. **やらないこと（段 1）**: 既定の変更（D159 の `startofline` `showcmd`）・新しく効く option・`:` の補完と Ctrl+P の候補に数百の名前を足すこと（候補は今の効く物だけ）・`ExLineCommand` と `VimStepEx*`。

## 結果

- Vim の使う人の vimrc の行は、Nib に当たる物が無くても止まらずに流れ、何が効かないかが 1 行で分かる。誤った値（`set scl=bogus`）と打ち間違い（`set nrformats=alpah`）は今までどおり断る。
- 表の事実は Vim から読み直せる（`--measure`）。Vim の版を上げたら読み直し、新しい名前は扱いを決めるまで `--header` が断る。
- 限界: 閉じた値の検査は補完の列から作るので、Vim が受ける細かい形は `item_forms` に書いた物だけ受ける（ほかに見つかれば 1 行足す）。text の値は検査しない。既定がこの機械の場所に依る 8 つ（`shell` `runtimepath` など）は既定を答えない。

## 強制

- CNF-010（`option_table_checks`）: `src/core/VimOptionTable.hpp` は `eng/vim-options.py` が `eng/vim-options.json` と `eng/vim-option-treatments.json` から作る物とバイト単位で同じ。扱いの無い Vim の名前・2 度決めた名前・Vim に無い名前の扱いは生成器が断る。
- `nib_tests --set-table`: 表の形（名前の順・短い名前・fixed は Nib の値を持つ・Vim の 421 の名前）、active は今までの道が読み inert と reserved は表の道が答える（今までの道が先に読む名前は active だけ）、`:` の補完の `set ` の候補は全部表にある、書き方と値の検査・知らせの文・E518 と断りの文・並べた行の引数の位置・`.nibrc` の警告と誤りと候補。`--vim-macro` の Ex の再生の表に受けて流す 4 行（Vim 9.1 で通る）。

## 追補（2026-12-17・まとめ枝 60・#2358）

- `autoread`（短い名前 `ar`）は #2327（ADR 0202 の決定 8）が `features=` の名前と `:set` の切り替えの行（`switch_options`）で効く物にしたので、表の扱いを reserved から **active** に移した（`eng/vim-option-treatments.json`・生成物 `VimOptionTable.hpp`）。数は active 25・reserved 58（下の #2356 の `showcmd` と合わせた木では active 26・reserved 57）。`:set autoread` `noautoread` は「Not supported yet」と言わずに今までの道が効かせる。`features=` の名前で Vim の名前と同じ物は、ほかに `wrap` `autoindent` `list` `clipboard`（どれも active）だけで、reserved のまま残る物は無い。

## 追補（2026-12-17・#2356・施主決定 D159・D170 の (4)）: `showcmd` は active

- `showcmd`（`sc`）を `eng/vim-option-treatments.json` の reserved から active へ移した（表は `--header` で作り直した・active 25・reserved 58）。今までの道の真偽の表（`ExSetCommand.cpp` の `switch_options`）に短い名前 `sc` つきの行を足し、値は `features=` の名前 `showcmd`（既定オン・Vim と同じ）に置く。`set showcmd` `nosc` `sc!` `invsc` `sc?` は他の真偽と同じ道。見た目と字の作り方は ADR 0161 の 2026-12-17 の追補。

## 追補（2026-12-18・#2367・施主決定 D178）: `joinspaces` は active

- `joinspaces`（`js`）を `eng/vim-option-treatments.json` の reserved から active へ移した（表は `--header` で作り直した・
  active 27・reserved 56）。今までの道の真偽の表（`ExSetCommand.cpp` の `switch_options`）に `js` つきの行を足し、値は
  'wrapscan' と同じ保存しない窓の記憶（`ExWindowState.joinspaces`・`VimState.joinspaces`）。決定 1 の reserved の
  「`joinspaces` は今の振る舞い（on）のまま。D159 の前提は聞き直し中」は D178 で決着した（既定は on のまま・ADR 0015 の
  2026-12-18 の追補）。`:` の補完の候補に `set joinspaces` `set nojoinspaces` を足した（効く物だけ）。

## 追補（2026-12-18・#2355）: 文書の値の問いは評価が答え、1 行に並べられる

決定 3 の限界「名前だけの問いと設定を 1 行に並べた行（`set ff list`）は問いの答えが出ない」と「`set display?` は答えない」を
取り除いた。

1. **評価から文書の値を読む口は 1 本**: `ExWindowState.document`（`ExDocumentValues`: 言語・文字コード・保存の改行の形・
   表示形式）。値を置くのは controller の `evaluated_ex` の 1 か所（改行は `save_line_ending_of` の保存の形）。文書を
   持たない評価（`.nibrc`・候補の判定・試験）は既定値（新しい文書の値: `plain`・UTF-8・CRLF・`text`）を読む。
2. **問いは要求にしない**: `ft?` `fenc?` `ff?`（名前だけの `ft` `ff` `fileencoding` も Vim と同じく問い）と `display?` は、
   評価が `filetype=<名前>` `fileencoding=<名前>` `fileformat=<名前>` `display=text|grid` の答えを作る。答えは要求を
   持たないので、並べた行の左から順の重ね（`stacked`）がほかの引数と同じに扱い、答えが 2 つ以上なら `:set sw? ts?`
   と同じく 1 行に並べる（Vim は行を分けて出すが、Nib の知らせは 1 行）。controller の問いの道（`answer_format` と
   `answer_language` の問いの枝）は消し、`ExFormatRequest.chosen` と `ExLanguageRequest.language` は値を必ず持つ
   （選ぶ形だけが要求）。
3. 選ぶ形（`ff=unix` `ft=c`）は今までどおり要求で、1 つの引数でだけ受ける（並べた行では止まる）。Vim は `set ff=unix list`
   も通すが、本 Issue の範囲の外。
4. 実測（Vim 9.1・`-u NONE -i NONE -N -n -es`・`language messages C`・道具
   `D:/NeNeNib/scripts/20261218/2355/probe.vim`）: `set ff list` と `set list ff` は `fileformat=dos` を答えて list を
   立て、`set ff sw=4 list` は sw=4 も置き、`set ft? ff?` は 2 つを答え、`set ff foo list` は E518 で止まって list を
   立てない。試験は `nib_tests --document-format` の `verify_format_mixed_set_lines`。
5. `.nibrc` の `set ff?` `set ft?` `set ff`（名前だけの問い）は今までどおり断るが、断る種類は「文書の値」
   （`NibrcProblemKind::document_value`）から「問い」（`question`）に変わる。評価がこれらを要求でなく答えとして返すため。
