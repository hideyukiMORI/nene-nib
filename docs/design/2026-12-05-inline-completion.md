# インライン補完（ゴーストテキスト）と打鍵で開く補完 — hide に決めてもらう材料

- 日付: 2026-12-05
- Issue: #2137
- 書いた席: 設計の下ごしらえの席（文書だけ・製品のコードは変えていない）
- ADR の下書き: [ADR 0200](../adr/0200-inline-completion-ghost-text-and-typed-completion.md)（状態は「提案」）

hide の言葉は「IntelliSense、インライン補完、ゴーストテキストを実装したい」（2026-12-05）だけで、範囲は決まっていない。
この文書は、hide が短い時間で決められるように、**何を決めるか → おすすめ → 理由 → 細かい調べ**の順に書く。
最後に「hide に聞くこと」を番号つきで置く。

---

## 1. 先に結論（おすすめ）

| 段 | 何が見えるようになるか | おすすめ | 既定 |
|---|---|---|---|
| **段 1** ゴーストテキスト | 補完の一覧が出ている間、**Tab で入る候補の残りを、キャレットの後ろに薄い字で見せる**（例: `std::vec` と打つと、後ろに薄く `tor`）。新しい鍵は無い。見えている字は「いま Tab を押したら入る字」と同じ | **最初にやる** | オン（一覧が出ている間だけ・設定で消せる） |
| **段 2** 打ち始めで一覧が開く（IntelliSense） | 言語サーバーが動いている文書で、**名前を打ち始めたら**一覧が自動で開く（今は `.` `->` などの合図の字だけ）。VS Code・Visual Studio の既定と同じ | 段 1 の後 | 通常モードはオン、Vim の INSERT はオフ（設定で入れる） |
| **段 3** 一覧の中身を増やす | 選んだ候補の説明の欄（`completionItem/resolve`）・自動の import（`additionalTextEdits`）・確定の字（commit characters） | hide が選んだ物だけ | — |
| 段 4（保留） | AI の言語サーバー（GitHub Copilot の language server など）の「行の続きの提案」（LSP 3.18 の `textDocument/inlineCompletion`） | **今は入れない**。入れるなら別に決める | オフ |

**ゴーストの出どころは「一覧のいちばん上（か選んだ）候補の残り」（案 a）をおすすめにする。** 理由は 4 つ:

1. **今のサーバーの答えだけで出来る。** 新しい要求も、新しいサーバーも要らない。clangd・pyright・gopls・rust-analyzer・typescript-language-server のどれでも出る。
2. **新しい鍵の決まりを作らない。** 合図の字で自動で開いた一覧では、Tab は「選んでいなければいちばん上の候補で確定」とすでに決まっている（D110）。ゴーストはその「Tab で入る字」を先に見せるだけなので、Vim の INSERT の Tab・`map`・録画・`.`・undo の決まりを 1 つも変えない。
3. **段 2 の怖さを和らげる。** 名前を打ち始めて一覧が開くと「Tab を押したつもりが候補が入った」が起き得る。ゴーストが出ていれば、押す前に何が入るかが見える。
4. **ネットワークの約束を変えない。** アプリ自身は通信しない（`PRIVACY.md`）。案 a は今のサーバーとのやり取りの中だけで閉じる。

---

## 2. いま在る物（現物で確かめた）

| 物 | 今の形 | 出どころ |
|---|---|---|
| 一覧を手で開く | 通常モード Ctrl+Space（2 つ目の鍵 Ctrl+I・D104）、Vim の INSERT Ctrl-n / Ctrl-p（ADR 0169） | ADR 0190 決定 5・追補 #1851 |
| 一覧が自動で開く | 言語サーバーが動いている文書で、サーバーの `triggerCharacters`（`.` `->` `::` など）を打ったときだけ。通常モードと Vim の INSERT の両方（D109）。入口は `typed_for_language` の 1 本、照合は `open_triggered_completion` | `EditorControllerCompletion.cpp`・ADR 0190 追補 #1962 |
| 打ちながら絞る | 在る。一覧を開いた後は手元で接頭辞で絞り直す（打つたびに要求し直さない。`isIncomplete` のときだけ出し直す） | ADR 0190 決定 1 |
| 確定の鍵 | 手で開いた一覧: Enter / Tab（通常モード）、Ctrl-y / Ctrl-n で即時（Vim）。自動で開いた一覧: クリック・Tab（選んでいなければ先頭）・Enter（選んだときだけ）（D110） | ADR 0190 追補 #1971 |
| ↑↓ | Vim の INSERT でも一覧が出ている間は候補を選ぶ（D111） | ADR 0190 追補 #2024 |
| 一覧の右の補足 | サーバーの `detail` を右に添える。`documentation`（長い説明）は出さない | `CompletionEntry`・ADR 0190 決定 4 |
| 名乗っている能力 | `completionItem.snippetSupport=false`・`documentationFormat=["plaintext"]` だけ（`resolveSupport` `commitCharactersSupport` `insertReplaceSupport` `labelDetailsSupport` は名乗っていない） | `text_document_capabilities`（`EditorControllerLanguageServer.cpp`） |
| 読んでいる欄 | `label` `kind` `detail` `sortText` `filterText` `insertText` `textEdit`（insert の範囲）・`insertTextFormat=2` は印を外した平文 | `LspAnswers.cpp` |
| IME | 変換が始まると一覧を閉じる（`ComposeText`）。変換中は開かない | ADR 0169 決定 4・ADR 0190 追補 #1962 決定 4 |
| 録画・`.`・undo | 自動の一覧から確定した語は打った字として録画に入る。確定は INSERT の undo の 1 単位の中 | D110・ADR 0190 追補 #1971 決定 5 |
| ゴーストテキスト | **無い** | — |

## 3. 「IntelliSense」として足りない物の棚卸し

VS Code の既定の補完と比べた表（○ 在る・△ 一部・× 無い）。

| 機能 | Nib | 補足 | 段の案 |
|---|---|---|---|
| 合図の字（`.` など）で開く | ○ | D109 | — |
| 名前を打ち始めたら開く（VS Code の quick suggestions） | × | 今は合図の字だけ | 段 2 |
| 打ちながら絞る | ○ | 手元の前方一致。VS Code のような飛び飛びの一致（`gf` で `getFoo`）は無い | 段 3 の候補（聞かない・小さい） |
| ゴーストテキスト | × | | 段 1 |
| 選んだ候補の説明の欄（`completionItem/resolve`・`documentation`） | × | `detail` の 1 行だけ。ADR 0190 の限界 | 段 3 |
| 確定の字（commit characters・`.` `(` を打つと確定してからその字） | × | 名乗っていない | 段 3 |
| 自動の import（`additionalTextEdits`） | × | ADR 0190 の限界。clangd の `#include` 足し・TypeScript の import 足しはこれ | 段 3 |
| スニペットの跳び先（`${1:x}` を Tab で巡る） | × | **施主決定 D70「スニペットは入れない」**。今は印を外した平文で入れる | 入れない（D70 のまま） |
| 名前の横の型など（`labelDetails`） | × | | 段 3 の候補 |
| 古い関数の打ち消し線（`tags: Deprecated`） | × | 構文の色の D126 Q5 と同じ見せ方が使える | 段 3 の候補 |
| 引数の情報 | ○ | ADR 0191 決定 6（`(` `,` で札） | — |

README には補完の「既知の制限」の節は無く、限界は ADR 0190 の「結果」の行（`additionalTextEdits`・`resolve`・スニペットの跳び先・マウスの hover など）にまとまっている。

## 4. ゴーストの出どころの 3 案

| 案 | 中身 | 費用 | 約束との関係 | 判定 |
|---|---|---|---|---|
| **a. 一覧の候補の残り** | 一覧が出ている間、Tab で入る候補（選んでいなければ先頭・選べばその行）の「打った字の後ろの残り」を見せる | 小さい。要求は増えない。描画の道を 1 つ足すだけ | どれも変えない。言語サーバーがオフでも Ctrl+Space の一覧（本文の語）で出る | **おすすめ** |
| b. LSP 3.18 の `textDocument/inlineCompletion` | サーバーが「行の続き」を返す。AI の補完はほぼこれ | 大きい（下の 4.1） | アプリは通信しないが、サーバーが通信する。言語ごとに 1 本の決まりを変える | 今は入れない |
| c. 開いている文書の語（サーバー無し） | 打っている語の続きを本文の語の表（ADR 0169 の `WordTable`）から推して見せる | 中くらい。**言語サーバーがオフの打鍵の道に処理を足す** | D60（オフの速さ）・D67（使っていないときの打鍵の道に分岐を足さない・既定オンは +1% まで）に当たる | 入れない（Ctrl-n と Ctrl+Space で足りる） |

### 4.1 案 b を今入れない理由（確かめた事と推測を分ける）

確かめた事:

- LSP 3.18 は公開済みの版で、`textDocument/inlineCompletion` は 3.18.0 で入った。client の能力は `textDocument.inlineCompletion`、サーバーの能力は `inlineCompletionProvider`。問いの文脈 `triggerKind` は `Invoked`=1 / `Automatic`=2、`selectedCompletionInfo`（一覧で選んでいる候補の範囲と字）を添えると、答えはその字を伸ばす形になる。答えの `insertText` は文字列かスニペット（`StringValue`）、`range` は 1 行の中、`command` は確定の後に走らせる（[LSP 3.18 の仕様](https://microsoft.github.io/language-server-protocol/specifications/lsp/3.18/specification/)・[inlineCompletion の節](https://github.com/microsoft/language-server-protocol/blob/a1766bb2c70bb8e847a22ca99f933047716d9a64/_specifications/lsp/3.18/language/inlineCompletion.md)）。
- GitHub Copilot の language server（npm の `@github/copilot-language-server`・`--stdio`・Node.js 20.8 以上か、版ごとに出ている各 OS の単体の実行ファイル。Windows の物の名前は README に無く、確かめていない）はこの要求を話すが、**標準の外の手順が要る**: `initializationOptions` の `editorInfo` / `editorPluginInfo`、サインインの `signIn` → 表示した `userCode` → `workspace/executeCommand` でブラウザを開く（`window/showDocument` か OS の開く命令）、通知 `textDocument/didShowCompletion` `didPartiallyAcceptCompletion`、問いへの独自の欄 `textDocument.version` `formattingOptions`（[README](https://raw.githubusercontent.com/github/copilot-language-server-release/main/README.md)）。使うには GitHub の Copilot の契約（無料の枠を含む）が要る。
- いまの Nib は言語ごとにサーバーを 1 本だけ起こす（`lsp.<language>.command` は 1 行・ADR 0160 決定 7 / 10、1.2.0 で言語ごと）。Copilot を `lsp.cpp.command` に書くと clangd の代わりになり、診断・定義・名前の変更が消える。**両方使うには「言語ごとに 2 本目のサーバー」を足す設計の変更が要る。**
- `PRIVACY.md` は「設定に書いた命令のプログラムを起こし、名前のある文書の中身を標準入出力で渡す。そのプログラムが何をするかはそのプログラム次第」と書いている。アプリ自身が通信しない約束は、案 b でも字の上では変わらない。

推測（確かめていない）:

- Copilot 以外で `inlineCompletion` を話すサーバーは、AI 系（duo-lsp・tabby-agent など）がほとんどで、clangd・pyright・gopls のような言語のサーバーが話す例は見つからなかった。言語のサーバーだけを使う人には、案 b は何も出さない見込み。
- Copilot のサインインの道（コードを見せてブラウザを開く）を Nib の画面に作ると、Store の説明で「通信しない」と並べたときに誤解を招きやすい。

よって案 b は、hide が「AI の補完を Nib で使いたい」と決めたときに、**2 本目のサーバーの設計と一緒に**別の ADR で扱う（hide に聞くこと 5）。

## 5. 描画の案

ゴーストは本文ではない。保存にも undo にも入らず、絵だけに出す。

| 案 | 形 | 良い点 | 悪い点 |
|---|---|---|---|
| **R1. 行末に別の字組みを重ねる** | キャレットが行の終わり（後ろが改行だけ）のときだけ、その行をいつもどおり描いた後に、キャレットの x からゴーストの小さな字組みを 1 つ描く | 本文の字組み（`BodyTextLayouts`）・保持した字形・構文の色・飾り（インデントガイド・不可視文字・括弧の色）・選択・検索・位置の解決を 1 つも変えない。1 打鍵の費用は小さな字組み 1 つ | 行の途中（後ろに字がある所）では出ない |
| R2. 表示文字列に差し込む（IME と同じ道） | IME の差し込み行（`ComposedLine`）を一般にして、キャレットの位置にゴーストを差し込んだ表示文字列を作る | 行の途中でも出る（VS Code と同じく後ろの字が右へずれる） | 今の IME の差し込み行は飾り（インデントガイドなど）・選択・検索の当たりを描かない（ADR 0193 決定 14）。IME は変換が短いので許されているが、ゴーストは一覧が出ている間ずっと出るので、同じ形だとキャレットの行の飾りが打つたびに消えて点滅して見える。飾りと選択の区間をずらす仕事が要る |

**おすすめは R1 を段 1 に。** 打っている所はたいてい行末で（括弧を自動で閉じる機能 autopairs は Nib ではまだ予定・README の Planned）、行の途中で出ないことの損は小さい。R2 は hide が試して「行の途中でも欲しい」となったら後の段で足す。

そのほかの決め:

- **色**: `core::Palette` の `muted`（今のトークン・どのテーマでも本文の色と背景の色の中間から導出される・`ThemeDerivation.hpp`）。トークンは足さない（全テーマに値を決める仕事が出ない）。斜体などの書式は付けない。
- **折り返し**: 本文の欄の右端で切る（次の画面行へ折り返さない）。
- **格子表示・巨大な行**: 出さない（IME の差し込みと同じく、格子の升の数え方を変えない・ADR 0140）。
- **2 分割**: 操作中の枠だけに出す（補完の一覧と同じ）。
- **複数行の候補**: 最初の行だけを見せる。
- **出さないとき**: 候補の入る字が打った字で始まらない（大小が違う・`textEdit` が打った所より前を置き換える）なら出さない。Tab で入る字と見えている字が食い違う形は作らない。
- **IME**: 変換が始まると一覧が閉じるので、ゴーストと IME は同時に出ない（今の決まりのまま）。
- **速さ**: 一覧が閉じている間は何も足さない。言語サーバーがオフの打鍵の道（8 本のゲート・D60）は変わらない。一覧が出ている間の 1 打鍵に小さな字組み 1 つ（`BodyTextLayouts` の保持には入れない・入れると現在の frame の枠を食う）。任意のベンチ `completion-ghost-single-key` を足して PR に記録する。

## 6. 鍵（受け入れる・断る）

段 1（案 a）は**新しい鍵を作らない**のがおすすめ。ゴーストは「いま押したら入る字」を見せるだけ。

| 鍵 | 通常モード（D82） | Vim の INSERT |
|---|---|---|
| Tab | 今のまま確定（ゴーストの字が入る） | 自動で開いた一覧では今のまま確定（D110・`map` より確定が先）。手で開いた一覧（Ctrl-n）は選ぶたびに本文へ入るので、ゴーストは出ない |
| Enter | 今のまま（自動の一覧は選んだときだけ確定） | 今のまま（D110） |
| → / End | **ゴーストを入れない**（Windows の標準のキャレットの動き。一覧は今の決まりで閉じ、ゴーストも消える） | 同じ（Vim の `<Right>` `<End>` のまま） |
| Esc | 一覧とゴーストを閉じる | 今のまま NORMAL へ（一覧とゴーストは消える） |
| 打ち続ける | 絞り直して、ゴーストも新しい先頭の残りに変わる。語の字でない字で一覧が閉じれば消える | 同じ |
| ↑↓ | 選んだ行の残りに変わる | 同じ（D111） |

VS Code の「→ や Ctrl+→ で一語ずつ受け入れる」は案 b（行の続きの提案）向けの鍵で、案 a には要らない（推測ではなく、案 a の残りは 1 語なので一語ずつの意味が無い）。

段 2（名前を打ち始めて開く）で気を付ける所:

- 一覧が開いている間の Tab は確定なので、名前を打った直後の Tab（揃えの Tab）が候補を入れ得る。VS Code・Visual Studio も同じ振る舞いで、ゴーストが見えていれば押す前に分かる。候補が打った字と同じ綴りなら、今の決まりで Tab はふつうの Tab として通る。
- Vim の INSERT で名前を打つたびに一覧が開くのは Vim に無い振る舞い。D109 は合図の字だけを決めたので、Vim の INSERT での広げ方は hide に聞く（聞くこと 3）。おすすめは「Vim の INSERT は既定オフ・設定で入れられる」。
- コメントと文字列の中では開かない（VS Code の既定と同じ・Nib の字句器の役割で分かる）。
- 要求は「語の頭を打ったとき」に 1 通だけ出し、以後は今の形で手元で絞る（打つたびに要求しない・ADR 0190 決定 1）。

## 7. hide に聞くこと

1. **順と範囲**: 段 1（ゴースト・案 a）→ 段 2（打ち始めで開く）の順でよいか。段 4（AI のサーバー）は今は入れない、でよいか。
   おすすめ: はい。
2. **ゴーストの既定と見え方**: 既定オン（一覧が出ている間だけ・設定の「機能」の節と `features=` で消せる）でよいか。行の途中では出さない（行末だけ）形で始めてよいか。色は今の「薄い字」の色（`muted`）でよいか。
   おすすめ: オン・行末だけで始める・`muted`。試した後に「行の途中でも」となれば後の段で足す。
3. **打ち始めで一覧を開く（段 2）**: 通常モードは既定オン、**Vim の INSERT は既定オフで設定で入れられる**形でよいか。（D109 は合図の字だけを決めた。Vim の INSERT で名前の打ち始めでも開くのは D109 を広げる形なので、hide に決めてほしい。）
   おすすめ: 通常モードはオン、Vim の INSERT はオフ。
4. **段 3 で足す物**: 説明の欄（resolve）・自動の import（`additionalTextEdits`）・確定の字（commit characters）のうち、どれを入れるか。スニペットの跳び先は D70（入れない）のままでよいか。
   おすすめ: 自動の import と説明の欄を入れる。確定の字は誤って確定しやすいので入れない。スニペットは D70 のまま。
5. **AI の補完（案 b）**: 将来も含めて Nib で扱いたいか。扱うなら「言語ごとに 2 本目のサーバー」を足す設計と、Copilot のサインインの道を別の ADR で決める。
   おすすめ: 今は扱わない（決めるのは次の版の計画のとき）。
6. **設定の置き場**: スイッチは `features=` の名前（`settings.v7` は 1.3.0 で閉じるが、`features=` の名前は版を上げずに足せる・D91 / D129）で足す形でよいか。名前の案は `ghosttext`（段 1）と `quicksuggest` / `quicksuggestvim`（段 2）。
   おすすめ: はい。
