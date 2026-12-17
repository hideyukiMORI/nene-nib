// 契約 --completion-face の種類の印・当たった字・説明の欄（Issue #2337・D176 の (1)・ADR 0200 の
// 2026-12-17 の #2337 の追補）。core の表（LSP の 25 種類 → 8 つの短い単語と構文の色）・名前に
// 当たった字の範囲（前方一致・filter と label が違う候補の当て直し）・説明の欄の置き場の純関数（幅
// × 拡大率 × キャレットの位置）と、通常モードの面の道（種類・当たった字・選んでいる行の説明が frame
// に 届く）。--lsp-answers の側は `documentation` の読み。替え玉 ScriptedLanguageServer
// だけを使い、 窓も本物のサーバーも使わない。
#include "BuiltinThemes.hpp"
#include "CompletionEntries.hpp"
#include "CompletionFace.hpp"
#include "CompletionFaceLayout.hpp"
#include "CompletionFaceRequest.hpp"
#include "CompletionFuzzy.hpp"
#include "CompletionKind.hpp"
#include "CompletionKinds.hpp"
#include "CompletionNote.hpp"
#include "CompletionNoteLayout.hpp"
#include "CompletionNoteText.hpp"
#include "CompletionNoteTexts.hpp"
#include "CompletionSource.hpp"
#include "CompletionStep.hpp"
#include "CompletionView.hpp"
#include "DevicePixels.hpp"
#include "DisplayLanguage.hpp"
#include "Editing.hpp"
#include "EditorFrame.hpp"
#include "GhostTextSupport.hpp"
#include "JsonParse.hpp"
#include "Language.hpp"
#include "LayoutRect.hpp"
#include "LspAnswers.hpp"
#include "LspTextEdit.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;
using core::CompletionKind;
using core::LayoutRect;

[[nodiscard]] std::vector<core::OffsetRange> span(std::size_t begin, std::size_t end)
{
    return {core::OffsetRange{core::Offset{begin}, core::Offset{end}}};
}

// LSP の 25 種類 → 8 つ。知らない番号と種類なしは word。単語と色は網羅の表。
void verify_kind_table()
{
    using enum CompletionKind;
    constexpr std::array<CompletionKind, 26> expected{
        word,     word,     function, function, function, variable, variable, type,     type,
        module,   variable, constant, constant, type,     keyword,  snippet,  constant, module,
        variable, module,   constant, constant, type,     variable, keyword,  type};
    bool every = true;
    for (std::size_t number = 0; number < expected.size(); ++number)
    {
        every = every && core::completion_kind_of_lsp(std::uint64_t{number}) == expected.at(number);
    }
    expect(every, "each LSP CompletionItemKind folds into one of the eight kinds");
    expect(core::completion_kind_of_lsp(std::nullopt) == word &&
               core::completion_kind_of_lsp(std::uint64_t{26}) == word &&
               core::completion_kind_of_lsp(std::uint64_t{1'000'000}) == word,
           "an item without a kind or with an unknown number is a word");
    const std::array<std::pair<CompletionKind, std::string_view>, 8> words{{{function, "fn"},
                                                                            {type, "type"},
                                                                            {variable, "var"},
                                                                            {constant, "const"},
                                                                            {module, "mod"},
                                                                            {keyword, "key"},
                                                                            {word, "word"},
                                                                            {snippet, "snip"}}};
    bool spelled = true;
    for (const auto &[kind, text] : words)
    {
        spelled = spelled && core::completion_kind_word(kind) == text;
    }
    expect(spelled, "each kind has its short ASCII word");
    const auto &body = core::ubuntu_aubergine_body;
    expect(core::completion_kind_color(body, function) == body.function &&
               core::completion_kind_color(body, type) == body.type &&
               core::completion_kind_color(body, variable) == body.foreground &&
               core::completion_kind_color(body, constant) == body.constant &&
               core::completion_kind_color(body, module) == body.operators &&
               core::completion_kind_color(body, keyword) == body.keyword &&
               core::completion_kind_color(body, word) == body.comment &&
               core::completion_kind_color(body, snippet) == body.string,
           "each kind takes a color from the theme's syntax colors");
}

// 当たった字: 前方一致は頭、そうでなければ label にあいまいに当て直す。当たらなければ空。
void verify_label_hits()
{
    expect(core::completion_label_hits("gus", "gusher") == span(0, 3) &&
               core::completion_label_hits("GU", "guess") == span(0, 2),
           "a prefix row highlights the typed length at the head, folding ASCII case");
    expect(core::completion_label_hits("gus", "get_user_status") ==
                   core::completion_fuzzy_ranges("gus", "get_user_status") &&
               core::completion_label_hits("gus", "get_user_status").size() > 1,
           "a fuzzy row highlights the letters of the best placement");
    expect(core::completion_label_hits("ma", " main()") == span(1, 3) &&
               core::completion_label_hits("ma", "max(a, b)") == span(0, 2),
           "a label that differs from the filter is matched again on the label");
    expect(core::completion_label_hits("cafe", "cafe\xCC\x81_value") == span(0, 6),
           "a highlight that ends before a combining mark takes the mark with its letter");
    expect(core::completion_label_hits("zz", "main").empty() &&
               core::completion_label_hits("", "main").empty(),
           "a label the letters do not reach and an empty query highlight nothing");
}

[[nodiscard]] bool overlaps(const LayoutRect &left, const LayoutRect &right) noexcept
{
    return left.left < right.right && right.left < left.right && left.top < right.bottom &&
           right.top < left.bottom;
}

// 面の配置と説明の欄の置き場。
using Placed = std::pair<core::CompletionFaceLayout, std::optional<core::CompletionNoteLayout>>;

[[nodiscard]] Placed placed(const core::CompletionFaceRequest &request)
{
    const auto face = core::completion_face_layout(request);
    return Placed{face, core::completion_note_layout(face, request.bounds)};
}

[[nodiscard]] Placed placed(const LayoutRect &caret, std::int32_t x, const LayoutRect &bounds,
                            std::uint32_t dpi)
{
    return placed(core::CompletionFaceRequest{caret, x, bounds, 8, 0, true, dpi});
}

// 欄はキャレットの行（bounds の幅いっぱい）にも面にも掛からず、bounds の中。
[[nodiscard]] bool clear_of(const Placed &shown, const LayoutRect &caret, const LayoutRect &bounds,
                            std::int32_t content)
{
    if (!shown.second.has_value())
    {
        return true;
    }
    const auto panel = core::completion_note_panel(shown.second.value(), content);
    const LayoutRect line{bounds.left, caret.top, bounds.right, caret.bottom};
    return !overlaps(panel, line) && !overlaps(panel, shown.first.panel) &&
           panel.left >= bounds.left && panel.right <= bounds.right && panel.top >= bounds.top &&
           panel.bottom <= bounds.bottom;
}

// 欄の置き場（出さないときは幅 0 の欄・dpi 0）。
[[nodiscard]] core::CompletionNoteLayout note_of(const Placed &shown)
{
    return shown.second.value_or(
        core::CompletionNoteLayout{LayoutRect{0, 0, 0, 0}, false, false, 0});
}

constexpr LayoutRect note_bounds{0, 40, 1600, 1000};
constexpr LayoutRect high_caret{100, 100, 102, 120};
constexpr LayoutRect low_caret{100, 900, 102, 920};

// 置き場の純関数:
// 右に最小の幅が入れば右、入らなければ面のキャレットと反対の側、そこにも入らなければ 出さない。
void verify_note_places()
{
    const auto wide = placed(high_caret, 100, note_bounds, 96);
    const auto right = note_of(wide);
    expect(wide.second.has_value() && right.beside &&
               right.area == LayoutRect{468, 122, 828, 362} &&
               core::completion_note_panel(right, 20) == LayoutRect{468, 122, 828, 166},
           "the note sits 8 DIP right of the face, 360 DIP wide, and shrinks to its content");
    expect(core::completion_note_panel(right, 4000) == right.area &&
               core::completion_note_inner(LayoutRect{468, 122, 828, 166}, 96) ==
                   LayoutRect{482, 134, 814, 154},
           "a long note is cut at 240 DIP and the text sits inside the padding");
    const auto two =
        placed(core::CompletionFaceRequest{high_caret, 100, note_bounds, 2, 0, true, 96});
    expect(two.second.has_value() && core::height_of(two.first.panel) == 56 &&
               note_of(two).area == LayoutRect{468, 122, 828, 362},
           "a face of two rows does not cut the note to its own height");
    const auto edge = placed(high_caret, 1400, note_bounds, 96);
    const auto under = note_of(edge);
    expect(edge.second.has_value() && !under.beside && !under.upward &&
               under.area.top == edge.first.panel.bottom + 8 &&
               under.area.right <= note_bounds.right,
           "at the right edge of the window the note goes under the face");
    const auto above = placed(low_caret, 1400, note_bounds, 96);
    const auto beside_above = placed(low_caret, 100, note_bounds, 96);
    expect(above.first.above && above.second.has_value() && !note_of(above).beside &&
               note_of(above).upward && note_of(above).area.bottom == above.first.panel.top - 8 &&
               beside_above.second.has_value() && note_of(beside_above).upward &&
               core::completion_note_panel(note_of(beside_above), 20).bottom ==
                   beside_above.first.panel.bottom,
           "a face above the caret puts the note above it or beside it, growing upward");
    const LayoutRect narrow{0, 40, 380, 260};
    const LayoutRect middle{20, 140, 22, 160};
    expect(!placed(middle, 20, narrow, 96).second.has_value(),
           "a window with no room beside or beyond the face shows no note");
    const LayoutRect left_pane{0, 40, 800, 1000};
    const auto split = placed(LayoutRect{600, 100, 602, 120}, 600, left_pane, 96);
    expect(split.second.has_value() && note_of(split).area.right <= left_pane.right,
           "a note in the left of two panes stays inside the bounds it was given");
}

// 拡大率 100〜200% × キャレットの 3 か所 × 中身の高さ 3 つで、欄はキャレットの行と面に掛からない。
void verify_note_clear()
{
    bool clear = true;
    for (const std::uint32_t dpi : {96U, 120U, 144U, 192U})
    {
        for (const LayoutRect &at : {high_caret, low_caret, LayoutRect{1500, 500, 1502, 520}})
        {
            const LayoutRect scaled{at.left, at.top, at.right, at.top + core::to_pixels(20, dpi)};
            const auto shown = placed(scaled, at.left, note_bounds, dpi);
            clear = clear && clear_of(shown, scaled, note_bounds, 0) &&
                    clear_of(shown, scaled, note_bounds, core::to_pixels(20, dpi)) &&
                    clear_of(shown, scaled, note_bounds, core::to_pixels(4000, dpi));
        }
    }
    expect(clear, "at every scale and caret place the note keeps off the caret line and the "
                  "face and stays inside the window");
}

[[nodiscard]] const app::CompletionView &face_of(const app::EditorFrame &frame)
{
    static const app::CompletionView none{};
    return frame.completion.has_value() ? frame.completion.value() : none;
}

constexpr std::string_view described_items =
    R"j([{"label":"get_user_status","kind":3,"detail":"fn(u32) -> Status","documentation":{"kind":"markdown","value":"Returns the status.\n```rust\nlet s = get_user_status(1);\n```"}},{"label":"GroupUserSet","kind":22},{"label":"GUEST_SLOT","kind":21,"documentation":"A slot."},{"label":"gusher","kind":15},{"label":"guess","kind":99}])j";

[[nodiscard]] std::optional<CompletionKind> kind_of(const app::CompletionView &face,
                                                    std::string_view label)
{
    for (const auto &row : face.rows)
    {
        if (row.label == label)
        {
            return row.kind;
        }
    }
    return std::nullopt;
}

// 選んでいる行が label になるまで下へ選びを動かした frame（最大で行の数だけ）。
[[nodiscard]] app::EditorFrame chosen(Editing &editing, app::EditorFrame frame,
                                      std::string_view label)
{
    for (std::size_t step = 0; step < face_of(frame).rows.size(); ++step)
    {
        const auto &face = face_of(frame);
        if (face.selected < face.rows.size() && face.rows.at(face.selected).label == label)
        {
            return frame;
        }
        frame = ghost::stepped(editing, app::CompletionStep::next);
    }
    return frame;
}

// 通常モードの面: 行の種類・当たった字・選んでいる行の説明が frame に届き、選びを動かすと説明が
// 替わり、説明の無い行では欄が無い。本文の語は word。
void verify_face_path()
{
    Editing editing(ghost::lsp_settings(false));
    ghost::capable(editing, false, "int main() {}\ngustav\n");
    static_cast<void>(ghost::typed(editing, "gus"));
    static_cast<void>(ghost::opened(editing));
    const auto shown = ghost::answered(editing, described_items);
    const auto &face = face_of(shown);
    expect(face.rows.size() == 6 && face.rows.at(0).label == "gusher" &&
               kind_of(face, "gusher") == CompletionKind::snippet &&
               kind_of(face, "get_user_status") == CompletionKind::function &&
               kind_of(face, "GroupUserSet") == CompletionKind::type &&
               kind_of(face, "GUEST_SLOT") == CompletionKind::constant &&
               kind_of(face, "guess") == CompletionKind::word &&
               kind_of(face, "gustav") == CompletionKind::word,
           "each row carries the kind of its candidate and a buffer word is a word");
    bool hit = true;
    for (const auto &row : face.rows)
    {
        hit = hit && row.hits == core::completion_label_hits("gus", row.label) && !row.hits.empty();
    }
    expect(hit && face.rows.at(0).hits == span(0, 3),
           "each shown row carries the letters the query hit");
    expect(face.selected == 0 && face.note == nullptr,
           "a chosen row without detail or documentation shows no note");
    const auto described = chosen(editing, shown, "get_user_status");
    const auto note = face_of(described).note;
    expect(note != nullptr && note->signature == "fn(u32) -> Status" &&
               note->documentation == "Returns the status.\nlet s = get_user_status(1);" &&
               note->code == span(20, 47) && note->addition.empty(),
           "moving to a described row shows its signature and its documentation without the "
           "markdown marks, the fenced code marked as code");
    const auto made = editing.controller().completion_notes_made();
    const auto again = editing.controller().frame();
    expect(face_of(again).note == note && editing.controller().completion_notes_made() == made,
           "another frame passes the note it holds without making it again");
    const auto slot = chosen(editing, described, "GUEST_SLOT");
    const auto only = face_of(slot).note;
    expect(only != nullptr && only->signature.empty() && only->documentation == "A slot.",
           "a row with only documentation shows the note without a signature");
    const auto plain = chosen(editing, slot, "GroupUserSet");
    expect(face_of(plain).note == nullptr, "moving to a row without a note takes the note away");
}
[[nodiscard]] std::shared_ptr<const core::CompletionNoteText>
note_text(std::string detail, core::CompletionDocumentation documentation,
          std::vector<core::LspTextEdit> edits, core::Language language)
{
    core::CompletionEntry entry{};
    entry.detail = std::move(detail);
    entry.documentation = std::move(documentation);
    entry.additional_edits = std::move(edits);
    return core::completion_note_text(entry, language, core::DisplayLanguage::japanese);
}

// 答えが 500 件でも、整えるのは選んでいる行の 1 件だけ（答えの受け取りで全件を整えない）。選びを
// 動かすと次の 1 件だけを整える。
void verify_one_note_made()
{
    Editing editing(ghost::lsp_settings(false));
    ghost::capable(editing, false, "int main() {}\n");
    static_cast<void>(ghost::typed(editing, "gus"));
    static_cast<void>(ghost::opened(editing));
    std::string items = "[";
    for (std::size_t index = 0; index < core::lsp_completion_limit; ++index)
    {
        items += index == 0 ? "" : ",";
        items += R"({"label":"gus)" + std::to_string(index) + R"(","kind":3,"detail":"fn()",
            "documentation":
        {
            "kind" : "markdown", "value" : "**Doc** `)" + std::to_string(index) + R"(`"}})";
        }
        items += "]";
        const auto before = editing.controller().completion_notes_made();
        const auto shown = ghost::answered(editing, items);
        const auto after = editing.controller().completion_notes_made();
        expect(face_of(shown).total == core::lsp_completion_limit && after - before == 1 &&
                   face_of(shown).note != nullptr,
               "an answer of 500 items makes the note of the chosen row only");
        const auto next = ghost::stepped(editing, app::CompletionStep::next);
        expect(editing.controller().completion_notes_made() - after == 1 &&
                   face_of(next).note != nullptr && face_of(next).note != face_of(shown).note,
               "moving the choice makes the note of the next row only");
    }

    // 説明の欄の字の列: markdown の記号を落とし、署名を字句器で 1 回読み、追加の編集を 1 行にする。
    void verify_note_text()
    {
        const auto marked = note_text(
            "",
            core::CompletionDocumentation{
                "# Title\n**Bold** and _it_ and [a link](https://example.com) and ![img](x.png) "
                "with `code`\n\n| a | b |\n|---|---|\n| 1 | 2 |\n\n- item",
                true},
            {}, core::Language::plain);
        expect(marked != nullptr &&
                   marked->documentation == "Title\nBold and it and a link and [画像: img] with "
                                            "code\na  b\n1  2\n• item" &&
                   marked->code == span(52, 56),
               "markdown loses its marks: links keep their words, images their stand-in text, "
               "tables their cells, inline code is marked");
        const auto plain = note_text("", core::CompletionDocumentation{"**kept** `as is`", false},
                                     {}, core::Language::plain);
        expect(plain != nullptr && plain->documentation == "**kept** `as is`" &&
                   plain->code.empty(),
               "plain documentation is kept as it is");
        const auto rust = note_text("fn get(id: u32) -> Status", {}, {}, core::Language::rust);
        expect(rust != nullptr && !rust->signature_colors.empty() &&
                   rust->signature_colors.front().begin == core::Offset{0},
               "the signature is read once by the lexer of the document's language");
        expect(
            note_text("fn get(id: u32)", {}, {}, core::Language::plain)->signature_colors.empty(),
            "a language without a lexer leaves the signature in one color");
        const core::LspTextEdit import{{}, "use crate::users;\n"};
        const auto added = note_text("", {}, {import}, core::Language::plain);
        expect(added != nullptr &&
                   added->addition ==
                       core::ui_text_filled(core::UiMessage::completion_note_addition,
                                            core::DisplayLanguage::japanese, {"use crate::users;"}),
               "an additional edit becomes the last line of the note");
        expect(note_text("", {}, {}, core::Language::rust) == nullptr,
               "an entry with nothing to show has no note");
        const auto nul =
            note_text("", core::CompletionDocumentation{std::string("a\0b\0", 4), true}, {},
                      core::Language::plain);
        expect(nul != nullptr && nul->documentation == "ab",
               "NUL is dropped before the note is made");
        core::CompletionEntry snippet{};
        snippet.source = core::CompletionSource::user_snippet;
        snippet.detail = "Inserts a for loop";
        const auto described = core::completion_note_text(snippet, core::Language::rust,
                                                          core::DisplayLanguage::japanese);
        expect(described != nullptr && described->signature.empty() &&
                   described->documentation == "Inserts a for loop",
               "a user snippet's description is shown as the note's text, not as a signature");
        snippet.detail.clear();
        expect(core::completion_note_text(snippet, core::Language::rust,
                                          core::DisplayLanguage::japanese) == nullptr,
               "a user snippet with only a name shows no note");
    }
} // namespace

void verify_completion_kinds()
{
    verify_kind_table();
    verify_label_hits();
    verify_note_places();
    verify_note_clear();
    verify_note_text();
    verify_face_path();
    verify_one_note_made();
}

namespace
{
// 1 つの項目の答えの `documentation`（読めなければ印の文）。
[[nodiscard]] core::CompletionDocumentation documentation_read(std::string_view body)
{
    const auto value = core::parse_json(body);
    if (!value.has_value())
    {
        return core::CompletionDocumentation{"<unparsed>", false};
    }
    const auto list = core::lsp_completion_items(value.value());
    return list.has_value() && list.value().items.size() == 1
               ? list.value().items.front().documentation
               : core::CompletionDocumentation{"<none>", false};
}

// `detail` は上限で切る。
void verify_detail_limit()
{
    const std::string long_detail(600, 'x');
    const auto detail_size = [&]() -> std::size_t
    {
        const auto value = core::parse_json(R"([{"label":"a","detail":")" + long_detail + R"("}])");
        if (!value.has_value())
        {
            return 0;
        }
        const auto list = core::lsp_completion_items(value.value());
        return list.has_value() && list.value().items.size() == 1
                   ? list.value().items.front().detail.size()
                   : 0;
    }();
    expect(detail_size == core::lsp_completion_detail_byte_limit,
           "a long detail is cut at its limit");
}
} // namespace

// --lsp-answers: 補完の項目の `documentation`（文字列は平文・MarkupContent の markdown は囲みの行
// を外す・前後の空行を落とす・崩れた形は空）。
void verify_completion_documentation_reading()
{
    const auto text = [](std::string_view body) { return documentation_read(body).text; };
    expect(documentation_read(R"([{"label":"a","documentation":"```\nkept\n```"}])").text ==
                   "```\nkept\n```" &&
               !documentation_read(R"([{"label":"a","documentation":"x"}])").markdown,
           "a plain string documentation is kept as it is and is not markdown");
    const auto markdown = documentation_read(
        R"([{"label":"a","documentation":{"kind":"markdown","value":"\nOne.\n```c\nint a;\n```\n\n"}}])");
    expect(markdown.markdown && markdown.text == "One.\n```c\nint a;\n```",
           "markdown documentation keeps its fences for the note and drops the blank lines "
           "around it");
    expect(text(R"([{"label":"a","documentation":{"kind":"plaintext","value":"```x"}}])") ==
                   "```x" &&
               !documentation_read(
                    R"([{"label":"a","documentation":{"kind":"plaintext","value":"x"}}])")
                    .markdown,
           "plaintext markup keeps fence-like lines and is not markdown");
    expect(text(R"([{"label":"a"}])").empty() &&
               text(R"([{"label":"a","documentation":3}])").empty() &&
               text(R"([{"label":"a","documentation":{"kind":"markdown"}}])").empty(),
           "a missing or malformed documentation is empty");
    verify_detail_limit();
}
} // namespace nenenib::tests
