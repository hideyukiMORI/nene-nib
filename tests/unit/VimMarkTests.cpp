// scope `--vim-marks` の単体テスト（ADR 0042 決定 2・ADR 0152）。`%` とマークの oracle の fixture
// と、 oracle に流せない失敗（E20 E19 は -es の Vim がエラーで終わる）・CRLF・タブ・純関数の契約。
#include "Appearance.hpp"
#include "Document.hpp"
#include "DocumentState.hpp"
#include "DocumentView.hpp"
#include "Edit.hpp"
#include "EditHistory.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorState.hpp"
#include "FilePath.hpp"
#include "LineNumber.hpp"
#include "NewTab.hpp"
#include "Offset.hpp"
#include "OpenDocument.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "ScriptedFiles.hpp"
#include "Selection.hpp"
#include "TabTitle.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "VimBlockEdit.hpp"
#include "VimJumpList.hpp"
#include "VimJumpLists.hpp"
#include "VimJumpMove.hpp"
#include "VimLastVisual.hpp"
#include "VimMarkEdits.hpp"
#include "VimMarkPosition.hpp"
#include "VimMarks.hpp"
#include "VimMatchingPair.hpp"
#include "VimMode.hpp"
#include "VimRegisterKind.hpp"
#include "VimRepeatFailure.hpp"
#include "VimTestSupport.hpp"

#include "VimFixtureTable.hpp"

#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
using nenenib::application::EditorState;
using nenenib::core::Appearance;
using nenenib::core::Edit;
using nenenib::core::EditMode;
using nenenib::core::LineNumber;
using nenenib::core::Offset;
using nenenib::core::TextBuffer;
using nenenib::core::VimMarkPosition;
using nenenib::core::VimMarks;
using nenenib::core::VimRepeatFailure;

[[nodiscard]] TextBuffer text_of(std::string_view text)
{
    return buffer_of(text);
}

[[nodiscard]] VimMarks marked(VimMarkPosition position)
{
    VimMarks marks;
    marks.named.at(0) = position;
    return marks;
}

[[nodiscard]] std::optional<VimMarkPosition> adjusted_a(VimMarkPosition position,
                                                        std::string_view before, const Edit &edit)
{
    return nenenib::core::marks_adjusted(marked(position), text_of(std::string(before)), edit)
        .named.at(0);
}

// 編集で行がずれたマーク（決定 6）。
void verify_marks_adjusted()
{
    // dd（行の先頭から改行まで）は消えた行のマークを消し、下を上げる。
    const Edit middle{Offset{2}, "b\n", "", Offset{2}};
    expect(!adjusted_a({LineNumber{2}, 0}, "a\nb\nc", middle).has_value(),
           "dd removes the mark on the deleted line");
    expect(adjusted_a({LineNumber{3}, 0}, "a\nb\nc", middle) == VimMarkPosition{LineNumber{2}, 0},
           "dd lifts the mark below");
    expect(adjusted_a({LineNumber{1}, 0}, "a\nb\nc", middle) == VimMarkPosition{LineNumber{1}, 0},
           "dd keeps the mark above");
    // 最終行の dd は行の内容の終わりから本文の末尾まで。
    const Edit last{Offset{3}, "\nc", "", Offset{4}};
    expect(!adjusted_a({LineNumber{3}, 0}, "a\nb\nc", last).has_value() &&
               adjusted_a({LineNumber{2}, 0}, "a\nb\nc", last) == VimMarkPosition{LineNumber{2}, 0},
           "deleting the last line removes only its mark");
    // P と O は行の先頭へ改行で終わる本文を入れ、その行から下を押し下げる。i<CR> は分けた行を残す。
    const Edit above{Offset{2}, "", "x\n", Offset{2}};
    expect(adjusted_a({LineNumber{2}, 1}, "a\nbc", above) == VimMarkPosition{LineNumber{3}, 1},
           "a line put above pushes the mark down");
    const Edit split{Offset{3}, "", "\n", Offset{3}};
    expect(adjusted_a({LineNumber{2}, 1}, "a\nbc", split) == VimMarkPosition{LineNumber{2}, 1},
           "splitting a line keeps the mark on it with its column");
    // J は行を丸ごと書き直しても、改行と字下げだけの削除として自然な位置へつなぐ。
    const Edit join{Offset{0}, "ab\n  cd", "ab cd", Offset{0}};
    expect(adjusted_a({LineNumber{2}, 3}, "ab\n  cd", join) == VimMarkPosition{LineNumber{1}, 4},
           "J moves the mark of the joined line to its joined place");
    // 文字単位の行またぎの削除は Vim の op_delete と同じに桁へ残りの長さを足す（oracle の実測）。
    const Edit charwise{Offset{2}, "c\nd", "", Offset{2}};
    expect(adjusted_a({LineNumber{2}, 3}, "abc\ndefgh", charwise) ==
               VimMarkPosition{LineNumber{1}, 5},
           "a charwise delete adds the kept length to the column");
    // 同じ行の中の編集は桁を動かさない。
    const Edit within{Offset{0}, "a", "", Offset{0}};
    expect(adjusted_a({LineNumber{1}, 2}, "abc", within) == VimMarkPosition{LineNumber{1}, 2},
           "an edit inside the line keeps the column");
    // CRLF の dd も行を消す。
    const Edit crlf{Offset{3}, "b\r\n", "", Offset{3}};
    expect(!adjusted_a({LineNumber{2}, 0}, "a\r\nb\r\nc", crlf).has_value() &&
               adjusted_a({LineNumber{3}, 0}, "a\r\nb\r\nc", crlf) ==
                   VimMarkPosition{LineNumber{2}, 0},
           "dd in a CRLF text removes and lifts by lines");
}

// 最後の変更の位置と、直前の位置の確かめ（決定 5・7）。
void verify_mark_values()
{
    const auto before = text_of("a\nb\nc");
    expect(nenenib::core::vim_last_change_of(before, Edit{Offset{3}, "\nc", "", Offset{4}}) ==
               VimMarkPosition{LineNumber{3}, 0},
           "deleting the last line leaves '. below the text (E19)");
    expect(nenenib::core::vim_last_change_of(before, Edit{Offset{1}, "", "\nx", Offset{0}}) ==
               VimMarkPosition{LineNumber{2}, 0},
           "o leaves '. on the opened line");
    expect(!nenenib::core::vim_mark_offset(before, {LineNumber{4}, 0}).has_value(),
           "a mark below the text has no place");
    VimMarks jumped = nenenib::core::vim_marks_jumped(marked({LineNumber{1}, 0}),
                                                      VimMarkPosition{LineNumber{2}, 0});
    jumped = nenenib::core::vim_marks_jumped(jumped, VimMarkPosition{LineNumber{3}, 0});
    const VimMarks unmoved =
        nenenib::core::vim_marks_checked(jumped, VimMarkPosition{LineNumber{3}, 0});
    expect(unmoved.previous_context == VimMarkPosition{LineNumber{2}, 0} &&
               !unmoved.prior_context.has_value(),
           "a jump that did not move puts the previous context back");
    expect(nenenib::core::vim_mark_named(VimMarks{}, U'a').error() == VimRepeatFailure::not_found,
           "an unset mark is not found (E20)");
    // `'^` は INSERT を抜けた位置を読み、まだ抜けていなければ E20（#1448・oracle は E20 で
    // :normal を止めるので fixture にできない）。`m^` は Vim の setmark_pos と同じく断る。
    expect(nenenib::core::vim_mark_named(VimMarks{}, U'^').error() == VimRepeatFailure::not_found,
           "'^ before any insert is not found (E20)");
    VimMarks inserted;
    inserted.last_insert = VimMarkPosition{LineNumber{2}, 1};
    expect(nenenib::core::vim_mark_named(inserted, U'^').value() ==
               VimMarkPosition{LineNumber{2}, 1},
           "'^ reads the last insert position that gi also reads");
    expect(nenenib::core::vim_mark_set(VimMarks{}, U'^', {LineNumber{1}, 0}).error() ==
               VimRepeatFailure::refused,
           "m^ is refused");
    expect(nenenib::core::vim_mark_set(VimMarks{}, U'.', {LineNumber{1}, 0}).error() ==
               VimRepeatFailure::refused,
           "m. is refused");
    expect(nenenib::core::vim_mark_set(VimMarks{}, U'A', {LineNumber{1}, 0}).value() == VimMarks{},
           "an uppercase mark is accepted and not kept yet");
}

// `%` は CRLF の改行を越えて探す（oracle は CRLF を流せない）。
void verify_matching_pair_crlf()
{
    const auto text = text_of("a (b\r\nc) d");
    expect(nenenib::core::vim_matching_pair(text, Offset{0}) == Offset{7},
           "% crosses a CRLF line break");
    expect(nenenib::core::vim_matching_pair(text, Offset{7}) == Offset{2},
           "% walks back across a CRLF line break");
}

// oracle に流せない失敗（-es の Vim はエラーで終わる）。:normal! と同じに後ろの鍵を流さない。
void verify_mark_failures()
{
    const auto body_after = [](std::string text, std::string_view keys)
    {
        Editing editing;
        open_vim_document(editing, std::move(text));
        vim_normal(editing.controller(), keys);
        return whole_vim_body(editing.controller());
    };
    expect(body_after("abc\ndef", "'bx") == "abc\ndef", "an unset mark fails (E20)");
    expect(body_after("a\nb\nc\nd", "jjmadd'ax") == "a\nb\nd",
           "a mark on a deleted line is gone (E20)");
    expect(body_after("a\nb\nc\nd", "Gddgg'.x") == "a\nb\nc",
           "'. after deleting the last line is below the text (E19)");
    expect(body_after("abc\ndef", "'.x") == "abc\ndef", "'. fails before any change");
    expect(body_after("abc\ndef", "m.x") == "abc\ndef", "m. is refused");
    expect(body_after("a\r\nb\r\nc\r\nd", "jjmaggdd'ax") == "b\n\nd", "a CRLF dd lifts the mark");
    expect(body_after("a (b\r\nc) d", "d%") == " d", "d% crosses a CRLF line break");
    // undo は消えたマークを戻さない（Vim は戻す・ADR 0152 の限界）。今の挙動を固定する（#790 R4）。
    expect(body_after("a\nb\nc", "jmaddu'ax") == "a\nb\nc",
           "a mark removed by dd stays removed after u (Vim restores it)");
}

// オペレータの後ろで失敗した移動は本文もレジスタも変えずにオペレータを打ち消す（#790 R3）。
void verify_operator_cancels()
{
    const auto cancelled = [](std::string text, std::string_view keys)
    {
        Editing editing;
        open_vim_document(editing, std::move(text));
        vim_replay(editing.controller(), keys);
        const bool untouched = editing.controller().vim_state().unnamed_register.value().kind ==
                               nenenib::core::VimRegisterKind::uninitialized;
        return std::pair{whole_vim_body(editing.controller()), untouched};
    };
    // 打った鍵の意味で流すので、打ち消された後の x は普通の x として効く。
    expect(cancelled("a b c", "d%x") == std::pair{std::string{" b c"}, false},
           "d% without a bracket cancels the operator");
    const auto unmatched = cancelled("a (b c", "d%");
    expect(unmatched.first == "a (b c" && unmatched.second,
           "d% without a match changes neither the text nor the register");
    const auto unset = cancelled("abc\ndef", "d'a");
    expect(unset.first == "abc\ndef" && unset.second,
           "d'a with an unset mark changes neither the text nor the register (E20)");
    expect(cancelled("abc\ndef", "d'ax").first == "bc\ndef",
           "the key after a cancelled d'a is a plain key");
}

// 編集の形から操作を当てる近似で Vim と違う例の今の値（ADR 0152 の限界・#790 R2・Q2）。直す席が
// 変えたことに気づけるように固定する。Vim の値は括弧の中。
void verify_mark_approximations()
{
    const auto body_after = [](std::string text, std::string_view keys)
    {
        Editing editing;
        open_vim_document(editing, std::move(text));
        vim_normal(editing.controller(), keys);
        return whole_vim_body(editing.controller());
    };
    expect(body_after("a\n\nc", "jmao<Esc>'aix<Esc>") == "a\n\nx\nc",
           "o on an empty line pushes its mark down (Vim keeps it: a/x//c)");
    expect(body_after("abc", "lmadd`aix<Esc>") == "x",
           "dd of the only line keeps its mark (Vim removes it: E20)");
    expect(body_after("a\nbb\ncc\nd", "jjlmagg3J`aix<Esc>") == "a xbb cc\nd",
           "3J reads as a charwise delete (Vim: a bb cxc/d)");
    expect(body_after("abc\ndef", "Glmaggv G$d`aix<Esc>").empty(),
           "a charwise delete of the whole text removes the marks (Vim keeps them: x)");
}

// `gv` と `gi` の CRLF（ADR 0018 / ADR 0152 の追補・#1039）。oracle は CRLF を流せないので、LF の
// fixture `gv-gi-` と同じ鍵が CRLF の文書でも同じ本文になることを固定する。回数の繰り返しが行を
// 足しても `'^` は入れた本文の後ろ、文字単位の削除でつながった前の選択の端は最初の行へつながる。
void verify_reselect_and_last_insert_crlf()
{
    const auto body_after = [](std::string text, std::string_view keys)
    {
        Editing editing;
        open_vim_document(editing, std::move(text));
        vim_normal(editing.controller(), keys);
        return whole_vim_body(editing.controller());
    };
    expect(body_after("abcd\r\nefgh", "l3ia<CR>b<Esc>gggiZ<Esc>") == "aa\nba\nba\nbZbcd\nefgh",
           "gi after a repeated insert with line breaks in a CRLF text");
    expect(body_after("abcdef\r\nghijkl\r\nmnop", "lvjld0gvd") == "a\nmnop",
           "gv after a charwise delete across a CRLF line break");
    expect(body_after("abcd\r\nefgh\r\nijkl", "jvl<Esc>ggddgvd") == "gh\nijkl",
           "gv after dd above the selection in a CRLF text");
}

// 矩形の行ごとの置き換え（ADR 0152 の追補 #1361）。改行を含まない行の置き換えはマークを動かさず、
// 本文の終わりに足した行（矩形の貼付）は上のマークを動かさない。CRLF の文書でも fixture
// `gv-after-block-` と同じ本文になる。
void verify_marks_block_adjusted()
{
    const auto before = text_of("ab\ncd\nef");
    VimMarks marks = marked({LineNumber{3}, 1});
    marks.last_visual = nenenib::core::VimLastVisual{
        nenenib::core::VimMode::visual_block, {LineNumber{1}, 0}, {LineNumber{3}, 0}, std::nullopt};
    const std::vector<nenenib::core::VimBlockEdit> shifted{{{Offset{0}, Offset{0}}, "\t"},
                                                           {{Offset{3}, Offset{3}}, "\t"},
                                                           {{Offset{6}, Offset{6}}, "\t"}};
    expect(nenenib::core::marks_block_adjusted(marks, before, shifted) == marks,
           "a block shift keeps the marks and the previous selection");
    const std::vector<nenenib::core::VimBlockEdit> appended{{{Offset{7}, Offset{7}}, "x"},
                                                            {{Offset{8}, Offset{8}}, "\n y"}};
    expect(nenenib::core::marks_block_adjusted(marks, before, appended) == marks,
           "a block put that adds a line at the end keeps the marks above");
    const auto body_after = [](std::string text, std::string_view keys)
    {
        Editing editing;
        open_vim_document(editing, std::move(text));
        vim_normal(editing.controller(), keys);
        return whole_vim_body(editing.controller());
    };
    expect(body_after("ab\r\ncd\r\nef", "gg<C-v>jjl>gvd") == "b\nd\nf",
           "gv after a block shift in a CRLF text");
    expect(body_after("abc\r\ncde\r\nefg", "ggl<C-v>jjCXY<Esc>gvd") == "a\nc\ne",
           "gv after a block C in a CRLF text keeps the line end");
}

// `gi` だけが記録を `i` に書き換え、`g` の後のほかの命令の記録は変えない（#1039 のレビュー R1-2）。
// `gJ` の後の `.` は `gJ`（字下げを残す）として繰り返し、`J` にも `i` にもならない。
void verify_g_records_kept()
{
    Editing editing;
    open_vim_document(editing, "a\n  b\nc\n  d");
    vim_normal(editing.controller(), "gJj.");
    expect(whole_vim_body(editing.controller()) == "a  b\nc  d",
           "the record of gJ keeps its g and . repeats gJ");
}

// 開いた時点の前の位置は 1 行目の桁 0（ADR 0152 の追補・#962）。本物の Vim 9.1（非 Ex）は開いた
// 直後の `''` を 1 行目へ跳ばす（`getpos("''")` は [0, 1, 1, 0]）。oracle の -es は最終行で開くので
// fixture にしない。新しいタブで開いた文書も同じ値で始まる。
void verify_marks_from_opening()
{
    const auto after = [](bool new_tab, std::string_view keys)
    {
        Editing editing;
        nenenib::application::EditorController &controller = editing.controller();
        open_vim_document(editing, "x\ny\nz");
        if (new_tab)
        {
            applied(controller, nenenib::application::NewTab{});
        }
        editing.files().hold_at("C:\\work\\other.txt", Bytes{"  abc\ndef\nghi"});
        applied(controller, nenenib::application::OpenDocument{
                                nenenib::core::FilePath::parse("C:\\work\\other.txt").value()});
        vim_normal(controller, keys);
        return std::pair{controller.frame(), whole_vim_body(controller)};
    };
    for (const bool new_tab : {false, true})
    {
        expect(caret_at(after(new_tab, "jj''").first, 1, 3),
               "'' with no jump goes to the first non-blank of line 1");
        expect(caret_at(after(new_tab, "jj``").first, 1, 1),
               "`` with no jump goes to line 1 column 1");
        expect(caret_at(after(new_tab, "''").first, 1, 3),
               "'' right after opening stays on line 1");
        expect(caret_at(after(new_tab, "jj''''").first, 3, 1),
               "the next '' goes back to where it was");
        expect(caret_at(after(new_tab, "''``").first, 1, 1),
               "`` after '' on line 1 goes back to column 1");
        expect(after(new_tab, "jj''x").second == "  bc\ndef\nghi",
               "the keys after '' are not dropped");
    }
}

// 引数なしの起動の無題と新しいタブの列（ADR 0152 の追補 #1124）。Vim 9.1 の `vim` だけの起動は
// 無題の 1 行目を 1 項持ち、`ia<CR>b<CR>c<CR>d<Esc>3G<C-o><C-o>` は (1,1) に着く。`:tabnew` の
// バッファは自分の項を持たず、2 つ目の `<C-o>` はこの文書の中では行き先が無い（(4,1) のまま）。
void verify_untitled_jump_entry()
{
    const auto after = [](bool new_tab)
    {
        Editing editing;
        nenenib::application::EditorController &controller = editing.controller();
        applied(controller, nenenib::application::VisibleLines{10});
        if (new_tab)
        {
            applied(controller, nenenib::application::NewTab{});
        }
        applied(controller, nenenib::application::SelectEditMode{EditMode::vim});
        vim_normal(controller, "ia<CR>b<CR>c<CR>d<Esc>3G<C-o><C-o>");
        return controller.frame();
    };
    expect(caret_at(after(false), 1, 1),
           "the untitled document of a start goes back to line 1 by the second <C-o>");
    expect(caret_at(after(true), 4, 1),
           "a new tab holds no jump entry of its own before the first jump");
}

// 変更の列の失敗と、undo の単位をまたぐ列（ADR 0152 の追補 #1037）。oracle は鍵を 1 本の
// `:normal!` に流すので undo の単位が 1 つしか無く（変更の列は 1 件）、E662 E663 E664 E19 は -es の
// Vim がエラーで終わる。値は Vim 9.1 で単位ごとに `:normal!` を分けて `let &ul = &ul` で区切った
// 測定（#1037 の PR に表）。
void verify_change_list()
{
    const auto body_after = [](std::string text, std::string_view keys)
    {
        Editing editing;
        open_vim_document(editing, std::move(text));
        vim_normal(editing.controller(), keys);
        return whole_vim_body(editing.controller());
    };
    const std::string lines = "abc\ndef\nghi\njkl";
    expect(body_after("abc\ndef", "jg;x") == "abc\ndef", "g; with no change fails (E664)");
    expect(body_after(lines, "jjxggg;g;x") == "abc\ndef\nhi\njkl",
           "g; at the oldest change fails (E662)");
    expect(body_after(lines, "jjxggg;g,x") == "abc\ndef\nhi\njkl",
           "g, at the newest change fails (E663)");
    expect(body_after("abc\ndef\nghi", "Gddggg;x") == "abc\ndef",
           "g; to a change below the text fails (E19)");
    expect(body_after(lines, "xjxjxg;g;g;x") == "c\nef\nhi\njkl",
           "three changes in three undo units are three positions");
    expect(body_after(lines, "xjxjxg;g;g;g;x") == "bc\nef\nhi\njkl",
           "the fourth g; is past the oldest");
    expect(body_after(lines, "xjxjxg;g;g;g,x") == "bc\nf\nhi\njkl", "g, walks back newer");
    expect(body_after(lines, "xjxjxg;g;g,g,x") == "bc\nef\nhi\njkl", "g, past the newest fails");
    expect(body_after(lines, "xjxjx2g;x") == "bc\nf\nhi\njkl", "2g; skips one change");
    expect(body_after(lines, "xjxjx5g;x") == "c\nef\nhi\njkl", "5g; stops at the oldest");
    expect(body_after("abcdef\nx", "xllxg;g;x") == "bcef\nx",
           "a near change on the same line moves the last position");
    const std::string as(200, 'a');
    expect(body_after(as + "\nx", "x80lxg;g;x") == std::string(197, 'a') + "\nx",
           "a change 80 columns away is a new position");
    expect(body_after(as + "\nx", "x79lxg;g;x") == std::string(198, 'a') + "\nx",
           "a change 79 columns away is the same position");
    expect(body_after(lines, "jjxggOnew<Esc>Gg;g;x") == "new\nabc\ndef\ni\njkl",
           "an inserted line pushes the older position down");
    expect(body_after(lines, "jjxggddGg;g;x") == "def\ni\njkl",
           "a deleted line lifts the older position");
    expect(body_after(lines, "jjxddGg;g;x") == "abc\ndef\njkl",
           "a position on a deleted line stays and merges with the next change");
    expect(body_after("abc\ndef\nghi", "xGxxuuug;g;x") == "abc\ndef\nhi",
           "u after a unit that added nothing adds a position");
    expect(body_after("abc\ndef\nghi", "xGxuug;g;x") == "bc\ndef\nghi",
           "u after a unit that added a position only moves the last one");
    // 再生（`@a`）の全体は 1 単位で、変更の列に足すのは最初の 1 回だけ（Vim の測定: [1,0] [4,0]）。
    // 録画は打った鍵で（:normal! の鍵は録らない・ADR 0182 の決定 4）、残りは :normal! で流す。
    const auto recorded_after = [](std::string text, std::string_view keys)
    {
        Editing editing;
        open_vim_document(editing, std::move(text));
        vim_replay(editing.controller(), "qaxjq");
        vim_normal(editing.controller(), keys);
        return whole_vim_body(editing.controller());
    };
    const std::string five = "abc\ndef\nghi\njkl\nmno";
    expect(recorded_after(five, "3@ag;g;x") == "c\nef\nhi\nkl\nmno",
           "3@a adds one position and moves it to the last line it changed");
    expect(recorded_after(five, "3@ag;g;g;x") == "bc\nef\nhi\nkl\nmno",
           "the third g; after 3@a is past the oldest");
    // 20 桁の回数は SIZE_MAX で止まり、足しても回り込まない（#1072 R2-1）。
    expect(body_after("a\nb\nc\nd\ne", "Ggg3G<C-o><C-o>99999999999999999999<Tab>x") ==
               "a\nb\nc\nd\ne",
           "a huge count of <Tab> fails");
}

// 列の上限 100（Vim の JUMPLISTSIZE）と巨大な回数（#1072 R2-1・R5-1）。純関数の契約。
void verify_jump_list_limits()
{
    using nenenib::core::vim_jump_list_limit;
    const auto at_line = [](std::size_t line) { return VimMarkPosition{LineNumber{line}, 0}; };
    VimMarks marks{};
    for (std::size_t line = 1; line <= vim_jump_list_limit + 1; ++line)
    {
        marks.jumps = nenenib::core::vim_jump_appended(marks.jumps, at_line(line));
    }
    expect(marks.jumps.count == vim_jump_list_limit && marks.jumps.index == vim_jump_list_limit &&
               marks.jumps.entries.at(0).line.value == 2,
           "the 101st jump drops the oldest");
    const auto past = nenenib::core::vim_jump_moved(marks, at_line(200), true, 100);
    expect(!past.target.has_value() && past.marks.jumps.count == vim_jump_list_limit &&
               past.marks.jumps.entries.at(0).line.value == 3,
           "100 Ctrl-o on a full list pushes the caret, drops the oldest and fails");
    const auto oldest = nenenib::core::vim_jump_moved(marks, at_line(200), true, 99);
    expect(oldest.target.has_value() && oldest.target.value().line.value == 3,
           "99 Ctrl-o on a full list reaches the second of the old entries");
    VimMarks changes{};
    for (std::size_t line = 1; line <= vim_jump_list_limit + 1; ++line)
    {
        changes = nenenib::core::vim_change_recorded(changes, at_line(line), true);
    }
    expect(changes.changes.count == vim_jump_list_limit &&
               changes.changes.index == vim_jump_list_limit &&
               changes.changes.entries.at(0).line.value == 2 &&
               changes.changes.entries.at(vim_jump_list_limit - 1).line.value == 101,
           "the 101st change drops the oldest");
    VimMarks five{};
    for (std::size_t line = 1; line <= 5; ++line)
    {
        five.jumps = nenenib::core::vim_jump_appended(five.jumps, at_line(line));
        five = nenenib::core::vim_change_recorded(five, at_line(line), true);
    }
    five.jumps.index = 2;
    five.changes.index = 2;
    constexpr std::size_t huge = std::numeric_limits<std::size_t>::max();
    expect(!nenenib::core::vim_jump_moved(five, at_line(9), false, huge).target.has_value(),
           "Ctrl-i with a huge count fails");
    const auto newest = nenenib::core::vim_change_moved(five, false, huge);
    expect(newest.target.has_value() && newest.marks.changes.index == 4,
           "g, with a huge count stops at the newest");
}

// マークは文書の値で、タブを切り替えると文書に付いていく（決定 2）。まだ読んでいない文書と
// 新しいタブは開いた時点の値（前の位置だけ 1 行目・#962）。
void verify_marks_follow_documents()
{
    const VimMarks set = marked({LineNumber{1}, 0});
    const auto state = EditorState::create(Appearance::dark, EditMode::vim).with_vim_marks(set);
    const auto added = state.with_new_tab();
    expect(VimMarks{}.previous_context == VimMarkPosition{LineNumber{1}, 0},
           "the opening marks put the previous context on line 1 column 0");
    expect(added.vim_marks() == VimMarks{}, "a new tab starts with the opening marks");
    // 引数なしで起動した Vim の無題は 1 行目の 1 項を持ち、`:tabnew`
    // のバッファは持たない（#1124）。
    const auto started = EditorState::create(Appearance::dark, EditMode::vim);
    expect(started.vim_marks() == nenenib::core::vim_marks_opened({LineNumber{1}, 0}) &&
               started.vim_marks().jumps.count == 1 &&
               started.with_new_tab().vim_marks() == VimMarks{},
           "the untitled document of a start holds line 1 in the jump list and a new tab none");
    const auto back = added.with_switched(0);
    expect(back.vim_marks() == set, "switching back brings the document's marks");
    const auto reopened = state.with_opened(text_of("x"), state.document());
    expect(reopened.vim_marks() == nenenib::core::vim_marks_opened({LineNumber{1}, 0}) &&
               reopened.vim_marks().jumps.count == 1 &&
               reopened.vim_marks().jumps.entries.at(0) == VimMarkPosition{LineNumber{1}, 0},
           "an opened document starts with the opened place in the jump list (#1116)");
    const nenenib::application::Document document{std::nullopt, nenenib::core::TextEncoding::utf8,
                                                  std::size_t{0}};
    const nenenib::application::DocumentState bundle{
        text_of("y"),
        nenenib::core::collapsed_at(Offset{0}),
        nenenib::core::EditHistory::empty(),
        document,
        LineNumber{1},
        std::nullopt,
        std::nullopt,
        nenenib::application::DocumentView{
            nenenib::core::tab_title_for(std::nullopt, nenenib::core::SaveState::saved,
                                         nenenib::core::DisplayLanguage::japanese),
            std::nullopt, document.encoding, nenenib::core::SaveState::saved, std::nullopt}};
    const auto appended = state.with_appended({bundle}).with_switched(1);
    expect(appended.vim_marks() == VimMarks{} && appended.with_switched(0).vim_marks() == set,
           "a bundle read later starts with the opening marks and the first keeps its own");
}
} // namespace

void verify_vim_mark_contracts()
{
    verify_marks_adjusted();
    verify_marks_block_adjusted();
    verify_mark_values();
    verify_matching_pair_crlf();
    verify_mark_failures();
    verify_operator_cancels();
    verify_mark_approximations();
    verify_marks_from_opening();
    verify_untitled_jump_entry();
    verify_marks_follow_documents();
    verify_reselect_and_last_insert_crlf();
    verify_g_records_kept();
    verify_change_list();
    verify_jump_list_limits();
    // マークの一覧と :delmarks（#1932・VimMarkListTests.cpp）。
    verify_vim_mark_list_contracts();
    // 状態を見るだけの命令（#2193 の段 2・VimViewListTests.cpp）。
    verify_vim_view_list_contracts();
}

void verify_vim_mark_scope()
{
    std::size_t selected = 0;
    for (const VimFixture &fixture : nenenib::tests::vim_fixture_table())
    {
        const std::string_view name = fixture.name;
        if (name.starts_with("percent-") || name.starts_with("mark-") ||
            name.starts_with("jump-mark-") || name.starts_with("change-mark-") ||
            name.starts_with("jumplist-") || name.starts_with("changelist-") ||
            name.starts_with("view-") || name.starts_with("insert-ctrl-g-"))
        {
            verify_vim_fixture(fixture);
            ++selected;
        }
    }
    // change-mark- は `'.` の 21 件と、Vim の変更の印の 91 件（#1440・ADR 0181）。mark-delmarks- は
    // `:delmarks` の 18 件（#1932）。view- は `Ctrl-G` `ga` が undo の単位・回数・`.`・VISUAL を
    // 動かさない 6 件（#2193 の段 2）。insert-ctrl-g- は INSERT の `Ctrl-g` の前置きの 8 件
    // （`<C-g>` を鍵の名前にしたことで map の右辺が届く・#2313 のレビュー 1）と、`<C-g>U` の後の
    // 左右の移動の 22 件（#2128 の段 1）。
    expect(selected == 375,
           "the scope replays the 375 oracle fixtures of %, the marks, the jump lists, the view "
           "keys and INSERT Ctrl-g");
    verify_vim_mark_contracts();
}
} // namespace nenenib::tests
