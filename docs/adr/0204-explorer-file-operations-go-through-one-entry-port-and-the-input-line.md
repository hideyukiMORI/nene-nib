# ADR 0204 — 左の木からの「新しいファイル・新しいフォルダ・名前の変更・ごみ箱へ」は、型のある port 1 本と今の入力行を通し、名前の変更ではパスが付いて行き、ごみ箱へは 1 行で聞いて未保存のタブだけを残す

- 状態: 提案（実装の席・2026-12-08。設計席の先の決め（依頼書 `D:/NeNeNib/briefs/20261208/1014-file-operations-adr.md`）を書き、現物を調べて分かった事と案を足した。**hide の決め 2026-12-08**（確かめは聞く・ごみ箱へ送ったタブは未保存でなければ閉じる・名前は入力行・新しいファイルは開く）と**設計席の裁定 2026-12-08**（末尾）を書き込んだ。実装は段 B・#2226 がまとめ枝 57 に積まれた後）
- 日付: 2026-12-08
- Issue: #1014（ファイル操作）・#2119 の段 2 の一部（木のメニュー）と段 3 の一部（ファイルの操作）・前提 #2226（木の読み直し・別の席が実装中）
- 前提: ADR 0004 / 0062（worker 1 本・型のある port・`WorkCompleted`）/ 0010（`FilePort`・保存は UI のスレッドで同期・決定 12）/ 0056（脇の束は不変・置き換えは新しい `shared_ptr`）/ 0059（`UnloadedDocument`・`reach_tab`）/ 0078 とその追補 #1051 / #1790（操作の表・本文とタブの右クリックのメニュー）/ 0162 とその追補（エクスプローラー・#2119 段 1 の鍵の表と入力行）/ 0173 の決定 4（#1014 の最初の形・この ADR が置き換える）/ 0179（プレビューのタブ）/ 0194 の決定 7（入力行の「新しい名前: 」）/ 0202（`FileStamp`・`DiskState::missing`・保存の時の問い `missing_outside`）
- 規則: D66 / D67 / D82 / D130 / D134、FR-022、ARC-001 / ARC-003 / ARC-004 / ARC-007 / ARC-010 / ARC-011、CPP-002 / CPP-005 / CPP-011 / CPP-012 / CPP-017、CNF-016、QLT-014

## 文脈

hide の問い（2026-12-08）「ヘルプからファイルやフォルダの新規作成って出来たっけ？」→ 出来ない。hide の決め「入れて」。設計席の範囲: 入れるのは **新しいファイル・新しいフォルダ・名前の変更・ごみ箱へ** の 4 つだけ。入口は (1) 木に焦点があるときの鍵、(2) F1 の操作の一覧、(3) 木の右クリックのメニューと Menu キー / Shift+F10。

D130 の (1) は「削除はごみ箱（`FOF_ALLOWUNDO`・完全な削除は最初の段に入れない）」。切り取り・コピー・貼り付け（D130 の (2)・実機のクリップボード）とドラッグ＆ドロップ（(4)）は後の段。

### 調べて分かった現物（起点 `origin/chore/2222-integration-57`）

1. **木の状態** `ExplorerState`（`src/application/ExplorerState.hpp`）: `tree`・`selected`（見えている行の位置）・`focused`・`first_visible`・`hovered`・`g_pending`・`searched` と `searched_direction`・`/` の起点（`search_origin_path` は経路で覚える）。木 `core::ExplorerTree` は `path_of(node)`・`node_of(path)`・`folder_of_row(row)`・`visible_rows()` を持つ。ルートは行ではない（面の先頭のルート名の行は木の行に数えない）ので、ルートそのものを木から消したり名前を変えたりする道は初めから無い。
2. **鍵の表** は 2 か所: 意図の値 `ExplorerKeyKind`（application）と、窓の写し `explorer_keys`（`src/ui/win32/EditorWindowExplorer.cpp`・2 欄目が「仮想キーで引くか・文字で引くか」）。面の鍵はモードに依らない（ADR 0162 の 2026-12-07 の追補 8）。#2226 の席が `capital_r`（`R`・読み直し）を足している（未 push・作業木で確かめた）。
3. **鍵の順** は `EditorWindow::press_key`（`EditorWindowKeys.cpp`）: 入力行 → Vim の INSERT の鍵 → タブの鍵 → **操作の表**（`operation_for`）→ 面に焦点があれば面の鍵の表。**F2 は操作の表で `rename_symbol`（言語サーバーの名前の変更・両モード・#2004）に当たる**ので、今のままでは面に焦点があっても F2 は面へ来ない。Delete は `OperationShortcut.hpp` が写さない（`delete_selection` の行は表示だけ）ので面へ来る。
4. **右クリックのメニュー** は core の `ContextMenuKind{body, tab}`・項目は操作の表の列（`OperationText::context_menu` と `tab_menu` の `ContextMenuSlot{group, order, need}`）・使えるかは `ContextMenuNeed`・開いているメニューは application の `ContextMenuOpen`。窓の側（`EditorWindowContextMenu.cpp`）は、面に焦点があるとき本文の右クリックと Shift+F10 を開かない（`in_text_body` と `open_context_menu_from_keys` が `explorer_focused()` で抜ける）。**メニューの行は `EditorOperation` の値なので、「開く」を載せるには操作が 1 つ要る。**
5. **入力行** は `core::SearchLine` の `InputLinePrompt` の 1 本（`:` `/` 検索・置換・行へ移動・言語サーバーの「新しい名前: 」（`rename`・初めの文字を置ける `opened_rename(preset)`）・面の `/` `?`（`explorer_forward` / `explorer_backward`））。IME・貼り付け・Esc の取消（`cancel_command_input` の 1 本）・Enter・長さの上限（`input_line_limit`）は全部この 1 本が持つ。描画はステータスバーの左。
6. **#2226 の読み直しの口**（作業木 `D:/NeNeNib/worktrees/2226-explorer-refresh` の未 push の差分）: `EditorController::refresh_explorer_folder(folder)`（「そのフォルダ 1 つの読み直しを頼む」）と、読み直しで開いた枝と選びを名前（経路）で引き継ぐ `ExplorerTree` の置き直し。名前は #2226 の PR で決まる。
7. **文書のパスを付け替える口は無い。** 脇の束を置き換える前例は `EditorState::with_parked_diagnostics(position, …)`（読み込み済みの脇の束を写して新しい `shared_ptr` に置き換える）。`UnloadedDocument` の `path` を替える口も無い。パスに結び付いている物: 題名（`tab_title_for`）・言語（`language_of_path`）・言語サーバーの文書の URI・閉じたときの履歴 `history.v1`・一覧 `session.v2`・`Document::stamp` と `disk`（ADR 0202）。自動退避は `AutosaveId` で名指しするのでパスに依らない。
8. **ADR 0173 の決定 4**（#1014 の最初の形・受理済み）は、`d` に「y / n」の 1 行の問い・**開いているタブのファイルを消すときは先にタブを閉じる**・`FileOperationPort{rename, trash, create_file, create_folder}`・Ex の `:Rename` `:Delete`、と書いている。hide の決め 2026-12-08 で、確かめ（y / n）はそのまま、タブの扱い（未保存なら聞かずに残す）を改める。また同じ ADR の強制の表は「ファイル操作が adapter の 1 本・ごみ箱: **active**」と書いているが、**実装は無い**（`IFileOperation` も `FileOperationPort` も `src` に無い・2026-12-08 に grep した）。`planned` を `active` と書いた状態だったので、この ADR と同じ commit で ADR 0173 に追補を足し、強制の行を planned に直した（ADR 0001・設計席の裁定 6）。
9. **COM のアパート**: UI のスレッドは `wWinMain` が `COINIT_APARTMENTTHREADED`（ファイルの箱のため）。worker の仕事の中で STA を作って shell の COM を呼ぶ前例がある（`Win32RevealAdapter` → `RevealCall.cpp` の `reveal_in_shell`: 仕事ごとに `CoInitializeEx(COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)` → `SHOpenFolderAndSelectItems` → `CoUninitialize`）。
10. **装置の予約名の判定** は `src/core/LinkDestination.cpp` の無名名前空間の `device_name`（CON PRN AUX NUL CONIN$ CONOUT$・COM / LPT ＋ 数字か上付きの ¹²³・最初の `.` より前・ASCII の大小を畳む）。

### `IFileOperation` の文書（Microsoft Learn・2026-12-08 に読んだ）

- 「IFileOperation can only be applied in a single-threaded apartment (STA) situation. It cannot be used for a multithreaded apartment (MTA) situation.」— <https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nn-shobjidl_core-ifileoperation>
- 旗（`SetOperationFlags`）: `FOF_ALLOWUNDO`（undo の情報を残す・Vista 以降はユーザーのセッションの範囲）・`FOFX_RECYCLEONDELETE`（Windows 8 から・消すときにごみ箱へ送る）・`FOFX_ADDUNDORECORD`（Windows 8 から・使う人の操作として undo の列に載せる・`FOF_ALLOWUNDO` より推奨）・`FOF_NOCONFIRMATION`（出る箱に「すべてはい」で答える）・`FOF_WANTNUKEWARNING`（ごみ箱ではなく壊すときに警告・`FOF_NOCONFIRMATION` を一部上書き）・`FOF_NOERRORUI` と `FOFX_EARLYFAILURE`（誤りで全体を止める）・`FOF_SILENT`（進みの箱を出さない）・`FOF_RENAMEONCOLLISION`（同じ名前なら別名にする）。**呼ばなければ既定は `FOF_ALLOWUNDO | FOF_NOCONFIRMMKDIR`**。— <https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperation-setoperationflags>
- `IFileOperationProgressSink::PreDeleteItem(dwFlags, psiItem)`: 誤りの値を返すと「the delete operation and all subsequent operations pending … are canceled」。`dwFlags` は `TRANSFER_SOURCE_FLAGS` で、`TSF_DELETE_RECYCLE_IF_POSSIBLE`（0x80）は「Recycle on file delete, if possible」。— <https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperationprogresssink-predeleteitem>・<https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/ne-shobjidl_core-_transfer_source_flags>
- `PostDeleteItem` の `psiNewlyCreated` は「ごみ箱の中の項目・完全に消したときは NULL」。— <https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperationprogresssink-postdeleteitem>
- `NewItem` と `RenameItem` は宣言だけで、`PerformOperations` で行う。`PostRenameItem` の新しい名前は「might not be the name that you asked for, given collisions and other naming rules」。— <https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperation-newitem>・<https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifileoperationprogresssink-postrenameitem>
- **文書に無い所**: 「ごみ箱へ送れない（ネットワーク・ごみ箱の無いドライブ・大きすぎる）ときに `PreDeleteItem` の `dwFlags` から `TSF_DELETE_RECYCLE_IF_POSSIBLE` が落ちる」は Microsoft の文書に書いていない。第三者の実装（Python の send2trash の Windows の sink）がこの形で「完全に消す」を断っている。決定 4 は、この判定に加えて `PostDeleteItem` の `NULL` も見る 2 段にする。

## 決定

1. **4 つの動きと、何に効くか。**
   - **新しいファイル**: 空のファイル（0 バイト）を作り、**作ったらそのまま開く**（タブ・固定のタブ `OpenedAs::pinned`・焦点は本文へ・hide の決め 2026-12-08）。
   - **新しいフォルダ**: 空のフォルダを作り、開かずに木でその行を選ぶ（焦点は面に残す）。
   - **名前の変更**: 選んだ行のファイルかフォルダの名前だけを替える（同じフォルダの中・移動はしない）。名前の変更の後もその行を選んだまま。
   - **ごみ箱へ**: 選んだ行のファイルかフォルダを、**y / n の 1 行で確かめてから**ごみ箱へ送る（決定 9・hide の決め 2026-12-08）。**完全に消す道は作らない**（D130 の (1)）。
   - 作る場所（新しいファイル・フォルダ）: 選んだ行がフォルダならその中、ファイルならその親（`folder_of_row`）、「…」の行ならその親、選んだ行が無ければルート。名前に `\` `/` を含めて下のフォルダを一度に作る形（nvim-tree の `a` の `foo/bar.txt`）は入れない（名前が不正として断る・後の段）。

2. **入口は 3 つ。どれも同じ意図を送る。**
   - (a) **木の鍵**: Vim の手つきの `a`（新しいファイル）・`A`（新しいフォルダ）・`r`（名前の変更）・`d`（ごみ箱へ）と、Windows の手つきの **F2**（名前の変更）・**Delete**（ごみ箱へ）。`ExplorerKeyKind` に 6 値（`a` `capital_a` `r` `d` `f2` `del`・`delete` は C++ の予約語なので名前は実装で決める）、窓の表 `explorer_keys` に 6 行（a A r d は `WM_CHAR` の文字・F2 と Delete は仮想キー）。面の鍵はモードに依らない（今の決まりのまま）ので、6 つとも通常と Vim の両方のモードで効く。
   - **F2 の順**（設計席の裁定 1）: 面に焦点があり入力行が無い間は、面の鍵が操作の表（`rename_symbol`）より先。「操作の表より先に当たる」を決める所は 1 か所で、面の鍵の表 `explorer_keys` の行の印（印の付く行は今は F2 だけ）。ui の `press_key` は「面に焦点があれば印の付いた面の行を先に引く」1 か所の呼び出しだけで、鍵ごとの `if` を足さない。第 2 の表は作らない。面に焦点が無ければ F2 は今までどおり `rename_symbol`。
   - (b) **F1 の操作の一覧**: `EditorOperation` に 4 値（名前は実装で grep して決める・案 `explorer_new_file` `explorer_new_folder` `explorer_rename` `explorer_trash`）。鍵の行は無い（`OperationModes::both` で `std::nullopt`・鍵は面の表）。そのため F1 の一覧の鍵の欄は空になる（面の鍵を一覧に見せる口は無い・後の段）。窓の `runner_of` に 4 行。
     - 面が出ていない・行を選んでいないとき: **新しいファイル・フォルダ** は「選んだ行 → 設定のルート → 今の文書のフォルダ」の順で最初に在る場所に作る（どれも無ければ 1 行「作る場所がありません」）。面が出ていなければ面は出さない（作ったファイルは開く・フォルダは 1 行で知らせる）。**名前の変更・ごみ箱へ** は選んだ行が要り、無ければ 1 行「左の木で行を選んでください」で何もしない（今の文書に効かせるのは後の段の `:Rename` `:Delete`）。この 2 つは設計席の決め（2026-12-08）。
   - (c) **木のメニュー**（決定 8）: 開く・新しいファイル・新しいフォルダ・名前の変更・ごみ箱へ。「開く」は 5 つ目の操作 `explorer_open`（Enter と同じ）を足し、F1 の一覧にも出す（メニューの行は操作の値・操作は全部一覧に出る、の決まりを崩さない・設計席の裁定 2）。行を選んでいなければ 1 行で何もしない（名前の変更と同じ）。

3. **名前を打つ所は、今の入力行（ステータスバーの左）を使う。木の行の中では打たない**（hide の決め 2026-12-08）。
   - `InputLinePrompt` に 3 値（`explorer_new_file`「新しいファイル: 」・`explorer_new_folder`「新しいフォルダ: 」・`explorer_rename`「新しい名前: 」）を足し、`SearchLine` に開く口を 1 つ（`opened_explorer_entry(prompt, preset)`・名前の変更は今の名前を置いてキャレットは末尾・`opened_rename` と同じ `preset_input`）。IME・貼り付け・Esc の取消・Enter・長さの上限・プロンプトの描画は入力行の 1 本のまま（新しい入力の部品・色・書式を足さない・ARC-001）。照合器へも検索の履歴へも渡さない（言語サーバーの「新しい名前: 」と面の `/` と同じ）。
   - 打っている間に裏で木の行がずれても、対象は**開いたときの経路**で覚える（行の番号で覚えない・面の `/` の `search_origin_path` と同じ考え）。開いた時点の経路は `ExplorerState` に 1 欄（案 `naming_path`）。
   - 窓が焦点を失っても入力行は開いたまま（今の入力行と同じ）。決めるのは Enter だけ。
   - 選んだ行が消えた（読み直しで無くなった）後の Enter は 1 行「見つかりません」で何もしない。
   - Windows のエクスプローラーの「行の中で打つ」形は、部品（行の中のキャレット・IME の候補の窓の位置・選択の範囲）を新しく作ることになるので入れない（後の段の候補・決定 12）。

4. **名前の検査は core の純関数 1 本。** `entry_name_problem(std::string_view name) -> std::optional<EntryNameProblem>`（閉じた enum: `empty`・`forbidden_character`（`\ / : * ? " < > |` と U+0000〜U+001F）・`trailing_dot_or_space`・`reserved`（装置の予約名）・`dot_name`（`.` と `..`）・`too_long`（UTF-16 で 255 を超える））。予約名は `LinkDestination.cpp` の `device_name` を core の共有の見出しへ出して 2 か所で読む（表を 2 つにしない）。検査は Enter のときに 1 回（打っている間は検査しない・知らせは 1 行）。既に在るかは adapter が作る・名前を変えるときの OS の答えで決める（先に調べてから作る形にしない・競り合いを作らない）。大小だけを変える名前の変更（`a.txt` → `A.txt`）は「既に在る」にしない（同じファイル）。

5. **port は型のある 1 本 `FileEntryPort`（application に宣言・adapter は `src/adapters/win32` の `Win32FileEntryAdapter`）。**
   - 同期の 3 つ（UI のスレッド・`FilePort::write` と同じ置き方・ADR 0010 の決定 12）:
     - `create_file(folder, name) -> std::expected<core::FilePath, FileEntryFailure>`: `CreateFileW(CREATE_NEW)` で作ってすぐ閉じる（既に在れば `ERROR_FILE_EXISTS` → `already_exists`。先に調べない）。
     - `create_folder(folder, name) -> std::expected<core::FilePath, FileEntryFailure>`: `CreateDirectoryW`（`ERROR_ALREADY_EXISTS` → `already_exists`）。
     - `rename(path, name) -> std::expected<core::FilePath, FileEntryFailure>`: `MoveFileExW(old, new, 0)`（`MOVEFILE_REPLACE_EXISTING` を付けない＝上書きしない・同じフォルダの中だけ）。
     - 作る・名前を変えるのに `IFileOperation` を使わない理由: 名前が「頼んだ名前と違う」ことがある（文書の `PostRenameItem` の注意・拡張子を隠す設定と表示名）、STA と COM の費用、OS の undo の列に載せる要が無い。Win32 のファイルの API なら名前はバイトどおりで、失敗は `GetLastError` の値で決まる。ADR 0173 の決定 4 の「adapter は `IFileOperation` の 1 本」をこの理由で改める（設計席の裁定 3）。port は `FileEntryPort` の 1 本のまま。
   - 裏の 1 つ（worker・`Win32RevealAdapter` と同じ形）:
     - `trash(TrashRequest{path, ticket})`（頼んですぐ戻る）と `collect() -> std::vector<TrashOutcome>`（`WorkCompleted` の後に UI のスレッドで引く）。券は比べない（頼みは worker の 1 本で順に走り、待っている数 `trashes_pending_` で足りる・レビュー n-3 の裁定 2026-12-09）。券は結果を見分ける欄として残す。
     - adapter は worker の仕事の中で STA を作り（`CoInitializeEx(COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)`・`RevealCall.cpp` と同じ）、`CoCreateInstance(CLSID_FileOperation)` → `SetOperationFlags(FOF_ALLOWUNDO | FOFX_ADDUNDORECORD | FOFX_RECYCLEONDELETE | FOF_SILENT | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_NOERRORUI | FOF_NOCONFIRMMKDIR | FOFX_EARLYFAILURE)` → `Advise(sink)` → `DeleteItem` → `PerformOperations` → `GetAnyOperationsAborted`。`SetOwnerWindow` は呼ばない（持ち主の窓は渡さない・port に HWND を足さない・adapter が HWND を知らずに済む・設計席の裁定 2026-12-09）。OS の箱が出るのは下の (iii) の場合だけ。COM の所有は `ComPtr`（CPP-017）。sink は `IFileOperationProgressSink` を実装する 1 型（`SDK-ABI` の印の表に足す・CPP-019）。
     - **完全に消すことを断る 3 段**: (i) `PreDeleteItem` で `dwFlags` に `TSF_DELETE_RECYCLE_IF_POSSIBLE` が無ければ `HRESULT_FROM_WIN32(ERROR_CANCELLED)` を返して止める → `not_recyclable`。(ii) `PostDeleteItem` の `psiNewlyCreated` が `NULL` なら、(i) をすり抜けて消えた → `recycled_permanently`（起きないはずの値・1 行で「完全に消えました」と正直に知らせる・黙らない）。(iii) **`FOF_WANTNUKEWARNING`**（文書のある 3 段目・レビュー m-1 の裁定 2026-12-09）: 文書は「ごみ箱でなく壊すときに警告し、`FOF_NOCONFIRMATION` を一部上書きする」。(i) が効かずに完全に消える寸前だけ OS の箱が聞き、取り消せば `GetAnyOperationsAborted` → `cancelled`（1 行も出さない）。箱は持ち主の窓の無い worker のスレッドから出る。判定は純関数 `recycle_allowed(DWORD flags)` に出して試験し、旗は `trash_flags`（`TrashCall.hpp`）を `nib_adapters_file_entries` が見る。
     - **なぜ裏か**: ごみ箱へ送るのに掛かる時間は、ローカルの小さなファイルなら速いが、大きなフォルダ（ごみ箱の容量の計算で中を歩く）・OneDrive・遅いネットワークで秒の単位になり得る。UI のスレッドで呼ぶと窓が止まる。スレッドは足さず、`Win32Worker` の 1 本の上に載せる（ADR 0004 / 0062 の決まりのまま）。費用: 走っている間は同じ worker の他の仕事（フォルダの読み・自動退避・大きなファイルの読み・プレビュー）が後ろで待つ。読み直し（#2226）は後ろに並ぶので、ごみ箱へ送った後の木の読みが前の中身を拾うことは無い。窓を閉じるときに走っていれば、worker の終わりが仕事の終わりを待つ（取り消しの口は使わない）と読んでいる。ごみ箱だけ worker・ほかは同期は設計席の裁定 4。**B1 で確かめる 2 つ**: メッセージを回さない STA の worker で `PerformOperations` が止まらないか、窓を閉じる途中に走っている仕事の扱い。だめなら席は止まって報告する。
   - **失敗の閉じた enum `FileEntryFailure`**（同じ名前は無い・grep 済み）: `already_exists`・`access_denied`・`not_found`・`invalid_name`（OS が名前を断った・`ERROR_INVALID_NAME` など・core の検査をすり抜けた物）・`in_use`（`ERROR_SHARING_VIOLATION`・ほかのプログラムが開いている）・`not_recyclable`・`recycled_permanently`・`cancelled`（`GetAnyOperationsAborted`）・`failed`（そのほか）。application は `ui_text` の 1 行に写す。`FileFailure`（開く・保存）は混ぜない（意味が違う値が増える）。
   - 経路は `FilePort` の adapter と同じ写し（UTF-8 → UTF-16・長い経路の扱いも同じ 1 本）。

6. **開いているタブを守る。**
   - **名前の変更**: 名前を変えたファイル、または名前を変えたフォルダの下のファイル（`core::folder_contains`）を開いているタブは、**全部のタブ（アクティブ・読み込み済みの脇の束・まだ読んでいない文書）でパスが付いて行く**。本文・未保存の印・undo・キャレット・自動退避（`AutosaveId`）は変えない。ただし動いたタブの自動退避の帳面の値は、どの改訂番号とも食い違う値に置き換える（帳面に在る番号だけ）。次の `AutosaveTick` は未保存なら新しいパスの写しを `store` し、保存済み・閉じたタブなら古い写しを `discard` する（復元は写しのパスでタブを作るので、古いパスの写しを残さない・レビュー m-4 の裁定 2026-12-09 と 2 回目のレビュー m-B・帳面を書き換えるだけで `AutosavePort` は呼ばない）。付いて行く物: 題名・言語（拡張子で変われば `language_of_path` で決め直す・名前を付けて保存の後と同じ道を通す）・`Document::stamp` はそのまま（名前の変更で中身と時刻は変わらない）。言語サーバーへ開いた文書は、動いたタブの分を全部の席で古い URI のまま `didClose` して診断を片付け（`close_moved_language_documents`）、開き直すのは apply の終わりの同期の 1 本（アクティブな文書は新しい URI と言語・root で受ける席に `didOpen`、脇のタブはアクティブになったときに開く。名前を付けて保存の後と同じ道・2026-12-10 の追記・#2230）。
   - **付け替えの口**: `EditorState` に `with_paths_moved(const core::FilePath &from, const core::FilePath &to) const` を 1 つ足す。帯の位置を引数に取らない（CLAUDE.md の「タブの位置を引数に取る編集の関数を足さない」に当たらない）。アクティブの `Document::path` を替え、脇の列は `with_parked_diagnostics` の前例と同じく、当たる束を写して新しい `shared_ptr<const DocumentState>`（と `shared_ptr<const UnloadedDocument>`）に置き換える（置いた束を書き換えない・ADR 0056 の決定 2 のまま）。アクティブ以外を広げない・読まない（ADR 0059 のまま）。この口は ADR 0056 / 0059 の決まりを変えない（設計席の裁定 5・2026-12-08）。
   - **ごみ箱へ**（hide の決め 2026-12-08）: 送ったファイル（とフォルダの下のファイル）を開いているタブは、
     - **未保存でなければ閉じる**。閉じる道は今のタブを閉じる道の 1 本（脇は `with_closed`・アクティブは `close_active_tab`）。閉じたファイルの履歴（`history.v1`）には**記録しない**（捨てたファイルを最近の一覧に出さない・レビュー m-5 の裁定 2026-12-09）。未保存でないので「保存しますか」は出ない。まだ読んでいない文書（`UnloadedDocument`）は未保存を持たないので、この側（帯から外す）。
     - **未保存なら閉じずに残す**（本文を失わない・「保存しますか」は聞かない）。残したタブは `Document::disk = DiskState::missing` を置き（`with_paths_missing(path)` を `with_paths_moved` と並べて 1 つ・帯の位置を取らない）、次の保存で ADR 0202 の決定 6 の `missing_outside`（元の場所に作り直す / 別の名前で保存 / キャンセル）に当たる（黙って作り直さない・D134 の (3)）。ADR 0202 の段 2 のタブの取り消し線が入れば、同じ `missing` で線が出る。
     - **完全に消えた**（決定 5 の (ii) が当たった `recycled_permanently`）ときは、タブを閉じずに `with_paths_missing` と親の読み直しだけを通し、1 行「完全に消えました」を出す（レビュー m-2 の裁定 2026-12-09・本文を残し、次の保存は ADR 0202 の道）。
     - 1 行の知らせ: 閉じたタブの数と残したタブの数（例「ごみ箱へ送りました。開いていたタブを 2 つ閉じ、未保存の 1 つは残しました」）。
     - **閉じるタブが帯の全部のとき**（hide の決め 2026-12-08）: 窓は閉じず、無題のタブを 1 つ置いてから閉じる。自分でタブの × を押したときの D22（最後のタブを閉じたら窓を閉じる）は今のまま。
   - **読みかけのタブ**（`readings()` に在るパス）を名前の変更・ごみ箱の対象に含むときは断って 1 行（読み終わってから）。
   - ADR 0173 の決定 4 の「先にタブを閉じる（未保存なら保存の問い）」は、この決定（未保存なら聞かずに残す）で改める。

7. **操作の後の木。** #2226 の読み直しの口（決定の時点の名前は `refresh_explorer_folder`）で、**親フォルダ 1 つ**を読み直す（新しいファイル・フォルダは作った所、名前の変更とごみ箱は親）。読み直しが届いたら、`ExplorerState` に 1 欄（案 `wanted_path`）で覚えた経路の行を選ぶ（新しく作った行・名前を変えた後の行）。ごみ箱へ送った後は、#2226 の「消えた行を選んでいたら近くの行へ」の規則のまま。フォルダの名前を変えたときの開いていた枝は、#2226 の引き継ぎが名前で引くので閉じる（引き継がない・後の段）。面が消えていれば読み直さない（#2226 のまま）。

8. **木のメニュー**（ADR 0078 の追補 #1051 / #1790 の部品を使い回す）。
   - core: `ContextMenuKind` に `explorer` を 1 値、`OperationText` に列 `explorer_menu`（`std::optional<ContextMenuSlot>`）を 1 欄、`ContextMenuNeed` に `entry`（ファイルかフォルダの行を選んでいる・「…」の行とルート名の行では薄い）を 1 値。並びは「開く｜新しいファイル・新しいフォルダ｜名前の変更・ごみ箱へ」（群 0・1・2）。`explorer_menu_items(situation)` を `tab_menu_items` と同じ形で 1 本。
   - 開く口: 面の上の右の押しと離しが同じ行のときだけ（ADR 0056 の決定 9）。押した時点でその行を選び、面に焦点を移す（Windows のエクスプローラーと同じ）。行の無い所（行の外・空き）ではルートに向けて「新しいファイル・新しいフォルダ」だけが使える（ほかは薄い）。面に焦点があるときの Menu キー / Shift+F10 は、選んだ行の下に開く（今は `open_context_menu_from_keys` が面の焦点で抜けて `DefWindowProc` へ渡している所を、面のメニューへ写す）。
   - 意図は 1 つ足す（案 `OpenExplorerMenu{x, y, row}`）。開いている間の鍵とマウス・閉じ方・選んだ行の実行は今の `StepContextMenu` `ChooseContextMenu` `CloseContextMenu` のまま。選んだ行は `operation_request` の道で `run_operation` の 1 本へ（鍵・F1・メニューのどれから来ても同じ）。

9. **確かめの問い。**
   - **ごみ箱へ送る前に y / n の 1 行で聞く**（hide の決め 2026-12-08・ADR 0173 の決定 4 のまま）。鍵（`d`・Delete）・メニュー・F1 の一覧のどこから選んでも聞く。問いは今の入力行の 1 本に 1 値（案 `InputLinePrompt::explorer_trash_confirm`）を足す形で、`:s///c` の問い（`substitute_confirm`・プロンプトの文字を出さず文を出し、打った文字を答えとしてだけ読む）と同じ作り。文は「「{0}」をごみ箱へ送りますか (y/n)」（フォルダは「フォルダ「{0}」と中身を…」・3 列）。`y` で送る・`n` と Esc で取りやめ（1 行も出さない）。**ほかのキー（y / n のほかの文字・Enter・行の編集・貼り付け・Vim の鍵）は問いを取り消して送らない（そのキーは捨てる）**。合図（`WorkCompleted` `WindowActivated` など）では閉じない。ほかの使う人の操作（タブの切り替え・木のクリックなど）は、その前に問いを送らずに閉じて操作はそのまま通す。木に焦点があるときの F2 もこの側で、問いを送らずに閉じて名前の変更の行が開く（`press_explorer_first` が入力行を見ずに `ExplorerKey{f2}` を送る・2 回目のレビュー n-D）（設計席の決め 2026-12-09・レビュー n-1・hide には事後に伝える。「ほかの文字は捨てて待つ」へ戻すなら `declined_trash` の 1 か所）。対象は問いを開いたときの経路で覚える（決定 3 の `naming_path` と同じ欄）。TaskDialog は使わない（1 行の問いで足りる・`ask_save` は保存の問いの 1 本のまま）。
   - 名前の変更で拡張子が変わるときは聞かない（設計席の決め 2026-12-08・Windows のエクスプローラーは聞く。言語が変われば 1 行で知らせる）。

10. **意図と合図の側。** 足す意図（案）: `ExplorerKey` の新しい値（今の意図のまま）・`OpenExplorerMenu`・ごみ箱の問いの答えは入力行の今の道（新しい意図は足さない）・ごみ箱の結果は `WorkCompleted` の `collect` で棚（`trash_shelf_`）に置き、片付け（タブを閉じる・missing・親の読み直し・1 行）は意図の出口の 1 か所 `settle_transient` の `settle_trashes` が行う。Ctrl+Tab の歩き・本文の IME の変換・Vim の待ち（`vim_waits_for_key` の 1 本: 回数・オペレータ・次の 1 鍵・レジスタ・`map` の左辺・イージーモーションの印・INSERT の外で命令を待つ `Ctrl-o` の印・#2241）・入力行（`:` 検索・名前の行・Ctrl+P の面）が開いている間（揃った読みを留める `reads_held` の 1 本・2 回目のレビュー m-A と n-A）は棚に残し、それらが終わった後の最初の意図の出口で片付ける。静かなときは同じ合図の出口で片付ける（ADR 0162 の追補 14 の「`WorkCompleted` の中の知らせの例外」と同じ形で、ごみ箱の結果の 1 行を置く・レビュー m-3 の裁定 2026-12-09）。契約は `--background-work`（歩き・変換・待ち・map の待ち・入力行・録画・`.`・undo を動かさない）。どれも使う人の操作の側（`keeps_tab_walk` と `begin_intent` の表に載せない・`is_signal` ではない）。

11. **文と手引き。** `UiMessage` に、操作 5 つの名前と説明・プロンプト 3 つ・ごみ箱の問いの文 2 つ（ファイル・フォルダ）・成功の 1 行 4 つ・失敗の 1 行（`FileEntryFailure` と `EntryNameProblem` の値ごと）・「行を選んでください」「作る場所がありません」を 3 列（日・英・簡体中国語）に足す（CNF-016）。手引き 3 言語の「ファイルとプロジェクト」の章と README の「できること」に 1 項。`settings` に鍵を足さない（v7 は閉じている・D129）。

12. **後の段（この ADR では作らない）。** Ex の `:Rename {name}` `:Delete`（今の文書に効かせる・ADR 0173 の決定 4 の残り）・切り取り / コピー / 貼り付け（D130 の (2)）・ドラッグ＆ドロップ（D130 の (4)）・「パスをコピー」と「エクスプローラーで開く」を木のメニューに載せる（タブのメニューの `copy_path` `reveal_in_explorer` を列 `explorer_menu` に置くだけで足りる見込み）・行の中で名前を打つ形（Windows のエクスプローラーの形・hide の決め 2026-12-08 で今回は入れない・後の段の候補）・下のフォルダを一度に作る名前（`a/b.txt`）・複数の行を選んで一度に・Nib の中の undo（ごみ箱から戻すのは OS のごみ箱か、エクスプローラーの Ctrl+Z）。

## 段の切り方（段 B）

| 段 | 中身 | 試験 |
|---|---|---|
| **B1** | core の `entry_name_problem`（と予約名の表の共有）・application の `FileEntryPort` と `FileEntryFailure`・adapter `Win32FileEntryAdapter`（同期の 3 つ・裏の `trash`・sink・`recycle_allowed`）・合成ルートの束ね | `nib_tests --entry-names`（不正な字・末尾・予約名・長さ・大小の違いだけの名前・空）。`nib_adapter_tests --file-entries`: 一時フォルダは adapters の試験の置き場の 1 本 `TemporaryTestDirectory`（#1103）で作る。この置き場は `GetTempPathW` の下（既定は C ドライブの Temp）で前からの形なので、この件では変えない（設計席の裁定 2026-12-08）。作る・既に在る・名前の変更・大小だけの変更・上書きしない・在るファイルを開いたままの名前の変更が `in_use`・無い経路が `not_found`。**本物のごみ箱は汚さない**: 試験はごみ箱へ送る成功の道を通さず、(a) `recycle_allowed` の純関数、(b) 無い経路の `trash` が `not_found`、(c) adapter の内部の関数に「断る」方針を渡せる形（製品は `recycle_allowed`・試験は「いつも断る」）で、本物の `IFileOperation` を呼んでもファイルが残り `not_recyclable` が返ること、だけを見る。成功の道（ごみ箱に入り、エクスプローラーの Ctrl+Z で戻る）と「ごみ箱へ送れない場所」の見分けは、席は確かめない（本物のごみ箱・ネットワークのドライブで実験しない）。B1 の報告に「確かめていない」と書き、設計席が実機で見る項目として残す。STA の worker で `PerformOperations` が止まらないか・窓を閉じる途中の扱いは B1 で確かめ、だめなら止まって報告 |
| **B2** | application と鍵と F1: `ExplorerKeyKind` の 6 値と窓の表・F2 の順・`InputLinePrompt` の 4 値（名前の 3 つとごみ箱の問い）・`EditorOperation` の 4 値（＋開く）・`with_paths_moved` / `with_paths_missing`・#2226 の読み直しの口と `wanted_path`・文・手引き・README | `nib_tests --explorer-files`（新しい scope・替え玉の `FileEntryPort` と `FolderPort`）: 鍵 6 つと F1 の 4 つが同じ意図・作る場所の順・入力行の種類と Esc・裏で行がずれても経路の対象・不正な名前の 1 行・既に在るの 1 行・作って開く・名前の変更で開いているタブ（アクティブ・脇の束・まだ読んでいない文書・フォルダの下）のパスと題名と言語が付いて行き未保存と undo が残る・ごみ箱の y / n の問い（鍵・メニュー・F1 のどれでも出る・n と Esc で port を呼ばない・裏で行がずれても開いたときの対象）・ごみ箱へで未保存でないタブ（脇の束・まだ読んでいない文書・フォルダの下を含む）が閉じ、未保存のタブは聞かずに残って `missing`・その後の保存が `missing_outside` を聞く・読みかけのタブを断る・操作の後に親フォルダ 1 つだけ `list`・新しい行を選ぶ・面に焦点があるときの F2 は名前の変更で無いときは `rename_symbol`。`--explorer`（今の鍵が変わらない）・`--quiet-paths`（起動・開く・切り替え・保存・打鍵で `FileEntryPort` が 0 回）・`--background-work`（ごみ箱の結果の合図が歩き・待ち・録画・undo を動かさない）・`--ui-texts`・`--operations`・`nib_unit_scopes` |
| **B3** | 木のメニュー: core の `ContextMenuKind::explorer` と列と `ContextMenuNeed::entry`・意図 `OpenExplorerMenu`・窓の右の押し / 離し / Menu キー / Shift+F10 | `nib_tests --context-menu`（列の並び・薄い行・空きの所）・`--explorer-files`（メニューから選ぶと鍵と同じ道）・`nib_window_tests --explorer` のメニューの画素（WIC の描画先・窓を前に出さない検査だけ）。右クリックの実機は施主の試用 |

## 強制

| 何を | 状態 |
|---|---|
| ファイルを作る・名前を変える・ごみ箱へ送るのは `FileEntryPort` の 1 本（application と ui は OS に触れない） | **planned**（B1 の契約 `nib_adapter_tests --file-entries` と `eng/symbols.py` の ARC-007 で active） |
| 完全に消す道が無い（`IFileOperation` の旗と sink の 3 段） | **planned**（`nib_adapters_file_entries` が `recycle_allowed`・「いつも断る」の道・旗 `trash_flags` の `FOF_WANTNUKEWARNING` を縛る。(i) が文書に無い形なので、実機の非対応の場所での見分け（設計席が merge の前に回す）まで planned のまま。見分けは 2026-12-10 に回した（下の「実機の確かめ」）。機械の検査は変わらないので、この行は planned のまま） |
| 名前の変更でパスが付いて行く（アクティブ・脇の束・まだ読んでいない文書・フォルダの下・未保存の印と undo が残る・自動退避の写しのパス）・ごみ箱へ送ったタブは未保存でなければ閉じ（フォルダの下・まだ読んでいない文書・履歴に記録しない）、未保存なら残して `missing`・その後の保存が `missing_outside` を聞く・完全に消えたらタブを閉じずに `missing`・読みかけのタブは断る | **active**（`nib_tests --explorer-files`・2026-12-09 のレビュー m-7） |
| ごみ箱へ送る前に必ず y / n で聞く（鍵 `d` `Delete`・木のメニュー・F1 の一覧・Vim のモード）・答えでないキーは取り消す・合図では閉じない・ほかの操作の前に送らずに閉じる・対象は開いたときの経路 | **active**（`nib_tests --explorer-files`） |
| 起動・開く・切り替え・保存・打鍵の道で `FileEntryPort` を呼ばない | **active**（`nib_tests --explorer-files` の `verify_quiet_paths`） |
| ごみ箱の結果の合図は Ctrl+Tab の歩き・変換・Vim の待ち・map の待ち・入力行の間はタブを片付けず、録画・`.`・undo を動かさない（閉じるのが脇のタブでもアクティブのタブでも） | **active**（`nib_tests --background-work`・レビュー m-3・2 回目のレビュー m-A・n-B） |
| 名前の検査が core の 1 本・予約名の表が 1 つ | **planned**（B1 の `--entry-names`・レビュー） |
| 名前を打つのは今の入力行の 1 本（新しい入力の部品を作らない） | **planned**（B2 のレビュー・`InputLinePrompt` の値で数える） |
| メニューの行が操作の表の列から作られる | **active**（`nib_tests --explorer-files` の `verify_menu_items`） |
| ADR 0173 の決定 4 と強制の「ファイル操作が adapter の 1 本・ごみ箱」 | この ADR と同じ commit で ADR 0173 に追補を足し、強制の行を **planned** に直した（実装が無いのに active と書いてあった・ADR 0001）。0204 が実装されたら、その行をこの表へ移す |

速さ: 打鍵・起動・開く・切り替えの道に分岐を足さない（面の鍵の表の行が増えるだけ・F2 の印の引きは面に焦点があるときだけ）。8 本のゲート（QLT-014）は変えない。

## 結果

得られるもの: 左の木でファイルとフォルダを作り、名前を変え、ごみ箱へ送れる。Vim の手つきと Windows の手つきとメニューと F1 の一覧のどれからでも同じ動き。開いているファイルの名前を変えても本文と未保存の変更は失われない。ごみ箱へ送る前に必ず 1 行で聞き、未保存のタブは残して、保存で黙って作り直さない。

失うもの・残る穴:
- ごみ箱へ送る間（大きなフォルダ）は、worker の他の仕事（フォルダの読み・自動退避・大きなファイルの読み）が後ろで待つ（決定 5）。
- 「ごみ箱へ送れない」の判定は Microsoft の文書に書いていない形に頼る（決定 5 の (i)）。(i) が効かない場所では OS の箱（`FOF_WANTNUKEWARNING`・決定 5 の (iii)）が聞く。箱と (i) のどちらが先に当たるか（箱で「はい」を押せば完全に消えるのか、その後も (i) が断るのか）の順（2 回目のレビュー n-F）: 実機の UNC の場所（`\\localhost\D$\...`）では (i) が先に当たり、箱は出ずに `not_recyclable` の 1 行で断った（2026-12-10・下の「実機の確かめ」）。箱が (i) より先に出る場所は見つかっていないので、「箱で『はい』を押した後」の順は**未確定**のまま。(ii) の事後の確かめで黙って消えることは無いが、消えた後に知る形になる。
- (iii) の箱は持ち主の窓の無い worker のスレッドから出る（port に HWND を渡さない）。本窓の後ろに隠れ得て、答えるまで worker の他の仕事（フォルダの読み・自動退避・大きなファイルの読み・プレビュー）が止まる。箱を出したまま窓を閉じると、worker の終わり（`CancelSynchronousIo`）では箱を閉じられないので、箱に答えるまでプロセスが残る。箱が出るのは (i) が効かない場所だけ（2 回目のレビュー m-C）。実機の確かめ（2026-12-10）では、どの場面でも箱は出なかった。旗は残す（下の「実機の確かめ」の設計席の決め）。
- 留める条件 `reads_held` に `map` の左辺の待ちを足したので、ごみ箱の結果だけでなく揃った文書の読み（開く・まだ読んでいないタブの読み）も、その待ちの間は留まる（最長 約 1 秒・`key_map_timeout_milliseconds` の `MapTimeout` で終わる・待ちの鍵は後で今のタブへ流れるので正しい向き・ADR 0159 の追補 5 にも 1 行・3 回目のレビュー n-1）。
- 本文が上限を超える未保存のタブ（`AutosaveStep::oversized`・ADR 0159 の決定 7 で前の写しを残す）では、名前の変更の後も古いパスの自動退避の写しが残り、落ちた後の復元で古いパスのタブになる（決定 6 の「古いパスの写しを残さない」はこのタブでは成り立たない・前からの形・3 回目のレビュー n-3）。
- 名前の末尾が `.` か空白の既存の項目（ほかの道具が `\\?\` で作った物）は、`native_path` が最後の段の末尾を落とすので、名前の変更とごみ箱が別の項目（`foo.` → `foo`）に当たり得る（前からの `native_path` の性質・この件では直さない・レビュー n-6）。
- ごみ箱は `\\?\` を付けない経路を shell に渡すので、MAX_PATH を超える項目は `failed`（安全側）。作る・名前の変更は長い経路で通る（レビュー n-7）。
- 名前の変更の前に言語サーバーへ頼んだ答え（定義へ・参照・名前の変更の `WorkspaceEdit`）と、別の文書から頼んで控えた参照の一覧は、動いたファイルの古いパスを指したまま残る。選ぶと古いパスを開けずに 1 行で断る（本文は失わない・名前を付けて保存の後と同じ性質・#2230 のレビュー n-3）。
- root を持つフォルダ（`compile_commands.json` などの印の在るフォルダ）の名前を変えると、新しい root の席が起き、古い root の席は文書の無いまま、席が満ちて譲るまで走り続ける（資源だけ・ADR 0161 の「止めない」と `:set root=` の今の形と同じ・#2230 のレビュー n-4）。
- 大小だけの名前の変更（`main.cpp` → `Main.cpp`）の後、言語サーバーが古い URI 宛てに遅れて出した診断は、`same_file` が大小を区別しないので新しい文書に付く（本文と版が同じなので位置は正しく、次の診断で置き換わる）。閉じた URI と綴りまで同じ診断を捨てる形は、サーバーが大小を区別しないパスの覚えから古い綴りで新しい文書の診断を出し続けたとき、その文書の診断を全部失うので採らない（#2230 のレビュー n-2）。
- 試験の覚え書き: ファイル 1 本の名前の変更（`--explorer-files` の受け入れ 1）は直す前から通る。アクティブな文書は前から apply の終わりの同期が URI の違いで閉じて開き直していて、#2230 で直したのは脇のタブ（ほかの席を含む）の古い URI（#2230 のレビュー n-1）。
- 閉じたファイルの履歴（`history.v1`）に名前を変える前のパスが残る（Ctrl+P の `@` で選ぶと「履歴の無いファイル」として 1 行で外す・今の道）。Vim のファイルのマーク（ADR 0197）とルートのブックマーク（ADR 0198）の経路は付いて行かない。
- フォルダの名前を変えると、その中で開いていた枝は閉じる（決定 7）。
- 設定の `root` が指すフォルダの祖先は木に出ないので変えられない。ルートの外で名前が変わった場合は今の「読めないフォルダ」の道。

## 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| 木の行の中で名前を打つ（Windows のエクスプローラーの形）を最初から | 入力の部品（行の中のキャレット・IME の候補の位置・選択の範囲・あふれ）を新しく作る第 2 の経路になる（ARC-001）。今の入力行で IME・貼り付け・Esc・Enter が揃っている。hide の決め 2026-12-08 で入れない（後の段の候補） |
| 4 つとも `IFileOperation` | 作る・名前を変えるで名前が頼んだ名前と違うことがある（文書の注意）・STA と COM の費用・OS の undo の列は要らない。ごみ箱だけが `IFileOperation`（か `SHFileOperation`）を要る |
| `SHFileOperation` でごみ箱へ | 文書が `IFileOperation` を置き換えの先としている。`FOF_ALLOWUNDO` と `FOF_NOCONFIRMATION` で、ごみ箱へ送れない物を黙って完全に消す形を sink で止められない |
| ごみ箱へ送る前に開いているタブを閉じ、未保存なら「保存しますか」を聞く（ADR 0173 の決定 4） | hide の決め 2026-12-08 で改めた: 未保存のタブは聞かずに残す（本文を失わない・D134 の (3) と揃う） |
| ごみ箱へ送っても開いているタブを全部残す（下書きの案） | hide の決め 2026-12-08: 未保存でないタブは閉じる（消したファイルのタブが帯に残らない） |
| ごみ箱へ送る前に聞かない（下書きの案・Windows のエクスプローラーの既定） | hide の決め 2026-12-08: 聞く（Vim の手つきの `d` は 1 打で送られる） |
| 名前の変更でパスを付け替えず、古いタブを閉じて新しく開き直す | 未保存の変更・undo・キャレットを失う |
| F2 を `rename_symbol` の実行の中で「面に焦点があればファイルの名前の変更」に分ける | 1 つの操作に 2 つの意味を持たせる（一覧の名前と説明が嘘になる）。面の鍵の表が先に引く形にする |
| 新しいスレッドでごみ箱へ送る | スレッドは `Win32Worker` の 1 本（ADR 0004 / 0062） |

## 設計席の裁定（2026-12-08）

1. F2: 木に焦点が在るときは木の鍵が先。「操作の表より先」を決める所は鍵の表の側の印の 1 か所（ui の `press_key` に鍵ごとの `if` を足さない）。焦点が無ければ `rename_symbol` のまま（決定 2）。
2. 操作 `explorer_open` を足し、F1 の一覧にも出す（決定 2 の (c)）。
3. 作る・名前の変更は Win32 のファイルの API、ごみ箱だけ `IFileOperation`。ADR 0173 の「`IFileOperation` の 1 本」をこの ADR で改める。port は `FileEntryPort` の 1 本（決定 5）。
4. ごみ箱だけ worker（`Win32Worker` の 1 本・仕事ごとの STA）、ほかは同期。STA の worker で `PerformOperations` が止まらないか・窓を閉じる途中の扱いは B1 で確かめ、だめなら止まって報告（決定 5）。
5. `with_paths_moved` / `with_paths_missing` は帯の位置を取らず、脇の束は `with_parked_diagnostics` と同じ形で置き換える。ADR 0056 / 0059 に触れない（決定 6）。
6. ADR 0173 の直しはこの ADR と同じ commit（決定 4 の追補・強制の行を planned に）。
7. 段 B は #2226 がまとめ枝 57 に積まれたと設計席が知らせてから、その先端を merge して始める。読み直しの口の名前は #2226 の PR に合わせる。

設計席の決め（hide に聞いていない 2 つ・おすすめのまま）: 木が出ていないときの F1 の「新しいファイル / フォルダ」はルート、無ければ今の文書のフォルダ（どちらも無ければ 1 行で何もしない）・名前の変更とごみ箱は行を選んでいなければ 1 行で何もしない（決定 2 の (b)）。拡張子が変わる名前の変更は聞かない（決定 9）。試験の一時フォルダ `TemporaryTestDirectory` は変えない。「ごみ箱へ送れない場所」の見分けは席は確かめず、設計席が実機で見る。

## hide の決め（2026-12-08）

1. ごみ箱へ送る前に y / n の 1 行で聞く。鍵（`d`・Delete）でも、メニューと F1 から選んだときでも聞く（ADR 0173 の決定 4 のまま・決定 9）。
2. 開いているタブのファイルをごみ箱へ送ったとき、未保存でなければそのタブを閉じる。未保存なら閉じずに残す（本文を失わない・「保存しますか」は聞かない）。残したタブは次の保存で ADR 0202 の「消された」の問いに当たる。フォルダの下のファイルを開いているタブも同じ（決定 6・ADR 0173 の決定 4 を改める）。
3. 名前を打つのは下のステータスバーの入力行。木の行の中で打つ形は入れない（後の段の候補・決定 3 と 12）。
4. 新しいファイルを作ったら、そのままタブで開く（決定 1）。
5. ごみ箱へ送って閉じるタブが帯の最後の 1 つ（全部）だったときは、窓は閉じず、無題のタブを 1 つ置いてから閉じる。自分でタブの × を押したときの D22 は今のまま（決定 6）。

## 実機の確かめ（2026-12-10・B5 の Release）

設計席が B5 の Release の exe で、本物のごみ箱に送る場面を回した（道具 `D:/NeNeNib/scripts/20261209/eye-trash.py`・証跡 `D:/NeNeNib/evidence/20261210-trash-b5/` の `trash.json` と `log.txt` と場面ごとの絵）。どの場面も窓は前面を取り、木の最初の行（ファイル）を選んでから `d` を打った。

| 場面 | 結果 |
|---|---|
| 問いに `n` | ファイルは残り、ごみ箱に入らなかった |
| 問いに Esc | 同じく残った |
| 問いにほかの鍵（`x`）、続けて `y` | `x` で問いが取り消され、後の `y` は何も送らなかった。ファイルは残った |
| 問いに `y` | ファイルはごみ箱に入り（元の場所が記録された）、1 行「…をごみ箱へ送りました」が出た。ごみ箱から元の場所へ戻せた |
| 開いている保存済みのタブのファイルに `y` | ごみ箱に入り、そのタブは閉じた（帯の最後の 1 つなので無題のタブが残った・hide の決め 5）。元の場所へ戻せた |
| 開いている未保存のタブのファイルに `y` | ごみ箱に入り、タブは未保存の印のまま残った（本文はそのまま）。元の場所へ戻せた |
| ごみ箱の無い場所（UNC `\\localhost\D$\NeNeNib\temp\trash-unc`）で `y` | OS の箱は出ず、先に 1 行「…はごみ箱へ送れない場所にあるので、送りませんでした」で断った（決定 5 の (i)）。ファイルは残った |

どの場面でも OS の箱（`FOF_WANTNUKEWARNING`）は出なかった。

設計席の決め（2026-12-10）: `FOF_WANTNUKEWARNING` は残す。実機では (i) が先に断って箱は出なかったが、(i) は文書に無い形に頼るので、先の判定をすり抜けたときの守りとして置いておく（決定 5 の (iii)）。
