# 採用案（下書き）: 履歴の 1 単位が編集の列を持てる作り（#2364・#2384・#2242・#2186）

採用: 案 C（設計席・2026-12-22）。段 1 は #2384。

2026-12-22・設計の下調べの席（Nibリナ）。設計席が読んで採用案を決めるための下書き。ADR の本文はまだ書かない（受理の後に起こす）。

- 照らした現物: `origin/main` の `7713fae5`。行の番号はこの版のもの。
- ビルド・試験・exe の起動・計測はしていない（文書だけの席）。数字は #2384 の本文と ADR 0148 の 2026-12-17 の追補の実測を引いた物。

## 0. 何を解きたいか（4 つの Issue の根は 1 つ）

履歴（`core::EditHistory`）の 1 単位は `core::Edit` 1 つ（連続した 1 区間の置き換え）で、離れた編集の列を持てない。

| Issue | 症状 | 根との関わり |
| --- | --- | --- |
| #2364 | 2 枠で、改行の数が変わる 1 つの編集（`J` `gJ` `:j`・行をまたぐ `VimReplaceRange`・行をまたぐ貼り付け）と、列を残していない単位（`.` `@` の再生・`:s///c`・矩形の INSERT の Esc が畳んだ単位）の `u` `Ctrl-r` で、もう 1 つの枠が区間の始まりへ飛ぶ | 単位が畳んだ 1 区間しか持たないので、区間の中の位置の行き先が決まらない |
| #2384 | 脇の表の単位（`FormattedUnit`）を引く照合 `formatted_unit_fits` が文書の長さに比例する（`:g/5/d` の `u` が +3〜4%） | 列が履歴の外の表にあり、「同じ単位か」を本文の比べで確かめている |
| #2242 | 複数のキャレット: 1 打鍵が離れた場所の編集の列になる | 今の形では列を 1 区間に畳むので、間の本文を全部写す |
| #2186 | ドラッグ & ドロップ: 1 回の移動が「消す ＋ 入れる」の離れた 2 編集 | 同上（採用案 `2026-12-10-drag-selected-text.md` の「既知の限界」m2） |

## 1. 今の作り（現物）と「1 単位 = 1 Edit」への依り方

### 1.1 core

- `Edit`（`src/core/Edit.hpp:13`）: `at`・`removed`・`inserted`・`restore` の 4 欄。`restore` は既定値なし（ADR 0052 の決定 1）。`operator==` は 4 欄。
- `HistoryUnit`（`src/core/HistoryUnit.hpp:12`）: `Edit edit` と `VimChange change`（ADR 0181 の決定 3・4）。`EditHistory` だけが作る。
- `EditHistory`（`src/core/EditHistory.hpp:71`・実装 `src/core/EditHistory.cpp`）:
  - 件は `shared_ptr<const HistoryUnit>`、256 件の塊の不変の列（ADR 0180 の決定 2・`kept_with` `EditHistory.cpp:126`）。積むたびに件を 1 つ `make_shared` する（打鍵の道も）。
  - `pushed(edit, boundary[, change])`（`:154`）: 末尾と区切りが同じなら `folded`（`:53`）で前の件に畳む。`coalesce` は `joinable`（削除なし・直後に続く打鍵）、`absorb` は `absorbed`（`:78`・INSERT の続き）。`separate` は新しい単位。空の Edit は畳まず必ず新しい単位（空の単位・ADR 0181）。
  - `bridged`（`:184`・#2128）: `<C-g>U` の左右で単位の外へ出た INSERT の打鍵を、間の元の本文を両側に付けて単位の端まで延ばす。**1 単位 = 1 連続区間であることを保つための継ぎ足し**。
  - `undo()` `redo()`（`:210` `:219`）は `Edit` を値で返し、`undone()` `redone()` が位置を 1 つ動かす。`applied(index)`（`:228`）は再生の畳みと整形の表が読む。
  - `revision()`（ADR 0137 の決定 2）は積む・畳む・戻す・やり直すで 1 増える。自動退避の帳面（`AutosavePlan.cpp:44` `:60`・`EditorControllerAutosave.cpp:280`）と LSP の版・キャレットの錨（`EditorController.cpp:349`）が読む。単位の中身の形には依らない。
  - `content_position()`（ADR 0181 の決定 4）は changed の単位の数。未保存の判定 `save_state_of`（`Document.hpp:63`）の 1 本。単位の中身の形には依らない。
  - `past_saved_only_units`（`:300`）は saved_only の空の単位を飛ばす。「空か」は `edit` の removed と inserted が空か（`silent_at` `:267`）で決める。
- もう 1 つの枠の写し（ADR 0148 の決定 9 と 2026-12-17 の追補）:
  - `offset_after_edit`（`src/core/EditAdjust.cpp:7`）: 区間の中の位置は `at` へ畳む。**#2364 の飛びはこれ**。
  - `offset_after_pieces` / `offset_at_piece`（`src/core/PaneOffsets.hpp:28` `:32`）: 列で写す。区間の中は相対の位置を保つ。
  - `offset_after_line_edit`（`PaneOffsets.hpp:40`）: 1 つの Edit を、前後の行の数が同じときだけ行ごとに読み直す。行の数が変わると `offset_after_edit` に落ちる（「行の対応が決まらない」）。

### 1.2 application

- `replace`（`src/application/EditorControllerEditing.cpp:556`）: 本文を置き換える 1 か所。`restore` を書く唯一の所（ADR 0052 の決定 2）。`Edit` を 1 つ作り、`pushed(edit, boundary, text)`（`:594`）・マーク・`'.`・構文の覚え・ミニマップ・LSP の didChange・もう 1 つの枠（`adjust_other_by` `:637`）・語の索引へ同じ `Edit` を配る。`EditLines`（`VimLineMarks` | `FormattingPieces` | `ReloadedBytes`）がマークともう 1 つの枠の写し方を選ぶ。
- 列の道（#2243）: `apply_pieces`（`EditorControllerFormatting.cpp:308`）が列を `spanned_pieces` で頭から尻までの 1 区間に畳み（**間の本文を removed と inserted の両方へ写す**）、`replace_pieces` で 1 回の `replace`、`remember_formatted_unit`（`:272`）が積んだ単位と列の形を脇の表 `formatted_units_`（`EditorController.hpp:3063`）へ残す。
- `FormattedUnit`（`FormattedUnit.hpp:29`）: `document`（退避番号）・`index`（履歴の位置）・`at`・`removed_length`・`restore`・`pieces`（`UnitPieces`・区間と入れた長さだけの可変長の数の列・本文は持たない）・`top`（`PiecesTop`）。
- `u` `Ctrl-r`（`undo_edit` `:1125`・`redo_edit` `:1173`）: 本文は畳んだ Edit を 1 回の `TextBuffer::replaced` で戻す。`formatted_unit_at(index, edit)`（`EditorControllerFormatting.cpp:373`）が表を文書と位置で引き、`formatted_unit_fits`（`:84`）で「同じ単位か」を区間の外の本文の比べで確かめる（**#2384 の O(文書の長さ)**）。合えば `follow_unit`（`EditorControllerEditing.cpp:668`）が列で枠とマークを写し、合わなければ表から外して畳んだ Edit で写す。
- 畳み直しの 3 か所（単位をまとめて 1 単位にする・ADR 0052 の決定 3）:
  - `merge_replayed_edits`（`EditorControllerVim.cpp:2147`）: `.` `@` の再生が積んだ単位を `covering_edit`（`:248`・再生の前後の**全文**を比べて違う所を覆う 1 つの Edit）で 1 単位に。
  - `merge_question_edits`（`:2197`）: `:s///c` の問いの間の単位を同じく `covering_edit` で 1 単位に。
  - `fold_block_into_insert`（`:1805`）: 矩形の INSERT の Esc が写した行を 1 行目の INSERT の単位と 1 つの Edit に畳む。列は「照合で外れる」ので表に残していない。
  - どれも列を捨てるので、`u` `Ctrl-r` はもう 1 つの枠を畳んだ区間で写す（#2364 の 3 つ目）。
- 空の単位 `push_empty_unit`（`EditorControllerEditing.cpp:704`）: Vim の印 `VimStep.change`（ADR 0181）が立ち本文に触れない鍵で、空の Edit の単位を積む。
- Vim の `u` `Ctrl-r`（`perform(VimUndo)` `EditorControllerVim.cpp:2215`・`perform(VimRedo)` `:2228`）: 単位の `restore` へキャレットを置く（ADR 0052 の決定 4・5）。`note_vim_undone` は単位の `at` の行を `'.` の行にする。

### 1.3 「1 単位 = 1 Edit」に依っている所のまとめ

| 依っている所 | 何に依るか | 列を持つと |
| --- | --- | --- |
| 本文の戻し（`undo_edit` `redo_edit`） | 1 回の `replaced`（O(P)・ADR 0183） | 区間ごとに `replaced` を呼ぶと O(区間の数 × P)。`:%s` の 10 万か所で破綻する（ADR 0183 の文脈: 8k piece で 6.8 s）。**本文は畳んだ 1 区間で戻すのを保つ**のが要る |
| `restore`（ADR 0052） | 単位に 1 つ | 単位に 1 つのまま（列の各編集には要らない） |
| `revision()` `content_position()` | 単位の数と印だけ | 影響なし |
| 空の単位・saved_only（ADR 0181） | `edit` が空か | 影響なし（列を持つ単位は空でない） |
| `absorbed` `coalesce` `bridged` | 前の件が連続 1 区間 | 列を持つ単位へは畳まない（今も列の単位は `separate`）。打鍵の道はそのまま |
| マーク・`'.`・LSP・構文・ミニマップ・語 | 1 つの Edit（畳んだ区間） | 今のまま畳んだ Edit を配ってよい（列で直すのはマークの `kept` と枠だけ・ADR 0148 の追補 6） |
| もう 1 つの枠 | 畳んだ区間 → 飛ぶ | 列で写す（#2364 の解） |
| 脇の表 `formatted_units_` | 位置と本文の照合 | 単位の中に列を持てば表も照合も要らない（#2384 の解） |
| oracle の fixture | 本文・キャレット・レジスタ・マーク | 1 枠では枠の写しを読まない。本文と `restore` を変えない限り影響なし |

## 2. 案

### 案 A: 単位が本文つきの編集の列（`std::vector<Edit>` 相当）を持つ

- 公開の形: `HistoryUnit.edit` を本文つきの列（重ならない区間・始まりの順・各区間の removed と inserted を持つ）に替え、`undo()` `redo()` は列を返す。畳んだ 1 区間は持たない。
- 触る呼び出し元（grep・`src/`）: `pushed(` の直呼び 5・`undo()` / `redo()` の直呼び 7（`history().undo()` 3・`history().redo()` 2・`perform(VimUndo/VimRedo)` と `fold_block_into_insert` の読み）・`applied(` 2・`Edit{` 65（`core::Edit{` 3 を含む・大半は `replace` の外の値の組み立てで残る）・`replace(` 33。単位の Edit を受け取る配り先（マーク・`'.`・LSP・構文・ミニマップ・語・穴埋め・`note_vim_undone`）が全部列を受ける形になる。tests は `.pushed(` 60・`.undo()` 34・`.redo()` 19。
- undo/redo: 区間ごとに戻すか、`TextBuffer` に「列を 1 周で当てる口」が要る（ADR 0183 の段 2 の塊の列と同じ所に手を入れる）。
- メモリ: 離れた編集の間の本文を写さないので、遠い 2 か所（#2186）・複数のキャレット（#2242）では今より大幅に小さい。`:%s` の 10 万か所では `std::string` が 20 万本になり、確保の数と欄の重さで今より大きい（今は 2 本）。
- piece table: 列を当てると piece が区間の数だけ増える（今も同じ数の差だけ増えるが、畳んだ形は inserted 1 本を add の列に足す）。
- 4 つの Issue: 全部が解ける（列が正本）。#2384 は表ごと消える。
- 壊れ得る約束: LSP の didChange の形（列なら contentChanges の列・送る順の規則が要る）・`'.` の位置・`covering_edit` の再生の畳み（列の合成が要る）・`Edit.restore` の書き手。oracle の本文は変わらないが、配り先の全部を作り直すので退行の面が広い。
- 評価: 正しいが一度に動かす面が広すぎ、打鍵の道（1 打鍵で `std::vector` の確保が 1 つ増える）と `:%s` の `u` に悪化の恐れがある。**単独では採らない**。

### 案 B: 単位は畳んだ 1 Edit のまま、列の形（本文なし）を単位の中に正式に持つ

- 公開の形: 件に `std::shared_ptr<const EditTrace> trace` を持たせる（実装は列の単位の件だけを `HistoryUnit` を基底に持つ `TracedUnit` で作り、`HistoryUnit` には詰め物の中の印 `traced` だけを足す・ふつうの件の大きさを変えない・2026-12-22）。`EditTrace` は今の `UnitPieces`（区間と入れた長さの可変長の数の列）と `PiecesTop` を core へ移した物。`EditHistory` に `pushed(edit, boundary, change, trace)` と、戻す・やり直す件の列を読む `undo_trace()` `redo_trace()`（`const EditTrace *` か `shared_ptr`）を足す。`undo()` `redo()` の `Edit` の意味は変えない。
- 触る呼び出し元: core は `EditHistory` の 2〜3 関数。application は `remember_formatted_unit`・`formatted_unit_at`・`formatted_unit_fits`・`forget_closed_formatted_units`・表 `formatted_units_` を消し、`replace` が `FormattingPieces` のときに列を `pushed` へ渡す 1 か所と、`undo_edit` `redo_edit` の `formatted_unit_at` の 2 か所を `undo_trace()` `redo_trace()` の読みに替える。`follow_unit` `each_unit_piece` `unit_offset` `unit_pieces` `unit_moves_lines` は引数の型を `FormattedUnit` から `EditTrace` に替えるだけ。tests は `BlockPanesTests.cpp:350` の `FormattedUnit` の直組み 1 か所。
- undo/redo: 本文は今のまま 1 回の `replaced`。列は件の中にあるので照合が要らず O(1) で引ける。
- メモリ: 列のある単位だけが列（1 編集に数バイト）を持つ。今の表は文書ごとに「その位置より後ろを捨てる」だけで実質ほぼ同じ物を残しているので、増えるのは「表が照合で外していた単位の分」だけ。ふつうの単位は件の大きさも確保の数も変わらない（実装では列の単位の件だけを `HistoryUnit` を基底に持つ `TracedUnit` で作り、見分けは詰め物の中の印 `traced`・空の `shared_ptr` の欄を足した最初の形は打鍵の道の件が 16 バイト増えて `nib_probe_expectations` の予算を越えた・2026-12-22）。
- piece table: 変わらない。
- 4 つの Issue:
  - #2384: 解ける（表と照合が消える・O(1)）。
  - #2364: 半分。列を作る道（`J` などに列を出させる・畳み直しの 3 か所が列をつなぐ）を足せば解ける（下の C の段 2・3）。
  - #2242 / #2186: 枠は正しく写るが、離れた編集の間の本文を removed と inserted に写す費用は残る（ドラッグの採用案の m2 のまま）。複数のキャレットで上と下に 1 つずつ置いて打つと、1 打鍵ごとに文書のほぼ全体を写すので、打鍵の基準（1 ms）を守れない。
- 壊れ得る約束: ほぼ無い（今の表が返していた列を件から返すだけ）。照合で外れていた場合（同じ位置に別の単位が積み直された）は件が違うので自然に別の列になる。`restore` `revision` `content_position`・空の単位は変えない。

### 案 C: B を入口に、段を分けて A の正しさへ進める（おすすめ）

列の形（区間と入れた長さ）は A の「本文つきの列」の骨格と同じなので、B で入れた `EditTrace` を育てて A に届かせる。本文は畳んだ 1 区間で戻すのを最後まで保ち、「間の本文を写さない」所（#2242 / #2186 の費用）だけを最後の段で別に解く。

1. 段 1（入れ替え。振る舞いは 1 形だけ 2026-12-17 より前の答えに戻る・下の 3 章）: B のとおり。列を件の中へ移し、脇の表と照合を消す。#2384 が閉じる。
2. 段 2（畳み直しが列をつなぐ）: `EditTrace` を「同時の列」の**順の列**（集合 1 つ = 今の `UnitPieces`・集合を順に当てる）にする。畳み直しの 3 か所（`merge_replayed_edits`・`merge_question_edits`・`fold_block_into_insert`）は、畳む単位の列（列が無い単位は自分の Edit を区間 1 つの集合として）を順につないで畳んだ単位に持たせる。`u` は集合を逆の順に、`Ctrl-r` は順に写す。#2364 の 3 つ目（列を残していない単位の `u` `Ctrl-r`）が閉じる。
3. 段 3（列を出す道を足す）: `J` `gJ` `:j`（`lines_joined` `src/core/VimStepOperators.cpp:1340` が行の全体を 1 区間で置き換えている）を、継ぎ目ごとの区間の列（行末の改行と次の行の字下げ → 空白 0〜2 個）を添えた形にし、もう 1 つの枠はその列で写す。行をまたぐ `VimReplaceRange`（`VimStepPut.cpp:324` `:350` `:419` の VISUAL の貼り付けなど）は、置き換える区間のうち変わらない頭と尾を除いた区間で写す（下の 6 章の限界）。#2364 の 1・2 つ目が閉じる。
4. 段 4（#2242 / #2186 の前提・設計の段で決め直す）: 単位の本文を「畳んだ 1 区間」から「区間ごとの本文の列」（A の形）に替え、本文の戻しは `TextBuffer` に足す「重ならない列を 1 周で当てる口」で O(P + 区間の数) にする（ADR 0183 の段 2 の塊の列の後が望ましい）。配り先（LSP・構文・ミニマップ・語・マーク・`'.`）に列の口を足す。これは #2242 の設計の段（ADR と採用案）と一緒に起こし、ここでは形の見当だけ置く。

## 3. おすすめと段の切り方

**おすすめは案 C。** 段 1〜3 で #2384 と #2364 を閉じ、段 4 は #2242 の設計の段に回す。#2186 の段 1 は今の形（遠くへ動かすと間を写す・既知の限界 m2）で先に入れてよく、段 1 の後は枠とマークが列で写る（今もドラッグは `apply_edits_per_piece` を通るので同じ）。

| 段 | PR の中身 | 受け入れ条件 | 試験の見当 |
| --- | --- | --- | --- |
| 1 | `UnitPieces` と `PiecesTop` を core の `EditTrace` へ移す・件に列（`TracedUnit` と印 `traced`）・`EditHistory` の `pushed`（列つき）と `undo_trace` `redo_trace`・脇の表と照合を消す・`follow_unit` 系の引数の型を替える。ADR 0148 の 2026-12-17 の追補 4 と ADR 0180 / 0181 に追補 | 振る舞いは次の 1 形を除いて変えない: 列のある単位（補完の追加の編集の `absorb`・矩形の `c` `A`）へ INSERT の打鍵が畳まれ、差し引きで元の Edit と同じ形に戻った単位（例: `i` の直後に補完を確定して auto-import の行が増える → `x` → BS → Esc → 2 枠で `u`）は、前の作りは照合が通って列で写し、段 1 は畳んだ 1 区間で写す（2026-12-17 より前の答え・段 2 で直す・打鍵の道で本文を比べ直さない）。`:s///c` が 1 か所だけ置いた単位は列を引き継ぐ（#2384 のレビュー 1）。`--block-panes` の全件（乱数の 200 回の往復を含む）・整形・`CommentTests` `RetabTests` の 2 枠の契約・`--edit-history` 系の性質の試験が不変。新しい性質: 列は `undone` `redone` `sealed` `revised_beyond` を通っても件に付いたまま・同じ位置へ別の単位を積むと前の列は見えない・畳んだ（`coalesce` `absorb`）件は列を持たない | `nib_tests --block-panes`・`--edit-history`・`--edit-history-property`・整形と通常モードの列の編集の scope。`u` の再計測（下の 4 章） |
| 2 | `EditTrace` を集合の順の列へ・畳み直しの 3 か所が列をつなぐ・`u` は逆の順に写す | 再生（`.` `3.` `@a` `5@a`）・`:s///c`・矩形の `I` `A` `c` の Esc の後の `u` `Ctrl-r` で、もう 1 つの枠が区間の中で飛ばない（行まで一致・長さの変わらない物は桁まで）。列のある単位（補完の追加の編集の `absorb`・矩形の `c` `A`）へ INSERT の打鍵が畳まれ、差し引きで元の Edit と同じ形に戻った単位の `u` `Ctrl-r` も列で写す（段 1 が 2026-12-17 より前の答えに戻した形）。1 枠の fixture は全件不変 | `--block-panes` に再生と `:s///c` と矩形 INSERT の往復の組・乱数の往復に「2〜4 個の編集を再生で畳む」形を足す |
| 3 | `J` `gJ` `:j` と行をまたぐ `VimReplaceRange` が列を添える・`EditLines` に「マークは行の規則・枠は列」の組を足す | `J` の後・`u` の後・`Ctrl-r` の後で、つないだ 2 行目以降に居た枠が同じ字の上に残る。マークと `'.` は今の答えのまま（oracle の fixture 全件不変） | `--block-panes` に `J` `3J` `gJ` `:j` `:g/x/j`・CRLF・字下げの深い行・貼り付けの組 |
| 4 | （#2242 の設計の段で決める） | — | — |

**最初の段はほぼ振る舞いを変えない入れ替えにできる（2026-12-22 の独立レビューで 1 形の例外が分かった・上の表の段 1 の行）。** 今の表が返す列と、件に持たせる列は、照合が通る限り同じ物で、照合が外れる形（戻した後に同じ位置へ別の単位）は件が別なので列も無い。答えが変わり得るのは「照合が偶然に通っていた別の単位」だけで、今の照合は区間の外の本文と長さまで比べるのでその形は試験に無い（あれば今の方が誤り）。

段 1 で決めておく事（内部の形・問いではない）:
- `EditTrace` は `shared_ptr<const>` で件に持つ（件の写しで列を写さない・ADR 0085 / 0180 と同じ）。
- 列を渡すのは `replace` が `FormattingPieces` を受け、`vim_end_of_line_kept` で区間と本文が変わらなかったときだけ（今の `remember_formatted_unit` の条件 `EditorControllerFormatting.cpp:276-282` と同じ）。
- `bridged` と `absorbed` は列のある件へ畳まない（今も列の単位は `separate` で積み、続く打鍵は新しい単位）。

## 4. 速さ

- **打鍵の道**: 1 打鍵の `pushed` は今も件を 1 つ `make_shared` する（`EditHistory.cpp:164` `:171`）。段 1 でふつうの件は大きさも確保の数も変えない（列の単位の件だけを `TracedUnit` で作り、`HistoryUnit` には詰め物の中の印 `traced` だけを足す・`nib_probe_expectations` の `keystroke-cost` の予算が 1 バイトの増えも縛る）。打鍵の基準（QLT-014 の 8 本）は設計席が静かな機械でまとめ枝で測る。段 2・3 も打鍵の道（`coalesce` `absorb`）には列を作らない。
- **`u` `Ctrl-r`**: #2384 の残り（`:g/5/d` の `u` 1 枠 54.7 → 56.9 ms・2 枠 55.3 → 57.2 ms・+3〜4%）のうち照合の分が消え、列の読みの分だけが残る見込み。測り直しは #2243 と同じ道具（`D:/NeNeNib/temp/2243/probe.cpp` の `cost` を Release で・比べは `cost.py`・54 万行約 16 MiB・`:%s/foo/FOOO/` `:g/5/d` `gg>G` × 1 枠 / 2 枠・前 = 段 1 の起点の main と交互に 5 回の中央値と最小値・負荷を測る前に数回読む・ほかのセッションが止まっている時に）。照合の分だけを分けたいときは、段 1 の枝で `formatted_unit_fits` を残したまま呼ぶだけの版を作って 3 者で比べる（記録だけ）。
- **段 2**: 再生の畳みは今も `covering_edit` が前後の**全文**を写して比べている（`EditorControllerVim.cpp:2157` の `text.text()` と `state_.text().text()`）。列をつなぐ費用は再生した単位の列の長さに比例し、全文の写しより小さい。全文の写し自体は別の穴（下の 6 章）。
- **段 4**: 列を 1 周で当てる口が `replaced` の O(P) を増やさない形でなければ採らない（`replace-all-100000-after-{1,8000}-pieces` の probe で比べる）。

## 5. hide への問い

**問いは無い**（段 1〜3 は内部の形で、使う人に見えるのは「2 枠でもう 1 つの枠が飛ばなくなる」ことだけ。飛ばない形は #2364 と ADR 0148 の追補で既に決まっている）。仕様（SPECIFICATION.md の D 番号）と食い違う所は見つけていない。

段 4 で使う人に見える事（複数のキャレットの undo の 1 単位・ドラッグの undo）は #2242 / #2186 の設計の段の問いで、#2186 は「1 回の移動は undo 1 回」と既に書いてある。

## 6. 限界と、調べ切れなかった所

- **行をまたぐ貼り付けの「正しい行き先」**: VISUAL の貼り付け（`VimStepPut.cpp:324` `:350` `:419`）は選択を消して入れるので、消した選択の中に居た枠の位置は本文ごと無くなる。頭と尾の同じバイトを除いても残る区間の中は畳むしかない。Vim の 2 窓（`:split`）で同じ操作をしたときの他の窓のカーソルを実測していない（oracle は 1 窓）。段 3 の最初に probe で確かめ、Vim と違う所だけ問いにする。
- **`J` の列の形**: `joined_text`（`VimStepOperators.cpp:1311`）が空白を何個入れるか（`join_spaces`）と、字下げを落とす長さは engine が知っている。列を engine に出させるか、controller が前後の本文から継ぎ目を引くかは段 3 で決める（engine に出させる方が「1 本」になる）。
- **段 2 の写しの細部**: 今の `offset_at_piece` は区間の中の位置を「入れた本文の最後の字の頭」で止めるのに入れた本文の字を読む。順の列の 2 つ目以降の集合の入れた本文は、畳んだ単位の inserted からは切り出せない（後の集合に書き換えられ得る）。長さだけで写して最後に今の本文で Vim の 1 文字の頭へ寄せる形を見当にしているが、今の規則と同じ答えになるかは確かめていない（乱数の往復で確かめる）。
- **再生の畳みの全文の写し**: `merge_replayed_edits` と `merge_question_edits` は `covering_edit` に前後の全文（`TextBuffer::text()`）を渡している。巨大な文書の `.` の費用として別に測る価値があるが、ここでは測っていない（Issue は切っていない）。
- **段 4 の形**: 「列を 1 周で当てる口」と配り先（LSP の contentChanges の順・構文の覚え・ミニマップ・語の索引）の作りは見当だけで、ADR 0183 の段 2 との順も決めていない。
- 呼び出し元の数は `grep -F` の字面の数（`src/` と `tests/`）で、同じ名前の別の関数を含み得る。段 1 の実装の席が現物で数え直す。
