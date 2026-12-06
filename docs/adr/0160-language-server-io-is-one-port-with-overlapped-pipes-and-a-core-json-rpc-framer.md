# ADR 0160 — 言語サーバーの入出力は 1 本の port（OVERLAPPED のパイプと子プロセス）で、JSON-RPC の枠と JSON は core の純関数

- 状態: 受理（施主 2026-10-28「全部推しでいい」・LSP の段 L0・計画 `docs/plans/2026-10-21-syntax-and-lsp.md` §2。施主決定 D60（設定で切り替え・既定オフ・オンの速さは別の基準）。L-1（初版の範囲に入れるか・FR と D 番号）・L-3 の残り（自動の再起動の回数）・L-4（送らない文書の大きさ）・L-5（最初は clangd）は hide の確認の後に着手）
- 日付: 2026-10-28
- Issue: #994（L0）・親は計画の Issue #755・構文の色の親 #814
- 規則: ARC-001 / ARC-003 / ARC-004 / ARC-007 / ARC-009 / ARC-010 / ARC-011、CPP-002 / CPP-005 / CPP-011 / CPP-013 / CPP-016 / CPP-017、QLT-014、ADR 0004 / 0062（worker 1 本・型のある port・中身の無い合図）/ 0114（設定の版）/ 0126（OVERLAPPED の取消と完了の分離）/ 0137（タイマーの意図は使う人の操作ではない）/ 0156（構文の色の区間の形）

## 文脈

LSP 3.17 は子プロセスと stdio で JSON-RPC 2.0 を話す（`Content-Length` の見出し → `\r\n\r\n` → UTF-8 の本文）。Nib の規則では、時刻・プロセス・パイプ・スレッドは `src/adapters/win32` にしか置けず（ARC-007）、core は OS に触れず（ARC-003）、application は型のある port と意図だけを見る（ARC-004 / 0011）。既存の裏の仕事は `Win32Worker` 1 本の FIFO で、同期の `ReadFile` を載せると device の生成・列挙・退避が止まる（計画 §2.2）。本 ADR は L0（前提: 入出力・子プロセス・枠と JSON）だけを決め、診断（L1）・補完（L2）・hover と定義（L3）は別の ADR で、この port の上に載せる。

## 決定

1. **port は 1 本 `LanguageServerPort`（application）。** `start(ServerLaunch{FilePath executable; std::vector<std::string> arguments; FilePath root;})`・`send(std::string message)`（JSON-RPC の本文 1 通・見出しは adapter が付ける）・`collect() -> std::vector<ServerEvent>`・`stop()`（`shutdown` の後の `exit` と終端の回収は adapter）。`ServerEvent` は閉じた和型 `std::variant<ServerStarted, ServerMessage{std::string body}, ServerExited{std::int32_t code}, ServerFailed{ServerFailure}>`。UI スレッドだけが呼ぶ。`FolderPort` と同じ「頼んですぐ戻る・合図で `collect`」の形で、**新しい合図は足さず** `work_message` → `WorkCompleted` → `collect` を通る（ADR 0062 の決定 7）。

2. **adapter `Win32LanguageServer` は子プロセスと OVERLAPPED の名前つきパイプ 2 本で、待ちは UI スレッドの pump の配列に載せる。** `CreateProcessW`（`STARTF_USESTDHANDLES`・`CREATE_NO_WINDOW`・標準入出力は `FILE_FLAG_OVERLAPPED` の名前つきパイプ・標準エラーは捨てる）・Job Object（`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE`・Nib が落ちたら子も落ちる）・読みは常に 1 本の `ReadFile` を発行して event を立て、書きは待ち行列から 1 本ずつ `WriteFile`（64 KB を超える `didOpen` が詰まらない）。event と子プロセスの handle は adapter が `waitable_handles()` で窓の pump に貸し、pump は `MsgWaitForMultipleObjectsEx` の配列に足す（WARP → 本物の device の待ちが先例）。立ったら adapter の `completed(handle)` が I/O を回収して event の列に積み、`work_message` を 1 回送る。取消と完了は ADR 0126 の契約（取消の成功だけで資源を解放しない・最終完了を待つ）。`Win32Worker` は使わない（同期の読みを FIFO に載せない・2 本目のスレッドも作らない）。

3. **枠の切り出しは core の純関数。** `lsp_frames(std::string_view bytes) -> std::expected<LspFrames{std::vector<std::string_view> bodies; std::size_t consumed;}, LspFrameFailure>`。`Content-Length` だけを読み（`Content-Type` は無視）、見出しの誤り・本文の長さの上限（16 MiB・L-4 の文書の大きさと同じ桁）超え・見出しの長さの上限（8 KiB・`header_too_long`）超えは閉じた失敗。adapter は受け取ったバイト列を繋いでこの関数に渡し、`consumed` だけ捨てる。

4. **JSON は core に手書きの最小の 1 本。** `JsonValue` は閉じた variant（null・bool・number（`double`・整数は `std::int64_t` を別に持つ）・string・array・object（並びを保つ `std::vector<std::pair<std::string, JsonValue>>`））。`parse_json(std::string_view) -> std::expected<JsonValue, JsonFailure>`・`write_json(const JsonValue &) -> std::string`。受けるのは RFC 8259（`\uXXXX` と代理対・数は `double` の範囲・入れ子の深さ 128 まで・重複する鍵は後勝ち）。外部の JSON ライブラリは入れない（例外と `std::` の大量の使用で厳格集合を通らない見込み・md4c の 3 点セットを増やさない）。性質の試験（固定 seed のランダムな値の往復・不正な入力の閉じた失敗・深さの上限）を既定実行に載せる。

5. **JSON-RPC の対応は core の純関数の層。** 要求 id は application が通し番号で付け、`LspRequest{id, method, params}` → 本文、本文 → `LspIncoming`（`Response{id, result | error}` / `Notification{method, params}` / `Request{id, method, params}`・サーバーからの要求（`window/workDoneProgress/create` など）は `MethodNotFound` で返す）。位置は `general.positionEncodings: ["utf-8", "utf-16"]` を申し出て、サーバーの `positionEncoding` が `utf-16` ならコードポイント → UTF-16 の桁の写しを core の `Utf16` の 1 本で行う。

6. **寿命と失敗。** `initialize` の答えまで何も送らない → `initialized` → 文書の通知（L1）→ `shutdown` → `exit`。パイプの EOF・`ERROR_BROKEN_PIPE`・子プロセスの終了は `ServerExited` / `ServerFailed`（値・例外にしない）。自動の再起動は **3 回まで**（L-3 の残り・hide の確認）で、超えたら 1 行知らせて止まる（`:set lsp` で手で再開）。応答の古さはタイマーの意図 `LanguageServerTick`（`AutosaveTick` と同じ形・`keeps_tab_walk` と `begin_intent` に「使う人の操作ではない」と書く・時計は adapters だけ）で数え、30 秒を超えた要求は `$/cancelRequest` を送って捨てる。

7. **設定（D60）。** `settings.v3` → **v4**（ADR 0114 と同じ移行の型・v4 不在時は v3 を読む・保存は v4 だけ）に `lsp`（`on` / `off`・既定 `off`）と言語ごとの `lsp.<language>.command`（実行ファイルのパスと引数・1 行）を足す。`:set lsp` / `:set nolsp` / `:set lsp?`（ADR 0051 の追補の `clipboard` と同じ request の形）と Ctrl+P の `:` の候補。**設定に書いたパスだけを起こす。** 文書の側（フォルダの設定ファイル・`.nib` など）から起動の指定を読まない。既定の表には clangd の行だけ（コメントアウト・L-5）。

8. **送らない文書。** 4 MiB を超える文書・`plain` の文書・言語に command が無い文書は `didOpen` を送らない（L-4・段 L1 で測って決める）。

9. **契約。** core: `--json`（parse / write の例と性質・RFC の例）・`--lsp-frames`（見出しの切り出し・途中・2 通・上限）・`--lsp-messages`（要求と答えの対応・位置の写し）。application: `--language-server`（替え玉 `ScriptedLanguageServer`: 起動 → `initialize` → 答え → `initialized`・失敗の値・再起動の上限・tick の古さ・設定の on / off で start / stop）。adapters: `tests/adapters/` に**替え玉のサーバー exe**（`nib_fake_language_server`・標準入力の枠を読んで決まった答えを返す数十行の C++・CTest に登録・時計を読まず終了は親の `exit`）で、パイプ・Job Object・EOF・取消を本物の OS で通す（セマフォで待つ・`TIMEOUT` で落ちる）。clangd や Node.js は CI に要らない。`verify_quiet_paths` に「打鍵・切り替え・保存で `LanguageServerPort` を呼ばない」（オフのとき）。速さ: オフは 8 本に退行なし（QLT-014・今の基準）。オンの `lsp-` のベンチは段 L1（D60・別の基準値）。

10. **限界（本 ADR の外）。** 診断の表示・補完・hover・定義（L1〜L3）。複数のサーバーの同時起動（言語ごとに 1 本・同時は 1 本まで・L1 で決める）。`window/showMessage` の表示（L1 で 1 行の知らせに）。TCP / socket の transport。設定モーダル（v4 の欄はモーダルの計画 #454 と合わせる）。

## 1 打鍵の道の費用

オフのときは打鍵の道に 1 つの分岐も足さない（`lsp` が `off` なら port を呼ぶ所に入らない）。オンのときの `didChange`（L1）は frame の終わりに 1 通に溜める（この ADR では決めない）。

## 強制

- core が OS に触れないこと（JSON・枠・対応は純関数）: **active**（`eng/symbols.py`）。
- スレッドとプロセスとパイプは adapters だけ: **active**（`eng/symbols.py` の `_beginthreadex` / `CreateProcessW` の検査・CPP-013）。
- port の呼び手がオフのとき 0 回: **planned**（`verify_quiet_paths` の欄・L0 の PR で active）。
- オフの 8 本に退行なし: **active**（QLT-014）。

## 結果

得られるもの: 診断・補完・定義を載せる土台。設定で切れて、既定の振る舞いと速さは変わらない。CI は替え玉のサーバーで本物の OS の道を通せる。
失うもの・残る穴: pump の待ちの配列が増える（窓の `pump_messages` の形を変える・1 か所）。サーバーの出す巨大な JSON（16 MiB 超）は切る。サーバーの起動の数秒は設計の外（L1 で合図の後に起こす）。

## 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| `Win32Worker` に同期の `ReadFile` を載せる | FIFO 1 本が止まる（device・列挙・退避）。ADR 0062 の形に反する |
| 読み専用の 2 本目のスレッド | ADR 0004 / 0062 の「1 本」を変える。OVERLAPPED と pump の配列で足りる |
| nlohmann / simdjson などの外部の JSON | 例外と `std::` の大量の使用で厳格集合を通らない見込み。LSP で要る形は小さく、手書き 500 行で足りる（推測） |
| TCP の transport | clangd / pyright は stdio が既定。Windows の firewall の問いが出る |
| 文書の側の設定（`.nib` / `.vscode`）からサーバーを起こす | 開いただけで任意の exe が走る。設定に書いたパスだけ |

## 追補（2026-10-28・PR #1021 の独立レビュー）: `stop` は待たず、`shutdown` / `exit` は controller が送る

- **決定 1 の `stop`**: adapter の `stop()` は `shutdown` も `exit` も送らない（それは controller の役・L1 で `shutdown` の答えを待って `exit` を送る）。`stop()` は書きの待ち行列を drain し、入力のパイプを閉じ、読みを drain し、出力のパイプを閉じ、子の process と job を「退く子」の枠に移して**即座に戻る**（UI スレッドで待たない）。退く子の process の handle は `waitable_handles()` に含め、pump が立ちを見たら `completed(handle)` で片付ける。退く子の期限は `LanguageServerTick`（決定 6・30 秒ごと）で、controller が stop の後の最初の tick で `expire_retired()` を呼び、残っていれば `TerminateJobObject`（#994 で 2 秒から tick の間隔に揃えた）。窓を閉じるときは job を閉じるだけ（`KILL_ON_JOB_CLOSE` が子を殺す・待たない）。
- **絶対パスだけ**: `ServerLaunch.executable` が絶対パスでなければ `ServerFailure::not_found`（決定 7 の「設定に書いたパスだけを起こす」を作業フォルダの相対の解決で崩さない）。
- **孫の継承**: 子の process が終わったら `TerminateJobObject` で子孫を片付け、出力の EOF を待たずに `ServerExited` へ進める。
- **枠の切り出し**: #1009 の `lsp_frames` が main に入るまで adapter の `ServerFramer` が自前で切る（2 本目の経路・#1022 で置き換える）。
  - **#1022 で置き換えた**: adapter の `ServerFramer` を消し、`Win32LanguageServer` が受けたバイト列を繋いで `core::lsp_frames` に渡し `consumed` だけ捨てる（2 本目の経路は無い）。送る側の枠も core の `lsp_framed` の 1 本。`LspFrameFailure` は `ServerFailure` へ写し（見出しの誤り 3 種は `read_failed`・`body_too_long` は `message_too_long`・`header_too_long` は足した `header_too_long`）、壊れた読みの中で壊れた枠の前にあった本文も積まない。`Content-Length` が 2 回ある見出しも（以前の後勝ちでなく）`read_failed`。読みの切れ目で届く本文は変わり得るが、どちらでもサーバーは止めて起こし直すので寿命の結果は同じで、再起動 3 回の規則は確実に止まる（`failures` は 0 に戻らない）。
- **`stop` で event の列を捨てる**（古い子の `ServerMessage` が新しい `ServerStarted` の前に混ざらない）。
- **後続**: パイプの DACL を自分だけに（今は名前の推測で先に繋がれても `pipe_failed` で安全に落ちる）。

## 追補（2026-10-30・#1165・PR #1164 の独立レビュー R1-1）: 見出しの上限は空行を含めた長さ

- **決定 3 の見出しの上限**: `frame_at` は「空行 `\r\n\r\n` を含めた見出しの長さ」の 1 本で断る。空行が届いていればその長さ、まだ届いていなければ届いた分＋1 バイト（あと少なくとも 1 バイト要る）を `lsp_header_limit + 4` と比べる。空行の前が 8,192 バイトまでの見出しは、空行の途中のどこで読みが切れても受け、8,193 バイト以上はどこで切れても `header_too_long`（上限の値は変えない・空行の無い列は 8,195 バイトまで待つ）。契約 `--lsp-frames` が 8,190〜8,193 バイトの見出しを 1 バイトずつ渡して確かめる。

## 追補（2026-11-20・#1897・設計席の決め・LSP 段 S1）: 起こせない理由を分ける

- **決定 6 の失敗の値**: `ServerFailure` に `not_absolute`（実行ファイルが絶対パスでない）と `script_refused`（`.cmd` / `.bat`・大小を問わない）を足す。2026-10-28 の追補の「絶対パスでなければ `not_found`」は `not_absolute` に改める。adapter の `ServerChild::spawn` は起こす前に「絶対パスか → `.cmd` / `.bat` でないか（在るかを見ずに断る）→ 在るか」の順に見る。`.cmd` / `.bat` は `CreateProcessW` が暗黙に `cmd.exe` を挟み、引数の引用の規則が変わる（BatBadBut の種類の問題）ので起こさない。npm の言語サーバーは `node.exe` とスクリプトの形で書く。判定の前に実行ファイルの綴りの末尾の `.` と空白を落とし、`CreateProcessW` にも落とした綴りを渡す（Win32 の経路の正規化がそれらを落とすので、`server.cmd.` や `server.cmd ` も cmd.exe を起こす・#1907 のレビュー M1）。
- **知らせ**: controller の `start_failure_message` の 1 本が `not_found`・`not_absolute`・`script_refused` を `UiMessage` の 3 値（`notice_language_server_not_found` `_not_absolute` `_script`・3 列）に、ほかを今までの「言語サーバーを起こせませんでした」に写す。PATH の探索と設定の面の候補は段 S4。
- **契約**: `nib_language_server_tests`（相対は `not_absolute`・`.cmd` `.BAT` は `script_refused`）・`nib_tests --language-server`（4 種の文）。

## 追補（2026-11-20・#1909・設計席の決め・LSP 段 S2）: port は 1 本のまま、席の番号で子を指す

決定 1 の「子 1 本」と決定 10 の限界「同時は 1 本まで」を改める（文書の側は ADR 0161 の同じ日の追補）。

- **決定 1**: port は `LanguageServerPort` の 1 本のまま、閉じた値 `LanguageServerSlot`（`first`〜`fourth`・上限は `language_server_slot_limit` の 1 つ＝4・`language_server_slots` の並びと static_assert）で子を指す。`start(slot, launch)`（その席の前の子は先に stop）・`send(slot, body)`・`stop(slot)`（その席のまだ collect していない出来事だけを捨て、ほかの席の出来事は残す）・`expire_retired()`（全部の席の退く子）・`collect() -> std::vector<LanguageServerEvent{slot, event}>`（全部の席の出来事を届いた順に 1 回で）。合図は今の `work_message` のまま（新しい合図は足さない・ADR 0062 の決定 7）。controller は止めた席の同じ集めの残りを席ごとの `generation` で、子の居ない席の出来事を段で捨てる。
- **決定 2 の待ちの配列**: adapter `Win32LanguageServer` は席ごとに子・パイプ・Job Object を 1 組持つ。待つ handle は席ごとに最大 3 本（出ている読み・出ている書き・子）と退く子。退く子は `language_server_retired_limit`（8）までで、超えたら最も古い退く子を Job Object ごと殺して片付ける（待たない）。最大 4 × 3 ＋ 8 ＝ 20 本で、`MsgWaitForMultipleObjectsEx` の上限（`MAXIMUM_WAIT_OBJECTS` − 1 ＝ 63）の内（`Win32LanguageServer.cpp` の static_assert）。pump（`Main.cpp`）は変えない。
- **決定 6 の失敗**: 自動の再起動の回数と `given_up` は言語ごと（ADR 0161 の同じ日の追補）。
- **契約**: adapters `nib_language_server_tests` の `verify_two_slots`（替え玉を 2 席に同時に起こし、本文は送った席の子だけが返し・出来事は席を添えて届き・片方を止めてももう片方は答え続ける）。application は替え玉 `ScriptedLanguageServer` が席を覚える（`started_slots` `stopped_slots` `sent_to`・席を名指さずに仕込んだ出来事は最後に起こした席）。

## 追補（2026-11-22・#1945・LSP 段 S4）: 決定 7 の「設定に書いたパスだけ」の上に、探して選ぶ道

決定 7 の「設定に書いたパスだけを起こす」は変えない。設定の面の「言語サーバー」の節（ADR 0170 の同じ日の追補）が、PC の中を探して見つかった物の絶対パスを `lsp.<name>.command` の 1 行に書く道を足す（書くのは使う人が「使う」を押したときだけ・起こすのは今の規則のまま）。

1. **よく知られたサーバーの表は core の 1 つ** `known_language_servers`（`KnownLanguageServer{title, languages, candidates, install}`・候補は `LanguageServerCandidate{program, package, arguments}`）。1 つの言語は高々 1 行（consteval の照合）。行に候補が複数ある言語（python の pyright / basedpyright / pylsp / jedi）は表の順で最初に見つかった物を出す。表は実在を確かめた名前だけ（clangd・pyright-langserver・basedpyright-langserver・pylsp・jedi-language-server・typescript-language-server・rust-analyzer・gopls・csharp-ls・lua-language-server・bash-language-server・vscode-json / css / html-language-server・yaml-language-server・docker-langserver・intelephense・marksman）。
2. **探すのは裏の仕事で、設定の面を開いたときだけ。** application の port `LanguageServerSearchPort`（`search(probes)` は頼んですぐ戻る・`collect()` は届いた結果・`FolderPort` の形・新しい合図は足さず `work_message` → `WorkCompleted` → `collect`）。adapter `Win32LanguageServerSearch` はワーカー 1 本を借りて `find_language_servers` を呼ぶ。実行ファイルは `SearchPathW` に置き場を `;` でつないだ値を明示して `<program>.exe` を探す（作業フォルダと既定の探す道は見ない・`.cmd` は `.exe` を付けて探すので当たらない・フォルダは捨てる）。置き場（`system_search_places`・環境変数を読むのはここだけ・ARC-007）は PATH の絶対パスの段（`"` を外す・相対と `;` を含む段は捨てる）と、よくある置き場（`%USERPROFILE%\.cargo\bin`・`go\bin`・`.dotnet\tools`・`%ProgramFiles%\LLVM\bin`・Visual Studio の `<版>\<種類>\VC\Tools\Llvm\x64\bin`）。起動・開く・切り替え・保存・打鍵の道では呼ばない（`verify_quiet_paths`）。探しは候補の間でワーカーの止める合図を見て、来たら残りを探さず結果も置かない（窓を閉じるときの join を待たせない）。`node.exe` は 1 回の探しの中で 1 回だけ探す。npm の root に PATH の段も入れるのは、nvm・fnm・既定の nodejs が包みを `node.exe` の段の `node_modules` に置くため（同じ段に `.exe` を置けば同じことができるので、新しい攻めの道ではない）。
3. **npm の物は `.cmd` の入口を読まない**（決定 7 の 2026-11-20 の追補の `.cmd` / `.bat` を断る規則と同じ理由）。npm のグローバルの置き場（PATH の段と `%APPDATA%\npm`）の `node_modules\<包み>\package.json`（1 MiB まで）を読み、core の `npm_bin_script` が `bin` からスクリプトの相対パスを引く（包みのフォルダの外・ドライブ・`..`・`"` を断る）。スクリプトが在り、置き場から `node.exe` が見つかったときだけ「見つかりました」にし、`"<node.exe>" <スクリプト> <表の引数>` の形で書く。引けなければ「見つかりません」の側。
4. **命令の行の書き方は core の `language_server_command_text` の 1 本**（空白を含む語は `"` で囲む・`"` と制御文字を含めば書かない）。application の `server_launch_of` が同じ語に読み戻す（契約で往復を見る）。
5. **契約**: `nib_server_search_tests`（CTest `nib_server_searches`・作った一時のフォルダを置き場にして本物の PATH に依らない: `.exe` が見つかる・後ろの置き場も見る・`.cmd` と同じ名前のフォルダは当たらない・npm は node.exe とスクリプト・包みの外を指す `bin`・スクリプトの無い包み・形の違う包みの名前は当たらない・node.exe が無ければ当たらない・置き場が空なら何も当たらない（作業フォルダを見ない）・PATH の段の読み・ワーカー 1 本で 1 回届く）。止める合図の後は何も探さない・UNC と相対の段を除く（レビュー R1）。`nib_server_search_tests --system` はこの機械の置き場で表の候補を探して出す道具（窓を出さず何も起こさない・CTest に載せない）。

限界（2026-11-22・#1945 のレビュー R1 / R3）:

- PATH の中の UNC の段（`\\` で始まる段・`\\?\` も含む）と、`GetDriveTypeW` が `DRIVE_REMOTE` と答える割り当てたネットワークのドライブの段は探さない（切れた共有の時間切れが候補と段の数だけ重なり、同じワーカーの仕事を止めるため）。共有に置いた言語サーバーは、設定に命令の行を手で書けば今までどおり起こせる。
- C と C++、TypeScript と JavaScript は「使う」で言語ごとに同じ命令の行を 2 つ書き、席は言語ごとなので同じサーバーが 2 本起き得る（4 席のうち 2 席を使う・clangd の背景の索引が二重になる）。手で書いた設定でも同じで、この段の退行ではない。席の鍵を（命令の行・root）にして共有する形は続きの Issue で扱う。

## 追補（2026-11-22・#1942・設計席の決め・LSP 段 S8）: 標準エラーを 3 本目のパイプで読み、記録と進み具合を見せる

clangd の索引中や jedi の起動の数秒は、使う人から見ると何も起きていない。起きないときに理由を調べる手も無かった（標準エラーは `NUL`・`window/logMessage` は捨てる・`$/progress` は見せない）。

- **決定 2 の 3 本目のパイプ**: `ServerChild` は標準エラーも `FILE_FLAG_OVERLAPPED` の名前つきパイプで受け、読み（`PipeRead`・1 回 16 KiB）を 1 本常に出す。席ごとに待つ handle は最大 4 本（出力の読み・標準エラーの読み・書き・子）。退く子は `close_pipes` で標準エラーも閉じて読まないので子の 1 本だけ。最大 4 × 4 ＋ 8 ＝ 24 本で、`MsgWaitForMultipleObjectsEx` の上限（63）の内（`Win32LanguageServer.cpp` の static_assert を数え直した）。標準エラーの読みが失敗・終わりでもサーバーは止めない（以後読まないだけ）。子が終わるときは終わる前に書かれた標準エラーを `ServerExited` の前に渡す。
- **決定 1 の出来事**: `ServerEvent` に `ServerErrorOutput{bytes}`（生の塊・行に分けない）を足す。adapter はこの出来事だけでは合図（`work_message`）を出さない。clangd は要求ごとに標準エラーへ 1 行書くので、合図を出すと打鍵ごとに `WorkCompleted` が増える。塊はその席の最後の出来事が塊なら繋ぎ（あいだにほかの席の出来事があっても・同じ席の本文との前後は保つ）、列の中のその席の塊の和が 256 KiB を超えたら古い塊の古いバイトから捨てる（`queue_error_output` の 1 本・2 席が交互に書いても列が上限なく伸びない・#1950 のレビュー R1）。合図は「前の合図がまだ `collect` されていない」間だけ出さない形に改めた（合図を出さない塊が列に残っていても次の本文で 1 回だけ出る）。`stop` で列が空になれば合図の印も戻す（子が居なければ controller は `collect` を呼ばない）。
- **止める道で記録を失わない（#1950 のレビュー M1）**: port の `stop(slot)` は、閉じる前に完了済みの読み（標準エラーと本文）を回収し、その席のまだ `collect` していない出来事を列から外して届いた順に返す（`[[nodiscard]]`）。controller は止める道の 1 か所 `stop_language_server`（tick の「答えない」・`shutdown` の答えなし・答えの後・lsp をオフ・席を譲る・落ちた・窓を閉じる）で、返った出来事のうち標準エラーの塊と showMessage / logMessage だけを記録に写し（`log_unread`）、ほかは読まない。同じ `collect` の中で止めた後に来た出来事（generation の照合で読まない分）も同じ `log_unread` で集めた時の言語の行として記録に写し、その席の改行の無い残りを閉じる。
- **記録**: application の `LanguageServerLog`（`LanguageServers.log`）。席ごとの輪のバッファで、上限は 512 行か 256 KiB（`language_server_log_lines` / `_bytes`）。行の頭は `[cpp][stderr] ` `[python][log] `（言語の名前と出どころ・`LanguageServerLogKind`）。時刻は付けない（ARC-007）。標準エラーは改行の前の残りを席ごとに持ち、子が止まる道（`stop_language_server` の 1 か所）で閉じる。行の直しは core の `server_log_line` の 1 本（ANSI のエスケープ列（CSI・OSC・ESC と中間の字 0x20〜0x2F の列と終わりの字 0x30〜0x7E・#2017）は落とす・不正な UTF-8 は 1 バイトずつ U+FFFD・Tab のほかの C0 と DEL は制御文字の図形 U+2400〜U+241F / U+2421・C1 と行と段落の区切り U+2028 / U+2029（#2017）と双方向の制御 U+202A〜U+202E / U+2066〜U+2069 は「<U+XXXX>」・2 KiB を超える行は code point の境目で切って「…」・#1950 のレビュー L3）。`window/showMessage` と `window/logMessage` はどの type も記録に置き（core の `lsp_logged_message`）、知らせの 1 行は今までどおり showMessage の Error と Warning だけ。記録に足すのは `WorkCompleted` の `collect` の中だけで、lsp がオフなら何も動かない（子が居なければ `collect` を呼ばない）。席を止めても記録は残す（落ちた理由を後で読む）。
- **見る口**: Ex の `:LspLog`（Neovim と同じ名前・大小を区別して略さない・`ExLspRequest::log`）と操作 `EditorOperation::open_language_server_log`（「言語サーバーの記録を開く」・鍵なし・両方のモードの F1 の一覧・意図 `OpenLanguageServerLog`）。どちらも controller の `open_language_server_log` の 1 本で、先にたまった出来事を `collect` してから、全部の席の記録を席の順に CR LF で繋いだ写しを無題のタブに開く。置き方はファイルを開く道と同じ `place_opened` の 1 本（何も書いていない無題なら置き換え、ほかは右に新しいタブ・#1950 のレビュー L4）。タブは無題で未変更（`Document{nullopt, utf8, 0}`）なので、閉じても「保存しますか」を聞かず（`save_state_of` が saved）、自動退避も書かない（`autosave_plan` が keep）。読み取り専用にはしない。言語は plain なので言語サーバーを起こさない。記録が空なら「言語サーバーの記録はまだありません」を 1 行知らせて開かない。
- **進み具合**: `initialize` の能力に `window.workDoneProgress: true` を足し、サーバーからの要求 `window/workDoneProgress/create` には `result: null` で答える（ほかの要求は今までどおり MethodNotFound）。`$/progress`（core の `lsp_progress_of`・百分率は 100 で頭打ち）は席の `LanguageServerLink.progress` に token ごとの今の値として置き（begin は置き換えて後ろへ・report は題を残して文と百分率を直して後ろへ・知らない token の report は捨てる・end は外す・8 件を超えたら最も前に動いたものを忘れる・止める・譲る・落ちると空になり end の来ない begin も残らない・#1950 のレビュー L5）、アクティブな文書を受ける席の最後に動いた token を「cpp: indexing 3/9 33%」（core の `lsp_progress_text`）としてステータスバーに出す。`initialize` の答えを待つ間（starting・initializing）は「cpp: 起動中」（`UiMessage::status_language_server_starting`）。値は controller の `language_server_status()` の 1 本で、frame の `language_server_status` が引く。
- **枠を増やさない・件数を隠さない・的を動かさない（#1950 のレビュー R2 / R3・設計席の決め）**: 言語サーバーの 1 行は診断の件数の欄（右端の 1 つ・ADR 0161 の決定 4）に件数の後ろに並べる（core の `status_server_text`・「E2 W1 · cpp: indexing 33%」・件数が 0 なら進み具合だけ）。欄の幅は、言語サーバーの席がアクティブな文書を受けている間（controller の `language_server_served()`・frame の `language_server_served`）は進み具合の有無を問わず 168 DIP（`StatusServerItem::server`・入らない窓では件数の 96 DIP で試してから畳む）で、受けていない文書の件数は今までどおり 96 DIP（`counts`）。窓の hit test も `status_server_item(counts, served)` の同じ値を引くので、進み具合が出たり消えたりしても文字コード・改行の欄の的は動かない。renderer は受けている文書の欄を同じ字体の左寄せ（`guide_status_format_`）で書き、欄の右で切る（`PushAxisAlignedClip`・件数は前にあるので切れない）。保持の枠の数（ADR 0079 / 0154・`status_layout_capacity`）は変わらない。畳む順は件数のときと同じ（言語 → 欄）。
- **やらないこと**: `window/showMessageRequest` の選ぶ札・`workspace/configuration`・`$/setTrace`・記録のファイルへの保存。
- **契約**: `nib_tests --language-server`（`LanguageServerLogTests.cpp`: 1 行の直し・輪の上限・知らせの種類・`$/progress` の読みと 1 行・欄の幅・`:LspLog` の Ex・記録を開く・オフで動かない・起動中と進み具合）。adapters `nib_language_server_tests` の `verify_error_output`（替え玉の `--stderr`・合図を出さずに次の本文と一緒に届く・子の終わりの前に渡す）と `verify_progress_messages`（`--progress`）。待ちの配列の本数の試験は 4 本に数え直した。#1950 のレビューの直しで `verify_stop_keeps_unread_log`（tick の「答えない」・`shutdown` の答えなし・答えの後ろの塊・起こしている間のオフ）と `verify_progress_forgotten_on_stop`、adapters の `verify_error_queue_bound`（R1）・`verify_stop_returns_unread_error_output`（M1・`--deaf --stderr`）・`verify_stop_resets_the_signal`（R4）を足した。待ちの配列の順（標準エラーの読みが書きと子より前・L2）は現実の量では害を見込まないので変えない。

## 追補（2026-11-24・#1952・設計席の決め）: 席の鍵を（命令の行・root）にする

2026-11-22 の #1945 の追補の限界「C と C++、TypeScript と JavaScript は同じサーバーが 2 本起き得る」を解く。詳しくは ADR 0161 の同じ日の追補。

- **決定 1 は変えない**: port・席の番号・worker・取り消しの表の形はそのまま。controller が席を引く鍵だけを（言語・root）から（命令の行・root）に改め、同じ命令の行の言語は 1 本の子を共有する。
- **決定 6 の失敗**: 自動の再起動の回数（3 回）と `given_up` は 2026-11-20 の追補の「言語ごと」から**席の鍵（命令の行・root）ごと**（`LanguageServerTrouble.command` と `.root`・`server_command_key` の形と `same_folder`）に改める（同じ命令でも root の違う席は別の控え・#2007 のレビュー M1）。
- **記録**: 席ごとのまま。行の頭の言語は子を起こした文書の言語（共有の席では最初の言語）。

## 追補（2026-12-05・#2136・設計席の決め）: 表に PowerShell（PowerShell Editor Services）を足し、VS Code の拡張を 1 つの置き場として探す

PowerShell Editor Services（PSES）は 1 つの exe ではなく、`pwsh` から `<拡張>\modules\PowerShellEditorServices\Start-EditorServices.ps1` を起こす。2026-11-22 の #1945 の追補の候補の形（PATH の exe・npm の bin）では、置き場も引数の位置も書けなかった（probe の実測は `D:/NeNeNib/temp/pses/probe.py`）。

1. **候補の形に 3 つの欄を足す**: `LanguageServerCandidate` に `leading`（実行ファイルとスクリプトの間の引数）・`extension`（VS Code の拡張の名前）・`script`（拡張のフォルダからのスクリプトの相対パス）。既定は空で、今までの行は変わらない。命令の行は `language_server_command_text(executable, leading, script, arguments)` の 1 本（`"<pwsh.exe>" <leading> <スクリプト> <arguments>`）。
2. **PowerShell の行**: 候補は `pwsh` の 1 つ。前の引数は `-NoLogo -NoProfile -NonInteractive -File`（`-NoProfile` が無いと使う人の profile が読まれ、profile が標準出力に書けば LSP の流れが壊れる）。後ろの引数は実測の最小の形 `-HostName Nib -SessionDetailsPath NUL -Stdio -LanguageServiceOnly`。`-SessionDetailsPath` を省くと PSES は作業フォルダ（＝ root・使う人のプロジェクト）に `PowerShellEditorServices.json` を書くので `NUL` に向ける。`-BundledModulesPath` は無くても PSScriptAnalyzer の診断まで動く。Windows PowerShell 5.1（`powershell.exe`）は .NET Framework が `NUL` を開けずに起動で落ちる（実測）ので候補にしない。
3. **置き場は `%USERPROFILE%\.vscode\extensions` の 1 つだけ**（`ServerSearchPlaces.extension_roots`・`system_search_places` が作る・UNC とネットワークのドライブは除く）。直下のフォルダを先に名前で振り分け（core の純関数 `extension_folder`・名前が `ms-vscode.powershell-<版>` の形の物だけ）、当たったフォルダの中だけで `script` のファイルが在るかを見て、在る物から版のいちばん新しい物を選ぶ（ほかの拡張のフォルダの中は見ない・#2144 のレビュー）。版の比べは core の純関数 `newest_extension_folder`（数字の段を `.` でつないだ形だけ・段ごとに数として比べる・`-preview` などの別の拡張と形の違う名前は数えない・桁あふれしない）。拡張のフォルダの中はファイルが在るかを見るだけで何も読まない。探す時点は今までと同じ（設定の面を開いたとき）。PSModulePath・VS Code Insiders・Cursor などの置き場は足さない（手で `lsp.powershell.command=` を書けば起こせる）。
4. **ログは Nib が決めない**: PSES は引数に関係なく `%TEMP%\PowerShellEditorServices\StartEditorServices-<pid>.log` を作る（`-LogLevel None` でも作る・`-LogPath NUL` を渡すと起動が止まる）。PSES の既定の置き場なので Nib は向け先を決めない。
5. **見つからないときの案内**は `winget install Microsoft.PowerShell; code --install-extension ms-vscode.powershell`（`&&` は Windows PowerShell 5.1 で構文の誤りになるので `;` でつなぐ・#2144 のレビュー）。`code` の命令に VS Code が要る事は手引きの文に書き、案内の字は命令だけにする（CNF-016）。
6. **契約**: `nib_tests --language-server-candidates` の `verify_powershell_row`（前と後ろの引数の位置を `server_launch_of` で読み戻す・空白・`'`・`&`・`[` を含むスクリプトのパスも 1 語に戻る）と `verify_newest_extension_folder`（`extension_folder` の振り分け・`1.0` より `1.0.1` が新しい・空の列は値なし）。`nib_server_search_tests` に拡張の置き場（スクリプトの在る版のうち最も新しい物・同じ相対パスのスクリプトを持つ関係の無い拡張と `ms-vscode.powershell-preview-<版>` は選ばない・実行ファイルが無ければ当たらない・`..` のスクリプトは当たらない・置き場が無い・置き場のパスのフォルダが無ければ当たらない）。

限界: VS Code の拡張のフォルダを読むことは、使う人の PC の別のアプリの置き場を見ることになる（読むのはフォルダの名前と、名前が `ms-vscode.powershell-<版>` のフォルダの中のスクリプトが在るかだけ・通信しない）。この置き場を読むことは hide が決めた（D132・2026-12-06）。`PRIVACY.md` の言語サーバーの段に置き場として書いた。「使う」が設定に書く行は版の入ったフォルダ（`ms-vscode.powershell-2025.4.0` など）を指すので、VS Code が拡張を更新して古い版のフォルダを消すと起こせなくなる。そのときは設定の面でもう一度「使う」を選ぶ（自動では書き直さない）。手で `lsp.powershell.command=` を書くとき、パスが空白を含めば `"` で囲む。
