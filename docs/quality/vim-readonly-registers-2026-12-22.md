# 読むだけのレジスタ `".` `"/` `"%` と `q"` の Vim 9.1 の実測（2026-12-22・#769）

`tests/unit/VimReadOnlyRegisterTests.cpp`（scope `--vim-readonly-registers`）の期待値と、ADR 0050 の 2026-12-22 の追補の元の記録。

## fixture と名指しの試験の分け方

- `".` と `"/` の貼り付け・`@.` `@/`・INSERT と `:` の行の `Ctrl-R`・VISUAL の `".p` は oracle の fixture（`readonly-register-*` の 43 件・`:normal!` で測る）。
- 次は fixture にできないので、下の script（`feedkeys(…, 'xt')` で鍵を打った形）で測って名指しの試験の表に書いた。
  - `-es` の Vim が終了コード 1 で返す形: まだ挿入していない `".p`（E29）・空の `"/p`（E35）・読むだけのレジスタへ書く命令（E354 相当のビープ）。
  - `u`: `:normal!` の中では先読みへ積んだ挿入（`".p` `Ctrl-R .`）が前の挿入と同じ undo の単位に入り、`ixy<Esc>j".pu` が両方を戻す。打った鍵の形では `".p` の分だけ戻る。
  - `"%`（oracle の名前は input.txt で固定できない）と `q"`（`:normal` の中では録画できない）。

## 測り方

- Vim 9.1（`C:/Program Files/Vim/vim91/vim.exe`・`-u NONE -i NONE -N -n --not-a-term`）。#2192 の script（docs/quality/vim-repeat-ex-2026-12-07.md）に `".` `"/` `"%` `"0` と `mode()` の書き出しを足した。
- script と cases は `D:/NeNeNib/scripts/20261222/769-readonly-registers/`（`sh measure.sh c1.txt`）。
- `:reg` を名前なしで打つ cases は書かない（Vim が `"*` の行のために OS のクリップボードを読む）。並びは名前を並べた `:reg %/.:` で測った。

```sh
#!/bin/sh
VIM="${VIM_EXE:-C:/Program Files/Vim/vim91/vim.exe}"
cases="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
work="D:/NeNeNib/temp/769/work"
mkdir -p "$work"; cd "$work" || exit 1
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
call writefile(getline(1, '\$') + ['cursor=' . line('.') . ',' . col('.'), 'mode=' . mode(), 'dot=' . strtrans(getreg('.')), 'slash=' . strtrans(getreg('/')), 'pct=' . strtrans(getreg('%')), 'colon=' . strtrans(getreg(':')), 'unnamed=' . strtrans(getreg('"')) . '/' . getregtype('"'), 'q=' . strtrans(getreg('q')), 'r0=' . strtrans(getreg('0')) . '/' . getregtype('0'), 'm=' . strtrans(g:m)], 'out.txt')
qa!
VIM
  rm -f out.txt
  "$VIM" -u NONE -i NONE -N -n --not-a-term -S p.vim input.txt >/dev/null 2>&1
  printf '%s\t' "$name"; tr '\n' '|' < out.txt; echo
done < "$cases"
```

## 結果（試験に写した行）

本文は `one two\nthree`（`three` の行が付くものは `one two\nthree\nfour`）。出力は「本文の行 | カーソル（行, バイトの桁）」。

| 名前 | 鍵 | 結果 |
|---|---|---|
| dot-u | `ixy<Esc>j".pu` | `xyone two\|three`・2,3 |
| vdot-u | `ixy<Esc>jlvl".pu` | `xyone two\|three\|four`・2,3 |
| vdot-uu | `ixy<Esc>jlvl".puu` | `one two\|three\|four`・1,1 |
| ins-ctrlr-u | `ixy<Esc>jAa<C-r>.b<Esc>u` | `xyone two\|three`・2,5 |
| dot-none | `".p` | 変わらない・1,1 |
| slash-none | `"/p` | 変わらない・1,1 |
| dot-yank | `ixy<Esc>".yy` | `xyone two\|three`・1,2・無名は空 |
| vdot-d | `ixy<Esc>v".d` | `xyone two\|three`・1,2・NORMAL |
| slash-yank | `/two<CR>"/yy` | 変わらない・1,5 |
| vslash-d | `/two<CR>v"/d` | 変わらない・1,5・NORMAL |
| q-unnamed-x | `q"xq"0p` | `nxe two\|three`・1,2・`"0` は `x` |
| q-unnamed-x-p | `q"xqp` | `noe two\|three`・1,2・無名は `o` |
| q-unnamed-at | `q"xq@"` | `ne two\|\|three`・2,1 |
| pct-at | `@%` | 変わらない・1,1 |

### レビューの後に足した行（2026-12-22・#2438 のレビュー・c6〜c9.txt）

`Esc` の本文は `a\x1bb`。Vim は `<C-r><C-r>a`（文字として入れる）で測り、Nib は `<C-r>a`（#1093 のとおり本文として入れる）で同じ形を試す。

| 名前 | 鍵 | 結果 |
|---|---|---|
| ctrl-o-typed-dot-p | `ixy<Esc>jA12<C-o>".p<Esc>` | `xyone two\|three1212`・2,9・`".` は `12` |
| ctrl-o-typed-dot-P-mid | `ixy<Esc>j0a12<C-o>".P<Esc>` | `xyone two\|t1212hree`・2,4 |
| ctrl-o-dot-p | `ixy<Esc>jA<C-o>".p<Esc>` | 変わらない（`<C-o>` が空の挿入を `".` に置く） |
| block-I-dot | `<C-v>jIab<Esc>G$".p` | `abone two\|abthree\|fourab`・3,6・`".` は `ab` |
| count-dot-then-dot | `ixy<Esc>j3".p.` | `xyone two\|thxyxyxyxyxyxyree`・2,14・`".` は `xyxyxy` |
| macro-ctrl-r-dot-undo | `ixy<Esc>qqA<C-r>.<Esc>qj@qu` | `xyone twoxy\|three`・2,5 |
| literal-esc-dot | `"ay$o<C-r><C-r>a<Esc>".p` | `a^[b\|a^[ba^[b`・2,6・`".` は `a^V^[b` |
| literal-esc-ctrl-r-dot | `"ay$o<C-r><C-r>a<Esc>o<C-r>.<Esc>` | `a^[b\|a^[b\|a^[b`・3,3 |
| reg-names | `ixy<Esc>/two<CR>:let g:m=execute('reg %/.:')<CR>` | 並びは `".` `"%` `"/`（`":` は `:let` の行なので `reg %/.:` の後に書かれる） |

## Vim と違う所（Nib の決め）

- 文字として入れた制御文字: Vim の `".` は `^V` を前置きして持つ（`a^V^[b`）。Nib の `".` は鍵の列で持ち、読む本文は字だけ（`a^[b`）。`".p` と `<C-r>.` で入る本文は Vim と同じ（ADR 0050 の追補の限界）。
- 再生の上限（D75）を超える `".p` と `<C-r>.` は流す前に断る（Vim は積む）。
- `"%` は Vim の相対の名前（`input.txt`）ではなく、`:f` と同じパスの全体（ADR 0050 の追補の 4）。
- `q"` と `q0` の後の無名: Vim は `yyq0lq`・`yyq"lq` の後の無名が `l`（無名が番号 0 を指したまま）。Nib は決定 6 のとおり無名を変えない（追補の 6・未決として設計席へ）。

| 名前 | 鍵 | Vim の結果 |
|---|---|---|
| q0-yy | `yyq0lq` | 無名 `l`・`"0` `l` |
| qq-yy | `yyq"lq` | 無名 `l`・`"0` `l` |
| q-unnamed-yank | `yiwq"jqp` | `tjhree` を貼る（無名 `j`） |
| q-unnamed-dup | `yiwjdiwq"kqp` | 無名は `diw` の `one` のまま |
