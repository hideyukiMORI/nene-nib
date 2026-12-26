# 用語集 — NeNe Nib

> Status: normative（規範）/ 2026-09-15 初版
> ここに載っている語は、コード・ドキュメント・Issue で**同じ意味**で使う。同義語を発明しない。

| 語 | 意味 | 型／場所 |
| --- | --- | --- |
| 結果（outcome） | 期待される成功・失敗を表す閉じた型 | `std::expected<T, *Failure>` / `*Outcome` |
| 拒否理由（rejection / failure） | 結果に添える閉じた理由の集合 | `*Rejection` / `*Failure`（`enum class`） |
| ポート（port） | 中核がプラットフォームを使うための型のある窓口 | `*Port`（application） |
| アダプタ（adapter） | ポートの実装。プラットフォームに触れてよい唯一の場所 | `*Adapter`（src/adapters/win32） |
| 合成ルート | 依存を結ぶ唯一の場所。端末と終了コードを持つ | `src/app`（`wWinMain`） |
| 意図（intent） | 利用者の操作・ワーカーの完了を application へ渡す閉じた値。UI はこれを発行するだけ | `*Intent`（application） |
| 表示値（view value） | application が作り、UI が描くだけの不変の値 | `*Frame` / `*View`（application） |
| 反映（render） | 表示値を Direct2D の描画へ写す操作。UI 状態を変えてよい唯一の場所 | `render*`（ui/win32） |
| 隔離区画 | 可変性を許した唯一の場所 | ARC-005 の表 |
| テキスト正本 | 開いているバッファの本文の唯一の所有物。piece table で持ち、通常モードと Vim モードが同じものを編集する | `TextBuffer`（core）/ `EditorState`（application） |
| 本文（piece table） | 開いているバッファの正本。original と add の 2 バッファと piece の列。不変で、編集は次の本文を返す | `TextBuffer`（core・ADR 0009） |
| 位置 | バイトの `Offset`（0 始まり）・行の `LineNumber`（1 始まり）・code point の `Column`（1 始まり） | core |
| 選択 | anchor と caret の 2 つの位置。Shift+移動が anchor を固定する | `Selection`（core） |
| 言語 | 文書の値で、パスの拡張子から core の 1 つの表で決まり `:set filetype=` で選び直せる。名前は Vim の filetype 名（`plain` は `text`）。設定とセッションには入れない | `Language` / `LanguageTable`（core・ADR 0154） |
| 表示言語 | 画面の文（ステータスバー・帯・面・ダイアログ・案内）を出す言語。文書の「言語」（filetype）とは別。いまは日本語・英語・中国語（簡体字） | `DisplayLanguage`（core・ADR 0123 の 2026-11-13 の追補） |
| 希望値（表示言語の） | 使う人が選んで `settings.v7` の `ui_language` に保存する値。`system`（Windows に合わせる）か言語の 1 つ（`ja` `en` `zh-hans`・列の無い `ko` `es` `de`） | `DisplayLanguageChoice`（core） |
| 解決済みの値（表示言語の） | 希望値と OS の観測から `resolved_language` が決めた、いま画面に出す言語。状態が 1 つ持ち frame が運ぶ。列の無い言語と観測できない `system` は英語 | `EditorState::display_language()` / `EditorFrame.language`（application） |
| 文の表 | 画面の文の名前ごとに 1 行ずつ文を持つ、言語ごとの列。読む口は `ui_text` の 1 本（CNF-016） | `UiMessage` / `UiTexts*.hpp` / `ui_text` / `ui_text_filled`（core） |
| 編集履歴 | undo / redo の列。連続した文字入力は 1 単位 | `EditHistory`（core） |
| キー | キーボードのキー。画面の文・手引き・これから書く文書では「鍵」と書かない（2026-12-26 より前の文書とコードのコメントの「鍵」は、キーか、表を引く key の意味・D187） | `VimKey` / `KeyChord`（core） |
| ショートカット | アプリの機能を呼び出すキーの組み合わせ（`Ctrl+P` など）。Vim の命令（`dd` など）には使わない | `operation_bindings`（core・ADR 0078） |
| キー割り当て | どのキーで何が動くかの設定（`map` など） | `KeyMap`（core・ADR 0176） |
| 編集モード | 通常 / Vim の 2 つ。トグルで入れ替わるのはキー割り当てとマウス規則だけ | `EditMode`（core・閉じた集合） |
| Vim エンジン | Vim の振る舞い（モード・カーソル・レジスタ・オペレータ・テキストオブジェクト・`.`・マクロ）を純関数で持つ自前実装 | `Vim*`（core） |
| 行内文字検索 | `f/F/t/T`の次の対象文字を待ち、`;`/`,`で対象と種別を再利用する移動。待ちと記憶の寿命は別 | `VimCharacterSearchKind` / `VimCharacterSearch`、所有は `VimState`（core・ADR 0026） |
| Vimの次キー待ち | 文字検索の対象待ち、またはg/rの続き待ちの一方だけを持つ任意の和型 | `VimInputWait` / `VimPrefix`、所有は `VimState`（core・ADR 0027 / 0029） |
| 回数付き開行の入力記録 | o/Oで最初に開いた1行へのLF入力と残り回数。Escで反復し、移動・記録を越える削除・外部編集で破棄する | `VimInsertRepeat`、所有は `VimState`（core・ADR 0028） |
| 位置指定のVim挿入 | p/P・o/O・Escの反復が返す挿入位置、LF本文、挿入後caret、履歴境界。同じ改行変換とreplaceを使う | `VimInsertAt`（core）→ `EditorController`（application・ADR 0028） |
| 範囲指定のVim置換 | rが返す半開区間、LFの置換本文、LF換算の最終caret。既存の改行変換とreplaceで1つのundoにする | `VimReplaceRange`（core）→ `EditorController`（application・ADR 0029） |
| 改行の形 | CRLF / LF の閉じた 2 つ。**本文の形**は読んだときに本文が 1 度だけ判別して持ち回り、編集では変わらない（`\r` が改行の一部かどうかはこの形だけで決まる）。**保存の形**は文書の値で、`:set ff=` などで選び、本文の形と違うときだけ保存のときに写す | 本文の形は `LineEnding` / `detect_line_ending`、所有は `TextBuffer`。保存の形は `Document.line_ending`（core・ADR 0010 と追補 / 0036） |
| literal CR | LF 文書の中の `\r`。改行ではなく 1 文字で、桁を 1 つ数え（仮想桁は 2）、保存でもレジスタでも残る。Vim の `unix` の `^M` と同じ | `TextBuffer::line_end` の分岐（core・ADR 0036） |
| 直前の変更の記録 | `.` が再生する回数1つと、回数の桁を除いた鍵の列と、VISUALなら範囲の大きさ。組み立て中の`recording` と確定した `last_change` の2つを持ち、本文・履歴・レジスタは持たない | `VimRepeatRecord`、所有は `VimState`（core・ADR 0030 / 0033） |
| 鍵の列の再生 | `.` が返す、回数の桁を先頭に展開した鍵の列と、VISUALなら選び直す大きさ。controllerが選択を置いてから同じ `accept(VimKeyPress)` へ1つずつ流し、前後で履歴を閉じて1つのundo単位にする | `VimReplay`（core）→ `EditorController`（application・ADR 0030 / 0033） |
| VISUALの範囲の大きさ | VISUALで行った変更を `.` が繰り返すために覚える大きさ。文字単位は行数と「行末まで/桁」、行単位は行数だけ。桁は仮想桁 | `VimVisualExtent` ＝ `VimCharacterExtent` / `VimLineExtent`（core・ADR 0033 / 0034） |
| 表示幅 | 1 つの code point が画面で占める桁の数。0 / 1 / 2 / 6（Vim が `<200b>` と描くもの）の閉じた 4 種類で、範囲表は固定 Vim 9.1 の `strdisplaywidth()` の全 code point 実測。ロケールにも描画にも依らない | `DisplayWidth` / `display_width` / `DisplayWidthRange`（core・ADR 0034） |
| 仮想桁 | 行頭からの表示幅で数える桁（Vim の virtcol・1 始まり・Tab は本文の `TabStop`（`tabstop`・既定 8）の次の倍数まで）。code point で数える `Column` とは別の型で、欲しい列と VISUAL の `.` の桁だけが通る。Vim がキャレットを描く桁は Tab の上だけ最後の桁 | `VirtualColumn` / `virtual_column` / `caret_virtual_column` / `offset_at_virtual_column`（core・ADR 0034） |
| VISUALの選び直し | キャレットから記録した大きさぶんの選択を作る純関数。行や桁が足りなければ最終行・行の内容の終わりまで畳む | `vim_visual_reselect`（core・ADR 0033） |
| 入力行の見え方 | Ex・設定一覧・検索の入力行を UI が描くための 1 つの値。プロンプトの種類・文字列・caret・補完候補を持ち、描画・clip・caret 追従はこの値から 1 本で決まる | `InputLineView` / `InputLinePrompt`（core）→ `EditorFrame`（application・ADR 0032） |
| 入力行の文字列 | 1 行の入力とその中の caret。左右・Home / End・Backspace / Delete・貼付の規則を Ex と検索が共用する純関数の引数 | `InputText`（core・ADR 0032） |
| 検索の入力行 | `/` `?` で開く入力行。文字列・caret・向きだけを持ち、補完も ThemeCatalog も持たない | `SearchLine`（core）、所有は `EditorState` の `CommandInput`（ADR 0032） |
| 検索パターン | `magic` の部分集合の照合器。解析の失敗は未対応構文の種類を持つ閉じた値で返し、黙って別の意味にしない | `VimPattern` / `VimPatternFailure`（core・ADR 0032） |
| 直前の検索 | `n` / `N` が使うパターンと打たれた向き。見つからなかった検索も覚える | `VimSearchPattern`、所有は `VimState`（core・ADR 0032） |
| 検索の当たりの強調 | 検索した全一致を塗るかどうかの閉じた 3 値。`on` / `off` / `suspended`（`:nohlsearch` で次の検索まで止めた状態）。既定は `on`（施主決定 D17）で永続化しない | `VimSearchHighlight` / `requested_highlight`、所有は `VimState`（core・ADR 0037） |
| 行の中の一致 | 1 行の中の一致を 0 桁目から数えた列。重なる一致は飛ばし、長さ 0 の一致も 1 つと数える。検索の移動と強調が同じ 1 本を使う | `vim_line_matches`（core・ADR 0037） |
| 当たりの面 | 見えている 1 行に描く検索の当たりの桁の列と、そのうちキャレットを含む 1 つ。桁は選択と同じ `LineSpanEvaluation::span` で作る | `LineView` の `matches` / `current_match`（application・ADR 0037） |
| 検索の報せ | 見つからない・直前が無い・語が無い・折り返し・未対応構文の閉じた一覧と、その文言。1 打鍵の結果に添えて運び、Ex の結果と同じ左ステータスへ出す | `VimSearchNotice` / `VimSearchNoticeKind`（core）→ `command_message`（application・ADR 0032） |
| 動作の大分類 | 鍵から引いた動作を NORMAL と VISUAL の写し先へ分ける閉じた分類。動作 → 分類は `constexpr` の表で、分類ごとの写し先は網羅する switch が持つ | `VimActionGroup` / `VimActionBinding`（core・CPP-012 / ADR 0032） |
| 指定行移動 | `gg` / `G`で先頭・末尾・回数で指定した絶対行の最初の非空白へ移る。operatorでは両端を含む行単位範囲 | `VimMotion`（core・ADR 0027） |
| Vimレジスタの種別 | 未設定・文字単位・行単位の区別。未設定と、成功した空範囲yankの文字単位は別の状態 | `VimRegisterKind` / `VimRegister`（core・ADR 0026）、所有は `EditorState` |
| Vim の編集対象の view | 本文・選択の借用と表示領域の値を 1 回の鍵処理へ渡す入力。状態の所有者ではない | `VimEditorView` / `VimViewport`（core・ADR 0019） |
| 画面の境界と追従 | 本文末尾を画面内に埋めるか最終行まで先頭にできるか、カーソルを最小限で追うか Vim の規則で追うかを、それぞれ明示する方針 | `ScrollExtent` / `ScrollFollow`（core・ADR 0019） |
| 画面移動 | 選択と表示先頭行を一緒に更新する Vim の効果。本文を編集しない | `VimNavigate`（core・ADR 0019） |
| キーマップの表 | キー列 → 動作の `constexpr` の表。巨大な `switch` を書かない | `VimKeyTable`（Vim の鍵）/ `operation_bindings`（操作の鍵）（core・ADR 0042 / 0078） |
| oracle | 本物の Vim（headless）。fixture の期待値を生成する開発時の道具。製品にも CI にも要らない | `eng/`（ADR 0005） |
| fixture | 初期テキスト・キー列・oracle が出した期待値（本文・カーソル・レジスタ）の組。単体テストが再生する | `tests/vim/`（json と生成物）、再生は `tests/unit/`（ADR 0005） |
| ワーカー | `src/adapters/win32` が所有する固定の 1 本のスレッド。要求を受けて完了を返す | 仕事の種類ごとの port（最初は `FolderPort`）（ADR 0004 / 0062） |
| 要求（request）/ 完了（completion） | ワーカーへ渡す不変の値と、UI スレッドへ返る版番号付きの値。完了の知らせは中身の無い合図で、中身は application が port から引く（ADR 0062） | application |
| 版番号 | 状態の世代。古い完了を捨てる唯一の判断材料 | application |
| 速さの基準値 | ベンチの機械ごとの参照値。退行でゲートが落ちる。「baseline」とは呼ばない | `eng/perf-reference.json`（ADR 0006） |
| 表示文字列 | 検証済み（空・制御文字・不正 UTF-8・256 バイト超を拒否）の UTF-8 文字列。窓に描く 1 行の正本 | `DisplayText`（core） |
| 外観 | OS のライト／ダーク設定に対応する閉じた集合 | `Appearance`（core） |
| 配色 | 外観ごとの背景と文字の色。純関数 `palette_for` の結果 | `Palette` / `RgbColor`（core） |
| 外観ポート | OS の外観を読む唯一の窓口。実装は adapters/win32（レジストリの `AppsUseLightTheme`） | `AppearancePort` / `Win32AppearanceAdapter` |
| エディタ設定 | pt の文字サイズ・検証済みフォント名・任意のテーマ・操作の案内の表示ほか、`settings.v7` に保存する値（範囲は型の定義と ADR 0170 決定 3 と 2026-11-16 の追補と ADR 0192 の決定 1 と ADR 0193 の決定 4 と 2026-11-24 の追補 2 が正本）。テーマ無しは OS 追従 | `EditorSettings`（core）、所有者は `EditorState`（ADR 0020 / 0079） |
| フォントサイズ | 有限の 8〜40 pt。既定 13.5 pt。DIP と既定比率は名前付き純関数で導く | `FontSize`（core） |
| Ex入力 | 本文・undo・レジスタと独立した1行256 bytesまでのUTF-8入力。Tab補完の元prefixと位置も持つ | `CommandLine`（core）、所有者は `EditorState`（ADR 0022） |
| Ex評価 | コマンドを検証し、任意の設定候補・タブ/一覧/文書操作の要求と結果表示、または閉じた失敗を返す純関数 | `evaluate_ex` / `ExResult` / `ExFailure`（core） |
| コマンド入力session | Ex一行入力またはCtrl+P一覧の一方だけを持つ任意の和型 | `CommandInput`（application）、所有者は `EditorState`（ADR 0023） |
| Ex の一覧要求 | `:e` は全ファイル、`:b` / `:ls` はタブ。引数を検索文字として同じ面へ渡し、確定するまでファイルを開かない | `ExPaletteRequest`（core）→ `EditorController::run_palette_request`（ADR 0064） |
| Ex の文書操作 | 現在の文書を保存/終了する閉じた要求。保存はGUIと同じ関数、終了は同じタブ操作へ渡す | `ExDocumentName` / `ExDocumentVerb`（core）→ `EditorController::run_document_request`（ADR 0066） |
| コマンドpalette | 共通の一行入力、決定的な部分列照合、候補選択。候補はEx補完と同じ一覧から導く | `CommandPalette` / `CommandChoice` / `PaletteLayout`（core）、`CommandPaletteView`（application） |
| 利用者テーマの所有値 | ファイル由来の名前・出典・配色を所有し、lvalueから既存Themeのviewを貸す | `ThemeName` / `ThemeDocument` / `OwnedThemeSource`（core、ADR 0024） |
| テーマファイルの検証 | version/名前/必須色/任意UI色/コントラストを検証。制限付き読込は既存FilePortへ委ねる | `ThemeCodec` / `ThemeContrast`、共通 `KeyValueFields`（adapters/win32） |
| 設定ポート | 設定の読込・保存と型付き失敗。保存形式・旧版（v1〜v3）から v4 への移行・競合保護は adapter、bytes の置換は FilePort | `SettingsPort` / `Win32SettingsAdapter`（ADR 0020 / 0079） |
| エディタの依存 | controller へ注入するポートの名前付き参照（外観・clipboard・file・code page・設定ほか。一覧は型の定義が正本） | `EditorPorts`（application / 合成は app、ADR 0020） |
| エディタ状態 | 編集の状態（アクティブな文書・ほかのタブの束・設定・外観・面など）の唯一の所有者。不変で、次状態を返す | `EditorState`（application） |
| 通常の結合文字境界 | 基底・後続の幅 0 の文字・共通の VS までの移動単位。Backspace は mark 一つ、VS は直前の code point と消す。完全な書記素クラスタではない（D38 / ADR 0065） | `ordinary_character_boundary` / `CaretMoveRequest`（core） |
| 通常の語の境 | 通常モードの Ctrl+← → と Ctrl+Backspace / Ctrl+Delete の止まり。同じ種類の文字の連なり＋後ろの空白が 1 語。種類は Vim の語の分類の表を 4 か所読み替えて引く。メモ帳（Office RichEdit）の実測に合わせ、漢字の辞書の切れ方は写さない（D82 / ADR 0009 の追補 #1394） | `ordinary_word_boundary`（core） |
| エディタフレーム | 1 回の描画に要る表示値（見えている行・配色・帯・面など）。UI はこれを写すだけ | `EditorFrame`（application） |
| 見た目のトークン | 採用案の寸法と配色。`core::Palette` が持ち、UI が写す | `docs/design/2026-09-15-look.md`（ADR 0008） |
| 矩形 VISUAL | `Ctrl-v` で入る 3 つめの VISUAL。選択の 2 つの角を仮想桁の矩形と読み、行ごとの範囲で編集する（ADR 0035） | `VimMode::visual_block` / `vim_block_range`（core） |
| 矩形レジスタ | 矩形で取った本文。行を LF で結んだ本文と、覆った桁の数（幅）を持つ。短い行へ貼るときは空白で埋める | `VimRegisterKind::block` / `VimBlockWidth`（core） |
| タイトルバーの配置 | タブ・「＋」・窓の操作の矩形とヒットテストを座標から決める純関数 | `TitleBarLayout`（core） |
| レンダラ | D3D11 → DXGI（flip・waitable・composition）→ DirectComposition → Direct2D の提示経路。`render` だけが描く | `Direct2DRenderer`（ui/win32） |
| 規約検査（conformance） | NeNe Nib 固有の自作ゲート | `eng/conformance.py`（CNF-NNN） |
| シンボル検査 | 中核の静的ライブラリの未定義シンボルを許可リストと照合する検査 | `eng/symbols.py`（ARC-003 / ARC-007 / CPP-013） |
| waiver | 1 つの規則に対する期限付きの狭い例外 | `docs/waivers/WVR-NNNN-*.md` |
| 機械強制の状態 | active / planned / 不能 / 不採用 | `docs/QUALITY_GATES.md` の強制マトリクス |
| negative proof | ゲートが意図した規則で落ちることの実測 | `docs/quality/gate-proofs.md` |

## 使ってはいけない語

`Manager` / `Helper` / `Util` / `Utils` / `Common` を型名の語尾に使わない（CPP-010）。
役割を語る名前が思いつかないときは、その型が 2 つの責務を持っている可能性が高い。
「baseline」は設定ファイル名にも語にも使わない（CNF-005）。速さの参照値は「基準値」と呼ぶ。
