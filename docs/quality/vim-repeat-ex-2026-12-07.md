# `@:` と `":` の Vim 9.1 の実測（2026-12-07・#2192 の段 B）

`tests/unit/VimRepeatExTests.cpp`（scope `--vim-repeat-ex`）の期待値の元の記録。

## なぜ fixture にしないか

oracle（`eng/vim-oracle.py`）は鍵を 1 本の `:normal!` に流す。Vim は `:normal` の中で確定した `:` の行を打たれた行と見なさず（`getcmdline` の `some_key_typed` が偽）、`":` も `:` の履歴も書かない。そのため oracle では `:s/a/X/<CR>j@:` が E30 になり、`@:` と `":` を測れない。
oracle を `feedkeys` の形に書き換えて全 fixture を作り直すことはしない（設計席の決め・2026-12-07）。代わりに下の script で測った値を、名指しの試験の表に書く。

## 測り方

- Vim 9.1（`C:/Program Files/Vim/vim91/vim.exe`・`-u NONE -i NONE -N -n --not-a-term`）。
- 鍵は `feedkeys(…, 'xt')` で流す（打った鍵として扱われ、`":` と履歴が書かれる）。
- 終わった後の本文・カーソル（行, バイトの桁）・`":`・`""`・`"q` を書き出す。
- 同じ script と cases は `D:/NeNeNib/scripts/20261207/2192-at-colon/` にもある。繰り返すときは `sh measure.sh cases.txt`。

```sh
#!/bin/sh
# Vim 9.1 で `@:` と `":` を測る（#2192 の段 B）。oracle の `:normal!` では `":` が書かれないので、
# feedkeys(..., 'xt') で鍵を「打った」形で流す。使い方: sh measure.sh cases.txt
# cases.txt の 1 行は「名前<TAB>本文（printf の形）<TAB>鍵（Vim の "..." の中の形）[<TAB>設定]」。
# 設定（省略可）は鍵の前に流す Ex の行（| で区切る・例 set wildmenu）。
# 出力は 1 件 1 行: 本文の行を | でつなぎ、cursor=行,桁・colon=":・unnamed=""・q="q・a="a・
# minus="-・m=g:m（鍵の中の \<Cmd>let g:m=mode()\<CR> などで置いた値・置かなければ空）。
VIM="${VIM_EXE:-C:/Program Files/Vim/vim91/vim.exe}"
cases="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
work="$(mktemp -d "${TMPDIR:-D:/NeNeNib/temp}/at-colon.XXXXXX")"
cd "$work" || exit 1
while IFS='	' read -r name text keys settings; do
  [ -z "$name" ] && continue
  case "$name" in \#*) continue;; esac
  printf "$text" > input.txt
  cat > p.vim <<VIM
set nocompatible
set backspace=indent,eol,start
let g:m = ''
$settings
call feedkeys("$keys", 'xt')
call writefile(getline(1, '\$') + ['cursor=' . line('.') . ',' . col('.'), 'colon=' . strtrans(getreg(':')), 'unnamed=' . strtrans(getreg('"')), 'q=' . strtrans(getreg('q')), 'a=' . strtrans(getreg('a')), 'minus=' . strtrans(getreg('-')), 'm=' . strtrans(g:m)], 'out.txt')
qa!
VIM
  rm -f out.txt
  "$VIM" -u NONE -i NONE -N -n --not-a-term -S p.vim input.txt >/dev/null 2>&1
  printf '%s\t' "$name"; tr '\n' '|' < out.txt; echo
done < "$cases"
```

cases.txt（名前・本文（printf の形）・鍵（Vim の `"..."` の中の形）をタブで区切る）:

```text
at-colon	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>j@:
count2	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>j2@:
count3	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>j3@:
count-range	a1 a\na2 a\na3 a\na4 a\n	:s/a/X/\<CR>j2@:j@:
at-at	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>j@:j@@
put-colon	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>j\":p
put-colon-before	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>j\":P
put-colon-count	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>j2\":p
ctrl-r-colon	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>j:\<C-r>:\<CR>
insert-ctrl-r-colon	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>jA \<C-r>:\<Esc>
macro-records-at	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>jqq@:qj@q
macro-with-ex	a1 a\na2 a\na3 a\n	qq:s/a/Y/\<CR>qj:s/2/Z/\<CR>j@q@:
global	a1 a\na2 a\na3 a\n	:g/2/s/a/Y/\<CR>gg@:
dot-after	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>jx@:j.
dot-after-at	a1 a\na2 a\na3 a\n	x:s/a/X/\<CR>j@:j.
none	a1 a\na2 a\na3 a\n	@:
fail-only	a1 a\na2 a\na3 a\n	:s/zz/X/\<CR>
fail-then-at	a1 a\na2 a\nzz\n	:s/a/X/\<CR>jj@:k@:
esc-keeps	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>:s/2/Q/\<Esc>j@:
history-recall	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>:s/2/Q/\<CR>j:\<Up>\<Up>\<CR>j@:
yank-into	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>\":yy
delete-into	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>\":dd
x-into	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>\":x
change-into	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>\":cwQ\<Esc>
put-empty	a1 a\na2 a\na3 a\n	\":p
search-not-colon	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>/3\<CR>@:
at-colon-moves	a1 a\na2 a\na3 a\n	:2\<CR>gg@:
set-then-at	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>:normal! j\<CR>@:
recording-dot	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>qqjxq@:.
```

## 結果

```text
at-colon	X1 a|X2 a|a3 a|cursor=2,1|colon=s/a/X/|unnamed=|q=|
count2	X1 a|X2 X|a3 a|cursor=2,1|colon=s/a/X/|unnamed=|q=|
count3	X1 a|X2 X|a3 a|cursor=2,1|colon=s/a/X/|unnamed=|q=|
count-range	X1 a|X2 X|X3 a|a4 a|cursor=3,1|colon=s/a/X/|unnamed=|q=|
at-at	X1 a|X2 a|X3 a|cursor=3,1|colon=s/a/X/|unnamed=|q=|
put-colon	X1 a|as/a/X/2 a|a3 a|cursor=2,7|colon=s/a/X/|unnamed=|q=|
put-colon-before	X1 a|s/a/X/a2 a|a3 a|cursor=2,6|colon=s/a/X/|unnamed=|q=|
put-colon-count	X1 a|as/a/X/s/a/X/2 a|a3 a|cursor=2,13|colon=s/a/X/|unnamed=|q=|
ctrl-r-colon	X1 a|X2 a|a3 a|cursor=2,1|colon=s/a/X/|unnamed=|q=|
insert-ctrl-r-colon	X1 a|a2 a s/a/X/|a3 a|cursor=2,11|colon=s/a/X/|unnamed=|q=|
macro-records-at	X1 a|X2 a|X3 a|cursor=3,1|colon=s/a/X/|unnamed=|q=@:|
macro-with-ex	Y1 a|aZ a|Y3 a|cursor=3,1|colon=s/2/Z/|unnamed=|q=:s/a/Y/^M|
global	a1 a|Y2 Y|a3 a|cursor=2,1|colon=g/2/s/a/Y/|unnamed=|q=|
dot-after	X1 a|2 X|3 a|cursor=3,1|colon=s/a/X/|unnamed=a|q=|
dot-after-at	1 X|X2 a|3 a|cursor=3,1|colon=s/a/X/|unnamed=a|q=|
none	a1 a|a2 a|a3 a|cursor=1,1|colon=|unnamed=|q=|
fail-only	a1 a|a2 a|a3 a|cursor=1,1|colon=s/zz/X/|unnamed=|q=|
fail-then-at	X1 a|X2 a|zz|cursor=2,1|colon=s/a/X/|unnamed=|q=|
esc-keeps	X1 a|X2 a|a3 a|cursor=2,1|colon=s/a/X/|unnamed=|q=|
history-recall	X1 a|X2 a|X3 a|cursor=3,1|colon=s/a/X/|unnamed=|q=|
yank-into	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|
delete-into	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|
x-into	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|
change-into	QX1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|
put-empty	a1 a|a2 a|a3 a|cursor=1,1|colon=|unnamed=|q=|
search-not-colon	X1 a|a2 a|X3 a|cursor=3,1|colon=s/a/X/|unnamed=|q=|
at-colon-moves	a1 a|a2 a|a3 a|cursor=2,1|colon=2|unnamed=|q=|
set-then-at	X1 a|a2 a|a3 a|cursor=3,1|colon=normal! j|unnamed=|q=|
recording-dot	X1 a| X|a3 a|cursor=2,1|colon=s/a/X/|unnamed=2|q=jx|
```

## Nib の写し方

- `":` は Ex の行を履歴に足す 1 か所（打った鍵があるとき）で置く。マクロ・`.`・`map` の右辺・`@:` が確定した行は置かない（`macro-with-ex`）。失敗した行も置く（`fail-only`）。
- `@:` は `":` の本文を `:` の行として鍵に流す（Vim の `do_execreg`）。Ex を実行する道は打った `:` の行と同じ 1 本で、回数は `@{reg}` と同じ周の数、`@@` は `:` を繰り返す。
- `set-then-at` は Nib に `:normal` の命令が無いので試験の表に入れていない。
- `":yy` `":dd` `":x` は鳴って何もしない（`yank-into` `delete-into` `x-into`）。`":cw` は Vim では消さずに INSERT へ入る（`change-into`）が、Nib は同じく鳴って何もしない（手引きの「Vim との細かい違い」に書いた）。

## 追加の測定（レビューの M1・m1・m2 の後・同じ script）

script は 4 欄目（鍵の前に流す設定）と、`a=` `minus=` `m=` の欄を足した（`m=` は鍵の中の `\<Cmd>let g:m=…\<CR>` で置く値で、VISUAL を抜けたかを `mode()` で、補完の途中の行を `getcmdline()` で読む）。上の結果の行は足す前の形（4 欄目と後ろの 3 欄が無い）。

cases2.txt（VISUAL と矩形の書く命令・`Ctrl-R Ctrl-O` / `Ctrl-R Ctrl-P`・Tab の補完の途中の Ctrl-P / Ctrl-N）:

```text
v-d	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>v\":d\<Cmd>let g:m=mode()\<CR>
v-d-empty	a1 a\na2 a\na3 a\n	v\":d\<Cmd>let g:m=mode()\<CR>
v-y	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>vl\":y\<Cmd>let g:m=mode()\<CR>
V-y	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>V\":y\<Cmd>let g:m=mode()\<CR>
V-d	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>V\":d\<Cmd>let g:m=mode()\<CR>
ctrl-v-d	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>\<C-v>j\":d\<Cmd>let g:m=mode()\<CR>
ctrl-v-y	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>\<C-v>j\":y\<Cmd>let g:m=mode()\<CR>
v-c	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>v\":cQ\<Cmd>let g:m=mode()\<CR>\<Esc>
v-D	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>v\":D\<Cmd>let g:m=mode()\<CR>
v-X	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>v\":X\<Cmd>let g:m=mode()\<CR>
v-Y	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>v\":Y\<Cmd>let g:m=mode()\<CR>
v-C	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>v\":CQ\<Cmd>let g:m=mode()\<CR>\<Esc>
v-x	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>v\":x\<Cmd>let g:m=mode()\<CR>
ctrl-v-c	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>\<C-v>j\":cQ\<Cmd>let g:m=mode()\<CR>\<Esc>
n-x-mode	a1 a\na2 a\na3 a\n	:s/a/X/\<CR>\":x\<Cmd>let g:m=mode()\<CR>
ctrl-r-ctrl-p	foo bar foo\n	\"ayiw:s/\<C-r>\<C-p>a/X/g\<CR>
ctrl-r-ctrl-o	foo bar foo\n	\"ayiw:s/\<C-r>\<C-o>a/X/g\<CR>
ctrl-r-ctrl-p-word	foo bar foo\n	:s/\<C-r>\<C-p>\<C-w>/X/g\<CR>
ctrl-r-ctrl-o-p-a	foo bar foo\n	\"ayiw:s/\<C-r>\<C-o>\<C-p>a/X/g\<CR>
tab-ctrl-p-nowild	a1 a\na2 a\na3 a\n	:sy\<Tab>\<Tab>\<C-p>\<Cmd>let g:m=getcmdline()\<CR>\<Esc>	set nowildmenu
tab-ctrl-n-nowild	a1 a\na2 a\na3 a\n	:sy\<Tab>\<C-n>\<Cmd>let g:m=getcmdline()\<CR>\<Esc>	set nowildmenu
tab-ctrl-p-wild	a1 a\na2 a\na3 a\n	:sy\<Tab>\<Tab>\<C-p>\<Cmd>let g:m=getcmdline()\<CR>\<Esc>	set wildmenu
tab-ctrl-n-wild	a1 a\na2 a\na3 a\n	:sy\<Tab>\<C-n>\<Cmd>let g:m=getcmdline()\<CR>\<Esc>	set wildmenu
tab-once	a1 a\na2 a\na3 a\n	:sy\<Tab>\<Cmd>let g:m=getcmdline()\<CR>\<Esc>	set nowildmenu
tab-twice	a1 a\na2 a\na3 a\n	:sy\<Tab>\<Tab>\<Cmd>let g:m=getcmdline()\<CR>\<Esc>	set nowildmenu
hist-ctrl-p	a1 a\na2 a\na3 a\n	:set ws\<CR>:sy\<C-p>\<Cmd>let g:m=getcmdline()\<CR>\<Esc>	set nowildmenu
tab-single-ctrl-p	a1 a\na2 a\na3 a\n	:set ws\<CR>:colorsch\<Tab>\<C-p>\<Cmd>let g:m=getcmdline()\<CR>\<Esc>	set nowildmenu
tab-single-ctrl-p-wild	a1 a\na2 a\na3 a\n	:set ws\<CR>:colorsch\<Tab>\<C-p>\<Cmd>let g:m=getcmdline()\<CR>\<Esc>	set wildmenu
```

```text
v-d	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
v-d-empty	a1 a|a2 a|a3 a|cursor=1,1|colon=|unnamed=|q=|a=|minus=|m=n|
v-y	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
V-y	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
V-d	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
ctrl-v-d	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
ctrl-v-y	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
v-c	QX1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=i|
v-D	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
v-X	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
v-Y	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
v-C	QX1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=i|
v-x	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
ctrl-v-c	QX1 a|Qa2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=i|
n-x-mode	X1 a|a2 a|a3 a|cursor=1,1|colon=s/a/X/|unnamed=|q=|a=|minus=|m=n|
ctrl-r-ctrl-p	foo bXr foo|cursor=1,1|colon=s/a/X/g|unnamed=foo|q=|a=foo|minus=|m=|
ctrl-r-ctrl-o	X bar X|cursor=1,1|colon=s/foo/X/g|unnamed=foo|q=|a=foo|minus=|m=|
ctrl-r-ctrl-p-word	foo bar foo|cursor=1,1|colon=s/X/g|unnamed=|q=|a=|minus=|m=|
ctrl-r-ctrl-o-p-a	foo bXr foo|cursor=1,1|colon=s/a/X/g|unnamed=foo|q=|a=foo|minus=|m=|
tab-ctrl-p-nowild	a1 a|a2 a|a3 a|cursor=1,1|colon=|unnamed=|q=|a=|minus=|m=syncbind|
tab-ctrl-n-nowild	a1 a|a2 a|a3 a|cursor=1,1|colon=|unnamed=|q=|a=|minus=|m=syntax|
tab-ctrl-p-wild	a1 a|a2 a|a3 a|cursor=1,1|colon=|unnamed=|q=|a=|minus=|m=syncbind|
tab-ctrl-n-wild	a1 a|a2 a|a3 a|cursor=1,1|colon=|unnamed=|q=|a=|minus=|m=syntax|
tab-once	a1 a|a2 a|a3 a|cursor=1,1|colon=|unnamed=|q=|a=|minus=|m=syncbind|
tab-twice	a1 a|a2 a|a3 a|cursor=1,1|colon=|unnamed=|q=|a=|minus=|m=syntax|
hist-ctrl-p	a1 a|a2 a|a3 a|cursor=1,1|colon=set ws|unnamed=|q=|a=|minus=|m=set ws|
tab-single-ctrl-p	a1 a|a2 a|a3 a|cursor=1,1|colon=set ws|unnamed=|q=|a=|minus=|m=set ws|
tab-single-ctrl-p-wild	a1 a|a2 a|a3 a|cursor=1,1|colon=set ws|unnamed=|q=|a=|minus=|m=set ws|
```

cases3.txt（書く命令を断った後のカーソル）:

```text
n-db	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>w\":db\<Cmd>let g:m=mode()\<CR>
n-dw-mid	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>l\":dw\<Cmd>let g:m=mode()\<CR>
v-left-d	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>wv0\":d\<Cmd>let g:m=mode()\<CR>
v-right-y	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>lvll\":y\<Cmd>let g:m=mode()\<CR>
V-mid-y	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>jllV\":y\<Cmd>let g:m=mode()\<CR>
V-up-d	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>jjllVk\":d\<Cmd>let g:m=mode()\<CR>
ctrl-v-mid-d	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>jll\<C-v>jh\":d\<Cmd>let g:m=mode()\<CR>
v-x-mid	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>wvl\":x\<Cmd>let g:m=mode()\<CR>
n-yy-mid	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>jll\":yy\<Cmd>let g:m=mode()\<CR>
n-dd-mid	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>jll\":dd\<Cmd>let g:m=mode()\<CR>
n-x-mid	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>jll\":x\<Cmd>let g:m=mode()\<CR>
n-D-mid	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>jll\":D\<Cmd>let g:m=mode()\<CR>
n-dk	abc def\nghi jkl\nmno pqr\n	:s/a/A/\<CR>jjll\":dk\<Cmd>let g:m=mode()\<CR>
```

```text
n-db	Abc def|ghi jkl|mno pqr|cursor=1,1|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
n-dw-mid	Abc def|ghi jkl|mno pqr|cursor=1,2|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
v-left-d	Abc def|ghi jkl|mno pqr|cursor=1,1|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
v-right-y	Abc def|ghi jkl|mno pqr|cursor=1,2|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
V-mid-y	Abc def|ghi jkl|mno pqr|cursor=2,1|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
V-up-d	Abc def|ghi jkl|mno pqr|cursor=2,3|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
ctrl-v-mid-d	Abc def|ghi jkl|mno pqr|cursor=2,2|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
v-x-mid	Abc def|ghi jkl|mno pqr|cursor=1,5|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
n-yy-mid	Abc def|ghi jkl|mno pqr|cursor=2,3|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
n-dd-mid	Abc def|ghi jkl|mno pqr|cursor=2,1|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
n-x-mid	Abc def|ghi jkl|mno pqr|cursor=2,3|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
n-D-mid	Abc def|ghi jkl|mno pqr|cursor=2,3|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
n-dk	Abc def|ghi jkl|mno pqr|cursor=2,3|colon=s/a/A/|unnamed=|q=|a=|minus=|m=n|
```

読み取り:

- VISUAL・行単位・矩形の `":d` `":y` `":D` `":X` `":Y` `":x` は、本文・無名・`"-`・`"a` を変えずに NORMAL へ戻る（`m=n`）。`":` が空でも断る（`v-d-empty`）。`":c` `":C` と矩形の `":c` は消さずに INSERT へ入る（Nib は断る・手引きの差）。
- 断った後のカーソルはオペレータの種類と向きで違う（`n-db` は語の頭へ、`n-yy-mid` は動かず、`n-dd-mid` は行頭へ、`V-mid-y` は行頭へ）。Nib はカーソルを動かさない（試験は本文・レジスタ・モードだけを見る）。
- `Ctrl-R Ctrl-O {reg}` は `Ctrl-R Ctrl-R` と同じくもう 1 鍵待つ。`Ctrl-R Ctrl-P` は待ちを続けず、'path' で探すファイル名を入れる鍵で、見つからなければ何も入れない（打った鍵では後ろの `a` が文字として入る）。`:normal!` の中では見つからない誤りが残りの鍵を捨てる（fixture `cmdline-keys-ctrl-r-ctrl-p-not-a-name` は本文が変わらない）。
- Tab の補完で候補が 2 つ以上出た後の Ctrl-P / Ctrl-N は前・次の候補で、wildmenu の有無に依らない。候補が 1 つなら履歴（`tab-single-ctrl-p*`）。
