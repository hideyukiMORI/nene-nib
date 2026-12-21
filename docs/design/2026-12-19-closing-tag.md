# 閉じタグの自動挿入 — 採用案（#2128・2026-12-19）

HTML や XML で `<div>` と打ち終えた瞬間に `</div>` を入れ、`</` と打ったら閉じていないタグの名前を補う。
大きな形は hide が決めてある（仕様の D180・PR #2399・2026-12-19）。この文書は、まだ決まっていない所の案と
おすすめ、hide への問い、実装の段の切り方を書く。**実装はしていない。** ADR の下書きは
[ADR 0209](../adr/0209-closing-tags-are-decided-by-one-pure-function-and-recorded-as-inserted-text.md)。

---

## 1. 決まっている事（D180）

1. `>` を打った瞬間に閉じタグを入れる。`</` を打ったら、直近の閉じていないタグの名前を補う。
2. 対象は HTML・XML・PHP の HTML の部分。Markdown はオフ。
3. 入れないのは、空要素（`br` `img` `input` など）・自己終了 `/>`・直後に同じ閉じタグが既に在るとき・コメントと文字列の中。
4. 既定はオン。`features=` の名前で切れる（設定の版を上げない）。Vim の INSERT でも効かせる（使う人が打った鍵だけ。再生・`:normal!`・マクロには効かせない）。
5. 1 回目の undo で閉じタグだけ消え、打った `>` は残る。
6. 対のタグの同時の改名（#2171）は別の段。

D180 の末尾に「Vim の `.` と録画への載せ方は #2147 の決めに乗せ、採用案を書いてからもう一度確かめる」とある。
その答えの案が 4 章。

---

## 2. 使う人から見た振る舞い（おすすめの案のとき）

`|` はキャレット。

| # | 言語 | 打つ前 | 打った字 | 打った後 | 理由 |
|---|---|---|---|---|---|
| 1 | HTML | `<div|` | `>` | `<div>|</div>` | 基本 |
| 2 | HTML | `<div class="a"|` | `>` | `<div class="a">|</div>` | 属性があっても同じ |
| 3 | HTML | `<a href="x|` | `>` | `<a href="x>|` | 引用符の中の `>` は属性の値の字。入れない |
| 4 | HTML | `<br|` | `>` | `<br>|` | 空要素（HTML の決まりの 13 個） |
| 5 | HTML | `<BR|` | `>` | `<BR>|` | 空要素は大文字でも同じ |
| 6 | HTML | `<img src="a" /|` | `>` | `<img src="a" />|` | 自己終了 |
| 7 | HTML | `<div|</div>` | `>` | `<div>|</div>` | 直後に同じ閉じタグが既に在る |
| 8 | HTML | `<!-- <div| -->` | `>` | `<!-- <div>| -->` | コメントの中 |
| 9 | HTML | `<DIV|` | `>` | `<DIV>|</DIV>` | 打った綴りのまま閉じる |
| 10 | HTML | `<script|` | `>` | `<script>|</script>` | `<script>` そのものはふつうのタグ |
| 11 | HTML | `<script>` の中身で `if (a <b|` | `>` | そのまま | `<script>` `<style>` の中身は HTML でない |
| 12 | HTML | `<!DOCTYPE html|` | `>` | そのまま | `<!` はタグでない |
| 13 | HTML | `</div|` | `>` | そのまま | 閉じタグを打ち終えただけ |
| 14 | HTML | `<ul>\n  <li>a</li>\n  <|` | `/` | `</ul>|` | `</` で直近の閉じていない `ul` を補う |
| 15 | HTML | `<p><b>x<|` | `/` | `<p><b>x</b>|` | 直近は `b` |
| 16 | HTML | `<div><|>`（後ろに `>` が在る） | `/` | `<div></div|>` | 後ろの `>` を使い、名前だけ補う（VS Code と同じ） |
| 17 | HTML | `<script>` の中身の `<|` | `/` | `</script>|` | 中身の中で補えるのは `script` だけ |
| 18 | XML | `<item|` | `>` | `<item>|</item>` | |
| 19 | XML | `<a:b|` | `>` | `<a:b>|</a:b>` | 名前空間の `:` も名前の字 |
| 20 | XML | `<Foo.Bar|` | `>` | `<Foo.Bar>|</Foo.Bar>` | XML は `.` `_` も名前の字 |
| 21 | XML | `<br|` | `>` | `<br>|</br>` | XML に空要素は無い（`<br/>` と書けば 6 と同じ） |
| 22 | XML | `<?xml version="1.0"?|` | `>` | そのまま | `<?` は処理命令 |
| 23 | PHP | `?>` の後の `<div|` | `>` | `<div>|</div>` | HTML の部分 |
| 24 | PHP | `<?php if ($a <b|` | `>` | そのまま | PHP のコードの中 |
| 25 | PHP | `<?php echo "<div|` | `>` | そのまま | PHP の文字列の中 |
| 26 | Markdown | `<div|` | `>` | `<div>|` | 対象外（D180 の 2） |
| 27 | HTML | 巨大な行（16,384 字を超える行）の中 | `>` | そのまま | 場所を見分けられない（Emmet の Tab と同じ） |
| 28 | HTML | `<b|hello`（後ろに字） | `>` | `<b>|</b>hello` | 問い 3。おすすめは VS Code と同じく入れる |

undo:

| 場面 | Ctrl+Z / `u` の 1 回目 | 2 回目 |
|---|---|---|
| 通常モードで `<div>` と打った直後 | `<div>|`（閉じタグだけ消える） | 打った `<div>` が消える |
| Vim で `i<div><Esc>` の後の `u` | `<div>` | 空（問い 2） |

---

## 3. 今のコードの道（現物・`origin/main` `f64f70a5`）

- **通常モード**: 打った字は意図 `InsertText` → `EditorController::insert_text`（`src/application/EditorControllerEditing.cpp`）。
  `replace(..., EditBoundary::coalesce)` の後、言語サーバーが起きているときだけ `typed_for_language` を呼ぶ。
  IME の確定も同じ意図で来る（確定した字の列が丸ごと `utf8` に入る）。
- **Vim の INSERT**: 打った鍵は `accept(VimKeyPress)` → `typed_vim_key_with_language`（`src/application/EditorControllerCompletion.cpp`）。
  鍵を流す間だけ `typed_watch_` を立て、`deliver_vim_key` の頭の `watched_vim_key` が「出どころ typed・再生の中でない・
  INSERT・1 鍵の引数を待っていない」文字の鍵だけを覚え、流した後の `typed_vim_character` が「その字がキャレットの
  直前にそのまま入った」ときだけ `typed_for_language` を呼ぶ。`typed_watch_` を立てるのは言語サーバーが running か
  粒（`caret_sparks`）がオンのときだけ。再生（`.` `@`）・`:normal!`・IME の確定・`map` の右辺はここを通らない。
- **「開きタグの中か」の判定**: Emmet の Tab の `core::emmet_tab_claim`（`src/core/EmmetTab.cpp`）の中の
  `last_tag_head`（最後のタグの頭）と `inside_open_tag`（引用符を数えて `>` に会わずに終わるか）。#2377 の
  レビューで「属性の値の中の `>` で止まらない」形に直した物。
- **字句の場所**: `EditorController::emmet_tab_place`（`src/application/EditorControllerQuickSuggest.cpp`）が行頭から
  キャレットまでを構文の色の字句器へ 1 回通し、`core::EmmetTabPlace`（text・comment・embedded・code）を返す。
  巨大な行では字句器を通さない。
- **`<C-g>u` は engine に在る**（#2193 の段 2・fixture `insert-ctrl-g-u-*`）。`<C-g>U` は「次の鍵ごと捨てる」で、
  まだ作っていない（`src/core/VimStepInsert.cpp` の `insert_control_g_step`）。
- **録画の書き手**: engine は出どころが typed の鍵だけを録る（`vim_key_recorded_in_macro`）。自動で開いた補完の
  確定は controller が `core::vim_macro_typed` で「打った字」として足す（D110・`record_triggered_typed`）。

---

## 4. まだ決まっていない事の案

### 4.1 Vim の `.` と録画（`q`）への載せ方（#2147 の D）

今の 3 つの物の録り方:

| 物 | 録画 | `.` | 決めた所 |
|---|---|---|---|
| `map` | 打った鍵（左辺）。再生は今の表を引き直す | 右辺で入った字 | #1276・#1312 |
| 自動で開いた補完の確定 | 確定した語を「打った字」として足す | engine の補完の道で入った字 | D110・ADR 0190 の追補 |
| Emmet の `Ctrl+Y ,` | 録画中は広げない（`,` は字） | 載らない（engine の外の 1 回の置き換え） | ADR 0201 の段 2c |

閉じタグの案:

- **案 A（おすすめ）: 入った字として録る。** 閉じタグを engine の外で書き込まず、engine に**鍵の列**として流す:
  `<C-g>u` `</div>` `<C-g>U<Left>` を 6 回 `<C-g>u`。本物の Vim で打っても同じ本文・同じキャレットになる列で、
  `.` の記録にもそのまま入る。録画には D110 と同じ書き手（`vim_macro_typed`）で同じ列を足す。
  - 良い点: `.` もマクロも、打ったときと同じ本文を作る。レジスタの中身を本物の Vim で再生しても同じになる
    （oracle で測れる）。再生の中で閉じタグの判定を走らせないので、D180 の (4)「再生には効かせない」とも合う。
    後から `closetag` を切っても、録ったマクロの結果は変わらない。
  - 悪い点: engine に `<C-g>U`（左右の移動で INSERT を切らない）を作る段が要る（本物の Vim に在る鍵なので
    fixture で測れる）。レジスタの中身が長くなる（`"ap` で `</div>` と `<C-g>U<Left>` の列が見える）。
  - 流す鍵の出どころは typed にしない（`map` の右辺と同じ扱い）。typed にすると、閉じタグの中の `/` と `>` で
    もう一度判定が走る。
- **案 B: 打った鍵として録る（`map` と同じ）。** 録画には `>` だけが残り、再生と `.` でも閉じタグの判定を走らせる。
  - 良い点: レジスタが短い。engine を変えない。
  - 悪い点: D180 の (4) と逆。再生の道に判定の第 2 の入口ができる。設定を変えると同じマクロの結果が変わる。
    `.` が engine の鍵の再生（ADR 0030）なので、再生の途中に controller の書き込みを差し込む形が要る。
- **案 C: 録らない（Emmet と同じ）。** 閉じタグは engine の外の 1 回の書き込みで、`.` とマクロには載らない。
  - 良い点: いちばん小さい。
  - 悪い点: `.` で `<div>` だけが入り、打ったときと本文が違う（下の例）。マクロも同じ。録画中に止める
    （Emmet の形）と、録画中だけ閉じタグが入らず、打っている人が混乱する。

使う人の目に見える違い（`<ul>` の下の空の行で `o<li><Esc>` と打ってから `j.`）:

| 案 | 打った行 | `.` で入る行 |
|---|---|---|
| A | `<li></li>` | `<li></li>`（同じ・キャレットも `<li>` の `>` の上） |
| B | `<li></li>` | `<li></li>`（ただし設定を切った後は `<li>`） |
| C | `<li></li>` | `<li>`（閉じタグが無い） |

マクロ（`qa` `o<li>item<Esc>` `q` の後、`@a`）:

| 案 | `@a` で入る行 | レジスタ `a` の中身（記法は fixture の形） |
|---|---|---|
| A | `<li>item</li>` | `o<li><C-g>u</li><C-g>U<Left><C-g>U<Left><C-g>U<Left><C-g>U<Left><C-g>U<Left><C-g>uitem<Esc>` |
| B | `<li>item</li>`（今の設定しだい） | `o<li>item<Esc>` |
| C | `<li>item` | `o<li>item<Esc>` |

**#2147 の D への提案（3 つの物を 1 つの決まりで言う形）:** 「使う人が打った鍵は、打った鍵で録る（`map` の左辺）。
自動で入った字は、入った字で録る（補完の確定・閉じタグ）。入った字で録れない物（engine の外の 1 回の置き換え・
Emmet）は、録画中は働かせない」。閉じタグは 2 つ目に入る。Emmet を 2 つ目へ移すか（展開を鍵の列にできるか）は
#2147 の残りで扱い、この段では変えない。

### 4.2 `>` と `/` を誰が取るか（#2147 の B のうち、この 2 行だけ）

Tab と Enter の表は Emmet の採用案（`docs/design/2026-12-17-emmet-keys.md` の 2 章）に在る。同じ形で `>` と `/` の
行だけを書く。`>` と `/` は字の鍵なので、Tab と違い「誰が鍵を取るか」ではなく「字が入った**後**に何が起きるか」の
順になる。

**通常モード（`>` と `/`）:**

| 順 | 段 | 振る舞い |
|---|---|---|
| 0 | 開いている面（リンクの札・メニュー・設定の面）・入力行（`:` や検索）・IME の変換中 | 今のまま。字は本文に来ないので閉じタグも無い |
| 1 | 字を本文に入れる（`insert_text` の `replace`） | 今のまま |
| 2 | **閉じタグ（新）** | 入った字がちょうど `>` か `/` の 1 字のときだけ判定（IME で確定した `<div>` の列などは見ない） |
| 3 | 言語サーバー（`typed_for_language` の今の中身・補完の面と引数の情報） | 今のまま。ただし 2 で `</` を補ったら、その打鍵の `/` では面を開かない（HTML の言語サーバーは `/` で閉じタグの候補を出すので、補った後に古い面が出ないように） |

- 補完の面が出ている間に `>` を打った: 面は今の決まりどおり（語の字でない字で閉じる）。その後に閉じタグ。
- 穴埋め（スニペットの場所）の中で `>` を打った: 閉じタグは場所の中の書き込みとして扱い、穴埋めを続ける
  （実装の段で今の「場所の外の編集」の判定に当たらない事を試験で縛る）。
- Emmet は `>` も `/` も鍵にしない（Tab・Ctrl+E・`Ctrl+Y ,`）ので取り合わない。`<ul|` で `>` → `<ul>|</ul>` →
  `li` と打って Tab → `<ul><li></li></ul>` のように続けて使える。

**Vim の INSERT（`>` と `/`）:**

| 順 | 段 | 振る舞い |
|---|---|---|
| 1 | 自動で開いた面の確定・穴埋め・自分のスニペットの prefix・Emmet の `,` | 今のまま（どれも `>` `/` を取らない） |
| 2 | `map` の表 | 今のまま。`inoremap > …` を書いた人は `map` が勝つ（右辺の字は出どころ typed でないので閉じタグは入らない） |
| 3 | engine（字を入れる） | 今のまま |
| 4 | **閉じタグ（新）** | `typed_vim_character` の「打った字がキャレットの直前にそのまま入った」の後。鍵の列を engine へ流す（4.1 の案 A） |
| 5 | 言語サーバー | 通常モードの 3 と同じ |

IME の変換の途中は字が engine に来ないので、表に関わらない。Vim の IME の確定（`type_as_vim_keys`）は今の決まり
どおり打った鍵として数えないので、閉じタグは入らない。

**入口は 1 本のまま。** CLAUDE.md の「打った文字を言語サーバーへ渡す入口は `typed_for_language` の 1 本」に並べる。
今は呼ぶ側が「言語サーバーが起きているか」を見てから呼ぶので、その見張りを `typed_for_language` の中へ移し、
頭に閉じタグの段を置く。名前が中身と合わなくなるので、実装の段で `typed_character` などに改める（ADR 0190 の
追補の文言も同じ PR で直す）。Vim の側は `typed_watch_` を立てる条件に「閉じタグの言語でスイッチがオン」を 1 つ
足す。

### 4.3 undo の単位

- **通常モード**: 閉じタグを `replace(キャレット, "</div>", EditBoundary::separate)` の 1 回で入れ、キャレットを閉じタグの
  前へ戻す。`Edit.restore` はキャレットの位置。今の `EditHistory` では、続けて打った字は `</div>` の単位と隣り合わない
  （打つ位置が `</div>` の終わりでない）ので別の単位になる。だから Ctrl+Z の 1 回目は「最後に打った字の列」、
  `>` の直後なら閉じタグだけ。
- **Vim の INSERT**: 本物の Vim は 1 回の INSERT が 1 つの単位（ADR 0181）。案 A の鍵の列の頭と終わりの `<C-g>u` が
  単位を切る（今の engine の `<C-g>u` の道・`VimMoveTo` で controller が単位を切る）。
  - **案 U1（おすすめ）: 閉じタグの前と後ろの両方で切る。** 単位は「`<div>`」「`</div>`」「その後に打った字」の 3 つ。
    通常モードと同じ数え方。
  - 案 U2: 前だけで切る。単位は「`<div>`」「`</div>` とその後に打った字」の 2 つ。
  - 案 U3: 切らない（本物の Vim と同じ 1 単位）。D180 の (5) と合わないので、選ぶなら D180 を改める事になる。

本物の Vim（閉じタグの仕組みの無い Vim）との食い違い（Nib の本文、`|` は無し）:

| 打った鍵 | 本物の Vim | U1 | U2 |
|---|---|---|---|
| `i<div><Esc>u` | 空 | `<div>` | `<div>` |
| `i<div><Esc>uu` | 空（2 回目は何も無い） | 空 | 空 |
| `i<div>hi<Esc>u` | 空 | `<div></div>` | `<div>` |
| `i<div>hi<Esc>uu` | 空 | `<div>` | 空 |
| `i<div>hi<Esc>` の後の `.` | `<div>hi` を入れる | `<div>hi</div>` を入れる（`<C-g>u` は `.` の記録に入らず、字は全部入る・fixture `insert-ctrl-g-u-is-not-in-the-dot-record` と同じ道） | 同じ |

`.` は単位の切り方に依らず INSERT 全体を繰り返す（本物の Vim の `<C-g>u` の振る舞い・測ってある）。`<C-g>U<Left>` が
`.` の記録にどう入るかは本物の Vim のヘルプに「cursor keys を Insert mode で使っても新しい undo の塊を始めないので
`.` が期待どおりに働く」（`:help i_CTRL-G_U`）とあるが、Nib の engine での形は段 1 の fixture で測る。

### 4.4 細かい場面

- **キャレットの後ろに字が在るとき（問い 3）**: VS Code の判定（下の出典）は後ろの字を見ない。おすすめは同じく
  入れる（表の 28）。後ろの字を包みたい人は 1 回の undo で閉じタグだけ消せる。案として「後ろが行の終わり・空白・
  `<` のときだけ入れる」（Emmet の厳しい線の 2 と同じ考え）もある。
- **引用符の途中**（`<a href="x>`）: Emmet の `inside_open_tag` と同じ数え方で「引用符の中」と読み、入れない。
  Emmet と同じ判定を使うので、Emmet が「開きタグの中」と読む所と閉じタグが「まだタグの中」と読む所は必ず一致する。
- **名前の字**: HTML はタグの頭が ASCII の英字で、続く字は空白・`/`・`>` 以外（HTML の字句の決まり）。XML は頭が英字・
  `_`・`:`・0x80 以上の字で、続く字はそれに数字・`-`・`.` を足した物（ASCII の外は字の種類を細かく見ずに名前の字と
  して読む）。`<Foo.Bar>`（表の 20）・`<a:b>`（表の 19）は XML でも HTML でも名前のまま閉じる。
- **大文字小文字**: 入れる閉じタグは打った綴りのまま（表の 9）。「直後に同じ閉じタグが在るか」と空要素の表の比べは、
  HTML と PHP は ASCII の大小を畳み、XML は畳まない。
- **`<?php ?>` の中**: 字句の場所が PHP のコード（文字列とコメントを含む）なら入れない（表の 24・25）。`?>` の外の
  HTML の部分は HTML と同じ。
- **`<script>` `<style>` の中身**: `>` では入れない（表の 11）。`</` は直近の開きタグが `script` / `style` のときだけ補う
  （表の 17・中身の中に閉じていないタグは無いので、補える名前はそれ 1 つ）。
- **`</` で補う名前**: キャレットの手前の窓を、行の頭に揃えた所から前へ読み、開きタグを積んで閉じタグで降ろす。
  空要素・自己終了・コメント・引用符の中・`<script>` `<style>` の中身・PHP のコードは数えない。最後に残った名前を
  補う。窓の中で見つからなければ何もしない（推測で入れない）。HTML の「閉じタグを省ける要素」（`<li>` `<p>` の
  暗黙の閉じ）は数えず、書いた閉じタグだけで降ろす（限界に書く）。
- **巨大な行**: 字句器を通さない行なので、場所を見分けられない。入れない（Emmet の Tab と同じ・表の 27）。

### 4.5 `features=` の名前

- **`closetag`**（既定オン）の 1 つで、通常モードと Vim の INSERT の両方、`>` と `</` の両方を切り替える。
  Emmet の名前（`emmet` `emmettab` `emmetmarkdown`）と同じく、区切りの無い小文字の続き。
- 既定オンの名前は Emmet と同じく、名前の無い古い設定ファイルでは表の既定（オン）で読み、切ったときだけ
  `no_closetag` を書く。設定の面の行は編集の節の Emmet の 5 行の後ろ。`:set closetag` も同じ名前。
- 分けない理由: 補完の自動（`quicksuggest` / `quicksuggestvim`）やスニペットの Tab（`snippettab` / `snippettabvim`）は
  Vim の側の既定がオフで違うので分けた。閉じタグは D180 で両方オンなので、1 つで足りる。

---

## 5. 判定を 1 本にする形（core）

- **純関数 1 本**: `core::closing_tag_for(ClosingTagRequest) -> std::optional<ClosingTagInsert>`。入力は「打った字（`>` か
  `/`）・キャレットの手前の窓（行の頭に揃える）・窓の頭の字句の状態・キャレットの後ろの数バイト・言語の形
  （HTML か XML）」。出力は「入れる字（`</div>` か `div>` か `div`）と、入れた後にキャレットを置く位置（入れた字の
  頭か終わり）」。時刻・OS・スレッドに触れない。
- **Emmet と共用する所を外へ出す**: `EmmetTab.cpp` の `last_tag_head` と `inside_open_tag` を core の新しい
  `MarkupTagScan.hpp`（名前は実装で決めてよい）へ移し、Emmet の Tab と閉じタグの両方が呼ぶ。Emmet の試験
  （`--emmet` の `EmmetTabTests.cpp`）は 1 字も変えずに通る事を段 2 の受け入れ条件にする。
- **字句の場所も共用する**: `core::EmmetTabPlace` と `EditorController::emmet_tab_place` を、閉じタグも読む名前
  （`MarkupPlace` と `markup_place` など）に改める。呼ぶのは安い断り（字が `>` `/`・言語・スイッチ・巨大な行）の後だけ。
- **空要素の表**: HTML の決まりの 13 個（area・base・br・col・embed・hr・img・input・link・meta・source・track・wbr）を
  core の表 1 つに置く。Emmet の出力の形（`EmmetRender.cpp` の `self_closing`）が別の表を持っているなら、同じ表を読む
  形に寄せるかを段 2 の席が調べて報告する（寄せられなければ理由を ADR に書く）。

### 速さ

1 打鍵ごとに通る道なので、次の順で安い断りを先に置く。

1. 通常モード: 入った字が `>` か `/` の 1 字か（バイトの比べ 1 つ）。Vim: `watched_vim_key` で覚えた字の比べ。
   ほかの字はここで終わる（今より足すのは比べ 1 つ）。
2. スイッチ `closetag` と言語（表 3 つとの比べ）。巨大な行か（`GiantLine.hpp` の判定・行を写さない）。
3. 窓を読む: `>` はキャレットの手前の最大 4,096 バイト（Emmet の窓と同じ上限）、`</` は最大 64 KiB（`closing_tag_scan_limit`・
   定数 1 つ）。どちらも `whole_code_points` で字の途中を割らない。後ろは閉じタグの長さ ＋ 数バイトだけ。
   行の全体や文書の全体を写さない。
4. 字句の場所: 行の頭からキャレットまでを字句器へ 1 回（Emmet と同じ・行の頭の状態は構文の色のキャッシュ
   `line_lex_begin`）。

Vim の側で `typed_watch_` を HTML・XML・PHP の文書で立てるので、その文書の打鍵ごとに「打った字の覚え」が走る。
覚えるのは字 1 つとキャレットで、`typed_vim_character` の `text_range` は字が `>` か `/` のときだけ読む形に並べ替える。
打鍵のベンチ（`eng/measure-speed.py`）は設計席が統合の前に回す（席は回さない）。

---

## 6. ほかのエディタ（出どころ）

- **VS Code**（`html.autoClosingTags`）: クライアント `extensions/html-language-features/client/src/autoInsertion.ts`
  （microsoft/vscode の `main`・2026-12-19 に読んだ・commit は控えていない）。文書の変更のうち最後の 1 つが「長さ 0 の
  範囲への 1 行の字」で、その字が `>` か `/` のときだけ、100 ms 後に言語サーバーの `doTagComplete` を呼び、結果を
  `insertSnippet` で入れる。undo と redo による変更は見ない。`insertSnippet` に undo の区切りの指定は渡していない
  （Ctrl+Z の 1 回目で閉じタグだけ消えるかは、この頁からは**未確認**）。
  サーバー `vscode-html-languageservice` の `src/services/htmlCompletion.ts` の `doTagComplete`（`main`・同日）:
  `>` のときは直前の要素がまだ閉じていず、開きタグの終わり（`StartTagClose`）がちょうどキャレットで終わるときだけ
  `$0</名前>` を返す（キャレットは閉じタグの前）。空要素は断る。名前は保存された綴りのまま。`/` のときは閉じていない
  祖先まで上り、`</` がちょうどキャレットで終わるなら `名前>`（後ろが `>` なら `名前` だけ）を返す。コメントの中を
  断る明示の枝はこの関数には無い（字句の結果として断られるかは**未確認**）。空要素の表は `webCustomData` の `void` の
  印から作る（表そのものは**未確認**）。
- **JetBrains**（WebStorm / IntelliJ IDEA 2026.3 の「Smart Keys: HTML/CSS」の頁
  <https://www.jetbrains.com/help/webstorm/settings-smart-keys-html-css.html>）: 「Insert closing tag on tag completion」
  「Auto-close tag on typing '</'」「Simultaneous <tag></tag> editing」の 3 つの入り切りがある。既定の値と undo の
  振る舞いは頁に書いてなく**未確認**。
- **Neovim の nvim-ts-autotag**（<https://github.com/windwp/nvim-ts-autotag> の README と `lua/nvim-ts-autotag/internal.lua`・
  `main`）: 既定は `enable_close = true`・`enable_rename = true`・`enable_close_on_slash = false`。INSERT の `>` を
  バッファの `map` にし、`>` を入れた後に `nvim_put` で `</名前>` を入れ、`normal! F>` でキャレットを戻す
  （`<C-g>U<Left>` ではない）。`.` と undo については README にもソースにも書いてなく**未確認**。空要素の扱いは
  言語ごとの設定の側で**未確認**。
- **Vim の `i_CTRL-G_U`**（<https://vimhelp.org/insert.txt.html#i_CTRL-G_U>・Vim 9.2 の手引き）: 「同じ行の中の左右の
  移動で新しい undo の塊を始めない」「これで Insert mode で矢印を使っても `.` が期待どおりに働く」。
- **HTML の空要素**: HTML Living Standard の 13.1.2 <https://html.spec.whatwg.org/multipage/syntax.html#void-elements>
  （area・base・br・col・embed・hr・img・input・link・meta・source・track・wbr）。

---

## 7. hide への問い（4 つ）

> **決まった事（2026-12-20・hide「よい」・仕様の D181）: 4 つともおすすめどおり。** 案 A・案 U1・後ろに字が在っても入れる・`features=closetag` の 1 つ。

1. **Vim の `.` とマクロで閉じタグをどう扱うか。**
   - 決めること: `o<li><Esc>` の後の `.` や、録ったマクロの再生で、閉じタグも入るようにするか。
   - おすすめ: **入るようにする（案 A）。** 打ったときと同じ本文が `.` とマクロでも出る。代わりに、録ったマクロの中身
     （`"ap` で見える字）が長くなる。マクロを録った後で閉じタグを切っても、マクロの結果は変わらない。
2. **Vim で `u` を押したときの戻り方。**
   - 決めること: `i<div>hi<Esc>` の後の `u` の 1 回目で、`hi` だけ消すか（案 U1）、`</div>hi` をまとめて消すか（案 U2）。
   - おすすめ: **`hi` だけ消す（案 U1）。** 通常モードの Ctrl+Z と同じ数え方。本物の Vim は 1 回で全部消えるので、
     Vim に慣れた人には `u` が 1〜2 回多く要る。
3. **キャレットの後ろに字が在るときも閉じタグを入れるか。**
   - 決めること: `hello` の前で `<b>` と打ったとき、`<b></b>hello` にするか、`<b>hello` のまま何もしないか。
   - おすすめ: **入れる（VS Code と同じ）。** Emmet の Tab で「VS Code と同じを既定に」と決めた（D177）のと揃える。
     要らなければ Ctrl+Z / `u` の 1 回で閉じタグだけ消える。
4. **切り替えの名前を 1 つにするか。**
   - 決めること: `features=closetag` 1 つで通常モードと Vim の両方を切るか、Vim の側だけの名前（`closetagvim`）も足すか。
   - おすすめ: **1 つ（`closetag`）。** 両方とも既定オンなので分ける理由が無い。後で分けたくなったら名前を 1 つ足せる。

---

## 8. 段の切り方（1 段 = 1 本の PR）

| 段 | 中身 | 受け入れ条件 | 試験の見当 |
|---|---|---|---|
| **1** engine の `<C-g>U` | INSERT の `<C-g>U` の後の `<Left>` `<Right>`（同じ行の中）で INSERT を切らない。ほかの鍵は今のまま捨てる | 本物の Vim で測った fixture（`.`・`u`・回数つき INSERT・行の頭と終わりでの `<Left>`・`<C-g>U` の後の `<C-g>u`・2 回目の `<Left>` に `<C-g>U` が無い形）が全部通る。fuzz の語の表は触らない | `tests/vim/fixtures.json` に数本・oracle で生成・`nib_tests --vim` |
| **2** core の判定 | `closing_tag_for` と、Emmet と共用する読み（`MarkupTagScan`）・場所の名前の付け替え・空要素の表 | 2 章の表の 28 例（Vim の行を除く）が純関数の表の試験でそのとおり。Emmet の `--emmet` は 1 字も変えずに通る | 新しい scope（`--closing-tag` など）・`--emmet` |
| **3** 通常モード | `closetag`（`EditorFeature` に 1 値・設定の面・`:set`・`ui_text` の名前と説明の 3 列）・入口の付け替え（4.2）・`</` の補い | `<div>` で `<div>|</div>`・Ctrl+Z 1 回で閉じタグだけ・切ると 1 バイトも今と変わらない・IME で確定した `<div>` では入らない・言語サーバーの面と `/`・穴埋めの中・巨大な行・Markdown | 段 2 の scope に controller の筋・`--ui-texts`・`ctest -R nib_window`（設定の面の行） |
| **4** Vim の INSERT | `typed_watch_` の条件・鍵の列を出どころ typed でなく流す・録画に `vim_macro_typed` で足す（問い 1 の答えしだい） | `.`・`@a`・`:normal!`・`u`（問い 2 の答えしだい）・`inoremap >` が勝つ・Vim の IME の確定では入らない・録画と再生が同じ本文 | 段 2 の scope に Vim の筋・oracle と fuzz は不変（段 1 で足した fixture のほかは増やさない） |

- 段 1 は閉じタグを知らない engine の段で、先に入れても使う人に見える物は変わらない（`<C-g>U<Left>` を打った人だけ）。
- 段 3 と 4 は段 2 の後ならどちらが先でもよい。段 4 は問い 1 と 2 の答えの後。
- 打鍵のベンチは段 3 と段 4 の統合の前に設計席が回す（悪化しない事）。
- ADR 0209 は段 2 の PR で受理へ進め、段ごとに追補を書く。#2128 は段 4 の後に閉じる。対のタグの同時の改名（#2171）は別。

---

## 9. 限界（おすすめの案のとき）

- HTML の「閉じタグを省ける要素」（`<li>` `<p>` の暗黙の閉じ）は `</` の補いで数えない。`<li>a<li>b<` で `/` と打つと
  `</li>` を補う（書いた閉じタグだけで数えるため）。
- `</` の補いは手前 64 KiB の中だけを見る。ずっと上の `<body>` を閉じるときは補わない（推測で入れない）。
- テキストの中の `a <b` のような `<` の後ろの英字は、Emmet と同じくタグの頭と読む。`a <b>` と打つと `</b>` が入る
  （HTML としてもタグなので、正しい読み）。
- JSX / TSX / Vue / Svelte は対象外（D180 の 2）。足すなら別の段で、Emmet の段 2f と同じ考えで決める。
