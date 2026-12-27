#include "OperationChoiceProbe.hpp"
#include "CommandChoice.hpp"
#include "Milestone.hpp"
#include "OperationChoiceSample.hpp"
#include <array>
#include <vector>
namespace nenenib::tests::performance
{
namespace
{
constexpr std::array<OperationChoiceExpected, 3> expected_0{
    {{core::EditorOperation::save, 1U, "保存", 2U, "いまのファイルに上書きします", 14U, "Ctrl+S",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::save_all, 87U, "すべて保存", 5U,
      "名前のあるタブの未保存の変更を、タブを切り替えずに全部保存します（:wa と同じ）", 41U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::save_as, 2U, "名前を付けて保存", 8U, "別の名前のファイルに保存します",
      15U, "Ctrl+Shift+S", "", core::CommandChoiceKind::operate, std::nullopt}}};
constexpr std::array<OperationChoiceExpected, 0> expected_1{{

}};
constexpr std::array<OperationChoiceExpected, 91> expected_2{
    {{core::EditorOperation::open_file, 0U, "ファイルを開く", 7U,
      "保存してあるファイルを選んで開きます", 18U, "Ctrl+O", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::save, 1U, "保存", 2U, "いまのファイルに上書きします", 14U, "Ctrl+S",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::save_as, 2U, "名前を付けて保存", 8U, "別の名前のファイルに保存します",
      15U, "Ctrl+Shift+S", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::new_tab, 3U, "新しいタブ", 5U, "空の文書を新しいタブで開きます", 15U,
      "Ctrl+T", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_tab, 4U, "タブを閉じる", 6U, "いまのタブを閉じます", 10U,
      "Ctrl+W", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::recent_tab, 5U, "前に使ったタブへ", 8U, "最近使った順にタブを移ります",
      14U, "Ctrl+Tab", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::recent_tab_back, 6U, "前に使ったタブへ（逆向き）", 13U,
      "最近使った順を逆にたどります", 14U, "Ctrl+Shift+Tab", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::list_files, 7U, "ファイルとタブの一覧", 10U,
      "タブ・ブックマーク・履歴・同じフォルダから探します", 25U, "Ctrl+P", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_operations, 8U, "操作の一覧", 5U, "この一覧を開きます", 9U, "F1",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_bookmark, 9U, "ブックマークに付ける・外す", 13U,
      "いまのファイルをブックマークに付け外しします", 22U, "Ctrl+D", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::undo, 10U, "元に戻す", 4U, "直前の編集を取り消します", 12U, "Ctrl+Z",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::redo, 11U, "やり直す", 4U, "取り消した編集をもう一度行います", 16U,
      "Ctrl+Y", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::font_larger, 12U, "文字を大きく", 6U, "本文の文字を 1 段大きくします",
      16U, "Ctrl++", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::font_smaller, 13U, "文字を小さく", 6U, "本文の文字を 1 段小さくします",
      16U, "Ctrl+-", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::font_reset, 14U, "文字の大きさを戻す", 9U,
      "本文の文字を既定の大きさに戻します", 17U, "Ctrl+0", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::toggle_mode, 15U, "通常 / Vim を切り替える", 15U,
      "編集のしかたを通常と Vim で切り替えます", 22U, "Ctrl+Shift+Space", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::split_vertical, 16U, "左右に分ける", 6U,
      "本文を左右 2 つの枠に分けて同じ文書を出します", 24U, "Ctrl+\\", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::split_horizontal, 17U, "上下に分ける", 6U,
      "本文を上下 2 つの枠に分けて同じ文書を出します", 24U, "Ctrl+Shift+\\", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::next_pane, 18U, "隣の枠へ", 4U, "もう 1 つの枠へ移ります", 13U, "F6",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_pane, 19U, "枠を閉じる", 5U, "いまの枠を閉じて 1 つに戻します",
      17U, "Ctrl+Shift+F4", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_preview, 20U, "Markdown プレビュー", 14U,
      "Markdown のプレビューを右（下）の枠に出す・もう一度で全面・もう一度で閉じる", 42U,
      "Ctrl+Shift+M", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::paste_plain, 21U, "文字だけを貼り付け", 9U,
      "クリップボードの文字だけを貼ります（HTML を変換しない）", 30U, "Ctrl+Shift+V", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::paste_html, 22U, "HTML のまま貼り付け", 12U,
      "クリップボードの HTML をタグごと貼ります", 23U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::toggle_explorer, 23U, "エクスプローラーを出す・消す", 14U,
      "ルートからのフォルダの一覧を左側に出す・もう一度で消します", 29U, "Ctrl+Shift+E", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_explorer_root, 24U, "ルートのフォルダを選ぶ", 11U,
      "エクスプローラーのルートにするフォルダを選びます", 24U, "Ctrl+Shift+R", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::insert_date_time, 25U, "日時を挿入", 5U,
      "いまの時刻と日付をキャレットの位置に入れます（Vim は INSERT で）", 38U, "F5", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_encoding, 26U, "文字コードを選ぶ", 8U,
      "保存するときの文字コードを選びます（本文は変えません）", 27U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_line_ending, 27U, "改行を選ぶ", 5U,
      "保存するときの改行の形（LF / CRLF）を選びます（本文は変えません）", 37U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::find, 28U, "検索", 2U, "文字列を探して次の当たりへ移ります", 17U,
      "Ctrl+F", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::find_next, 29U, "次を検索", 4U,
      "最後に探した文字列の次の当たりへ移ります", 20U, "F3", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::find_previous, 30U, "前を検索", 4U,
      "最後に探した文字列の前の当たりへ移ります", 20U, "Shift+F3", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::replace, 31U, "置換", 2U, "探した文字列を別の文字列に置き換えます",
      19U, "Ctrl+H", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::go_to_line, 32U, "行へ移動", 4U,
      "行番号（行:桁）を入れてそこへ移ります", 19U, "Ctrl+G", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::preview_full, 33U, "Markdown プレビュー（全面）", 18U,
      "エディター全体に Markdown のプレビューを出す・Esc で戻る", 35U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::print, 34U, "印刷", 2U, "いまの文書をプリンタを選んで印刷します", 19U,
      "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::register_shell, 35U, "Windows の右クリックに登録する", 19U,
      "エクスプローラーの右クリックと「プログラムから開く」に NeNe Nib を載せます", 42U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::unregister_shell, 36U, "登録を外す", 5U,
      "Windows の右クリックと「プログラムから開く」から NeNe Nib を外します", 43U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_language, 37U, "表示言語を選ぶ", 7U,
      "画面の文字の言語を選びます", 13U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_version, 38U, "バージョン情報", 7U,
      "版と著作権と GitHub の場所を知らせます", 23U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::search_project, 39U, "プロジェクトを検索", 9U,
      "ルートの下のファイルから文字列を探します", 20U, "Ctrl+Shift+F", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::cut, 40U, "切り取り", 4U, "選んだ文字をクリップボードへ移します", 18U,
      "Ctrl+X", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::copy, 41U, "コピー", 3U, "選んだ文字をクリップボードへ写します", 18U,
      "Ctrl+C", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::paste, 42U, "貼り付け", 4U, "クリップボードの中身を貼ります", 15U,
      "Ctrl+V", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::delete_selection, 43U, "削除", 2U, "選んだ文字を消します", 10U,
      "Delete", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::select_all, 44U, "すべて選択", 5U, "文書の全体を選びます", 10U,
      "Ctrl+A", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::cycle_finder_preview, 45U, "プレビューの置き方を切り替える", 15U,
      "Ctrl+P の一覧のプレビューを右・下・なしの順に変えます（一覧を開いている間は Ctrl+Shift+P）",
      55U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::complete, 46U, "補完", 2U,
      "打っている語の候補を出します（上下で選び、Enter か Tab で確定）", 37U, "Ctrl+Space", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::go_to_definition, 47U, "定義へ移動", 5U,
      "キャレットの名前の定義へ移動します（言語サーバー）", 25U, "F12", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_information, 48U, "情報を表示", 5U,
      "キャレットの名前の情報を札で表示します（言語サーバー）", 27U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_settings, 49U, "設定", 2U, "設定を開きます（閉じると保存します）",
      18U, "Ctrl+,", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::reveal_in_explorer, 50U, "エクスプローラーで場所を開く", 14U,
      "このタブのファイルを選んだ状態でフォルダを開きます", 25U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::copy_path, 51U, "パスをコピー", 6U,
      "このタブのファイルの完全なパスをクリップボードに写します", 28U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::copy_file_name, 52U, "ファイル名をコピー", 9U,
      "このタブのファイル名をクリップボードに写します", 23U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_other_tabs, 53U, "ほかのタブを閉じる", 9U,
      "このタブを残して、ほかのタブを閉じます", 19U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::close_right_tabs, 54U, "右のタブを閉じる", 8U,
      "このタブより右のタブを閉じます", 15U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::next_diagnostic, 55U, "次の診断へ", 5U,
      "次の誤りや警告へ移動します（言語サーバーの診断）", 24U, "F8", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::previous_diagnostic, 56U, "前の診断へ", 5U,
      "前の誤りや警告へ移動します（言語サーバーの診断）", 24U, "Shift+F8", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_diagnostic, 57U, "診断を表示", 5U,
      "キャレットの位置の診断の文の全部を札で表示します", 24U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_diagnostics, 58U, "診断の一覧", 5U,
      "開いているタブの診断を Ctrl+P の一覧で見ます", 26U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::widen_pane, 59U, "枠を広げる", 5U,
      "いまの枠を広げ、もう 1 つの枠を狭めます", 21U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::narrow_pane, 60U, "枠を狭める", 5U,
      "いまの枠を狭め、もう 1 つの枠を広げます", 21U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::even_panes, 61U, "枠を等分に戻す", 7U,
      "2 つの枠を同じ大きさに戻します", 16U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::open_language_server_log, 62U, "言語サーバーの記録を開く", 12U,
      "言語サーバーの標準エラーと知らせの記録を無題のタブで開きます", 30U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_references, 63U, "参照の一覧", 5U,
      "キャレットの位置の名前を使っている所を言語サーバーに聞き、Ctrl+P の一覧で見ます", 43U,
      "Shift+F12", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_symbols, 64U, "記号の一覧", 5U,
      "今の文書の関数や型などの記号を言語サーバーに聞き、Ctrl+P の一覧で見ます", 39U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_signature_help, 65U, "引数の情報を表示", 8U,
      "キャレットの所の呼び出しの引数を言語サーバーに聞き、キャレットの行の上に出します", 40U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::format_document, 66U, "文書を整形", 5U,
      "今の文書の全体を言語サーバーに整形してもらいます（元に戻す 1 回で戻ります）", 39U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::format_selection, 67U, "選択範囲を整形", 7U,
      "選択範囲（選択が無ければキャレットの行）を言語サーバーに整形してもらいます", 37U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::rename_symbol, 68U, "名前を変更", 5U,
      "キャレットの所の名前を言語サーバーに変えてもらいます（ほかのファイルの使われ方も変わります"
      "）",
      46U, "F2", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::quick_fix, 69U, "クイックフィックス", 9U,
      "キャレットの所か選択の範囲の直し方とリファクタリングを言語サーバーに聞き、一覧から選んで当て"
      "ます",
      48U, "Ctrl+.", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_root_bookmark, 70U, "今のフォルダのブックマーク", 13U,
      "ルートのフォルダをブックマークに付け外しします（Ctrl+P の * で選ぶとルートが変わります）",
      49U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::expand_abbreviation, 71U, "Emmet の省略記法を展開", 14U,
      "キャレットの左の省略記法（ul>li*3 など）を HTML に展開します", 37U, "Ctrl+E", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_restore_window, 72U, "窓の位置と大きさを覚える", 12U,
      "前回閉じた位置と大きさで窓を開くかを切り替えます（:set restorewindow! と同じ）", 49U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::reload_document, 73U, "読み直す", 4U,
      "ファイルから読み直します（:e! と同じ・前の本文には戻せます）", 32U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::refresh_explorer, 74U, "エクスプローラーを読み直す", 13U,
      "エクスプローラーで開いているフォルダの中身を読み直します（エクスプローラーの R と同じ）",
      45U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_open, 75U, "エクスプローラーの行を開く", 13U,
      "左の木で選んだファイルを開きます（フォルダは開きます・木の Enter と同じ）", 40U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_new_file, 76U, "新しいファイル", 7U,
      "左の木で選んだ場所に空のファイルを作って開きます（木の a）", 30U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_new_folder, 77U, "新しいフォルダ", 7U,
      "左の木で選んだ場所にフォルダを作ります（木の A）", 25U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_rename, 78U, "ファイルの名前を変える", 11U,
      "左の木で選んだファイルかフォルダの名前を変えます（木の r・F2）", 33U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_trash, 79U, "ごみ箱へ送る", 6U,
      "左の木で選んだファイルかフォルダを、確かめてからごみ箱へ送ります（木の d・Delete）", 45U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_comment, 80U, "コメントの切り替え", 9U,
      "キャレットの行か選択した行をコメントにします（全部コメントなら外します）", 36U, "Ctrl+/", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_fullscreen, 81U, "全画面表示の切り替え", 10U,
      "窓をモニターの全部に広げるか、元の大きさに戻します", 25U, "F11", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::indent_to_spaces, 82U, "字下げを空白にする", 9U,
      "行頭の字下げの 1 段（Tab 1 つ）を字下げの幅の空白に変えます（選択があれば選択の行だけ）",
      48U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::indent_to_tabs, 83U, "字下げを Tab にする", 12U,
      "行頭の字下げの 1 段（字下げの幅の空白）を Tab 1 "
      "つに変え、余りは空白にします（選択があれば選択の行だけ）",
      57U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_snippet_folder, 84U, "スニペットのフォルダを開く", 13U,
      "自分で登録するスニペットのフォルダをエクスプローラーで開きます（無ければ作ります）", 41U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::reload_snippets, 85U, "スニペットを読み直す", 10U,
      "スニペットのフォルダのファイルを読み直します", 22U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::check_outside_changes, 86U, "外の変更を確かめる", 9U,
      "開いているファイルが外で書き換わっていないか確かめます（:checktime と同じ）", 43U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::save_all, 87U, "すべて保存", 5U,
      "名前のあるタブの未保存の変更を、タブを切り替えずに全部保存します（:wa と同じ）", 41U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_zen, 88U, "Zen モードの切り替え", 12U,
      "帯・ステータスバー・行番号・木・ミニマップを隠し、本文を中央の 80 桁にします（Esc を 2 "
      "回で戻ります）",
      56U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_customization, 89U, "カスタマイズを開く", 9U,
      "手で書く設定のファイル `.nibrc` を開きます（無ければ、保存したときにホームに作ります）", 48U,
      "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::wrap_abbreviation, 90U, "Emmet で包む", 9U,
      "選択した文字（無ければ今の行）を、入力した省略記法（ul>li* など）のタグで包みます", 44U, "",
      "", core::CommandChoiceKind::operate, std::nullopt}}};
constexpr std::array<OperationChoiceExpected, 89> expected_3{
    {{core::EditorOperation::open_file, 0U, "ファイルを開く", 7U,
      "保存してあるファイルを選んで開きます", 18U, "Ctrl+Shift+O", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::save, 1U, "保存", 2U, "いまのファイルに上書きします", 14U, "Ctrl+S",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::save_as, 2U, "名前を付けて保存", 8U, "別の名前のファイルに保存します",
      15U, "Ctrl+Shift+S", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::new_tab, 3U, "新しいタブ", 5U, "空の文書を新しいタブで開きます", 15U,
      "Ctrl+T", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_tab, 4U, "タブを閉じる", 6U, "いまのタブを閉じます", 10U,
      "Ctrl+F4", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::recent_tab, 5U, "前に使ったタブへ", 8U, "最近使った順にタブを移ります",
      14U, "Ctrl+Tab", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::recent_tab_back, 6U, "前に使ったタブへ（逆向き）", 13U,
      "最近使った順を逆にたどります", 14U, "Ctrl+Shift+Tab", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::list_files, 7U, "ファイルとタブの一覧", 10U,
      "タブ・ブックマーク・履歴・同じフォルダから探します", 25U, "Ctrl+P", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_operations, 8U, "操作の一覧", 5U, "この一覧を開きます", 9U, "F1",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_bookmark, 9U, "ブックマークに付ける・外す", 13U,
      "いまのファイルをブックマークに付け外しします", 22U, "Ctrl+Shift+D", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::undo, 10U, "元に戻す", 4U, "直前の編集を取り消します", 12U, "Ctrl+Z",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::redo, 11U, "やり直す", 4U, "取り消した編集をもう一度行います", 16U,
      "Ctrl+Shift+Z", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::font_larger, 12U, "文字を大きく", 6U, "本文の文字を 1 段大きくします",
      16U, "Ctrl++", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::font_smaller, 13U, "文字を小さく", 6U, "本文の文字を 1 段小さくします",
      16U, "Ctrl+-", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::font_reset, 14U, "文字の大きさを戻す", 9U,
      "本文の文字を既定の大きさに戻します", 17U, "Ctrl+0", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::toggle_mode, 15U, "通常 / Vim を切り替える", 15U,
      "編集のしかたを通常と Vim で切り替えます", 22U, "Ctrl+Shift+Space", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::split_vertical, 16U, "左右に分ける", 6U,
      "本文を左右 2 つの枠に分けて同じ文書を出します", 24U, "Ctrl+\\", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::split_horizontal, 17U, "上下に分ける", 6U,
      "本文を上下 2 つの枠に分けて同じ文書を出します", 24U, "Ctrl+Shift+\\", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::next_pane, 18U, "隣の枠へ", 4U, "もう 1 つの枠へ移ります", 13U, "F6",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_pane, 19U, "枠を閉じる", 5U, "いまの枠を閉じて 1 つに戻します",
      17U, "Ctrl+Shift+F4", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_preview, 20U, "Markdown プレビュー", 14U,
      "Markdown のプレビューを右（下）の枠に出す・もう一度で全面・もう一度で閉じる", 42U,
      "Ctrl+Shift+M", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::paste_plain, 21U, "文字だけを貼り付け", 9U,
      "クリップボードの文字だけを貼ります（HTML を変換しない）", 30U, "Ctrl+Shift+V", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::paste_html, 22U, "HTML のまま貼り付け", 12U,
      "クリップボードの HTML をタグごと貼ります", 23U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::toggle_explorer, 23U, "エクスプローラーを出す・消す", 14U,
      "ルートからのフォルダの一覧を左側に出す・もう一度で消します", 29U, "Ctrl+Shift+E", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_explorer_root, 24U, "ルートのフォルダを選ぶ", 11U,
      "エクスプローラーのルートにするフォルダを選びます", 24U, "Ctrl+Shift+R", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::insert_date_time, 25U, "日時を挿入", 5U,
      "いまの時刻と日付をキャレットの位置に入れます（Vim は INSERT で）", 38U, "F5", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_encoding, 26U, "文字コードを選ぶ", 8U,
      "保存するときの文字コードを選びます（本文は変えません）", 27U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_line_ending, 27U, "改行を選ぶ", 5U,
      "保存するときの改行の形（LF / CRLF）を選びます（本文は変えません）", 37U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::find, 28U, "検索", 2U, "文字列を探して次の当たりへ移ります", 17U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::find_next, 29U, "次を検索", 4U,
      "最後に探した文字列の次の当たりへ移ります", 20U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::find_previous, 30U, "前を検索", 4U,
      "最後に探した文字列の前の当たりへ移ります", 20U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::replace, 31U, "置換", 2U, "探した文字列を別の文字列に置き換えます",
      19U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::go_to_line, 32U, "行へ移動", 4U,
      "行番号（行:桁）を入れてそこへ移ります", 19U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::preview_full, 33U, "Markdown プレビュー（全面）", 18U,
      "エディター全体に Markdown のプレビューを出す・Esc で戻る", 35U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::print, 34U, "印刷", 2U, "いまの文書をプリンタを選んで印刷します", 19U,
      "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::register_shell, 35U, "Windows の右クリックに登録する", 19U,
      "エクスプローラーの右クリックと「プログラムから開く」に NeNe Nib を載せます", 42U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::unregister_shell, 36U, "登録を外す", 5U,
      "Windows の右クリックと「プログラムから開く」から NeNe Nib を外します", 43U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_language, 37U, "表示言語を選ぶ", 7U,
      "画面の文字の言語を選びます", 13U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_version, 38U, "バージョン情報", 7U,
      "版と著作権と GitHub の場所を知らせます", 23U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::search_project, 39U, "プロジェクトを検索", 9U,
      "ルートの下のファイルから文字列を探します", 20U, "Ctrl+Shift+F", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::cut, 40U, "切り取り", 4U, "選んだ文字をクリップボードへ移します", 18U,
      "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::copy, 41U, "コピー", 3U, "選んだ文字をクリップボードへ写します", 18U,
      "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::paste, 42U, "貼り付け", 4U, "クリップボードの中身を貼ります", 15U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::delete_selection, 43U, "削除", 2U, "選んだ文字を消します", 10U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::select_all, 44U, "すべて選択", 5U, "文書の全体を選びます", 10U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::cycle_finder_preview, 45U, "プレビューの置き方を切り替える", 15U,
      "Ctrl+P の一覧のプレビューを右・下・なしの順に変えます（一覧を開いている間は Ctrl+Shift+P）",
      55U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::go_to_definition, 47U, "定義へ移動", 5U,
      "キャレットの名前の定義へ移動します（言語サーバー）", 25U, "F12", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_information, 48U, "情報を表示", 5U,
      "キャレットの名前の情報を札で表示します（言語サーバー）", 27U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_settings, 49U, "設定", 2U, "設定を開きます（閉じると保存します）",
      18U, "Ctrl+,", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::reveal_in_explorer, 50U, "エクスプローラーで場所を開く", 14U,
      "このタブのファイルを選んだ状態でフォルダを開きます", 25U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::copy_path, 51U, "パスをコピー", 6U,
      "このタブのファイルの完全なパスをクリップボードに写します", 28U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::copy_file_name, 52U, "ファイル名をコピー", 9U,
      "このタブのファイル名をクリップボードに写します", 23U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_other_tabs, 53U, "ほかのタブを閉じる", 9U,
      "このタブを残して、ほかのタブを閉じます", 19U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::close_right_tabs, 54U, "右のタブを閉じる", 8U,
      "このタブより右のタブを閉じます", 15U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::next_diagnostic, 55U, "次の診断へ", 5U,
      "次の誤りや警告へ移動します（言語サーバーの診断）", 24U, "F8", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::previous_diagnostic, 56U, "前の診断へ", 5U,
      "前の誤りや警告へ移動します（言語サーバーの診断）", 24U, "Shift+F8", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_diagnostic, 57U, "診断を表示", 5U,
      "キャレットの位置の診断の文の全部を札で表示します", 24U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_diagnostics, 58U, "診断の一覧", 5U,
      "開いているタブの診断を Ctrl+P の一覧で見ます", 26U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::widen_pane, 59U, "枠を広げる", 5U,
      "いまの枠を広げ、もう 1 つの枠を狭めます", 21U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::narrow_pane, 60U, "枠を狭める", 5U,
      "いまの枠を狭め、もう 1 つの枠を広げます", 21U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::even_panes, 61U, "枠を等分に戻す", 7U,
      "2 つの枠を同じ大きさに戻します", 16U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::open_language_server_log, 62U, "言語サーバーの記録を開く", 12U,
      "言語サーバーの標準エラーと知らせの記録を無題のタブで開きます", 30U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_references, 63U, "参照の一覧", 5U,
      "キャレットの位置の名前を使っている所を言語サーバーに聞き、Ctrl+P の一覧で見ます", 43U,
      "Shift+F12", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_symbols, 64U, "記号の一覧", 5U,
      "今の文書の関数や型などの記号を言語サーバーに聞き、Ctrl+P の一覧で見ます", 39U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_signature_help, 65U, "引数の情報を表示", 8U,
      "キャレットの所の呼び出しの引数を言語サーバーに聞き、キャレットの行の上に出します", 40U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::format_document, 66U, "文書を整形", 5U,
      "今の文書の全体を言語サーバーに整形してもらいます（元に戻す 1 回で戻ります）", 39U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::format_selection, 67U, "選択範囲を整形", 7U,
      "選択範囲（選択が無ければキャレットの行）を言語サーバーに整形してもらいます", 37U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::rename_symbol, 68U, "名前を変更", 5U,
      "キャレットの所の名前を言語サーバーに変えてもらいます（ほかのファイルの使われ方も変わります"
      "）",
      46U, "F2", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::quick_fix, 69U, "クイックフィックス", 9U,
      "キャレットの所か選択の範囲の直し方とリファクタリングを言語サーバーに聞き、一覧から選んで当て"
      "ます",
      48U, "Ctrl+.", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_root_bookmark, 70U, "今のフォルダのブックマーク", 13U,
      "ルートのフォルダをブックマークに付け外しします（Ctrl+P の * で選ぶとルートが変わります）",
      49U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::expand_abbreviation, 71U, "Emmet の省略記法を展開", 14U,
      "キャレットの左の省略記法（ul>li*3 など）を HTML に展開します", 37U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_restore_window, 72U, "窓の位置と大きさを覚える", 12U,
      "前回閉じた位置と大きさで窓を開くかを切り替えます（:set restorewindow! と同じ）", 49U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::reload_document, 73U, "読み直す", 4U,
      "ファイルから読み直します（:e! と同じ・前の本文には戻せます）", 32U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::refresh_explorer, 74U, "エクスプローラーを読み直す", 13U,
      "エクスプローラーで開いているフォルダの中身を読み直します（エクスプローラーの R と同じ）",
      45U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_open, 75U, "エクスプローラーの行を開く", 13U,
      "左の木で選んだファイルを開きます（フォルダは開きます・木の Enter と同じ）", 40U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_new_file, 76U, "新しいファイル", 7U,
      "左の木で選んだ場所に空のファイルを作って開きます（木の a）", 30U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_new_folder, 77U, "新しいフォルダ", 7U,
      "左の木で選んだ場所にフォルダを作ります（木の A）", 25U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_rename, 78U, "ファイルの名前を変える", 11U,
      "左の木で選んだファイルかフォルダの名前を変えます（木の r・F2）", 33U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_trash, 79U, "ごみ箱へ送る", 6U,
      "左の木で選んだファイルかフォルダを、確かめてからごみ箱へ送ります（木の d・Delete）", 45U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_fullscreen, 81U, "全画面表示の切り替え", 10U,
      "窓をモニターの全部に広げるか、元の大きさに戻します", 25U, "F11", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::indent_to_spaces, 82U, "字下げを空白にする", 9U,
      "行頭の字下げの 1 段（Tab 1 つ）を字下げの幅の空白に変えます（選択があれば選択の行だけ）",
      48U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::indent_to_tabs, 83U, "字下げを Tab にする", 12U,
      "行頭の字下げの 1 段（字下げの幅の空白）を Tab 1 "
      "つに変え、余りは空白にします（選択があれば選択の行だけ）",
      57U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_snippet_folder, 84U, "スニペットのフォルダを開く", 13U,
      "自分で登録するスニペットのフォルダをエクスプローラーで開きます（無ければ作ります）", 41U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::reload_snippets, 85U, "スニペットを読み直す", 10U,
      "スニペットのフォルダのファイルを読み直します", 22U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::check_outside_changes, 86U, "外の変更を確かめる", 9U,
      "開いているファイルが外で書き換わっていないか確かめます（:checktime と同じ）", 43U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::save_all, 87U, "すべて保存", 5U,
      "名前のあるタブの未保存の変更を、タブを切り替えずに全部保存します（:wa と同じ）", 41U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_zen, 88U, "Zen モードの切り替え", 12U,
      "帯・ステータスバー・行番号・木・ミニマップを隠し、本文を中央の 80 桁にします（Esc を 2 "
      "回で戻ります）",
      56U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_customization, 89U, "カスタマイズを開く", 9U,
      "手で書く設定のファイル `.nibrc` を開きます（無ければ、保存したときにホームに作ります）", 48U,
      "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::wrap_abbreviation, 90U, "Emmet で包む", 9U,
      "選択した文字（無ければ今の行）を、入力した省略記法（ul>li* など）のタグで包みます", 44U, "",
      "", core::CommandChoiceKind::operate, std::nullopt}}};
constexpr std::array<OperationChoiceExpected, 91> expected_4{
    {{core::EditorOperation::paste_html, 22U, "HTML のまま貼り付け", 12U,
      "クリップボードの HTML をタグごと貼ります", 23U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::choose_encoding, 26U, "文字コードを選ぶ", 8U,
      "保存するときの文字コードを選びます（本文は変えません）", 27U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_line_ending, 27U, "改行を選ぶ", 5U,
      "保存するときの改行の形（LF / CRLF）を選びます（本文は変えません）", 37U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::preview_full, 33U, "Markdown プレビュー（全面）", 18U,
      "エディター全体に Markdown のプレビューを出す・Esc で戻る", 35U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::print, 34U, "印刷", 2U, "いまの文書をプリンタを選んで印刷します", 19U,
      "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::register_shell, 35U, "Windows の右クリックに登録する", 19U,
      "エクスプローラーの右クリックと「プログラムから開く」に NeNe Nib を載せます", 42U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::unregister_shell, 36U, "登録を外す", 5U,
      "Windows の右クリックと「プログラムから開く」から NeNe Nib を外します", 43U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_language, 37U, "表示言語を選ぶ", 7U,
      "画面の文字の言語を選びます", 13U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_version, 38U, "バージョン情報", 7U,
      "版と著作権と GitHub の場所を知らせます", 23U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::cycle_finder_preview, 45U, "プレビューの置き方を切り替える", 15U,
      "Ctrl+P の一覧のプレビューを右・下・なしの順に変えます（一覧を開いている間は Ctrl+Shift+P）",
      55U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_information, 48U, "情報を表示", 5U,
      "キャレットの名前の情報を札で表示します（言語サーバー）", 27U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::reveal_in_explorer, 50U, "エクスプローラーで場所を開く", 14U,
      "このタブのファイルを選んだ状態でフォルダを開きます", 25U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::copy_path, 51U, "パスをコピー", 6U,
      "このタブのファイルの完全なパスをクリップボードに写します", 28U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::copy_file_name, 52U, "ファイル名をコピー", 9U,
      "このタブのファイル名をクリップボードに写します", 23U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_other_tabs, 53U, "ほかのタブを閉じる", 9U,
      "このタブを残して、ほかのタブを閉じます", 19U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::close_right_tabs, 54U, "右のタブを閉じる", 8U,
      "このタブより右のタブを閉じます", 15U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::show_diagnostic, 57U, "診断を表示", 5U,
      "キャレットの位置の診断の文の全部を札で表示します", 24U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_diagnostics, 58U, "診断の一覧", 5U,
      "開いているタブの診断を Ctrl+P の一覧で見ます", 26U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::widen_pane, 59U, "枠を広げる", 5U,
      "いまの枠を広げ、もう 1 つの枠を狭めます", 21U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::narrow_pane, 60U, "枠を狭める", 5U,
      "いまの枠を狭め、もう 1 つの枠を広げます", 21U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::even_panes, 61U, "枠を等分に戻す", 7U,
      "2 つの枠を同じ大きさに戻します", 16U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::open_language_server_log, 62U, "言語サーバーの記録を開く", 12U,
      "言語サーバーの標準エラーと知らせの記録を無題のタブで開きます", 30U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_symbols, 64U, "記号の一覧", 5U,
      "今の文書の関数や型などの記号を言語サーバーに聞き、Ctrl+P の一覧で見ます", 39U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::show_signature_help, 65U, "引数の情報を表示", 8U,
      "キャレットの所の呼び出しの引数を言語サーバーに聞き、キャレットの行の上に出します", 40U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::format_document, 66U, "文書を整形", 5U,
      "今の文書の全体を言語サーバーに整形してもらいます（元に戻す 1 回で戻ります）", 39U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::format_selection, 67U, "選択範囲を整形", 7U,
      "選択範囲（選択が無ければキャレットの行）を言語サーバーに整形してもらいます", 37U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_root_bookmark, 70U, "今のフォルダのブックマーク", 13U,
      "ルートのフォルダをブックマークに付け外しします（Ctrl+P の * で選ぶとルートが変わります）",
      49U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_restore_window, 72U, "窓の位置と大きさを覚える", 12U,
      "前回閉じた位置と大きさで窓を開くかを切り替えます（:set restorewindow! と同じ）", 49U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::reload_document, 73U, "読み直す", 4U,
      "ファイルから読み直します（:e! と同じ・前の本文には戻せます）", 32U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::refresh_explorer, 74U, "エクスプローラーを読み直す", 13U,
      "エクスプローラーで開いているフォルダの中身を読み直します（エクスプローラーの R と同じ）",
      45U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_open, 75U, "エクスプローラーの行を開く", 13U,
      "左の木で選んだファイルを開きます（フォルダは開きます・木の Enter と同じ）", 40U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_new_file, 76U, "新しいファイル", 7U,
      "左の木で選んだ場所に空のファイルを作って開きます（木の a）", 30U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_new_folder, 77U, "新しいフォルダ", 7U,
      "左の木で選んだ場所にフォルダを作ります（木の A）", 25U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_rename, 78U, "ファイルの名前を変える", 11U,
      "左の木で選んだファイルかフォルダの名前を変えます（木の r・F2）", 33U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::explorer_trash, 79U, "ごみ箱へ送る", 6U,
      "左の木で選んだファイルかフォルダを、確かめてからごみ箱へ送ります（木の d・Delete）", 45U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::indent_to_spaces, 82U, "字下げを空白にする", 9U,
      "行頭の字下げの 1 段（Tab 1 つ）を字下げの幅の空白に変えます（選択があれば選択の行だけ）",
      48U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::indent_to_tabs, 83U, "字下げを Tab にする", 12U,
      "行頭の字下げの 1 段（字下げの幅の空白）を Tab 1 "
      "つに変え、余りは空白にします（選択があれば選択の行だけ）",
      57U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_snippet_folder, 84U, "スニペットのフォルダを開く", 13U,
      "自分で登録するスニペットのフォルダをエクスプローラーで開きます（無ければ作ります）", 41U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::reload_snippets, 85U, "スニペットを読み直す", 10U,
      "スニペットのフォルダのファイルを読み直します", 22U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::check_outside_changes, 86U, "外の変更を確かめる", 9U,
      "開いているファイルが外で書き換わっていないか確かめます（:checktime と同じ）", 43U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::save_all, 87U, "すべて保存", 5U,
      "名前のあるタブの未保存の変更を、タブを切り替えずに全部保存します（:wa と同じ）", 41U, "", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_zen, 88U, "Zen モードの切り替え", 12U,
      "帯・ステータスバー・行番号・木・ミニマップを隠し、本文を中央の 80 桁にします（Esc を 2 "
      "回で戻ります）",
      56U, "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_customization, 89U, "カスタマイズを開く", 9U,
      "手で書く設定のファイル `.nibrc` を開きます（無ければ、保存したときにホームに作ります）", 48U,
      "", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::wrap_abbreviation, 90U, "Emmet で包む", 9U,
      "選択した文字（無ければ今の行）を、入力した省略記法（ul>li* など）のタグで包みます", 44U, "",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_operations, 8U, "操作の一覧", 5U, "この一覧を開きます", 9U, "F1",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::next_pane, 18U, "隣の枠へ", 4U, "もう 1 つの枠へ移ります", 13U, "F6",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::insert_date_time, 25U, "日時を挿入", 5U,
      "いまの時刻と日付をキャレットの位置に入れます（Vim は INSERT で）", 38U, "F5", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::find_next, 29U, "次を検索", 4U,
      "最後に探した文字列の次の当たりへ移ります", 20U, "F3", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::next_diagnostic, 55U, "次の診断へ", 5U,
      "次の誤りや警告へ移動します（言語サーバーの診断）", 24U, "F8", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::rename_symbol, 68U, "名前を変更", 5U,
      "キャレットの所の名前を言語サーバーに変えてもらいます（ほかのファイルの使われ方も変わります"
      "）",
      46U, "F2", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::go_to_definition, 47U, "定義へ移動", 5U,
      "キャレットの名前の定義へ移動します（言語サーバー）", 25U, "F12", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_fullscreen, 81U, "全画面表示の切り替え", 10U,
      "窓をモニターの全部に広げるか、元の大きさに戻します", 25U, "F11", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_file, 0U, "ファイルを開く", 7U,
      "保存してあるファイルを選んで開きます", 18U, "Ctrl+O", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::save, 1U, "保存", 2U, "いまのファイルに上書きします", 14U, "Ctrl+S",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::new_tab, 3U, "新しいタブ", 5U, "空の文書を新しいタブで開きます", 15U,
      "Ctrl+T", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_tab, 4U, "タブを閉じる", 6U, "いまのタブを閉じます", 10U,
      "Ctrl+W", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_files, 7U, "ファイルとタブの一覧", 10U,
      "タブ・ブックマーク・履歴・同じフォルダから探します", 25U, "Ctrl+P", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_bookmark, 9U, "ブックマークに付ける・外す", 13U,
      "いまのファイルをブックマークに付け外しします", 22U, "Ctrl+D", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::undo, 10U, "元に戻す", 4U, "直前の編集を取り消します", 12U, "Ctrl+Z",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::redo, 11U, "やり直す", 4U, "取り消した編集をもう一度行います", 16U,
      "Ctrl+Y", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::font_larger, 12U, "文字を大きく", 6U, "本文の文字を 1 段大きくします",
      16U, "Ctrl++", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::font_smaller, 13U, "文字を小さく", 6U, "本文の文字を 1 段小さくします",
      16U, "Ctrl+-", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::font_reset, 14U, "文字の大きさを戻す", 9U,
      "本文の文字を既定の大きさに戻します", 17U, "Ctrl+0", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::split_vertical, 16U, "左右に分ける", 6U,
      "本文を左右 2 つの枠に分けて同じ文書を出します", 24U, "Ctrl+\\", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::find, 28U, "検索", 2U, "文字列を探して次の当たりへ移ります", 17U,
      "Ctrl+F", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::replace, 31U, "置換", 2U, "探した文字列を別の文字列に置き換えます",
      19U, "Ctrl+H", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::go_to_line, 32U, "行へ移動", 4U,
      "行番号（行:桁）を入れてそこへ移ります", 19U, "Ctrl+G", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::cut, 40U, "切り取り", 4U, "選んだ文字をクリップボードへ移します", 18U,
      "Ctrl+X", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::copy, 41U, "コピー", 3U, "選んだ文字をクリップボードへ写します", 18U,
      "Ctrl+C", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::paste, 42U, "貼り付け", 4U, "クリップボードの中身を貼ります", 15U,
      "Ctrl+V", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::delete_selection, 43U, "削除", 2U, "選んだ文字を消します", 10U,
      "Delete", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::select_all, 44U, "すべて選択", 5U, "文書の全体を選びます", 10U,
      "Ctrl+A", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::complete, 46U, "補完", 2U,
      "打っている語の候補を出します（上下で選び、Enter か Tab で確定）", 37U, "Ctrl+Space", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_settings, 49U, "設定", 2U, "設定を開きます（閉じると保存します）",
      18U, "Ctrl+,", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::quick_fix, 69U, "クイックフィックス", 9U,
      "キャレットの所か選択の範囲の直し方とリファクタリングを言語サーバーに聞き、一覧から選んで当て"
      "ます",
      48U, "Ctrl+.", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::expand_abbreviation, 71U, "Emmet の省略記法を展開", 14U,
      "キャレットの左の省略記法（ul>li*3 など）を HTML に展開します", 37U, "Ctrl+E", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_comment, 80U, "コメントの切り替え", 9U,
      "キャレットの行か選択した行をコメントにします（全部コメントなら外します）", 36U, "Ctrl+/", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::recent_tab, 5U, "前に使ったタブへ", 8U, "最近使った順にタブを移ります",
      14U, "Ctrl+Tab", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::find_previous, 30U, "前を検索", 4U,
      "最後に探した文字列の前の当たりへ移ります", 20U, "Shift+F3", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::previous_diagnostic, 56U, "前の診断へ", 5U,
      "前の誤りや警告へ移動します（言語サーバーの診断）", 24U, "Shift+F8", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_references, 63U, "参照の一覧", 5U,
      "キャレットの位置の名前を使っている所を言語サーバーに聞き、Ctrl+P の一覧で見ます", 43U,
      "Shift+F12", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::save_as, 2U, "名前を付けて保存", 8U, "別の名前のファイルに保存します",
      15U, "Ctrl+Shift+S", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::split_horizontal, 17U, "上下に分ける", 6U,
      "本文を上下 2 つの枠に分けて同じ文書を出します", 24U, "Ctrl+Shift+\\", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_preview, 20U, "Markdown プレビュー", 14U,
      "Markdown のプレビューを右（下）の枠に出す・もう一度で全面・もう一度で閉じる", 42U,
      "Ctrl+Shift+M", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::paste_plain, 21U, "文字だけを貼り付け", 9U,
      "クリップボードの文字だけを貼ります（HTML を変換しない）", 30U, "Ctrl+Shift+V", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_explorer, 23U, "エクスプローラーを出す・消す", 14U,
      "ルートからのフォルダの一覧を左側に出す・もう一度で消します", 29U, "Ctrl+Shift+E", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_explorer_root, 24U, "ルートのフォルダを選ぶ", 11U,
      "エクスプローラーのルートにするフォルダを選びます", 24U, "Ctrl+Shift+R", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::search_project, 39U, "プロジェクトを検索", 9U,
      "ルートの下のファイルから文字列を探します", 20U, "Ctrl+Shift+F", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_pane, 19U, "枠を閉じる", 5U, "いまの枠を閉じて 1 つに戻します",
      17U, "Ctrl+Shift+F4", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::recent_tab_back, 6U, "前に使ったタブへ（逆向き）", 13U,
      "最近使った順を逆にたどります", 14U, "Ctrl+Shift+Tab", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::toggle_mode, 15U, "通常 / Vim を切り替える", 15U,
      "編集のしかたを通常と Vim で切り替えます", 22U, "Ctrl+Shift+Space", "",
      core::CommandChoiceKind::operate, std::nullopt}}};
constexpr std::array<OperationChoiceExpected, 14> expected_5{
    {{core::EditorOperation::save, 1U, "保存", 2U, "いまのファイルに上書きします", 14U, "Ctrl+S",
      "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::open_file, 0U, "ファイルを開く", 7U,
      "保存してあるファイルを選んで開きます", 18U, "Ctrl+Shift+O", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::save_as, 2U, "名前を付けて保存", 8U, "別の名前のファイルに保存します",
      15U, "Ctrl+Shift+S", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_bookmark, 9U, "ブックマークに付ける・外す", 13U,
      "いまのファイルをブックマークに付け外しします", 22U, "Ctrl+Shift+D", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::redo, 11U, "やり直す", 4U, "取り消した編集をもう一度行います", 16U,
      "Ctrl+Shift+Z", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::split_horizontal, 17U, "上下に分ける", 6U,
      "本文を上下 2 つの枠に分けて同じ文書を出します", 24U, "Ctrl+Shift+\\", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_preview, 20U, "Markdown プレビュー", 14U,
      "Markdown のプレビューを右（下）の枠に出す・もう一度で全面・もう一度で閉じる", 42U,
      "Ctrl+Shift+M", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::paste_plain, 21U, "文字だけを貼り付け", 9U,
      "クリップボードの文字だけを貼ります（HTML を変換しない）", 30U, "Ctrl+Shift+V", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::toggle_explorer, 23U, "エクスプローラーを出す・消す", 14U,
      "ルートからのフォルダの一覧を左側に出す・もう一度で消します", 29U, "Ctrl+Shift+E", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::choose_explorer_root, 24U, "ルートのフォルダを選ぶ", 11U,
      "エクスプローラーのルートにするフォルダを選びます", 24U, "Ctrl+Shift+R", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::search_project, 39U, "プロジェクトを検索", 9U,
      "ルートの下のファイルから文字列を探します", 20U, "Ctrl+Shift+F", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_pane, 19U, "枠を閉じる", 5U, "いまの枠を閉じて 1 つに戻します",
      17U, "Ctrl+Shift+F4", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::recent_tab_back, 6U, "前に使ったタブへ（逆向き）", 13U,
      "最近使った順を逆にたどります", 14U, "Ctrl+Shift+Tab", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::toggle_mode, 15U, "通常 / Vim を切り替える", 15U,
      "編集のしかたを通常と Vim で切り替えます", 22U, "Ctrl+Shift+Space", "",
      core::CommandChoiceKind::operate, std::nullopt}}};
constexpr std::array<OperationChoiceExpected, 7> expected_6{
    {{core::EditorOperation::close_tab, 4U, "タブを閉じる", 6U, "いまのタブを閉じます", 10U,
      "Ctrl+W", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_right_tabs, 54U, "右のタブを閉じる", 8U,
      "このタブより右のタブを閉じます", 15U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::new_tab, 3U, "新しいタブ", 5U, "空の文書を新しいタブで開きます", 15U,
      "Ctrl+T", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_other_tabs, 53U, "ほかのタブを閉じる", 9U,
      "このタブを残して、ほかのタブを閉じます", 19U, "", "", core::CommandChoiceKind::operate,
      std::nullopt},
     {core::EditorOperation::recent_tab, 5U, "前に使ったタブへ", 8U, "最近使った順にタブを移ります",
      14U, "Ctrl+Tab", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::list_files, 7U, "ファイルとタブの一覧", 10U,
      "タブ・ブックマーク・履歴・同じフォルダから探します", 25U, "Ctrl+P", "",
      core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::recent_tab_back, 6U, "前に使ったタブへ（逆向き）", 13U,
      "最近使った順を逆にたどります", 14U, "Ctrl+Shift+Tab", "", core::CommandChoiceKind::operate,
      std::nullopt}}};
constexpr std::array<OperationChoiceExpected, 2> expected_7{
    {{core::EditorOperation::close_tab, 4U, "タブを閉じる", 6U, "いまのタブを閉じます", 10U,
      "Ctrl+F4", "", core::CommandChoiceKind::operate, std::nullopt},
     {core::EditorOperation::close_pane, 19U, "枠を閉じる", 5U, "いまの枠を閉じて 1 つに戻します",
      17U, "Ctrl+Shift+F4", "", core::CommandChoiceKind::operate, std::nullopt}}};
constexpr std::array<OperationChoiceExpected, 0> expected_8{{

}};
constexpr std::array<OperationChoiceExpected, 0> expected_9{{

}};
constexpr std::array<OperationChoiceSample, 10> samples{
    {{"ほぞん", core::EditMode::ordinary, 1024U, 457728U, expected_0,
      "operation-choice-v1\nreading-"
      "ordinary\nordinary\nほぞん\n1024\n55b30a1557204a36ed235a4349521f2742ab0a887bf0f6765a358f0f68"
      "820d98\n"},
     {"qqq", core::EditMode::ordinary, 1024U, 1024U, expected_1,
      "operation-choice-v1\nmiss-"
      "ordinary\nordinary\nqqq\n1024\n55b30a1557204a36ed235a4349521f2742ab0a887bf0f6765a358f0f68820"
      "d98\n"},
     {"", core::EditMode::ordinary, 256U, 4302336U, expected_2,
      "operation-choice-v1\nall-"
      "ordinary\nordinary\n\n256\n55b30a1557204a36ed235a4349521f2742ab0a887bf0f6765a358f0f68820d98"
      "\n"},
     {"", core::EditMode::vim, 256U, 4173056U, expected_3,
      "operation-choice-v1\nall-"
      "vim\nvim\n\n256\n55b30a1557204a36ed235a4349521f2742ab0a887bf0f6765a358f0f68820d98\n"},
     {" ", core::EditMode::ordinary, 256U, 4302336U, expected_4,
      "operation-choice-v1\nspace-ordinary\nordinary\n "
      "\n256\n55b30a1557204a36ed235a4349521f2742ab0a887bf0f6765a358f0f68820d98\n"},
     {"cTrL+s", core::EditMode::vim, 1024U, 2120704U, expected_5,
      "operation-choice-v1\nkey-vim\nvim\ncTrL+"
      "s\n1024\n55b30a1557204a36ed235a4349521f2742ab0a887bf0f6765a358f0f68820d98\n"},
     {"タブ", core::EditMode::ordinary, 1024U, 891904U, expected_6,
      "operation-choice-v1\nname-"
      "ordinary\nordinary\nタブ\n1024\n55b30a1557204a36ed235a4349521f2742ab0a887bf0f6765a358f0f6882"
      "0d98\n"},
     {"CTRL+F4", core::EditMode::vim, 1024U, 198656U, expected_7,
      "operation-choice-v1\nclose-key-vim\nvim\nCTRL+"
      "F4\n1024\n55b30a1557204a36ed235a4349521f2742ab0a887bf0f6765a358f0f68820d98\n"},
     {"上書き", core::EditMode::ordinary, 1024U, 1024U, expected_8,
      "operation-choice-v1\ndescription-"
      "miss\nordinary\n上書き\n1024\n55b30a1557204a36ed235a4349521f2742ab0a887bf0f6765a358f0f68820d"
      "98\n"},
     {"ヘルプ", core::EditMode::ordinary, 1024U, 1024U, expected_9,
      "operation-choice-v1\nshort-name-"
      "miss\nordinary\nヘルプ\n1024\n55b30a1557204a36ed235a4349521f2742ab0a887bf0f6765a358f0f68820d"
      "98\n"}}};

[[nodiscard]] bool display_equal(const core::CommandChoice &choice,
                                 const OperationChoiceExpected &expected)
{
    if (!choice.detail.has_value())
    {
        return false;
    }
    const auto &detail = choice.detail.value();
    return choice.label.text() == expected.label &&
           choice.label.code_point_count() == expected.label_code_points &&
           detail.text() == expected.detail &&
           detail.code_point_count() == expected.detail_code_points;
}
[[nodiscard]] bool choice_equal(const core::CommandChoice &choice,
                                const OperationChoiceExpected &expected)
{
    if (!choice.operation.has_value())
    {
        return false;
    }
    const auto operation = choice.operation.value();
    return operation == expected.operation &&
           static_cast<std::size_t>(operation) == expected.operation_ordinal &&
           choice.command == expected.command && choice.kind == expected.kind &&
           choice.origin == expected.origin && choice.key == expected.key &&
           display_equal(choice, expected);
}
[[nodiscard]] bool result_equal(std::span<const core::CommandChoice> result,
                                const OperationChoiceSample &sample)
{
    if (result.size() != sample.expected.size())
    {
        return false;
    }
    for (std::size_t index = 0; index < result.size(); ++index)
    {
        if (!choice_equal(result[index], sample.expected[index]))
        {
            return false;
        }
    }
    return true;
}
[[nodiscard]] std::vector<std::string_view> held_views(std::span<const core::CommandChoice> choices)
{
    std::vector<std::string_view> views;
    for (const auto &choice : choices)
    {
        if (!choice.detail.has_value())
        {
            return {};
        }
        views.emplace_back(choice.label.text());
        views.emplace_back(choice.detail.value().text());
        views.emplace_back(choice.key);
    }
    return views;
}
[[nodiscard]] bool views_equal(std::span<const std::string_view> views,
                               const OperationChoiceSample &sample)
{
    if (views.size() != sample.expected.size() * 3U)
    {
        return false;
    }
    for (std::size_t index = 0; index < sample.expected.size(); ++index)
    {
        const auto &expected = sample.expected[index];
        const auto offset = index * 3U;
        if (views[offset] != expected.label || views[offset + 1U] != expected.detail ||
            views[offset + 2U] != expected.key)
        {
            return false;
        }
    }
    return true;
}
[[nodiscard]] std::uint64_t choice_checksum(const core::CommandChoice &choice)
{
    std::uint64_t result =
        choice.label.text().size() + choice.label.code_point_count() + choice.key.size();
    if (choice.detail.has_value())
    {
        const auto &detail = choice.detail.value();
        result += detail.text().size() + detail.code_point_count();
    }
    if (choice.operation.has_value())
    {
        result += static_cast<std::uint64_t>(choice.operation.value()) + 1U;
    }
    return result;
}
[[nodiscard]] std::uint64_t result_checksum(std::span<const core::CommandChoice> choices)
{
    std::uint64_t result = 1U + choices.size();
    for (const auto &choice : choices)
    {
        result += choice_checksum(choice);
    }
    return result;
}
[[nodiscard]] std::vector<core::CommandChoice> detached_choices(const OperationChoiceSample &sample)
{
    const std::string query(sample.query);
    return core::operation_choices(query, sample.mode, nenenib::core::DisplayLanguage::japanese);
}
[[nodiscard]] std::expected<std::uint64_t, ProbeFailure>
pure_probe(const OperationChoiceSample &sample, application::TimingPort &timing)
{
    const std::string query(sample.query);
    const auto mode = sample.mode;
    const auto held =
        core::operation_choices(query, mode, nenenib::core::DisplayLanguage::japanese);
    const auto views = held_views(held);
    const auto detached = detached_choices(sample);
    const auto detached_views = held_views(detached);
    if (!result_equal(held, sample) || !views_equal(views, sample) ||
        !result_equal(detached, sample) || !views_equal(detached_views, sample))
    {
        return std::unexpected(ProbeFailure::wrong_result);
    }
    std::uint64_t checksum = 0;
    timing.mark(core::Milestone::probe_started);
    for (std::size_t index = 0; index < sample.rounds; ++index)
    {
        const auto choices =
            core::operation_choices(query, mode, nenenib::core::DisplayLanguage::japanese);
        checksum += result_checksum(choices);
    }
    timing.mark(core::Milestone::probe_finished);
    if (checksum != sample.checksum || query != sample.query || mode != sample.mode ||
        !result_equal(
            core::operation_choices(query, mode, nenenib::core::DisplayLanguage::japanese),
            sample) ||
        !result_equal(held, sample) || !views_equal(views, sample) ||
        !result_equal(detached, sample) || !views_equal(detached_views, sample))
    {
        return std::unexpected(ProbeFailure::wrong_result);
    }
    return checksum;
}
} // namespace
std::string operation_choice_input(OperationChoiceWorkload workload)
{
    return std::string(samples.at(static_cast<std::size_t>(workload)).metadata);
}
std::expected<std::uint64_t, ProbeFailure> probed_operation_choice(OperationChoiceWorkload workload,
                                                                   const std::string &input,
                                                                   application::TimingPort &timing)
{
    const auto &sample = samples.at(static_cast<std::size_t>(workload));
    if (input != sample.metadata)
    {
        return std::unexpected(ProbeFailure::wrong_result);
    }
    return pure_probe(sample, timing);
}
} // namespace nenenib::tests::performance
