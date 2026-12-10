// Vim の単体テストが共有する足場の定義（ADR 0042 決定 1）。
#include "VimTestSupport.hpp"
#include "Appearance.hpp"
#include "Column.hpp"
#include "CommandText.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExResult.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedSettings.hpp"
#include "ScrollLines.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "StoreVimRegister.hpp"
#include "SubmitCommand.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextPosition.hpp"
#include "Utf8.hpp"
#include "VimCharacter.hpp"
#include "VimCharacterSearchKind.hpp"
#include "VimCount.hpp"
#include "VimKey.hpp"
#include "VimKeyName.hpp"
#include "VimKeyNames.hpp"
#include "VimKeyPress.hpp"
#include "VimPrefix.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"
#include "VimRegisterText.hpp"
#include "VimSpecialKey.hpp"
#include "VimState.hpp"
#include "VisibleLines.hpp"

#include "../vim/VimFixture.hpp"
#include "../vim/VimMacroFixture.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::tests
{
namespace
{
using nenenib::application::CommandText;
using nenenib::application::EditorFrame;
using nenenib::application::OpenCommandPalette;
using nenenib::application::OpenDocument;
using nenenib::application::PlaceCaret;
using nenenib::application::ScrollLines;
using nenenib::application::SelectEditMode;
using nenenib::application::SubmitCommand;
using nenenib::application::VimKeyPress;
using nenenib::application::VisibleLines;
using nenenib::core::code_point_at;
using nenenib::core::Column;
using nenenib::core::EditMode;
using nenenib::core::LineNumber;
using nenenib::core::next_code_point;
using nenenib::core::Offset;
using nenenib::core::SelectionAnchoring;
using nenenib::core::TextBuffer;
using nenenib::core::TextPosition;
using nenenib::core::vim_key_names;
using nenenib::core::VimCharacter;
using nenenib::core::VimCharacterSearchKind;
using nenenib::core::VimKey;
using nenenib::core::VimKeyName;
using nenenib::core::VimNamedKey;
using nenenib::core::VimPrefix;
using nenenib::core::VimRegister;
using nenenib::core::VimRegisterKind;
using nenenib::core::VimState;

[[nodiscard]] VimKey vim_key_of(const VimNamedKey &named)
{
    return std::visit([](auto key) { return VimKey{key}; }, named);
}

[[nodiscard]] std::optional<VimKeyName> vim_key_name_at(std::string_view keys, std::size_t index)
{
    for (const VimKeyName name : vim_key_names)
    {
        if (keys.substr(index).starts_with(name.text))
        {
            return name;
        }
    }
    return std::nullopt;
}

[[nodiscard]] TextPosition vim_fixture_position(const VimFixture &fixture)
{
    const auto text = TextBuffer::from_utf8(fixture.text);
    expect(text.has_value(), "the fixture input is valid UTF-8");
    if (!text.has_value() || !fixture.viewport.has_value())
    {
        return TextPosition{LineNumber{1}, Column{1}};
    }
    const auto &viewport = fixture.viewport.value();
    const LineNumber line{static_cast<std::size_t>(viewport.line)};
    const Offset at{text.value().line_start(line).value +
                    static_cast<std::size_t>(viewport.column - 1)};
    return text.value().position_of(at);
}
} // namespace

[[nodiscard]] std::vector<VimKey> vim_keys_of(std::string_view keys)
{
    std::vector<VimKey> result;
    std::size_t index = 0;
    while (index < keys.size())
    {
        const auto name = vim_key_name_at(keys, index);
        if (name.has_value())
        {
            result.push_back(vim_key_of(name.value().key));
            index += name.value().text.size();
            continue;
        }
        result.emplace_back(VimCharacter{code_point_at(keys, Offset{index})});
        index = next_code_point(keys, Offset{index}).value;
    }
    return result;
}

// 表示値だけから本文を組み立てる（ARC-011）。行でつなぐので Vim の getline(1, '$') と同じ形。
[[nodiscard]] std::string vim_body(const EditorFrame &frame)
{
    std::string joined;
    for (std::size_t index = 0; index < frame.lines.size(); ++index)
    {
        if (index > 0)
        {
            joined += "\n";
        }
        joined += frame.lines.at(index).text;
    }
    // Vim のモードで描かない最後の改行（ADR 0188 の決定 4）は、最後の行まで見えているときだけ足す。
    if (frame.hidden_line_break && !frame.lines.empty() &&
        frame.lines.back().number.value == frame.total_lines)
    {
        joined += "\n";
    }
    return joined;
}

void vim_replay(EditorController &controller, std::string_view keys)
{
    // 入力行の写しは controller の 1 か所（ADR 0048 の決定 8）。`/foo<CR>` も窓と同じ intent
    // になる。
    for (const VimKey &key : vim_keys_of(keys))
    {
        static_cast<void>(controller.press_vim_key(key));
    }
}

void vim_normal(EditorController &controller, std::string_view keys)
{
    // 打ち切りの判定は controller の 1 か所（Issue #230）。テストの側に 2 つ目を書かない。
    const std::vector<VimKey> all = vim_keys_of(keys);
    static_cast<void>(controller.press_vim_keys(all));
}

[[nodiscard]] VimState empty_vim_state()
{
    return nenenib::core::vim_resting_state(
        VimRegister{std::string{}, VimRegisterKind::uninitialized});
}

[[nodiscard]] bool last_search_is(const VimState &state, VimCharacterSearchKind kind,
                                  char32_t target) noexcept
{
    return state.last_character_search.has_value() &&
           state.last_character_search.value().kind == kind &&
           state.last_character_search.value().target == target;
}

[[nodiscard]] bool waits_for_character(const VimState &state, VimCharacterSearchKind kind) noexcept
{
    return state.input_wait.has_value() &&
           std::holds_alternative<VimCharacterSearchKind>(state.input_wait.value()) &&
           std::get<VimCharacterSearchKind>(state.input_wait.value()) == kind;
}

[[nodiscard]] bool waits_for_prefix(const VimState &state, VimPrefix prefix) noexcept
{
    return state.input_wait.has_value() &&
           std::holds_alternative<VimPrefix>(state.input_wait.value()) &&
           std::get<VimPrefix>(state.input_wait.value()) == prefix;
}

namespace
{
void arrange_wrapped_viewport(EditorController &controller, const VimFixture &fixture,
                              const VimViewportFixture &viewport)
{
    const auto width = static_cast<std::int32_t>(viewport.wrap_columns * 10);
    static_cast<void>(controller.apply(VisibleLines{
        viewport.visible_lines, nenenib::core::TextViewGeometry{width, 20, 96, 10.0F}}));
    static_cast<void>(
        controller.apply(PlaceCaret{vim_fixture_position(fixture), SelectionAnchoring::collapse}));
    static_cast<void>(controller.apply(ScrollLines{std::numeric_limits<std::int32_t>::min()}));
    for (std::size_t index = 0; index <= fixture.text.size(); ++index)
    {
        const auto frame = controller.frame();
        if (frame.first_visible.value == viewport.first_visible &&
            frame.lines.front().screen_row == -static_cast<std::int64_t>(viewport.first_row))
        {
            return;
        }
        static_cast<void>(controller.apply(ScrollLines{1}));
    }
    expect(false, "the wrapped oracle viewport can be arranged");
}
// 折り返さない窓（ADR 0145）。1 升 10 px の窓を nowrap にし、行頭から `{leftcol}zl` で横位置を
// 置いてからキャレットを fixture の位置へ置く（見えている位置なので追従は横位置を変えない）。
// 置けた横位置を確かめてから鍵を流す。
void arrange_unwrapped_viewport(EditorController &controller, const VimFixture &fixture,
                                const VimViewportFixture &viewport)
{
    static_cast<void>(controller.apply(OpenCommandPalette{}));
    static_cast<void>(controller.apply(CommandText{":set nowrap"}));
    static_cast<void>(controller.apply(SubmitCommand{}));
    const auto width = static_cast<std::int32_t>(viewport.nowrap_columns * 10);
    static_cast<void>(controller.apply(VisibleLines{
        viewport.visible_lines, nenenib::core::TextViewGeometry{width, 20, 96, 10.0F}}));
    const LineNumber line{static_cast<std::size_t>(viewport.line)};
    static_cast<void>(
        controller.apply(PlaceCaret{TextPosition{line, Column{1}}, SelectionAnchoring::collapse}));
    if (viewport.left_column > 0)
    {
        vim_normal(controller, std::to_string(viewport.left_column) + "zl");
    }
    static_cast<void>(
        controller.apply(PlaceCaret{vim_fixture_position(fixture), SelectionAnchoring::collapse}));
    const auto current = static_cast<std::int64_t>(controller.frame().first_visible.value);
    const auto requested = static_cast<std::int64_t>(viewport.first_visible);
    static_cast<void>(
        controller.apply(ScrollLines{static_cast<std::int32_t>(requested - current)}));
    const auto frame = controller.frame();
    expect(frame.horizontal == static_cast<float>(viewport.left_column * 10) &&
               frame.first_visible.value == viewport.first_visible,
           "the unwrapped oracle viewport can be arranged");
}

// 窓の形ごとに窓を置く（折り返す・折り返さない・旧 fixture の 1 行 1 画面行）。
void placed_vim_viewport(EditorController &controller, const VimFixture &fixture,
                         const VimViewportFixture &viewport)
{
    if (viewport.wrap_columns > 0)
    {
        arrange_wrapped_viewport(controller, fixture, viewport);
        return;
    }
    if (viewport.nowrap_columns > 0)
    {
        arrange_unwrapped_viewport(controller, fixture, viewport);
        return;
    }
    static_cast<void>(controller.apply_frame(VisibleLines{viewport.visible_lines}));
    static_cast<void>(controller.apply_frame(
        PlaceCaret{vim_fixture_position(fixture), SelectionAnchoring::collapse}));
    const std::int64_t current = static_cast<std::int64_t>(controller.frame().first_visible.value);
    const std::int64_t requested = static_cast<std::int64_t>(viewport.first_visible);
    static_cast<void>(
        controller.apply_frame(ScrollLines{static_cast<std::int32_t>(requested - current)}));
}
} // namespace

void arrange_vim_viewport(EditorController &controller, const VimFixture &fixture)
{
    if (!fixture.viewport.has_value())
    {
        return;
    }
    placed_vim_viewport(controller, fixture, fixture.viewport.value());
}

// fixture の settings（#1626）。oracle は設定を鍵より前に置いて測るので、再生は窓を置いた後・
// マクロのレジスタと鍵の前に 1 行ずつ `:` の行として打つ（余白の `set scrolloff=N` も同じ道・
// fuzz の再生器と契約 --vim-view の placed_window と同じ順）。oracle は so を窓より先に置くが、
// 置いた直後の検査で topline が動かないことを確かめているので結果の状態は同じ。Nib が断る行は
// 黙って落とさず試験を落とす（評価は打つ道と同じ evaluate_ex）。
// 同期は足場が起動時の設定（vim_fixture_reading）で外してあることを確かめる（`:` の行は流さない）。
SettingsReading vim_fixture_reading()
{
    auto settings = nenenib::core::default_editor_settings();
    settings.clipboard_unnamed = false;
    return settings;
}

void apply_vim_fixture_settings(EditorController &controller, const VimFixture &fixture)
{
    expect(!controller.frame().settings.clipboard_unnamed,
           (std::string(fixture.name) + ": the replay starts with the clipboard sync off").c_str());
    std::string_view rest = fixture.settings;
    while (!rest.empty())
    {
        const std::size_t end = std::min(rest.find('\n'), rest.size());
        const std::string line(rest.substr(0, end));
        rest.remove_prefix(std::min(end + 1, rest.size()));
        const bool taken = nenenib::core::evaluate_ex(line, controller.frame().settings,
                                                      nenenib::core::Appearance::dark)
                               .has_value();
        expect(taken, (std::string(fixture.name) + ": Nib takes the setting " + line).c_str());
        static_cast<void>(run_ex(controller, line));
    }
}

// fixture の `register`（ADR 0046 の決定 6・oracle の `let @a = "…"`）。記法の鍵を VimKey の列へ
// 写すのは録画と同じ 1 本にしたいので、同じ本文を開いた別の editor で `q{name}` のあとに鍵を打ち、
// 録画中の鍵の列を vim_register_text で本文にして、再生する editor のレジスタへ StoreVimRegister
// で置く（録画を止める `q` と同じ写し・ADR 0048 の決定 6）。
// 別の editor で打つので、再生する側の本文・レジスタ・直前の変更には何も残らない。
void store_vim_fixture_macro(EditorController &controller, const VimFixture &fixture)
{
    if (!fixture.macro.has_value())
    {
        return;
    }
    const VimMacroFixture &macro = fixture.macro.value();
    Editing scratch;
    open_vim_document(scratch, std::string(fixture.text));
    applied(scratch.controller(), VimKeyPress{VimKey{VimCharacter{U'q'}}});
    applied(scratch.controller(),
            VimKeyPress{VimKey{VimCharacter{static_cast<char32_t>(macro.name)}}});
    // oracle は register の鍵を実行せず `let @a = "..."` で文字のまま置くので、録画は鍵が
    // 途中で失敗しても全部の鍵を録る打った鍵の意味で流す（:normal! の打ち切りを掛けない・#230）。
    vim_replay(scratch.controller(), macro.keys);
    const auto &recording = scratch.controller().vim_state().macro_recording;
    expect(recording.has_value(),
           (std::string(fixture.name) + ": the register was recorded").c_str());
    if (!recording.has_value())
    {
        return;
    }
    // `let @a = "…"` は本文の最後が NL か CR なら行単位のレジスタにする（Vim の str_to_reg の
    // MAUTO）。行単位の本文は行の列で、最後が CR なら 1 行（CR を含む）に NL を足す（`@a` は行の
    // 後ろに NL を流す・`:2,3y<CR>` の後は `j` が 1 回動く・実測 #1654）。
    std::string text = nenenib::core::vim_register_text(recording.value().keys.owned_keys());
    VimRegisterKind kind = VimRegisterKind::characters;
    if (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
    {
        kind = VimRegisterKind::lines;
        if (text.back() == '\r')
        {
            text += '\n';
        }
    }
    applied(controller,
            nenenib::application::StoreVimRegister{macro.name, VimRegister{std::move(text), kind}});
}

[[nodiscard]] std::string whole_vim_body(EditorController &controller)
{
    static_cast<void>(controller.apply_frame(VisibleLines{controller.frame().total_lines}));
    const std::int64_t first = static_cast<std::int64_t>(controller.frame().first_visible.value);
    static_cast<void>(controller.apply_frame(ScrollLines{static_cast<std::int32_t>(1 - first)}));
    return vim_body(controller.frame());
}

// 無名レジスタの種類を Vim の getregtype の言葉で言う。一度も使っていないレジスタは空（ADR 0015）。
// 矩形は Ctrl-V（0x16）に幅の 10 進が続く（ADR 0035 の決定 10・Vim 9.1 で実測）。
[[nodiscard]] std::string vim_register_kind(const VimRegister &value)
{
    switch (value.kind)
    {
    case VimRegisterKind::uninitialized:
        return "";
    case VimRegisterKind::characters:
        return "v";
    case VimRegisterKind::lines:
        return "V";
    case VimRegisterKind::block:
        // 8 進のエスケープは 3 桁で止まるので、続く幅の数字と混ざらない（"\x16" は混ざる）。
        return "\026" + std::to_string(value.width.has_value() ? value.width.value().columns : 0);
    }
    std::unreachable();
}

// キャレットの桁をバイトで測り直す。Vim の col('.') はバイト位置で、表示値の桁は code point。
// oracle の本文は LF で区切られ、行の中の '\r' は文字である（ADR 0036 の決定 4）。TextBuffer へ
// 入れ直すと先頭の行の末尾の '\r' を改行の形の判別が CRLF と読むので、ここは '\n' だけで数える。
// fixture の再生（verify_vim_fixture）と差分 fuzz の再生器（nib_vim_replay・#954）が共用する。
[[nodiscard]] std::size_t vim_byte_column(const std::string &body, const TextPosition &caret)
{
    std::size_t start = 0;
    for (std::size_t line = 1; line < caret.line.value; ++line)
    {
        const std::size_t found = body.find('\n', start);
        expect(found != std::string::npos, "the replayed body holds the caret's line");
        if (found == std::string::npos)
        {
            return 0;
        }
        start = found + 1;
    }
    const std::size_t stop = std::min(body.find('\n', start), body.size());
    const std::string_view content = std::string_view(body).substr(start, stop - start);
    std::size_t byte = 0;
    for (std::size_t step = 1; step < caret.column.value && byte < content.size(); ++step)
    {
        byte = next_code_point(content, Offset{byte}).value;
    }
    return byte + 1;
}

void open_vim_document(Editing &editing, std::string text)
{
    editing.files().hold(Bytes{std::move(text)});
    applied(editing.controller(), VisibleLines{vim_visible_lines});
    applied(editing.controller(), OpenDocument{sample_path()});
    applied(editing.controller(), SelectEditMode{EditMode::vim});
}

// 記録は回数 1 つと、回数の桁を除いた鍵の列（決定 1・2）。表示値に出ないのでここで直接見る。
[[nodiscard]] bool dot_record_is(const VimState &state,
                                 const std::optional<nenenib::core::VimCount> &count,
                                 std::string_view keys)
{
    if (!state.last_change.has_value())
    {
        return false;
    }
    const auto &record = state.last_change.value();
    return record.count == count && record.keys.owned_keys() == vim_keys_of(keys);
}

// 期待値は固定 Vim 9.1 の 218 ケース（out/issue100-oracle）から取った。fixture にできない
// 取消・未対応構文・報せの文言はここが正本の検査である（ADR 0032 の補足）。
[[nodiscard]] bool caret_at(const EditorFrame &frame, std::size_t line, std::size_t column)
{
    return frame.caret.position.line == LineNumber{line} &&
           frame.caret.position.column == Column{column};
}

[[nodiscard]] std::vector<MatchSpan> frame_matches(const EditorFrame &frame, std::size_t index)
{
    std::vector<MatchSpan> spans;
    for (const auto &span : frame.lines.at(index).matches)
    {
        spans.emplace_back(span.begin.value, span.end.value);
    }
    return spans;
}

[[nodiscard]] bool current_match_is(const EditorFrame &frame, std::size_t index,
                                    std::optional<MatchSpan> expected)
{
    const auto &current = frame.lines.at(index).current_match;
    if (!current.has_value())
    {
        return !expected.has_value();
    }
    return expected == std::optional<MatchSpan>{
                           MatchSpan{current.value().begin.value, current.value().end.value}};
}
} // namespace nenenib::tests
