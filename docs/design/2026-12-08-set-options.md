# `:set` で断る Vim の option をどう扱うか（#2196・2026-12-08・下書き）

hide が表を見て決めるための下書き。決めるのは hide と設計席で、この文書は材料と案とおすすめを書く。ADR はこの採用案の後に書く。

- 棚卸しの正本（リポジトリの外）: `D:/NeNeNib/outputs/20261206/vim-gap-inventory.md`（Vim 9.1 の option-list 421 個を Nib の表と照らした。重さ A 5・B 99・C 293）。
- 照らした Nib の現物: まとめ枝 56 の先端 `origin/chore/2217-integration-56`（`11ee768c`・#2213 の `whichwrap` と #2193 が入っている）。行の番号はこの版の物。
- Vim の既定値の実測: `C:/Program Files/Vim/vim91/vim.exe`（`eng/vim-oracle.py` の `VIM` と同じ exe・Vim 9.1）。道具は `D:/NeNeNib/scripts/20261208/2196/measure_defaults.py`、出力は `D:/NeNeNib/temp/2196/measure/defaults.tsv`。

## 1. いま何が起きるか

Nib の `:set` が知っている Vim の option は 19 個（棚卸しの 18 個に、#2213 で入った `whichwrap` を足した数）。そのほかの名前は全部断る。

- **知らせの文。** 知らない名前は `unknown_option` で、知らせは **`Use set fontsize=, set guifont=, set (no)hlsearch or set (no)guide`**（`src/core/ExResult.cpp:2949`）。Vim の `E518: Unknown option: laststatus=2` とは違い、打った名前も出ない。昔の案内の文が残っている（この文書の範囲の外だが、表を入れる Issue で直すとよい）。値を変えられない行に違う値を置いたとき（`ts=4` `nomagic`）は `unsupported_argument` で、知らせは `Not supported: set ts=4`（`src/core/ExEvaluationFailure.cpp:40`）。
- **警告音が鳴る。** `:` の行の確定から出た断りなので鳴る（ADR 0153 の決定 1 の (a)）。
- **マクロと `.` と map の右辺はそこで打ち切る**（ADR 0022 の決定 6 と 2026-11-13 の追補の決定 4）。Vim が受けて流れる後ろの鍵が、Nib では流れない。
- **並べた行は断った名前の手前までが効く**（`:set ic laststatus=2 scs` は `ic` だけが立つ・ADR 0022 の追補の決定 6）。
- **今もう在る「同じ値なら黙って受ける」形**: 表の 4 列目が偽の行。まとめ枝 56 では `magic`（`ExResult.cpp:1081`）と `tabstop`（`ExResult.cpp:1191`）の 2 つ。`:set ts=8` は受けて `tabstop=8` と答え、何もしない。`:set ts=4` は断る（`fixed_option`・`ExResult.cpp:1603`）。

Nib は vimrc を読まないので、痛むのは手で打ったときと、マクロ・map に `:set` を入れたとき。それでも「いつもの 1 行」が断られて鍵の列が止まると、Vim の人は戸惑う。

### 甲や丁にすると何が変わるか

| | 今（断る） | 甲（同じ値なら受ける） | 丁（どんな値でも受ける） |
|---|---|---|---|
| 知らせ | 案内の文と警告音 | 今の値の答え（`laststatus=2`）。音は無し | 案が 2 つ（問い 2） |
| マクロ・`.`・map | そこで打ち切る | 流れ続ける | 流れ続ける |
| 並べた行 | 手前で止まる | 続きも効く | 続きも効く |
| 違う値 | 断る | 断る（今どおり打ち切る） | 受ける（何もしない） |
| `{name}?` | 断る | Nib の固定の値を答える（`ruler=on`） | 案が要る（今の値が無い） |
| `{name}&` | 断る | Nib の固定の値へ（今の `ts&` と同じ） | 受ける（何もしない） |

甲は「Nib がもともとそう動いている」と言える値だけを受けるので、受けた後の鍵の動きは Vim と同じ。丁は値を捨てるので、後ろの鍵の動きが Vim と違ってよい物（画面の見た目・端末・Nib に無い仕組みの細かい加減）に限る。

## 2. 扱いの 4 つ

- **甲**: Nib の固定と同じ値なら黙って受け、違う値は断る（今の `ts=8` `magic` の形を広げる）。
- **乙**: 実装する（別の Issue に切る候補）。**実装までの間は、Nib の固定の値が書ける行は甲で受ける**のをおすすめする（例: `nojoinspaces` は断り、`joinspaces` は受ける）。
- **丙**: 断るまま（Nib に当たる物が無い）。
- **丁**: どんな値でも黙って受けて何もしない。**今の Nib に無い形**なので、設けるかを問い 2 で聞く。

甲の「同じ値」の比べ方のおすすめ: 数は数で比べ（`ls=02` も 2）、`+=` `-=` `^=` は今の数の表と同じく計算した後で比べる。文字列は Vim が同じ意味に読む書き方を 1 つの表で畳む（`backspace=2` と `indent,eol,start`、並べる順が違うだけの `bin,hex` と `hex,bin`）。表に無い書き方は断る側に倒す（誤って受けるより安全）。

## 3. 数の要約

表の行は 133（知っている 19・わざと違う物と vimrc によく書く C の 11・A 5・B 98（B 99 のうち `whichwrap` は知っている側に数えた））。

| 扱い | 行の数 | 内訳 |
|---|---|---|
| 効く（今のまま） | 19 | 知っている物 |
| 別の採用案で決める | 2 | `number` `tabstop`（#2164・settings.v8） |
| 甲 | 41 | B 36・その他 5 |
| 乙 | 31 | A 5・B 26（うち既存の Issue に乗る物 13） |
| 丙 | 23 | B 19・その他 4 |
| 丁 | 17 | B 17 |

## 4. 表

列: 名前（短い名前）・型（真 = 真偽 / 数 / 文）・Vim の既定値（`-u NONE` と `-u DEFAULTS` で違う物は「NONE → DEFAULTS」と書く）・Nib の今・Nib の固定の振る舞いと出どころ・提案・理由。

実測の条件: `vim.exe -u NONE -i NONE -N -n -es -S probe.vim`（oracle と同じ `-N`。`-N` が無いと `-u NONE` は compatible で始まり、既定値が Vi の物になる）と、`-u DEFAULTS`（defaults.vim を読む）。`-es` と `--not-a-term` で値は全部同じだった。-u NONE と -u DEFAULTS で違ったのは 11 個（`incsearch` `scrolloff` `display` `mouse` `backspace` `history` `nrformats` `ruler` `ttimeout` `ttimeoutlen` `wildmenu`）。Windows の Vim は `showcmd` が -u NONE でもオン（Unix の Vim はオフ）。

oracle の既定: 鍵の fixture は `-u NONE -N` に `nocompatible` と `backspace=indent,eol,start`（`eng/vim-oracle.py:101`・ADR 0012 の決定 8）を足した Vim で測り、`nrformats=bin,hex` を毎回置く（`NIB_FIXED_SETTINGS`・`eng/vim-oracle.py:488`）。下で「oracle の既定」と書いた行は、Nib の engine がその値の Vim に合わせて作られている（fixture が守る）という意味。

### 4.1 Nib が知っている物（19・効く）

| 名前 | 型 | Vim の既定 | Nib の既定 | 注 |
|---|---|---|---|---|
| `relativenumber`（`rnu`） | 真 | off | off | 設定に保存 |
| `shiftwidth`（`sw`） | 数 | 8 | 8 | 窓の記憶（ADR 0196） |
| `expandtab`（`et`） | 真 | off | off | 窓の記憶（ADR 0196） |
| `shiftround`（`sr`） | 真 | off | off | 窓の記憶（ADR 0196） |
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
| `clipboard`（`cb`） | 文 | '' | '' | `unnamed` `unnamedplus` と空だけ |
| `filetype`（`ft`） | 文 | '' | 文書の値 | |
| `guifont`（`gfn`） | 文 | （端末の Vim には無い） | 設定 | |
| `whichwrap`（`ww`） | 文 | b,s | b,s | 窓の記憶（#2213・D136） |

### 4.2 わざと違う物と、vimrc によく書く C の物（11）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `number`（`nu`） | 真 | off | 断る（`set number` も） | 行番号はいつも出る（ADR 0008・ADR 0022 の追補の決定 4） | 別の採用案（#2164・settings.v8）で決める | 依頼書の指定。甲の考え方なら `set number` は受ける側になる事だけ書き添える |
| `tabstop`（`ts`） | 数 | 8 | 8 だけ受ける | 8 固定（ADR 0045・`ExResult.cpp:1191`） | 別の採用案（#2164・settings.v8・D124） | 同上 |
| `magic` | 真 | on | `magic` だけ受ける | 照合器は magic 固定（ADR 0022 の追補の決定 4・`ExResult.cpp:1081`） | 甲（今のまま） | もう甲の形 |
| `display`（`dy`） | 文 | '' → truncate | `grid` `text` だけ（Nib の意味） | 巨大な行の表示形式（D53・ADR 0140） | 丙（Vim の値は断るまま） | 名前が同じで意味が違う。Vim の `lastline` を受けると混ざる |
| `listchars`（`lcs`） | 文 | eol:$ | 断る | 不可視文字は `listeol` `listtab` `listwidespace` `listspace`（ADR 0193 の決定 4・D129） | 丙 | 記号を選ぶ仕組みが違う |
| `encoding`（`enc`） | 文 | utf-8 | 断る | 内部は UTF-8 固定（明文の決めは無い・実装が UTF-8） | 甲（`utf-8` `utf8` だけ受ける） | vimrc の定番の 1 行。Nib はもともと UTF-8 |
| `mouse` | 文 | a → nvi | 断る | マウスはどのモードでも効く | 甲（`a` だけ受ける） | 定番の `set mouse=a` が Nib の今と同じ |
| `fileencodings`（`fencs`） | 文 | ucs-bom,utf-8,default,latin1 | 断る | 文字コードは自動で判定（ADR 0010） | 丙 | 読み方を変える値なので、捨てると読んだ結果が Vim と違う。並べた値と同じ判定の表も無い |
| `hidden`（`hid`） | 真 | off | 断る | 未保存のままタブを切り替えられる（ADR 0056） | 甲（`hidden` を受け、`nohidden` は断る） | Vim の既定と逆だが、Nib はいつも hidden 相当 |
| `syntax`（`syn`） | 文 | '' | 断る | 言語は `filetype` の 1 本（ADR 0154）。`:syntax on/off` の命令は在る | 丙 | `filetype` と二重の道になる |
| `compatible`（`cp`） | 真 | off（`-N`） | 断る | Nib はいつも Vim の形（vi 互換の形を持たない） | 甲（`nocompatible` を受け、`compatible` は断る） | vimrc の 1 行目の定番 |

### 4.3 重さ A（5・全部 乙）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `cursorline`（`cul`） | 真 | off | 断る | 現在行の色 `current_line` をいつも描く（ADR 0017・#2162 の本文） | 乙（#2162） | Vim の既定と逆。実装までは `set cursorline` を受け `nocursorline` は断る |
| `linebreak`（`lbr`） | 真 | off | 断る | 字の間で折る `DWRITE_WORD_WRAPPING_CHARACTER`（ADR 0114 の決定 4） | 乙（新） | 英文と Markdown で語の途中で折れない。DirectWrite の書式の鍵 1 つ |
| `smartindent`（`si`） | 真 | off | 断る | 無し（`autoindent` だけ・ADR 0012 の「入れなかった形」） | 乙（新） | `{` の後の字下げ。言語ごとの規則の器が無いので手間は中〜大 |
| `softtabstop`（`sts`） | 数 | 0 | 断る | 0 相当（Tab は 1 字・oracle の既定） | 乙（#1991・D124 の段 2） | 決まっている段 |
| `undofile`（`udf`） | 真 | off | 断る | 無し（閉じれば履歴は消える） | 乙（#2157） | 実装までは `noundofile` を受ける |

### 4.4 重さ B: 画面の見た目（21）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `ambiwidth`（`ambw`） | 文 | single | 断る | 幅の曖昧な字は 1 桁（ADR 0034 の決定 7・`DisplayWidthRange.hpp`） | 甲（`single`） | `double` は表示幅の表と描画の全部に掛かり手間が大きい。日本語の人がよく書く値なので問い 5 |
| `background`（`bg`） | 文 | dark | 断る | 配色の明暗は `:colorscheme` が決める（ADR 0017） | 甲（今の配色の明暗と同じ値だけ） | Vim でも配色への合図でしかない |
| `breakindent`（`bri`） | 真 | off | 断る | 折り返した 2 行目は行頭から（ADR 0114） | 甲（off） | |
| `cmdheight`（`ch`） | 数 | 1 | 断る | `:` の行はステータスバーの左側の 1 行（D15） | 甲（1） | |
| `colorcolumn`（`cc`） | 文 | '' | 断る | 無し | 乙（#2162） | 実装までは空を受ける |
| `conceallevel`（`cole`） | 数 | 0 | 断る | 隠す字は無い | 甲（0） | |
| `cursorcolumn`（`cuc`） | 真 | off | 断る | 桁の強調は無い | 甲（off） | |
| `laststatus`（`ls`） | 数 | 1 | 断る | ステータスバーはいつも出る（ADR 0008） | 甲（2） | 定番の `set laststatus=2` が Nib の今と同じ |
| `lazyredraw`（`lz`） | 真 | off | 断る | マクロは鍵ごとに描く（ADR 0146 の決定 7） | 丁 | 描く回数だけの話で、本文と鍵の結果は変わらない |
| `numberwidth`（`nuw`） | 数 | 4 | 断る | 行番号の欄の幅は Nib が決める（ADR 0008） | 丁 | 見た目だけ |
| `pumheight`（`ph`） | 数 | 0 | 断る | 補完の面の高さは Nib が決める | 丁 | 見た目だけ |
| `ruler`（`ru`） | 真 | off → on | 断る | 位置はステータスバーの右にいつも出る（ADR 0070） | 甲（on） | 定番の 1 行 |
| `shortmess`（`shm`） | 文 | filnxtToOS | 断る | 知らせの文は Nib の形（ADR 0022 の追補の決定 7） | 丁 | 知らせの長さだけ。同じ値でも Nib の知らせは Vim と違う |
| `showbreak`（`sbr`） | 文 | '' | 断る | 折り返しの印は無い | 甲（空） | |
| `showcmd`（`sc`） | 真 | **on**（Windows） | 断る | 打ちかけの鍵は出さない（`EditorFrame` に欄が無い） | 乙（新） | Vim の既定と逆で、定番の 1 行が甲でも断られる。ステータスバーの枠の数（12・ADR 0161）に掛かる。問い 3 |
| `showmatch`（`sm`） | 真 | off | 断る | 打った括弧で相手へ跳ばない（相手の強調は在る） | 甲（off） | |
| `showmode`（`smd`） | 真 | on | 断る | モードはステータスバーにいつも出る（`EditorFrame::mode_label`） | 甲（on） | |
| `showtabline`（`stal`） | 数 | 1 | 断る | タブの帯はいつも出る（ADR 0008・0056） | 甲（2） | |
| `signcolumn`（`scl`） | 文 | auto | 断る | 印の欄は無い（診断は下線・ADR 0161） | 丁 | 見た目だけ。プラグインを使う人が書く |
| `termguicolors`（`tgc`） | 真 | off | 断る | GUI なのでいつも全色 | 丁 | gVim でも効き目が無い。端末だけの物 |
| `title` | 真 | on | 断る | 窓の題名を OS へ渡す（`EditorWindowLifecycle.cpp:522`） | 甲（on） | |

### 4.5 重さ B: スクロールと窓（11）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `equalalways`（`ea`） | 真 | on | 断る | 割った枠は等分（ADR 0148 の決定 1） | 甲（on） | |
| `jumpoptions`（`jop`） | 文 | '' | 断る | ジャンプの列は文書ごと・Vim の既定の積み方（ADR 0152） | 甲（空） | |
| `scrolljump`（`sj`） | 数 | 1 | 断る | 追従は 1 行ずつ（ADR 0019） | 甲（1） | |
| `sidescroll`（`ss`） | 数 | 0 | 断る | 最小の追従で、Vim の 1 に近い（ADR 0145 の実測の節） | 甲（1） | 「近い」で甲にしてよいかは自信が無い（6 節） |
| `sidescrolloff`（`siso`） | 数 | 0 | 断る | 0（ADR 0145 は `siso=0` で測った） | 乙（新） | `scrolloff` の横版。定番の 1 行 |
| `smoothscroll`（`sms`） | 真 | off | 断る | 折り返した行の途中で止めずに送る（ADR 0019） | 甲（off） | 自信が低い（6 節） |
| `splitbelow`（`sb`） | 真 | off | 断る | 割った後の操作中の枠は上（`EditorState.cpp:1501`・`PaneSide::first`） | 乙（新・`splitright` と 1 本） | Vim の既定と同じ。定番の 1 行 |
| `splitkeep`（`spk`） | 文 | cursor | 断る | 割ったときの送りは Nib が決める | 丁 | 見た目の送りだけ |
| `splitright`（`spr`） | 真 | off | 断る | 割った後の操作中の枠は左（同上） | 乙（新・`splitbelow` と 1 本） | 同上 |
| `winheight`（`wh`） | 数 | 1 | 断る | 枠の大きさは等分と寸法の段（ADR 0148） | 丁 | 大きさの加減だけ |
| `winwidth`（`wiw`） | 数 | 20 | 断る | 同上 | 丁 | 同上 |

### 4.6 重さ B: 編集（21）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `backspace`（`bs`） | 文 | '' → indent,eol,start | 断る | indent,eol,start（oracle の `DEFAULT_SETTINGS`・ADR 0012 の決定 8） | 甲（`indent,eol,start` と `2`） | 定番の 1 行が Nib の今と同じ |
| `cindent`（`cin`） | 真 | off | 断る | C の字下げは無い | 甲（off） | |
| `comments`（`com`） | 文 | s1:/*,mb:*,… | 断る | 注釈の行を続ける仕組みが無い | 丙 | 当たる物が無い |
| `commentstring`（`cms`） | 文 | /*%s*/ | 断る | 注釈の切り替え・折り目の印が無い | 丙 | 同上 |
| `copyindent`（`ci`） | 真 | off | 断る | oracle の既定（off）で測った `autoindent` | 甲（off） | |
| `formatoptions`（`fo`） | 文 | tcq | 断る | 自動の整形は無い。`o` は注釈を続けない（tcq と同じ振る舞い） | 甲（tcq） | 定番の `fo-=cro` は計算すると `tq` になり、甲だと断る。丁に回すかは問い 2 |
| `iskeyword`（`isk`） | 文 | @,48-57,_,192-255 | 断る | 同じ値（`VimWordMotion.cpp:48`） | 乙（新） | `w` `*` 補完の語の切れ目。手間は中 |
| `joinspaces`（`js`） | 真 | on | 断る | on（`VimStepOperators.cpp:1239`） | 乙（新） | `nojoinspaces` は定番。旗 1 つで手間は小 |
| `matchpairs`（`mps`） | 文 | (:),{:},[:] | 断る | 同じ値（`MatchPairs.hpp:12`・ADR 0152 の限界） | 乙（新） | `<:>` を足す人が多い。表を値に変える。手間は小〜中 |
| `nrformats`（`nf`） | 文 | bin,octal,hex → bin,hex | 断る | bin,hex（oracle の `NIB_FIXED_SETTINGS`） | 乙（新） | `alpha` `unsigned` を足す。手間は中 |
| `paste` | 真 | off | 断る | 貼り付けは OS の貼り付けで、字下げを足さない（Ctrl+V は OS の貼り付け・ADR 0035 の決定 9） | 丁 | 端末の貼り付けのための物。Nib では要らない |
| `preserveindent`（`pi`） | 真 | off | 断る | oracle の既定（off） | 甲（off） | |
| `selection`（`sel`） | 文 | inclusive | 断る | inclusive（oracle の既定・ADR 0018） | 乙（新） | `exclusive` は Windows の形に慣れた人向け。VISUAL の全部に掛かるので手間は中 |
| `smarttab`（`sta`） | 真 | off | 断る | off（oracle の既定） | 乙（#1991・D124 の段 2 に寄せる） | Tab の打ち方は `softtabstop` と同じ段で決めると 1 回で済む |
| `startofline`（`sol`） | 真 | on | 断る | on（oracle の既定・ADR 0027） | 乙（新） | `nostartofline` は定番。行を跳ぶ鍵が多いので手間は中 |
| `textwidth`（`tw`） | 数 | 0 | 断る | 自動の折り返しは無い | 甲（0） | 打ちながらの折り返しは `gq`（棚卸しの B）と一緒に考える |
| `tildeop`（`top`） | 真 | off | 断る | off（`VimStepOperators.cpp:1367`・ADR 0015 の決定 10） | 乙（新） | `g~` の道が在るので手間は小 |
| `virtualedit`（`ve`） | 文 | '' | 断る | 空（oracle の既定・ADR 0035） | 乙（新） | `block` を書く人が多い。キャレットが字の無い所へ行くので手間は大 |
| `wrapmargin`（`wm`） | 数 | 0 | 断る | 自動の折り返しは無い | 甲（0） | |
| `indentexpr`（`inde`） | 文 | '' | 断る | 式の仕組みが無い | 丙 | |
| `indentkeys`（`indk`） | 文 | 0{,0},… | 断る | 同上 | 丙 | |

### 4.7 重さ B: 検索・置換・補完（6）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `gdefault`（`gd`） | 真 | off | 断る | off（`:s` の `g` は書いたときだけ・ADR 0168 の決定 2） | 乙（新） | 旗の反転だけで手間は小。fixture は oracle で測れる |
| `complete`（`cpt`） | 文 | .,w,b,u,t,i | 断る | 補完の出どころは Nib が決める（言語サーバーと語） | 丙 | 並べる出どころ（タグ・include）が無い |
| `completeopt`（`cot`） | 文 | menu,preview | 断る | 補完の面の形は Nib が決める（ADR 0190） | 丙 | 同上 |
| `dictionary`（`dict`） | 文 | '' | 断る | 辞書の補完は無い | 丙 | |
| `infercase`（`inf`） | 真 | off | 断る | 補完は大小を直さない | 甲（off） | |
| `thesaurus`（`tsr`） | 文 | '' | 断る | 類語の補完は無い | 丙 | |

### 4.8 重さ B: `:` の行（7）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `history`（`hi`） | 数 | 50 → 200 | 断る | 100（`InputHistory.hpp:22`・ADR 0022 の追補） | 甲（100） | 定番の `history=1000` は断る側になる。丁でも害は無い（問い 2） |
| `report` | 数 | 2 | 断る | 2（`VimSearchNoticeKind.hpp:54`） | 甲（2） | |
| `wildchar`（`wc`） | 数 | 9（Tab） | 断る | 補完は Tab（ADR 0150） | 甲（9） | |
| `wildignore`（`wig`） | 文 | '' | 断る | ファイル名の補完は無い（`:e` は Ctrl+P の面・ADR 0064） | 丙 | |
| `wildignorecase`（`wic`） | 真 | off | 断る | 同上 | 丙 | |
| `wildmenu`（`wmnu`） | 真 | off → on | 断る | 補完の振る舞いは wildmenu の有無に依らない（`EditorControllerCommand.cpp:256`） | 丁 | 定番の 1 行。見せ方の違いだけ |
| `wildmode`（`wim`） | 文 | full | 断る | 最初の Tab は共通の頭まで、次から巡る（ADR 0150 の決定 3） | 丁 | 同じ値の書き方が決めにくい。自信が低い（6 節） |

### 4.9 重さ B: 鍵の待ち（4）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `timeout`（`to`） | 真 | on | 断る | map の待ちは時間で切れる（`MapTimeout`） | 甲（on） | |
| `timeoutlen`（`tm`） | 数 | 1000 | 断る | 1000 ms（`WindowTimer.hpp:50`） | 乙（新） | 値を窓の記憶に持ってタイマーに渡す。手間は小。実装までは 1000 を受ける |
| `ttimeout` | 真 | off → on | 断る | 端末の鍵の符号は無い | 丁 | 端末だけの物 |
| `ttimeoutlen`（`ttm`） | 数 | -1 → 100 | 断る | 同上 | 丁 | 同上 |

### 4.10 重さ B: 音（3）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `belloff`（`bo`） | 文 | '' | 断る | 鳴るのは入力行の確定とファイル操作の断りだけ、鍵の失敗は鳴らさない（ADR 0153 の決定 1・2。決定 7 が「後続」と書いた） | 乙（新・3 つで 1 本） | Nib の鳴らし方は Vim のどの値とも同じでないので甲にできない。定番の `belloff=all` を効かせる |
| `errorbells`（`eb`） | 真 | off | 断る | 同上（Vim の既定と逆に、知らせの出る断りで鳴る） | 乙（同上） | `noerrorbells` は定番で、甲だと断られる |
| `visualbell`（`vb`） | 真 | off | 断る | 画面を光らせる形は無い | 乙（同上） | `set vb t_vb=` の定番は「鳴らさない」の意味 |

### 4.11 重さ B: ファイルと保存（14）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `autoread`（`ar`） | 真 | off | 断る | ADR 0202（提案）で `features=` の名前 `autoread` として入る | 乙（#2166） | 決まっている |
| `autowrite`（`aw`） | 真 | off | 断る | 切り替えで勝手に保存しない（自動退避は別の置き場・ADR 0137） | 甲（off） | |
| `autowriteall`（`awa`） | 真 | off | 断る | 同上 | 甲（off） | |
| `backup`（`bk`） | 真 | off | 断る | 古い版を残さない（ADR 0135） | 甲（off） | `nobackup` は定番 |
| `bomb` | 真 | off | 断る | BOM は文字コードの値 `UTF-8 BOM` の 1 つ（`TextEncoding.hpp`） | 丙 | `:set fenc=` で選ぶ道が在る。乙にしても小さい（6 節） |
| `endofline`（`eol`） | 真 | on | 断る | 文書の旗（ADR 0188） | 丙 | 文書の値で、`:set` で変える道を持たない |
| `fileformats`（`ffs`） | 文 | dos,unix | 断る | CRLF と LF を判定（ADR 0010・0036） | 甲（`dos,unix`） | 自信は中（6 節） |
| `fixendofline`（`fixeol`） | 真 | on | 断る | 最後の改行を足さない（ADR 0188 の決定 5） | 甲（off） | Vim の既定と逆 |
| `modeline`（`ml`） | 真 | on | 断る | modeline を読まない | 乙（#2165） | Vim の既定と逆。実装までは `nomodeline` を受ける |
| `modelines`（`mls`） | 数 | 5 | 断る | 同上 | 乙（#2165） | |
| `swapfile`（`swf`） | 真 | on | 断る | スワップファイルは無い（代わりに自動退避・ADR 0137） | 甲（off） | 定番の `noswapfile` が Nib の今と同じ。`swapfile` を受けると守られていると誤解させる |
| `undolevels`（`ul`） | 数 | 1000 | 断る | 上限の無い履歴（ADR 0180 の選択肢 C を採らなかった） | 丁 | 同じ値が無い。自信が低い（6 節） |
| `updatetime`（`ut`） | 数 | 4000 | 断る | スワップと CursorHold が無い | 丁 | 効き目が無い。プラグインを使う人の定番 |
| `writebackup`（`wb`） | 真 | on | 断る | 一時ファイルに書いてから置き換える（ADR 0135） | 丁 | 定番の `nowritebackup` を受けても、Nib は安全な側のまま |

### 4.12 重さ B: 折りたたみとスペル（4）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `foldenable`（`fen`） | 真 | on | 断る | 折りたたみは無い | 乙（#2170 に含める） | |
| `foldlevel`（`fdl`） | 数 | 0 | 断る | 同上 | 乙（#2170 に含める） | |
| `foldmethod`（`fdm`） | 文 | manual | 断る | 同上 | 乙（#2170） | |
| `spell` | 真 | off | 断る | スペルチェックは無い | 乙（#2174） | 実装までは `nospell` を受ける |

### 4.13 重さ B: 外の道具とファイル探し（7・全部 丙）

| 名前 | 型 | Vim の既定 | Nib の今 | Nib の固定と出どころ | 提案 | 理由 |
|---|---|---|---|---|---|---|
| `equalprg`（`ep`） | 文 | '' | 断る | `=` が無い | 丙 | 外の命令を走らせる道を持たない |
| `formatprg`（`fp`） | 文 | '' | 断る | `gq` が無い（整形は言語サーバー） | 丙 | 同上 |
| `grepprg`（`gp`） | 文 | findstr /n | 断る | `:grep` は Ctrl+P の面の `!`（ADR 0167 の決定 1） | 丙 | 同上 |
| `keywordprg`（`kp`） | 文 | :help | 断る | `K` は言語サーバーの hover（ADR 0190） | 丙 | 同上 |
| `path`（`pa`） | 文 | .,, | 断る | `gf` が無い | 丙 | |
| `suffixesadd`（`sua`） | 文 | '' | 断る | 同上 | 丙 | |
| `switchbuf`（`swb`） | 文 | '' | 断る | バッファの一覧と quickfix が無い | 丙 | |

## 5. hide への問い

### 問い 1: 「Nib がもともとそう動いている値なら、黙って受ける」形を広げるか

- **決めること**: `set laststatus=2` `set ruler` `set hidden` `set noswapfile` `set nocompatible` `set mouse=a` のように、Nib がいつもその通りに動いている値を打ったら、断らずに受けるか（表の甲・41 行）。
- **変わること**: 定番の 1 行が通り、マクロや `.` が止まらなくなる。違う値（`set laststatus=0`）は今どおり断る。
- **良い点**: 受けた後の動きが Vim と同じなので嘘が無い。今の `ts=8` と同じ形なので、作りの新しさが小さい。
- **悪い点**: 表が 40 行ほど増える。Vim の既定と Nib が違う物（`ruler` `hidden` `fixeol` など）は、「Vim の既定の値」を打つと断られる。
- **おすすめ**: 設ける。あわせて、実装する予定の物（乙）も、実装までは Nib の今の値だけ受ける。

### 問い 2: 「どんな値でも受けて何もしない」形（丁）を設けるか。設けるなら知らせを出すか

- **決めること**: `set signcolumn=yes` `set termguicolors` `set wildmenu` `set nowritebackup` `set updatetime=300` のように、Nib では効き目が無く、捨てても本文と鍵の結果が変わらない物を、値を問わず受けるか（表の丁・17 行）。
- **案 A**: 黙って受ける（知らせは今の値の答えの代わりに何も出さない）。
- **案 B**: 受けて「Nib では効き目がありません: signcolumn」と 1 行知らせる。音は鳴らさず、マクロも止めない。
- **案 C**: 設けない（断るまま。甲の値だけ受ける）。
- **良い点（A・B）**: プラグインを使う人の vimrc の行が止まらない。**悪い点**: 「受けたのに何も起きない」が生まれる。A は気付けない。
- **おすすめ**: 案 B。Issue の題にある「知らせて受ける物」がこれに当たる。丁に入れるのは画面の見た目・端末・Nib に無い仕組みの細かい加減だけにし、読み方や保存を変える物（`fileencodings` `swapfile`）は入れない。迷う 3 つ（`history=1000`・`fo-=cro`・`undolevels`）を丁に入れるかもここで決めたい（おすすめは 3 つとも丁。表では `history` と `formatoptions` を甲、`undolevels` を丁に置いたので、答えで動かす）。

### 問い 3: Vim の既定と Nib の今が逆で、定番の 1 行が甲でも断られる物をどうするか

- **決めること**: `set showcmd`（Vim はオン・Nib は打ちかけの鍵を出さない）・`set nojoinspaces`・`set nostartofline`・`set noerrorbells` / `set belloff=all` のように、Nib の今が Vim と違うので甲では受けられない定番の行。
- **案**: 実装する（乙）か、実装までの間だけ丁にするか。
- **おすすめ**: 音（`belloff` `errorbells` `visualbell` の 1 本）と `joinspaces` は小さいので先に作る。`showcmd` はステータスバーの枠の数に掛かるので、見た目の決めを伴う別の Issue にし、それまでは断る。

### 問い 4: 実装する物（乙）の順

- **決めること**: 新しく切る 16 本の順。
- **おすすめの順**（効き目が大きく手間が小さい順）: ① 音を止める（`belloff` ほか）② `splitright` / `splitbelow` ③ `gdefault` ④ `joinspaces` ⑤ `timeoutlen` ⑥ `matchpairs` ⑦ `tildeop` → 次に ⑧ `sidescrolloff` ⑨ `nrformats` ⑩ `iskeyword` ⑪ `startofline` ⑫ `linebreak` ⑬ `selection` ⑭ `showcmd` → 後で ⑮ `smartindent` ⑯ `virtualedit`。どれも値は `settings.v8` まで保存しない（窓を閉じるまで）。真偽で保存したい物は `features=` の名前を検討する（D91）。

### 問い 5: 日本語の人がよく書く 2 行（`ambiwidth=double` と `fileencodings=`）

- **決めること**: `set ambiwidth=double`（曖昧な幅の字を 2 桁に）と `set fileencodings=ucs-bom,utf-8,cp932`（読むときに試す文字コードの順）を、どう扱うか。
- **今の Nib**: 曖昧な幅は 1 桁固定、文字コードは自動で判定し順は選べない。
- **案**: どちらも断るまま（表の甲と丙）／丁で受ける／実装する。
- **良い点と悪い点**: 丁で受けると止まらないが、`ambiwidth=double` は表示と桁の数え方が Vim と変わるので「受けたのに Vim と違う」が大きい。実装は表示幅の表と描画の全部に掛かり大きい。
- **おすすめ**: どちらも断るまま。`fileencodings` は Nib の自動の判定で困った声が出たときに別の採用案にする。

## 6. 自信の無い行

| 行 | 何が不確か |
|---|---|
| `sidescroll`（甲・1） | Nib の横の追従は「Vim の 1 に近い」（ADR 0145）で、同じとまでは測っていない。甲にするなら oracle で `ss=1` と比べてから |
| `smoothscroll`（甲・off） | 折り返しの行を送るときの Nib の形が `nosmoothscroll` と同じかを測っていない |
| `fileformats`（甲・dos,unix） | Nib の判定の規則（混ざったとき・lone CR）が Vim の `dos,unix` の判定と同じかは読んでいない |
| `background`（甲） | 「今の配色の明暗」を `ExWindowState` のどの値から読むか（OS の明暗か、選んだ配色か）を決めていない |
| `wildmode`（丁） | Nib の Tab は `longest:full` に近いが、同じ値として甲にするには測りが要る |
| `undolevels`（丁） | `ul=-1`（undo を切る）や `ul=0` まで受けて何もしないのは、Vim と動きが違う。0 以下だけ断る形もある |
| `copyindent` `preserveindent`（甲・off） | Nib の `autoindent` が前の行の字下げを字のまま写すなら、`copyindent` に近い。fixture が oracle の既定（off）で通っている事を根拠にした |
| `formatoptions`（甲・tcq） | `fo-=cro` の扱い（問い 2）。Nib の `o` が注釈を続けない事は手引きと棚卸しからの読みで、コードで確かめていない |
| `bomb`（丙） | `set bomb` を文字コードの値 `UTF-8 BOM` に写すのは小さいので、乙にしてもよい |
| `title`（甲・on） | Nib は題名を OS へ渡すが、Vim の `titlestring` の形ではない。丁でもよい |

## 7. 乙の Issue の案（Issue は作らない。答えの後に設計席が切る）

既存の Issue に乗る物（表の行を Issue に書き足すだけ）: `cursorline` `colorcolumn` → #2162、`softtabstop` `smarttab` → #1991（D124 の段 2）、`undofile` → #2157、`autoread` → #2166（ADR 0202）、`modeline` `modelines` → #2165、`foldmethod` `foldenable` `foldlevel` → #2170、`spell` → #2174。

新しく切る 16 本（共通の受け入れ条件: 振る舞いは oracle の fixture で守る・測れない物は Vim の文書と手の確かめを Issue に書く・`:set` の表に 1 行・`{name}?` `{name}&` `no` `inv` `!` の形は今の表の道・値は保存しない（settings.v8 まで）・手引き 3 言語の「まだできないこと」と対応表を同じ PR で直す）。

| # | 題の案 | 受け入れ条件の見当 |
|---|---|---|
| 1 | `feat(application): :set belloff=all・noerrorbells・visualbell で断りの音を止める (#2196)` | `BellPort` を呼ぶ 1 か所（`reject`）が窓の記憶の値を見る。`belloff` は `all` と空、`errorbells` `visualbell` は真偽。`set vb t_vb=` の `t_vb=` の扱いを決める。`verify_quiet_paths` と鳴る場面の scope に「止めたら 0 回」 |
| 2 | `feat(vim): :set splitright・splitbelow で割った後に操作する枠を右・下にする (#2196)` | `with_split` の `PaneSide` が値で決まる。Ctrl+\ と Ctrl+Shift+\ と `Ctrl-w v` `s` が同じ道。窓の試験 |
| 3 | `feat(vim): :set gdefault で :s の g を既定にする (#2196)` | `g` を書くと反転（Vim の実測）。`:&&` `g&` の扱いも oracle で |
| 4 | `feat(vim): :set nojoinspaces で J と :j の後の空白を 1 つにする (#2196)` | `join_spaces` が値を見る。`J` `gJ` `:j` と VISUAL の `J` の fixture |
| 5 | `feat(vim): :set timeoutlen= で map の待ちの長さを選ぶ (#2196)` | ui のタイマーが値を受ける。範囲（0 と大きな値）の扱い。`timeout` の off も同じ Issue で決める |
| 6 | `feat(vim): :set matchpairs= で % と括弧の強調の組を選ぶ (#2196)` | `MatchPairs.hpp` の表を値にする（`<:>` など 1 字の組）。括弧の色分け（ADR 0193）が同じ値を読むかを決める |
| 7 | `feat(vim): :set tildeop で ~ をオペレータにする (#2196)` | `~w` `~~` `3~` の fixture。`g~` の道を使う |
| 8 | `feat(vim): :set sidescrolloff= で横の余白を置く (#2196)` | `nowrap` の横の追従（ADR 0145）が余白を見る。viewport の fixture |
| 9 | `feat(vim): :set nrformats= で Ctrl-A の数の形（alpha・octal・unsigned）を選ぶ (#2196)` | 既定は bin,hex のまま。oracle の `NIB_FIXED_SETTINGS` と fixture の `settings` 欄の扱い |
| 10 | `feat(vim): :set iskeyword= で語の文字を選ぶ (#2196)` | `w` `e` `b` `*` `#` `iw` と補完の語が同じ値を読む（`VimWordMotion.cpp` と `VimKeywordRuns`）。速さのゲートの打鍵で悪化なし |
| 11 | `feat(vim): :set nostartofline で行を跳ぶ鍵が桁を保つ (#2196)` | `gg` `G` `dd` `>>` `<C-d>` `H` `M` `L` ほか Vim の文書の一覧の fixture |
| 12 | `feat(render): :set linebreak で語の切れ目で折り返す (#2196)` | `BodyTextLayouts` の書式の鍵に 1 つ。格子表示（ADR 0140）では効かない事を決める。`gj` `gk` の画面行と描画が同じ layout |
| 13 | `feat(vim): :set selection=exclusive で VISUAL の端を含めない (#2196)` | VISUAL の全部のオペレータの fixture。`old` の値は断るかを決める |
| 14 | `feat(render): :set showcmd で打ちかけの鍵をステータスバーに出す (#2196)` | 見た目の採用案が先（ステータスバーの枠の数 12・ADR 0161）。`d2` `"a` `q` の待ち |
| 15 | `feat(vim): :set smartindent で { の後と } の前の字下げを足す (#2196)` | `o` `O` `<CR>` の fixture。言語ごとの規則の器を作らない形で足りるかを先に調べる |
| 16 | `feat(vim): :set virtualedit=block,onemore,all で字の無い所へキャレットを置く (#2196)` | 段に切る（`block` が先）。仮想桁の表（ADR 0034）と矩形（ADR 0035）。手間は大 |

この表を入れる Issue（甲と丁の形・知らせの文の直し）は、問い 1・2 の答えの後に 1 本切る。
