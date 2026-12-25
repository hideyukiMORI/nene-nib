# Emmet の段 2 — 鍵・切り替え・跳び先・包む（#2321・2026-12-17・段 2b で 2026-12-18 に追記）

段 1（#2138・ADR 0201）は、F1 の一覧の「Emmet の省略記法を展開」からだけ広げられる形で入った。段 2 では、
毎回 F1 を開かなくても広げられるようにする。鍵と既定は hide が決めてある（D133）:

- 通常モードは Tab と Ctrl+E を設定で選べ、何も設定していなければ Tab。展開できる記法がキャレットの左に
  在るときだけ広げ、無ければ今までどおりの Tab。
- Vim の INSERT は Ctrl+Y の後に `,`。
- 既定は HTML・XML・PHP がオン、Markdown がオフ（F1 の一覧からはいつでも広げられる）。切り替えは
  `features=` の名前で、設定の版を上げない。

この文書は、その決めを今のコードのどこにどう載せるかの下調べと案である。実装はしていない。

---

## 1. 今の Tab と Enter の道（コードの現物・`chore/2318-integration-59` ＋ #2328）

### 通常モードの Tab

上から順に見て、最初に取った所で止まる。

| 順 | 何が取るか | 場所 |
|---|---|---|
| 0 | 開いている面（リンクの札・右クリックのメニュー・設定の面）が先に受ける | `EditorWindow::take_face_key`（`src/ui/win32/EditorWindowKeys.cpp:212`） |
| 1 | **補完の面**（ゴーストもここ）。面が見えていて、確定で本文が変わるときだけ確定。変わらない（打った語と同じ綴り）なら面を閉じて Tab を先へ流す | `EditorWindow::take_completion_key`（`src/ui/win32/EditorWindowCompletion.cpp:42`）→ `commit_completion` → `EditorController::completion_commits`（`src/application/EditorControllerCompletion.cpp:710`） |
| 2 | 入力行（`:` や検索）が開いていれば補完の鍵 | `EditorWindow::press_key`（`EditorWindowKeys.cpp:441`）→ `press_command_key` |
| 3 | 窓は Tab / Shift+Tab を意図 `ShiftIndent` にして送る | `EditorWindow::press_plain_key`（`EditorWindowKeys.cpp:866`・`case VK_TAB`） |
| 4 | **スニペットの穴埋め**（次の場所へ・Shift+Tab は前へ） | `EditorController::accept(const ShiftIndent &)`（`src/application/EditorControllerIndent.cpp:91`）→ `snippet_tab_took`（`src/application/EditorControllerSnippet.cpp:186`） |
| 5 | **自分で登録したスニペットの prefix ＋ Tab**（Tab だけ・選択なし・面なし） | 同じ入口 → `snippet_prefix_took`（`src/application/EditorControllerUserSnippet.cpp:318`） |
| 6 | IME の変換中と格子表示は Tab の 1 文字 | `keeps_plain_indent_keys`（`EditorControllerIndent.cpp:81`） |
| 7 | **字下げ**: 選択なし・1 行の中の選択は Tab の字（空白で字下げなら次の段まで空白・空白だけの行は 1 段に直す）。2 行以上の選択・行全体の選択・Shift+Tab は行を動かす | `types_tab` → `type_indent_tab`（`EditorControllerIndent.cpp:120`）／`shift_selected_lines`（同 `:161`） |

通常モードには `map` が無い（`key_map_mode` が通常モードでは値を返さない・`EditorControllerVim.cpp:626` の `typed_vim_key`）。

### 通常モードの Enter

1. 補完の面: `take_completion_key` の `VK_RETURN`。自動で開いてまだ選んでいない面と、確定で本文が変わらない面は確定せず、面を閉じて Enter を流す（`completion_commits`）。
2. `press_plain_key` の `VK_RETURN` → 意図 `NewLine` → `EditorController::accept(const NewLine &)`（`src/application/EditorControllerEditing.cpp:750`・自動の字下げ）。

Emmet は Enter を使わない（D133）。この道は段 2 で変えない。

### Vim の INSERT の Tab

| 順 | 何が取るか | 場所 |
|---|---|---|
| 0 | 窓: Shift+Tab で面が開いていれば先に面を閉じる。穴埋めの途中の Shift+Tab だけ `ShiftIndent` を送る。ほかは Tab の字の鍵 `VimKeyPress` | `EditorWindow::press_vim_key`（`EditorWindowKeys.cpp:817`）→ `press_vim_tab`（同 `:852`） |
| 1 | 入力行が開いていれば捨てる | `EditorController::accept(const VimKeyPress &)`（`src/application/EditorControllerVim.cpp:602`） |
| 2 | 言語サーバーが起きている・粒・穴埋め・自分のスニペットのどれかが在るときだけ、次の 3〜5 を通る（無ければ 6 へ直行） | 同じ関数の `if` |
| 3 | **自動で開いた補完の面の確定**（Tab と Enter・`map` より先・D110） | `typed_vim_key_with_language`（`src/application/EditorControllerCompletion.cpp:1340`）→ `triggered_confirm_took`（同 `:1068`）／`auto_vim_completion_took` |
| 4 | **穴埋め**（Tab で次の場所・Esc で終わり） | `snippet_vim_key_took`（`EditorControllerSnippet.cpp:209`） |
| 5 | **自分のスニペットの prefix ＋ Tab**（録画中・`map` の待ち・engine の補完の中・矩形の INSERT では取らない） | `vim_snippet_prefix_took`（`EditorControllerUserSnippet.cpp:339`） |
| 6 | **`map` の表** | `typed_vim_key`（`EditorControllerVim.cpp:626`） |
| 7 | engine（Tab の字・`expandtab` `softtabstop` `smarttab`） | `deliver_vim_key`（同 `:871`）→ `step_vim`（同 `:947`） |

### Vim の INSERT の Enter

3（面の確定・選んでいれば）→ 穴埋めのまだ触っていない場所の既定の字を消す（`snippet_field_cleared_before`・`deliver_vim_key` の頭）→ `map` → engine。

### 判定は 1 か所に寄っているか

**寄っていない。** 順そのものは ADR 0200 の 2026-12-11 の追補の決定 8 の表と ADR 0205 の決定 8 に書いてあり、コードもその順どおりだが、判定は 4 か所に散っている。

- 窓（ui）: 面の確定（`take_completion_key`）と Vim の Shift+Tab の扱い（`press_vim_tab`）。
- controller の通常モードの入口: `accept(ShiftIndent)` の `if` の並び。
- controller の Vim の入口: `accept(VimKeyPress)` の「通るかどうか」の `||` の並び（言語サーバー・粒・穴埋め・自分のスニペット）と、`typed_vim_key_with_language` の並び。
- 各段の「取らない条件」（録画中・`map` の待ち・IME・選択）は段ごとの関数の頭に別々に書いてある。

#2147 の B（「いまの状態 → この鍵は誰の物か」を core の純関数 1 本にする）はまだ無い。段 2 では Emmet を 1 行足すが、#2147 の表を先に作るかどうかは 7 章の段取りで扱う。

### 今のコードで見つけた食い違い（Emmet に関わる物）

1. **Vim の INSERT の Ctrl+Y は、今は何もしない。** 依頼書の前提の「上の行の字を写す」は Nib には無い。
   - 窓は INSERT で補完の面が見えているときだけ Ctrl+Y を `control_y` として送る（`vim_completion_key`・`src/ui/win32/VimSpecialKeys.hpp`）。面が無ければ `press_control_key` まで落ちて何も送らない（ADR 0019 の決定 3 の「INSERT の `<C-e>` `<C-y>` は入れない」のまま）。
   - engine も、補完が閉じていれば `control_y` を何もしない鍵として扱う（`src/core/VimStepInsert.cpp:1199` のコメント）。
   - そのため `imap <C-y>…` は書けても今は効かない（ADR 0019 の限界）。`Ctrl+Y ,` を入れると、窓が面の無いときも Ctrl+Y を送るようになり、この限界の一部が解ける（5 章）。
2. **ADR 0200 の決定 8 の表は「Emmet の Tab は 3. それ以外（字下げ）の段に並ぶ」と書いているが、その後 ADR 0205 で prefix ＋ Tab が字下げの前に入った。** Emmet と prefix の前後はどこにも決まっていない（2 章で決める）。
3. **段 1 の展開は最初の跳び先だけを持つ。** `EmmetExpansion` は `jump_begin` `jump_end` の 1 組だけで、2 つ目からの跳び先を捨てている（`src/core/EmmetOutput.hpp`）。巡回には core から跳び先の列を返す必要がある（6 章）。
4. **JSX / TSX は言語の値が無い。** `.jsx` `.tsx` は `Language::javascript` `typescript` で、見分けは `core::lsp_language_id`（`javascriptreact` `typescriptreact`）だけ。Vue と Svelte は `Language` に値がある。
5. **言語サーバーの補完の面が出ている HTML で、Tab が先に面へ行く。** `ul>li` と打つと、`li` で語の打ち始めの面（`quicksuggest`）が開き、いちばん上が `link` なら Tab は `ul>link` を入れて Emmet まで届かない。言語サーバーが既定オフ（D60）なので今は表に出ていないが、HTML の言語サーバーを使う人には起きる（8 章の問い 2）。

---

## 2. 優先の表の案

### 通常モードの Tab（Shift+Tab は Emmet を通らない）

| 順 | 段 | 取る条件 | 変わる所 |
|---|---|---|---|
| 1 | 補完の面（ゴースト） | 今のまま（確定で本文が変わるとき）。**`features=emmetfirst` を入れたときだけ、キャレットの左が「記号を含む省略記法」（`> + ^ * ( ) . # [ ] { } $ @ !` のどれかを含む）で Emmet の Tab が取れるなら、面は Tab を取らない**（問い 2・D177 の (2) で既定はオフ＝面が先・段 2b で追記） | `completion_commits(tab)` に 1 条件 |
| 2 | 穴埋め | 今のまま | なし |
| 3 | 自分のスニペットの prefix | 今のまま | なし |
| 4 | **Emmet（新）** | 下の「Tab で広げる条件」を全部満たす | `accept(ShiftIndent)` の 3 の後ろに 1 段 |
| 5 | 字下げ | 今のまま | なし |

並びの理由:

- **面が先（D110）。** 面は使う人が見ている物で、Tab で入る字がゴーストで見えている。見えている物を Tab が裏切らない。例外は問い 2 の 1 つだけで、それも `emmetfirst` を入れたときだけ（D177 の (2)・段 2b で追記）。
- **穴埋めが Emmet より先。** Emmet の展開そのものが穴埋めを始める（6 章）。`ul>li*3` を広げて 1 つ目の `<li>` に `a` と打った後の Tab は「次の `<li>` へ」で、`a` を `<a href="">` に化けさせてはいけない。
- **自分のスニペットが Emmet より先。** 使う人が自分で登録した語は、使う人の意図がはっきりしている。同じ語（例 `div`）を両方が取れるなら登録した方を出す。
- **字下げが最後。** Emmet が取らなければ今までどおり（D133 の「無ければ今までどおり Tab」）。

場面ごとに埋めると:

| 場面 | Tab の結果 |
|---|---|
| 補完の面が開いている（ゴーストも出ている） | 面の確定（今のまま）。`emmetfirst` を入れたときだけ、記号を含む省略記法が左に在れば Emmet（問い 2・D177 の (2)） |
| 面が開いていて、確定しても本文が変わらない（同じ綴り） | 面を閉じて先へ → Emmet の条件を満たせば広げる、満たさなければ字下げ |
| スニペットの穴を巡っている途中 | 次の場所（Emmet は見ない） |
| 選択がある（1 行の中の選択も） | 字下げ（D144）。Emmet は見ない。包むのは別の操作（7 章の 2d） |
| 行頭から空白だけ（キャレットの左に字が無い） | 字下げ（省略記法が無い） |
| `map` がある | 通常モードに `map` は無い。表に関わらない |
| IME の変換中・格子表示・入力行 | 今のまま（Emmet は見ない） |
| スイッチ `emmettab` がオフ（Ctrl+E を選んだ） | 字下げ。Emmet は Ctrl+E で |

### 通常モードの Ctrl+E（Ctrl+Shift+E はエクスプローラーのまま）

今、修飾が Ctrl だけの Ctrl+E は通常モードで何もしない（`operation_bindings` に行が無い・`press_control_key` の `switch` にも無い）。Emmet の対象の言語でスイッチ `emmet` がオンなら、Ctrl+E は「明示の展開」とし、F1 の操作と同じ道（段 1 の `accept(ExpandAbbreviation)`）を通る。Tab と違って下の厳しい線を掛けず、広げられなければ段 1 と同じ 1 行の知らせ。補完の面が開いていれば、修飾つきの鍵なので面は受けず、controller が意図の前に面を閉じる（今の決まり）。

### Vim の INSERT（Tab は Emmet に使わない・D133）

| 順 | 段 | 変わる所 |
|---|---|---|
| 1 | 自動で開いた面の確定（Tab・Enter・面が見えている間の Ctrl+Y は面の確定） | なし |
| 2 | 穴埋め（Tab・Esc） | なし |
| 3 | 自分のスニペットの prefix ＋ Tab | なし |
| 4 | **Emmet の `,`（新）**: 直前に打った鍵が「面の無いときの Ctrl+Y」で、それが engine に届いていた（`map` の待ちに入らなかった）なら、`,` を engine へ渡さず展開する | `typed_vim_key_with_language` の 3 の後ろ・`map` の前に 1 段 |
| 5 | `map` の表 | なし |
| 6 | engine | なし |

- `map` との前後: `imap <C-y>…` を書いた人は、Ctrl+Y が `map` の待ちに入るので engine に届かず、Emmet の印は立たない（使う人の `map` が勝つ）。`,` で始まる `imap` を書いた人も、直前が Ctrl+Y のときだけ Emmet が先（本物の Vim の emmet-vim も `<C-y>,` という 1 本の `imap` で、`,` だけの `imap` より長い左辺が先に当たるのと同じ結果）。
- 面が見えている間の Ctrl+Y は補完の確定（D110・今のまま）で、Emmet の印は立てない。

### Tab で広げる条件（通常モード・Tab だけ）

Ctrl+E・`Ctrl+Y ,`・F1 は「使う人が広げると言った」鍵なので段 1 の切り出しのまま。Tab だけは「字下げのつもりの Tab」を化けさせないために、次を全部満たすときだけ広げる（純関数 1 本・`core::emmet_tab_claims` などの名前・入力は行頭からキャレットまでの字・言語・字句器の状態・キャレットの直後の 1 字）。

1. 文書の言語がスイッチで Emmet の鍵の対象（`emmet` がオンで HTML・XML・PHP、`emmetmarkdown` もオンなら Markdown）。`emmettab` がオン。選択が無い。
2. キャレットの直後が行の終わり・空白・`<` のどれか（語の途中で Tab を押したときは広げない）。
3. 字句器の役割で、コメント・文字列・属性の値・開きタグの中（`<div clas|`）・PHP のコード（`<?php` から `?>` まで）・`<script>` `<style>` の中ではない。読み方は、コメント・`<script>` `<style>`・PHP のコードは行頭からキャレットまでを字句器へ 1 回通した状態（`EditorControllerQuickSuggest.cpp` の `emmet_tab_place`）、属性の値と開きタグの中は遡る字の最後のタグの頭からの読み（`core::emmet_tab_claim`・2026-12-18 のレビュー #2377 で語の打ち始めの面の `quick_suggest_quiet` の借り方から変えた）。この 3 は既定（VS Code）の線でも同じ。
4. 段 1 の切り出し（`emmet_abbreviation_start`）で省略記法が取れて、展開が成功する。
5. 省略記法の始まりが**その行の最初の空白でない字**か、**`>` の直後**（タグの終わりの直後）。文章の途中の語（`Use a|`）は広げない。
6. 省略記法が記号を含まない「ただの名前」（英字・数字・`-`・`:` だけ）のときは、さらに:
   - HTML・PHP・Markdown では、HTML の要素の名前（新しい表 1 つ・HTML Living Standard の要素の名前）か Emmet の別名の表（`EmmetSnippets.cpp` の 202 の名前・`a` `btn` `link:css` など）か、`-` を含む名前（カスタム要素）のときだけ。`hello` `foo` は広げない。
   - XML では名前を問わない（XML は自分でタグを決めるので）。ただし `>` の直後のただの名前は広げない（`<name>value|` の文字を化けさせない）。
7. 省略記法が記号で**終わる**形（`. # > + ^ * @ ( [ {` のどれか・名前の無いクラスや id・続きの無い演算子）は広げない。句点の付いた語（`<p>Thanks.|`・行に `Note.|` だけ）を化けさせない（2026-12-18 のレビュー #2377 の 2 で足した）。

### 誤爆の線引き（例）

**2026-12-18 に書き直した（#2366・D177）。** 既定の欄は VS Code（`emmet.triggerExpansionOnTab` を `true`
にした形）のソースを読んで埋めた。読んだのは microsoft/vscode の commit `66c071268b3393fa6cf8b093c3ec88d342594911`
の `extensions/emmet/src/abbreviationActions.ts`（`expandEmmetAbbreviation`・`isValidLocationForEmmetAbbreviation`）
と `extensions/emmet/src/util.ts`（`getFlatNode`・PHP を HTML に写す `MAPPED_MODES`）と `src/vs/workbench/contrib/emmet/browser/actions/expandAbbreviation.ts`
（Tab の鍵の条件）、microsoft/vscode-emmet-helper の commit `d0bd6dd63dc4b9da2816d892a24f3277d78e75da` の `src/emmetHelper.ts`
（`isAbbreviationValid`・`extractAbbreviation`）。実機では確かめていない。「厳しい線」の欄は設計席が
2026-12-17 に書いた「Nib の Tab」の欄で、`features=emmetstrict` をオンにした形として残す。どの行も試験
`nib_tests --emmet` の `EmmetTabTests.cpp`（表 `table_cases`）が既定と厳しい線の 2 通りで見る。

VS Code の Tab が字下げに戻す条件（ソースの順）:

1. 選択が 1 つで空のとき、キャレットが行頭（桁 0）か、直前の 1 字が空白か Tab。
2. 文書の言語が Emmet の対象でない（Markdown は `emmet.excludeLanguages` の既定に入っている）。
3. 選択がある。
4. 省略記法が切り出せない（HTML では `<(\w+)$` を先に見て `<div|` を `<` から置き換える）、`isAbbreviationValid`
   が偽（英字か `! ( [ # . {` か `,` で始まり、英字か `.` か `,` を含む・`!` だけの列・括弧は `{}` の文の中か組の前後に
   演算子があるとき・`{%` `{#` `{{` は断る）。
5. `isValidLocationForEmmetAbbreviation` が偽: `<script>`（型が JavaScript）の中、対の取れた要素の開きタグの中、
   省略記法の手前を最大 500 字遡って最初に当たる `<`（`\<`・`<?`・`< ` を除く）の後に空白があった（タグの中）。
   `>`（`=>` を除く）に当たるか、どちらにも当たらなければ広げる。
6. 展開できない。

Nib には VS Code の HTML の木（`@emmetio/html-matcher`）が無いので、5 の木の部分は構文の色の字句器で寄せた
（`EditorController::emmet_tab_place`）: `<!-- -->` の中と `<script>` `<style>` の中身と XML の CDATA は Tab。
木の「キャレットが開きタグの終わりと閉じタグの始まりの間に在るか」は、遡る字（窓の手前の最大 500 バイト・行を
またぐ）の最後のタグの頭（`<` の後ろに英字か `/`）から引用符を数えて読み、引用符の外の `>` に会わずに終われば
開きタグの中として Tab にする（`core::emmet_tab_claim`）。属性の値の中の `>`（`<div v-if="n > 0" class="foo|`）で
遡りが止まって広げることはない（2026-12-18 のレビュー #2377 の 1 で直した。前の版のこの段落の「親の開きタグの
終わりは `>` なので結果は同じ」は、属性の値の中の `>` を見落としていた）。PHP の `<?php` から `?>` までのコード
（コメントと文字列を含む）と `<?` の直後は、既定でも Tab にする（VS Code の振る舞いをソースで決められない所は
広げない側・レビューの 6）。巨大な行（ADR 0139 のしきい値を超える行）は場所を見分けられないので Tab では広げ
ない（F1 と Ctrl+E は広げる・レビューの 5）。

| # | 言語 | キャレットの左（`\|` がキャレット） | 既定（VS Code と同じ） | 厳しい線（`emmetstrict`） | 理由 |
|---|---|---|---|---|---|
| 1 | HTML | `div\|`（行にこれだけ） | 広げる `<div></div>` | 広げる | 行頭・要素の名前 |
| 2 | HTML | `    ul>li*3\|` | 広げる | 広げる | 記号を含む |
| 3 | HTML | `.box\|`（行頭） | 広げる | 広げる | 記号を含む |
| 4 | HTML | `<li>a\|` | 広げる `<li><a href=""></a>` | 広げる | `>` の直後・別名 |
| 5 | HTML | `<p>Use a\|` | 広げる `<p>Use <a href=""></a>` | Tab | 既定: 遡ると `>` に当たる。厳しい線: 文章の途中 |
| 6 | HTML | `Hello world\|` | 広げる `Hello <world></world>` | Tab | 既定: `<` も `>` も無い。厳しい線: 文章の途中・名前でない |
| 7 | HTML | `hello\|`（行にこれだけ） | 広げる `<hello></hello>` | Tab | 厳しい線: 要素の名前でも別名でもない |
| 8 | HTML | `my-card\|`（行頭） | 広げる `<my-card></my-card>` | 広げる | `-` を含む（カスタム要素） |
| 9 | HTML | `see foo.bar\|` | 広げる `see <foo class="bar"></foo>` | Tab | 厳しい線: 文章の途中 |
| 10 | HTML | `div \|`（後ろに空白を打った） | Tab | Tab | 直前が空白（VS Code の条件 1） |
| 11 | HTML | `<div clas\|` | Tab | Tab | 開きタグの中（遡ると空白の後に `<`） |
| 12 | HTML | `<a href="ul\|` | Tab | Tab | 属性の値（遡ると空白の後に `<`） |
| 13 | HTML | `<!-- ul>li\|` | Tab | Tab | コメントの中。VS Code もコメントの `<!--` の後の空白で Tab（ソースで確かめた） |
| 14 | HTML | `    \|`（空白だけ） | 字下げ | 字下げ | 直前が空白 |
| 15 | HTML | `p` を選択して Tab | 字下げ（D144） | 字下げ | 選択がある（VS Code の条件 3） |
| 16 | HTML | `di\|v`（語の途中） | 広げる `<di></di>v` | Tab | VS Code は後ろを見ない（`lookAhead: false`）。厳しい線: 直後が語の字 |
| 17 | PHP | `<?php if ($a) { echo\|` | Tab | Tab | PHP のコードの中。VS Code は PHP を HTML として遡るだけで広げるが、Nib は広げない側に置く（下の「VS Code と違う所」） |
| 18 | PHP | `<?php header\|` | Tab | Tab | 同上 |
| 19 | PHP | `?>` の後の行の `ul>li\|` | 広げる | 広げる | HTML の部分 |
| 20 | XML | `item\|`（行頭） | 広げる `<item></item>` | 広げる | XML は名前を問わない |
| 21 | XML | `<name>value\|` | 広げる `<name><value></value>` | Tab | 厳しい線: `>` の直後のただの名前 |
| 22 | XML | `<list>entry*2\|` | 広げる | 広げる | 記号を含む |
| 23 | Markdown（既定） | `div\|` | 字下げ | 字下げ | `emmetmarkdown` がオフ（VS Code も既定で対象外） |
| 24 | Markdown（オン） | `- item\|` | 広げる `- <item></item>` | Tab | 既定: VS Code で Markdown を HTML に写した形。厳しい線: 行の最初の字が `-` |
| 25 | JSX（`emmetjsx` オン） | `const x = foo\|` | 広げる `const x = <foo></foo>`（D184・VS Code と同じ・案 A） | Tab | 既定: 遡って `<` にも `>` にも当たらなければ広げる（VS Code のソースの線）。厳しい線: 行の頭でも `>` の直後でもない |
| 26 | JSX（`emmetjsx` オン） | `return <ul>li*3\|` | 広げる | 広げる | 遡るとタグの終わりの `>` に当たる・記号を含む |

表の外で試験に入れた行: `<div|` は既定・厳しい線とも `<div></div>`（`<` から置き換える・F1 と Ctrl+E は
今までどおり `<` を残す）、`<script>` の次の行・`<!--` の次の行・XML の CDATA の中は Tab、`(foo)` と `123`
は Tab（`isAbbreviationValid`）、`<p>{{ title|` と `a => b|` は既定で広げて厳しい線で Tab、テキストの文書は
Tab、`<div>` の中の字下げした行の `p` は両方で広げる。2026-12-18 のレビュー（#2377）で足した行: 属性の値の中に
`>` が在る開きタグ（`<div v-if="n > 0" class="foo|`・`<button x-show="count > 0" @click="open|`・
`<a title="x>y" href="foo|`）と行をまたぐ開きタグの中は両方で Tab、`<div title="a>b">ul|` は両方で広げる、
句点で終わる文（`<p>Thanks.|`・`<p>end.|`・行に `Note.|` だけ）は既定で広げて厳しい線で Tab（厳しい線は記法が
`. # > + ^ * @ ( [ {` で終わる形を広げない）、PHP の `<?php|`・行をまたぐコードの `else|`・`// ul>li|` と
`<!--note|` は両方で Tab。

VS Code と違う所（Nib に同じ木が無い・機能が無いための差）:

- `<style>` の中身と HTML の `style="…"` の中: VS Code は CSS の省略記法として広げる。Nib は CSS の Emmet（段 3）
  が無いので Tab。
- `<script type="text/html">` など、VS Code が HTML として広げる型の `<script>` の中: Nib は型を見ずに Tab。
- Markdown のコードの区画とコメント: VS Code は Markdown を HTML に写したときに見分けない。Nib は字句器の
  状態がコメントか行をまたぐ区画なら Tab。
- 遡りの上限: VS Code は UTF-16 の 500 字、Nib は 500 バイト。
- 対の取れない開きタグの中（`<div class="a"` の後で改行した次の行など）: VS Code は木から外れる場合があり、
  Nib は遡った字だけで決める。
- 省略記法の後ろのフィルタ（`ul>li|c`）は Nib の段 1 に無い。
- 開きタグの中: VS Code は HTML の木で決める。Nib は最後のタグの頭から引用符を数えて読む（上の段落）。木と
  違うのは、テキストの中の `a <b` のような `<` の後ろの英字もタグの頭と読む所（Nib は Tab）。
- PHP のコードの中（`<?php` から `?>` まで・コメントと文字列も）と `<?` の直後: VS Code は PHP を HTML として
  遡るだけで広げる（`else|` → `<else></else>`・`<?php|` → `<?<php></php>`）。Nib は既定でも Tab（ソースで
  振る舞いを確かめられない所は広げない側の約束・#2377 のレビュー 6）。`?>` の外の HTML の部分は VS Code と同じ。
- `<!--note|`（`<!--` の直後に空白なしで打った語）: Nib はコメントの中なので Tab。
- `emmetmarkdown` をオンにした Markdown の既定: `# Title|` `Some text here|` のような文の語も VS Code と同じく
  広げる。厳しくしたい人は `emmetstrict` をオンにする。
- 巨大な行: Nib は Tab で広げない（F1 と Ctrl+E は広げる）。
- JSX・TSX（段 2f・#2446・D184 で VS Code と同じ線＝案 A）: VS Code（上と同じ commit の
  `abbreviationActions.ts`・`util.ts` の `getEmmetMode`）は JSX の文書にも HTML の木と同じ遡りを掛け、
  `<` にも `>` にも当たらなければ広げる（`const x = foo|` → `<foo></foo>`・`console.log|` →
  `<console className="log"></console>`）。jsx だけの区別は `isAbbreviationValid` の頭に `{` を許さない
  1 つ（`jsxAbbreviationStartRegex`）。実機では確かめていない。Nib も同じ線（D184・
  html と同じ遡りの 1 本・25 行も 26 行も広げる）。コードの中で字下げのままにしたい人は `emmetstrict`。
  文字列の中や TypeScript の型引数の `>` の後ろ（`Array<string> = foo|`）も広げる。試験の表は
  `EmmetJsxTests.cpp` の `jsx_tab_cases`。
- Vue・Svelte（段 2f）: VS Code は拡張機能（Volar など）しだいで、ソースで決められない。Nib は HTML の形で、
  `<script>` `<style>` の中の Tab だけを断る（字句器が無いので、区画のタグを行ごとに上へ探す・
  `core::markup_section_mark`）。
- `isAbbreviationValid` は原文（vscode-emmet-helper の commit `d0bd6dd6`・`src/emmetHelper.ts` の 491〜531 行）と
  1 行ずつ突き合わせた: 空・`!` だけの列・括弧の 4 つの正規表現・`/^{%|{#|{{/`・頭の字（英字 `, ! ( [ # . {`）・
  含む字（英字 `,` `.`）のどれも同じで、違いは無い（2026-12-18）。

広げてしまった時は、どの場合も Ctrl+Z の 1 回で元の字に戻る（段 1 の決定 5）。広がらなかった時は、Ctrl+E
（Tab を選んでいても使える・上の「Ctrl+E」）か F1 で広げられる。

出典（2026-12-17 に読んだ）:

- VS Code の文書「Emmet in Visual Studio Code」: <https://code.visualstudio.com/docs/languages/emmet>（`emmet.triggerExpansionOnTab` は「Tab で広げる」を足す設定で、省略記法でない所では Tab を字下げに使える、と書いてある。PHP は HTML を継ぐ言語として Emmet が効く）。
- VS Code の Emmet の拡張のソース `extensions/emmet/src/abbreviationActions.ts`: <https://github.com/microsoft/vscode/blob/main/extensions/emmet/src/abbreviationActions.ts>（Tab に戻す条件は「選択がある」「行の頭」「キャレットの直前が空白か Tab」「広げられない」。HTML の中では開きタグの中なら広げない。要素の名前の表で絞る処理は無い）。
- `vscode-emmet-helper` の `isAbbreviationValid`: <https://github.com/microsoft/vscode-emmet-helper/blob/main/src/emmetHelper.ts>（HTML は英字か `! ( [ # . {` で始まり英字か `.` を含めば有効。要素の名前の表 `commonlyUsedTags` は補完の候補の雑音を除くためだけに使う）。
- JetBrains（WebStorm）の「Emmet」: <https://www.jetbrains.com/help/webstorm/using-zen-coding-support.html> と設定の頁 <https://www.jetbrains.com/help/webstorm/settings-emmet.html>（既定の鍵は Tab で、Tab・Enter・Space から選べる。言語ごと（HTML / CSS / JSX）に入り切りがある。HTML の次の編集点は Alt+Shift+]。要素の名前だけに絞る設定は文書に無い。実機の振る舞いは確かめていない）。
- emmet-vim の README: <https://github.com/mattn/emmet-vim>（既定は `<C-y>,`・先頭の鍵は `g:user_emmet_leader_key` で変えられる）。

---

## 3. 設定（`features=` の名前）

`settings.v8` の鍵の集合は閉じているので、足すのは `features=` の名前だけ（D91・ADR 0170 の 2026-11-18 の追補 1 の形・`EditorFeature` に 1 値・`feature_costs` に 1 行・設定の面の行・`UiMessage` の名前と説明の 3 列）。

| 名前 | 既定 | 意味 |
|---|---|---|
| `emmet` | オン | HTML・XML・PHP で鍵（通常モードの Tab か Ctrl+E・Vim の INSERT の `Ctrl+Y ,`）で広げる。切ると鍵では広げない（F1 の操作は残る） |
| `emmetmarkdown` | オフ | Markdown でも鍵で広げる（`emmet` もオンのとき） |
| `emmettab` | オン | 通常モードで Tab でも広げる。切ると通常モードの鍵は Ctrl+E だけ（D133 の (1) の「Tab と Ctrl+E を選ぶ」） |
| `emmetstrict` | オフ | Tab で広げる場面を §2 の「厳しい線」にする（D177 の (1)・#2366） |
| `emmetfirst` | オフ | 補完の一覧が出ている間、記号を含む省略記法の後の Tab を Emmet へ回す（D177 の (2)・#2366） |
| `emmetjsx` | オフ | `.jsx` `.tsx` でも鍵で広げる（出力は上流の jsx の形・D177 の (3)・段 2f・#2446） |
| `emmetvue` | オン | `.vue` でも鍵で広げる（HTML の形・Tab は `<script>` `<style>` の外だけ・D177 の (3)・段 2f） |
| `emmetsvelte` | オン | `.svelte` でも鍵で広げる（同上） |

- D133 の「Tab と Ctrl+E を選ぶ」は `emmettab` 1 つで持つ。Ctrl+E は `emmet` がオンならいつも効く（今は何もしない鍵で、ほかの意味と取り合わない）。Tab を選んでいる人も、Tab の厳しい線で広がらなかった所を Ctrl+E で広げられる。名前の形は `snippettab` と揃えた。
- Ctrl+E の使われ方（2026-12-17 の現物）: 通常モードの修飾が Ctrl だけの Ctrl+E は何もしない。Ctrl+Shift+E はエクスプローラー（両方のモード・`operation_bindings`）。Vim の NORMAL / VISUAL の Ctrl+E は画面を 1 行送る（`vim_control_key`）。Vim の INSERT の Ctrl+E は補完の面が見えている間だけ面を閉じる鍵。通常モードの Ctrl+E だけを使うので、どれとも取り合わない。
- Ctrl+E を `operation_bindings` の行にするかは実装で決めてよい。行にすると F1 の一覧に鍵が見えるが、表の行はスイッチで変えられないので、スイッチと言語を見る入口を controller に 1 か所置く（行にしないなら `press_control_key` に 1 つ、`ui` の `case` を足すことになり CLAUDE.md の「`press_control_key` に表の操作の `case` を足さない」に当たるので、行にするのがよい）。
- JSX / TSX / Vue / Svelte のスイッチは段 2f で足した（問い 3・#2446）: `emmetjsx` `emmetvue` `emmetsvelte`
  は `emmetmarkdown` と同じく「`emmet` もオンのとき、その言語でも鍵で広げる」の形で、`EditorFeature` の最後
  （`close_tag` の後ろ）・設定の面は `emmetfirst` の後ろ。
- 段 2b（#2366）で入れた形: 5 つとも `EditorFeature` の最後（`show_command` の後ろ）・`feature_costs` は `listed`・
  設定の面は編集の節の `snippettabvim` の後ろ・`:set emmet` などの真偽の option も同じ名前。Ctrl+E は
  `operation_bindings` の通常モードの行で、窓は鍵から流したか一覧から流したかだけを意図
  `ExpandAbbreviation{AbbreviationAsk}` に添え、言語とスイッチは controller の `accept(ExpandAbbreviation)` が見る。

---

## 4. 既定（D133 のまま）

- 鍵で広げる: HTML・XML・PHP はオン、Markdown はオフ。
- F1 の一覧の「Emmet の省略記法を展開」はスイッチに関わらずいつも使える（段 1 のまま）。

---

## 5. Vim の INSERT の `Ctrl+Y ,`

### 待ちの持ち方

- 窓: INSERT で面が見えていないときも、修飾が Ctrl だけの Ctrl+Y を `control_y` として送る（`vim_completion_key` に 1 行・純関数なので試験は ui の単体で書ける）。engine は今までどおり何もしない。
- controller: 打った鍵の入口で、`control_y` が `map` の待ちに入らず engine に届き、そのとき面が無かったら、真偽 1 つ（`emmet_leader_`）を立てる。次に打った鍵が何であれ、その鍵を読んだ後で倒す。
- `,` が届いたときに印が立っていて、INSERT のまま・入力行なし・IME なし・engine が鍵を待っていない（`vim_waits_for_key`）・矩形の INSERT でない・再生の中でない・スイッチと言語が当たるなら、`,` を engine に渡さず展開する。当たらなければ `,` は今までどおり字として入る。
- タイマーは要らない。Ctrl+Y は面が無いときは何もしない鍵なので、待っている間に見える物は変わらない（本物の Vim の `imap <C-y>,` は `timeoutlen` を待つが、Nib は Ctrl+Y を先に engine に流すので待たない）。
- 入口の「通るかどうか」の `||` に「`emmet` がオンで対象の言語」を 1 つ足す（ADR 0205 の決定 8 と同じ形）。使っていない人の鍵の道は変えない。

### `.` と録画

- **録画中は広げない**（ADR 0200 の決定 7・ADR 0205 の `vim_snippet_prefix_took` と同じ）。`,` は字として入り、1 行で「録画中は Emmet を広げない」と知らせる（文は `UiMessage` に 1 値）。録った鍵 `<C-y>,` を再生すると同じく `,` が入るので、録画と再生が食い違わない。
- 展開は engine の外の 1 回の置き換え（段 1 と同じ `replace`）で、その前に INSERT の単位を切る（穴埋めの場所の移動と同じ `interrupt_vim_insert`）。`.` は展開の後に打った字だけを繰り返す（段 1 の「`.` には載らない」のまま・限界に書く）。Ctrl+Y は engine に届いて何もしないので、`.` の中に入っても本文は変わらない。
- `u` は展開を 1 回で戻す（`replace` が書く `Edit.restore`）。

### oracle の fixture への影響

- engine は変えないので、fixture も oracle も変わらない。INSERT の `<C-y>` を面の外で打つ fixture は今 1 本も無い（`insert-complete-*` の 6 本は全部 `<C-n>` の後）。
- 本物の Vim の `i_CTRL-Y`（上の行の字を写す）を入れるなら、そのときは Emmet の印の立て方（「Ctrl+Y が何もしなかったとき」）を見直す。その場合も `,` で上の行の字が 1 字入った後になるので、emmet-vim と同じく「`<C-y>,` は 1 本の `map`」の形（Ctrl+Y を engine に流さず待つ）に変える。今の段では入れない。
- 限界: 窓が Ctrl+Y を送るようになるので、`imap <C-y>…` が効くようになる（ADR 0019 の決定 3 の限界の `<C-y>` の分が解ける）。ADR 0019 に追補を 1 行書く。

---

## 6. 展開の後の跳び先

段 1 の展開と、スニペットの穴埋め（ADR 0200 の 2026-12-11 の追補・#2258・D168）の仕組みにそのまま載る。

- core: `emmet_expanded` が、本文と一緒に**跳び先の列**（上流の番号の順・同じ番号は先に書いた物・字の中のバイトの範囲）を返す。形は `core::LspSnippetStop` の列と同じにする（最後の場所は VS Code（vscode-emmet-helper の `addFinalTabStop`）と同じ規則: 仮の値を持たない最大の番号の跳び先をそのまま最後の場所にし、本文の終わりには足さない）。`jump_begin` `jump_end` はこの列の最初の 1 つと同じになるので、段 1 の試験はそのまま通る。
- controller: 段 1 の `replace` の後に `begin_snippet(range.begin, stops)` を呼ぶ。`insert_placed_snippet` は通さない（Emmet は字下げと改行をもう書いているので、`lsp_snippet_placed` を通すと 2 重に字下げされる）。
- 跳び先が 64 を越える（`lsp_snippet_stop_limit`・`li*100` など）か、スイッチ `snippets` がオフか、Vim のマクロの録画中なら、穴埋めを作らず段 1 と同じく最初の跳び先に置くだけ。
- Tab の順は 2 章の表のとおり「穴埋めが Emmet より先」なので、広げた後の Tab は次の跳び先へ行く。最後の場所（`ul>li*3` なら 3 つ目の `li` の中）に着くと穴埋めが終わり、次の Tab はまた Emmet か字下げに戻る。
- 通常モードは既定の字（`input` の `text` など）を選んだ形、Vim の INSERT は既定の字の頭（穴埋めの決まりのまま・段 1 の決定 5 と同じ）。

---

## 7. 段取り（1 段 = 1 本の PR）

| 段 | 中身 | 受け入れ条件 | 試験の見当 |
|---|---|---|---|
| **2a** 跳び先 | core が跳び先の列を返す。F1 の展開が穴埋めを始め、Tab / Shift+Tab で巡る | F1 で `ul>li*3` を広げて Tab で 3 つの `<li>` と最後へ巡る。64 を越える・`snippets` オフ・録画中は段 1 のまま | `nib_tests --emmet`（上流の 190 件の跳び先の列を上流の出力の `${N}` の位置から写す）・`--completion-face`（`SnippetStopsTests` に Emmet の筋） |
| **2b** 通常モードの鍵 | `emmet` `emmetmarkdown` `emmettab` の 3 つ・Tab の段（2 章）と厳しい線の純関数・HTML の要素の名前の表・Ctrl+E・面の例外（問い 2 の答え次第） | 2 章の表の 26 例がそのとおり。スイッチを切ると Tab は 1 バイトも今と変わらない | `--emmet` に線の表の試験・`--completion-face` に面 → 穴埋め → prefix → Emmet → 字下げの順・`--ui-texts`・`ctest -R nib_window`（Ctrl+E の行） |
| **2c** Vim の `Ctrl+Y ,` | 窓が面の無い INSERT でも Ctrl+Y を送る・印 1 つ・録画中の知らせ・ADR 0019 の追補 | `<C-y>,` で広がる・`imap <C-y>x` が勝つ・`inoremap ,, …` の `,` は直前が Ctrl+Y のときだけ Emmet・録画と再生で `,` が入る・`u` の 1 回で戻る | `--emmet` の controller の筋・ui の純関数 `vim_completion_key` の表・oracle と fuzz は不変 |
| **2d** 選択を包む | F1 の操作「Emmet で包む」: 選択の上で省略記法を 1 行の入力行で聞き（名前の変更と同じ入力行・ADR 0194 の決定 7）、Enter で包む。`ul>li*` は行ごと。Vim は VISUAL から（NORMAL / INSERT では知らせ） | `ul>li*` で 3 行が 3 つの `<li>`・`div` で 1 つに包む・undo 1 回 | `--emmet`（上流の `wrap` の出力を期待値に・#2473 で入れた・複数行の行内の要素の改行と包む区間は VS Code に合わせた・矩形と空の選択は知らせて断る・ADR 0201 の 2026-12-25 の追補） |
| **2e** 記法の残り | `@-` `@N` `@-N`（番号の向きと始まり・#2426 で `@^` も）。`href` の自動（上流の `markup.href`）は、上流 2.4.11 を実測すると `{}` の文字は見ず包む文字（wrap）だけを見るので、**段 2d へ移した**（2026-12-22・ADR 0201 の段 2e の追補の 5） | 上流 2.4.11 の出力と同じ | `--emmet` の表に上流の出力を足す |
| **2f** JSX / TSX / Vue / Svelte | 出力の形 `jsx`（`className` `htmlFor`・`<br />`・`{}` の扱い）・Vue と Svelte は HTML の形でテンプレートの部分だけ・スイッチ（問い 3） | 上流の `jsx` の出力と同じ・JSX の Tab は VS Code と同じ所で広げる（D184・コードの中も広げ、`emmetstrict` なら行頭と `>` の直後だけ）・Vue と Svelte の `<script>` `<style>` の中と Svelte の `{式}` の Tab は化けない | `--emmet` と線の表の JSX の行（#2446 で入れた・JSX の Tab の線は D184 で VS Code と同じ・`<br />` は VS Code の xhtml の設定に合わせた・ADR 0201 の 2026-12-23 の追補） |

- 2a を先にするのは、鍵で広げた後に Tab が次の跳び先へ行かないと、`<li>` の中で Tab が字になって使いにくいから。2a は鍵を足さない（F1 の道だけ）ので、取り合いの表に触れない。
- #2147 の B（鍵の行き先の純関数 1 本）は 2b の前に入れられれば 2b はそこへ 1 行足すだけになる。間に合わなければ 2b は今の形（`accept(ShiftIndent)` の並び）に 1 段足し、#2147 で畳む。どちらでも順は 2 章の表のまま。
- CSS の省略（段 3）は別の Issue。

---

## 8. hide に聞くこと

**答え（2026-12-18・D177）: 1 と 2 は VS Code と同じを既定にし、設定でもう片方を選べるようにする。3 はおすすめどおり（Vue・Svelte オン、JSX・TSX オフ）。** §2 の表と「Tab で広げる条件」は、設定でオンにする厳しい形の仕様として残す。既定の形は段 2b の席が VS Code の `isValidLocationForEmmetAbbreviation` に合わせて表を書き直す。設定は `features=` の名前 2 つ（案: `emmetstrict`・`emmetfirst`、どちらも既定オフ）を §3 に足す。下はそのときの問い。

1. **Tab で広げる線を VS Code より厳しくするか。**
   - 決めること: 文章の途中の語（`<p>Use a` の `a`）や、HTML のタグの名前でない語（`hello`）の後の Tab を、広げずにふつうの Tab にするか。
   - VS Code は両方とも広げる（`<a href="">` や `<hello></hello>` になる）。
   - 厳しくすると: 字下げのつもりの Tab がほとんど化けない。代わりに文の途中で広げたい時は Ctrl+E か F1 を使う。
   - **おすすめ: 厳しくする**（2 章の線。行の頭か `>` の直後で、タグの名前か記号を含む記法のときだけ）。
2. **HTML の言語サーバーの補完の一覧が出ているときの Tab。**
   - 決めること: `ul>li` と打って一覧に `link` が出ているときの Tab を、一覧の確定（`ul>link`）にするか、Emmet の展開にするか。
   - **おすすめ: 記号（`>` `.` `*` など）を含む記法が左にあるときだけ Emmet を先にする。** ただの語（`li` だけ）なら今までどおり一覧が先（D110 の「一覧の Tab は確定」を、この 1 つの場合だけ改める）。
3. **JSX / TSX / Vue / Svelte で鍵の展開を既定でオンにするか。**
   - VS Code は JSX を既定でオンにしている。ただ、JSX / TSX はふつうの JavaScript のコードが大半で、Tab が化ける所が増える。
   - **おすすめ: Vue と Svelte はオン（テンプレートの部分だけ・HTML と同じ線）、JSX / TSX はオフ（`emmetjsx` で入れる）。**
