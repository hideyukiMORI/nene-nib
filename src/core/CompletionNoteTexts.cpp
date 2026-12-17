#include "CompletionNoteTexts.hpp"

#include "CompletionSource.hpp"
#include "MarkdownDocument.hpp"
#include "MarkdownParse.hpp"
#include "MarkdownStop.hpp"
#include "Offset.hpp"
#include "PreviewBlock.hpp"
#include "PreviewBlockKind.hpp"
#include "PreviewCodeColors.hpp"
#include "PreviewSpan.hpp"
#include "PreviewStyle.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "Utf8.hpp"

#include <string_view>

namespace nenenib::core
{
namespace
{
using PlainText = std::pair<std::string, std::vector<OffsetRange>>;

// 要素を平文に出すか（水平線・HTML のブロック・front matter は出さない）。
[[nodiscard]] bool shown_block(PreviewBlockKind kind) noexcept
{
    switch (kind)
    {
    case PreviewBlockKind::paragraph:
    case PreviewBlockKind::heading:
    case PreviewBlockKind::code:
    case PreviewBlockKind::list_item:
    case PreviewBlockKind::table_row:
        return true;
    case PreviewBlockKind::html:
    case PreviewBlockKind::rule:
    case PreviewBlockKind::front_matter:
        return false;
    }
    return false;
}

// 末尾の改行を落とした要素の文。
[[nodiscard]] std::string_view trimmed_text(const PreviewBlock &block) noexcept
{
    std::string_view text = block.text;
    while (!text.empty() && text.back() == '\n')
    {
        text.remove_suffix(1);
    }
    return text;
}

// 表の行は升の間（Tab）を空白 2 つにする（行内の装飾の位置は読まない）。
void append_table_row(std::string &out, std::string_view text)
{
    for (const char value : text)
    {
        if (value == '\t')
        {
            out.append("  ");
            continue;
        }
        out.push_back(value);
    }
}

void append_block(PlainText &plain, const PreviewBlock &block)
{
    auto &[out, code] = plain;
    if (!out.empty())
    {
        out.push_back('\n');
    }
    if (!block.marker.empty())
    {
        out.append(block.marker);
        out.push_back(' ');
    }
    const std::size_t base = out.size();
    const std::string_view text = trimmed_text(block);
    if (block.kind == PreviewBlockKind::table_row)
    {
        append_table_row(out, text);
        return;
    }
    out.append(text);
    if (block.kind == PreviewBlockKind::code)
    {
        code.push_back(OffsetRange{Offset{base}, Offset{out.size()}});
        return;
    }
    for (const PreviewSpan &span : block.spans)
    {
        if (span.style == PreviewStyle::code && span.end.value <= text.size())
        {
            code.push_back(
                OffsetRange{Offset{base + span.begin.value}, Offset{base + span.end.value}});
        }
    }
}

// 空白とタブを前後から落とす。
[[nodiscard]] std::string_view stripped(std::string_view line) noexcept
{
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t' || line.front() == '\r'))
    {
        line.remove_prefix(1);
    }
    while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r'))
    {
        line.remove_suffix(1);
    }
    return line;
}

void append_lines_of(std::string &out, std::string_view text)
{
    std::size_t start = 0;
    while (start <= text.size())
    {
        std::size_t end = start;
        while (end < text.size() && text[end] != '\n')
        {
            ++end;
        }
        const std::string_view line = stripped(text.substr(start, end - start));
        if (!line.empty())
        {
            out.append(out.empty() ? "" : " ");
            out.append(line);
        }
        start = end + 1U;
    }
}

// NUL を落とした写し（markdown の読みが置き換えの字で 3 倍に膨らませない）。
[[nodiscard]] std::string without_nul(std::string_view text)
{
    std::string kept;
    kept.reserve(text.size());
    for (const char value : text)
    {
        if (value != '\0')
        {
            kept.push_back(value);
        }
    }
    return kept;
}

// 署名の色の区間（署名が 1 つの切れに収まるときだけ・字句器の無い言語は空）。
[[nodiscard]] std::vector<PreviewCodeColor> signature_colors(std::string_view signature,
                                                             Language language)
{
    const std::vector<std::size_t> starts = preview_code_piece_starts(signature);
    if (signature.empty() || starts.size() != 1U)
    {
        return {};
    }
    auto colors = preview_code_piece_colors(language, signature, starts);
    return colors.empty() ? std::vector<PreviewCodeColor>{}
                          : colors.front().value_or(std::vector<PreviewCodeColor>{});
}
} // namespace

PlainText completion_plain_documentation(const CompletionDocumentation &documentation,
                                         DisplayLanguage language)
{
    if (!documentation.markdown || documentation.text.empty())
    {
        return PlainText{documentation.text, {}};
    }
    const auto parsed = parse_markdown(documentation.text, MarkdownStop::never(), language);
    if (!parsed.has_value())
    {
        return PlainText{documentation.text, {}};
    }
    PlainText plain;
    for (const PreviewBlock &block : parsed.value().blocks)
    {
        if (shown_block(block.kind))
        {
            append_block(plain, block);
        }
    }
    return plain;
}

std::string completion_addition_text(const std::vector<LspTextEdit> &edits)
{
    std::string out;
    for (const LspTextEdit &edit : edits)
    {
        append_lines_of(out, edit.new_text);
    }
    if (out.size() > completion_addition_byte_limit)
    {
        out.resize(
            whole_code_points(std::string_view{out}.substr(0, completion_addition_byte_limit)));
    }
    return out;
}

std::shared_ptr<const CompletionNoteText>
completion_note_text(const CompletionEntry &entry, Language language, DisplayLanguage shown)
{
    // 自分で登録するスニペットの detail は説明の文（署名ではない・平文）。
    const bool described = entry.source == CompletionSource::user_snippet;
    const std::string signature = described ? std::string{} : without_nul(entry.detail);
    const CompletionDocumentation source =
        described ? CompletionDocumentation{without_nul(entry.detail), false}
                  : CompletionDocumentation{without_nul(entry.documentation.text),
                                            entry.documentation.markdown};
    auto [documentation, code] = completion_plain_documentation(source, shown);
    const std::string addition = completion_addition_text(entry.additional_edits);
    if (signature.empty() && documentation.empty() && addition.empty())
    {
        return nullptr;
    }
    return std::make_shared<const CompletionNoteText>(CompletionNoteText{
        .signature = signature,
        .signature_colors = signature_colors(signature, language),
        .documentation = std::move(documentation),
        .code = std::move(code),
        .addition = addition.empty()
                        ? std::string{}
                        : ui_text_filled(UiMessage::completion_note_addition, shown, {addition})});
}
} // namespace nenenib::core
