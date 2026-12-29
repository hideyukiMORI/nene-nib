# `:set` で Vim の option をどう扱うか（#2196・2026-12-08 起案・採用）

- 状態: **採用**（hide の答え 2026-12-10・D158 / D159 と、2026-12-18・D178。hide に確かめ待ちの形が 1 つある・下の囲み）。表は 2026-12-17 に main へ入った（#2336・[ADR 0207](../adr/0207-set-takes-every-vim-option-name-from-one-measured-table.md)・1.5.0 の新しい物）。残るのは予約の 56 の効き目（§7）。
- **いまの扱いの正本は `eng/vim-option-treatments.json`**（名前ごとの扱いと Nib の値）と ADR 0207。この文書は決めるまでの材料と答えの記録で、下の表の「いまの扱い」は 2026-12-28 の main から写した物。
- 表の事実（名前・短い名前・型・既定・閉じた値）は `eng/vim-options.py --measure` が Vim 9.1 から読んで `eng/vim-options.json` に置き、`--header` が 2 つの JSON から `src/core/VimOptionTable.hpp` を作る。CNF-010 が照合する。
- 起案の材料（リポジトリの外）: 棚卸し `D:/NeNeNib/outputs/20261206/vim-gap-inventory.md`、既定値の実測 `D:/NeNeNib/scripts/20261208/2196/measure_defaults.py` と `D:/NeNeNib/temp/2196/measure/defaults.tsv`、専門家の役 3 人の意見 `D:/NeNeNib/outputs/20261210/notes.md` の「13 件目」。

> **決着（2026-12-29・施主決定 D196）: hide は main の形（断らずに受けて知らせる）を選んだ。下は確かめ待ちだった間の記録。**
> **hide に確かめ待ち: Nib がいつもその値で動く設定に、違う値を置いたとき**（`:set laststatus=0` `:set noshowmode` など）。
> hide の問い 1 の答え（2026-12-10）は「逆の値は断る」。main は断らずに受け、`Nib always has laststatus=2` と Nib の値を 1 行知らせ、マクロも止めない。
> この形は 2026-12-17 に設計席が選んだ物で、hide の答えと違う。理由は、vimrc の定番の行を書いただけで `.nibrc` が誤りになり保存できなくなると、D143（カスタマイズのファイル）の狙いに反すること（ADR 0207 の決定 1・6）。ADR 0207 の決定 1 は根拠に D158 も挙げるが、D158 の文はこの場合に触れていない。hide の答えが出るまで main の形のままにする。

## 1. 何が変わったか

| | 起案の時（2026-12-08） | いまの main（1.5.0） |
|---|---|---|
| 知っている Vim の名前 | 19 | 421（`:set` が並べる 383 と、GUI など別の版の 38） |
| 知らない名前の知らせ | 昔の案内の文（`Use set fontsize=, ...`）。打った名前が出ない | `E518: Unknown option: foo=1`（Vim と同じ・打った引数つき） |
| 効き目の無い名前・実装前の名前 | 断る。警告音が鳴り、マクロ・`.`・map の右辺を打ち切る | 値の型と閉じた値を検査して受け、1 行知らせる。音は無し、鍵の列は流れ続ける |
| 並べた行（`:set ic laststatus=2 scs`） | 断った名前の手前までが効く | 受けた引数では止まらず、続きも効く。断る引数では今までどおり手前で止まる |

断った行がマクロと `.` を打ち切る決め（ADR 0022 の決定 6 と 2026-11-13 の追補の決定 4）は変えていない。

## 2. 扱いの 5 つ

起案では甲・乙・丙・丁の 4 つに分けた。hide の答えの後、main では次の 5 つになった。数は Vim の 421 の名前の内訳（このほかに Nib だけの名前が 21）。

| 扱い | 数 | `:set` の答え | 起案の案との関わり |
|---|---|---|---|
| 効く（active） | 27 | 今までの道が効かせる | 起案の時の 19 と、`tabstop` `showcmd` `joinspaces` `autoread` `smartindent` `softtabstop` `magic` `display` |
| 固定（fixed） | 47 | Nib の値なら黙って受ける。違う値は受けて `Nib always has 名前=値`（上の囲み） | 甲 |
| 効き目なし（inert） | 274 | 受けて `No effect in Nib: 名前`。値は覚えない | 丁と、丙の多く（捨てても本文が失われず読み違えられもしない物） |
| 予約（reserved） | 56 | Nib の今の値なら黙って受ける。違う値は受けて `Not supported yet: 名前` | 乙と、数を持つ設定（`history` `undolevels` など） |
| 断る（refused） | 17 | 理由つきで断る。Nib の値が在る物はその値だけ受ける | 丙のうち、本文の読み方か保存の形が変わる物と、本文を守る旗 |

比べ方: 数は数で、並びと字の並びは順を問わず、同じ意味の別の書き方（`backspace=2`）は表に持つ。問い（`x?`）・`&`・`no`・`inv`・`!`・`+=` の細部は ADR 0207 の決定 3。

## 3. 下の表の数の要約

下の表の行は 133（Vim の 421 のうち、起案の時に知っていた 19・わざと違う物と vimrc によく書く物の 11・重さ A の 5・重さ B の 98）。いまの扱いで数えると、効く 27・固定 25・効き目なし 39・予約 35・断る 7。残りの 288 は `eng/vim-option-treatments.json` に在る。

## 4. 表

列: 名前（短い名前）・型（真 = 真偽 / 数 / 文）・Vim の既定値（`-u NONE` と `-u DEFAULTS` で違う物は「NONE → DEFAULTS」と書く）・いまの扱い（2026-12-28 の main）・起案の時の Nib の振る舞いと出どころ・起案の時の提案（甲 = 同じ値だけ受ける・乙 = 実装する・丙 = 断る・丁 = どんな値でも受ける）・提案の理由。**「2026-12-08」と付けた列と理由は起案の時の記録で、行の番号とコードの場所は動いている。** 提案と扱いが違う行は、扱いが勝つ。

実測の条件: `vim.exe -u NONE -i NONE -N -n -es -S probe.vim`（oracle と同じ `-N`。`-N` が無いと `-u NONE` は compatible で始まり、既定値が Vi の物になる）と、`-u DEFAULTS`（defaults.vim を読む）。`-es` と `--not-a-term` で値は全部同じだった。-u NONE と -u DEFAULTS で違ったのは 11 個（`incsearch` `scrolloff` `display` `mouse` `backspace` `history` `nrformats` `ruler` `ttimeout` `ttimeoutlen` `wildmenu`）。Windows の Vim は `showcmd` が -u NONE でもオン（Unix の Vim はオフ）。

oracle の既定: 鍵の fixture は `-u NONE -N` に `nocompatible` と `backspace=indent,eol,start`（`eng/vim-oracle.py:101`・ADR 0012 の決定 8）を足した Vim で測り、`nrformats=bin,hex` を毎回置く（`NIB_FIXED_SETTINGS`・`eng/vim-oracle.py:488`）。下で「oracle の既定」と書いた行は、Nib の engine がその値の Vim に合わせて作られている（fixture が守る）という意味。

### 4.1 起案の時から効く物（19）

| 名前 | 型 | Vim の既定 | Nib の既定 | 注 |
|---|---|---|---|---|
| `relativenumber`（`rnu`） | 真 | off | off | 設定に保存 |
| `shiftwidth`（`sw`） | 数 | 8 | 8 | 設定に保存（1.4.0 から・ADR 0196） |
| `expandtab`（`et`） | 真 | off | off | 設定に保存（1.4.0 から・ADR 0196） |
| `shiftround`（`sr`） | 真 | off | off | 設定に保存（1.4.0 から・ADR 0196） |
| `autoindent`（`ai`） | 真 | off | off | 設定に保存 |
| `list` | 真 | off | Nib の不可視文字（`features=`） | `listchars` ではなく `listeol` などで選ぶ（ADR 0193） |
| `wrap` | 真 | on | on | 設定に保存 |
| `fileencoding`（`fenc`） | 文 | '' | 文書の値 | |
| `fileformat`（`ff`） | 文 | dos | 文書の値 | |
| `ignorecase`（`ic`） | 真 | off | off | |
| `smartcase`（`scs`） | 真 | off | off | |
| `hlsearch`（`hls`） | 真 | off | **on**（D17） | 窓の状態 |
| `incsearch`（`is`） | 真 | off → on | on | 窓の状態 |
| `wrapscan`（`ws`） | 真 | on | on | 窓の状態 |
| `scrolloff`（`so`） | 数 | 0 → 5 | 0 | 設定に保存 |
| `clipboard`（`cb`） | 文 | '' | `unnamed`（1.4.0 から・ADR 0051 の追補） | `unnamed` `unnamedplus` と空だけ。設定に保存 |
| `filetype`（`ft`） | 文 | '' | 文書の値 | |
| `guifont`（`gfn`） | 文 | （端末の Vim には無い） | 設定 | |
| `whichwrap`（`ww`） | 文 | b,s | b,s | 設定に保存（1.4.0 から・#2213・D136） |

### 4.2 わざと違う物と、vimrc によく書く C の物（11）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `number`（`nu`） | 真 | off | 予約（今の値 `on`） | 行番号はいつも出る（ADR 0008・ADR 0022 の追補の決定 4） | 別の採用案（#2164・settings.v8）で決める | 依頼書の指定。甲の考え方なら `set number` は受ける側になる事だけ書き添える |
| `tabstop`（`ts`） | 数 | 8 | 効く（#2463） | 8 固定（ADR 0045・`ExResult.cpp:1191`） | 別の採用案（#2164・settings.v8・D124） | 同上 |
| `magic` | 真 | on | 効く物の行（`magic` だけ受け、`nomagic` は断る） | 照合器は magic 固定（ADR 0022 の追補の決定 4・`ExResult.cpp:1081`） | 甲（今のまま） | もう甲の形 |
| `display`（`dy`） | 文 | '' → truncate | 効く（Nib の `text` `grid`）。Vim の値は「まだ対応していません」と知らせて受ける | 巨大な行の表示形式（D53・ADR 0140） | 丙（Vim の値は断るまま） | 名前が同じで意味が違う。Vim の `lastline` を受けると混ざる |
| `listchars`（`lcs`） | 文 | eol:$ | 効き目なし | 不可視文字は `listeol` `listtab` `listwidespace` `listspace`（ADR 0193 の決定 4・D129） | 丙 | 記号を選ぶ仕組みが違う |
| `encoding`（`enc`） | 文 | utf-8 | 断る（`utf-8` か `utf8` だけ受ける） | 内部は UTF-8 固定（明文の決めは無い・実装が UTF-8） | 甲（`utf-8` `utf8` だけ受ける） | vimrc の定番の 1 行。Nib はもともと UTF-8 |
| `mouse` | 文 | a → nvi | 固定（`a`） | マウスはどのモードでも効く | 甲（`a` だけ受ける） | 定番の `set mouse=a` が Nib の今と同じ |
| `fileencodings`（`fencs`） | 文 | ucs-bom,utf-8,default,latin1 | 断る | 文字コードは自動で判定（ADR 0010） | 丙 | 読み方を変える値なので、捨てると読んだ結果が Vim と違う。並べた値と同じ判定の表も無い |
| `hidden`（`hid`） | 真 | off | 固定（`on`） | 未保存のままタブを切り替えられる（ADR 0056） | 甲（`hidden` を受け、`nohidden` は断る） | Vim の既定と逆だが、Nib はいつも hidden 相当 |
| `syntax`（`syn`） | 文 | '' | 効き目なし | 言語は `filetype` の 1 本（ADR 0154）。`:syntax on/off` の命令は在る | 丙 | `filetype` と二重の道になる |
| `compatible`（`cp`） | 真 | off（`-N`） | 固定（`off`） | Nib はいつも Vim の形（vi 互換の形を持たない） | 甲（`nocompatible` を受け、`compatible` は断る） | vimrc の 1 行目の定番 |

### 4.3 重さ A（5・全部 乙）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `cursorline`（`cul`） | 真 | off | 予約（今の値 `on`） | 現在行の色 `current_line` をいつも描く（ADR 0017・#2162 の本文） | 乙（#2162） | Vim の既定と逆。実装までは `set cursorline` を受け `nocursorline` は断る |
| `linebreak`（`lbr`） | 真 | off | 予約（今の値 `off`） | 字の間で折る `DWRITE_WORD_WRAPPING_CHARACTER`（ADR 0114 の決定 4） | 乙（新） | 英文と Markdown で語の途中で折れない。DirectWrite の書式の鍵 1 つ |
| `smartindent`（`si`） | 真 | off | 効く（#2194・#1991） | 無し（`autoindent` だけ・ADR 0012 の「入れなかった形」） | 乙（新） | `{` の後の字下げ。言語ごとの規則の器が無いので手間は中〜大 |
| `softtabstop`（`sts`） | 数 | 0 | 効く（#1991） | 0 相当（Tab は 1 字・oracle の既定） | 乙（#1991・D124 の段 2） | 決まっている段 |
| `undofile`（`udf`） | 真 | off | 予約（今の値 `off`） | 無し（閉じれば履歴は消える） | 乙（#2157） | 実装までは `noundofile` を受ける |

### 4.4 重さ B: 画面の見た目（21）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `ambiwidth`（`ambw`） | 文 | single | 断る（`single` だけ受ける） | 幅の曖昧な字は 1 桁（ADR 0034 の決定 7・`DisplayWidthRange.hpp`） | 甲（`single`） | `double` は表示幅の表と描画の全部に掛かり手間が大きい。日本語の人がよく書く値なので問い 5 |
| `background`（`bg`） | 文 | dark | 効き目なし | 配色の明暗は `:colorscheme` が決める（ADR 0017） | 甲（今の配色の明暗と同じ値だけ） | Vim でも配色への合図でしかない |
| `breakindent`（`bri`） | 真 | off | 予約（今の値 `off`） | 折り返した 2 行目は行頭から（ADR 0114） | 甲（off） | |
| `cmdheight`（`ch`） | 数 | 1 | 固定（`1`） | `:` の行はステータスバーの左側の 1 行（D15） | 甲（1） | |
| `colorcolumn`（`cc`） | 文 | '' | 予約（今の値 空） | 無し | 乙（#2162） | 実装までは空を受ける |
| `conceallevel`（`cole`） | 数 | 0 | 固定（`0`） | 隠す字は無い | 甲（0） | |
| `cursorcolumn`（`cuc`） | 真 | off | 予約（今の値 `off`） | 桁の強調は無い | 甲（off） | |
| `laststatus`（`ls`） | 数 | 1 | 固定（`2`） | ステータスバーはいつも出る（ADR 0008） | 甲（2） | 定番の `set laststatus=2` が Nib の今と同じ |
| `lazyredraw`（`lz`） | 真 | off | 効き目なし | マクロは鍵ごとに描く（ADR 0146 の決定 7） | 丁 | 描く回数だけの話で、本文と鍵の結果は変わらない |
| `numberwidth`（`nuw`） | 数 | 4 | 効き目なし | 行番号の欄の幅は Nib が決める（ADR 0008） | 丁 | 見た目だけ |
| `pumheight`（`ph`） | 数 | 0 | 効き目なし | 補完の面の高さは Nib が決める | 丁 | 見た目だけ |
| `ruler`（`ru`） | 真 | off → on | 固定（`on`） | 位置はステータスバーの右にいつも出る（ADR 0070） | 甲（on） | 定番の 1 行 |
| `shortmess`（`shm`） | 文 | filnxtToOS | 効き目なし | 知らせの文は Nib の形（ADR 0022 の追補の決定 7） | 丁 | 知らせの長さだけ。同じ値でも Nib の知らせは Vim と違う |
| `showbreak`（`sbr`） | 文 | '' | 予約（今の値 空） | 折り返しの印は無い | 甲（空） | |
| `showcmd`（`sc`） | 真 | **on**（Windows） | 効く（#2356） | 打ちかけの鍵は出さない（`EditorFrame` に欄が無い） | 乙（新） | Vim の既定と逆で、定番の 1 行が甲でも断られる。ステータスバーの枠の数（12・ADR 0161）に掛かる。問い 3 |
| `showmatch`（`sm`） | 真 | off | 固定（`off`） | 打った括弧で相手へ跳ばない（相手の強調は在る） | 甲（off） | |
| `showmode`（`smd`） | 真 | on | 固定（`on`） | モードはステータスバーにいつも出る（`EditorFrame::mode_label`） | 甲（on） | |
| `showtabline`（`stal`） | 数 | 1 | 固定（`2`） | タブの帯はいつも出る（ADR 0008・0056） | 甲（2） | |
| `signcolumn`（`scl`） | 文 | auto | 効き目なし | 印の欄は無い（診断は下線・ADR 0161） | 丁 | 見た目だけ。プラグインを使う人が書く |
| `termguicolors`（`tgc`） | 真 | off | 効き目なし | GUI なのでいつも全色 | 丁 | gVim でも効き目が無い。端末だけの物 |
| `title` | 真 | on | 固定（`on`） | 窓の題名を OS へ渡す（`EditorWindowLifecycle.cpp:522`） | 甲（on） | |

### 4.5 重さ B: スクロールと窓（11）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `equalalways`（`ea`） | 真 | on | 固定（`on`） | 割った枠は等分（ADR 0148 の決定 1） | 甲（on） | |
| `jumpoptions`（`jop`） | 文 | '' | 固定（空） | ジャンプの列は文書ごと・Vim の既定の積み方（ADR 0152） | 甲（空） | |
| `scrolljump`（`sj`） | 数 | 1 | 固定（`1`） | 追従は 1 行ずつ（ADR 0019） | 甲（1） | |
| `sidescroll`（`ss`） | 数 | 0 | 効き目なし | 最小の追従で、Vim の 1 に近い（ADR 0145 の実測の節） | 甲（1） | 「近い」で甲にしてよいかは自信が無い（6 節） |
| `sidescrolloff`（`siso`） | 数 | 0 | 予約（今の値 `0`） | 0（ADR 0145 は `siso=0` で測った） | 乙（新） | `scrolloff` の横版。定番の 1 行 |
| `smoothscroll`（`sms`） | 真 | off | 効き目なし | 折り返した行の途中で止めずに送る（ADR 0019） | 甲（off） | 自信が低い（6 節） |
| `splitbelow`（`sb`） | 真 | off | 予約（今の値 `off`） | 割った後の操作中の枠は上（`EditorState.cpp:1501`・`PaneSide::first`） | 乙（新・`splitright` と 1 本） | Vim の既定と同じ。定番の 1 行 |
| `splitkeep`（`spk`） | 文 | cursor | 効き目なし | 割ったときの送りは Nib が決める | 丁 | 見た目の送りだけ |
| `splitright`（`spr`） | 真 | off | 予約（今の値 `off`） | 割った後の操作中の枠は左（同上） | 乙（新・`splitbelow` と 1 本） | 同上 |
| `winheight`（`wh`） | 数 | 1 | 効き目なし | 枠の大きさは等分と寸法の段（ADR 0148） | 丁 | 大きさの加減だけ |
| `winwidth`（`wiw`） | 数 | 20 | 効き目なし | 同上 | 丁 | 同上 |

### 4.6 重さ B: 編集（21）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `backspace`（`bs`） | 文 | '' → indent,eol,start | 固定（`indent,eol,start` か `2`） | indent,eol,start（oracle の `DEFAULT_SETTINGS`・ADR 0012 の決定 8） | 甲（`indent,eol,start` と `2`） | 定番の 1 行が Nib の今と同じ |
| `cindent`（`cin`） | 真 | off | 固定（`off`） | C の字下げは無い | 甲（off） | |
| `comments`（`com`） | 文 | s1:/*,mb:*,… | 効き目なし | 注釈の行を続ける仕組みが無い | 丙 | 当たる物が無い |
| `commentstring`（`cms`） | 文 | /*%s*/ | 効き目なし | 注釈の切り替え・折り目の印が無い | 丙 | 同上 |
| `copyindent`（`ci`） | 真 | off | 固定（`off`） | oracle の既定（off）で測った `autoindent` | 甲（off） | |
| `formatoptions`（`fo`） | 文 | tcq | 効き目なし | 自動の整形は無い。`o` は注釈を続けない（tcq と同じ振る舞い） | 甲（tcq） | 定番の `fo-=cro` は計算すると `tq` になり、甲だと断る。丁に回すかは問い 2 |
| `iskeyword`（`isk`） | 文 | @,48-57,_,192-255 | 予約（今の値 `@,48-57,_,192-255`） | 同じ値（`VimWordMotion.cpp:48`） | 乙（新） | `w` `*` 補完の語の切れ目。手間は中 |
| `joinspaces`（`js`） | 真 | on | 効く（#2367） | on（`VimStepOperators.cpp:1239`） | 乙（新） | `nojoinspaces` は定番。旗 1 つで手間は小 |
| `matchpairs`（`mps`） | 文 | (:),{:},[:] | 予約（今の値 `(:),{:},[:]`） | 同じ値（`MatchPairs.hpp:12`・ADR 0152 の限界） | 乙（新） | `<:>` を足す人が多い。表を値に変える。手間は小〜中 |
| `nrformats`（`nf`） | 文 | bin,octal,hex → bin,hex | 予約（今の値 `bin,hex`） | bin,hex（oracle の `NIB_FIXED_SETTINGS`） | 乙（新） | `alpha` `unsigned` を足す。手間は中 |
| `paste` | 真 | off | 効き目なし | 貼り付けは OS の貼り付けで、字下げを足さない（Ctrl+V は OS の貼り付け・ADR 0035 の決定 9） | 丁 | 端末の貼り付けのための物。Nib では要らない |
| `preserveindent`（`pi`） | 真 | off | 固定（`off`） | oracle の既定（off） | 甲（off） | |
| `selection`（`sel`） | 文 | inclusive | 予約（今の値 `inclusive`） | inclusive（oracle の既定・ADR 0018） | 乙（新） | `exclusive` は Windows の形に慣れた人向け。VISUAL の全部に掛かるので手間は中 |
| `smarttab`（`sta`） | 真 | off | 予約（今の値 `off`） | off（oracle の既定） | 乙（#1991・D124 の段 2 に寄せる） | Tab の打ち方は `softtabstop` と同じ段で決めると 1 回で済む |
| `startofline`（`sol`） | 真 | on | 予約（今の値 `on`） | on（oracle の既定・ADR 0027） | 乙（新） | `nostartofline` は定番。行を跳ぶ鍵が多いので手間は中 |
| `textwidth`（`tw`） | 数 | 0 | 予約（今の値 `0`） | 自動の折り返しは無い | 甲（0） | 打ちながらの折り返しは `gq`（棚卸しの B）と一緒に考える |
| `tildeop`（`top`） | 真 | off | 予約（今の値 `off`） | off（`VimStepOperators.cpp:1367`・ADR 0015 の決定 10） | 乙（新） | `g~` の道が在るので手間は小 |
| `virtualedit`（`ve`） | 文 | '' | 予約（今の値 空） | 空（oracle の既定・ADR 0035） | 乙（新） | `block` を書く人が多い。キャレットが字の無い所へ行くので手間は大 |
| `wrapmargin`（`wm`） | 数 | 0 | 予約（今の値 `0`） | 自動の折り返しは無い | 甲（0） | |
| `indentexpr`（`inde`） | 文 | '' | 効き目なし | 式の仕組みが無い | 丙 | |
| `indentkeys`（`indk`） | 文 | 0{,0},… | 効き目なし | 同上 | 丙 | |

### 4.7 重さ B: 検索・置換・補完（6）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `gdefault`（`gd`） | 真 | off | 予約（今の値 `off`） | off（`:s` の `g` は書いたときだけ・ADR 0168 の決定 2） | 乙（新） | 旗の反転だけで手間は小。fixture は oracle で測れる |
| `complete`（`cpt`） | 文 | .,w,b,u,t,i | 効き目なし | 補完の出どころは Nib が決める（言語サーバーと語） | 丙 | 並べる出どころ（タグ・include）が無い |
| `completeopt`（`cot`） | 文 | menu,preview | 効き目なし | 補完の面の形は Nib が決める（ADR 0190） | 丙 | 同上 |
| `dictionary`（`dict`） | 文 | '' | 効き目なし | 辞書の補完は無い | 丙 | |
| `infercase`（`inf`） | 真 | off | 固定（`off`） | 補完は大小を直さない | 甲（off） | |
| `thesaurus`（`tsr`） | 文 | '' | 効き目なし | 類語の補完は無い | 丙 | |

### 4.8 重さ B: `:` の行（7）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `history`（`hi`） | 数 | 50 → 200 | 予約（今の値 `100`） | 100（`InputHistory.hpp:22`・ADR 0022 の追補） | 甲（100） | 定番の `history=1000` は断る側になる。丁でも害は無い（問い 2） |
| `report` | 数 | 2 | 予約（今の値 `2`） | 2（`VimSearchNoticeKind.hpp:54`） | 甲（2） | |
| `wildchar`（`wc`） | 数 | 9（Tab） | 固定（`9`） | 補完は Tab（ADR 0150） | 甲（9） | |
| `wildignore`（`wig`） | 文 | '' | 効き目なし | ファイル名の補完は無い（`:e` は Ctrl+P の面・ADR 0064） | 丙 | |
| `wildignorecase`（`wic`） | 真 | off | 効き目なし | 同上 | 丙 | |
| `wildmenu`（`wmnu`） | 真 | off → on | 効き目なし | 補完の振る舞いは wildmenu の有無に依らない（`EditorControllerCommand.cpp:256`） | 丁 | 定番の 1 行。見せ方の違いだけ |
| `wildmode`（`wim`） | 文 | full | 効き目なし | 最初の Tab は共通の頭まで、次から巡る（ADR 0150 の決定 3） | 丁 | 同じ値の書き方が決めにくい。自信が低い（6 節） |

### 4.9 重さ B: 鍵の待ち（4）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `timeout`（`to`） | 真 | on | 固定（`on`） | map の待ちは時間で切れる（`MapTimeout`） | 甲（on） | |
| `timeoutlen`（`tm`） | 数 | 1000 | 予約（今の値 `1000`） | 1000 ms（`WindowTimer.hpp:50`） | 乙（新） | 値を窓の記憶に持ってタイマーに渡す。手間は小。実装までは 1000 を受ける |
| `ttimeout` | 真 | off → on | 効き目なし | 端末の鍵の符号は無い | 丁 | 端末だけの物 |
| `ttimeoutlen`（`ttm`） | 数 | -1 → 100 | 効き目なし | 同上 | 丁 | 同上 |

### 4.10 重さ B: 音（3）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `belloff`（`bo`） | 文 | '' | 予約 | 鳴るのは入力行の確定とファイル操作の断りだけ、鍵の失敗は鳴らさない（ADR 0153 の決定 1・2。決定 7 が「後続」と書いた） | 乙（新・3 つで 1 本） | Nib の鳴らし方は Vim のどの値とも同じでないので甲にできない。定番の `belloff=all` を効かせる |
| `errorbells`（`eb`） | 真 | off | 予約 | 同上（Vim の既定と逆に、知らせの出る断りで鳴る） | 乙（同上） | `noerrorbells` は定番で、甲だと断られる |
| `visualbell`（`vb`） | 真 | off | 予約 | 画面を光らせる形は無い | 乙（同上） | `set vb t_vb=` の定番は「鳴らさない」の意味 |

### 4.11 重さ B: ファイルと保存（14）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `autoread`（`ar`） | 真 | off | 効く（#2327） | ADR 0202（提案）で `features=` の名前 `autoread` として入る | 乙（#2166） | 決まっている |
| `autowrite`（`aw`） | 真 | off | 固定（`off`） | 切り替えで勝手に保存しない（自動退避は別の置き場・ADR 0137） | 甲（off） | |
| `autowriteall`（`awa`） | 真 | off | 固定（`off`） | 同上 | 甲（off） | |
| `backup`（`bk`） | 真 | off | 固定（`off`） | 古い版を残さない（ADR 0135） | 甲（off） | `nobackup` は定番 |
| `bomb` | 真 | off | 断る | BOM は文字コードの値 `UTF-8 BOM` の 1 つ（`TextEncoding.hpp`） | 丙 | `:set fenc=` で選ぶ道が在る。乙にしても小さい（6 節） |
| `endofline`（`eol`） | 真 | on | 断る | 文書の旗（ADR 0188） | 丙 | 文書の値で、`:set` で変える道を持たない |
| `fileformats`（`ffs`） | 文 | dos,unix | 断る（`dos,unix` だけ受ける） | CRLF と LF を判定（ADR 0010・0036） | 甲（`dos,unix`） | 自信は中（6 節） |
| `fixendofline`（`fixeol`） | 真 | on | 断る（`off` だけ受ける） | 最後の改行を足さない（ADR 0188 の決定 5） | 甲（off） | Vim の既定と逆 |
| `modeline`（`ml`） | 真 | on | 予約（今の値 `off`） | modeline を読まない | 乙（#2165） | Vim の既定と逆。実装までは `nomodeline` を受ける |
| `modelines`（`mls`） | 数 | 5 | 予約 | 同上 | 乙（#2165） | |
| `swapfile`（`swf`） | 真 | on | 固定（`off`） | スワップファイルは無い（代わりに自動退避・ADR 0137） | 甲（off） | 定番の `noswapfile` が Nib の今と同じ。`swapfile` を受けると守られていると誤解させる |
| `undolevels`（`ul`） | 数 | 1000 | 予約 | 上限の無い履歴（ADR 0180 の選択肢 C を採らなかった） | 丁 | 同じ値が無い。自信が低い（6 節） |
| `updatetime`（`ut`） | 数 | 4000 | 効き目なし | スワップと CursorHold が無い | 丁 | 効き目が無い。プラグインを使う人の定番 |
| `writebackup`（`wb`） | 真 | on | 効き目なし | 一時ファイルに書いてから置き換える（ADR 0135） | 丁 | 定番の `nowritebackup` を受けても、Nib は安全な側のまま |

### 4.12 重さ B: 折りたたみとスペル（4）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `foldenable`（`fen`） | 真 | on | 予約 | 折りたたみは無い | 乙（#2170 に含める） | |
| `foldlevel`（`fdl`） | 数 | 0 | 予約 | 同上 | 乙（#2170 に含める） | |
| `foldmethod`（`fdm`） | 文 | manual | 予約 | 同上 | 乙（#2170） | |
| `spell` | 真 | off | 予約（今の値 `off`） | スペルチェックは無い | 乙（#2174） | 実装までは `nospell` を受ける |

### 4.13 重さ B: 外の道具とファイル探し（7・全部 丙）

| 名前 | 型 | Vim の既定 | いまの扱い（main） | 2026-12-08 の Nib の振る舞いと出どころ | 2026-12-08 の提案 | 提案の理由 |
|---|---|---|---|---|---|---|
| `equalprg`（`ep`） | 文 | '' | 効き目なし | `=` が無い | 丙 | 外の命令を走らせる道を持たない |
| `formatprg`（`fp`） | 文 | '' | 効き目なし | `gq` が無い（整形は言語サーバー） | 丙 | 同上 |
| `grepprg`（`gp`） | 文 | findstr /n | 効き目なし | `:grep` は Ctrl+P の面の `!`（ADR 0167 の決定 1） | 丙 | 同上 |
| `keywordprg`（`kp`） | 文 | :help | 効き目なし | `K` は言語サーバーの hover（ADR 0190） | 丙 | 同上 |
| `path`（`pa`） | 文 | .,, | 効き目なし | `gf` が無い | 丙 | |
| `suffixesadd`（`sua`） | 文 | '' | 効き目なし | 同上 | 丙 | |
| `switchbuf`（`swb`） | 文 | '' | 効き目なし | バッファの一覧と quickfix が無い | 丙 | |

## 5. hide への問いと答え

問いの全文（案・良い点・悪い点）は、この文書の 2026-12-08 の版（`e06e1f5d`）に在る。

| 問い | hide の答え | いまの main |
|---|---|---|
| 1. Nib がもともとそう動いている値なら、黙って受けるか | **受ける。逆の値は断る**（2026-12-10・#2196 のコメント） | その値は黙って受ける。**逆の値は断らずに受けて知らせる（答えと違う・頭の囲み・確かめ待ち）** |
| 2. 効き目の無い option を受けるか。知らせるか | **受けて 1 行知らせる**（2026-12-10・D158）。Vim に実在する名前だけ。効き目なしと予約を分類でも文でも分け、値の型と列挙は検査する。`history` `undolevels` などは予約として受けて「まだ対応していません」と知らせる。表は Vim 9.1 から作って照合し、Neovim 専用の名前は断る | そのとおり。知らせの文は英語だけ（`:` の行の知らせの今の形。表示言語の表へ移すのは #1585） |
| 3. Vim の既定と Nib の今が逆の定番 | **音以外は Vim の既定に合わせる**（2026-12-10・D159）。音は鳴らさないまま `:set` で選べるようにする。**`joinspaces` の既定は空白 2 つのまま、`:set nojoinspaces` で 1 つ**（2026-12-18・D178。D159 の「空白 1 つ」を置き換えた） | `showcmd` は既定オンで効く（#2356）。`nojoinspaces` は効く（#2367）。`startofline` は今の振る舞いが Vim の既定（オン）と同じで、`nostartofline` は予約。音の 3 つ（`belloff` `errorbells` `visualbell`）は予約 |
| 4. 実装する物の順 | **設計席に任せる**（2026-12-10・D159） | §7 |
| 5. `ambiwidth=double` と `fileencodings=` | **断るまま**（2026-12-10・D159） | 理由つきで断る（`ambiwidth=single` は黙って受ける） |

設定ファイルの読みで「知らせはまとめて 1 回・後から見直せる場所」（hide が取り入れた指摘 4）は、`.nibrc`（#2200・ADR 0206）の側で扱う。

## 6. 起案の時に自信の無かった行

「扱い」は main の現物。測りで確かめた記録をこの文書では持っていない行は、そう書く。

| 行 | 起案の時に不確かだった事 | いまの扱い |
|---|---|---|
| `sidescroll` | Nib の横の追従は「Vim の 1 に近い」（ADR 0145）で、同じとまでは測っていない | 効き目なし（黙って受けない） |
| `smoothscroll` | 折り返しの行を送るときの形が `nosmoothscroll` と同じか測っていない | 効き目なし（黙って受けない） |
| `fileformats` | 改行の判定の規則（混ざったとき・lone CR）が Vim の `dos,unix` と同じか読んでいない | 断る（`dos,unix` だけ黙って受ける）。判定の細部を比べた記録は無い |
| `background` | 「今の配色の明暗」をどこから読むか決めていない | 効き目なし |
| `wildmode` | Nib の Tab は `longest:full` に近いが、測っていない | 効き目なし |
| `undolevels` | `-1` や `0` まで受けて何もしないのは Vim と動きが違う | 予約（知らせて受ける） |
| `copyindent` `preserveindent` | fixture が oracle の既定（off）で通っている事だけが根拠 | 固定（off）。個別に測った記録は無い |
| `formatoptions` | Nib の `o` が注釈を続けない事をコードで確かめていない | 効き目なし（`fo-=cro` も受けて知らせる） |
| `bomb` | 文字コードの値 `UTF-8 BOM` に写すのは小さいので、実装してもよい | 断る |
| `title` | Nib の題名は Vim の `titlestring` の形ではない | 固定（on） |

## 7. 残り: 予約の 56 の効き目

共通の受け入れ条件: 振る舞いは oracle の fixture で守る・測れない物は Vim の文書と手の確かめを Issue に書く・`eng/vim-option-treatments.json` で予約から効くへ移して `--header` で作り直す・手引き 3 言語を同じ PR で直す。

| 組 | 名前 | Issue |
|---|---|---|
| 折り返しの見た目と横の余白 | `linebreak` `breakat` `breakindent` `breakindentopt` `showbreak` `cursorcolumn` `sidescrolloff` | #2195（`showbreak` は今回入れない・D163） |
| 桁の線と現在行 | `colorcolumn` `cursorline` | #2162 |
| 字下げ | `smarttab` `varsofttabstop` `vartabstop` | `smarttab` は #1991 に寄せる案。ほかは未起票 |
| 閉じた後の undo | `undofile` `undodir` | #2157 |
| modeline | `modeline` `modelines` | #2165 |
| 折りたたみ | `foldclose` `foldcolumn` `foldenable` `foldexpr` `foldignore` `foldlevel` `foldlevelstart` `foldmarker` `foldmethod` `foldminlines` `foldnestmax` `foldopen` `foldtext` | #2170 |
| スペル | `spell` `spellcapcheck` `spellfile` `spelllang` `spelloptions` `spellsuggest` | #2174 |
| 起案の順で次に切る物 | ① 音（`belloff` `errorbells` `visualbell`）② `splitright` `splitbelow` ③ `gdefault` ④ `timeoutlen` ⑤ `matchpairs` ⑥ `tildeop` ⑦ `nrformats` ⑧ `iskeyword` ⑨ `startofline` ⑩ `selection` ⑪ `virtualedit` | 未起票（順は設計席・D159） |
| 時期を決めていない物 | `number` `history` `undolevels` `report` `scroll` `textwidth` `wrapmargin` | 未起票 |

起案の 16 本のうち、`joinspaces`（#2367）・`showcmd`（#2356）・`smartindent`（#2194）は main に入った。切るときの受け入れ条件の見当:

| 名前 | 受け入れ条件の見当 |
|---|---|
| `belloff` ほか | `BellPort` を呼ぶ所が値を見る。`belloff` は `all` と空、`errorbells` `visualbell` は真偽。`set vb t_vb=` の定番。鳴る場面の試験に「止めたら 0 回」 |
| `splitright` `splitbelow` | `with_split` の `PaneSide` が値で決まる。Ctrl+\ と Ctrl+Shift+\ と `Ctrl-w v` `s` が同じ道 |
| `gdefault` | `g` を書くと反転（Vim の実測）。`:&&` `g&` の扱いも oracle で |
| `timeoutlen` | ui のタイマーが値を受ける。0 と大きな値の扱い。`timeout` の off も同じ Issue で決める |
| `matchpairs` | `MatchPairs.hpp` の表を値にする。括弧の色分け（ADR 0193）が同じ値を読むかを決める |
| `tildeop` | `~w` `~~` `3~` の fixture。`g~` の道を使う |
| `nrformats` | 既定は bin,hex のまま。oracle の `NIB_FIXED_SETTINGS` と fixture の `settings` 欄の扱い |
| `iskeyword` | `w` `e` `b` `*` `#` `iw` と補完の語が同じ値を読む。速さのゲートの打鍵で悪化なし |
| `startofline` | `nostartofline` の `gg` `G` `dd` `>>` `<C-d>` `H` `M` `L` ほか Vim の文書の一覧の fixture |
| `selection` | `exclusive` の VISUAL の全部のオペレータの fixture。`old` は断るかを決める |
| `virtualedit` | 段に切る（`block` が先）。仮想桁の表（ADR 0034）と矩形（ADR 0035）。手間は大 |
