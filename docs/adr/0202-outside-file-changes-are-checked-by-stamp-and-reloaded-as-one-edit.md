# ADR 0202 — 外で書き換わったファイルは「大きさと更新の時刻」の印で気付き、中身を比べてから 1 回の編集で読み直し、保存の直前の 1 回の読みで黙って上書きしない

- 状態: 提案（設計の下ごしらえの席・2026-12-06。振る舞いは hide が決めた・D134・[採用案](../design/2026-12-06-external-file-changes.md)。保存の時の守りを設定で切れない事と、保存の道に属性の読みを 1 回足す事（D67 の例外）は hide が了承した・2026-12-06。`:w!` は問いを飛ばす・消えたファイルの問いの既定は「元の場所に作り直す」・保存の直前に印が違ったときだけ中身を同期で 1 回読んで比べる事（D67 の例外に含める）も hide が決めた・同日・D134 の (6)）
- 日付: 2026-12-06
- Issue: #2166
- 前提: ADR 0004 / 0062（worker 1 本と仕事の種類ごとの port・合図）/ 0010（FilePort・置き換えの保存・未保存の判定・決定 12 の同期の保存）/ 0056（脇の束）/ 0059（見るときに読む・決定 9 で本件を範囲の外にしていた）/ 0060 の決定 8（静かな道）/ 0133 と追補 #1282（`ask_save`・`save_step`）/ 0135（一時ファイル）/ 0137 と追補 #1634（OS の属性の時刻を等しいかだけで比べる）/ 0159（読みの port 1 本）/ 0170 の 2026-11-18 の追補 1（`features=` の名前）/ 0181（`content_position`）/ 0190 の決定 6（`WindowDeactivated`）/ 0191 の決定 7（整形は 1 回の置き換え）
- 規則: D25 / D26 / D27 / D67 / D82 / D91 / D129 / D134、ARC-001 / ARC-003 / ARC-007 / ARC-010 / ARC-011 / ARC-012、CPP-002 / CPP-005 / CPP-011、CNF-016、QLT-014

## 文脈

今の Nib は、開いたファイルについて後で比べられる物を何も持たない（開く道が読む `GetFileSizeEx` の大きさは上限の判定に使って捨てる・`src/adapters/win32/Win32DocumentReader.cpp:92`）。保存は置き換えの直前に「在るか」だけを見て（`src/adapters/win32/Win32FileAdapter.cpp:159`）、在れば `ReplaceFileW`、無ければ `MoveFileExW` で置くので、外の変更は黙って上書きされ、外で消えたファイルは黙って作り直される。窓が前に戻った事は受けていない（`WM_ACTIVATE` 系は既定の処理へ流れる）。読み直す道も無い（`:e!` は `unsupported_argument`・`src/core/ExResult.cpp:2224`）。

hide は D134 で振る舞いを決めた: 未保存の変更が無ければ聞かずに読み直す（undo の 1 歩で戻せる）、在ればその場では印と 1 行だけで保存の時に 1 回聞く、消えたファイルは取り消し線で保存の時に聞く、前に出ていない間も見えているファイルを約 2 秒おきに確かめる、時刻だけの変化では騒がない。この ADR は、その振る舞いを「どこに・どの型で」作るかを決める。調べの正本はリポジトリの外の `D:/NeNeNib/outputs/20261206/2166-code-probe.md` と `2166-other-editors.md`。

## 決定

### 1. 覚える値は `FileStamp`（大きさと更新の時刻の組）。等しいかだけで比べる

- 値の型は application の公開 aggregate `FileStamp{std::uint64_t size; std::uint64_t written;}`（`written` は `ftLastWriteTime` の 64 bit の生の値）。比べは非メンバーの `==` だけで、大小・差・経過・今の時刻とは比べない。ファイルが持つ属性を等しいかだけで見るのは ARC-007 の「現在時刻」ではない（ADR 0137 の追補 #1634 の決定 2 と同じ言い方・`GetFileAttributesExW` と `GetFileInformationByHandle` は `nondeterministicNames` に無い）。ADR 0135 の「時刻で決めない」（古さで決めない）にも反しない。
- 置き場は `Document` の欄 `std::optional<FileStamp> stamp`（値なしは「知らない」: 無題・印を読めなかった・自動退避から戻した文書）。脇の束（`DocumentState::document`）も同じ値を運ぶ。まだ読んでいない文書（`UnloadedDocument`）には持たない（読む時点のディスクの中身になる・D25 / D27 のまま）。
- 外の様子は同じ `Document` の欄 `DiskState disk`（閉じた enum・既定は `agreed`）:
  - `agreed`: 覚えた印とディスクが合う（か、確かめていない）。
  - `unverified`: 印が違った。中身はまだ比べていない（見えていないタブの印が違ったときの「次に見るときに比べる」）。
  - `diverged`: 中身が保存時点（か開いた時点）と違い、未保存の変更があるので読み直さなかった（タブの印・保存の時に聞く）。`autoread` がオフで未保存の変更が無いときもここ。
  - `missing`: ファイルが無い（取り消し線・保存の時に聞く）。
- 印を書く所は 3 つだけ: 開いた本文から文書を作る `opened_record`（読みの結果の印）・保存が成功した `saved_document`（書いた後の印）・読み直しと「中身が同じ」の確かめ（決定 4・5）。
- **読みの結果に添える形:** `OpenedDocument` に `std::optional<FileStamp> stamp` を足す。adapter（`Win32DocumentReader` と同期の道 `Win32FileAdapter::read` の手前）は、中身を読む**前**に `GetFileInformationByHandle` で印を読む（worker の道は中身を読む同じハンドル。64 MiB 以下の同期の道は印を読んだハンドルを閉じてから読みの道が開き直す・2026-12-07 に現物に合わせた）。中身を読む間に外で書かれると、印は古く中身は新しい組になるが、次の確かめで印が違って中身を比べ、同じなら黙る（安全な向きにだけ外れる）。`FilePort::read`（設定・一覧などの読み）の形は変えない。
- **書いた後の印を添える形:** `FilePort::write` の実装口の返り値を `std::expected<std::optional<FileStamp>, FileFailure>` にする（便宜の 2 つの口も同じ型を返す）。adapter は置き換え（`placed`）が成功した後に、決定 2 の同期の読みと同じ関数で目的のパスの印を読み、読めなければ値なしで返す（保存は成功のまま）。自動退避の worker（`Win32AutosaveAdapter`）など印の要らない呼び手は値を捨てる。

### 2. port: 裏は `FileStampPort`（`check` と `collect`）、保存の直前の 1 回だけ `FilePort::stamp` を同期で

- **裏の口**は仕事の種類ごとの port として application に `FileStampPort` を宣言する（`FolderPort` の `list` / `collect` と同じ形・ADR 0004 / 0062）。
  - `void check(FileStampRequest request)`: `FileStampRequest{std::uint64_t ticket; std::vector<FileStampTarget> targets;}`。`FileStampTarget` はタブの名指し `AutosaveId`（帯の位置・題名で名指ししない・CLAUDE.md の自動退避の節）とパスの組を `std::pair` の別名で書く（CPP-011）。頼んですぐ戻り、前の要求はやめてよい（新しい ticket の答えだけを使う）。
  - `std::vector<FileStampBatch> collect()`: `FileStampBatch{ticket; std::vector<std::pair<AutosaveId, std::expected<FileStamp, FileFailure>>> stamps;}`。完了の知らせは今の `work_message` → `WorkCompleted` → `accept(WorkCompleted)` の `collect_*` の列に 1 本足す。
  - adapter は `Win32Worker` の上で、パスごとに `GetFileAttributesExW` を 1 回読む（中身を開かない・OneDrive の手元に無いファイルを取り寄せない）。シンボリックリンク（tag が `IO_REPARSE_TAG_SYMLINK`）だけは、リンク自身の印（大きさ 0・リンクの時刻）ではなく、たどった先を `FILE_READ_ATTRIBUTES` で開いて実体の印を読む（中身は読まない・cloud の tag は開かない・#2329・まとめ枝 60 で決定 2 に写した）。切れたリンクは `not_found`。`ERROR_FILE_NOT_FOUND` と `ERROR_PATH_NOT_FOUND` は `FileFailure::not_found`（→ `missing`）、それ以外の失敗（拒否・共有違反・ネットワーク）は `unreadable` で、application は「分からない」として何も変えない（`missing` にしない）。
- **同期の口**は `FilePort` に `[[nodiscard]] virtual std::expected<FileStamp, FileFailure> stamp(const core::FilePath &path) const = 0;` を足す（`folder_exists` と同じく UI スレッドの同期の問い）。呼ぶのは決定 6 の保存の直前の確かめの 1 か所だけ（起動・開く・切り替え・打鍵・自動退避では呼ばない・決定 9 で数える）。保存そのものが UI スレッドで同期なので（ADR 0010 の決定 12）、その直前の 1 回を worker へ回すと保存の順が崩れる。中身は裏の口と同じ adapter の関数 `file_stamp_at(path)` の 1 本。
- 開くときの印（決定 1 のハンドルからの読み）と、`file_stamp_at` の答えは、同じファイルで同じ値になること（adapter の試験・決定 11）。

### 3. 合図の意図: `WindowActivated` と `FileStampTick`。どちらも `is_signal` の側

- **`WindowActivated`**（中身の無い意図）。ui は `WM_ACTIVATEAPP`（`wParam` が真）で送る。`WM_ACTIVATE` と `WM_SETFOCUS` は使わない: Nib 自身の TaskDialog・MessageBox・ファイルの箱を閉じたときにも本窓へ届き、決定 6 の問いを閉じた瞬間に次の確かめが走って問いが重なる。`WM_ACTIVATEAPP` は別のプロセスとの間でアクティブが移ったときだけ届く。受け手の `lose_focus` の対（`WindowDeactivated`）と並べて `EditorWindowKeys.cpp` か `EditorWindowLifecycle.cpp` の窓の手続きに `case` を 1 つ足す。
- **`FileStampTick`**（段 3）。`WindowTimer` に `file_stamp` を 1 値足し、約 2 秒（`file_stamp_interval_milliseconds = 2000` の定数 1 つ）の `SetTimer` で送る（`AutosaveTick` と同じ形）。**動かすのは Nib が前に出ていない間だけ**: `WM_ACTIVATEAPP` の偽で掛け、真で外す（前に出ている間は `WindowActivated` と切り替えと保存で足りる）。次のときは掛けない・外す: 最小化（`WM_SIZE` の `SIZE_MINIMIZED`。戻ったら掛け直す）・見えている文書にパスが無い（無題・まだ読んでいない）・`features=` の `watchfiles` がオフ（決定 8）・描画を失って閉じる途中。確かめるのはアクティブなタブの文書だけ（split のもう 1 つの枠は同じ文書を見せる）。
- 2 つとも `detail::is_signal` に足す（ADR 0062 の追補・#1296）。帰結として `not_user_operation` を通り、`keeps_tab_walk` の側（Ctrl+Tab の歩きを終わらせない）・`begin_intent` の `keeps_message` の側（出ている 1 行を消さない）に自動で入り、狙う横位置（`keeps_wanted_x`）は保ち、読み直しでキャレットが動いたら捨てる（`EditorController.cpp:631` の決まりのまま）。変換・Vim の待ちと録画・`.`・undo の単位を動かさない。`keeps_tab_walk` と `begin_intent` には名指しで書かない（`not_user_operation` の 1 本を経る）。
- `WindowActivated` を受けたら、読み込み済みのタブ全部（アクティブと、脇の束のうち `DocumentState` の物）でパスと印のある物を 1 つの `FileStampRequest` にして `check` する。`FileStampTick` はアクティブなタブだけ。入れ子の `send` の途中で届いた合図の扱いは今の `WorkCompleted` と同じ（いちばん外の `send` の終わりで 1 回）。

### 4. 中身の比べ: ディスクの側を decode し、本文どうしで比べる。相手は写しを持たずに引く

- 印の答え（`collect`）を受けた application の手順（純関数 `disk_verdict` の 1 本で決め、controller は値に従う）:
  1. `not_found` → `missing`（前が `missing` でなければ 1 行）。
  2. 印が覚えた値と同じ → 何もしない（`missing` から戻った物は `unverified` へ）。
  3. 印が違う → アクティブなタブなら決定 5 の読みを頼む。脇のタブなら `unverified` を置くだけで読まない（見ていない物を急いで読まない・採用案 3.3）。`unverified` のタブへ切り替えたときに、切り替えの後で読みを頼む（切り替えそのものは待たせない）。
- **読みは今の読みの port `DocumentReadPort` の 1 本**（ADR 0159・decode と巨大なファイルの塊の読みを共用する・ARC-001）。開く道と違い、小さなファイルでも裏で読ませたいので、`DocumentReadRequest` に `DocumentReadThread thread` を足す（`caller_when_small`（今の振る舞い・開く道）と `worker`（確かめと読み直し））。券は `reload_reads_`（`AutosaveId` → ticket）で覚え、タブが閉じたら `cancel` する（`follow_reads` の形）。
- **比べの相手（写しを新しく持たない）:**
  - 未保存の変更が無い（`save_state_of` が `saved`）→ 今の本文そのもの。
  - 在る → 今の本文に、履歴の単位を `content_position` が `saved_position` に戻るまで逆向き（か前向き）に当てて作る `saved_text_of(text, history, saved_position)`（application の純関数・`std::optional<core::TextBuffer>`）。比べのときだけ作って捨てる。`saved_position` が値なし（redo の列が切られて保存時点に戻れない）なら相手は無く、「違う」と見る。
- **比べ方:** decode した本文（`OpenedDocument::text`）と相手の本文をバイトで比べ、文字コード（`OpenedDocument::encoding` と保存時点の文字コード）も比べる。本文の側を `encoded_parts` でバイト列にしてディスクと比べる形は採らない（決定 5 の読み直しに decode が要るので 2 回読むことになる。Shift_JIS の往復で一致しない字があると、毎回「違う」と見る）。
  - 本文も文字コードも同じ → 印だけを新しくして `agreed`（何も言わない・採用案 3.2）。
  - 違う・相手が無い → 未保存の変更が無く `autoread` がオンなら決定 5 の読み直し。それ以外は `diverged` と 1 行（読み直さない）。
- **巨大なファイルの上限:** 比べと読み直しを裏で行うのは `synchronous_read_bytes`（64 MiB）以下の時（段 2）。超えるファイルは印が違えば「違う」と見て `diverged` と 1 行で止め、読み直しは `:e!` と問いの答えだけ（段 3 で、開く道の「読み込み中」の知らせ `reading_message` と留める条件 `reads_held` の形のまま、裏で読み直して揃うまで前の本文を見せる）。上限の値は core の 1 か所（`DocumentByteLimit.hpp` の隣に名前を 1 つ）。

### 5. 読み直しは `replace` の 1 回の編集。差分は頭と尻の共通の部分を除いた 1 区間

- 意図 `ReloadDocument{}`（アクティブなタブ）。来る道は `:e!`・F1 の操作「読み直す」・決定 6 の答え「外の版を読み直す」・決定 4 の自動の読み直し。
- 差分は core の純関数 `reload_span(before, after)`: 2 つの本文の共通の頭と共通の尻を除いた 1 区間と、その区間に入る字（`core::FormattedSpan` と同じく区間と字の組）。区間の端は UTF-8 のコードポイントの境目へ寄せる（`whole_code_points` と同じ考え方・字を割らない）。1 区間で足りる: undo は 1 歩・言語サーバーの didChange は 1 通・マークとブックマークは区間の外ならずれるだけ。最小の差分（行ごとの列）は採らない（決定 12 の穴を見よ）。
- 当て方は整形の前例（ADR 0191 の決定 7・`EditorControllerFormatting.cpp:265-269`）と同じ: `replace(range, text, core::EditBoundary::separate, core::VimLineMarks::shifted)` を 1 回呼び、その後で `move_caret_to` でキャレットを置き直す。`replace` はキャレットを入れた字の終わりへ置くので、置き直しの位置は `reload_span` が一緒に返す: 区間より前はそのまま・区間より後は長さの差だけずらす・区間の中は同じバイト位置を新しい区間の中へ寄せる（コードポイントの頭へ）。区間が空（本文が同じ）なら `replace` を呼ばない（`replace` は空の置き換えで本文に触れない・`EditorControllerEditing.cpp:343`）。
- 読み直した後の文書: `saved_position` を読み直し後の `content_position` に、`encoding` を読んだ文字コードに、`line_ending`・`saved_encoding`・`saved_line_ending` を値なしに、`stamp` を読んだ印に、`disk` を `agreed` にする（関数 `reloaded_document` の 1 本・`saved_document` の隣）。未保存の判定は `save_state_of` の 1 か所のまま（「保存済み」の印が出る。undo で戻すと位置が変わって「未保存」）。
- **文字コードや改行の形が外で変わった時:** 文字コードは読んだ値に置き直す（undo に載せない・保存の形の値なので）。改行は本文の生のバイトなので差分に入る。本文の改行の形（`TextBuffer` の `LineEnding`・Enter と `o` が挿す形）は読み直した本文の形へ置き直す（undo に載せない）。
- 読み直しの 1 行（採用案 3.3 の文）は `with_command_message`。鐘は鳴らさない。自動退避は保存済みになった文書を捨てる側へ入れる（`autosave_plan` のまま）。

### 6. 問い: `ask_save` の TaskDialog の 1 本に 2 つの形を並べ、保存の前の確かめは `guarded_save` の 1 か所

- **確かめの 1 か所:** 保存の入口（`accept(SaveDocument)` と Ex の書き込み `write_ex_path`）は、`save_document` の前に `guarded_save` を通す。`intent.identity == SaveIdentity::update_document` で、行き先が今の文書と同じファイル（`same_file`）で、文書の `stamp` に値があり、意図の `guard` が `check` のときだけ、`files.stamp(path)` を 1 回読む:
  - `not_found` → 問い `OutsideQuestion::missing` を立てて書かない。
  - 印が `stamp` と違う、または `disk` が `diverged` → 中身を比べる（`DocumentReadPort` を `caller_when_small` で同期に 1 回・相手は決定 4）。同じなら印を新しくして保存を続ける。違えば問い `OutsideQuestion::changed` を立てて書かない。64 MiB を超えるファイルは比べずに問う。
  - 印が同じで `disk` が `agreed` → そのまま保存（増えるのは属性の読み 1 回だけ）。読めない（拒否など）→ 保存を続ける（今の失敗の道が拒否を知らせる）。
- `SaveDocument` に `SaveGuard guard = SaveGuard::check` を足す（`check` / `overwrite`）。`overwrite` を立てるのは問いの答え「上書きして保存」「元の場所に作り直す」と `:w!`（引数なし）だけ。`:w!` は Vim と同じく問いを飛ばして上書きする（hide の決め 2026-12-06・D134 の (6)）。Ctrl+S とふつうの `:w` は必ず確かめる。
- **問いの値:** 状態の 1 意図だけの印 `outside_question`（`std::optional<OutsideQuestion>`・`display_question` と同じく `begin_intent` で消える）を `EditorDelivery` に載せ、ui は `deliver` の `announce` の後で読んで聞く（`finish_display_question` と並ぶ `finish_outside_question`）。
- **箱は `ask_save` の 1 本:** `SaveQuestion` に `changed_outside`・`changed_outside_closing`・`missing_outside` を足し、ボタンの表を並べる（`save_buttons` と `save_message` の `switch` が落ちた所を直す・CPP-002）。
  - `changed_outside`: 上書きして保存 / **別の名前で保存…**（既定のボタン・先頭）/ 外の版を読み直す / キャンセル。
  - `changed_outside_closing`（窓やタブを閉じる確認の中から保存に入ったとき）: 読み直すのボタンを除いた 3 つ。閉じる道で読み直すと、読み直した本文が「保存済み」になって確認が通り、自分の変更が undo ごと消えるため。
  - `missing_outside`: **元の場所に作り直す**（既定のボタン・先頭・hide の決め 2026-12-06・D134 の (6)）/ 別の名前で保存… / キャンセル。
- `SaveAnswer` に `save_elsewhere` と `reload` を足し、答えの後の一歩は `SaveStep.hpp` の隣の純関数 `outside_step(SaveQuestion, SaveAnswer) -> OutsideStep`（`overwrite` / `save_elsewhere` / `reload` / `stay`）。`save_step` は新しい答えを `cancel` と同じ側へ倒す（その問いでは出ない）。ui は一歩に従って `SaveDocument{…, SaveGuard::overwrite}`・`save_document_as()`・`ReloadDocument{}` を送るだけ。
- **文:** 問いの文とボタンは `SaveQuestionText` に値を足し、`ui_text` の `UiMessage` に 1 値ずつと 3 列に 1 行ずつ（CNF-016）。差し込みはファイル名（`ui_text_filled` の `{0}`）。1 行の知らせ（読み直した・外でも変わっている・消えた・戻った）も同じ表。
- **`exit_plan` からの順:** 閉じる確認（`confirm_discard`）の「保存する」→ `save_document()` → `send(SaveDocument)` → `guarded_save` が問いを立てる → 同じ `send` の `deliver` で `changed_outside_closing` か `missing_outside` を聞く → 答えの `SaveDocument{overwrite}` か名前を付けて保存が入れ子で済む → `confirm_discard` は今のまま「保存済みになったか」を見る（キャンセルなら未保存のままなので閉じない）。`confirm_lost_tab`（描画を失った後）も同じ順で、キャンセルは今の繰り返し（もう一度「保存しますか」）。
- `:e!`（読み直す）は、未保存の変更があれば「変更を捨てて読み直しますか」を聞いてから `ReloadDocument` を送る。Ex は `operation_request` で ui の `run_operation` の 1 本へ渡す（ADR 0078）。問いの箱は「保存しますか」ではないので MessageBox の はい／いいえ の今の流儀（`offer_utf8` と同じ）でよい。

### 7. タブの印: `DocumentView` の欄 1 つ。色のトークンは足さない

- `DocumentView` に `DiskState disk` を足し、`tab_views` は束の `Document::disk` から写す（`transient` と同じ形・ARC-011）。題名の文字列（`tab_title_for` の「● 」）は変えない。
- renderer（`Direct2DRendererTitleBar.cpp`）: `missing` は題名の字組みに取り消し線（`IDWriteTextLayout::SetStrikethrough`）を引く。`diverged` は題名の前に印の字を 1 つ、本文のテーマの `SyntaxPalette::warning` の色で描く（診断の波線と同じ出どころ・`core::diagnostic_color` の前例。`core::Palette` にトークンは足さない。採用案の「色は `warning`」はこの値と読む）。`unverified` と `agreed` は何も出さない。印の字の形は `/design` で決める（未保存の ● とは別の形・core の定数 1 つ）。
- ステータスバーの 1 行は決定 5・6 の知らせのまま。Ctrl+Tab の札とタブの一覧（Ctrl+P の `#`）の印は後の段（足すなら同じ `disk` を読む）。

### 8. 切り替え: `features=` の `autoread` と `watchfiles`。保存の時の守りは切り替えに依らない

- `EditorFeature` に `autoread` と `watch_files` を足し、`feature_costs` に 2 行（`FeatureStorage::listed`・既定オン・オフのとき `no_autoread` / `no_watchfiles` と書く・ADR 0170 の 2026-11-18 の追補 1）。設定の版は上げない（`features=` の名前は足せる・D91 / D129）。設定の面の行は `feature_costs` の行から出る（文は `UiMessage` の名前と説明の 2 値 × 3 列）。`docs/quality/feature-costs.md` に同じ 2 行。
- `:set autoread` / `:set noautoread` / `:set autoread?` は `switch_request` の今の道（Vim と同じ名前）。`:set watchfiles` も同じ。
- `autoread` がオフ: 未保存の変更が無くても読み直さず、`diverged` の印と 1 行だけ（手で `:e!` か F1 の「読み直す」）。`watchfiles` がオフ: `FileStampTick` のタイマーを掛けない。
- **保存の時の確かめ（決定 6）と問いは、どちらのスイッチにも依らず常に効く**（D134 の (5)・hide が了承した）。
- 操作は `EditorOperation` に 2 値: `reload_document`（「読み直す」・`:e!`）と `check_outside_changes`（「外の変更を確かめる」・`:checktime`）。鍵は既定で割り当てない（F1 の一覧と Ex から）。`:checktime` は `WindowActivated` と同じ確かめを頼む意図 `CheckOutsideChanges{}`（使う人の操作の側）。

### 9. 静かな道の契約

`verify_quiet_paths`（`tests/unit/HistoryTests.cpp:577`）の替え玉に `ScriptedFileStamps`（`check` と `collect` の回数）と `ScriptedFiles` の `stamp` の回数を足し、次を数える:

- 起動（前回のタブの復元を含む）・開く・新しいタブ・打鍵・枠の操作: `check` 0 回・`stamp` 0 回・読みの port の追加の要求 0 回。
- 保存（印のある文書の Ctrl+S）: `stamp` がちょうど 1 回・`check` 0 回・印が同じなら読みの port の要求 0 回。名前を付けて保存（行き先が別のファイル）と `:w 名前` は `stamp` 0 回。
- 切り替え: 段 1 は 0 回。段 2 から、行き先のタブが `unverified` のときだけ読みの port の裏の要求が 1 回（`stamp` と同期の読みは 0 回）。
- 起動の表示の間の前面化（最初の frame の合図 `FirstFramePresented` より前の `WindowActivated`）: `check` 0 回（追補 4）。比べの読みは呼んだスレッドでファイルを開かない（追補 4）。採用案の 3.1 の「切り替えた先を裏で確かめる」は、決定 3 の `WindowActivated` が脇のタブにも置く `unverified` で満たす（切り替えのたびに `check` は頼まない）。
- `AutosavePort`・`HistoryPort` の今の行は変えない。

### 10. 段

| 段 | 中身 | 受け入れの筋（試験の名前の案） |
|---|---|---|
| **1** | 決定 1（`FileStamp`・`Document::stamp`・`disk` のうち `agreed` と `missing`・読みと書きの印）・決定 2 の `FilePort::stamp`・決定 5（`ReloadDocument`・`reload_span`・`:e!` と F1 の「読み直す」）・決定 6（`guarded_save`・3 つの問い・`SaveGuard`）・決定 9 の保存と静かな道の行 | `nib_tests --outside-changes`: 外で書き換えた替え玉の後の Ctrl+S が書かずに `changed` を立てる・消した後が書かずに `missing` を立てる・印だけ違って中身が同じなら黙って書く・`overwrite` で書く・答えの「読み直す」が 1 回の undo で戻る・閉じる確認から入った問いに読み直すが無い。`--reload-span-property`: 任意の 2 本文で `reload_span` を当てると後の本文になり、区間の外のキャレットが保たれる。`nib_adapter_tests --files`: 書いた後の印が `file_stamp_at` と等しい・開いたときの印と等しい・無いファイルは `not_found`。`verify_quiet_paths` の行。**これだけで「黙って上書きする」と「黙って作り直す」は無くなる**（ただし印を持つ文書だけ。自動退避から戻した文書は印が無く、段 3 まで最初の保存を確かめない・下の「残る穴」）。 |
| **2** | 決定 2 の `FileStampPort`・決定 3 の `WindowActivated`・決定 4（`disk_verdict`・`saved_text_of`・`DocumentReadThread`）・聞かずに読み直す・決定 7 のタブの印・決定 8 の `autoread` と `:checktime` | `--outside-changes` に: 未保存なしは読み直して保存済みのまま 1 行・未保存ありは本文に触れず `diverged` の印・時刻だけの変化で何も言わない・脇のタブは `unverified` で切り替えたときに読む・`noautoread` で読み直さない。`--background-work` に `WindowActivated` が歩き・知らせ・録画・undo を動かさない行。`--saved-state-property` に読み直しの後の `save_state_of`。`nib_window_tests --tabs` に取り消し線と印の画素。`--feature-costs` の 2 行。 |
| **3** | 決定 3 の `FileStampTick` と `watchfiles`（既定オン）・自動退避の復元の 1 行（`AutosaveSnapshot` に退避した時点の `stamp` を添え、復元の問いの前にディスクの印と比べる。退避の形の版は ADR 0137 の追補で決める）・64 MiB を超えるファイルの裏の読み直し | `--outside-changes` に: タイマーは前に出ていない間だけ・最小化と無題とオフで掛けない。`--autosave-restore-property` に印が違うときの 1 行。`nib_window_tests` にタイマーの掛け外し。 |
| 後 | 比べるボタン（#2172 の後）・フォルダの見張りとエクスプローラーの更新・Ctrl+Tab の札とタブの一覧の印 | — |

### 11. 速さ

起動・開く・切り替え・打鍵の道には処理を足さない（D67・決定 9 で数える）。開くときの印は中身を読むハンドルからの 1 回の問い（`GetFileInformationByHandle`）で、開く道の OS の呼び出しが 1 つ増える（`open-16mib` のベンチで A/B を PR に書く）。保存の道は属性の読み 1 回（D67 の例外・hide が了承した）と、書いた後の属性の読み 1 回（決定 1）。段 1 の PR で保存の前後を実測して書く。8 本のゲート（QLT-014）は変えない。

## 強制

| 対象 | 状態 |
|---|---|
| 印のある文書の保存が置き換えの前に印を 1 回読み、違えば書かない | **active**（段 1・`nib_tests --outside-changes`・#2166） |
| 外で消えたファイルを黙って作り直さない | **active**（段 1・`nib_tests --outside-changes`・#2166） |
| 読み直しは 1 回の undo で戻る・区間の外のキャレットを保つ | **active**（段 1・`nib_tests --outside-changes` と `--reload-span-property`・#2166） |
| 書いた後の印・開いたときの印・`file_stamp_at` が同じ値 | **active**（段 1・`nib_adapter_tests --files` と `nib_adapters_document_reader` の印の行・#2166） |
| 起動・開く・切り替え・打鍵・名前を付けた保存・枠で `stamp` を呼ばない・印のある文書の保存で `stamp` 1 回 | **active**（段 1・`verify_quiet_paths`（`--history`）の `stamp_checks() == 0` と `--outside-changes` の 1 回・#2166） |
| 起動・開く・切り替え・打鍵で段 2 の `FileStampPort` を呼ばない | **active**（段 2・`verify_quiet_paths`（`--history`）の `stamps().checks() == 0` と `collects() == 0`・#2327） |
| `WindowActivated` が歩き・知らせ・録画・undo を動かさない | **active**（段 2・`--background-work` の `expect_unmoved`・#2327） |
| `FileStampTick` が歩き・知らせ・録画・undo を動かさない | **planned**（段 3） |
| 保存の確かめが `autoread` に依らない | **active**（段 2・`--outside-changes` の `verify_noautoread`・#2327） |
| 保存の確かめが `watchfiles` に依らない | **planned**（段 3） |
| 閉じた選択肢（`DiskState`・`OutsideQuestion`・`SaveQuestion`・`SaveAnswer`）の分岐に `default` を書かない | **active**（CPP-002・clang の `-Wswitch` と conformance） |
| 問いと知らせの文は `ui_text` の 3 列 | **active**（CNF-016） |
| 8 本のゲートの不変 | **active**（QLT-014・速さに関わる PR） |

## 結果

得られるもの: 外の道具（Git・整形・AI の道具・別のエディタ・もう 1 つの Nib の窓）とファイルを分け合っても、Nib が黙って外の変更を消すことも、自分の未保存の変更を黙って捨てることも無くなる。段 1 だけで保存の事故は止まる。未保存の変更が無いタブは打ち手を止めずに追いつき、読み直しは undo の 1 歩で戻せ、言語サーバーにも同じ編集として届く。時刻だけの変化（`git checkout`・`touch`・同期）では何も言わない。

失うもの: 保存の道に属性の読みが 2 回（前後）増える。開く道に属性の問いが 1 回増える。`FilePort::write` の返り値の型が変わり、呼び手と替え玉の全部を直す。

残る穴（正直に）:

- **自動退避から戻した文書。** 戻した文書は印を持たない（`Document::stamp` は値なし）ので、段 1 の確かめを通らない。異常終了の後に外でファイルを直す（か消す）と、戻した文書の最初の保存は問いなしで外の版を上書きする（作り直す）。段 3 の復元の 1 行（決定 10 の段 3・`AutosaveSnapshot` に印を添える）で閉じる（#2166 の独立レビュー m3）。→ 戻すときにファイルが無い文書だけは、`unwritten` で戻して最初の保存を確かめる（#2533・ADR 0137 の 2026-12-31 の追補）。
- **置き換えから印を読むまでの隙。** `ReplaceFileW` が済んでから印を読むまでの間に外で書かれると、その印を自分の保存の印として覚え、その変更を見落とす（次に外で変わるまで気付かない）。間はマイクロ秒の桁で、`ReplaceFileW` が書いたハンドルの印を返さない以上、閉じきれない。
- **FAT32・exFAT の 2 秒刻み。** 大きさが同じで 2 秒の内に 2 回書かれた変更は、印が同じに見えて見落とす。NTFS と ReFS では起きない。ファイルの番号（`nFileIndex`）は `ReplaceFileW` と外の道具の「一時ファイルからの改名」のたびに変わり中身の変化を表さないので、印に入れない。
- **SMB の遅れ。** クライアントのメタデータの覚えで印が数秒遅れて見える。段 3 のタイマーの次の回か、次に窓が前に戻ったときに追いつく。保存の直前の確かめが古い印を見ると、遅れの間の外の変更を上書きし得る。
- **2 つの Nib の窓。** 互いの保存は「外の変更」として同じ決まりで扱う（採用案 3.6）。同じ瞬間に両方が保存すると、両方とも確かめを通って後の方が勝つ（確かめと置き換えの間の隙・ロックはしない）。
- 1 区間の差分は、ファイルの頭と尻を両方変える外の変更（整形の道具）で区間がほぼ全文になり、区間の中のマークとブックマークは区間の頭へ寄る。キャレットは決定 5 の寄せで同じバイト位置の近くに残る。
- `saved_text_of` は undo の履歴の上限で保存時点が履歴から落ちた文書では相手を作れず、時刻だけの変化でも `diverged` になる（保存の時に聞く側へ倒れる）。

## 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| OS の通知（`ReadDirectoryChangesW`）を段 1 にする | フォルダごとにハンドルと worker の待ちを持ち、開いているファイルの数だけ見張りが増える。ネットワークのドライブ・WSL のパス・OneDrive で届かない・遅れる・あふれる場合があり、結局は印で確かめ直す。段 1 の目的（保存の事故を止める）は保存の直前の 1 回の読みで足りる。フォルダの見張りはエクスプローラーの更新と一緒に「後」の段で考える |
| 時刻（か大きさと時刻）だけで「変わった」と判定する | `git checkout`・`touch`・クラウドの同期は中身が同じでも時刻を変え、時刻だけで聞くエディタ（Helix・Notepad++）は誤警報が繰り返し不満になっている（採用案 3.2）。印は「確かめるきっかけ」にだけ使い、判定は中身で行う |
| 気付いた時にすぐ聞く（Vim・JetBrains・Sublime・サクラの形） | 打っている最中に箱で手を止める。未保存の変更が在る時に聞く必要があるのは、どちらかを捨てる事になる保存の時だけ（D134 の (2)・VS Code と Zed の形） |
| 中身のハッシュを印に入れる | 印を作るたびに中身を全部読むので、開く・保存の道に全文の走りが入り、OneDrive の手元に無いファイルを取り寄せる |
| 本文を `encoded_parts` でバイト列にしてディスクのバイト列と比べる | 読み直しに decode が要るので 2 回走る。Shift_JIS の往復で一致しない字があると毎回「違う」と見る |
| 読み直しを `with_opened` のように本文を丸ごと差し替える | undo・キャレット・マーク・構文の覚えを初期の値に戻し、言語サーバーには didChange も didClose+didOpen も出ない（`sync_language_server_documents` は同じタブの本文の差し替えを見ない）。`replace` の 1 本を通せば全部が付いてくる |
| 確かめを `WM_ACTIVATE` か `WM_SETFOCUS` で始める | Nib 自身の箱を閉じたときにも届き、問いの直後に次の確かめが走る |
| 保存の直前の確かめも worker に回す | 保存は UI スレッドで同期（ADR 0010 の決定 12）。確かめを待つ間に打鍵や次の保存が挟まり、確かめた時点と書く時点の本文がずれる |
| `features=` で保存の時の守りも切れるようにする | データを守る所は消せない（D134 の (5)・hide が了承した） |

## 追補（2026-12-07・#2166・設計席の決め・段 1 の実装で出た 3 点）

- 決定 5 の「本文の改行の形は読み直した本文の形へ置き直す（undo に載せない）」の入口は `TextBuffer::with_line_ending` の 1 本。本文のバイトは変えず、`LineEnding` だけを替えた `TextBuffer` を返す。
- 決定 6 の「`overwrite` を立てるのは…`:w!`（引数なし）だけ」を改める。引数なしの `!` の付いた保存（`:w!` `:wq!` `:x!` `:up!`）は全部、Vim と同じく問いを飛ばして上書きする（D134 の (6) の考え）。どの命令かは core の `saves_current`（`ExDocumentSaves.hpp`）の 1 か所、`SaveGuard::overwrite` を立てるのは `write_ex_path` の 1 か所のまま。
- 決定 5 の読み直しのうち、無題の `:e!` は Vim の E32 と同じく誤り（鐘と 1 行）のまま。64 MiB を超える（読みが裏へ回る）ファイルは段 3 まで鐘を鳴らさず 1 行だけ知らせる。

## 追補 2（2026-12-07・#2166・設計席の裁定・段 1 の独立レビュー M1 / m1 / m2）

- **読み直しは読んだバイトの通り（M1）。** 読み直しの `replace` は `EditLines` の `ReloadedBytes` を渡し、Vim の eol の旗の文書の最後の改行の足し引き（`vim_end_of_line_kept`）を通さない（第 2 の置き換えの道は作らない）。eol の旗は改行の形と同じく読んだ本文から決め直す（`EditorState::with_vim_end_of_line_redecided`・undo に載せない）。当てた後の本文が読んだ本文とバイトで同じときだけ `reloaded_document` を置き、違えば未保存のまま（印は古いままで、次の保存がもう一度聞く）。
- **問いはタブを名指しする（m1）。** `OutsideQuestion` は `{OutsideChange change; AutosaveId document; SaveDocument save;}`。ui は答えの意図（`SaveDocument::answering`・`ReloadDocument::answering`）に `document` を添え、上書きは `save` を `overwrite` で送り直す（ui の `sending_save_` は消した）。答えが届いたときにアクティブな文書が `document` と違えば、controller は書かず読み直さず 1 行知らせる（`answers_other_tab`）。問いを立てる `ask_outside` は Ex の失敗と同じく断りの数を進め、再生（マクロ・map・`:normal` 相当）の残りの鍵を打ち切る。同じ意図の中で保存が通ったら問いを消す。
- **比べの相手は書かれる形（m2）。** `same_as_saved` は保存時点の本文を保存時点の改行の形へ `line_endings_converted` で写してからディスクの本文と比べる（`encoded_parts` と同じ写し方）。`:set ff=` で形を変えて保存した文書は、時刻だけの変化で聞かない（D134 の (5)）。文字コードを手で選んだ文書で判別が別の値を返す中身（Shift_JIS を選んだ ASCII だけの本文）は、まだ聞く側に倒れる。

## 追補 3（2026-12-17・#2327・段 2 の実装の席の決め）

- **合図を `WM_ACTIVATEAPP` へ寄せた（ADR 0162 の決定のきっかけ (b) と 1 本にする）。** 段 2 の前は ADR 0162（#2226）が同じ意図 `WindowActivated` を `WM_ACTIVATE` で送っていた（Nib のダイアログを閉じたときも届くのを「害は小さい」として残していた）。決定 3 は `WM_ACTIVATEAPP` を求めるので、意図を 2 つに分けず、送る所（`EditorWindowKeys.cpp` の `activate_window`）を `WM_ACTIVATEAPP` の真の 1 か所にした。エクスプローラーは別のアプリから戻ったときに読み直し、Nib 自身のダイアログを閉じたときには読み直さなくなる（ADR 0162 が許していた副作用だけが消える）。Nib は窓ごとに別のプロセスなので、Nib の 2 つの窓の間の行き来でも届く。
- **確かめの答えと読みの答えは、頼んだときの印と今の文書の印が同じときだけ採る。** 自分の保存が間に入ると文書の印が書いた後の印に替わるので、古い答え（保存の前の印の答え・保存の前のバイトの読み）は捨てる。比べの読みは `DocumentReadRequest::thread = DocumentReadThread::worker`（小さなファイルも裏・決定 4）で、`state_.readings()` に載せない（「読み込み中」を出さない）。答えは券で照らし、`reads_held()` の間は採らず、意図の出口で採る。読みを頼んだタブがアクティブでなくなっていれば捨て、`unverified` のまま残す（戻ったときに読み直す）。
- **比べの読みが失敗したとき。** `not_found` は `missing`、`too_large` は `diverged`（決定 4 の 64 MiB と同じ）、ほかの失敗（拒否・使用中・decode できない など）は `agreed` に戻して何も言わない（`unverified` のままだと意図ごとに読み直しを頼み続けるため）。印の読み（`check`）の失敗は `not_found` だけが `missing` で、ほかは何も変えない。
- **`diverged` の印は同じ外の版で 2 回知らせない。** `diverged` を置くときに文書の印を読んだ印へ替える（次の合図は `unchanged`）。保存の確かめは `disk == diverged` のあいだ印が同じでも問う（段 1 の `guarded_save`）。`missing` と `diverged` の 1 行は、すでに同じ状態のタブには出さない。脇のタブの `missing` と戻った知らせは名前つき（「『note.txt』は…」）、比べの結果の 1 行はアクティブなタブの分だけ出す。
- **タブの印の形（決定 7 の「`/design` で決める」）。** 設計で形が決まっていないので、いちばん控えめな形として白抜きの三角 `△`（U+25B3・core の `tab_outside_mark` の 1 つ）を題名の前に `SyntaxPalette::warning` の色で描き、題名の欄をその幅だけ詰める。取り消し線の題名は帯の題名の保持を書き換えないよう、その frame だけの字組みを作る（`missing` のタブだけの費用）。形は施主の試用で変えてよい（定数 1 つ）。
- **`:checktime` は Ex の補完の候補に足していない**（補完の一覧の試験と probe を動かさないため）。`:checkt` 以上の綴りで動き、引数は `unsupported_argument`。
- `autoread` は `EditorFeature` の最後の `auto_import` の後ろ、`feature_costs` は `listed`・既定オン、設定の面は編集の群の `autoimport` の後ろ。`watchfiles` は段 3 で足す。

## 追補 4（2026-12-17・#2327・段 2 の独立レビューへの設計席の裁定）

- **棚はいつも空にする。** `collect_outside_checks` は頼んだ確かめが無くても `FileStampPort::collect` を呼ぶ。棚（`FileStampShelf`）は空から 1 つ以上になったときだけ合図を出すので、答えの前に対象のタブを閉じて確かめ直したときに古い券を残すと、次の確かめの合図が出ない。替え玉 `ScriptedFileStamps` も同じ決まりで合図を数える（`verify_stale_answer_is_drained`）。
- **起動の表示の間の前面化は外の変更を確かめない。** 開いた文書を読んだばかりなので、`accept(WindowActivated)` は最初の frame の合図（`FirstFramePresented`・`first_frame_presented_`）より前に来た前面化では `check` を頼まない。`ShowWindow` が送る `WM_ACTIVATEAPP` はこの間に届く。「最初に来た前面化」を飲む形（再レビューの前の `activated_before_`）は、前面に出られずに起動したとき（ほかのアプリが前面を持ったまま）に、後で初めて Nib へ戻ったときの確かめを消すので採らない（`verify_startup_activation` の 2 通り）。エクスプローラーは「読み込み済みのフォルダだけを読み直す」形のまま（起動の最初の前面化では読み込み済みが無く何も頼まない）にした。同じ旗でエクスプローラーも止めると、起動の後にフォルダを読み込んでから初めて前面へ来たときの読み直し（`--explorer` の 6 つの検査が見ている ADR 0162 の振る舞い）が消えるため。
- **比べの読みは開くところから worker で。** `Win32DocumentReader::request` は `DocumentReadThread::worker` の要求を受けたら呼んだスレッドでファイルに触れず、`OutsideDocumentRead` を worker に積む（届かないネットワークの経路で切り替えが止まらない・決定 4）。ふだんの「開く」道の形は変えない。読みは開く道と同じ `read_all`（`FileReadCalls` に移して共有）と `opened_document_of`、印は `file_stamp_of` の 1 本。
- **ほかの道具の邪魔をしない。** 比べの読みは `FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE` で開き、読む前と読んだ後の印を同じハンドルから読む。違えば `FileFailure::changed_while_reading` で答え、controller は答えを捨てて `unverified` のまま、その場では読み直さない（`outside_rest_`）。次の確かめ（前面化・`:checktime`・操作）で確かめ直す。`outside_rest_` はほかの `unverified` のタブの比べの読みを頼むときにも外れるが、ほかのタブへ移っただけでは外れない。
- **書いている途中の空のファイルに差し替えない。** 外の中身が 0 バイトで開いている本文が空でなければ、未保存の変更が無くても聞かずには読み直さず、`diverged` の印と 1 行にする。
- **書き手が開いたままのファイルは自動で差し替えない（再レビュー）。** メモリーマップで埋める書き手は時刻も大きさも動かさない（実測: 閉じた後 10 秒まで）。埋めている途中に前面化が当たると、後ろが NUL の半端な中身で差し替わり、その読みの印を採るとその後の保存が印の確かめを素通りして、外の完成した中身を黙って潰す。そこで比べの読みは、読む前に書き込みの共有を許さない開き方（`FILE_SHARE_READ | FILE_SHARE_DELETE`）で 1 回だけ開いてすぐ閉じ、共有違反なら答え `OpenedDocument::writer_open` を立てる（読みそのものは今の共有の開き方のまま）。controller は書き手が居て中身が違えば、未保存の変更が無くても差し替えず、0 バイトのときと同じく `diverged` の印と 1 行にする。中身が同じなら `agreed`。書き手が居る間の読みから取った印は採らず、開いた時の印を残す（保存の確かめが効き、書き手が閉じた後の確かめは今までどおり読み直す・`verify_writer_open_is_not_taken`・`nib_adapters_document_reader` の `verify_outside_writer_open`）。
- 静かな道（決定 9）に足す行: 起動の表示の間の前面化は `FileStampPort::check` 0 回（`verify_quiet_start_with_files`）。切り替えで頼む比べの読みは呼んだスレッドでファイルを開かない（`nib_adapters_document_reader` の `verify_outside_never_opens_on_caller`）。
- **限界。** 消してから作り直す途中（保存の置き換えをしない道具）に前面化が当たると、その時点で `missing` の印と 1 行が出て、印は次の前面化（か `:checktime`）まで残る。ファイルが戻ったら「元の場所に戻りました」の 1 行で比べ直す。
- **限界（共有の開き方）。** 共有の読み書き消しで開いても、比べの読みが開いている数ミリ秒の間は、開いている名前へ別のファイルを被せる古典の置き換え（`MoveFileEx` の `REPLACE_EXISTING`）を OS が断る（ハンドルのある名前を消せない）。その場で書き直す・名前を変えて退ける・追記する道具は断られない（`nib_adapters_document_reader` の `verify_outside_changed_while_reading`）。
- **限界（書き手の見分け）。** 見分けるのは今ハンドルを書き込みで開いている書き手だけ。ハンドルを閉じてマップだけ残した書き手（共有の確かめはハンドルを閉じたときに外れる）と、SMB・FAT の時刻の粒（書き終えても印が動かない）は見分けられない。

## 追補 5（2026-12-28・#2251）: まだ 1 度も書いていない文書の保存の前の確かめ

- `DiskState` に `unwritten` を足した（意味と入口は ADR 0056 の 2026-12-28 の追補）。印の無い文書は確かめないという決定 1・6 の例外で、`unwritten` だけは `guarded_save` と `outside_change_now` が `FilePort::stamp` を 1 回読む。無ければ書く。在れば書かずに今の「外で書き換わった」と同じ問い（`OutsideChange::changed`）を立てる。`:wa` の脇のタブは今と同じく書かずに残す。
- **中身は比べない。** 比べる相手（保存時点の本文）が無いので、外の版が 0 バイトでも聞く（Vim の E13 と同じ側）。
- **確かめと書きの間の隙は `FileWriteMode::create_new` で塞ぐ**（`write_mode_of`）。間に出来たら書かずに失敗し（`:w` は `E13: File exists`、Ctrl+S は失敗の箱）、文書は `unwritten` のまま残るので、次の保存が問いを立てる。例外は**指す先の無いシンボリックリンク**の名前で、印は「無い」と答えるのに `create_new` は「在る」と断るので、問いは立たず `:w` は毎回 `E13` になる（残る穴。`:w!` なら書ける）。問いの答えの「上書きして保存」と `:w!` は今と同じく `replace`。
- `FilePort::stamp` を呼ぶ所が、保存の前のほかに 3 つ増える: (1) 分ける命令（`:vsplit {file}` など）が、名前の検査か親のフォルダに掛かった名前について、在るファイルかを見る 1 回（`refused_before_split`）、(2) 開く道が、打った後の `unwritten` のタブへ着地したときの 1 回（`settle_unwritten_landing`）、(3) 木の `a` が `unwritten` のタブと同じ名前を作った直後の 1 回（`agree_created_file`）。起動・切り替え・打鍵・ほかの開く道・無題と印の無い文書の保存では呼ばない（決定 9 の契約はそのまま）。

## 追補 6（2026-12-28・#2537）: 読み直しにも、開いたときの仕上げを付ける

- 読み直しの 1 本 `reload_from` が、当てた後に開く道と同じ仕上げを付ける。`:e!`・問いの答えの「読み直す」・聞かずの読み直し（`autoread`）・まだ書いていないタブへの着地（`adopt_landing`・ADR 0056 の 2026-12-28 の追補の決定 10）は全部ここを通り、着地だけに書いていた仕上げは消した。
- **段の幅**は `guessed_unit_of` で推し当て直す。`:setlocal` の字下げの上書き（`Document::indent_override`）は推し当てと別の値で、今までどおり保つ。
- **巨大な行の問い**は読み直した本文で判定し直す（`rejudge_display`）。
  - 答えていない文書は「まだ判定していない」に戻して `ask_display` を通す。巨大な行が在れば、開いたときと同じく本文の文字組みより前に聞く。
  - 答えた文書は、巨大な行が残っていれば答えを保って聞かない。無くなっていれば text の表示に戻し、また出来たときには聞く。
  - 使う人が問いに依らず `:set display=grid` で選んだ格子は、巨大な行の有る無しに依らず保ち、聞かない（もう格子なので）。
  - 問いがもう立っている（`raised`・`waiting`）間の読み直しは、問いを立て直さずその答えを待つ。
  - **限界。** 「いいえ」と答えた後に `:set display=grid` で選んだ格子は、読み直しで巨大な行が消えたら text に戻る（`answered` は、今の格子が答えか選び直しかを区別しない）。
  - **限界。** 巨大な行の無い文書で格子を選び、読み直しで巨大な行が出来た後に `:set display=text` にすると、次の読み直しで聞かれる（問いにはまだ答えていない扱いのため）。
- **聞かずの読み直しも、読み直した意図の中でそのまま聞く。** 合図（`WorkCompleted`）の道だが、裏で読んだ文書を開く道も同じ合図で問いを立てている。採るのは `reads_held()` が偽のとき（歩き・入力行・変換・Vim の待ちの間でない）だけで、時機も同じ。`is_signal` などの表は変えない。
- **限界。** 問いの答え（`SelectDisplay`）は使う人の操作なので、読み直した知らせの 1 行は答えたときに消える（`:mes` には残る）。→ 追補 8 で直した。

## 追補 7（2026-12-29・#2538・D198）: まだ書いていない名前で、外に先にできていたときの問いは別の文

- 追補 5 の「今の『外で書き換わった』と同じ問い」を改める。`OutsideChange` に `created` を足し、`guarded_first_write` が立てる。一度も読んでいないファイルに「開いた後に外で書き換えられています」は事実と違う。
- 文は `SaveQuestionText::outside_created_question`（3 列）。日本語は「「{0}」と同じ名前のファイルが、外で作られています。保存すると、そのファイルの中身は失われます。」
- **ボタンと答えの後の一歩は変えない。** `SaveQuestion::created_outside` は `changed_outside` と、`created_outside_closing`（閉じる確認の中）は `changed_outside_closing` と同じボタンの表を引く。「外の版を読み直す」は `created_outside` でも一歩になる。
- `FilePort::stamp` を呼ぶ所が 1 つ増える: `:e {名前}` が面を開くときの 1 回（ADR 0064 の 2026-12-29 の追補の決定 1）。起動・開く・切り替え・打鍵の道では呼ばないまま。

| 内容 | 機械 | 状態 |
|---|---|---|
| 書いていない文書の保存（`:w`・Ctrl+S・`:wq` `:x`・雛形）は `created` で聞く | `nib_tests --unwritten-document` | active |
| 問いの形・文・ボタン・一歩 | `nib_window_tests --save-question` | active |

## 追補 8（2026-12-31・#2554）: 読み直しから立った問いに答えた後も「読み直しました」を出す

追補 6 の最後の限界を直す。答えを待つ問いが何から立ったかを、文書の値 `DisplayInquiryCause`（`opening` / `reload` / `outside_reload`）で覚える。`rejudge_display` が問いを立てた（`waiting` か `raised`）ときだけ、使う人が頼んだ読み直し（`:e!`・F1・問いの答え・着地）なら `reload`、聞かずの読み直し（`autoread`）なら `outside_reload` にし、答えの `accept(SelectDisplay)` が写しの終わりで、答える前に出ていたのと同じ文を置き直す。値から文を引くのは `reload_notice_of` の 1 か所で、`reload_from` が最初に出す文もここから引く（`notice_reloaded` / `notice_outside_reloaded`）。読み直しから立った問いの間にまた読み直したら、新しい方の値に替える。入口の「使う人の操作は知らせを消す」決まり（`begin_intent`）は変えない。待っていない段階へ進めると `with_display_inquiry` が `opening` に戻すので、答えた後・要らなくなった後には残らず、束に載るのでタブを替えても文書に付いていく。問いに依らない `:set display=` では置かない。置き直しは新しい知らせではないので `:mes` には 1 回だけ載る。**限界。** 開いたときの問いがもう立っている間に読み直したときは、問いは読み直しから立った物ではないので、答えた後に 1 行は残らない（`:mes` には残る）。強制: `nib_tests --outside-changes` の読み直しの仕上げ（active）。
