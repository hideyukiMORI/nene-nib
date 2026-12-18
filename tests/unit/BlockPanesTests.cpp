// scope `--block-panes`（#2243・ADR 0148 の決定 9 の追補）。2 枠で同じ文書を見ているとき、行を
// またぐ編集を 1 つの undo の単位に畳む道（Vim の矩形・Ex の行の命令・行ごとの `>`）で、もう 1 つの
// 枠のキャレットと先頭行が同じ字に残るか。編集の後・`u` の後・`Ctrl-r` の後を、もう 1 つの枠の
// 位置（編集の前・中・後）ごとに見る。もう 1 つの枠の位置を写す純関数（offset_after_pieces・
// offset_after_line_edit）と、乱数の編集の往復（行の数を変えない編集 → u → Ctrl-r → u）も見る。
#include "Column.hpp"
#include "Edit.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "PaneFrame.hpp"
#include "PaneOffsets.hpp"
#include "PlaceCaret.hpp"
#include "Scopes.hpp"
#include "Selection.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextPosition.hpp"
#include "VimBlockEdit.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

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
    PaneCase{":s at the start of the match", lines, ":2,9s/foo/FOOO/<CR>", at(6, 4), at(6, 4), 0},
    PaneCase{":s in the match", lines, ":2,9s/foo/FOOO/<CR>", at(6, 5), at(6, 5), 0},
    PaneCase{"gU over the lines", lines, "2GgU7j", at(6, 4), at(6, 4), 0},
    PaneCase{"VG~ from the start of the edit", lines, "ggVG~", at(1, 1), at(1, 1), 0},
    PaneCase{"block r over the caret", lines, "2G0<C-v>7jlrZ", at(6, 2), at(6, 2), 0},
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

// 列で写す規則: 置き換えの始まりはそのまま・中は相対の位置（入れた本文を越えたら最後の字の頭・
// 字の途中に置かない）・後ろは差だけ・挿入の始まりは挿入の後ろ。
void verify_offset_after_pieces()
{
    const auto moved = [](std::string_view inserted, std::size_t at)
    {
        const std::array piece{core::VimBlockEdit{
            core::OffsetRange{core::Offset{10}, core::Offset{13}}, std::string(inserted)}};
        return core::offset_after_pieces(piece, core::Offset{at}).value;
    };
    expect(moved("FOOO", 5) == 5 && moved("FOOO", 10) == 10 && moved("FOOO", 12) == 12 &&
               moved("FOOO", 13) == 14,
           "before, the start, the middle and after a longer replacement");
    expect(moved("Z", 12) == 10 && moved("", 12) == 10,
           "a position past the inserted text stops on its last character");
    expect(moved("e\xCC\x81z", 11) == 10 && moved("\xE3\x81\x82", 12) == 10,
           "a position is not left inside a combining sequence or a code point");
    const std::array insertion{
        core::VimBlockEdit{core::OffsetRange{core::Offset{10}, core::Offset{10}}, "ab"}};
    expect(core::offset_after_pieces(insertion, core::Offset{10}).value == 12,
           "an insertion pushes the position at its start behind it");
    const core::TextBuffer before = buffer_of("xa foo\nxb foo\nxc");
    const core::TextBuffer after = buffer_of("xa FOO\nXB FOO\nxc");
    const core::Edit upper{core::Offset{3}, "foo\nxb foo", "FOO\nXB FOO", core::Offset{3}};
    expect(core::offset_after_line_edit(before, after, upper, core::Offset{10}).value == 10 &&
               core::offset_after_line_edit(before, after, upper, core::Offset{15}).value == 15,
           "a line rewritten in place keeps a position on its character");
}

// 乱数の 2 枠の編集（行の数を変えない）: もう 1 つの枠は同じ行に残り、`u` → `Ctrl-r` → `u` で
// 元の位置へ戻る（字の長さの変わらない編集は桁まで・変わる編集は行まで）。乱数は固定の種。
[[nodiscard]] std::size_t next_random(std::uint64_t &seed)
{
    seed ^= seed << 13U;
    seed ^= seed >> 7U;
    seed ^= seed << 17U;
    return static_cast<std::size_t>(seed);
}

[[nodiscard]] std::string random_body(std::uint64_t &seed)
{
    constexpr std::array<std::string_view, 8> atoms{
        "a", "b", " ", "\xE3\x81\x82", "e\xCC\x81", "\xF0\x9F\x98\x80", "\t", "A"};
    const bool cr_lf = next_random(seed) % 2 == 0;
    const std::size_t count = 3 + next_random(seed) % 6;
    std::string body;
    for (std::size_t line = 0; line < count; ++line)
    {
        const std::size_t length = next_random(seed) % 8;
        for (std::size_t atom = 0; atom < length; ++atom)
        {
            body += atoms.at(next_random(seed) % atoms.size());
        }
        body += cr_lf ? "\r\n" : "\n";
    }
    return body;
}

[[nodiscard]] std::optional<core::TextPosition> other_caret(app::EditorController &controller)
{
    const app::EditorFrame frame = controller.frame();
    const auto *other = other_pane(frame);
    return other == nullptr ? std::nullopt : std::optional{other->caret.position};
}

// 1 回の往復。same_length は字の長さの変わらない編集か。落ちた数を返す。
[[nodiscard]] std::size_t round_trip(std::string_view keys, bool same_length, std::uint64_t &seed)
{
    Editing editing;
    open_vim_document(editing, random_body(seed));
    auto &controller = editing.controller();
    const std::size_t line_total = controller.text().line_count();
    const std::size_t line = 1 + next_random(seed) % (line_total - 1);
    static_cast<void>(split_at(controller, at(line, 1 + next_random(seed) % 8)));
    const auto before = other_caret(controller);
    vim_replay(controller, keys);
    const auto edited = other_caret(controller);
    vim_replay(controller, "u<C-r>u");
    const auto back = other_caret(controller);
    const bool kept_line = before.has_value() && edited.has_value() && back.has_value() &&
                           edited.value().line == before.value().line &&
                           back.value().line == before.value().line;
    return kept_line && (!same_length || back.value() == before.value()) ? 0 : 1;
}

void verify_random_round_trips()
{
    constexpr std::array<std::pair<std::string_view, bool>, 10> edits{{
        {"ggVGU", true},
        {"ggg?G", true},
        {"ggVG~", true},
        {":%s/e/E/g<CR>", true},
        {":%s/a/XY/g<CR>", false},
        {":%s/b//g<CR>", false},
        {"gg<C-v>G$A;<Esc>", false},
        {"gg>G", false},
        {"gg<C-v>Gld", false},
        {"gg<C-v>GI#<Esc>", false},
    }};
    std::uint64_t seed = 2243;
    std::size_t failed = 0;
    for (std::size_t round = 0; round < 200; ++round)
    {
        const auto &[keys, same_length] = edits.at(next_random(seed) % edits.size());
        failed += round_trip(keys, same_length, seed);
    }
    expect(failed == 0, "random edits keep the other pane on its line and u brings it back");
}
} // namespace

void verify_block_panes_scope()
{
    verify_offset_after_pieces();
    verify_random_round_trips();
    for (const PaneCase &given : cases)
    {
        verify_case(given);
    }
}
} // namespace nenenib::tests
