// scope `--block-panes`（#2243・ADR 0148 の決定 9 の追補）。2 枠で同じ文書を見ているとき、行を
// またぐ編集を 1 つの undo の単位に畳む道（Vim の矩形・Ex の行の命令・行ごとの `>`）で、もう 1 つの
// 枠のキャレットと先頭行が同じ字に残るか。編集の後・`u` の後・`Ctrl-r` の後を、もう 1 つの枠の
// 位置（編集の前・中・後）ごとに見る。もう 1 つの枠を行ごとに写す読み直し（edit_line_pieces）の
// 純関数も見る。
#include "Column.hpp"
#include "Edit.hpp"
#include "EditLinePieces.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "PaneFrame.hpp"
#include "PlaceCaret.hpp"
#include "Scopes.hpp"
#include "Selection.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "TestSupport.hpp"
#include "TextPosition.hpp"
#include "VimBlockEdit.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;

// 1 つの確かめ。pane はもう 1 つの枠のキャレット（編集の前）、moved は編集の後に居るべき所、
// top_shift は先頭行の動く行の数。鍵は操作中の枠（1 行目の先頭から）で流す。
struct PaneCase
{
    std::string_view name;
    std::string_view body;
    std::string_view keys;
    core::TextPosition pane;
    core::TextPosition moved;
    std::ptrdiff_t top_shift;
};

[[nodiscard]] constexpr core::TextPosition at(std::size_t line, std::size_t column) noexcept
{
    return core::TextPosition{core::LineNumber{line}, core::Column{column}};
}

[[nodiscard]] const app::PaneFrame *other_pane(const app::EditorFrame &frame)
{
    return frame.other.has_value() ? std::get_if<app::PaneFrame>(&frame.other.value()) : nullptr;
}

[[nodiscard]] bool other_at(const app::EditorFrame &frame, core::TextPosition caret,
                            std::size_t top)
{
    const auto *other = other_pane(frame);
    return other != nullptr && other->caret.position == caret && other->first_visible.value == top;
}

// pane にキャレットを置いたもう 1 つの枠を作り、操作中の枠は先頭へ戻す。もう 1 つの枠の先頭行を
// 返す（0 なら作れなかった）。
[[nodiscard]] std::size_t split_at(app::EditorController &controller, core::TextPosition pane)
{
    static_cast<void>(controller.apply(app::VisibleLines{3}));
    applied(controller, app::PlaceCaret{pane, core::SelectionAnchoring::collapse});
    static_cast<void>(controller.apply(app::SplitPane{core::SplitLayout::vertical}));
    applied(controller, app::PlaceCaret{at(1, 1), core::SelectionAnchoring::collapse});
    const app::EditorFrame frame = controller.frame();
    const auto *other = other_pane(frame);
    return other == nullptr ? 0 : other->first_visible.value;
}

[[nodiscard]] std::string said(const PaneCase &given, std::string_view what)
{
    return std::string(given.name) + ": " + std::string(what);
}

void verify_case(const PaneCase &given)
{
    Editing editing;
    open_vim_document(editing, std::string(given.body));
    auto &controller = editing.controller();
    const std::size_t top = split_at(controller, given.pane);
    expect(top != 0 && other_at(controller.frame(), given.pane, top),
           said(given, "the other pane starts on its character").c_str());
    const std::size_t moved_top =
        static_cast<std::size_t>(static_cast<std::ptrdiff_t>(top) + given.top_shift);
    vim_replay(controller, given.keys);
    expect(other_at(controller.frame(), given.moved, moved_top),
           said(given, "the edit keeps the other pane on its character").c_str());
    vim_replay(controller, "u");
    expect(other_at(controller.frame(), given.pane, top),
           said(given, "u keeps the other pane on its character").c_str());
    vim_replay(controller, "<C-r>");
    expect(other_at(controller.frame(), given.moved, moved_top),
           said(given, "Ctrl-r keeps the other pane on its character").c_str());
}

constexpr std::string_view lines = "xa foo bar\nxb foo bar\nxc foo bar\nxd foo bar\nxe foo bar\n"
                                   "xf foo bar\nxg foo bar\nxh foo bar\nxi foo bar\nxj foo bar\n"
                                   "xk foo bar\nxl foo bar\n";
constexpr std::string_view tabbed =
    "\txa foo bar\n\txb foo bar\n\txc foo bar\n\txd foo bar\n\txe foo bar\n\txf foo bar\n"
    "\txg foo bar\n\txh foo bar\n\txi foo bar\n\txj foo bar\n\txk foo bar\n\txl foo bar\n";
constexpr std::string_view crlf =
    "xa foo bar\r\nxb foo bar\r\nxc foo bar\r\nxd foo bar\r\nxe foo bar\r\nxf foo bar\r\n"
    "xg foo bar\r\nxh foo bar\r\nxi foo bar\r\nxj foo bar\r\nxk foo bar\r\nxl foo bar\r\n";

// 編集の範囲は 2〜9 行目。もう 1 つの枠は前（1 行目）・中（6 行目か 2 行目）・後（11 行目）。
constexpr std::array cases{
    PaneCase{":s before", lines, ":2,9s/foo/FOOO/<CR>", at(1, 8), at(1, 8), 0},
    PaneCase{":s inside", lines, ":2,9s/foo/FOOO/<CR>", at(6, 8), at(6, 9), 0},
    PaneCase{":s after", lines, ":2,9s/foo/FOOO/<CR>", at(11, 8), at(11, 8), 0},
    PaneCase{":g//d before", lines, ":2,9g/x[cg]/d<CR>", at(1, 8), at(1, 8), 0},
    PaneCase{":g//d inside", lines, ":2,9g/x[cg]/d<CR>", at(6, 8), at(5, 8), -1},
    PaneCase{":g//d after", lines, ":2,9g/x[cg]/d<CR>", at(11, 8), at(9, 8), -2},
    PaneCase{":s with a line break inside", lines, ":2,9s/foo/X\\rY/<CR>", at(2, 8), at(3, 3), 0},
    PaneCase{":s with a line break after", lines, ":2,9s/foo/X\\rY/<CR>", at(11, 8), at(19, 8), 8},
    PaneCase{"block > inside", lines, "2G<C-v>7j>", at(6, 8), at(6, 9), 0},
    PaneCase{"block > after", lines, "2G<C-v>7j>", at(11, 8), at(11, 8), 0},
    PaneCase{"block < inside", tabbed, "2G0<C-v>7j<", at(6, 9), at(6, 8), 0},
    PaneCase{"block I inside", lines, "2G<C-v>7jI--<Esc>", at(6, 8), at(6, 10), 0},
    PaneCase{"block A inside", lines, "2G<C-v>7jA;<Esc>", at(6, 8), at(6, 9), 0},
    PaneCase{"block d inside", lines, "2G<C-v>7jd", at(6, 8), at(6, 7), 0},
    PaneCase{"block c inside", lines, "2G<C-v>7jcZZ<Esc>", at(6, 8), at(6, 9), 0},
    PaneCase{"block r inside", lines, "2G<C-v>7jrZ", at(6, 8), at(6, 8), 0},
    PaneCase{"line > inside", lines, "2G>7j", at(6, 8), at(6, 9), 0},
    PaneCase{"CRLF block I inside", crlf, "2G<C-v>7jI--<Esc>", at(6, 8), at(6, 10), 0},
    PaneCase{"CRLF :s with a line break inside", crlf, ":2,9s/foo/X\\rY/<CR>", at(2, 8), at(3, 3),
             0},
    PaneCase{"CRLF :s with a line break after", crlf, ":2,9s/foo/X\\rY/<CR>", at(11, 8), at(19, 8),
             8},
};

[[nodiscard]] bool piece_is(const core::VimBlockEdit &piece, std::size_t begin, std::size_t end,
                            std::string_view utf8)
{
    return piece.range == core::OffsetRange{core::Offset{begin}, core::Offset{end}} &&
           piece.utf8 == utf8;
}

// 行ごとの読み直し: 違う所だけ・コードポイントの境で切る・改行の数が違えば空。
void verify_edit_line_pieces()
{
    const core::Edit shifted{core::Offset{10}, "ab\ncd\nef", "\tab\ncd\n\tef", core::Offset{10}};
    const std::vector<core::VimBlockEdit> pieces = core::edit_line_pieces(shifted);
    expect(pieces.size() == 2 && piece_is(pieces.front(), 10, 10, "\t") &&
               piece_is(pieces.back(), 16, 16, "\t"),
           "only the lines that differ become pieces, at their place before the edit");
    const core::Edit wide{core::Offset{0}, "\xE3\x81\x82x\n", "\xE3\x81\x84x\n", core::Offset{0}};
    const std::vector<core::VimBlockEdit> cut = core::edit_line_pieces(wide);
    expect(cut.size() == 1 && piece_is(cut.front(), 0, 3, "\xE3\x81\x84"),
           "a piece starts and ends on code point boundaries");
    expect(core::edit_line_pieces(core::Edit{core::Offset{0}, "a\nb", "a b", core::Offset{0}})
                   .empty() &&
               core::edit_line_pieces(core::Edit{core::Offset{0}, "ab", "abc", core::Offset{0}})
                   .empty(),
           "a join and an edit without a line break are not read again");
}
} // namespace

void verify_block_panes_scope()
{
    verify_edit_line_pieces();
    for (const PaneCase &given : cases)
    {
        verify_case(given);
    }
}
} // namespace nenenib::tests
