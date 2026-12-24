#pragma once

#include <cstdint>

namespace nenenib::core
{
// 鍵と F1 の一覧が実行する操作の閉じた一覧（ADR 0078 の決定 1）。操作を足すのはここに 1 値で、
// 割り当ての表 operation_bindings と文字の表 operation_texts に行を足し、落ちた switch を直す
// （CPP-002）。文字の表はこの順に並べる。
enum class EditorOperation : std::uint8_t
{
    open_file,
    save,
    save_as,
    new_tab,
    close_tab,
    recent_tab,
    recent_tab_back,
    list_files,
    list_operations,
    toggle_bookmark,
    undo,
    redo,
    font_larger,
    font_smaller,
    font_reset,
    toggle_mode,
    split_vertical,
    split_horizontal,
    next_pane,
    close_pane,
    toggle_preview,
    // 貼り付けの 2 つ（ADR 0157 の決定 2・3）。
    paste_plain,
    paste_html,
    // エクスプローラーの 2 つ（ADR 0162 の決定 7）。
    toggle_explorer,
    choose_explorer_root,
    // F5 の日時の挿入（ADR 0175 の決定 3）。
    insert_date_time,
    // 保存の形を選ぶ 2 つ（ADR 0010 の追補 #1049 の決定 2 の (c)）。
    choose_encoding,
    choose_line_ending,
    // 通常モードの検索・置換・行へ移動（ADR 0174 の決定 1）。鍵は通常モードの行だけで、Vim では
    // 鍵の無い行（F1 の一覧から選ぶと `/` と `:` の入力行・決定 2）。
    find,
    find_next,
    find_previous,
    replace,
    go_to_line,
    // 全面の Markdown プレビュー（ADR 0155 の改訂 16）。鍵なしで F1 の一覧から。
    preview_full,
    // 印刷（ADR 0177 の決定 1）。鍵は無く、F1 の一覧と Vim の `:hardcopy` から。
    print,
    // エクスプローラーへの登録の 2 つ（ADR 0178 の決定 3）。
    register_shell,
    unregister_shell,
    // 表示言語を選ぶ（ADR 0123 の追補 2026-11-13 の決定 8・#1019）。鍵なしで F1 の一覧から。
    choose_language,
    // バージョン情報（施主決定 D90・#1677・ADR 0078 の追補）。鍵なしで F1 の一覧と Vim の
    // `:version` から。ステータスバーの 1 行の知らせだけで、ページを開かない。
    show_version,
    // プロジェクトの全文検索（ADR 0167 の決定 1）。Ctrl+Shift+F で両モード・F1 の一覧と Vim の
    // `:grep` から。Ctrl+P の面を出どころ `!` で開く。
    search_project,
    // 切り取り・コピー・貼り付け・削除・すべて選択（ADR 0078 の追補 #1051）。鍵の行は通常モードの
    // Ctrl+X / C / V・Delete・Ctrl+A で、鍵を受ける道は ui の今の分岐のまま（Vim の INSERT と
    // エクスプローラーの焦点の振る舞いを変えない・TabShortcut と同じ形）。表の鍵は一覧と本文の
    // 右クリックのメニューの表示に使う。
    cut,
    copy,
    paste,
    delete_selection,
    select_all,
    // 探して見る面のプレビュー欄の置き方を次へ（ADR 0189 の決定 3）。面が開いている間の
    // Ctrl+Shift+P（ui の入力行の鍵）・見出しの右端の印・F1 の一覧から。面が閉じているときの
    // Ctrl+Shift+P は面を開く行（list_files）が先に当たるので、表の行は鍵なし。
    cycle_finder_preview,
    // 補完の面を開く（ADR 0190 の決定 5）。鍵は通常モードの Ctrl+Space だけ（VS Code・Visual Studio
    // と 同じ・D82）。Vim の INSERT の Ctrl+Space（Ctrl-@）は譲るので、Vim には行を置かない（INSERT
    // の Ctrl-n / Ctrl-p は engine の鍵・ADR 0169）。
    complete,
    // 言語サーバーへの問いの 2 つ（ADR 0190 の決定 8）。「定義へ移動」は F12 で両モード（Vim の
    // NORMAL の `gd` と同じ問い）、「情報を表示」は鍵なしで F1 の一覧から（Vim の NORMAL の `K` と
    // 同じ問い）。言語サーバーが動いていない文書では 1 行知らせる。
    go_to_definition,
    show_information,
    // 設定の面を開く（ADR 0170 の決定 5・施主決定 D102・#1836）。Ctrl+, で両モード・F1 の一覧から。
    // 開いている間の Ctrl+, は面の鍵（閉じて保存する）。
    open_settings,
    // タブの右クリックのメニューの 5 つ（ADR 0078 の追補 #1790・施主決定 D98）。鍵は無く、F1 の
    // 一覧ではアクティブなタブに、メニューでは右クリックしたタブに効く。
    reveal_in_explorer,
    copy_path,
    copy_file_name,
    close_other_tabs,
    close_right_tabs,
    // 診断の 4 つ（#1939・ADR 0161 の決定 9 の追補）。次・前の診断へは F8 / Shift+F8 で両モード
    // （Vim の NORMAL の `]d` `[d` と同じ跳び）、診断を表示は鍵なしで F1 の一覧から（Vim の NORMAL
    // の `gl` と同じ札）、診断の一覧は鍵なしで Ctrl+P の一覧を診断の記号で開く。
    next_diagnostic,
    previous_diagnostic,
    show_diagnostic,
    list_diagnostics,
    // 2 枠の操作中の枠の大きさ（ADR 0148 の 2026-11-22 の追補の決定 4）。鍵は無く（Windows に標準の
    // 鍵が無い・D82）、両方のモードの F1 の一覧から。広げる・狭めるは分割の向きに 5 升。
    widen_pane,
    narrow_pane,
    even_panes,
    // 言語サーバーの記録（標準エラーと知らせ）を無題のタブに写して開く（ADR 0160 の 2026-11-22 の
    // 追補・LSP 段 S8・Ex の `:LspLog` と同じ）。鍵は無く、両方のモードの F1 の一覧に載る。
    open_language_server_log,
    // 参照の一覧（#1947・ADR 0191 の決定 4）。Shift+F12 で両モード（VS Code と同じ・Vim の NORMAL
    // の `grr` と同じ問い）。答えは Ctrl+P の一覧の記号 `&` で開く。
    list_references,
    // 記号の一覧（#1955・ADR 0191 の決定 5）。鍵なし（F1 の一覧から・Vim の NORMAL は
    // `gO`）。答えは Ctrl+P の一覧の記号 `%` で開く。
    list_symbols,
    // 引数の情報を表示（#1959・ADR 0191 の決定 6）。鍵なし（F1 の一覧から）。挿入中の `(` `,` では
    // 自動に頼む。
    show_signature_help,
    // 文書を整形・選択範囲を整形（#1993・ADR 0191 の決定 7）。鍵なし（F1 の一覧から・Shift+Alt+F は
    // ADR 0078 の Alt の守りに当たる）。選択が空なら選択範囲の整形はキャレットの行。
    format_document,
    format_selection,
    // 名前を変更（#2004・ADR 0194 の決定 7）。F2 で両モード（VS Code と同じ・Vim の NORMAL の `grn`
    // と同じ問い）。新しい名前は入力行で聞く。
    rename_symbol,
    // クイックフィックス（#2005・ADR 0194 の決定 8）。Ctrl+. で両モード（VS Code と同じ・Vim の
    // NORMAL の `gra` と同じ問い）。答えは Ctrl+P の一覧の記号 `=` に出る。
    quick_fix,
    // 今のフォルダ（設定の root）のブックマークを付け外しする（#1978 の段 R1・ADR 0198 の決定 3）。
    // 鍵なし（両方のモードの F1 の一覧から）。登録は Ctrl+P の `*` に出る。
    toggle_root_bookmark,
    // Emmet の省略記法を展開（#2138・ADR 0201 の決定 6）。段 1 は鍵なし（両方のモードの F1 の一覧
    // から・鍵は hide が決める）。
    expand_abbreviation,
    // 窓の位置と大きさを覚えるかを反転する（#2108・ADR 0199 の決定 10）。鍵なし（両方のモードの F1
    // の一覧から）。`:set restorewindow!` と同じ。
    toggle_restore_window,
    // ファイルから読み直す（#2166・ADR 0202 の決定 5・8）。鍵なし（両方のモードの F1 の一覧と Vim
    // の
    // `:e!` から）。未保存の変更があれば ui が「変更を捨てて読み直しますか」を聞く。
    reload_document,
    // エクスプローラーを読み直す（#2226 の段 1）。F5 は日時の挿入が両方のモードで持つので鍵なし
    // （両方のモードの F1 の一覧から・面に焦点があるときは面の R）。
    refresh_explorer,
    // エクスプローラーのファイル操作（#1014・ADR 0204 の決定 4）。鍵なし（両方のモードの F1 の
    // 一覧から・面に焦点があるときは面の鍵 Enter・a・A・r と F2・d と Delete）。行を開くは Enter と
    // 同じ（木のメニューの行を操作の値で持つため・設計席の裁定 2）。
    explorer_open,
    explorer_new_file,
    explorer_new_folder,
    explorer_rename,
    explorer_trash,
    // 行コメントの切り替え（#2150・ADR 0165 の追補 A4）。鍵は通常モードの Ctrl+/ だけで、Vim の行は
    // 置かない（NORMAL / VISUAL の Ctrl+/ は Vim の鍵のまま・Vim は `gc`）。
    toggle_comment,
    // 全画面表示の切り替え（#2234・ADR 0199 の 2026-12-10 の追補）。F11 で両方のモード。
    // 状態は ui の窓が持つ（最大化と同じく OS の窓の状態）。Esc では戻らない（Vim の Esc を
    // 奪わない）。
    toggle_fullscreen,
    // 字下げを空白にする・Tab にする（#2231・ADR 0196 の追補）。鍵なし（両方のモードの
    // F1 の一覧から）。選択があれば選択の掛かる行だけ、無ければ文書の全部の行頭の字下げ
    // を変える。
    indent_to_spaces,
    indent_to_tabs,
    // 自分で登録するスニペットのフォルダを開く・読み直す（#2264・ADR 0205 の決定 2・5）。鍵なし
    // （両方のモードの F1 の一覧から）。
    open_snippet_folder,
    reload_snippets,
    // 外の変更を確かめる（#2327・ADR 0202 の決定 8）。鍵なし（両方のモードの F1 の一覧と Vim の
    // `:checktime` から）。窓が前面に戻ったときと同じ確かめを裏で頼む。
    check_outside_changes,
    // すべて保存（#2202・施主決定 D160 の 4）。鍵なし（両方のモードの F1 の一覧とタブの右クリックの
    // メニューから・Vim の `:wa` と同じ 1 本）。名前のある未保存のタブを切り替えずに全部書く。
    save_all,
    // Zen の切り替え（#2322・ADR 0208）。鍵なし（両方のモードの F1 の一覧から）。状態は
    // application が持ち、保存しない。待ちの無い Esc を 2 回でも出る（決定 7）。
    toggle_zen,
    // カスタマイズを開く（#2443・ADR 0206・#2200 の段 3a・D174）。鍵なし（両方のモードの F1 の
    // 一覧から）。効いている方の `.nibrc` を開き、どちらも無ければ直下の名前の雛形のタブを開く
    // （ファイルは保存まで作らない）。
    open_customization,
    // Emmet で包む（#2473・#2321 の段 2d・ADR 0201 の 2026-12-25 の追補）。鍵なし（両方のモードの
    // F1 の一覧から）。選択の上で省略記法を入力行「包む省略記法: 」で聞き、Enter で包む。
    wrap_abbreviation
};
} // namespace nenenib::core
