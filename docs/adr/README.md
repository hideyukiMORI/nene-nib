# アーキテクチャ決定記録（ADR）

トレードオフのある判断を、**理由ごと**残す場所。正本ドキュメントが「いま何が規範か」を書くのに対し、
ADR は「なぜそう決めたか」「何を却下したか」を書く。

## 書き方

- 連番 4 桁 ＋ kebab の題名: `NNNN-short-kebab-title.md`
- `0000-template.md` を複製して書く
- 状態は `提案` / `受理` / `却下` / `置換（→ NNNN）`
- **却下した選択肢を必ず書く。** 再提案は、その理由への反論から始めること
- 受理された ADR を後から書き換えない。変えるときは新しい ADR で置き換える
- 文脈は可能な限り実データ（コード・履歴・計測・コンパイラの出力）で裏を取る

## 一覧

| ADR | 題名 | 状態 |
| --- | --- | --- |
| [0001](0001-strictness-is-mechanically-enforced.md) | 厳格さは機械で強制する | 受理 |
| [0002](0002-plain-win32-with-direct2d.md) | UI ライブラリを使わず、素の Win32 ＋ Direct2D / DirectWrite で描く | 受理 |
| [0003](0003-cpp23-clang-cl-foundation-and-measured-limits.md) | C++23 / clang-cl の検査基盤と実測できた限界を固定する | 受理 |
| [0004](0004-ui-thread-plus-one-worker.md) | 並行性は「UI スレッド＋固定ワーカー 1 系統」で、やり取りはメッセージだけ | 受理 |
| [0005](0005-own-vim-engine-verified-against-real-vim.md) | Vim は自前実装で、本物の Vim との差分テストで再現度を担保する | 受理 |
| [0006](0006-speed-gate-simd-and-table-driven-dispatch.md) | 速さはゲートで見張り、SIMD は区画に閉じ、Vim の分岐は表で書く | 受理 |
| [0007](0007-first-slice-frameless-window-direct2d-line.md) | 最初の縦切り: 枠なし窓に Direct2D で 1 行描き、OS のライト／ダークに従う | 受理 |
| [0008](0008-adopted-look-tabs-titlebar-statusbar-mica.md) | 採用した見た目: タブのタイトルバー・モードトグルのステータスバー・Mica・茄子色と橙 | 受理 |
| [0009](0009-editing-slice-piece-table-and-editing-states.md) | 編集の縦切り: piece table の本文・UTF-8 の内部表現・undo の単位・編集中の状態の見た目 | 受理 |
| [0010](0010-file-slice-fileport-encoding-detection-atomic-save.md) | ファイルの縦切り: `FilePort` と `CodePagePort`・文字コードと改行の判別・一時ファイルからの置換・未保存の印 | 受理 |
| [0011](0011-speed-measurement-timing-port-and-paint-coalescing.md) | 速さの縦切り: `TimingPort` の節目・ベンチ 3 本と機械ごとの基準値・`WM_PAINT` で 1 フレームにまとめる描画 | 受理 |
| [0012](0012-vim-engine-first-slice-and-oracle-fixtures.md) | Vim エンジンの最初の縦切り: core の純関数 `vim_step`・閉じた和型の鍵と効果・oracle が生成した fixture の再生 | 受理 |
| [0013](0013-startup-shows-the-window-before-the-device.md) | 起動は窓を先に見せてから D3D の device を作り、「窓が見えるまで」を第 2 の起動の値として基準値に載せる | 受理 |
| [0014](0014-ime-imm32-composition-outside-the-buffer.md) | 日本語入力は IMM32 を ui/win32 が直接受け、変換中の文字列は本文の外に持って描き、Vim の NORMAL では IME を切る | 受理 |
| [0015](0015-vim-operators-register-kind-and-insert-undo-unit.md) | Vim のオペレータは自分の回数を持ち、レジスタは種類を持つ LF の本文、INSERT の編集は 1 つの `Edit` に吸収する | 受理 |
| [0016](0016-ci-speed-reference-per-host-fingerprint.md) | CI の速さの基準値は host の指紋ごとに持ち、基準値の無い host では記録だけにして黙らず、記録を artifact で残す | 受理 |
| [0017](0017-theme-model-and-builtin-colorschemes.md) | テーマは core の値型 `Theme`（UI・本文・出典）で、有名テーマの UI トークンは整数演算の `derive_ui` から導き、組み込み 9 テーマと名前の表は 1 か所 | 受理 |
| [0018](0018-vim-visual-selection-as-range.md) | VISUAL は `VimMode` の 2 値で、engine は `Selection` を読み、選択を範囲に変える純関数 1 つでオペレータの経路に流す | 受理 |
| [0019](0019-vim-viewport-input-and-navigation-effect.md) | 表示領域は engine への入力で、画面移動は選択と先頭行を一緒に返す | 受理 |
| [0020](0020-versioned-editor-settings-and-point-font-size.md) | 設定は版付きで保存し、本文フォントは pt から描画とクリックへ同じ配置を導く | 受理 |
| [0021](0021-diff-scoped-verification-and-result-reuse.md) | 検証は差分から選び、関連入力が不変の成功結果を再利用する | 受理・追補 まとめ枝（1 PR = 1 commit で積み CI 1 回・rebase merge）・#1220・2026-11-04 |
| [0022](0022-ex-command-line-and-settings-evaluation.md) | Ex入力は本文から分離し設定の評価と保存を共用する | 受理 |
| [0023](0023-command-palette-and-shared-input-session.md) | Ctrl+PとExは入力session・候補・設定評価を共有する | 受理 |
| [0024](0024-user-theme-file-and-owned-values.md) | 利用者テーマは版付きファイルから所有する値へ検証して読む | 受理 |
| [0025](0025-user-theme-catalog-and-selection.md) | 利用者テーマの不変カタログを設定・Ex・Ctrl+Pで共有する | 受理 |
| [0026](0026-vim-character-search-and-scoped-oracle.md) | 行内文字検索の待ちと記憶を分け、oracleの未変更結果を再利用する | 受理 |
| [0027](0027-vim-line-jumps-and-exclusive-input-wait.md) | 指定行移動は既存motionへ接続し、次キー待ちは排他的に持つ | 受理 |
| [0028](0028-vim-open-lines-and-insert-repeat.md) | 行を開く操作と回数付きINSERTは既存の挿入・履歴へ流す | 受理 |
| [0029](0029-vim-character-replace-as-range-edit.md) | rは排他的な次文字待ちと範囲置換の効果で表す | 受理 |
| [0030](0030-vim-dot-repeat-as-key-replay.md) | `.` は直前の変更を鍵の列として記録し同じ経路へ再生する | 受理 |
| [0031](0031-vim-text-objects-as-one-range-function.md) | テキストオブジェクトは 1 本の範囲関数で d c y と VISUAL に同じ範囲を渡す | 受理 |
| [0032](0032-vim-search-as-input-line-and-one-key.md) | 検索は Ex と同じ入力行から入り、確定は engine の 1 つの鍵として届く | 受理 |
| [0033](0033-vim-visual-dot-repeat-by-extent.md) | VISUAL の変更の `.` は範囲の大きさを記録し、選び直してから鍵を再生する | 受理 |
| [0034](0034-vim-virtual-column-one-table.md) | Vim の桁は core の表示幅の表 1 本で仮想桁に直し、使う経路を閉じる | 受理 |
| [0035](0035-vim-visual-block-as-column-ranges.md) | 矩形 VISUAL は仮想桁の矩形を 1 本の範囲関数で決め、行ごとの範囲の列として編集する | 受理 |
| [0036](0036-line-ending-owned-by-text-buffer.md) | 改行の形は本文が 1 つ持ち、`\r` が改行の一部かどうかはその形だけで決まる | 受理 |
| [0037](0037-search-highlight-as-visible-line-spans.md) | 検索の当たりは見えている行だけを照合器で数え、行ごとの列として描く（`hlsearch` は既定オン） | 受理 |
| [0038](0038-model-per-seat-and-scripted-preparation.md) | 背景席は仕事の種類でモデルを明示し、繰り返す下ごしらえはスクリプトにする | 受理 |
| [0039](0039-implementation-seat-per-step-and-small-tool-output.md) | 実装席は工程ごとに新しい席にし、道具の出力を小さく保つ | 受理 |
| [0040](0040-display-line-with-control-glyphs.md) | 描画用の行は core の純関数が作り、制御文字は `^X`、書式用文字は `<xxxx>` に置き換えて桁の対応表を持つ | 受理 |
| [0041](0041-vim-incsearch-preview-outside-the-engine.md) | `incsearch` は入力中の当たりを engine の外の preview として持ち、確定は今までどおり 1 つの鍵で届く | 受理 |
| [0042](0042-unit-tests-split-by-scope.md) | 単体テストは scope ごとの翻訳単位に分け、`VimStep.cpp` は純関数の切り出しだけで縮める | 受理 |
| [0043](0043-incsearch-hop-moves-the-search-start.md) | incsearch の Ctrl-G / Ctrl-T は preview の検索の起点を当たりへ動かし、確定の鍵はその起点を運ぶ | 受理 |
| [0044](0044-add-buffer-in-chunks.md) | piece table の add バッファは固定長の chunk の列で持ち、piece は chunk を跨がず、先端を持つ値だけがその場で伸ばす | 受理 |
| [0045](0045-tab-stops-follow-vim-columns.md) | 本文の Tab は空白 `tabstop` 個ぶん（既定 8）の tab stop で描き、Vim の仮想桁と同じ位置に止まる | 受理 |
| [0046](0046-macros-record-keys-and-replay-through-dot-path.md) | マクロ `q` `@` は名前つきの鍵列を engine が録り、再生は `.` と同じ経路で 1 鍵ずつ流す | 受理 |
| [0047](0047-shared-newline-index-per-source.md) | 改行の索引はバッファ（original と各 add chunk）ごとに 1 本を共有し、piece はその窓だけを持つ | 受理 |
| [0048](0048-named-registers-as-one-text-table.md) | 名前つきレジスタ `"a` はマクロと同じ 26 本の本文の表で、鍵列 ↔ 本文の写しは core の 1 対 | 受理 |
| [0049](0049-space-backspace-wrap-motions.md) | `<Space>` `<BS>` は行をまたぐ `l` `h` で、オペレータ待ちと VISUAL では行末の位置に一度止まる | 受理 |
| [0050](0050-numbered-and-small-delete-registers.md) | 数字レジスタ `"0`〜`"9` と小削除 `"-` は書き手 1 本の規則で埋め、`.` は番号を 1 つ進めて再生する | 受理 |
| [0051](0051-clipboard-registers-through-controller.md) | クリップボードのレジスタ `"+` `"*` は engine が写しを読み書きし、OS との往復は controller が `ClipboardPort` で行う | 受理 |
| [0052](0052-undo-caret-restores-the-first-edit-position.md) | `u` と Ctrl-r の後のキャレットは undo の単位が覚えた戻り先で、戻り先は最初の編集の瞬間のキャレット | 受理 |
| [0053](0053-vim-character-is-a-code-point-with-its-zero-width-followers.md) | Vim の 1 文字はコードポイント 1 つと直後に続く幅 0 のコードポイントの列で、判定は仮想桁の表を使う | 受理 |
| [0054](0054-fixture-key-notation-has-one-table.md) | fixture の鍵の記法の表は oracle の 1 つで、C++ の表はそこから作る生成物 | 受理 |
| [0055](0055-pasted-text-takes-the-document-line-ending.md) | 貼り付けた本文の改行は文書の改行の形に揃える | 受理 |
| [0056](0056-tabs-park-inactive-documents-behind-the-active-one.md) | 複数タブは、アクティブな文書を今の形のまま持ち、ほかの文書は不変の束として脇に置く | 受理 |
| [0057](0057-tab-destination-is-one-pure-function.md) | タブの行き先は 1 つの純関数が決め、Vim の `gt` `gT` と Ex と一覧が共用する | 受理 |
| [0058](0058-ctrl-tab-walks-tabs-in-recent-order.md) | Ctrl+Tab は最近使った順に歩き、Ctrl を離したときに確定する | 受理 |
| [0059](0059-session-remembers-tabs-and-loads-them-on-view.md) | 前回のタブは別のファイルに覚え、起動のときは見ていたタブだけを読む | 受理 |
| [0060](0060-ctrl-p-lists-files-and-marks-select-the-source.md) | Ctrl+P の一覧は 1 つの候補の列で、行頭の記号が出どころを絞る | 受理 |
| [0061](0061-the-palette-takes-ime-input-and-opens-with-it-off.md) | Ctrl+P の面は日本語入力を受け、IME はオフで開いて使う人に任せる | 受理 |
| [0062](0062-the-worker-reads-the-folder-and-the-palette-keeps-its-result.md) | 同じフォルダは裏のワーカーが読み、面は絞り込みの結果を持って見えている行だけを載せる | 受理 |
| [0063](0063-bookmarks-are-explicit-and-share-the-file-palette.md) | ブックマークは明示操作で保存し、同じファイルの候補を一覧で共有する | 受理 |
| [0064](0064-ex-file-commands-open-the-shared-palette.md) | Ex のファイル命令は共通の一覧を開く | 受理 |
| [0065](0065-ordinary-combining-character-boundaries.md) | 通常モードの結合文字と削除方向を区別する | 受理 |
| [0066](0066-ex-save-and-quit-use-document-operations.md) | Ex の保存と終了は既存の文書操作を通る | 受理 |
| [0067](0067-ex-filenames-share-atomic-save-policy.md) | Ex のファイル名は共通保存へ渡し、新規作成を原子的に守る | 受理 |
| [0068](0068-split-starts-with-a-bounded-render-probe.md) | split は文書タブを維持する案と限定した描画試作から判断する | 受理（実験方法・製品採用は未決） |
| [0069](0069-reuse-visible-body-text-layouts.md) | 表示中の本文の文字組みを描画器が再利用する | 受理 |
| [0070](0070-status-text-layouts-stay-in-a-fixed-renderer-cache.md) | ステータスの文字組みは描画器の固定枠に保持する | 受理 |
| [0071](0071-cache-complete-system-font-fallback-requests.md) | 完結した字体選択要求の固定上限保持 | 受理・性能総合hold |
| [0072（実験記録）](../quality/history/5-cm-font-glyph-width-split-reeval.md) | 行bitmapの保持（原ADRは隔離実験枝と証拠bundle） | 最終候補に不採用 |
| [0073](0073-visible-body-glyph-capsule.md) | 本文の可視字形の保持 | 受理・性能総合hold |
| [0074](0074-index-display-width-from-the-canonical-ranges.md) | 正本の幅表からBMP索引を生成 | 受理・性能総合hold |
| [0075](0075-merge-acceptance-uses-the-speed-gate-and-effect-size.md) | 性能改善の統合は正式な速さのゲートと効果の大きさで受理し、事前実験の保留は記録として残す | 受理 |
| [0076](0076-sdk-fixed-com-signatures-are-a-permanent-boundary-rule.md) | SDK が固定した COM の署名は恒久の境界の規則にし、waiver を閉じる | 受理 |
| [0077](0077-render-cache-contracts-are-tested-without-a-window.md) | 描画の保持の契約は窓を作らない試験で守り、字体選択の保持の取り付けは最善の努力にする | 受理 |
| [0078](0078-operations-are-one-table-for-keys-and-the-f1-list.md) | 操作は core の 1 つの表に持ち、鍵と F1 の一覧が同じ 1 本の道で実行する | 受理 |
| [0079](0079-operation-guides-and-settings-migration.md) | 操作の案内は操作表から描き、設定は旧版を残して移行する | 受理 |
| [0080](0080-detected-file-text-owns-the-validated-bytes.md) | 文字コードを判定した本文が検証済みのバイト列を所有し、本文へ移す | 受理 |
| [0081](0081-consume-temporary-editor-state-through-one-update-path.md) | 一時的なエディタ状態は同じ更新経路へ所有権を渡し、不要な置換を省く | 受理 |
| [0082](0082-scoped-probes-compare-identical-work-without-a-window.md) | 同じ固定処理を窓なしで前後比較する | 受理 |
| [0083](0083-reuse-gutter-layouts-and-swap-chain-target.md) | 行番号の文字組みと描画先を寿命の内で再利用する | 受理 |
| [0084](0084-intent-delivery-does-not-build-visible-lines.md) | 意図の反映値は行を作らず、描画と当たり判定でだけ frame を作る | 受理 |
| [0085](0085-completed-history-edits-are-private-immutable-values.md) | 確定済み履歴の編集は私有の不変値として共有する | 受理・#334で採用 |
| [0086](0086-ascii-runs-stay-inside-the-utf8-validator.md) | ASCIIの連続区間はUTF-8検証の正典の中でまとめて数える | 受理・#334で採用 |
| [0087](0087-release-thinlto-keeps-symbol-boundaries.md) | ReleaseのThinLTOとシンボル境界の実験 | 製品不採用・実験記録 |
| [0088](0088-vim-registers-are-private-immutable-snapshots.md) | Vimレジスタ本文は私有の不変snapshotで共有する | 受理・#334で採用 |
| [0089](0089-recorded-vim-keys-are-private-immutable-chunks.md) | 記録したVim鍵列は私有の不変chunkとして共有する | 受理・#334で採用 |
| [0090](0090-block-caret-and-recording-reuse-retained-text.md) | ブロックカーソルと録画表示も保持済みの文字を使う | 受理・#334で採用 |
| [0091](0091-palette-filtering-reuses-the-previous-candidate-set.md) | 一覧の照合は小文字の写しを作らず前の候補集合を再利用する | 受理・#341で採用 |
| [0092](0092-cp932-conversion-writes-the-bounded-output-once.md) | CP932変換は上限内の出力を一回で書く | 受理・#341で採用 |
| [0093](0093-pattern-evaluation-keeps-prioritized-states-per-position.md) | 検索の照合は文字位置ごとに優先順を保った状態を一度ずつ評価する | 技術受理・#353 |
| [0094](0094-column-offset-stops-on-the-shared-piece-walk.md) | 桁からbyte位置への変換は共通の断片走査を必要な境界で止める | 技術受理・#353 |
| [0095](0095-visible-line-spans-advance-through-the-owned-line.md) | 行の選択と検索の桁は所有済み本文の端点を順に数える | 技術受理・#355 |
| [0096](0096-palette-location-matching-borrows-complete-text-segments.md) | 一覧の場所照合は完結した文字列の区間を借りて読む | 技術受理・#358 |
| [0097](0097-renderer-positions-advance-through-the-display-line.md) | 描画の桁変換は表示行の端点を順に数える | 技術受理・#360 |
| [0098](0098-tinted-text-reuses-the-body-glyph-path.md) | 色を塗り直す文字も本文の字形経路を使う | 技術受理・#362 |
| [0099](0099-tint-clips-outside-the-current-target-are-skipped.md) | 現在の描画面の完全外側にある着色clipを省く | 実験不採用・#364 |
| [0100](0100-visible-lines-reserve-only-the-existing-row-range.md) | 表示行一覧は既存の生成範囲ぶんを一度予約する | 技術受理・#367 |
| [0101](0101-tint-clip-reevaluation-detects-input-and-preserves-product-pixels.md) | 画面外clipの再評価では入力混入と製品全画素を先に検証する | 実験保留・#372 |
| [0102](0102-remembered-search-owns-one-immutable-parsed-value.md) | 確定した検索は文字列・方向・解析結果を一つの不変値として共有する | 技術受理・#376 |
| [0103](0103-preview-offset-is-resolved-once-per-frame.md) | 検索プレビューの位置変換は一画面に一度だけ行う | 技術受理・#378 |
| [0104](0104-temporary-document-view-is-moved-into-the-frame.md) | 一時の文書表示値はframeへ所有を移す | 技術受理・#380 |
| [0105](0105-fixed-status-labels-are-borrowed-by-the-validator.md) | 固定のステータスラベルは検証器へ直接借用する | 技術受理・#382 |
| [0106](0106-file-name-search-stops-at-the-last-separator.md) | ファイル名の探索は末尾の区切りで止める | 技術受理・#386 |
| [0107](0107-tab-display-owns-only-the-clipped-range.md) | タブ表示は省略後の範囲だけを一時所有する | 技術受理・#388 |
| [0108](0108-completed-command-input-transfers-ownership.md) | 完成したコマンド入力は既存の所有先へ移す | 技術受理・#392 |
| [0109](0109-ex-completion-owns-only-matching-candidates.md) | Ex補完の候補は一致を確かめてから所有する | 技術受理・#394 |
| [0110](0110-completion-prefix-is-borrowed-for-the-synchronous-call.md) | 補完prefixは同期呼び出しの間だけ借用する | 技術受理・#396 |
| [0111](0111-palette-choices-transfer-owned-values.md) | パレット候補は所有値をコピーせず渡す | 技術受理・#398 |
| [0112](0112-operation-choices-own-only-matched-display-values.md) | 一致した操作候補だけ表示値を所有する | 技術受理・#400 |
| [0113](0113-status-position-uses-local-decimal-storage.md) | ステータス位置の数値を局所領域から所有する | 技術受理・#402 |
| [0114](0114-wrapped-rows-share-the-body-text-layout.md) | 折り返した画面行は本文の文字組みを共有して求める | 技術受理・#410 |
| [0115](0115-beta-package-from-clean-main.md) | ベータ配布物は受理済みmainの同じRelease経路から作る | 受理・#413、初回ベータ公開済み |
| [0116](0116-file-drop-enters-the-existing-open-path.md) | ファイルのドロップは既存の開く意図へ渡す | 受理・#416 |
| [0117](0117-expanded-colorschemes-and-gutter-background.md) | 配色の拡充と行番号背景は既存のTheme表へ集約する | 技術受理・#419 |
| [0118](0118-ci-only-at-merge-except-documentation.md) | CIはマージ直前だけ、文書のみなら起動しない | 受理・#430、hide明示指定 |
| [0119](0119-utf8-save-borrows-piece-segments.md) | UTF-8保存は本文の断片を同期呼出し中だけ借用する | 受理・#442 |
| [0120](0120-split-acceptance-is-relative-and-tail-bounded.md) | splitは単画面との差とp95を分けて採用判断する | 採用条件受理・#443、製品採用/測定は未了 |
| [0121](0121-newline-index-is-bounded-by-source-bytes.md) | 改行索引の容量は本文のバイト数で制限する | 技術受理・#446、既存の速度基準超過は#460へ分離 |
| [0122](0122-utf8-validation-retains-only-the-unfinished-sequence.md) | 分割UTF-8検証は未完の符号列だけを保持する | 限定実装・#452、試験/技術受理は保留 |
| [0123](0123-ui-language-is-a-versioned-setting.md) | 表示言語は版付き設定に持ち、OSの観測値から明示操作時に解決する | 受理（D69・2026-10-28 の改訂で 6 言語と文の表）・#456 #1019 |
| [0124](0124-file-read-completes-the-declared-size.md) | 宣言サイズを取得し終えるまで読込を成功にしない | 受理・#463、対象139契約と境界検査成功 |
| [0125](0125-source-resource-lifetime-is-probed-before-product-ports.md) | 退避資源の寿命を製品portへ入れる前に小さく確かめる | 限定実験受理・#465、同期228契約成功/製品API採用前 |
| [0126](0126-overlapped-cancellation-drains-before-release.md) | OVERLAPPEDの取消要求と最終完了を分けて資源を回収する | 受理（隔離実験の寿命・取消契約。製品採用とASanの全検査範囲は未受理） |
| [0127](0127-large-file-integration-reserves-prepares-and-commits.md) | 大容量本文の接続は資源を予約し、準備した操作と保存版を一度だけ確定する | 受理（製品接続の設計契約のみ。実装・実容量・性能の受理ではない） |
| [0128](0128-caret-follow-settles-where-scroll-is-read.md) | キャレット追従はスクロールを読む所で 1 回だけ解決する | 提案・#474、連打の layout を打鍵ごとに作らない |
| [0129](0129-vim-step-requests-the-viewport-when-needed.md) | Vim の鍵は viewport を必要なときだけ求める | 提案・#476、INSERT の連打で追従を解決しない |
| [0130](0130-graphics-dlls-are-delay-loaded.md) | 描画と文字組みの DLL は遅延読み込みにする | 提案・#479、窓が見えるまでを 2〜4 ms 縮める |
| [0131](0131-d3d-device-is-warmed-up-on-the-worker.md) | D3D11 の device は worker で先に作り始め、窓を見せてから受け取る | 提案・#481、起動 −15 ms / 16 MiB −29 ms の実験 |
| [0136](0136-ci-builds-product-and-tests-in-release.md) | マージ直前のCIは製品と単体テストをReleaseでビルドして回す | 提案・#514、初回のrunの成功で受理 |
| [0137](0137-autosave-every-30-seconds.md) | 未保存の編集は30秒ごとに裏で退避し、正常に閉じたら消し、起動で残っていれば1回聞く | 受理（D47・main 2026-10-17）・#515・追補 flush と clear の上限は構築の引数・#2049 |
| [0138](0138-giant-line-bench.md) | 1 行が 16 MiB の文書のベンチ | 受理・#513、基準値は #644（2026-10-18）で「はい」の 2 本を採用・判定の 8 本には入れない |
| [0139](0139-giant-lines-in-text-form-use-a-window.md) | text の表示では、巨大な行を折り返さず、キャレットの周りの窓だけを文字組みして印を付ける | 提案・#547（土台は #544）・D53 |
| [0140](0140-giant-lines-open-as-grid-after-asking.md) | 巨大な行を含む文書は、聞いてから格子表示で開く | 受理（D53・main 2026-10-16〜17）・#544 |
| [0141](0141-file-read-arrives-as-sealed-bytes.md) | ファイルの読みは core が予約した封印済みの列で届き、判定と本文へ複写なしで移る | 提案・#581、正式ゲートと独立レビューで受理 |
| [0142](0142-preassign-fallback-fonts-to-missing-runs.md) | 主字体に無い文字の連続区間には、OS の MapCharacters が選ぶ字体を layout の範囲に先に当てる | 提案・#586（採用は決定 6 の一致） |
| [0143](0143-merge-ci-dispatches-main-definition.md) | マージ直前の CI は main の workflow 定義で起動し、PR の head は入力で checkout する | 提案・#599 |
| [0144](0144-grid-page-moves-and-gj-gk-by-screen-rows.md) | 格子の画面移動と `gj` `gk` は画面行の単位で、engine が行の画面行を問いで引いて決める | 提案・#595 #596・D54・追補 決定 10・#653 |
| [0145](0145-horizontal-scroll-keys-decided-by-engine.md) | 窓と wrap off の横送り `zl` `zh` `zL` `zH` `zs` `ze` は engine が決め、application は幅と横位置を問いで答える | 提案・#634・D56 |
| [0146](0146-vertical-alignment-keys-decided-by-engine.md) | 縦の位置合わせ `zt` `zz` `zb` `z<CR>` `z.` `z-` は engine が先頭行を決め、格子では画面行の単位で合わせる | 受理・#639・D54・独立レビュー R 1 → 差し戻し 1・hide の試用 OK・PR #646（2026-10-18）・追補 決定 9・#654 |
| [0147](0147-display-line-ends-decided-by-engine.md) | 画面行の端と中の motion `g0` `g$` `gm` `gM` は engine が画面行の範囲と見えている升から決める | 提案・#661 |
| [0148](0148-split-keeps-the-active-pane-path-and-parks-the-other.md) | split は操作中の枠を今の経路のまま持ち、もう 1 つの枠を受け身の表示として脇に置く | 提案・#680 #682 |
| [0149](0149-utf16-with-bom-is-read-and-written-back.md) | UTF-16（LE / BE・BOM つき）のファイルは BOM で見分けて読み、同じ形で書き戻す | 提案・#497 |
| [0150](0150-palette-selection-scrolls-at-the-edge-and-previews-colorschemes.md) | 面と補完の一覧は選択が見えている範囲の中を動き端を越えるときだけ送る、配色の候補は保存せずに仮に当てて見せる | 提案・#706 #707・D59 |
| [0151](0151-md4c-vendored-as-third-party-target-with-digest-check.md) | md4c を `third_party/md4c` の別 target として取り込み（上流のバイト列・LF の SHA-256 を CNF-013 が照合）、core の `parse_markdown` が平らなブロックの列に写す | 提案・#764（段 1）・#765（段 2）・D7 |
| [0152](0152-vim-marks-are-document-values-adjusted-by-edits.md) | Vim のマークは文書の値で、engine は借りて読み、変更を `VimStep` に添えて返す。編集で行がずれたら純関数で直す（`%` は移動の表の 1 行） | 提案・#767 |
| [0153](0153-refusal-bell-through-typed-bell-port.md) | 断りの音は型のある `BellPort` で鳴らし、鳴らすかは application の 1 か所（`reject`）が決める（入力行の確定とファイル操作の失敗だけ・鍵の失敗は鳴らさない） | 提案・#789 |
| [0154](0154-document-language-is-a-document-value-with-one-core-table.md) | 文書の言語は文書の値で、表は core に 1 つ。設定とセッションには入れない | 提案（hide の試用の後に受理）・#776 |
| [0155](0155-markdown-preview-sits-in-the-other-pane-with-ticketed-port-and-tick.md) | Markdown プレビューは split の other の枠に置き、更新は券つきの `MarkdownPort` と 200 ms の tick の間引きで行う | 受理（試用 OK 2026-10-22）・#800 #801 |
| [0156](0156-syntax-colors-are-column-spans-lexed-from-200-lines-above-and-drawn-by-cutting-glyph-runs.md) | 構文の色は本文の桁の区間で、見えている行の 200 行前から走らせ、保持した字形 run を cluster で切って描く | 受理（試用 OK 2026-10-22）・#815 #816 |
| [0157](0157-clipboard-html-pastes-by-document-language-through-one-core-converter.md) | クリップボードの HTML は文書の言語で貼り方が決まり、変換は core の純関数 1 本 | 受理（試用 OK 2026-10-22）・#774 |
| [0158](0158-split-editor-controller-and-vim-step-by-meaning-without-behavior-change.md) | `EditorController.cpp` と `VimStep.cpp` を意味の単位で複数の翻訳単位に分ける（振る舞いを変えない） | 受理（D48・2026-10-28）・#992 |
| [0159](0159-documents-open-through-one-read-port-that-completes-on-the-worker.md) | 文書を開く道は 1 本の読みの port を通り、大きなファイルは worker で読んで揃ってから採用する | 受理（D63・2026-10-28）・#993 |
| [0160](0160-language-server-io-is-one-port-with-overlapped-pipes-and-a-core-json-rpc-framer.md) | 言語サーバーの入出力は 1 本の port（OVERLAPPED のパイプと子プロセス）で、JSON-RPC の枠と JSON は core の純関数 | 受理（D60 / D65・2026-10-28）・#994 |
| [0161](0161-language-server-diagnostics-are-document-values-drawn-as-underlines.md) | 言語サーバーの診断は文書の値で、区間の下線と右端の件数で見せる | 受理（D65・2026-10-28）・#995 |
| [0162](0162-file-explorer-is-a-side-panel-fed-by-the-folder-port.md) | ファイルエクスプローラーは本文の左の面で、ツリーは core の値、フォルダは `FolderPort` の worker が読む | 受理（D66・2026-10-28）・#997 |
| [0163](0163-easymotion-labels-visible-jump-targets-through-the-engine.md) | イージーモーションは engine の状態機械で、見えている跳び先に印を出し、印の鍵で跳ぶ | 受理（D67・2026-10-28）・#998 |
| [0164](0164-matchparen-highlights-the-partner-bracket-within-the-visible-range.md) | matchparen はキャレットの下の括弧の相手を、見えている範囲（と前後 1 画面）で探して枠で見せる | 受理（D67・2026-10-28）・#999 |
| [0165](0165-commentary-surround-and-autopairs-are-engine-operations-over-one-pair-table.md) | commentary・surround・autopairs は engine の操作で、囲みと記号の表は core の 1 つずつ | 受理（D67・2026-10-28）・#1000 #1001 #1004。追補 2026-12-10（#2150 #1000）: commentary の実装の形と通常モードの Ctrl+/ |
| [0166](0166-change-marks-indent-guides-and-yank-flash-are-frame-values-over-visible-lines.md) | 変更のある行の印・indent guides・yank の光りは、見えている行だけから作る frame の値 | 受理（D67・2026-10-28）・#1002 #1005 #1006 |
| [0167](0167-project-search-runs-on-the-worker-and-streams-hits-into-the-palette.md) | プロジェクトの全文検索は worker が塊ごとに読んで当たりを Ctrl+P の面に流し込む | 受理（D67・2026-10-28）・#1003 |
| [0168](0168-ex-substitute-family-is-one-edit-with-visible-preview.md) | Ex の `:s` の族は 1 回の `Edit` で、入力中の当たりは見えている行だけの preview | 受理（D67・2026-10-28）・#1007 |
| [0169](0169-insert-completion-is-a-per-document-word-table-shown-in-the-palette-face.md) | INSERT の補完は文書ごとの語の表から、面は Ctrl+P の部品で、LSP の候補も同じ面に載る | 受理（D67・2026-10-28）・#1008 |
| [0170](0170-settings-modal-lists-features-with-measured-speed-cost-tiers.md) | 設定モーダルは機能のオン・オフを一覧にし、速さへの影響の段は測った数字から機械で決める | 受理（D68・2026-10-28）・#1016 |
| [0171](0171-minimap-is-a-retained-bitmap-redrawn-only-for-edited-lines.md) | ミニマップは文書ごとの bitmap に 1 回描いて持ち、編集した行の帯だけ描き直す | 受理（D70・2026-10-28）・#1017 |
| [0172](0172-start-screen-shows-recent-files-and-entry-actions-on-the-untouched-untitled-document.md) | 起動画面は、何も書いていない無題の文書の本文の面に最近のファイルと入口の操作を出す | 受理（D70・2026-10-28）・#1018 |
| [0173](0173-small-editor-niceties-trailing-space-todo-marks-color-swatches-file-operations-and-line-search.md) | 末尾の空白・TODO の強調・色の見本・ファイル操作・行のファジー検索は、既存の道に 1 行ずつ足す | 受理（D70・2026-10-28）・#1011〜#1015 |
| [0174](0174-ordinary-mode-find-replace-and-go-to-line-share-the-input-line-and-the-vim-matcher.md) | 通常モードの検索・置換・行へ移動は、Ex の入力行と Vim の照合器を共用する | 受理（D71・2026-10-29）・#1046 |
| [0175](0175-the-clock-is-one-port-read-only-when-f5-inserts-the-date-and-time.md) | 現在時刻は `ClockPort` の 1 本で、読むのは F5 で日時を挿入するときだけ | 受理（D71・2026-10-29）・#1050 |
| [0176](0176-vim-map-is-a-settings-row-applied-by-one-key-table-at-the-window-entry.md) | Vim の `map` は設定 v4 の行で、置き換えは窓の入口の鍵の表 1 つが行い、engine は知らない | 受理（D72・2026-10-29）・#1058 |
| [0177](0177-printing-is-one-port-that-draws-the-body-layout-into-an-xps-print-control.md) | 印刷は port 1 本で、本文と同じ DirectWrite の layout を XPS の print control に描く | 受理（D71・2026-10-29）・#1047 |
| [0178](0178-shell-registration-is-one-port-written-only-by-an-explicit-operation-under-hkcu.md) | Windows のエクスプローラーへの登録は port 1 本で、HKCU だけに、明示の操作のときだけ書く（段 1・段 2 は Store の段階） | 受理（D73・2026-10-30）・#1087 |
| [0179](0179-the-transient-tab-is-one-window-mark-replaced-by-opening-in-place.md) | プレビューのタブは窓に 1 つの印で、置き換えは「同じ位置に開いて前の文書を外す」の 1 本 | 受理（D83・2026-11-11）・#1397 |
| [0180](0180-state-copies-share-the-history-and-the-piece-list.md) | 状態の写しは undo の履歴と piece の列を複製しない（履歴は塊の不変の列・piece の列は共有の束） | 受理（設計席・2026-11-11）・#1473 |
| [0181](0181-vim-change-mark-is-one-engine-effect.md) | Vim の鍵が「undo の単位を作ったか」と「本文を変えたと数えるか」は engine が効果に添える 1 つの印 | 受理（設計席・2026-11-12）・#1440 |
| [0182](0182-insert-ctrl-o-is-a-restart-mark.md) | INSERT の Ctrl-o は「INSERT を抜けて、NORMAL の命令 1 つの後に始め直す印」 | 受理（設計席・2026-11-12）・#1517 |
| [0183](0183-piece-list-prefix-sums-and-binary-search.md) | piece の列は累積の長さと改行の数を持ち、読む口は二分探索で引く（段 1）。塊の列は次の段 | 受理（設計席・2026-11-12）・#1474 |
| [0184](0184-vim-pattern-syntax-grows-in-stages.md) | 照合器の構文を段で広げる: 量は原子の写しに開き、選択からは命令の列と優先順の状態集合で照合する（段 1: 原子 1 つに付く量） | 受理（設計席・2026-11-12）・#1566 |
| [0185](0185-app-icon-is-one-svg-and-the-derived-files-are-checked-by-pixels.md) | アプリアイコンの正本は SVG 1 つで、ICO と MSIX のロゴは道具 1 本の生成物。一致は画素で確かめる | 提案（実装席・2026-11-13）・#1580 |
| [0186](0186-msix-is-a-second-package-of-the-same-release-exe.md) | MSIX は同じ Release の exe を包む 2 つ目の配布の形で、身元は表 1 つ・版は `project()` から導く | 提案（実装席・2026-11-13）・#1581 |
| [0187](0187-rule-states-and-texts-follow-what-the-machines-enforce.md) | 規則の状態と文を、現に機械が強制している形に合わせる（CPP-002 / 012 / 018 / 019 を active に・CPP-003 / 006 / 009 / 016 に例外を名指しする） | 受理（施主の了承 2026-11-15）・#1718 |
| [0188](0188-vim-mode-sees-the-body-without-the-final-line-break.md) | Vim のモードは、最後の改行を除いた本文を見る（改行で終わる本文の行の数を Vim に揃える・旗は開いたときと Vim に入ったときに決める・画面も同じ） | 受理（施主決定 D94・2026-11-15）・#1739 |
| [0189](0189-finder-preview-pane-and-waiting-effect.md) | 探して見る面: プレビュー欄は面の配置の 1 つの値で、中身は worker が読む窓。待ちの間の演出は合図で進む純関数 | 受理（施主決定 D95 / D96・実装は段 P1〜P3・D41） |
| [0190](0190-language-server-completion-hover-and-definition-share-one-request-table.md) | 言語サーバーの補完・hover・定義へは、id で結んだ要求と文脈つきの答えで、面は ADR 0169 の補完の面と小さな札（通常モードは Ctrl+Space・F12、Vim は Ctrl-n の面・`K`・`gd`） | 提案（設計席・2026-11-18）・#1821 |
| [0191](0191-language-server-references-symbols-signature-help-and-formatting.md) | 言語サーバーの参照・記号・引数の情報・整形は、ADR 0190 の要求の表に種類を足し、一覧は Ctrl+P・札は hover の札・整形は 1 回の置き換え（参照 `grr`・Shift+F12、記号 `gO`、引数の情報と整形は鍵なし） | 提案（実装席 E・2026-11-22）・#1947 / #1955 / #1959 / #1993 |
| [0192](0192-caret-motion-trails-behind-the-caret.md) | キャレットの動きは尾を引く多角形を本文の上に重ね、四隅は core の純関数、進みは合図の意図が運ぶ（設定は `settings.v6` の `caret_motion` と `caret_motion_time`・既定はオフ） | 提案（実装席・2026-11-22・試用の後に受理）・#1933 |
| [0193](0193-body-decorations-are-column-spans-drawn-over-the-retained-layout.md) | 本文の飾り（インデントガイド・ブラケットペアガイドと括弧の色分け・不可視文字）は、application が行に置く桁の欄を renderer が保持した layout の外に重ねて描く（オン・オフは `features=` の `indentguides` `bracketpairs` `bracketcolors` `list`・形は `settings.v6`・既定はオフ） | 提案（施主の決め 2026-11-23 を含む・ペアガイドの重なりは確かめ待ち）・#1981 |
| [0194](0194-language-server-rename-and-code-actions-apply-workspace-edits-tab-by-tab.md) | 言語サーバーの名前の変更とクイックフィックスは、WorkspaceEdit を先に全部検査し、ファイルごとにタブへ切り替えて `replace` を 1 回ずつ当てる（未保存のまま残す・名前の変更 F2 / `grn`、クイックフィックス Ctrl+. / `gra` は Ctrl+P の `=`） | 提案（ADR の席 A1・2026-11-24）・#2002 |
| [0195](0195-syntax-roles-grow-by-derived-colors-and-semantic-tokens-overlay-the-lexer.md) | 構文の役割は 19 に増やして色は既存の 16 欄からの導出の表で決め、言語サーバーの semantic tokens は文書の値として持って字句器の区間の上に重ねる | 提案（下調べの席 A2・2026-11-25・見え方の 6 問は 2026-12-01 に施主が決めた・D126） |
| [0196](0196-vim-indent-shiftwidth-expandtab-shiftround-from-the-window.md) | Vim の字下げの値（shiftwidth・expandtab・shiftround）は窓の記憶の 1 組を engine が view で受け、`>` `<` と autoindent は「桁 → 作り直し」の 1 本を共用する（段 1 は保存しない・置き場と保存と推し当ては hide が決めて次の段） | 提案（実装席・2026-12-01）・#1991 / #2088 |
| [0197](0197-vim-marks-list-in-palette-gutter-letter-and-marks-file.md) | Vim のマークは Ctrl+P の `'` で一覧にし、行番号の右の余白に字を見せ、閉じた後は `marks.v1` に残す。通常モードの行のブックマークは同じ表の空いている字 | 提案（2026-12-01・見本の 5 問は施主が決めた・D128） |
| [0198](0198-root-folder-bookmarks-in-palette-with-folder-listing-preview.md) | root（開いたフォルダ）をブックマークし、Ctrl+P の `*` で選ぶ。プレビュー欄はフォルダの直下の一覧を出す | 提案（2026-12-01・見本の 5 問は施主が決めた・D128） |
| [0199](0199-window-placement-is-recorded-on-close-and-fitted-by-one-pure-function.md) | 窓の位置と大きさは閉じるときに `window.v1` へ記録し、起動で core の純関数 `window_fit` 1 本が「記録どおり」か「初期値」かを決める（覚えるかも `window.v1`・画面の列挙は ui/win32） | 提案（実装席・2026-12-05・段 1 は `:set restorewindow` と F1 の操作・設定の面は段 2）・#2108 |
| [0200](0200-inline-completion-ghost-text-and-typed-completion.md) | ゴーストテキストは補完の面の「Tab で入る候補」の残りを行末に重ねて描き、名前の打ち始めで開く面は `typed_for_language` の 1 本に足す（AI のサーバーの `inlineCompletion` は保留） | 提案（2026-12-05・順と範囲と切り替えは施主が決めた・D131）・#2137 |
| [0201](0201-emmet-abbreviation-expands-through-one-pure-function.md) | Emmet の省略記法は core の純関数 1 本で展開し、段 1 は鍵なしの F1 の操作で入れる | 提案（2026-12-05・鍵は施主が決める） |
| [0202](0202-outside-file-changes-are-checked-by-stamp-and-reloaded-as-one-edit.md) | 外で書き換わったファイルは「大きさと更新の時刻」の印 `FileStamp` で気付き、中身を比べてから `replace` の 1 回の編集で読み直し、保存の直前の 1 回の読み（`guarded_save`）で黙って上書きしない（`features=` の `autoread` `watchfiles`・保存の守りは切れない） | 提案（2026-12-06・振る舞いは施主が決めた・D134）・#2166 |
| [0203](0203-idle-play-on-the-start-screen-is-a-signal-a-pure-scene-and-the-one-animation-timer.md) | 起動画面を放置したときの遊びの演出は、30 秒おきの合図 `IdlePlayTick` が「入力の番号が変わらない回数」を数えて始め、絵は種と frame の番号から core の純関数が作り、進みは今のキャレットの動きの合図の 1 本が運ぶ（`features=` の `idleplay`・鍵は止めて効かせ、クリックは捨てる） | 提案（2026-12-07・振る舞いは施主が決めた・D135・設定の持ち方とペン先の大きさは未決）・#2205 |
| [0204](0204-explorer-file-operations-go-through-one-entry-port-and-the-input-line.md) | 左の木からの新しいファイル・新しいフォルダ・名前の変更・ごみ箱へは、型のある port `FileEntryPort` 1 本（作る・名前の変更は Win32 のファイルの API で同期・ごみ箱だけ worker の `IFileOperation` と完全に消すことを断る sink）と今の入力行を通す。名前の変更ではタブのパスが付いて行き、ごみ箱へは y / n で聞いて、未保存でないタブは閉じ未保存のタブは残す（`missing`） | 提案（2026-12-08・hide の決めと設計席の裁定を書き込んだ）・#1014 |
| [0205](0205-user-snippets-are-read-once-by-a-typed-port-and-expanded-through-the-snippet-fields.md) | 自分で登録するスニペット（VS Code の形式・JSONC）は設定の隣の `snippets` を型のある port で補完の面を最初に開くときと F1 の読み直しで 1 回だけ読み（打鍵と Tab では読まない）、手で開いた面の候補（印 `s`）と prefix ＋ Tab（`features=` の `snippettab`・Vim は `snippettabvim`）から #2258 の穴埋めの 1 本で入れる | 提案（2026-12-11・読みの時機は設計席の確認待ち）・#2264 |
| [0206](0206-nibrc-is-read-after-the-first-frame-and-checked-by-the-ex-evaluator.md) | 手で書くカスタマイズのファイル `.nibrc` は最初の frame の後に 1 回読んで設定の上に重ね、各行は `:` の行と同じ Ex の評価 1 本で検査する | 提案（2026-12-17・#2200）。段 1 #2326・段 2 #2373（起動の 1 回の読み・2026-12-18 の追補）と段 3（#2443 #2472）・段 4（行の書き直しと札 #2483）は実装 |
| [0207](0207-set-takes-every-vim-option-name-from-one-measured-table.md) | `:set` は Vim 9.1 から機械で読んだ 1 つの名前の表（`eng/vim-options.py`・生成物 `VimOptionTable.hpp`・CNF-010）で全部の名前を受け、扱いを active / fixed / inert / reserved / refused に分ける。効かない物は値を検査して受けて 1 行知らせ（鐘なし・マクロを止めない・`.nibrc` は警告）、本文の読み方か保存の形を変える物は理由つきで断り、表に無い名前は Vim の `E518: Unknown option: <引数>` | 提案（2026-12-17）・#2336 |
| [0208](0208-zen-hides-the-chrome-through-the-same-layout-functions-and-is-never-saved.md) | Zen は窓の閉じた状態 1 つ（`core::ZenMode`・application が持ち、設定にもセッションにも保存しない）。配置の純関数（`zen_body` `zen_pane_layouts` `zen_title_bar` `zen_status_bar`）が帯・ステータスバー・行番号・木・ミニマップを隠して本文を中央の 80 桁に置き、描画と当たりが同じ配置を引く。出るのは F1 の操作 `toggle_zen` か、待ちの無い Esc を 2 回（意図の入口で数える） | 提案（2026-12-17）・#2322 |
| [0209](0209-closing-tags-are-decided-by-one-pure-function-and-recorded-as-inserted-text.md) | 閉じタグの自動挿入は core の純関数 1 本 `closing_tag_for` で決め（Emmet と開きタグの読みと字句の場所を共用）、打った字の入口 1 本から呼び、Vim では鍵の列として engine に流して `.` と録画に入った字として載せる | 受理（2026-12-20・段 2 #2413・段 3 #2419）・#2128 |
| [0210](0210-overlapping-vim-keys-follow-one-answer-through-the-key-table.md) | Vim と Windows で重なる 9 つの鍵（Ctrl+X/V/A/Y/F/O/W・Tab・IME）は、設定の答え `vim_keys` を鍵の表の `vim_windows` の行で引いて決める。初めて Vim のモードに切り替えたときに Nib の中の面で 1 回だけ聞き、設定の面からいつでも変えられる | 提案（2026-12-25・#2476）・D162 / D170 |
| [0211](0211-typing-sounds-are-cued-by-the-application-and-played-after-the-frame.md) | タイプライターの音は型のある port `TypingSoundPort` の後ろの XAudio2 1 個が鳴らす。鳴らすかは core の純関数と application の入口が「使う人が打った鍵で本文か変換中の字が変わったか」で決め、窓が frame を出した後に頼む。種類は `features=` の名前で、オフの間は port を呼ばない | 提案（2026-12-26・段 S3 = 自作の音 18 本を exe に埋めた・既定オフ）・#2249 |
| [0212](0212-window-adjustment-is-planned-by-one-pure-function-and-applied-once-by-the-window.md) | 窓の調整のモードは、application が面の状態を持ち、core の純関数 1 本 `window_adjusted` が動かす先を決め、ui が窓の今の姿を読んで 1 回だけ当てる。入口は操作 `adjust_window`（Ctrl+Shift+W）、中のキーは core の表 1 つ（D211） | 提案・#2610 |
