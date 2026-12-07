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
# cases.txt の 1 行は「名前<TAB>本文（printf の形）<TAB>鍵（Vim の "..." の中の形）」。
# 出力は 1 件 1 行: 本文の行を | でつなぎ、cursor=行,桁・colon=":・unnamed=""・q="q。
VIM="${VIM_EXE:-C:/Program Files/Vim/vim91/vim.exe}"
cases="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
work="$(mktemp -d "${TMPDIR:-D:/NeNeNib/temp}/at-colon.XXXXXX")"
cd "$work" || exit 1
while IFS='	' read -r name text keys; do
  [ -z "$name" ] && continue
  case "$name" in \#*) continue;; esac
  printf "$text" > input.txt
  cat > p.vim <<VIM
set nocompatible
set backspace=indent,eol,start
call feedkeys("$keys", 'xt')
call writefile(getline(1, '\$') + ['cursor=' . line('.') . ',' . col('.'), 'colon=' . strtrans(getreg(':')), 'unnamed=' . strtrans(getreg('"')), 'q=' . strtrans(getreg('q'))], 'out.txt')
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
