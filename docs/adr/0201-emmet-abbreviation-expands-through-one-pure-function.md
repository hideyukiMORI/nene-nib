# ADR 0201 — Emmet の省略記法は core の純関数 1 本で展開し、段 1 は鍵なしの F1 の操作で入れる

- 状態: 提案（実装席・2026-12-05。鍵・既定のオン / オフ・#2128 との順は hide が決めた・2026-12-06・D133。受理は段 1 の PR のレビューの後）
- 日付: 2026-12-05
- Issue: #2138・関係 #2128（閉じタグの自動挿入）
- 前提: ADR 0078（操作の表と追補 #1188）/ 0154（文書の言語）/ 0157（一覧から選ぶ貼り付け）/ 0175（F5 の日時の挿入）/ 0196（Vim の字下げの値）/ 0052（`Edit.restore`）
- 規則: ARC-001 / ARC-003 / ARC-007 / ARC-010、CPP-002 / CPP-005 / CPP-011 / CPP-012、CNF-016、D71 / D82
- 採用案: [docs/design/2026-12-05-emmet.md](../design/2026-12-05-emmet.md)

## 文脈

hide の願い（2026-12-05）: 「emmet とかも」。HTML を書くときに `ul>li.item*3` のような省略記法を展開したい。Nib には近い物が無い（閉じタグの自動挿入 #2128 は未着手）。上流の Emmet（`emmetio/emmet`・MIT）は VS Code に入っていて、出力の形は事実上の標準になっている。鍵（Tab で展開するか）と既定のオン / オフは hide が決めた（2026-12-06・仕様の D133・決定 8）。段 1 は鍵を付けず、F1 の一覧の操作だけで入れる。

## 決定

1. **展開は core の純関数 1 本。** 入口は `core::emmet_expanded(EmmetRequest) -> std::expected<EmmetExpansion, EmmetFailure>`。中は読む（`emmet_parsed`）→ 解く（`emmet_resolved`）→ 書く（`emmet_rendered`）の 3 段で、時刻・OS・スレッド・ロケールに触れない。失敗は閉じた enum `EmmetFailure{unreadable, too_large}`。上限は省略記法 4,096 バイト（`emmet_abbreviation_limit`）・要素 10,000（`emmet_node_limit`）・深さ 64（`emmet_depth_limit`。`>` と組 `( )` の入れ子を 1 段ずつ数える。木を再帰で歩くので呼び出しの積み上げを有界にする）・展開した本文 1 MiB（`emmet_output_limit`。書く段が書きながら数え、越えたら残りを書かずに断る。その前に、読んだ木から必ず書かれるバイト数の下限 `emmet_output_floor`（文字のうち跳び先・番号・逃がしで変わり得る字を除いた字の数 × 回数）が同じ上限を越えれば、解く段が回数を広げた写しを作る前に断る。下限なので通る列の出力は変わらない）。
2. **段 1 の記法と期待値。** 子 `>`・兄弟 `+`・上る `^`・回数 `*N`・組 `( )`・`#id`・`.class`・`[attr=value]`・`{text}`・番号 `$` `$$`・閉じる印 `/`・省いたタグ（`.a` → `div`・`ul>.a` → `li`・行内の親の下は `span`）・別名（`a` `img` `input:text` `link:css` `!` など。表は `EmmetSnippets.cpp` の 1 つで、値は上流の `snippets/html.json` の全部の行の写し・名前 202）・逃がし `\x`（上流と同じく `x` の字として読み、番号 `$` と `{ }` の数えから外す。名前は番号を置いた後、値と文字は書く段で外す）。**期待値は上流の出力**: `emmet` 2.4.11 の `expand` に打って写した物を試験（`--emmet`）に置き、出どころを試験の頭に書く。上流のコードは入れない（`third_party` の決まりの外・同じ振る舞いを自分で書いた）。
3. **出力の形は上流の HTML の書き方と同じ。** 行内の要素（上流の `inlineElements`）は同じ行に並べ、3 つ以上続けば行を分ける（`output.inlineBreak`）。`html` の子は字下げしない（`formatSkip`）。空の `body` は中に空の行を置く（`formatForce`）。値の無い真偽の属性は名前を値にする。出力の形 `EmmetSyntax` は `html`（HTML・PHP・Markdown）と `xml`（XML・空要素を `<br/>`）の 2 つ。
4. **切り出しと字下げ。** 省略記法はキャレットの左から、上流の `extract` と同じ考えで切る（使える文字と対応の取れた括弧が続く限り・`[ ]` `{ }` の中はどの文字でも・HTML のタグの終わりの `>` で止まる（タグは `<` の次が上流の `isIdent` と同じ英字・数字・`-`・`:` か `/` の物・`<2>` `<:a>` もタグ）・頭の演算子は外す）。controller は左の 4,096 バイトの窓だけを読み、窓の頭まで続く列は断る。2 行目からの各行に展開した行の字下げを付け、1 段は Vim の字下げの値（`state.vim_indent()`・`:set shiftwidth` `expandtab`。整形と同じく通常モードも同じ値で、既定は Tab 1 つ＝上流の既定 `\t` と同じ）。改行は本文の形（`TextBuffer` の `LineEnding`）。
5. **適用は 1 回の編集。** `replace(区間, 展開, EditBoundary::separate)` の 1 回で、undo 1 回で省略記法に戻る（戻り先は `replace` が書く `Edit.restore`）。キャレットは最初の跳び先（上流の番号が最も小さいタブ止まり）: 空の属性の値か空の要素の中は空の区間、仮の値（`input` の `text`・`!` の `device-width`）はその文字の区間。通常モードは仮の値を選んだ形（打てば置き換わる）、Vim の INSERT は仮の値の頭。跳び先の無い展開（`br`）は終わり。Tab で次の跳び先へ巡るのは段 2。
6. **操作 `expand_abbreviation`「Emmet の省略記法を展開」。** `EditorOperation` の末尾に 1 値・鍵なし（両方のモードの F1 の一覧）・意図 `ExpandAbbreviation`（使う人の操作・本文を書くので全面のプレビューの間は通さない）。通常モードと Vim の INSERT で展開し、Vim の INSERT では F1 の一覧から選ぶ貼り付け（ADR 0157）と同じく engine を通さない（`.` と録画には載らない）。Vim の NORMAL / VISUAL は F5（ADR 0175）と同じく展開せず 1 行知らせ、待ちの途中なら Esc の道で取り消す。選択があれば段 1 では断る（選択を包むのは段 2）。
7. **知らせは 4 つ。** 対象でない言語・展開できる省略記法が無い（読めない・大きすぎるも同じ文）・選択がある・INSERT でない。どれも本文を変えない（ARC-010）。
8. **段。** 段 1 = 決定 1〜7。段 2 = 鍵と切り替え（下の hide の答え・D133）・Tab の跳び先の巡回・選択を包む・`@-` `@N`・`a{http://…}` の href・JSX / TSX / Vue / Svelte。段 3 = CSS の省略（`m10` → `margin: 10px;`）。段 2 の鍵と切り替えは hide が決めた（2026-12-06・D133・採用案の「hide の答え」）:
   1. 通常モードの鍵は Tab と Ctrl+E を設定で選べるようにし、何も設定していない時は Tab（展開できる記法がキャレットの左にあるときだけ展開し、無ければ今までどおり Tab を入れる）。
   2. Vim の INSERT の鍵は Ctrl+Y のあと `,`（emmet-vim の既定と同じ）。Ctrl+E は補完の一覧を閉じる鍵（ADR 0190）で、本物の Vim では下の行の文字を写す鍵なので使わない。
   3. 既定は HTML・XML・PHP がオン、Markdown がオフ（Markdown でも F1 の一覧からは展開できる）。切り替えは `features=` の名前で、設定の版を上げない。
   4. Emmet を先に入れ、閉じタグの自動挿入（#2128）は `>` を打った瞬間だけに効かせる。

## 強制

- 網羅: 出力の形と失敗の enum は `switch` を通る所が無い（表と `==`）。言語 → 形は表 `emmet_languages` の 4 行。
- 契約: `nib_tests --emmet`（上流の出力 190 件・逃がし 23 件・別名の表の全部の名前 193 件と断る 9 件・字下げ / 基準の字下げ / 改行 3 件・切り出し 44 件・失敗と上限（要素・深さ・組の入れ子・長さ・本文 1 MiB の前後・下限が上流の全部の通る列で本文を越えない事と 1 MiB の境・`span*10000`）・controller の通常モード / Vim の INSERT と `u` / 窓の頭 / 断る道）。
- 文: `UiMessage` の 6 値（CNF-016）。操作の表の行（`operation_texts` `operation_bindings` `operation_readings` `runner_of`）。

## 結果

- HTML・XML・PHP・Markdown の文書で、VS Code と同じ出力の省略記法が F1 の一覧から使える。
- 限界: 鍵が無い（毎回 F1 から選ぶ）。上流の一部（`lorem`・BEM・`label` の変換・`markup.href`・値と子を持つ文字の節の差し込み）は段 2 以降。`!` の最初の跳び先は上流どおり `device-width`（`Document` ではない）。別名の表のうち値が真偽の印 `[disabled.]`（段 1 に無い記法）を使う 9 つの名前 `select:d` `select:disabled` `btn:d` `button:d` `button:disabled` `fst:d` `fset:d` `fieldset:d` `fieldset:disabled` は、黙って別のタグにせず「読めない」で断る（書いた `[x.]` も同じ）。上流は閉じていない `[` `{`（`a[b` `p{x`）を閉じた物として読むが、段 1 は読めないで断る。
- 別名の表の値は上流（MIT）の写しなので、`THIRD_PARTY_NOTICES.txt` に上流の著作権表示と MIT の全文を足した（設計席の答え・2026-12-06）。

## 追補（2026-12-17・#2321・案・段 2 の鍵の順と跳び先）

状態: **案**（調べの席の下書き・設計席の裁定と hide の答え（採用案の「hide に聞くこと」1〜3）の前）。採用案: [docs/design/2026-12-17-emmet-keys.md](../design/2026-12-17-emmet-keys.md)。D133 は聞き直さない。

1. **通常モードの Tab の順。** 補完の面（D110）→ 穴埋め（`snippet_tab_took`）→ 自分のスニペットの prefix（ADR 0205 の決定 8）→ **Emmet** → 字下げ（#2250）。Shift+Tab は Emmet を通らない。選択があれば Emmet は見ない（D144）。ADR 0200 の 2026-12-11 の追補の決定 8 の表の「Emmet の Tab は 3 の段に並ぶ」を、この順に読み替える。
2. **Tab で広げる線は純関数 1 本。** 言語とスイッチ・選択なし・キャレットの直後が行の終わりか空白か `<`・字句器の役割がコメント / 文字列 / 属性の値 / 開きタグの中 / PHP のコード / `<script>` `<style>` の中でない（語の打ち始めの面の `quick_suggest_quiet` と同じ借り方）・段 1 の切り出しで展開が成功する・省略記法の始まりが行の最初の空白でない字か `>` の直後・記号を含まないただの名前は HTML の要素の名前（新しい表 1 つ）か別名の表の名前か `-` を含む名前（XML は名前を問わず、`>` の直後のただの名前は広げない）。Ctrl+E・`Ctrl+Y ,`・F1 は明示の鍵で、この線を掛けず段 1 の切り出しのまま。
3. **スイッチは `features=` の名前 3 つ**（D91・設定の版を上げない）: `emmet`（既定オン・HTML / XML / PHP で鍵で広げる）・`emmetmarkdown`（既定オフ）・`emmettab`（既定オン・通常モードの Tab でも広げる。切ると Ctrl+E だけ）。Ctrl+E は `emmet` がオンで対象の言語ならいつも効く。F1 の操作はスイッチに関わらない。
4. **Vim の INSERT の `Ctrl+Y ,`。** 窓は面の無い INSERT でも Ctrl+Y を `control_y` として送る（engine は今までどおり何もしない・ADR 0019 の決定 3 の `<C-y>` の限界が解け、`imap <C-y>…` が効く）。打った鍵の入口で、Ctrl+Y が `map` の待ちに入らず engine に届いたときに印を 1 つ立て、次に打った `,` を `map` の表の前で取って展開する。面が見えている間の Ctrl+Y は面の確定（D110）で印を立てない。録画中・再生の中・engine が鍵を待つ間・矩形の INSERT では取らず、`,` は字として入る（録画中は 1 行で知らせる）。展開の前に INSERT の単位を切る（`interrupt_vim_insert`）。engine・oracle・fixture は変えない。
5. **跳び先は穴埋めに載せる。** `emmet_expanded` は本文と跳び先の列（`LspSnippetStop` と同じ形・上流の番号の順・最後の場所は VS Code の `addFinalTabStop` と同じ規則で、仮の値を持たない最大の番号の跳び先。本文の終わりには足さない。`p` `ul>li` は跳び先が 1 つなので穴埋めを始めず、中の Tab は字下げのまま）を返し、controller は段 1 の `replace` の後に `begin_snippet` を呼ぶ（`insert_placed_snippet` は字下げが 2 重になるので通さない）。跳び先が `lsp_snippet_stop_limit` を越える・`snippets` がオフ・録画中なら段 1 と同じく最初の跳び先に置くだけ。
6. **段。** 2a 跳び先 → 2b 通常モードの鍵とスイッチ → 2c Vim の `Ctrl+Y ,` → 2d 選択を包む（F1 の操作・名前の変更と同じ入力行）→ 2e `@-` `@N` と `href` → 2f JSX / TSX / Vue / Svelte。段 3（CSS）は別の Issue。

hide の答え（2026-12-18・D177）: Tab の線と、補完の面が出ている間の Tab は VS Code と同じを既定にし、上の決定の厳しい線と「記号を含む記法は Emmet が先」は `features=` の名前で選べる形にする（どちらも既定オフ）。JSX / TSX は既定オフ、Vue / Svelte は既定オン。
