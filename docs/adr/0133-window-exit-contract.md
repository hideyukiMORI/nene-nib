# ADR 0133 — 窓の終わり方の契約: 閉じる経路は 1 本で、描画を失っても OS が終わっても未保存の編集を黙って捨てない

- 状態: 提案（設計席 2026-10-15。実装は #492・#493 で）
- 日付: 2026-10-15
- Issue: #492・#493（外部講評 2026-10-15 の P0-1・P0-2・共通指示 §4-1）
- 規則: ARC-001 / ARC-012、CPP-002 / CPP-005 / CPP-017、QLT-013、ADR 0007 / 0010 / 0059

## 文脈

正常な保存と閉じ方は堅い（`close_window()` が未保存のタブを順に映して「保存しますか」を出し、`leave()` が一覧を書いて `DestroyWindow` する）。抜けているのは異常な終わり方で、外部講評の事実確認（`D:\NeNeNib\outputs\winapps-review-20261015\fact-check.md`）で次が事実と分かった。

- `abandon()`（`EditorWindow.cpp:2147`）は `renderer_.reset()` の後に `DestroyWindow` を直接呼ぶ。確認も一覧も通らない。呼び手はサイズ変更の失敗・文字組みの失敗・DPI 変更の失敗・描画の失敗（device lost 以外か作り直しの 2 度目）の 4 か所で、サイズと DPI の経路は device lost でも作り直しを試さない。
- `WM_QUERYENDSESSION` を処理していない。`WM_ENDSESSION` は一覧と履歴を書くだけで、未保存の編集は確認なく失われる。

静的なゲート（依存の向き・命名・網羅性）は終わり方を検査できない。仕様に書かれていない終わり方は経路として存在しないので、ここに契約を書く。

## 決定

1. **本窓を壊すのは `EditorWindow::leave(SessionEnd)` の 1 か所だけ。** `DestroyWindow(window_)` を呼ぶのはここと、作りかけの窓（初期化の途中で失敗した `EditorWindow`）を後始末するデストラクタだけで、`abandon()` からの直接の呼び出しをやめる。デストラクタは一覧を書かない（使う人の文書がまだ無く、書くと誤った一覧になる）。`leave` は一覧を書く（`remember_session`）→ `DestroyWindow` の順のまま。閉じる理由は `SessionEnd` に閉じた値として持つ（既存の `window_closed` に、描画を失った `rendering_lost` を足す。OS の終了は既存の値のまま）。
2. **終わり方ごとのデータの扱いは次の表のとおりで、表は application の純関数 `exit_plan(ExitCause, unsaved_tabs)` が返す閉じた `enum class ExitPlan` で表す。** ui はその値に従って動くだけで、ui に表を書かない（テストは `--exit-plan` で全組み合わせ）。

   | 経路 | 契約 |
   |---|---|
   | 使う人が閉じる（×・Alt+F4・`WM_CLOSE`） | 今日どおり: 未保存のタブを順に映して「保存しますか」（保存／捨てる／取消）。取消か保存の失敗でそこで止め、窓は続く。`confirm_each_tab`。最後のタブの ×・`:tabclose`・`:q` はタブを閉じる確認（`close_tab`）を通ってから `leave(last_tab_closed)` で、`exit_plan` を経由しない（確認は既に済んでいる） |
   | 描画を失う（device lost・サイズ変更の失敗・DPI 変更の失敗・文字組みの失敗） | まず作り直しを **1 回** 試す（`present()` は今日どおり device lost のときだけ、サイズ・DPI・文字組みの 3 経路は失敗の種類を問わず、同じ `recover()`＝古い renderer を先に解放してから `start_rendering`）。描画を失った後の確認の途中でまた文字組みが失敗しても作り直さない（二重の終わりを防ぐ）。だめなら renderer を捨てた上で、未保存のタブを順に「描画できなくなったので閉じます。保存しますか」（保存／捨てる。**取消は無い**: 窓は描けないので続けられない）。保存に失敗したら理由を見せてもう一度聞く。全部済んだら `leave(rendering_lost)`。`confirm_each_tab_without_cancel` |
   | OS が終わる（`WM_QUERYENDSESSION`） | 未保存のタブがあれば `ShutdownBlockReasonCreate(window, "保存されていない変更があります")` を立てて `FALSE` を返す（OS が「このアプリが終了を妨げています」を見せる）。無ければ `TRUE`。使う人が保存・閉じるで未保存が無くなったら `ShutdownBlockReasonDestroy`。`WM_ENDSESSION`（確定）は今日どおり一覧を書く。`block_session_end` ／ `leave_now` |
   | プロセスが殺される（タスクマネージャ・クラッシュ） | 該当なし。守るには定期的な退避（講評 P0-3）が要り、それは新しい機能なので施主判断（この ADR の範囲外） |
   | 途中でキャンセル（長い I/O） | 該当なし（`FilePort` は同期・ADR 0127 の計画の範囲） |
   | 書き込みが途中で失敗（ディスク満杯・権限なし） | 今日どおり: 一時ファイルに書いて置き換えるので元のファイルは残る。理由を見せて窓は続く（ADR 0010） |

3. **描画を失った後の確認は OS のダイアログ（`MessageBoxW`・ファイルダイアログ）で出す。** 本窓は描けないままでよい（Mica の面）。確認の文言は「描画できなくなったので閉じます」で始め、取消のボタンを出さない（`MB_YESNO`）。例外は誤りの残った `.nibrc` のタブで、先に自動退避へ残し、残せたときは聞かずに閉じる（[ADR 0206](0206-nibrc-is-read-after-the-first-frame-and-checked-by-the-ex-evaluator.md) の段 3b の追補の 8・[ADR 0137](0137-autosave-every-30-seconds.md)）。
4. **`WM_QUERYENDSESSION` の後に窓が続いた場合、未保存が無くなる瞬間（保存・タブを閉じる・捨てる）に `ShutdownBlockReasonDestroy` を呼ぶ。** 呼ぶのは `leave` と `deliver` の末尾の 1 か所ずつ（未保存の数が 0 になったとき）と、`query_session_end` が `leave_now` を返すとき（前の問い合わせで立てた理由を外す）の 3 か所。`WM_QUERYENDSESSION` は `end_window` を通らず、`exit_plan(session_end, 未保存の数)` の値を自分で見て `FALSE` か `TRUE` を返すだけで窓を壊さない（`end_window` は `leave_now` を `DestroyWindow` として扱うので、通すと未保存 0 の問い合わせで窓を壊してしまう）。
5. **受理: `--exit-plan` の契約（全経路 × 未保存の有無）、ui の自己レビュー（`DestroyWindow` の呼び出しが `leave` だけであることを grep で）、Debug（tidy / ASan / UBSan）、`--application` の既存契約。** 窓ありの確認（device lost の注入）は `eng/verify-window.py` には足せない（注入の口が無い）ので、施主の試用で「リモートデスクトップの切り替え」か「ディスプレイドライバの再起動（Win+Ctrl+Shift+B）」を 1 回行い、未保存の文書で確認が出ることを見る。OS の終了は、未保存の文書でサインアウトを始めて止まる → 取消して Nib で保存 → もう一度サインアウトを始めて止まらない、を 1 回見る。

## 却下した選択肢

- 描画を失ったら未保存の内容を自動で退避ファイルに書く: 置き場・形式・復元の UI が要り、新しい機能（P0-3）。施主判断の後に足す。今日の確認（OS のダイアログ）で未保存を守れる。
- 作り直しを何度も再試行する: 2 度目も失敗する環境では無限に待つ。1 回で十分で、だめなら確認へ。
- `WM_QUERYENDSESSION` で自分で「保存しますか」を出す: OS の終了中にダイアログを出すとそのまま殺される場合がある。`ShutdownBlockReasonCreate` で止めて、使う人が戻ってきてから今日の確認を通す（folio と同じ）。
- ui に終わり方の表を書く: テストできない（ADR 0077 で窓を作れない）。純関数にして application で守る。

## 検証

- application: `exit_plan` の全組み合わせ（`--exit-plan`）。`EndSession` の既存契約（一覧を書く回数）が変わらないこと。
- ui: `DestroyWindow(window_)` が `leave` の 1 か所だけ（自己レビュー・grep）。Debug のビルド（tidy）。
- 施主の試用（決定 5）。

## 限界

描画を失った後の確認は、作り直しに失敗する環境（ドライバが戻らない）で出るので、使う人はその場で保存先を選ぶ。保存先が選べない（ダイアログも出ない）環境では守れない。プロセスが殺される経路は守れない（P0-3・施主判断）。`ShutdownBlockReasonCreate` は Vista 以降の API で、OS が理由を見せるかは OS の設定による。

## 追補 2026-10-18（#665）: Vim の問いの往復の破れは作り直さない

### 文脈

`survives_layout` は配達の `layout_failure` を一律に「文字組みの失敗」とみなし `recover()` を 1 回呼んでいた。Vim の問いの往復（ADR 0129 / 0144）で返る失敗のうち「viewport を既に渡したのに `viewport_request` が立った」「同じ行の画面行数・同じ (行, 段) の画面行をもう一度問われた（答えが問いに当たらない）」は device や layout の失敗ではなく engine と controller の契約の破れで、renderer を作り直しても直らない。#664 の実測でこの経路が「処理落ち」（作り直しの一瞬のちらつき）に見えた。

### 決定

1. **`TextLayoutFailure` を 2 値にする。** `unavailable`（layout を作れない・device や保持の都合。今どおり `recover()` を 1 回）と `inconsistent`（往復の契約の破れ）。分岐はどちらも `switch` で全列挙し、`default` を書かない（CPP-002）。frame に載せるかは `blocks_drawing` の 1 本が決める。
2. **`inconsistent` を返すのは往復の判定の純関数 `VimRoundTrip.hpp` の 3 つだけ。** `vim_viewport_unasked`（viewport の二重要求）・`vim_rows_unasked`（同じ行の画面行数の問い直し）・`vim_span_unanswered`（同じ (行, 段) の画面行の答え直し）。`row_span` 自身が返す失敗（#664 の番兵が外れた等）は `unavailable` のまま（layout の側の問題として作り直す）。往復の回数の上限は持たない（ADR 0129 の決定 2 の追補）。
3. **ui の `survives_layout` は `inconsistent` では `recover()` を呼ばず、配達の残りを写す。** 鍵は application が拒否済み（`VimRepeatFailure::refused`）で、知らせは `step_vim` が 1 行の知らせの口（`with_command_message`・「開けませんでした」と同じ道）に「内部の不整合: 画面行の問い（鍵は無効）」を置く。文言は application の `EditorController.cpp` の知らせの constexpr 群に 1 行。
4. **`layout_failure` の消え方を 2 つに分けて固定する。** `unavailable` は frame にも載り、ui の作り直し（`recover()` → `start_rendering` の `apply`）の先頭の消去で消える。`inconsistent` は frame に載せず（`draw_frame` が描画の失敗 `RenderFailure::directwrite` に読み替えて窓を閉じる道へ流さない）、`apply` が配達を作った時点で消す（配達に 1 回だけ載る・次の `apply` の消去に頼らない）。

### 理由

契約の破れは作り直しでは直らないので、作り直しても同じ鍵でまた破れ、使う人にはちらつきだけが見える。鍵を拒否して知らせれば、本文も画面も変わらず、使う人は次の鍵を打てる。破れを見つけるのは Debug の契約（`--application`）で、製品では知らせの 1 行が手がかりになる。

### 検証

`--application` の `verify_vim_round_trip_judgements`（3 つの判定と `blocks_drawing`。viewport の二重要求は本物の core の engine には無い形なので純関数だけで確かめる）と `verify_vim_inconsistent_round_trip`（替え玉 `ScriptedTextLayouts::misnumber_rows` で番号の問いにだけ違う段を答え、`gj` が配達に `inconsistent` を 1 回だけ載せ・次の配達と frame には載らず・鍵は効かず・知らせが立つこと。`reject` の `unavailable` は今どおり配達と frame に載ること）。

## 追補 2026-11-10（#1282）: 「保存しますか」の文言は自分で持つ（TaskDialogIndirect の custom button）

### 文脈

hide の実機（Windows 11 Pro 26300・日本語・試用 exe `NeNeNib-main-b40ea348.exe`・2026-11-04 夜）で、未保存の文書を閉じたときの「保存しますか」のボタンが「OK／さらに詳しく／キャンセル」と出た。コードは `MessageBoxW(..., MB_YESNOCANCEL | MB_ICONWARNING)` で、Win32 の `MB_*` にこの組は無い。`MessageBoxW` のボタンの文言は OS が決めるので、OS の build の描き方が変わると Nib の意図（保存する／保存しない／取消）が使う人に伝わらない。同じ機械の別の席（2026-11-10・Debug の exe・自分の profile）では「はい(Y)／いいえ(N)／キャンセル」と出て、再現の条件はまだ分かっていない（切り分けは設計席と hide）。

### 決定

1. **「保存しますか」の 2 つの形（決定 2 の閉じる確認と、決定 3 の描画を失った後の確認）は ui/win32 の `ask_save(owner, title, SaveQuestion)` の 1 本で出す。** 形は `TaskDialogIndirect` の custom button で、`unsaved` は「保存する(&Y)／保存しない(&N)／キャンセル」、`rendering_lost` は「保存する(&Y)／保存しない(&N)」（取消は無い）。既定のボタンは先頭（「保存する」・`MB_DEFBUTTON1` と同じ）。Esc・Alt+F4・× は `unsaved` だけでキャンセル（`TDF_ALLOW_DIALOG_CANCELLATION`）、`rendering_lost` では効かない（`MB_YESNO` と同じ）。アクセスキーは MessageBox の Y / N を保つ。
2. **ボタンの id は MessageBox と同じ `IDYES` / `IDNO` / `IDCANCEL`。** 押された id → 答え `SaveAnswer { save, discard, cancel }` は純関数 `save_answer_of` の 1 本で、箱を出せなかった（`TaskDialogIndirect` の失敗・文の変換の失敗）・知らない id はキャンセルに倒す。id は同じで、道具（`eng/window_driver.py` の `dismiss_dialog`）は TaskDialog（窓の class は `#32770` のまま）に `TDM_CLICK_BUTTON` を送る（TaskDialog は posted の `WM_COMMAND` を受けない）。答えの後の一歩は純関数 `save_step(SaveQuestion, SaveAnswer)` の 1 本（保存する → 保存の道・保存しない → 捨てて閉じる・キャンセル → `unsaved` では閉じない）で、`confirm_discard` と `confirm_lost_tab` が `switch` で写し、`default` を書かない（CPP-002）。**`rendering_lost` で箱を出せなかった（キャンセル）ときは、窓は閉じるが未保存を捨てたことにしない（`EndSession.unsaved_discarded` を立てず、自動退避を残して次の起動で問う・ADR 0137 の決定 5）。** 箱の入れ子のループの間に閉じる確認（`unsaved`）がもう一度来たら、2 つ目の箱を出さずにキャンセルを返す（`ask_save` の入口の 1 か所）。`exit_plan` と `SessionEnd` は変えない。
3. **文は core の `save_question_text(SaveQuestionText)` の 1 か所（UTF-8）。** 文の名前の閉じた enum で、表示言語の表（#1019 の `ui_texts`）へはこの値ごと移す。ui/win32 に文の別表を置かない。
4. **comctl32 v6 は manifest の依存（`Microsoft.Windows.Common-Controls` 6.0.0.0）で選び、DLL は遅延読み込み（`/DELAYLOAD:comctl32.dll`・ADR 0130 と同じ形）にする。** 起動の道に DLL の読み込みを足さない（検証を参照）。ui/win32 の platformLibraries に `comctl32` を足す（`eng/architecture.json`）。

### 却下した選択肢

- 箱を出すときだけ activation context を作る（`CreateActCtxW` と別の manifest の資源）: 起動の道は manifest の依存と同じく変わらず、コードと資源が増える。manifest の依存は遅延読み込みと組んで起動に DLL を足さないので、こちらを採る理由が無い。
- 自前の小さな窓: 描画を失った後（決定 3）でも出せることが要り、OS の箱の方が確か。アクセシビリティ・DPI・キーボード操作を自分で持つことになる。
- `MessageBoxW` のまま `SetWindowsHookEx` でボタンの文字を書き換える: OS の箱の内部の作りに依り、#1282 と同じ種類の壊れ方をする。

### 検証

`nib_window_tests --save-question`（ボタンの id → 答え・2 つの形のボタンの並びと既定・文の名前・各ボタンの id が文の意味の答えになること・`save_step` の 6 通り（キャンセルは `unsaved` で閉じず、`rendering_lost` で閉じるが捨てない））。起動の後の module の一覧（Debug の exe・自分の profile・前後）と `dumpbin /dependents`・箱の PNG・`WM_COMMAND IDNO` で道具が答えられることは #1282 の PR に記録する。

## 追補 2026-11-10（#1340）: 閉じると決まったら先に窓を隠してから書く

### 文脈

設計席の実測（D の HDD の道具の profile）で、`WM_CLOSE` から窓が画面から消えるまでに 0.18〜1.13 秒かかった。席 I17 が閉じる道に一時の節目（commit しない）を入れて Release で測った内訳（`D:\NeNeNib\scripts\20261110\1340\hide-time.py`・`WM_CLOSE` の post と `IsWindowVisible` の 2 ms ごとの読みだけ・空の文書 30 回と長い文書 20 回・同じ機械で別の席のビルドが動いていた回を含むので参考）:

| 段 | 空の文書（中央値 / 最大） | 長い文書（中央値 / 最大） |
|---|---|---|
| 言語サーバーの停止・読みの取消・自動退避の flush | 0.0 ms | 0.0 ms |
| 一覧 `session.v2` の書き込み | 565 / 12,440 ms | 457 / 3,556 ms |
| 履歴 `history.v1`（読む → 足す → 書く） | 0.0 ms（パスが無い） | 133 / 335 ms |
| 自動退避の片付け（`clear`） | 0.1 ms | 0.1 ms |
| `DestroyWindow`（窓が消えるのはこの中） | 11 ms | 11 ms |
| 窓を壊してから `run` を抜けるまで（worker・renderer・device の解放） | 15 ms | 15 ms |

時間を使うのは一覧と履歴の書き込み（保存ごとの `FlushFileBuffers` と write-through の改名）だけで、どれも窓が見えたまま UI スレッドで待っていた。worker の終わりと device の解放は窓が消えた後で、合わせて約 25 ms。

### 決定

1. **閉じる手順は ui/win32 の純関数 `closing_steps(ClosingRoute)` の列で、列を順に段へ渡す口は `run_closing_steps` の 1 本。** `EditorWindow::close_through`（`leave` と `WM_ENDSESSION` が呼ぶ）がそれに `close_step` を渡す。`window_closes`（`leave`: ×・Alt+F4・最後のタブ・描画を失った終わり）は「IME の変換を取り消す → 隠す（`ShowWindow(SW_HIDE)`）→ 一覧・履歴・自動退避を書く（`EndSession`）→ OS の終了を止める理由を外す → 壊す」。`session_ends`（`WM_ENDSESSION` の確定）は「書く」の 1 段だけで、隠さず壊さない（ADR 0059 の決定 3）。`destroy_window` の段を持つのは `window_closes` だけで、それを渡すのは `leave` だけ（決定 1 の「本窓を壊すのは `leave` の 1 か所」は変えない。`DestroyWindow` の字面は `close_step` の 1 か所）。
   **`WM_ENDSESSION` では隠さない理由**: Microsoft Learn「Shutdown Changes for Windows Vista」の表（Canceling shutdown の行）に "the system does not allow console applications or applications without a visible window to cancel shutdown. These applications are automatically terminated if they do not respond to WM_QUERYENDSESSION or WM_ENDSESSION within 5 seconds" とある。見える窓のアプリは 5 秒の後に終了の画面に載り、使う人が「続ける / 取り消す」を選ぶまで待たれる。隠すと Nib は見える窓の無いアプリになり、強行の終わりの退避の flush（ADR 0137 の決定 9）・一覧・履歴に使える時間が 5 秒に縮む。その間の画面は OS の終了の画面に替わっていて、隠しても使う人に得は無い。
2. **隠すのは未保存の確認を通り抜けた後。** 確認（`end_window` の `exit_plan`・最後のタブの `close_tab`）はこの列の前で、取り消せば列に入らず窓は見えたまま。`exit_plan` と `SessionEnd` は変えない。
3. **OS の終了を止める理由は書き終えてから外す**（今日と同じ順）。ただし隠した後の窓は OS から見て見える窓の無いアプリで、理由が残っていても終了を止められず、5 秒で答えなければ終わらされる（限界へ）。
4. **書き込みの中身・順・失敗の扱いは変えない**（ADR 0059 / 0060 / 0137）。`remember_session` は今日どおり結果を捨て、隠した後に失敗しても知らせる相手はいない（今日も窓を壊す直前で何も出していない）。
5. **隠す前に IME の変換を取り消す**（`cancel_composition` の段: `ImmNotifyIME(CPS_CANCEL)` と意図 `CancelComposition`）。`SW_HIDE` は同期で `WM_KILLFOCUS` を送り、IME は焦点を失うと変換を確定することがある。確定は `CommitText` で本文に入るので、取り消さないと未保存の確認を通り抜けた後に未保存が生まれる（`unsaved_discarded` は隠す前に決めた値のまま・退避が残り次の起動で問われる）。前は確定が窓を壊すとき（書いた後）に来て黙って消えていたので、取り消しは使う人に見える結果を前と同じにする。`WM_KILLFOCUS` のほかの 2 つ（`end_selection_drag` と Ctrl+Tab の歩きの確定 `SettleRecentTab`）は本文を動かさない。歩きの確定は書く前に走るので、一覧の「見ていたタブ」は歩いて着いたタブになる。

### 却下した選択肢

- 書き込みを worker に移して窓をすぐ壊す: 終わる process は書き終わりを待たずに抜けると一覧と履歴を失う（ADR 0137 の同期の退避と同じ理由）。待つなら UI スレッドで待つのと同じで、窓を隠せば見た目の待ちは消える。
- flush や write-through の改名を外す: 停電・強制終了で一覧が壊れる（ADR 0135）。
- `DestroyWindow` を先にして後で書く: 決定 1 の「一覧を書いてから壊す」順が変わり、窓の handle を借りている adapter（クリップボード・裏の仕事の合図）が壊れた窓を指したまま書き込みが走る。隠すだけなら窓は生きたままで、今日の順のどこも変わらない。

### 検証

`nib_window_tests --closing`（2 つの道の列・変換の取り消しが隠すより前・隠すのが書き込みより前・止める理由は書いた後・壊すのは `window_closes` の最後の 1 回だけ・`session_ends` は書くだけで隠さず壊さない・`run_closing_steps` に替え玉を渡して列のとおりに 1 回ずつ呼ぶこと・閉じる確認のキャンセルは `stay` で列に入らない）。前後の数字（同じ測り方・Release）: `WM_CLOSE` から窓が見えなくなるまで 空 567 → 2.6 ms・長い 540 → 2.6 ms（中央値・最大 12,444 → 2.7 ms）。process が終わるまでは書き込みの揺れが支配し（同じ条件で交互に測った空の 10 回: 前 532 / 後 404 ms の中央値）、隠す段そのものは約 10 ms。

### 限界

- 隠した後も書き込みが終わるまで process は残る（別の席のビルドで HDD が混んだ回は一覧の書き込みが 16〜19 秒、3 回は 60 秒で打ち切った）。待ちが目に見えなくなるので、使う人が気づかずに起動し直す形が増える。
  - (i) 前の Nib（A）が隠れて書いている間に引数なしで起動した Nib（B）は、A の前の一覧を読む。B を閉じれば B が後勝ちで書くので、A の一覧は残らない（開いていたファイルは `history.v1` から Ctrl+P の `@` で戻せる）。
  - (ii) A の書き込みが長く、その間に B を開いて閉じると、A の改名が後に着いて B の一覧を上書きする。`history.v1` も lock の無い「読む → 足す → 書く」なので片方の追記を失い得る（ADR 0059 の決定 2 / 0060 の決定 8 の後勝ちと同じ種類）。
  - 逆に、前は書き込みが 5 秒を超えると窓が「応答なし」になり、使う人が殺すと書き込みを失った。隠せばこれは起きない。差し引きで大きくは悪くならないが、「失うものは増えない」とは言えない。後続（#1347）: 前の Nib が書き終わるのを新しい Nib が起動で上限つきで待つ（今は単一起動の確かめが無い・`CreateMutex` / `FindWindow` は 0 件）。書き込み自体の遅さは #424 の領域。
- 窓を閉じた直後に Windows を終了し、隠れた Nib の書き込みが 5 秒を超えると、OS が Nib を終わらせ一覧と履歴の残りを失う（原子的な改名なので古い版が残るだけで、壊れはしない）。前は「応答なし」の窓が終了の画面に載り、待てた。普段の 0.5 秒では起きない。`WM_ENDSESSION` の道は隠さないので、Nib が開いたまま OS の終了が来た場合は前と同じ。
- 変換の取り消しは IMM32 の `CPS_CANCEL` に頼る。IME が取り消しを無視して焦点を失うときに確定する形は試験で確かめていない（試用の手順: 変換中に × で閉じ、次の起動で「前回の未保存の編集」が問われないこと）。

## 追補 2026-11-11（#1499）: 描画を失って聞く間だけ窓に下地を掛ける

窓の Mica を外した（#1488・ADR 0008 決定 9 の追記）後、`abandon()` → `end_window` が取消の無い「描画できなくなったので閉じます。保存しますか。」を聞く間、描けない窓は縁と影だけの見えない矩形になった（レビュー V-1497 の L-b）。`end_window` は `exit_plan` の値が `confirm_each_tab_without_cancel` のときだけ（`WindowBackdrop` の `needs_question_backdrop`）、箱を出す前に `show_question_backdrop` で `DWMWA_SYSTEMBACKDROP_TYPE` = `DWMSBT_MAINWINDOW` を掛ける（失敗は無視）。窓はこの後 `leave(SessionEnd::rendering_lost)` で必ず壊れるので外さない。`recover()` が成功した道とすぐ終わる道（`leave_now`）では掛けない。`WS_EX_NOREDIRECTIONBITMAP` の窓では GDI の塗りも class の背景ブラシも画面に出ないので（ADR 0013 の追補 #1488）、下地は Mica だけ。角の約 4 px の点はこの非常時だけ受ける（#1496）。契約は `nib_window_tests --question-backdrop`。

## 追補 2026-11-13（#1625）: 捕まえていない例外の終わり方は `exit_plan` の外の道

決定 2 の表の「プロセスが殺される（タスクマネージャ・クラッシュ）」の行のうち、C++ の例外が誰にも捕まらなかった（`noexcept` を抜けたを含む）終わり方には、ADR 0137 の追補 #1625 の最後の砦を足した。UI スレッドで落ちたときは、決定 9 と同じ同期の退避を 1 回だけ回してから、既定の終わり方（`std::set_terminate` が返した前の手続き・UCRT の既定は `abort`）へ渡す。箱は出さず、窓にも触れない。使う人への知らせは、次の起動の「前回の未保存を戻しますか」（ADR 0137 の決定 6）が担う。

- **`ExitCause` と `SessionEnd` に値（`defect`）を足さない。** 2 つの enum は `end_window` / `leave` を通る終わり方の値だが、最後の砦はどちらも通らない。`DestroyWindow` も `leave` も一覧の書きも呼ばず、壊れた状態で窓の手続きを回さない。値を足しても、`exit_plan`・`ExitPlanTests`・`EditorControllerDocuments`・`EditorWindowLifecycle` の `switch` に、何もしない行が増えるだけになる。そこで `exit_plan` の外の道として、ここと ADR 0137 に書く。
- 決定 1 の「本窓を壊すのは `leave` だけ」は変えない。最後の砦は窓を壊さず、窓の手続きも替えない。process は既定の `abort` で終わる（製品の Release は `__fastfail` で WER の記録が残る・終了コードは CRT の値のまま）。
- SEH（アクセス違反・stack の溢れ）とプロセスが殺される経路は、今までどおり該当なし（定期の退避だけ）。

## 追補 2026-12-15（#2287）: frame の待ちが切れても、作り直しを試さずに窓を閉じない

### 文脈

`Direct2DRenderer::render` は描く前に flip model の待機可能オブジェクトを `WaitForSingleObjectEx(latency_, 1000, TRUE)` で待つ（ADR 0007 の追補・#888）。`WAIT_OBJECT_0` 以外は `RenderFailure::swap_chain` になり、`present` は決定 2 の「device lost のときだけ作り直す」に従って `recover()` を通さず `abandon()` へ送った（未保存 0 なら箱なしで閉じる）。一時の GPU の停止（TDR の手前・GPU の強い取り合い・WARP の間の CPU の混み）でも、device は生きたまま待ちだけが 1 秒で切れうるので、救いの道を飛ばして窓が閉じる。

実機（2026-12-15・`D:/NeNeNib/outputs/20261215/render-loss/`）: 最小化（未保存あり・なし）・画面の外・覆う・`SW_HIDE`・最小の大きさの 11 試行で窓が閉じたのは 0 回。1 回の描画は中央値 0.24〜0.36 ms・最大 7 ms・500 ms を超えた回は 0（待ちは vsync にも DWM の合成にも縛られていない）。窓の見え方では起きず、残る引き金（TDR・GPU の停止・取り合い）は試していない。

### 決定

1. **待ちの結果は閉じた `FrameWait`（`signaled` / `timed_out` / `failed`）に分ける**（`frame_wait_of`・`src/ui/win32/FrameWait.hpp`）。`render` は `signaled` かどうかだけを比べ、今は `timed_out` と `failed` を同じ扱い（決定 2）にする。2 つを分けて持つのは、待ちの handle が壊れた（`failed`・作り直しでしか直らない）と GPU が遅い（`timed_out`）を後で知らせや数え方で分けるとき、`DWORD` を読み直さずに済ませるため。待ちは alertable にしない（`FALSE`。窓のスレッドに APC を積む物は製品に無い）。上限 1,000 ms・swap chain の作り・`Present` の引数は変えない（ADR 0007 / 0132）。
2. **時間切れ・待ちの失敗のときは `ID3D11Device::GetDeviceRemovedReason` を見る。** device が外れていれば `RenderFailure::device_lost`（決定 2 の作り直しの道）、生きていれば新しい `RenderFailure::frame_wait`。
3. **次の一歩は application の純関数 `render_step(RenderFault, 続けて立たなかった回数)` が `RenderNext`（閉じた `RenderStep`＝`skip_frame` / `recover` / `abandon` と、窓が次に覚える数）で返す。** ui は `RenderFailure` を `RenderFault`（`device_lost` / `frame_wait` / `other`）へ写して従うだけ。device lost は作り直し、ほかの描画の失敗は終わり（今日どおり）。frame の待ちは、その frame を描かずに飛ばして描き直しを積み直し（`invalidate(RepaintCause::other)`）、続けて `frame_wait_skip_limit`（3・`RenderStep.hpp` の 1 か所）回飛ばした後にまた立たなければ `recover()` を 1 回試し、作り直した後も立たなければ `abandon()`。1 回でも描けたら数え直す。数えるのは回数だけで時計を読まない。数は窓（`EditorWindow::skipped_frames_`）が持つが、数を増やすのは `render_step` で、窓は返った数を置くだけ（作り直しの一歩でも数が進むので、作り直した後の待ちの切れは終わりになる。この境目も表と畳みの試験で守る）。
4. **同じ分け方を待ちの 3 つの入口に通す。** `present`・本物の device の採用（`adopt_device`）は `follow_failed_frame` の 1 本、`start_rendering`（起動と `recover()` の中）は「飛ばす」のときだけ renderer を残して成功にする（それ以外は今日どおり失敗）。`recover()` の中の frame も同じ数えを読むので、作り直しは frame の待ちでも 1 回だけ。サイズ・DPI・文字組みの失敗の扱いは変えない。採用（`adopt_device`）で本窓の最初の frame を飛ばしたときは、仮の renderer（WARP）を子窓に結んだまま残し（`covering_renderer_`）、本窓に描けた frame が `retire_cover` で Commit と DWM の合成を待ってから子窓を外して節目 `device_adopted` を打つ。本窓の HWND に WARP の swap chain は結ばない（ADR 0132）。本物の renderer を置く所で数を 0 に戻し、子窓（WARP）で数えた待ちの切れを本物の device へ持ち越さない。本窓の最初の frame を待つ間に窓の大きさが変わると、子窓は合わせるが子窓の WARP の swap chain は合わせない（起動直後の最長数秒だけなので受け入れる）。

### 理由

- device が外れていない待ちの切れは、作り直さなくても次の frame で立ちうる。数 frame ぶん描かずに待てば、使う人の文書を閉じる道に入らずに済む。続けて立たないときに限って決定 2 の作り直しを 1 回だけ試すので、「何度も再試行しない」（却下した選択肢）は守る。
- 1 回の待ちの上限は 1,000 ms のままなので、最悪は 4 回の待ち（約 4 秒）と作り直しの後の 1 回で終わりへ行く。WM_PAINT は優先の低い通知なので、待つ間も鍵やマウスの通知は間に処理される。

### 打鍵の道

立った時の道は `frame_wait_of(…) != FrameWait::signaled` の比べ 1 つ（`frame_wait_of` は `constexpr` で、前の `!= WAIT_OBJECT_0` と同じ比べになる）。描けた frame に足したのは数の 0 への書き込み 1 つと、子窓の仮の renderer が残っているか（`covering_renderer_ != nullptr`）の比べ 1 つで、確保・写し・関数の層は足していない。

### 検証

- application: `--exit-plan` に `render_step` の表（失敗の分け方 × 飛ばした回数・上限の前後と最大値）。
- ui: Debug のビルド（警告 0・tidy）。待ちの切れを注入する口は無いので、窓ありの確かめは決定 5 と同じく施主の試用に任せる。

### 限界

待ちの間（最大 1 秒 × 回数）は窓が描き変わらない。試したのは窓の見え方だけで、TDR・GPU の停止での動きは実機で確かめていない。
