# ADR 0205 — 自分で登録するスニペットは、設定の隣のフォルダを型のある port で補完の面を最初に開くときに 1 回だけ読み、手で開いた面の候補と prefix ＋ Tab から、言語サーバーのスニペットと同じ穴埋めの 1 本で入れる

- 状態: 提案（実装の席・2026-12-11。設計席の依頼書 `D:/NeNeNib/briefs/20261211/user-snippets-stage1.md` の決めを書き、読みの時機（決定 5）だけは依頼書の (b) をやめた形で実装した。設計席の確認を待つ）
- 日付: 2026-12-11
- Issue: #2264（段 1）
- 前提: ADR 0004 / 0062（worker 1 本・型のある port・`WorkCompleted`）/ 0060 の決定 8（静かな道・契約 `verify_quiet_paths`）/ 0170（`features=` とスイッチ）/ 0190（補完の面）/ 0200 の 2026-12-11 の追補（#2258・スニペットの穴埋め `insert_snippet`）/ 0123（`ui_text`）/ 0135（設定の置き場）
- 規則: ARC-001 / ARC-003 / ARC-007 / ARC-010、CPP-002 / CPP-005 / CPP-011、CNF-016

## 文脈

#2258 で言語サーバーが返すスニペット（`$1` `${1:既定}` `$0`）を穴埋めで入れられるようになった。使う人が自分の形を登録して、言語サーバーが無くても同じ穴埋めで入れたい（施主の決め・依頼書）。形式は VS Code のスニペット（JSONC）をそのまま読む。

## 決定

1. **置き場**は設定と同じ親の `snippets`（`%LOCALAPPDATA%/NeNeNib/snippets`・`beside_local_settings("snippets")`）。置き場の名前は adapter の `local_snippet_directory()` の 1 か所。
2. **フォルダは作らない。** 作るのは F1 の操作「スニペットのフォルダを開く」（`open_snippet_folder`・鍵なし・両方のモード）の 1 か所で、無ければ作ってからエクスプローラーで開く（worker の仕事の中の STA で `ShellExecuteExW`・`LinkOpenCall` と同じ形）。失敗は 1 行の知らせ。
3. **読む物**は `<言語>.json`（言語は `core::lsp_language_id` の名前・ファイル名の幹を ASCII の小文字にして比べる）と `*.code-snippets`（各項目の `scope` が言語の列・無ければすべての言語）。各項目で読むのは `prefix`（文字列か文字列の列・空は落とす）・`body`（文字列か行の列・行の列は `\n` で繋ぐ）・`description`（無ければ項目の名前）だけで、ほかの欄（`include` `exclude` `isFileTemplate` など）は読まずに無視する。JSONC は純関数 `json_of_jsonc` の 1 本で JSON に写してから既存の `parse_json` で読む（`//` と `/* */` のコメントと、`}` `]` の前の末尾の `,` を空白に変える・文字列の中は 1 バイトも変えない・長さは変えない・BOM は空白）。性質の試験（決まった種の列で作った JSON にコメントと末尾の `,` を足して、同じ値に読める）を置く。
4. **上限と壊れたファイル**: 1 ファイル 1 MiB（adapter が読む前に大きさで断る）・ファイル 64 個（名前のバイトの順で先の 64・65 個目を名指しして知らせる）・スニペットは全部で 2048 個（越えた所のファイルを名指しし、後のファイルは読まない）・1 つの `body` は 64 KiB（その項目を飛ばす）。JSON として読めない・一番外がオブジェクトでない・読めない（共有違反・ディスクでない）ファイルは、そのファイルだけを飛ばす。形の違う項目はその項目だけを飛ばし、ファイルごとに数を 1 行。知らせは読んだときの 1 回だけで、最初の 1 件と残りの数を 1 行（`ui_text` の 3 言語・ファイルの名前は 1 行の上限で切る）。設定・保存・ほかのファイルには響かない。読みの本体（`user_snippet_book`）は core の純関数で、adapter は名前の列とバイト列を渡すだけ。
5. **読む時機**は、補完の面を最初に開く要求（手で開く `OpenCompletion` と、言語サーバーの trigger の自動の面の両方・`start_completion` の 1 か所）と、F1 の操作「スニペットを読み直す」（`reload_snippets`・鍵なし・両方のモード）だけ。読みは `SnippetPort::request()` を worker へ投げ、結果は `WorkCompleted` の `collect()` で採る（読みを頼んでいなければ口を呼ばない）。読みの途中の読み直しは重ねず、届いた古い結果を捨ててもう 1 回読む。ファイルの見張りはしない。
   - 依頼書の (b)（`snippettab` がオンで Tab が押され、キャレットの前が語で、面も穴埋めも無いときに、まだ読んでいなければ読む）は**採らなかった**。契約 `verify_quiet_paths` は「起動・開く・切り替え・保存・打鍵の道で port を呼ばない」で、ADR 0060 の決定 8 の文は「打鍵では読まない・書かない」。通常モードの Tab は `ShiftIndent`・Vim の INSERT の Tab は `VimKeyPress` で、どちらも言語サーバーがオフの打鍵の道にある。(b) の 1 回はこの「打鍵」に当たると判断した。
   - 代わりの限界: 起動の後、面を 1 回開くか読み直しを選ぶまでは prefix ＋ Tab が効かない（Vim の使う人は Ctrl+Space の面を開かないので、読み直しを選ぶまで効かない）。見立て: 起動画面の履歴と同じく、**最初の frame の合図 `FirstFramePresented` で 1 回だけ読む**のが良い（合図は使う人の操作でなく、契約の「起動の道」には起動画面の読みの前例 `start_lists().requests() == 1` がある）。契約の文と試験を 1 行改めることになるので、設計席の決めを待つ。
6. **変数**は文書とキャレットの行から引ける純な値だけ: `TM_FILENAME` `TM_FILENAME_BASE` `TM_DIRECTORY` `TM_FILEPATH` `TM_LINE_NUMBER` `TM_LINE_INDEX` `TM_CURRENT_LINE`（行が 64 KiB を越えれば空）`TM_SELECTED_TEXT`（いつも空・選択があれば展開しない）。値が空の変数は値の無い変数と同じに既定の字を使う。値は平文として入れ（`$` `}` を印に読まない）、`${NAME:既定}` の既定の字とその中の場所を捨てる。文法は `lsp_snippet(snippet, variables)` の 1 本（値の無い呼び出しは #2258 と 1 バイトも変わらない）。日時・クリップボード・乱数・変数の書き換え・選択肢は入れない（core は時刻と乱数に触れない）。
7. **面の見せ方**: 手で開いた通常モードの面だけに、読んだ順で出す。並びは言語サーバーの候補 → 自分のスニペット → 本文の語（`completion_entries(server, snippets, words)`）、印は `s`（`CompletionSource::user_snippet`）。打鍵の trigger で自動に開いた面（VS Code のスニペットの提供者も trigger 文字を持たない）と Vim の Ctrl-n の面には出さない。確定は面を開いたときに借りた読んだ列（`shared_ptr`）から変数の値つきで読み直し、`insert_snippet` と同じ穴埋めの 1 本（`insert_read_snippet` → `insert_placed_snippet`）で入れる。言語サーバーが無くても入る。
8. **Tab の順**: 面（`take_completion_key`）→ 穴埋めの場所（`snippet_tab_took`）→ prefix の展開（`snippet_prefix_took` / `vim_snippet_prefix_took`）→ 字下げ（通常モード）／Tab の字（Vim）。prefix はキャレットの前の語（`completion_word_start` の 1 本）と大小まで同じものだけで、言語が当たるもののうち読んだ順で最初の 1 つ。面が出ている・穴埋めの途中・選択がある・読んだスニペットが無い（入口の 1 分岐で抜ける）ときは展開しない。
9. **スイッチ**は `features=` の `snippettab`（通常モード・既定オン）と `snippettabvim`（Vim の INSERT・既定オフ）。どちらも `:set` と設定の面に載る。Vim の録画中・再生・`:normal!`・IME の変換中・`map` の待ち・engine が次の鍵を待つ間は展開しない（再生・`:normal!`・IME の確定の鍵は打った鍵の入口を通らない）。
10. **入れないもの（段 1）**: ファイルの見張り・`include` / `exclude`・変数の書き換え・選択肢・日時の変数・スニペットを書く画面・Emmet の飛び先。

## 強制

| 何を | どう守るか | 状態 |
|---|---|---|
| 打鍵・開く・切り替え・保存の道でスニペットのフォルダに触れない | 契約 `verify_quiet_paths`（`snippets().touches() == 0`）と `--user-snippets` の「打鍵と Tab は読みを頼まない」 | active |
| JSONC の前処理が値を変えない | `--user-snippets` の性質の試験（300 の種） | active |
| 上限・壊れたファイル・言語の振り分け | `--user-snippets`（core）と `nib_adapters_snippets`（本物のフォルダ・MAX_PATH を越える経路・共有なしで開いたままのファイル・無いフォルダ） | active |
| 画面の文 | CNF-016（3 列の同じ位置） | active |
| フォルダをエクスプローラーで開く道 | 窓を出すので試験では呼ばない（設計席の実機の確かめ） | planned |

## 結果

- 良い点: 言語サーバーの無い言語でも自分の形を穴埋めで入れられる。読む口は 1 本で、静かな道に触れない。
- 悪い点: 決定 5 の限界（起動の後、面を開くまで Tab で展開しない）。`body` の行頭の `\t` は字下げの単位に写さない（VS Code は写す）。記号の prefix（`!` など）は語の頭の決め方の外なので Tab では展開しない（面からは選べる）。
