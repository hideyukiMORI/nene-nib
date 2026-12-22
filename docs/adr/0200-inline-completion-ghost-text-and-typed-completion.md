# ADR 0200 — ゴーストテキストは補完の面の「Tab で入る候補」の残りを行末に重ねて描き、名前の打ち始めで開く面は `typed_for_language` の 1 本に足す

- 状態: 提案（設計の下ごしらえの席・2026-12-05。順・範囲・切り替えは hide が決めた・D131・2026-12-06・[採用案](../design/2026-12-05-inline-completion.md) の §8。設計席が D131 に合わせて決定 8・9 を直した。ゴーストの既定は 2026-12-06 に速さを測ってオンに決めた・決定 8）
- 日付: 2026-12-05
- Issue: #2137
- 前提: ADR 0169（INSERT の補完の面）/ 0190 とその追補（言語サーバーの補完・#1851 / #1962 / #1971 / #2024）/ 0014（IME の差し込み）/ 0114 と 0148 の追補（`BodyTextLayouts`）/ 0140（格子・巨大な行）/ 0170 の 2026-11-18 の追補 1（`features=` の名前）/ 0193（本文の飾り・決定 14）
- 規則: FR-021 / FR-024、D60 / D67 / D70 / D82 / D91 / D104 / D109 / D110 / D111 / D129、ARC-001 / ARC-007 / ARC-011 / ARC-012、CPP-002 / CPP-005、CNF-016、QLT-014

## 文脈

hide の願い（2026-12-05）は「IntelliSense、インライン補完、ゴーストテキストを実装したい」。今の補完は Ctrl+Space（Ctrl+I）・Vim の INSERT の Ctrl-n / Ctrl-p で手で開く面と、言語サーバーの `triggerCharacters` を打ったときに自動で開く面（D109）で、本文の中に候補を薄く見せる物は無い。自動の面では、Tab は「選んでいなければ先頭の候補で確定」と決まっている（D110）。

ゴーストの出どころは 3 つ考えた: (a) 面の候補の残り、(b) LSP 3.18 の `textDocument/inlineCompletion`、(c) 開いている文書の語。(b) を話すのは主に AI のサーバー（GitHub Copilot の language server は標準の外のサインインの手順を持つ）で、いまの「言語ごとにサーバーは 1 本」（ADR 0160 決定 10）の下では言語のサーバーと両立しない。(c) は言語サーバーがオフの打鍵の道に処理を足す（D60・D67）。調べの詳細は採用案の候補の §4。

## 決定（D131 に合わせた形）

1. **ゴーストの出どころは面の候補の 1 つだけ（案 a）。** 面（`CompletionSession`）が開いていて行があるとき、「いま Tab で確定したら入る候補」を引く口を application に 1 本だけ置く（`completion_tab_choice` などの名前・Tab の確定と同じ判定を共用し、別の選び方を書かない・ARC-001）。選んでいない自動の面は先頭、選んだ面（`stepped`）と手で開いた通常モードの面はその行。ゴーストの字は、その候補の入る字（`insert`）が語の頭（`origin`）からキャレットまでの打った字で**始まる**ときの残りで、始まらない（大小の違い・`textEdit` が打った所の前を置き換える）なら出さない。候補が複数行なら最初の行だけ。Vim の engine の補完の中（手で開いた Ctrl-n の面・Ctrl-n で engine へ移った面）は選ぶたびに本文へ入るので出さない。
2. **frame の値。** 出すゴーストは `EditorFrame` の 1 つの欄（`std::optional<GhostText>`・文書の位置と字・どの枠か）で、ui は読むだけ（ARC-011）。本文・履歴・保存・録画・`.`・レジスタ・undo に触れない。
3. **描画は行末に別の字組みを重ねる（R1）。** キャレットが行の終わり（後ろが改行だけか本文の終わり）のときだけ、その行をいつもどおり描いた後に、キャレットの x からゴーストの字組みを 1 つ描く。本文の字組み（`BodyTextLayouts` の entry）・保持した字形・構文の色・飾り（ADR 0193）・選択・検索・位置の解決は変えない。ゴーストの字組みは `BodyTextLayouts` の保持に入れない（現在 / 直前の frame の枠を食わない）。欄の右端で切り、折り返さない。格子表示と巨大な行の窓では出さない（ADR 0140）。split では操作中の枠だけ。行の途中で出す形（表示文字列に差し込む R2・IME の `ComposedLine` を一般にする）は後の段（決定 9）。
4. **色はトークンを足さない。** `core::Palette` の `muted`（導出のテーマでは本文と背景の中間・`ThemeDerivation.hpp`）。書式（斜体など）は付けない。ui/win32 に色のリテラルを書かない。
5. **鍵は増やさない。** ゴーストは「Tab で入る字」を見せるだけで、受け入れも断りも今の面の鍵のまま（Tab・Enter・クリック・Esc・打ち続ける・↑↓・Ctrl-y / Ctrl-e・D110 / D111）。→ と End はゴーストを入れない（Windows の標準のキャレットの動き・D82、Vim の `<Right>` `<End>` のまま）。`map` より確定が先の決まり（ADR 0190 の 2026-11-24 の追補 決定 4）も変えない。
6. **IME。** 変換が始まると面が閉じる今の決まり（`ComposeText`）のままなので、ゴーストと IME の差し込みは同時に出ない。
7. **名前の打ち始めで開く面（段 2）は `typed_for_language`（#2419 で `typed_character` に改名）の 1 本に足す。** 言語サーバーが running の文書で、語の字を打って語の頭から 1 字目（閾値は core の定数 1 つ）になったとき、`open_triggered_completion` と並べて「語で開く」照合を 1 本足す（入口を増やさない・CLAUDE.md §2 の「打った文字を言語サーバーへ渡す入口」）。要求は語ごとに 1 通（`triggerKind=Invoked`）で、以後は今の手元の絞り（ADR 0190 決定 1）。面の状態は自動の面と同じ（`triggered`・選ばずに出す・D110 の鍵）。コメントと文字列の中（字句器の役割）では開かない。Vim の INSERT は別のスイッチ（決定 8）で、使う人が打った鍵だけ（`watched_vim_key` の条件のまま・再生・`:normal!`・IME の確定では開かない）。
8. **スイッチは `features=` の名前（設定の版を上げない）。** `settings.v7` は 1.3.0 で閉じる（D129）が、`features=` の名前は足せる（D91）。`EditorFeature` に値を足し、`feature_costs` に行を足す（ADR 0170 の 2026-11-18 の追補 1 の形）。名前は `ghosttext`（段 1）、`quicksuggest`（段 2・通常モード）、`quicksuggestvim`（段 2・Vim の INSERT）（D131 の (6)）。`ghosttext` は既定オフで作り、任意のベンチ（決定 10）で速さを測ってから既定を決める（D131 の (2)・変える所は `src/core/FeatureCosts.hpp` の 1 行）。**2026-12-06: 既定はオン**（設計席が測った `completion-ghost-single-key` と `completion-face-single-key` の差は 0.012〜0.020 ms で、同じ条件の 2 巡の揺れ 0.007〜0.015 ms と同じ大きさ。hide の決め）。切るときは `:set noghosttext`・設定の面のスイッチ・`features=no_ghosttext`（ADR 0170 の追補 1 の既定オンの書き方）。段 2 の 2 つは通常モードと Vim の INSERT を別々に選べる（D131 の (3)）。最初の値の案は通常モードがオン・Vim の INSERT がオフで、段 2 の PR で hide に確かめる。
9. **段。**
   - **段 1（G1）ゴースト**: 決定 1〜6・8 の `ghosttext`。受け入れの筋: 通常モードの手で開いた面と自動の面、Vim の INSERT の自動の面（選ばず・↓ で選んだ後）でゴーストの字が Tab で入る字と一致すること（性質の試験: 面の状態の列で「ゴーストの字 ＝ Tab の確定で増える字」）、Vim の engine の補完の中と格子・巨大な行・行の途中で出ないこと、録画・`.`・undo の中身が変わらないこと、言語サーバーがオフで面が閉じている打鍵の道が変わらないこと。
   - **段 2（I1）名前の打ち始めで開く**: 決定 7・8 の `quicksuggest` `quicksuggestvim`。受け入れの筋: 要求は語の頭で 1 通（同じ語の続きの打鍵で 0 通）・コメントと文字列で 0 通・再生と `:normal!` と IME の確定で 0 通・スイッチがオフで 0 通・言語サーバーがオフで port に触れない。
   - **段 3（I2）面の中身**: 物ごとに `features=` のスイッチで選べるようにする（D131 の (4)）。`completionItem/resolve` と説明の欄、`additionalTextEdits`（自動の import・確定の 1 編集に合わせて 1 undo 単位）、commit characters、スニペットの跳び先（`${1:x}` を Tab で巡る・D131 の (4) が D70 のうち言語サーバーの補完の跳び先だけを改めた）。それぞれ `text_document_capabilities` に自分の能力を足す（実装した物だけを名乗る・#1961）。スイッチの名前と既定、跳び先の Tab と面の Tab（D110）の取り合いは、段 3 の ADR の追補で決める。
   - **段 R2（任意）行の途中のゴースト**: hide が段 1 を試した後に決める。IME の差し込み行と共用にするなら、差し込み行でも飾り・選択・検索の当たりを描く形へ広げる（ADR 0193 決定 14 の改め）。
   - **段 4（保留）`textDocument/inlineCompletion`**: この ADR では入れない。将来は扱う（D131 の (5)）。そのときは、言語ごとに 2 本目のサーバーの設計と、標準の外の手順（Copilot の `signIn` など）の扱いを別の ADR で決める。
10. **速さ。** 面が閉じている間は何も足さない（言語サーバーがオフの 8 本・D60・QLT-014 は不変）。面が出ている間の 1 打鍵に小さな字組み 1 つ。任意のベンチ `completion-ghost-single-key`（替え玉のサーバーで面を出した 1 打鍵）を足し、PR に A/B を書く。段 2 は `lsp-single-key` と同じ条件で語の頭の打鍵を測る（オンの基準と混ぜる・D60）。
11. **試験。** application: `nib_tests --completion-face` に段 1 の性質の試験とゴーストの欄の有無（決定 1・3）。ui: `nib_window_tests --completion` にゴーストの画素を 1 つ（行末・`muted`・右端で切る）。Vim の oracle と fuzz は変えない（ゴーストは本文に触れない・oracle は面を測らない）。

## 強制

- ゴーストの字と Tab の確定の一致・出さない条件: **planned**（段 1 の `--completion-face`）。
- 録画・`.`・undo の不変: **planned**（段 1 の `--completion-face`）。
- オフの 8 本の不変: **active**（QLT-014・PR のゲート）。
- 段 2 の要求の数: **active**（`nib_tests --completion-face` の `QuickSuggestTests.cpp`・2026-12-11 の追補）。
- 段 3 の自動の import（追加の編集の検査・1 つの undo の単位・スイッチ）: **active**（`nib_tests --completion-face` と `--lsp-answers` の `AdditionalEditsTests.cpp`・2026-12-11 の追補 #2266）。

## 結果

得られるもの: 一覧を開いた所で、Tab を押す前に何が入るかが本文の中に見える。名前を打ち始めて開く面（段 2）と組むと VS Code に近い手触りになり、その怖さ（Tab が候補を入れる）をゴーストが和らげる。新しい要求・鍵・色のトークン・設定の版を足さない。
失うもの・残る穴: 段 1 は行の途中でゴーストが出ない。複数行の候補は最初の行だけ。AI の行の続きの提案は無い（段 4 は保留・将来は扱う）。スニペットの跳び先は段 3 まで無い。

## 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| (b) `textDocument/inlineCompletion` を段 1 に | 話すのは主に AI のサーバーで、言語のサーバーと同じ言語で両立させるには 2 本目のサーバーの設計が要る。Copilot は標準の外のサインインを持つ |
| (c) 開いている文書の語でゴースト | 言語サーバーがオフの打鍵の道に処理を足す（D60・D67）。Ctrl-n と Ctrl+Space の面で足りる |
| 表示文字列に差し込む（R2）を段 1 に | 今の IME の差し込み行は飾り・選択・検索を描かず、ゴーストは長く出るのでキャレットの行が点滅して見える。区間をずらす仕事が段 1 より大きい |
| ゴーストの色のトークンを足す | 全テーマに値を決める仕事が出る。`muted` は全テーマで本文と背景の間にある |
| → / End でゴーストを入れる | 通常モードは Windows の標準のキャレットの動き（D82）、Vim は Vim の鍵のまま。案 a は 1 語なので一語ずつ受け入れる鍵も要らない |

## 追補（2026-12-11・#2257・段 2 の実装で決めた細部）

D168（1.4.0 に入れる）を受けて決定 7・8 を実装した。設計席の依頼書（2026-12-11）の答えのまま、次の細部を決めた。

1. **入口は `typed_for_language`（#2419 で `typed_character` に改名し、`awake` の見張りは入口の中へ移した）の 1 本のまま。** 言語サーバーが running の枝の中で、打つ前に面が無く（手で開いた面・trigger の面・待っている面のどれも無い）、`open_triggered_completion` が開かなかったときだけ、`open_word_start_completion` が照合する（trigger が勝つ・面が出ている間は出さない）。言語サーバーがオフの道には 1 命令も足していない（`insert_text` の `awake` と Vim の `typed_watch_` の後ろ・ADR 0190 の決定 10）。
2. **語の頭と閾値は core の 1 か所。** `core::quick_suggest_threshold`（値 1・Vim の 1 文字の数）と `core::quick_suggest_reached`（`QuickSuggest.hpp`）。語の字の決め方は補完の接頭辞の `completion_prefix_start` の 1 本で、2 本目の判定を書かない。読むのはキャレットの手前の 64 バイト（`quick_suggest_window`）だけで、語の頭が窓の外なら閾値より長い語と読む。語の 1 字目が ASCII の数字なら開かない。打った字が語の中に収まらない（複数の字の IME の確定・日時の差し込みのような語の字でない字を含む入力）ときも開かない。
3. **コメントと文字列は字句器の役割で。** 判定は構文の色の表と同じ `lex_line` の区間で、役割は括弧の色分けが中を数えない役割（`bracket_skipped_role`・文字列とコメント）の 1 本を共用し、閉じていない引用符も中と読む（C++・C#・CSS・Go・JavaScript・JSON・Lua・Python・TOML の字句器は閉じていない文字列を行末まで `error` で塗るので、打っている途中の文字列は `string` ではなく `error`。`error` を出すのはこの形と、Rust の引用符 1 字だけ・`core::quick_suggest_quiet`）。行頭の状態は操作中の枠の構文の覚え（`SyntaxStateCache`・見えている最初の行の行頭）の**写し**から `syntax_begin` で続け、覚えそのものは書き換えない（frame の遡りの始まりを動かさない）。打つ行は見えているので歩くのは見えている行の数まで、覚えが使えなければ字句器の遡りの行数（`syntax_backfill_lines`）までで、文書の頭から歩き直さない。この歩きは語の頭の 1 打鍵（スイッチがオン・面が無い・語の頭に届いた）だけで走り、語の続きの打鍵では走らない。字句器の無い言語・`:syntax off`（`walked_language` が plain）・巨大な行は「中ではない」と読み、開く（色の表に区間が無いのと同じ・限界）。
4. **面の形は自動の面と同じ。** `start_completion` の 1 か所に開き方 `CompletionOpening`（`by_hand` `trigger` `word_start`）を渡し、`word_start` は要求の `triggerKind` が Invoked（`triggerCharacter` なし）で、面の状態は `triggered` を立てた自動の面（選ばずに出す・Tab は先頭・Enter は選んだときだけ・行のクリック・↑↓・D110 / D111）。録画・`.`・undo は ADR 0190 の 2026-11-24 の追補の決定 5 のまま（確定した語を打った本文として積む）。ゴーストは段 1 のまま付く。#2250 の字下げの Tab より面の確定が先の順は変えていない（窓の `completion_commits` の後ろ）。
5. **答えの扱い。** 届く前の字は届いた答えを今の語で絞る（要求は 1 通のまま・`isIncomplete` のときだけ ADR 0190 の決定 1 の出し直し）。語が終わった（語の字でない字・キャレットの後退）ら面を閉じ、要求を取り消して届いた答えを捨てる（今の `completion_holds` のまま）。0 件なら出さない（今の自動の面のまま）。**打った語と同じ綴りの候補 1 つだけ**になったら面を閉じる（`spelled_out`・`word_start` の面だけ。`isIncomplete` の出し直しの答えを待つ間に、手元の絞りが同じ綴りの 1 つだけになったら、面は隠し（描かない・Tab / Enter / ↑↓ は面が無いときと同じ・`shows`）、出し直しの要求は生かす。答えが届いて同じ綴りの 1 つだけなら閉じ、ほかの候補（`size` に対する `size_t` など）があれば出す（閉じて取り消すと、同じ語の続きでは頼み直さないので長い候補を失う・設計席の裁定）。同じ綴りかは面の状態 `spelled` に置き、開く所と意図の出口だけが決める（鍵と描画の問いは置いた値を読むだけで確保しない）。Vim の INSERT で Ctrl-n により engine の補完へ移った面（`by_hand`）は隠さない（Ctrl-p と ↑↓ は面の鍵のまま・2 回目の独立レビューの m1）。今の trigger の面には同じ規則が無かったので、trigger の面の振る舞いは変えていない。trigger の面へ広げるかは試用の後に別の Issue で決める）。打ち始めの面は、語を頭まで消したら（Backspace・Ctrl+Backspace・Vim の `<C-w>` でキャレットが語の頭に戻ったら）閉じる（`completion_holds`）。次の 1 字目が面の無い状態で来て、新しい語の頭として頼み直す。trigger の面（`.` の後の空の接頭辞は正しい状態）と手で開いた面は空の接頭辞のまま保つ（2026-12-11 の独立レビューの M1・m3）。
6. **使う人が打った字だけ。** Vim の INSERT は `watched_vim_key` / `typed_vim_character` の条件のまま（再生・`:normal!`・IME の確定 `type_as_vim_keys` は通らない）。通常モードの IME の確定は `InsertText` と同じ道を通るので、`accept(CommitText)` の通常モードの枝が入れている間だけ印 `typed_by_ime_` を立て、打ち始めの照合が読む。
7. **スイッチ。** `EditorFeature` の `quick_suggest`（`quicksuggest`・通常モード・既定オン）と `quick_suggest_vim`（`quicksuggestvim`・Vim の INSERT・既定オフ）。`FeatureStorage::listed` で `features=` の名前（設定の版に値の鍵を足さない・D91）。`:set` の真偽・設定の面の「編集」の節のスイッチ（ゴーストテキストの下）・`feature_costs` の行はゴーストテキストと同じ作り。既定は hide が試用で確かめる（D131 の (3)）。
8. **速さ。** 言語サーバーがオフの 8 本の道は不変（QLT-014）。オンの道では、語の頭でない打鍵に足すのはスイッチの真偽と 64 バイトの窓の写しと接頭辞の始まりの歩きだけで、語の頭の打鍵だけが字句器の 1 行（と覚えからの歩き）と要求 1 通を足す。任意のベンチ `lsp-quick-suggest-off-key` / `lsp-quick-suggest-key`（`lsp-single-key` と同じ替え玉 `--silent` と C++ の文書・Ctrl+End の後に `w`・ならしの空白・測る `a`・違うのは `features=` だけ）を足した。測るのは設計席で、`feature_costs` の行の数字は測った後に埋める。既定オンの `quicksuggest` は `lsp-single-key` のならしの `w`（文書の頭の語の頭）でも 1 通頼むようになった（測る `a` は語の 2 字目なので頼まない）。
9. **試験。** `nib_tests --completion-face` の `QuickSuggestTests.cpp`: core の語の頭と役割の表・語の頭で 1 通（Invoked）と同じ語の続きで 0 通・届く前の字の絞り・語が終わった後の答えを捨てる・0 件と同じ綴りの 1 件で出さない・コメント・文字列・前の行から続くブロックコメント・数字・`:syntax off`・通常モードの IME の確定・スイッチがオフ・言語サーバーがオフで port に触れない・手で開いた面と trigger の面の間は出さない・語の字の trigger が勝つ・Vim の既定オフ・`quicksuggestvim` で 1 通・Tab の確定と録画の中身・`.`・`@a`・`:normal!`・IME の確定・コメント。`:normal!` の確かめは `press_vim_keys` に鍵の列を渡す道（使う人の打鍵の入口を通らない）。既存の試験のうち、送った文の数と順を数える `CompletionFaceTests.cpp` と `LanguageServerTests.cpp` の 2 つは、打ち始めの要求と混ざらないように設定の補助（`lsp_settings`）で `quicksuggest` を切った（振る舞いの期待は変えていない・ほかの scope は既定オンのまま通った）。

限界: `:syntax off` の文書と字句器の無い言語はコメントと文字列を見分けない。巨大な行の中は見分けない。字句器が行をまたぐ状態を持つ言語で、キャレットの行が操作中の枠の覚えより上にある（見えていない所を打った）ときは、字句器の遡りの行数から歩く（色の表と同じ限界）。覚えより下で 4,096 行以内（画面を上へ送ったまま画面の下の外で打った）ときは、覚えからキャレットの行まで最大 4,096 行を歩き、次の frame の色付けも同じ歩きをする（語の頭の 1 打鍵だけ）。

## 追補（2026-12-11・#2258・D168）: 段 3 の跳び先 — 言語サーバーの補完のスニペットを穴埋めとして入れ、Tab で場所を回る

設計席の決め（依頼書 2026-12-11）と、Vim の INSERT についての裁定（同日・「案 A ＋ 録画中は穴埋めを作らない」・既定の字の置き換えは確定の道の 2 つ目の使い手として作る）。段 3 のうち跳び先だけ。説明の欄・自動の import・commit characters・鏡の連動・選択肢の一覧・変換は入れない。

1. **文法は core の 1 本。** `core::lsp_snippet(本文)` が「入れる字」と「場所の列（番号・字の中のバイトの範囲・印の順）」を返す。読むのは `$1` `${1}` `${1:既定}` `${1|a,b|}`（最初の選択肢を既定の字）`$0` `\$` `\}` `\\`・入れ子・変数 `$NAME` `${NAME:既定}`（既定の字か空）。変換 `${1/…/…/}` `${NAME/…/…/}` は落とす（閉じた変換だけ・スイッチがオフでも落とす。前の `lsp_snippet_text` は変換の中身を字に残していた・「オフは 1 バイトも変えない」の唯一の例外で、設計席が受けた）。場所の順は 1, 2, … の後に 0（`$0` が無ければ字の終わり）。同じ番号の印は、本文で最初に現れた印の 1 か所だけを場所にする（鏡・`$1 … ${1:foo}` なら空の `$1` が場所で、`foo` は平文に残る）。閉じていない `${`・入れ子の深さ 16（`lsp_snippet_depth_limit`）を越える・場所が 64（`lsp_snippet_stop_limit`・最後の場所を含む）を越える形は場所なし（平文）。`lsp_snippet_text` は同じ読みの字だけで、2 本目の解析は無い。複数行は `lsp_snippet_placed` が 2 行目からの各行の頭に確定した行の字下げ（行頭の空白と Tab・キャレットより前の分）を足し、改行を文書の形にする（LSP の `adjustIndentation`）。
2. **場所を回る状態は application の 1 つ。** `SnippetSession`（文書・モード・場所の列・今の場所・まだ触っていない場所）を controller が持つ（補完の面と同じ形）。始めるのは `begin_snippet` の 1 本で、入口は 2 つ: 言語サーバーの補完の確定（通常モードは `insert_placed_snippet`・Vim の INSERT は engine の確定の後の `begin_vim_snippet`）と、本文の字と範囲を渡す `insert_snippet(範囲, 本文)`（言語サーバーに依らない・自分で登録するスニペット #2182 と Emmet の跳び先（ADR 0201 段 2）が載る）。場所が最後の場所だけなら状態を作らずそこへ置くだけ。
3. **場所のずれは core の純関数。** 編集はどれも `replace` の 1 か所を通り、`follow_snippet` が `core::snippet_fields_edited` で場所を写す。今の場所の外の編集なら穴埋めは終わる。同じ位置の空の場所どうしの前後は印の順で決める（`$1$2` の 2 は 1 を打つと後ろへ・`$2$1` の 2 は前に残る）。入れ子の子は消えた所に掛かれば入れた字の終わりへ寄り、親は終わりが動く。
4. **確定は 1 つの undo の単位。** 通常モードは `replace(範囲, 字, separate)` の 1 回（`Edit.restore` は `replace` が書く）で、undo 1 回で確定の前に戻る。Vim の INSERT は今までどおり engine の確定（INSERT の 1 単位の中）。
5. **通常モード。** 既定の字のある場所は選択（打てば置き換わる）、空の場所はキャレットだけ。Esc は選択を外さず穴埋めだけを終える（VS Code と同じ）。
6. **Vim の INSERT（裁定）。** INSERT のまま回る。場所の移動はクリックと同じ道（`interrupt_vim_insert`）。既定の字のある場所は「まだ触っていない場所」として選択の面の色で描く（VISUAL には入らない・`highlighted_range` の 1 か所）。そこで使う人の入力が engine に字として届く時（打った鍵は `map` の待ちが解けた後の `deliver_vim_key`。待ちを解くのが次の鍵でも、タイマー（`MapTimeout`）や意図の入口（IME の確定・クリック）の `flush_key_map_pending` でも同じ。IME の確定は `accept(CommitText)`）に、engine の 1 歩 `vim_snippet_field_cleared`（出どころ `SnippetFieldClear`・補完の行のクリック `CompletionChoice` と同じ「鍵でない出どころ」の道・効果は範囲を消す 1 つで INSERT の単位に吸収）を流してから鍵を engine に渡す（`snippet_field_cleared_before` の 1 本）。消す鍵は字・Enter・Backspace・Del で、Backspace と Del は消すだけ。`inoremap jk <Esc>` の `j` の待ちでは消さず、待ちが解けて `<Esc>` が流れれば既定の字は残る。engine が次の鍵を待つ間（INSERT の `<C-r>` など）・engine の補完の中・再生の中は消さない。キャレットが場所の頭を離れたら、もう「まだ触っていない場所」とは描かない。Esc は穴埋めを終えて NORMAL へ。
7. **録画（裁定）。** Vim のマクロを録っている間は穴埋めを作らない（`snippets_on` が偽・今までどおり印を外した平文の語・録った鍵も再生も 1 バイトも変えない）。再生・`:normal!`・IME の確定は面を開かないので対象外。通常モードに録画は無い。
8. **鍵の順（Tab / Shift+Tab）。** 面の確定が先、次に穴埋め、最後に字下げと Tab の文字。穴埋めの段を決めるのは `snippet_tab_took` の 1 か所で、二つの入口はそれを呼ぶだけ。

   | 入口 | 1. 補完の面（D110） | 2. 穴埋め（`snippet_tab_took`） | 3. それ以外 |
   |---|---|---|---|
   | 通常モードの Tab / Shift+Tab | 窓の `take_completion_key`（Tab だけ・`completion_commits`） | `accept(ShiftIndent)` の頭 | 字下げ（#2250）。Emmet の Tab は ADR 0201 段 2 でここに並ぶ |
   | Vim の INSERT の Tab | `typed_vim_key_with_language` の `triggered_confirm_took` | 同じ入口の `snippet_vim_key_took` | `map` の表・engine（Tab の文字） |
   | Vim の INSERT の Shift+Tab | 窓が面を閉じる（今のまま） | 窓は穴埋めの途中（`snippet_active`）だけ `ShiftIndent` を送り、`accept(ShiftIndent)` の頭 | 取らなければ Tab の文字として engine へ（今のまま） |

   Vim の engine の補完（Ctrl-n）の中・`map` の左辺の待ち・engine が次の鍵を待つ間（INSERT の `<C-r>` など・`vim_waits_for_key` の 1 本）は、穴埋めは Tab を取らない（Vim のまま）。`snippet_tab_took` は動ける場所が無ければ偽で、鍵は 3 の段へ行く。最初の場所の Shift+Tab はそこに留まって取る（VS Code と同じ・字下げを戻さない）。
9. **終わり方。** 最後の場所に着く（Tab でも、End・→・クリックでキャレットが入っても・`settle_snippet` の 1 か所）・Esc・スイッチ `snippets` を途中で切る・今の場所の外の編集・キャレットが全部の場所の外へ出る（意図の出口の `settle_snippet`・別の場所の中へ動けばそこを今の場所にする）・タブの切り替え（文書が変わる）・モードの切り替え・Vim で INSERT を離れる・undo / redo・文書の読み直し（今の場所の外の編集）。合図（`is_signal`）では終わらない（キャレットも文書も動かさない）。穴埋めの途中の補完の確定がまたスニペットなら、新しい穴埋めに入れ替える（積まない）。
10. **能力とスイッチ。** `features=` の名前 `snippets`（既定オン・`:set nosnippets`・設定の面の「編集」の節・`feature_costs` の行・測った数字は無い・打鍵の道に足すのは真偽 1 つの読みだけ（`replace` の `follow_snippet`・`apply` の `settle_snippet`・`accept(VimKeyPress)` の条件・`highlighted_range`・`deliver_vim_key` の `snippet_watch_`・`flush_key_map_pending` の `snippet_watch_`・`accept(CommitText)` の呼び出しの 7 か所）。`text_document_capabilities` の `snippetSupport` はスイッチがオンのときだけ `true`（#1961）。オフ、または名乗った後にオフにされた間は今までどおり印を外した平文を入れる（`snippets_on` を確定のときに読む）。`insertTextFormat` が snippet でない項目は今のまま。`textEdit` つきの項目は範囲を今の道で決め、中身だけを文法に通す（Vim の INSERT で語の頭より前に掛かる場所があれば平文）。
11. **2 枠。** 状態はアクティブな文書の物で、操作中の枠の編集だけが写す。枠を移ると、文書が違えば終わり、同じ文書でもキャレットが場所の外なら終わる（もう 1 つの枠の編集は無い）。

### 限界

- 鏡（同じ番号の 2 か所目）は既定の字のまま連動しない。選択肢の一覧・変換・変数の中身（`$TM_FILENAME` など）は出さない（変数は既定の字か空）。
- Vim の INSERT: 場所の移動はクリックと同じく INSERT の単位を切るので、Esc の後の `u` は場所ごとに要る（Vim の矢印キーと同じ）。`.` は最後の移動の後に打ったかたまりだけを繰り返す（既定の字を消した事は繰り返さない）。マクロの録画中は穴埋めを作らない。
- 平文に戻る道（マクロの録画中・起動の後に `:set nosnippets` にした間・Vim の Ctrl-n の列で Ctrl-y を押さずに打ち続けた暗の確定）では、`snippetSupport:true` を名乗ったのでサーバーが送った既定の字（`foo(int a)` の型名など）がそのまま入る（サーバーは名乗りで答えの形を変えることがある・設計席が受けた）。
- 場所の端の直後に結合文字があると（`${1:e}\u0301`）、通常モードの選択が Vim の 1 文字を割る。
- Vim の INSERT のまだ触っていない場所で `<C-r>` のレジスタを入れたとき（engine が鍵を待つ間は消さない）と、Ctrl+V（OS の貼り付け）をしたときは、既定の字を消さず、入れた字の後ろに残る。
- 入れ子の積み（穴埋めの中で別の穴埋めを始めて戻る）は無い。新しい確定のスニペットが前の穴埋めを置き換える。
- 文書が CRLF のとき、Vim の engine が語を LF のまま入れた所と場所の位置が合わなければ穴埋めを作らない（平文のまま・`begin_vim_snippet` が入った字を照らす）。

### 試験

- core: `nib_tests --lsp-answers` の `LspSnippetTests.cpp`（文法の表 16 行・深さと数の上限の前後・固定の種の擬似乱数の列 20,000 本（`/` を含む）で「落ちない・`/` の無い列の平文が #2258 の前の読みと一致・場所が字の中で回る順」・字下げと改行の写し・場所のずれの表・今の場所の中の乱数の編集 2,000 × 8 回で場所が本文の中にあり順が崩れない）。
- application: `nib_tests --completion-face` の `SnippetStopsTests.cpp`（通常モードの確定・置き換え・Tab / Shift+Tab・最後の場所・undo 1 回・Esc・場所の外のキャレット・スイッチがオフの平文と能力・字下げと `insert_snippet`・Vim の INSERT の回り方と最初の字・Backspace・Shift+Tab・undo・Esc・録画中の平文と再生・スイッチがオフ・最後の場所に End・→・クリック・`<End>`・`<Right>` で入れば終わり Tab が字下げ / Tab の文字に戻る・IME の確定と Enter が既定の字を消す・`<C-r><Tab>`・`inoremap jk <Esc>`・Ctrl-y と行のクリックの確定・合図・入れ子の確定の入れ替え・タブの切り替え・2 枠・`map` の待ちの `j` がタイマー・IME の確定・クリックで流れる筋・途中でスイッチを切る）。窓の道（窓の `press_vim_tab` を含む）は CTest に入れず、設計席が筋書き `D:/NeNeNib/scripts/20261211/2258-snippet-window.py` で回す。能力の文字列は `--language-server`。

## 追補（2026-12-11・#2266・D168）: 段 3 の自動の import — 補完の確定で `additionalTextEdits` を一緒に当てる

設計席の決め（依頼書 2026-12-11）。段 3 のうち `additionalTextEdits` だけ。`completionItem/resolve`・説明の欄・commit characters・`command` は入れない。

1. **読み。** `lsp_completion_items` が項目の `additionalTextEdits` を整形の答えと同じ `lsp_text_edits` の 1 本で読み、候補（`CompletionEntry.additional_edits`）に持たせる。崩れた形（配列でない・範囲か newText の欠けた項目が 1 つでも在る）は全部を捨てる（本体だけ）。
2. **組み方は core の 1 本。** `core::completion_edit_plan(本文, CompletionEditRequest)` が本体と追加の編集を今の本文の位置の順の 1 つの列（`CompletionEditPlan.pieces`）に組み、本体の字が当てた後の本文で始まる位置（`main_at`）を返す。位置は `lsp_range_to_offsets` の 1 本で写し（UTF-16 → バイトも同じ）、newText の改行は整形と同じ `edits_with_document_newlines` で文書の形へ揃える。
3. **当てる前の検査（LSP 3.17）。** 仕様は「Edits must not overlap (including the same insert position) with the main edit nor with themselves」。次のどれか 1 つでも外れたら、追加の編集は全部捨てて本体だけを当てる（知らせは出さない）: 範囲が文書の中（写した位置が同じ LSP の位置へ戻る・行末や本文の末尾へ切り詰めた位置は外）・追加の編集どうしも本体とも、中が重ならず始まりが同じでない（同じ位置への挿入も重なり）・当てた後の本文が上限（共用の `core::edits_fit`・`maximum_document_bytes`）に収まる。端が接するだけ（rust-analyzer の後置の補完の、`x.` を消す編集と本体の `if`）は重ならない。
4. **古い位置で当てない。** 答えを頼んだ後に変わり得るのは語の頭からキャレットまで（語の字だけ・改行を含まない・`completion_holds`）なので、本体より前の位置と、キャレットの行より後ろの行の位置は頼んだ版のまま使える。キャレットの行の本体より後ろに掛かる追加の編集が 1 つでも在れば全部を捨てる（`fresh_from` は次の行の頭）。Vim の INSERT は engine が語を入れた後なので、本体より後ろの追加の編集が在れば全部を捨てる（`fresh_from` なし・語が改行を含めば後ろの行がずれる）。
5. **1 つの undo の単位。** 通常モードは整形・行コメントと同じ `apply_edits_per_piece`（`replace` の 1 回・`FormattingPieces` でマークともう 1 つの枠を編集ごとに直す・`Edit.restore` は `replace` が書く）で、Ctrl+Z 1 回で確定の前に戻る。Vim の INSERT は本体を「入った語をそのまま置き換える編集」として組み、同じ道を `absorb` で通して INSERT の単位に畳む（Esc の後の `u` 1 回で INSERT の打鍵ごと戻る）。INSERT を始めた位置（`insert_start`・`Ctrl-u` `Ctrl-w` の左端）は `core::offset_after_edits` で手前の編集の長さの差だけ写す（消す区間の中なら区間の始まりへ寄せる・レビュー n4）。
6. **キャレットと穴埋め。** キャレットは `main_at` ＋ 本体の字の終わり、スニペットの場所は `snippet_fields_at(場所, main_at)`（#2258 の 1 本）で、手前の追加の編集の分だけずれた所に在る。後置の補完（本体がスニペット・追加の編集が受け手を消す）でも最初の場所は消した分だけ前に在る（試験で縛る）。穴埋めの途中（外側のスニペットの場所の中）で追加の編集つきの候補を確定したときは、外側の場所を畳んだ 1 区間でなく編集 1 つずつ後ろから写す（今の場所の中の編集は `snippet_fields_edited`、どの場所にも掛からない編集は `snippet_fields_aside` が場所をずらすだけ・どちらにも当たらなければ今までどおり終わる・レビュー m1）。編集 1 つずつ写すのは補完の確定の追加の編集のときだけ（`apply_completion_pieces` が立てる間）で、`apply_edits_per_piece` のほかの使い手（行コメント・字下げ・retab・ドラッグ・整形・rename）は #2258 の決定どおり今の場所の外の編集で穴埋めが終わる（再レビュー m1）。
7. **Vim。** INSERT の確定で当てる（`begin_vim_snippet` の 1 か所）。当たるのは、`Ctrl-y` と一覧の行のクリック、それと打鍵（trigger の字・打ち始め）で開いた面の Tab と Enter（Ctrl-n で engine へ移した後も同じ）。**手で Ctrl-n で始めた一覧の Tab と Enter は engine へ行き（暗の確定と Tab・改行）、当てない**。**Ctrl-n の暗の確定（選んだまま次の鍵を打つ）でも当てない**（限界・engine の補完の外の道を作らない・スニペットの平文と同じ扱い）。そのため engine の列（`arrange_vim` と、打鍵で開いた面を engine へ移す所）には、字を消す・置き換える追加の編集（後置の補完の類・`core::edits_remove_text`）を持つ候補を入れない（暗の確定で受け手の残った壊れた本文を作らない・レビュー m4）。挿入だけ（import）の候補は残り、暗の確定では当たらない。矩形の INSERT（`<C-v>` の `c` `C` `I` `A`）の間は当てない（本体だけ・Esc が 1 行目の本文を残りの行へ写す engine の覚えの行は engine の外の編集で写らないため・レビュー M1）。録画中も当てるが、録画は D110 の形（確定した語を打った字として積む）のままなので、`@a` の再生と `.` は追加の編集を当てない（限界）。
8. **能力。** `additionalTextEdits` は名乗りが要らない欄で、`text_document_capabilities` は変えない。`resolveSupport` は名乗らない（この段は `completionItem/resolve` を話さない）。名乗らなくても追加の編集が最初の答えに入る事は、gopls（v0.24.0）では実機で確かめた（import の行・まとめ枝 58 の実機の確かめ 3 回目）。rust-analyzer（1.100.0）は後置の補完の追加の編集は届くが、まだ use していない名前の候補（flyimport）を名乗らない client には出さなかったので、Rust の自動の import はまだ当たらない（resolve を話す段 #2270 へ）。
9. **スイッチ。** `features=` の名前 `autoimport`（`EditorFeature::auto_import`・既定オン・`:set noautoimport`・設定の面の「編集」の節・`feature_costs` の行・測った数字は無い・打鍵の道に足す物は無い）。オフの間は追加の編集を持つ候補を面の列に入れない（答えを面の列に足す所の `server_entries` の 1 か所）。平文で入れると後置の補完が `x.if x {` の壊れた本文になるため、外す方を選んだ。
10. **同じ綴りの確定。** スイッチがオンで追加の編集を持つ候補は、名前を最後まで打った後でも「確定で本文が変わる」と数える（`commit_changes_text` の 1 本を `completion_commits`・`spelled_out`・`engine_confirm_took` の 3 か所が読む）。「当たるか」は当てる道と同じ `landing_edit_plan` の 1 本（スイッチ・矩形の INSERT・範囲・重なり・上限・後ろの外し）で読み、当たらない候補の同じ綴りは今までどおり鍵を本文へ通す（再レビュー m2）。自分のスニペットの候補（#2264）も同じ 1 本で「変わる」と数える（まとめ枝 58）。Enter は選んでいるときだけ（#1971）。Enter / Tab は面へ行き import を当て、打ち始めの面の「同じ綴りの 1 行なら隠す」もその 1 行が追加の編集を持てば隠さない（レビュー m2）。オフの間は今までどおり（候補が面に無い）。
11. **知らせ。** 確定の後に「import を足しました」の類の知らせは出さない（VS Code も出さない）。undo で一緒に戻る事は手引き（06）に書いた。
12. **2 枠と画面。** もう 1 つの枠は `FormattingPieces` で編集ごとに直す（足した行の分だけ下へずれる）。操作している枠も、編集の列が窓の先頭の行より上か先頭の行に行を足した・減らしたときは先頭をその行数だけ送り、見ている本文とキャレットの画面の高さを動かさない（`replace`・undo・redo の 1 か所ずつの `scroll_kept_at`・先頭の行頭を列で写すのはもう 1 つの枠と同じ読み・整形・rename・文字のドラッグの列も同じ・#2269）。Vim の INSERT の確定は INSERT の単位に畳むので、`u` で戻すときは列を持たず先頭を送らない（限界）。
13. **実機の確かめ 3 回目の直し（#2269）。** 打鍵で開いた面（engine へ移していない面）の行を Tab・↓ と Ctrl-y・クリックで確定するときは、engine へ移す間だけ字を消す追加の編集を持つ候補も列に残し（`auto_row_committing_`）、面の行と engine の列の位置を揃える（後置の補完が確定できず鍵が消えていた）。確定できない行なら Tab と Enter は鍵を呑まず Vim へ渡す（↑↓ の後の Ctrl-y は呑む・Vim へ渡すと上の行の字を写すため）。追加の編集が当たらない所（矩形の INSERT・録画中・再生の中）では、字を消す・置き換える追加の編集を持つ行も確定できない行として扱う（本体だけ入ると `x.!x` の壊れた本文になり、録画は打った字で積むので再生も同じ・#2269 のレビュー m1）。挿入だけ（import）の行は確定し、矩形では当てず、録画中は当てる（再生では付かないだけで本文は壊れない）。自分で登録するスニペットの prefix ＋ Tab（`snippettabvim`）も矩形の INSERT の間は展開しない（Tab の字が全部の行へ写る・レビュー m2）。字を消す・置き換える追加の編集を持つ候補はゴーストを出さない（確定の結果が打った字の続きにならない）。矩形の INSERT の間は穴埋めを始めない（`snippets_on` が偽・語は平文で engine が打った字として入れ、Esc で残りの行へ写る。穴埋めの場所へ着く道はクリックと同じに INSERT を切るため、1 行目だけになっていた。#2266 の前の `65b7e4ea` でもスニペットの候補で同じだった）。穴埋めの場所の中で、最後の場所（`$0`）だけを持つ候補（gopls は `fmt` などの平文も insertTextFormat=2 で返す）を確定すると、新しい穴埋めが外側の穴埋めを置き換えて即座に終わっていた。`begin_snippet` は、場所が `$0` 1 つだけでキャレットがもうそこに在れば何もしない（外側の穴埋めは続き、次の Tab は次の場所か `$0` へ進む・最後でない場所でも同じ）。$TM_LINE_NUMBER と $TM_LINE_INDEX は 1 行目で 1 と 0（`LineNumber` は 1 から数える）。

### 限界

- `completionItem/resolve` で初めて追加の編集を返すサーバーでは当たらない（次の段）。
- Vim の Ctrl-n の暗の確定・手で Ctrl-n で始めた一覧の Tab と Enter・`@a` の再生・`.` は追加の編集を当てない。Ctrl-n の一覧には字を消す追加の編集を持つ候補（後置の補完）が出ない。
- Vim の矩形の INSERT（`<C-v>` の `c` `C` `I` `A`）の間の確定は追加の編集を当てない（本体だけ）。
- Vim の録画中・矩形の INSERT・再生の中では、後置の補完（字を消す追加の編集を持つ候補）を打鍵で開いた面から確定できない（鍵は Vim へ・#2269 のレビュー m1）。
- 録画中は当てる（再生は当てない）。#2258 の穴埋めは録画中に平文へ戻すので、2 つの機能で方針が違う（import は 1 回入れば足りるため・レビュー n5）。
- キャレットの行の本体より後ろ（Vim では本体より後ろ全部）に掛かる追加の編集を持つ候補は、本体だけを当てる。
- 追加の編集が確定のキャレットから離れた所を変えても知らせは出さない。画面の先頭より上の行の増減は先頭を送って見ている本文を留める（決定 12）が、見えている所より下の変化へは画面を動かさない。
- rust-analyzer の未 import の名前の候補（flyimport）は、resolve を話すまで面に出ない（決定 8・#2270）。
- 矩形の INSERT の間はスニペットの候補も平文で入る（穴埋めをしない・決定 13）。

### 試験

- core: `nib_tests --lsp-answers` の `verify_completion_edit_plan`（後置の形・複数・同じ位置への挿入・互いの重なり・本体の始まりと跨ぎ・本体より後ろと `fresh_from`・行と桁の外・上限・空の本体・UTF-16 の全角・UTF-8 の字の途中・`offset_after_edits`・答えの読みと崩れた形）。
- application: `nib_tests --completion-face` の `AdditionalEditsTests.cpp`（前に 1 つと undo 1 回・`resolveSupport` を名乗らない・後置の補完とスニペットの場所・前後の組と同じ行の後ろ・仕様に反する答え 6 形で本体だけ・知らせなし・CRLF・UTF-16 の全角・スイッチのオフで面に出ない・Vim の INSERT と `Ctrl-u` の左端と `u` 1 回・録画と `@a`・2 枠。レビューの直し: 矩形の `c` `C` `I` `A`・穴埋めの途中の確定と Tab・名前を最後まで打った後の Tab（通常と Vim）・Ctrl-n の列の後置の候補。#2269: 打鍵で開いた面の後置の補完の Tab・↓↓ Ctrl-y・クリックと確定できない行の Enter・ゴーストなし・矩形の INSERT のスニペットの候補・画面の先頭を送る（通常と Vim・undo と redo）・最後の場所・空の最後の場所・最後でない場所の中の確定（`$0` だけの候補）の後の Tab）。替え玉のサーバー `nib_fake_language_server --import`（`nib_language_server_tests`）。

## 追補（2026-12-16・#2270・段 R1）: 補完の確定で `completionItem/resolve` から追加の編集を引く（通常モード）

設計席の決め（依頼書 2026-12-16）: (a) A1 確定の時だけ頼む・(b) B1 短く同期で待つ・(c) 時間切れは `$/cancelRequest` と本体だけ（知らせなし）・(d) D1 `["additionalTextEdits"]` だけを名乗る・(e) E1 今の `autoimport` に含める・(g) G2 名前を最後まで打った後の確定は今のまま（限界）。選んだ時に頼む形（A2）・後から当てる形（B2）・`detail` `documentation` `command` の名乗り（D2・D3）は作らない。Vim の INSERT の確定（段 R2）は今のまま本体だけ。#2266 の決定 8（`resolveSupport` を名乗らない）をこの追補で置き換える。

### 段 0 の実測（2026-12-16・Python の小さな client・記録 `D:/NeNeNib/evidence/2270-resolve/`）

手元に入っているサーバーだけ（新しく入れていない・ネットワークから取っていない）。試しの crate と小さな project は同じフォルダに作った。`resolveSupport.properties=["additionalTextEdits"]` を名乗る / 名乗らないで比べた。

| サーバー | 名乗りの有無で `resolveProvider` | `data` を持つ項目 | 最初の答えの `additionalTextEdits` | resolve の答えの追加の編集 | 名乗ると他の候補の形が変わるか | resolve の往復（中央値 / 最大） |
|---|---|---|---|---|---|---|
| rust-analyzer 1.100.0 | false / false | 名乗ると flyimport の候補だけ（118 件中 1 件・200 mod の crate で 417 件中 100 件）。名乗らないと flyimport の候補が出ない | 無し | flyimport の候補に `use` の行 | 変わらない（共通の候補の欄の集合が同じ） | 小 crate: 温まった後 3.6 / 15.2 ms・起動直後 3.6〜6.2 ms。200 mod: 11.1 / 16.9 ms・起動直後 12.0〜15.2 ms。`didChange` の直後（次の補完の答えの前）: 小 10.7 / 25.0 ms・200 mod 81 / 121 ms |
| gopls（v0.24.0） | 無し / 無し | 無し | import の候補に有り | 無し | 変わらない | 0.2 / 0.4 ms |
| clangd 19.1.5 | false / false | 無し | `#include` の候補に有り | 無し | 変わらない | 0.2 / 0.3 ms |
| pyright 1.1.414 | true / true | 全部（メンバーの補完 22 件中 22 件） | import の候補に有り | 無し（`documentation` だけ足す） | 変わらない | 0.9 / 134 ms（最大は最初の 1 回） |
| typescript-language-server 6.1.0 | true / true | 全部（1061 件中 1061 件） | 無し | 別のファイルからの import の候補に `import` の行（名乗らなくても） | 変わらない | 3.2 / 33.5 ms |

- rust-analyzer は下調べのとおり `additionalTextEdits` だけを名乗る client に `resolveProvider:false` を返し、resolve には答える。だから `resolveProvider` を送る条件にしない。
- 項目の形で見分けを絞れるか: rust-analyzer では `data` を持つのが flyimport の候補だけで、「`data` を持ち追加の編集を持たない」がそのまま絞りになる。pyright と TypeScript は全部の候補が `data` を持つので、確定のたびに頼む（TypeScript は import がここでしか来ないので要る・pyright は答えが空振りで中央値 0.9 ms）。サーバーごとの形（rust-analyzer の `data.imports` など）で絞ると第 2 の読みを作るので、条件はサーバーを問わない 1 本にした。
- rust-analyzer の resolve は `didChange` で版が進んだ後でも同じ import を返した（`data.version` を照らして断らない）。段 R1 は本体を入れる前に頼むので、本体の `didChange` より先にサーバーへ着く。
- `$/cancelRequest` には rust-analyzer が `-32800`（canceled by client）ですぐ答えた。

### 決定

1. **名乗り（D1・E1）。** `text_document_capabilities` の 1 か所で、スイッチ `autoimport` がオンのときだけ `completion.completionItem.resolveSupport.properties = ["additionalTextEdits"]` を名乗る。名乗りは `initialize` の時に決まるので、途中で切り替えたときは次に子を起こした時から効く（#2258 の `snippets` と同じ限界）。確定の時にもスイッチを読む。
2. **読み。** `lsp_completion_items` の項目の読み（`completion_item` の 1 本）が、`data` を持つ項目だけ項目の JSON のまま `LspCompletionItem.resolve_item` → `CompletionEntry.resolve_item`（`std::shared_ptr<const core::JsonValue>`・面の絞り直しで候補を写しても複写しない）に持つ。resolve の答えは同じ `completion_item` で読み、`additionalTextEdits` だけを使う（`core::lsp_resolved_additional_edits`・`insertText` `textEdit` は仕様が resolve で変えることを禁じるので見ない・崩れた形は #2266 の決定 1 のまま空）。
3. **送る条件。** スイッチがオン・候補が `resolve_item` を持ち追加の編集を持たない・アクティブな文書を開いた席が running（`requestable_slot`）・その席に時間切れの後の resolve が残っていない。`resolveProvider` は見ない（実測の 1 行目）。送るのは通常モードの確定の 1 か所（`accept(ChooseCompletion)` の `resolved_entry`・Tab・Enter・行のクリック）だけで、打鍵の道（面を開く・絞る・ゴースト）は送らない。届いた追加の編集を候補に持たせて #2266 の `commit_completion_entry` の 1 本へそのまま渡すので、検査（決定 3・4）・1 つの undo の単位・キャレット・穴埋め・2 枠・画面の先頭は #2266 のまま。
4. **待ち（B1）。** port に `await_answer(席, id, 予算)` を 1 本足す。adapter（`Win32LanguageServer`）が `waitable_handles` を `WaitForMultipleObjects` で待ち（窓のメッセージは回さない・controller へ入り直さない）、立った handle は `completed` と同じに回収し、届いた答えの本文だけを列から外して返す。ほかの席・ほかの本文は列に残し、合図も今までどおり出す（次の `WorkCompleted` の collect で読む）。時刻を読むのは adapter の `GetTickCount64` だけ（ARC-007）。引き取れなければ閉じた `AnswerWaitFailure`（`timed_out` か `ended`）。待つ間に打った鍵は OS のメッセージの列に残り、確定の後に順に届く。
5. **予算は 150 ms（`completion_resolve_budget`・設定に出さない定数・設計席の裁定 2026-12-16）。** 根拠は「打ってすぐ Tab」の形の実測: 200 mod の crate で `didChange` の直後の resolve は中央値 81 ms・最大 121 ms で、温まった時の中央値（11.1 ms）の 3 倍（33 ms）では、速く打つ人ほど import が黙って付かない。付いたり付かなかったりする害の方が、まれに 0.1 秒ほど止まる害より大きいので、この最大が収まる切りのよい値にした。温まった後（最大 16.9 ms）・起動直後（15.2 ms）・TypeScript（最大 33.5 ms）も収まる。上限 200 ms の内。
6. **時間切れ・誤り・子の終わり（C）。** 時間切れは `$/cancelRequest` を送り、本体だけを入れる（知らせなし）。誤りの答え・読めない答え・崩れた形も本体だけで、取り消しは送らない。待つ間に子が終わった（`ended`）なら取り消しを送らず本体だけで、終わりは次の collect の `ServerExited` で今までどおり扱う。
7. **止まった子で確定のたびに待たない。** 時間切れの resolve は答えを待つ列（`LanguageServerLink.pending`・種類 `LspRequestKind::completion_resolve`）に残す。列に残っている間、その席では頼まない（`resolve_overdue`・本体だけ）。遅れた答え（取り消しの答え `-32800` を含む）が届くと列から外れて捨てられ（`receive_answer` の `completion_resolve` は何もしない）、次の確定からまた頼む。答えない子は今までの古さ（`LanguageServerTick` の 2 回）か席の止まりで列から外れる。待ちで答えを引き取った要求は controller が列から外す。

### 限界

- 名前を最後まで打った後の `Tab` / `Enter` は、resolve が要る候補でも「確定で本文が変わらない」と数えて鍵を本文へ通す（G2・#2266 の決定 10 の 1 本のまま）。その名前には import が付かない。VS Code の形（確定して resolve する・G1）にするかは hide の答え待ち。
- Vim の INSERT の確定（`Ctrl-y`・行のクリック・打ち始めの面の `Tab` と `Enter`）は resolve を頼まない（段 R2）。
- 予算の間、絵は止まる（最大 150 ms・測った形では `didChange` の直後の大きな crate で 0.1 秒前後）。起動の直後（索引を作っている間）や、測った 200 mod の crate より大きな crate の `didChange` の直後は 150 ms を過ぎることがあり、そのときは本体だけで import は付かない（知らせなし）。pyright の最初の 1 回（134 ms）は予算の内だが空振りの問い合わせで、その分だけ止まる。
- pyright と TypeScript は全部の候補が `data` を持つので、確定のたびに問い合わせる（中央値 1〜3 ms）。
- 名乗りの切り替えは次に子を起こした時から（決定 1）。使っている途中で `autoimport` を切ると、rust-analyzer は起動の時の名乗りのまま未 import の名前の候補（`data` あり・追加の編集なし）を出し続け、`server_entries` は追加の編集を持つ候補しか外さないので一覧に残り、確定すると名前だけが入る（手引き 3 言語に書いた・#2312 のレビューの指摘 2）。外す条件は足さない（pyright と TypeScript は全部の候補が `data` を持つので見分けられない）。
- 待ちの中で起きるたびに、adapter の `take_answer` はその席の列にある本文を全部 `parse_json` で読み直し、引き取った本文は controller がもう 1 回読む。待ちの間に大きな `publishDiagnostics` が積まれると、読み直しの分だけ止まりが延びる（予算の判定は待つ前の時刻なので待ちそのものは延びない・測っていない・#2312 のレビューの指摘 3）。
- `completion_item` は `data` を持つ項目を、スイッチがオフでも丸ごと写して持つ（TypeScript では 1 回の答えで 1061 件）。補完の答えが届く道の確保が増える（打鍵の道ではない・#2312 のレビューの指摘 4）。
- `WaitForMultipleObjects` が `WAIT_FAILED` を返すと `ended` として取り消しを送らず、要求は古さ（30〜60 秒）で外れるまで列に残り、その間その席では頼まない（#2312 のレビューの指摘 5）。

### 試験

- core: `nib_tests --lsp-answers` の `CompletionResolveTests.cpp`（`data` を持つ項目だけ JSON を持つ・resolve の答えの追加の編集・null・欄なし・崩れた形・label なし）。
- application: `nib_tests --completion-face` の `CompletionResolveTests.cpp`（名乗り（オン・オフ）・答える（項目の全体を送る・予算・import と undo 1 回・知らせなし・次の確定もまた頼む）・時間切れ（本体だけ・取り消し・遅れた答えまで頼まない・届いたらまた頼む）・古さ（`LanguageServerTick` の 2 回で頼まない期間が終わる・#2312 のレビューの試験の穴）・誤り・崩れた形・規則に反する編集・待つ間に子が落ちる・スイッチのオフ・打鍵だけ・`data` の無い候補・追加の編集をもう持つ候補・Vim の INSERT）。`resolveProvider` を名乗らないサーバーの答えで回す。#2266 の `verify_import_before` と `--language-server` の `verify_abilities` は名乗りの文字列を `resolveSupport` つきに直した。
- adapters: `nib_language_server_tests`（替え玉 `nib_fake_language_server` の `--resolve`・`--resolve-unadvertised`・`--resolve-hang`・`--resolve-error`・`--die-after 1`。`await_answer` が答えを引き取りほかの本文を列に残す・時間切れ・誤りの答え・待つ間の子の終わり）。試験は時計を読まず、止まらなければ CTest の `TIMEOUT` で落ちる。

## 追補（2026-12-16・#2270・段 R2）: Vim の INSERT の確定でも `completionItem/resolve` を待つ

設計席の決め（依頼書 2026-12-16）: Vim の INSERT で面から確定する道も、段 R1 と同じ条件（決定 3）・同じ予算（決定 5・150 ms）・同じ時間切れと誤りの扱い（決定 6・7）で resolve を待ち、届いた追加の編集を #2266 の `begin_vim_snippet` → `apply_vim_additional_edits` の 1 本へそのまま渡す。undo（Esc の後の `u` 1 回で語と import が一緒に戻る）・INSERT を始めた位置の写し・穴埋めは #2266 のまま。段 R1 の限界の「Vim の INSERT の確定は resolve を頼まない」をこの追補で置き換える。engine は言語サーバーを知らないまま（#1962）で、oracle の fixture と `KeystrokeAllocationBudgets` は変えない（打鍵の道に何も足していない）。

### 決定

1. **頼む入口は 1 本。** Vim の道は `vim_resolved_entry`（`EditorControllerCompletionResolve.cpp`）を通り、中で段 R1 の `resolved_entry` を呼ぶ。`vim_snippet_choice` は resolve で追加の編集を引く候補（`resolve_item` があり追加の編集が無い）も確定の候補として返す。
2. **道ごとの頼む時点。**

   | 道 | 関数 | 頼む時点 |
   |---|---|---|
   | 打鍵で開いた面の `Tab`・↑↓ の後の `Enter` と `Ctrl-y`・行のクリック | `choose_auto_vim_row` | `Ctrl-n` で engine へ移す前（語が本文に入る前）。届いた行を `chosen_vim_row` へ渡し、同じ項目の JSON（`resolve_item` のポインタ）の候補にだけ移す（2 度は頼まない） |
   | engine の列の行のクリック・元の接頭辞を選んでいる `Tab` | `chosen_vim_row` | engine の歩（`CompletionChoice`）の前 |
   | `Ctrl-n` の歩の後の `Ctrl-y`・`Enter`・`Tab` | `engine_confirm_took`・`typed_vim_key_with_language` | 語はもう本文に入っている。`begin_vim_snippet` が確定の確かめ（INSERT・キャレットが語の終わり・語が本文にある）の後、追加の編集を当てる直前に頼む（確かめは 1 か所・#2315 のレビューの指摘 1） |
   | `Ctrl-n` の暗の確定・手で始めた `Ctrl-n` の列の `Tab` と `Enter`・`.`・`@a` の再生・矩形の INSERT | — | 頼まない・待たない（#2266 の限界のまま） |

3. **届いた編集の位置。** resolve の前に `requestable_slot` が未送信の `didChange` を流すので、届く編集は頼んだ時の今の本文の位置。語が入った後に頼む道は、頼んだ本文と当てる本文が同じ。語が入る前に頼む道は、その後の engine の歩が変えるのは語の頭から後ろだけで、Vim の INSERT は本体より後ろに掛かる編集が 1 つでもあれば追加の編集を当てない（#2266 の `landing_edit_plan`）ので、当たるのは語の頭より前の位置の編集だけで、その位置は歩の前後で同じ。語が入った後の resolve はこの形で測った（2026-12-16・記録 `D:/NeNeNib/evidence/2270-resolve/after-word/`）: 接頭辞で補完を頼み、本文の接頭辞を語に置き換えた `didChange` の後に、最初の答えの項目のまま resolve した。rust-analyzer 1.100.0 は `use` の無いファイル・`use std::fmt;` があるファイル（`use std::{collections::HashMap, fmt};` に書き換える）・`use std::collections::BTreeMap;` があるファイル（`{BTreeMap, HashMap}` にまとめる 2 編集）・同じ行の前に別の語がある行・関数の中の `mod` の中（`mod` の頭に足す）・2 度目の歩き（`HashMap` から `HashSet` に入れ替えた後に `HashSet` の項目）の 6 形、typescript-language-server 6.1.0 は同じ行の前に別の文がある 1 形で、どれも import が返り、編集は語の入る前に頼んだ答えと同じで、全部が語の頭より前に掛かり、語の入った本文に当てると正しい本文になった。
4. **再生・録画。** 再生の中（`replay_depth_`）と矩形の INSERT では頼まない。録画中は頼んで当て、録画は打った鍵だけ（#2266 のまま）。録画中に resolve で届いた字を消す・置き換える編集は、外して本体だけを入れる（再生は追加の編集を当てないので）。最初の答えから分かっている消す編集の行は `choose_auto_vim_row` の `lands` が確定そのものを断るのと結果が違う（resolve は確定の途中に届くので編集だけを外す・flyimport の resolve は import の挿入だけで、消す編集を返すサーバーの例は無い）。

### 限界

- 語が入った後に頼む道（`Ctrl-n` の歩の後の確定）を測ったのは rust-analyzer の 6 形と TypeScript の 1 形だけ（決定 3）。ほかのサーバー・ほかの形は測っていない。
- 名前を最後まで打った後の確定（G2）と、段 R1 の待ちの限界（絵の止まり・pyright と TypeScript の毎回の問い合わせ）は Vim でも同じ。
- 語の前に頼む道（`choose_auto_vim_row`）は Ctrl-n で engine へ移す前に頼むので、移せなかった（`moved` が偽）ときは要求 1 本と最大 150 ms の待ちが無駄になる（当てはしない）。移せるかを前に知るには engine の歩を先に読む形が要り、形が大きく変わるので直さない（#2315 のレビューの指摘 1）。

### 試験

- application: `nib_tests --completion-face` の `CompletionResolveTests.cpp`（語が入る前: 打鍵で開いた面の `Tab`・行のクリック・予算・語の入った本文の `didChange` より前に頼む・`Esc` の後の `u` 1 回・時間切れと取り消し。語が入った後: `Ctrl-n` の後の `Ctrl-y`・`Enter`・engine の列のクリック・語の入った本文の `didChange` の後に頼む・同じ行の語の頭より前の編集がその位置に当たる・本体より後ろの編集は本体だけ。頼まない道: `Ctrl-n` の暗の確定・矩形の INSERT・録画中に当てて `@a` と `.` は頼まず待たない・録画中の字を消す編集。#2315 のレビューの穴: スイッチのオフ・`Ctrl-o` を挟んだ後の undo・`3i`・スニペットの場所を持つ候補）。

## 追補（2026-12-17・#2328・D152）: 補完の候補のあいまいな絞り込みと点の順

D152 の順の「あいまいな絞り込み」。棚卸し（#2235）の差の (3)（`gUN` で `getUserName`、`usrnm` で `user_name` が出ない）を埋める。調べた今の形は作業木の `out/reports/probe-2328.md`。

### 決定

1. **絞り込みは core の 1 本。** 面の絞り込みは今までどおり `core::completion_matches`（`CompletionEntries.cpp`）の 1 本で、application の `narrow` が打鍵ごとに呼ぶ。中で先に前方一致（`filter` の頭・ASCII の大小だけ畳む・今の判定のまま）の候補を**列の順のまま**並べ、その後に前方一致でない候補のうち `core::completion_fuzzy_score`（`CompletionFuzzy.hpp`）が当てた物を**点の降順・同じ点は列の位置の昇順**で足す（`std::ranges::sort` の比べに位置まで入れる・`std::stable_sort` は使わない・ARC-003）。LSP の候補・自分のスニペット・本文の語のどれも同じ列を通る（列の作り方 `completion_entries` は変えない）。前方一致の候補の並びと既存の試験の期待は変わらない。
2. **Ctrl+P の照合の核とは分ける。** Ctrl+P の面と操作の一覧の `subsequence_score`（ADR 0091 の決定 2・#912）は貪欲な部分列で、点は「候補の長さ＋飛ばした量（最初の字までは 4 倍）」。語の頭・CamelCase・`_` の後を見る点にすると Ctrl+P の順（#712 の前方一致の点 0 を含む）と性質の試験の突き合わせが変わるので、照合の核を共有しない。共有するのは ASCII の畳み（`AsciiCase.hpp` の前方一致）と UTF-8 の歩き（`Utf8.hpp`）だけ。補完の側を Ctrl+P へ広げるかは別の Issue で決める。
3. **点の表。** 打った字のコードポイントが候補の中に順に現れること（部分列）を当たりとし、当てた字ごとの点の和を点にする（大きいほど良い）。

   | 当てた字の性質 | 点 |
   |---|---|
   | 当てた字 1 つ | 1 |
   | 前の字が直前の位置に当たっている（続いた字） | 8 |
   | 打った字と候補の字の大小が同じ | 1 |
   | 候補の頭 | 8 |
   | ASCII の英数字でない ASCII の字（`_` `-` `.` 空白など）の後 | 6 |
   | ASCII の小文字か数字の後の ASCII の大文字（CamelCase の頭） | 6 |

   続いた字（8）は語の頭 1 つ（6）より重い（`my_user` の `us` が `m_u_s` より上）。一番良い当て方は全部の当て方から選ぶ（表を作る動的計画・貪欲にしない・`a_xab_b` の `ab` は `a` と最後の `b`）。表を作る前に、1 字目を一番前の語の頭に置いて残りを貪欲に当てられるかで外れを安く決める。畳むのは ASCII の A〜Z だけで、ロケールと表示幅の表を使わない。
4. **1 字目は語の頭だけ。** 打った最初の字は、候補の頭・区切りの後・CamelCase の頭にだけ当てる（VS Code と同じ）。1 字だけ打ったときに、語の中ほどにその字を持つ候補で面を溢れさせない。ASCII でない字の後の字は語の頭と読まない。
5. **上限（独立レビューの後の設計席の決め・2026-12-17）。** 1 件の照合は、打った字が 32 コードポイント（`completion_fuzzy_typed_limit`）を超える・候補が 128 コードポイント（`completion_fuzzy_word_limit`）を超えるとき外れ（前方一致はそのまま当たる）。加えて、1 回の絞り込みで使う表の升（打った字 × 候補の字のコードポイントの数の積・`completion_fuzzy_cells`）の合計に上限 `completion_fuzzy_cell_budget`（14 万升）を置く。升はバイトの前判定に通った候補だけが列の順に使い（上限を超える組も歩いた分として数える）、足りない候補に当たったら残りの候補はあいまいには当てない（前方一致は全部見る）。列の順に使うので答えは決まったまま。時刻では打ち切らない。上限の値は最悪の形（候補が全部あいまいに当たる）で約 0.7 ms に収まるように、最適化した probe で決めた（下の費用）。目安の 25 万升では打った字 2・候補 50 字の形が 1.3 ms だった（1 件ごとの歩きの費用が升に比べて重い）。
6. **当たった字の範囲は core の関数まで。** `core::completion_fuzzy_ranges`（label の中の当たった字のバイト範囲・続いた字は 1 つに畳む）と試験は置くが、描く道ができるまで frame には載せない（`CompletionRowView` は変えない）。見えている行だけ引くこと・label と filter が違うときの扱いを含め、描画の Issue #2337 で繋ぐ（Ctrl+P の面にも強調の道は無い）。
7. **ゴーストと確定は今の道のまま。** ゴーストは Tab の行の確定の字が打った字で始まるときだけ出る（`ghost_remainder`）ので、あいまいな候補が Tab の行でも出ない。前方一致の候補は上に残るので、ゴーストが出る行は今と同じ。確定で置き換える範囲（語の頭からキャレット・LSP の `textEdit`）は変えない。
8. **Vim の `complete` の意味は変えない。** engine が持つ Vim の Ctrl-n の列に後から届いた LSP の候補を足す所（`merge_vim_completion_answer`）は、前方一致だけの `core::completion_prefix_matches` を使う（Vim の補完は前方一致・oracle の意味）。本文の語を集める所（`insert_completion`・Vim の規則の前方一致）も変えないので、本文の語のあいまいな候補は、面を開いたときの接頭辞で集めた語の中から当たる。Vim の INSERT の自動の面（#1962）は通常モードと同じ `narrow` を通る。
9. **`filterText` と `sortText`。** 照合の鍵は今までどおり `filter`（`filterText`、無ければ label）、列の順は `completion_entries_of` の `sortText` の順のまま。`isIncomplete` の問い直しも今の形のまま。
10. **名前を打ち切ったら閉じる（#2257 の決定 5）は守る。** 打ち始めの面の `spelled_out` は「前方一致の行（列の頭に並ぶ）が 1 つだけで、それが打った名前と同じ綴り」で決め、あいまいな行は数えない。`size` と打ち、候補が {`size`, `setIndexSize`} なら閉じる。

### 限界

- 本文の語は面を開いたときの接頭辞の前方一致で集めるので、`name` と打って開いた面に `user_name` は出ない（語の頭の字から始まる語の中だけで当たる）。
- 点は字の位置だけを見る。候補の長さ・最近使ったか・LSP の `sortText` との混ぜ方は見ない（同じ点は列の順＝ `sortText` の順）。
- 当たった字は描かない（決定 6・#2337）。
- 升の上限（決定 5）を使い切ると、列の後ろの方の候補はあいまいには出ない（前方一致の候補は出る）。

### 試験と費用

- `nib_tests --completion-face` の `CompletionFuzzyTests.cpp`: 点の表（CamelCase・`_` の後・大小・続いた字が語の頭より重い・1 字目は語の頭だけ・貪欲にしない・UTF-8 の境目・上限の前後）と範囲、面の順（前方一致が列の順のまま上・点の降順・同じ点は位置の順・2 回同じ答え）、升の上限を使い切った後の答え（前方一致は残る）、通常モードの面の道（あいまいな候補が前方一致の下に出る・ゴーストは前方一致の行だけ・あいまいな行の確定）。`--completion-face` の `QuickSuggestTests.cpp` に、前方一致の行が打った綴りの 1 つだけならあいまいな行があっても閉じる試験。`--completion-face` の `VimInsertCompletionTests.cpp` に、Vim の Ctrl-n の列に後から届いた答えのうち、前方一致でない候補（`myArray`）が混ざらない試験。
- 費用（参考値・2026-12-17・同じ機械でほかの席のビルドが走る混んだ中・`clang-cl /O2` の小さな probe `D:/NeNeNib/temp/2328/probe/`・`completion_matches` と同じ輪）。ふつうの形（ASCII の識別子 5,000 件・20〜30 バイト・中央値 101 回）は、当たり 0 件（`zq`）108 µs・`g` 144 µs（511 件）・`gUN` 120 µs・`usrnm` 145 µs（前方一致だけは約 10〜45 µs）。最悪の形（5,000 件が全部あいまいに当たる・`x_aaa…` に `aa…`・中央値 41 回）は、上限が無い版で打った字 2・候補 50 字が 2.7 ms・11 字と 128 字が 21 ms・32 字と 128 字が 55 ms（独立レビューの計測では上限 64 / 256 の版で 11 字・252 字が 36〜39 ms、64 字・252 字が 195 ms）、14 万升の上限の後は 0.69 ms・0.41 ms・0.36 ms、上限を超える 64 字は 0.03 ms。点を付ける道は確保をしない（打った字と候補を積んだ配列に割り、表は 2 行だけ）。

## 追補（2026-12-17・#2337・D176 の (1)）: 補完の面の種類の短い単語・当たった字の強調・説明の欄

hide の決め（D176 の (1)・案の絵 `D:/NeNeNib/outputs/20261217/design/sheet.png` と `project/Main.dc.html`・`CompletionNarrow.dc.html`）を補完の面に入れる。#2328 の追補の決定 6（当たった字は frame に載せない）と限界の「当たった字は描かない」をこの追補で置き換える。

### 決定

1. **種類は core の表 1 つ。** 閉じた `core::CompletionKind`（`function` `type` `variable` `constant` `module` `keyword` `word` `snippet`）。LSP の `CompletionItemKind`（1〜25）は `completion_kind_of_lsp` の表 1 つで畳む（Method・Function・Constructor → fn、Class・Interface・Enum・Struct・TypeParameter → type、Field・Variable・Property・Reference・Event → var、Unit・Value・Color・EnumMember・Constant → const、Module・File・Folder → mod、Keyword・Operator → key、Snippet → snip、Text → word）。知らない番号と種類なしは word。本文の語（このタブ・他のタブ）は word、自分で登録するスニペット（ADR 0205）は snip。種類は `CompletionEntry.kind` が持ち、`completion_entries_of` が 1 回だけ写す。
2. **短い単語と色。** 単語は `completion_kind_word`（`fn` `type` `var` `const` `mod` `key` `word` `snip`）の網羅の `switch`。訳さない印なので `UiMessage` に入れない（どの表示言語でも同じ ASCII・CNF-016 の外）。色は `completion_kind_color` がテーマの本文の構文の色（`SyntaxPalette`）から引く（function・type・foreground・constant・operators・keyword・comment・string）。新しい色のトークンは足さない（ADR 0008 の決定 8）。行の頭の欄の幅は字体で決まるので、renderer が 8 つの単語のいちばん広い字組みを今の鍵の書式で測り（`CompletionPainter::kind_width`・面を開くたびに 1 回）、`CompletionFaceRequest.kind_width` で配置に渡す。名前は欄の後ろに空き 8 DIP（`completion_face_kind_gap_dips`）を置いて始める（`const` が名前に接しない）。出どころの 1 文字の印（`completion_source_mark`）は描く所が無くなったので消した。
3. **当たった字。** `core::completion_label_hits(typed, label)` の 1 本: label が typed で始まれば（前方一致と同じ畳み方）頭の typed の長さ、そうでなければ label に `completion_fuzzy_ranges` で当て直す（`filterText` と label が違う候補も label に当てる）。範囲の両端は Vim の 1 文字の境（`vim_character_start` / `vim_character_end`・仮想桁の表の幅 0 の 1 つ）まで広げ、結合文字の途中で色を切らない（`cafe◌́` を `cafe` で引くと結合文字まで）。当たらない label と空の typed は強調しない。求めるのは `completion_view` が frame に載せる見えている行（最大 8）だけで、全部の候補を frame ごとに歩かない。typed は `narrow` が最後に絞った打った分（`CompletionSession.narrowed`）。Vim の Ctrl-n の engine の列は `narrow` を通らないので強調しない。
4. **当たった字の描き方。** 当たった字のある名前は、当たった範囲に accent の brush を drawing effect として置いた文字組みを 2 つ目の保持（`CompletionLayouts` の marks・鍵の文字列の頭に印の 1 バイトと brush の世代と範囲を畳む）に置き、text の色で 1 回だけ描く。字を描き重ねず、太さも名前のほかの字と同じ（太字にしない）。brush はプレビューと同じ `PreviewBrushes`（役割ごとの brush・描画先が変われば作り直して世代を上げ、テーマだけの変更は色を置き直す）を `CompletionLayouts` が 1 組持ち、描く frame の初めに `prepare` する。行の保持の焼き方 `PaletteTextRole` は増やさない（`Direct2DRenderer.cpp` が CNF-014 の 3,000 行の上限にあり、その switch に値を足せない）。
5. **説明の欄の中身は選んだ 1 件だけ整える。** `lsp_completion_items` は `documentation` を `CompletionDocumentation`（文字列か `MarkupContent` の本文と markdown の印・前後の空行と行とバイトの上限は hover と同じ）で、`detail` を上限 512 バイト（`lsp_completion_detail_byte_limit`・コードポイントを割らない）で読み、候補は答えを生のまま持つ。整える口は `core::completion_note_text(候補, 文書の言語, 表示言語)` の 1 本で、入力は生の候補。controller は frame を作るときの `settle_completion_note` で、面で選んでいる行（面が開いた最初の行を含む・Vim の補完の道も同じ面）が変わったときだけその 1 件を整えて覚える（同じ候補・同じ言語なら覚えを使う・言語が変われば整え直す）。答えの全件は整えない（500 件の答えで全件を整えると UI のスレッドで 70〜110 ms・`isIncomplete` のサーバーでは打鍵ごとだった）。整えた字の列 `CompletionNoteText`: 署名（`detail`）は今の文書の言語の字句器で読んだ色の区間（`preview_code_piece_colors`・字句器の無い言語は単色）、説明は markdown なら `parse_markdown` で読んで記号を落とした平文（`**` `_` `` ` `` リンクと画像の角括弧と丸括弧・表の `|` 見出しの `#`・リンクは字だけ・画像は代わりの文だけ・表の升の間は空白 2 つ・箇条書きは印・水平線と HTML のブロックは出さない）と行内コードと囲みのコードの範囲、確定で一緒に足す追加の編集（`additionalTextEdits`・最初の答えに在るときだけ）の 1 行（`UiMessage::completion_note_addition`）。NUL は整える前に落とす。自分で登録するスニペット（ADR 0205）の `detail` は説明の平文として出し、説明の無いスニペットは欄を出さない。`completion_view` は覚えた字の列の参照を渡すだけで、frame ごとに読まない・写さない。署名・説明・追加の編集のどれも無い行では欄を出さない。リンクは開かず画像は出さない。新しい頼みの口は作らない（選んだ行で resolve を頼む段は #2347 で、この口の入力を resolve の答えに替える）。
6. **説明の欄の置き場は純関数 1 つ。** `core::completion_note_layout(面の配置, bounds)`: 面の右に最小の幅（200 DIP）が入れば右（面との空き 8・幅は最大 360・高さは上限 240 DIP まで・面の行の数に縛らない）、入らなければ面のキャレットと反対の側（面がキャレットの下なら下・上なら上）に面と同じ左端（bounds の中へ寄せる）、そこにも最小の幅と最小の高さ（上下の空き 12 × 2 と 1 行 20）が入らなければ出さない。面がキャレットの上にあるときは欄を下の辺に揃えて上へ伸ばすので、どの置き場もキャレットの行に掛からない。欄の高さは中身に合わせ（`completion_note_panel`・area の高さで切る）、面が 1〜2 行でも説明が読める。はみ出しは行の境目で切り、最後の見える行の終わりを「…」にする（DirectWrite の省略の印・欄の中の送りは無い）。描画と窓の当たりが描いた欄の矩形を読む。
7. **欄の上の押しとホイールは何もしない。** 左の押しは本文へ渡さず行を覚えない、右・中の押しは面を閉じない、ホイールは面の行も送らない（`completion_note_covers`）。
8. **見た目。** 欄は面と同じ地（panel）・縁（panel_border の 1 DIP）・角丸 10 DIP・内側の余白は左右 14・上下 12。上から署名（等幅の鍵の書式・構文の色の brush）、panel_border の 1 DIP の区切り（上下の空き 8）、説明の文（UI の字体 13 DIP・一様な行の高さ 20 DIP の書式を `CompletionLayouts` が持つ・行内コードは鍵の書式の等幅の字体で本文の地 background の角丸・面より暗い側）、確定で一緒に足す 1 行（muted・11.5 DIP・折り返さず「…」）。高さが足りなければ署名・追加の 1 行・説明の文の順に入れ、説明の文が 1 行も入らず追加の 1 行も無ければ区切りを引かない。文字組みは同じ 2 つ目の保持で、3 つの塊の文字組みと見える行の高さは字の列・欄の大きさ・brush の世代が同じ間は覚えて使う（frame ごとに鍵を作らず行を測り直さない）。`:` の行の候補と Ctrl+P の面は変えない（補完の面だけの部品）。

### 限界

- **説明は最初の答えに入っている分だけ。** pyright と typescript-language-server は `documentation` を `completionItem/resolve` の答えにだけ入れるので、署名だけが出る。選んだ行で resolve を頼む形（#2270 の段 R1 で作らないと決めた A2）と `documentation` の名乗り（D2）は、resolve の頼み方を変えるので入れていない（依頼書の止まる条件・設計席の決め待ち）。
- 確定で一緒に足す 1 行は最初の答えの `additionalTextEdits` だけ（resolve で引く import は確定の時にしか分からない・#2347）。
- 説明の文の太字・斜体・見出しの大きさは出さない（記号を落とした平文と行内コードだけ）。

### 試験

- `nib_tests --completion-face` の `CompletionKindTests.cpp`: 種類の表（0〜25・知らない番号・種類なし・単語・色）、当たった字（前方一致・あいまい・label の当て直し・結合文字の後ろまで・当たらない・空）、置き場の純関数（右・高さの上限 240・2 行の面でも縮めない・右端で下・キャレットの上の面で上へ伸びる・どこにも入らない・拡大率 100 / 125 / 150 / 200% × キャレットの 3 か所 × 中身の高さ 3 つでキャレットの行と面に掛からず bounds の中・2 枠の左の枠）、説明の欄の字の列（markdown の記号を落とす・平文はそのまま・署名の構文の色・字句器の無い言語・追加の編集の 1 行・何も無い候補・NUL・スニペットの説明と名前だけのスニペット）、500 件の答えで整えるのは選んだ 1 件だけ（整えた回数を数える）、面の道（種類・見えている行の当たった字・説明の無い行で欄なし・選びを動かすと説明が替わる・同じ字の列の参照を渡す・説明だけの行）。`CompletionFaceTests.cpp` の行の欄の矩形は測った種類の欄の幅と空き 8 に直した。
- `nib_tests --lsp-answers`: `documentation` の読み（文字列・markdown の囲みを残す・plaintext・無い・崩れた形）と `detail` の上限。
- `nib_window_tests` の `CompletionPaintTests.cpp`: 種類の単語の色・種類の欄と名前の間の空き 8・当たった字の accent と残りの text、8 行の面の横の欄が中身の高さに縮む、2 行の面の横の欄が面より下まで説明を出す、長い説明の欄は 240 DIP で止まり説明の文に省略の印が付く（ダークとライト）。

## 追補（2026-12-17・#2347・段 R2 の説明）: 選んでいる候補の説明を `completionItem/resolve` で引く

段 R1 の追補で作らないと決めた「選んだ時に頼む形（A2）」と「`detail` `documentation` の名乗り（D2）」を、説明の欄（#2337・D176）ができたので設計席が改める（2026-12-17・Issue #2347）。pyright と typescript-language-server は `documentation` を resolve の答えにだけ入れる（段 R1 の段 0 の実測の表）。#2337 の追補の限界の 1 行目（説明は最初の答えに入っている分だけ）をこの追補で置き換える。段 R1 の決定 1（名乗り）・2（読み）・7（列に残る間は頼まない）を下の 1〜3・6 で改め、ほかの決定（予算・待ち・時間切れ）はそのまま。

### 決定

1. **名乗り。** `text_document_capabilities` の 1 か所で、`resolveSupport.properties` をスイッチ `autoimport` がオンなら `["additionalTextEdits","documentation"]`、オフなら `["documentation"]` にする（`additionalTextEdits` の条件は段 R1 のまま）。説明の resolve はスイッチ `autoimport` に縛らない。`detail` は名乗らない（名乗った欄を最初の答えから外すサーバーで、面の行の右の補足が消えて面の幅が揺れる・2026-12-17 のレビュー）。
2. **読みは 1 本。** resolve の答えは `core::lsp_resolved_item`（項目の読み `completion_item` の 1 本・`core::lsp_resolved_additional_edits` を置き換えた）で読み、確定は `additionalTextEdits` だけ、説明は `documentation` と `detail` だけを使う。頼む口は `send_lsp_request` の種類 `completion_resolve` の 1 本で、確定の時の頼みは文脈なし、説明の頼みは文脈 `LspNoteContext`（面の通し番号と候補の項目の JSON）。答えを待つ列の中で 2 つを分けるのはこの文脈だけ。
3. **落ち着きの合図。** 打鍵の後に落ち着くのを待つ既にある合図は、プレビューの `PreviewTick`（プレビューを見せている間だけの 200 ms おき）・タブの札の `TabTipTick`（札の待ち）・言語サーバーの古さ（30 秒）で、どれも補完の面の間に決まって来るものではない。合図の意味を混ぜないため、タブの札の待ちと同じ形の 1 回のタイマーを 1 つ足した: 窓のタイマー `WindowTimer::completion_note`（10）・落ち着きの長さ 100 ms（`completion_note_settle_milliseconds`）・合図 `CompletionNoteTick`（`is_signal` の 1 本に載る）・配達の `completion_note_timer`（start は張り直し・stop は外す・意図の入口で空にする）と窓の段 `follow_completion_note_timer`（`follow_look` より前）。controller は時計を持たない（ARC-007）。
4. **張り直すのは選んでいる行が変わったときだけ。** いちばん外の意図の出口の `settle_note_wait`（`settle_completion_and_snippet` の 3 つ目）が、選んでいる行（面の通し番号と項目の JSON の組・面が無い・選んでいない行も 1 つの値）を前の出口と比べ、違えばほかの行の説明の頼みを `$/cancelRequest` で取り消し、頼む行（`data` を持ち説明がまだ無く、説明の答えがまだ届いていない・`note_wanted`）なら start、頼まない行で張っていたら stop を配達に載せる。面が閉じていれば比べは 1 回で抜ける。矢印を押し続ける間（鍵の繰り返しは約 33 ms おき）は張り直しが続いて合図が来ない。面が開いた最初の行も、選んでいる行が出た出口で張る（打鍵で自動に開いてまだ選んでいない面は選んでいる行が無いので張らない）。打鍵の道は頼みを送らず待たない。
5. **合図で頼むのはその行だけ・同時に 1 つ・能力と列の頼みを見る。** `accept(CompletionNoteTick)` は、そのとき選んでいる行がまだ頼む行で、席が running でサーバーが `completionProvider.resolveProvider` を名乗り（`requestable_slot(&ServerAbilities::completion_resolve)`）、確定の時の resolve が列に残っておらず（`resolve_overdue`）、列の頼み（`textDocument/completion`）が飛んでおらず、説明の頼みがどの席にも飛んでいなければ、その行の項目の JSON をそのまま送る。答えは待たず、合図そのものは描き直さない。列を頼み直す口（`request_completion`）は、飛んでいる説明の頼みを全部取り消してから送る（答えで列が作り直される）。`resolveProvider` は段 R1 の確定の時の resolve も同じ 1 本の判断で見る（段 R1 の「見ない」を改めた・`documentation` を名乗るので rust-analyzer も true を返す）。ほかの能力と同じに `initialize` の答えだけから読む（動的な登録 `client/registerCapability` は Nib がどの能力にも名乗らず受けない）。
6. **答えは面の覚えに置き、候補には説明だけを足す。** `receive_answer` の `completion_resolve` は、文脈が `LspNoteContext` なら `take_completion_note` へ渡す（文脈なしは段 R1 の遅れた答えで今までどおり捨てる）。同じ面のときだけ、答えを面の `CompletionSession::noted`（`CompletionNoteAnswer`: 項目の JSON・答えの `detail`・確定が答えを使うか `used`）に覚え（誤りの答えも覚え、その行の説明は面が開いている間に頼み直さない・失敗は黙る）、同じ項目の JSON を持つ候補（LSP の列 `server` と面の列 `entries` の両方）に最初の答えに無かった `documentation` を足す。答えの `detail` は候補に書かず、説明の欄にだけ使う（`note_detail`: 候補の `detail` が空なら覚えた答えのもの）。面の幅（`detailed`）と行の右の補足は最初の答えのままで、答えの後の打鍵でも変わらない。追加の編集は、スイッチがオンで Vim の engine の面でないときだけ候補に足し、`used` を立てる。整えるのは #2337 の `settle_completion_note` の 1 本のまま（覚えの比べ `same_note_source` が `documentation` と説明の欄の `detail` を見るので欄が作り直される）。行・選び・本文は動かさない。
7. **列の世代は項目の JSON の同一で比べる。** 答えが新しくなって候補の列を作り直すと項目の JSON も新しくなり、前の答えはどの候補とも合わずに捨てる。頼みが項目を `shared_ptr` で持つ間は番地が使い回されない。新しい列の行は選んでいる行が変わったものとして取り消しと張り直しを受ける。面の絞り込みで行が動いても、答えは元の候補に付いたまま。
8. **確定は使える答えを使い、飛んでいる同じ行の頼みを待つ。** `resolved_entry`（通常モードの確定と Vim の `vim_resolved_entry`）は、答えを使う候補（`used`）なら頼まない（追加の編集は候補が持つ）。説明の頼みが誤り・取り消し・時間切れで終わった行と、engine の面で答えた行は、段 R1 のとおり頼む（自動の import を失わない）。同じ候補の説明の頼みが飛んでいれば新しく頼まず、その id を段 R1 と同じ予算（150 ms）で待つ。違う候補の頼みは取り消してから段 R1 のとおり頼む。待ちが時間切れなら取り消しを送り、その頼みの文脈を外して段 R1 の遅れた答えと同じに数える（その席では遅れた答えか古さまで確定で頼まない）。確定の待ちは今より長くならない。面が閉じると、意図の出口の `settle_note_wait` が「選んでいる行が無くなった」として説明の頼みを全部取り消す（取り消しの口は `cancel_note_resolve` の 1 本・閉じる口には書かない）。
9. **Vim の engine の面は答えの追加の編集を使わない。** engine の面は Ctrl-n で選んだ語をその場で本文に入れ、説明の頼みはその後に送る。確定までに語が別の行の語に替わる・打ち足すと、答えの追加の編集（同じ行の位置を指すもの）がずれるので、確定は段 R2（#2290）のとおり語の入った本文を送ってから頼み直す。説明（`documentation` と `detail`）は使う。

### 限界

- 説明は選んだ行が落ち着いてから届くので、往復の分（pyright の中央値 0.9 ms・TypeScript 3.2 ms・段 R1 の表）と落ち着きの 100 ms だけ遅れて欄に出る。待つ間は最初の答えの分（`detail` など）だけを出し、「読み込み中」は出さない。
- 答えを使う行は確定で resolve を頼み直さないので、答えの後に名乗りの欄が変わる（子の起こし直し）ことは考えない。通常モードの面は語を確定で入れるので、答えの後に打ち足した字は語より後ろにあり、ファイルの頭の import の位置は動かない。
- `resolveProvider` を名乗らないサーバーには説明も確定の追加の編集も頼まない。rust-analyzer は `resolveSupport.properties` に何かあれば名乗る（手元では測っていない・確かめたのは pyright と typescript-language-server・下の試験）。
- Vim の INSERT の engine の補完で、答えから足した字を消す追加の編集は、暗の確定（選んで打ち続ける）では当てない（段 R2 の限界と同じ）。
- 入れ子の意図の出口では比べない（いちばん外の出口だけ）。入れ子になるのは起動引数のファイルを開く間だけで、そこに面は無い。

### 試験

- `nib_tests --lsp-answers`: resolve の答えの `detail` と `documentation` の読み（`lsp_resolved_item`）。
- `nib_tests --completion-face` の `CompletionResolveTests.cpp`: 名乗り（オンとオフ・`detail` を名乗らない）、落ち着くまで頼まない（選びを動かすたびに張り直し・送らず待たない・合図でその行だけ・飛んでいる間の合図は送らない・答えは欄だけを替え行と面の幅を動かさない・答えの後の 1 字で面の幅が変わらない・答えた行と `data` の無い行は張らない・同じ行を 2 度頼まない）、取り消し（選びが動いたら取り消す・遅れた答えは捨てる）、確定（答えの追加の編集を使い頼まない・飛んでいる同じ行を同じ予算で待つ・違う行は取り消して頼む・待ちの時間切れは確定の時の resolve と同じに数える）、誤りの答え（黙る・説明は頼み直さない・確定は頼んで import を入れる）と取り消された行の確定、列の世代（列の頼みで取り消す・列の頼みが飛ぶ間は頼まない・前の列の答えを新しい列に足さず、新しい行をまた待つ）、`resolveProvider` の無いサーバー（説明も確定も頼まない）、Vim の engine の面（Ctrl-n 2 回の行を頼み、確定は頼み直して import を 1 回だけ入れる）、面を閉じた後（取り消し・遅れた答えは何もしない）、待ちの頼みは次の意図に載らない、言語サーバーがオフ（張らない・送らない）。替え玉 `ScriptedLanguageServer` だけで、時計は読まない。
- `nib_tests --language-server`: `initialize` の名乗り。
- `nib_window_tests`: 窓のタイマーの番号 10 と 100 ms（`WindowTimerTests.cpp`）、後を追う段の順（`DeliveryStepsTests.cpp`）。
