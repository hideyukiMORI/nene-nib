#include "ExTabCommand.hpp"

#include "DisplayText.hpp"
#include "ExDocumentPath.hpp"
#include "ExFailure.hpp"
#include "ExTabMove.hpp"
#include "ExTabMoveBy.hpp"
#include "ExTabName.hpp"
#include "ExTabRequest.hpp"
#include "ExTabVerb.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace nenenib::core
{
namespace
{
// タブの命令の名前の表（ADR 0057 の決定 4・CPP-012）。省略は Vim 9.1 の実測のとおり「最短の形
// から完全な形までの前方一致」で、`tabne` は tabnext（tabnew は完全一致だけ）。`tab` `tabf`
// `tabfi`（`:tabfind`）はどの行にも当たらず、今までどおり unknown_command になる。
constexpr std::array<ExTabName, 12> tab_names{{{"tabnext", 4, ExTabVerb::next},
                                               {"tabprevious", 4, ExTabVerb::previous},
                                               {"tabNext", 4, ExTabVerb::previous},
                                               {"tabnew", 6, ExTabVerb::open},
                                               {"tabedit", 4, ExTabVerb::open},
                                               {"tabclose", 4, ExTabVerb::close},
                                               {"tabs", 4, ExTabVerb::list},
                                               {"tabfirst", 6, ExTabVerb::first},
                                               {"tabrewind", 4, ExTabVerb::first},
                                               {"tablast", 4, ExTabVerb::last},
                                               {"tabonly", 4, ExTabVerb::only},
                                               {"tabmove", 4, ExTabVerb::move}}};

// タブに写すバッファの命令の名前の表（#2191 の決め 3）。Nib は 1 文書 = 1 タブなので、バッファの
// 次・前・最初・最後はタブの帯の順へ、`:bdelete` は今のタブを閉じる、`:enew` は無題の新しいタブ。
// `:b {N}` `:ls` `:buffers` は今までどおりタブの一覧の面（palette_command）。
constexpr std::array<ExTabName, 8> buffer_names{{{"bnext", 2, ExTabVerb::next},
                                                 {"bNext", 2, ExTabVerb::previous},
                                                 {"bprevious", 2, ExTabVerb::previous},
                                                 {"bfirst", 2, ExTabVerb::first},
                                                 {"brewind", 2, ExTabVerb::first},
                                                 {"blast", 2, ExTabVerb::last},
                                                 {"bdelete", 2, ExTabVerb::delete_buffer},
                                                 {"enew", 3, ExTabVerb::open}}};

using ExTabResult = std::expected<ExResult, ExEvaluationFailure>;

[[nodiscard]] bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

[[nodiscard]] std::size_t letters_of(std::string_view text) noexcept
{
    std::size_t length = 0;
    while (length < text.size() && is_letter(text[length]))
    {
        ++length;
    }
    return length;
}

[[nodiscard]] std::string_view trimmed_blanks(std::string_view text) noexcept
{
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t'))
    {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t'))
    {
        text.remove_suffix(1);
    }
    return text;
}

[[nodiscard]] std::optional<ExTabName> row_in(std::span<const ExTabName> rows,
                                              std::string_view name) noexcept
{
    for (const ExTabName &row : rows)
    {
        if (name.size() >= row.shortest && row.name.starts_with(name))
        {
            return row;
        }
    }
    return std::nullopt;
}

// 10 進の数 1 つだけ（符号・空白・数でない字・大きすぎる数は値なし）。
[[nodiscard]] std::optional<std::size_t> decimal(std::string_view text) noexcept
{
    std::size_t number = 0;
    const char *const last = text.data() + text.size();
    const auto [end, error] = std::from_chars(text.data(), last, number);
    if (text.empty() || error != std::errc{} || end != last)
    {
        return std::nullopt;
    }
    return number;
}

[[nodiscard]] ExTabResult answered(const ExTabName &row, ExTabRequest request)
{
    return ExResult{std::nullopt, std::nullopt, std::nullopt, DisplayText::parse(row.name).value(),
                    std::move(request)};
}

// `:tabnext` `:tabprevious` `:bprevious` の引数。空か 10 進の数 1 つだけを受け、ほかの形（`+1`
// `-1` `$`・数でない文字・大きすぎる数）は受けない（決定 4）。
[[nodiscard]] ExTabResult counted(const ExTabName &row, std::string_view argument)
{
    if (argument.empty())
    {
        return answered(row, ExTabRequest{row.verb, std::nullopt});
    }
    const auto number = decimal(argument);
    if (!number.has_value())
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return answered(row, ExTabRequest{row.verb, number});
}

// `:tabmove` の引数（Vim 9.1 の実測）。空と `$` は末尾、`+` `-` は 1 つ、`+N` `-N` は N 個、`N` は
// N 番目の後ろ。`#`（最後に使ったタブの後ろ）は Nib がまだ受けない。読めない形は move を値なしの
// まま controller へ渡し、E475 で断る（`:tabmove x` `:tabmove + 1`）。
[[nodiscard]] std::optional<ExTabMove> relative_move_of(ExTabMoveBy by,
                                                        std::string_view rest) noexcept
{
    const auto number = rest.empty() ? std::optional<std::size_t>{1} : decimal(rest);
    return number.has_value() ? std::optional{ExTabMove{by, number.value()}} : std::nullopt;
}

[[nodiscard]] std::optional<ExTabMove> tab_move_of(std::string_view argument) noexcept
{
    if (argument.empty() || argument == "$")
    {
        return ExTabMove{ExTabMoveBy::last, 0};
    }
    if (argument.front() == '+' || argument.front() == '-')
    {
        return relative_move_of(argument.front() == '+' ? ExTabMoveBy::right : ExTabMoveBy::left,
                                argument.substr(1));
    }
    const auto number = decimal(argument);
    return number.has_value() ? std::optional{ExTabMove{ExTabMoveBy::after, number.value()}}
                              : std::nullopt;
}

[[nodiscard]] ExTabResult moved(const ExTabName &row, bool bang, std::string_view argument)
{
    if (bang)
    {
        return std::unexpected(ExFailure::no_bang_allowed);
    }
    if (argument == "#")
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    ExTabRequest request{row.verb, std::nullopt};
    request.move = tab_move_of(argument);
    request.argument = std::string(argument);
    return answered(row, std::move(request));
}

// `:tabnew {file}` `:tabedit {file}`（#2191 の決め 1）。名前が無ければ無題の新しいタブ。`!` は
// 受けて形を変えない（今の文書を捨てる命令ではない）。名前に続く空白でない字は受けない。
[[nodiscard]] ExTabResult opened(const ExTabName &row, std::string_view suffix,
                                 std::string_view argument)
{
    if (argument.empty())
    {
        return answered(row, ExTabRequest{row.verb, std::nullopt});
    }
    if (!suffix.starts_with(' ') && !suffix.starts_with('\t'))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    auto path = ex_document_path(argument);
    if (!path)
    {
        return std::unexpected(path.error());
    }
    ExTabRequest request{row.verb, std::nullopt};
    request.path = std::move(path).value();
    return answered(row, std::move(request));
}

// 引数を取らない命令。Vim が引数を断る形は E488、`!` を断る形は E477。
[[nodiscard]] ExTabResult bare(const ExTabName &row, ExTabRequest request,
                               std::string_view argument)
{
    if (!argument.empty())
    {
        return std::unexpected(ExFailure::trailing_characters);
    }
    return answered(row, std::move(request));
}

// タブの命令の引数（決定 4 と #2191）。
[[nodiscard]] ExTabResult tab_result(const ExTabName &row, bool bang, std::string_view suffix,
                                     std::string_view argument)
{
    switch (row.verb)
    {
    case ExTabVerb::open:
        return opened(row, suffix, argument);
    case ExTabVerb::move:
        return moved(row, bang, argument);
    case ExTabVerb::first:
    case ExTabVerb::last:
        return bang ? std::unexpected(ExFailure::no_bang_allowed)
                    : bare(row, ExTabRequest{row.verb, std::nullopt}, argument);
    case ExTabVerb::only:
    {
        ExTabRequest request{row.verb, std::nullopt};
        request.forced = bang;
        return argument.empty() ? answered(row, std::move(request))
                                : std::unexpected(ExFailure::unsupported_argument);
    }
    case ExTabVerb::next:
    case ExTabVerb::previous:
        return bang ? std::unexpected(ExFailure::unsupported_argument) : counted(row, argument);
    case ExTabVerb::close:
    case ExTabVerb::list:
    case ExTabVerb::delete_buffer:
        break;
    }
    if (bang || !argument.empty())
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return answered(row, ExTabRequest{row.verb, std::nullopt});
}

// バッファの命令の引数（#2191 の決め 3）。`!` はどれも受ける（Nib はタブを切り替えても今の文書を
// 捨てない）。`:bnext N` は Vim では N 回進むが `:tabnext N` は N 番目なので、まだ受けない。
// `:bprevious N` は N 回戻るので `:tabprevious N` と同じ。`:bdelete {名前・番号}` も受けない。
[[nodiscard]] ExTabResult buffer_result(const ExTabName &row, bool bang, std::string_view argument)
{
    switch (row.verb)
    {
    case ExTabVerb::previous:
        return counted(row, argument);
    case ExTabVerb::first:
    case ExTabVerb::last:
    case ExTabVerb::open:
        return bare(row, ExTabRequest{row.verb, std::nullopt}, argument);
    case ExTabVerb::delete_buffer:
    {
        ExTabRequest request{row.verb, std::nullopt};
        request.forced = bang;
        return argument.empty() ? answered(row, std::move(request))
                                : std::unexpected(ExFailure::unsupported_argument);
    }
    case ExTabVerb::next:
    case ExTabVerb::close:
    case ExTabVerb::list:
    case ExTabVerb::only:
    case ExTabVerb::move:
        break;
    }
    return argument.empty() ? answered(row, ExTabRequest{row.verb, std::nullopt})
                            : std::unexpected(ExFailure::unsupported_argument);
}
} // namespace

std::optional<std::expected<ExResult, ExEvaluationFailure>> tab_command(std::string_view text)
{
    const std::size_t letters = letters_of(text);
    const auto name = text.substr(0, letters);
    const auto tab = row_in(tab_names, name);
    const auto buffer = tab.has_value() ? std::nullopt : row_in(buffer_names, name);
    if (!tab.has_value() && !buffer.has_value())
    {
        return std::nullopt;
    }
    auto suffix = text.substr(letters);
    const bool bang = suffix.starts_with('!');
    if (bang)
    {
        suffix.remove_prefix(1);
    }
    const auto argument = trimmed_blanks(suffix);
    return tab.has_value() ? tab_result(tab.value(), bang, suffix, argument)
                           : buffer_result(buffer.value(), bang, argument);
}

bool ex_tab_takes_no_range(std::string_view text) noexcept
{
    const auto name = text.substr(0, letters_of(text));
    const auto tab = row_in(tab_names, name);
    if (tab.has_value())
    {
        return tab.value().verb == ExTabVerb::first || tab.value().verb == ExTabVerb::last;
    }
    const auto buffer = row_in(buffer_names, name);
    return buffer.has_value() &&
           (buffer.value().verb == ExTabVerb::first || buffer.value().verb == ExTabVerb::last ||
            buffer.value().verb == ExTabVerb::open);
}
} // namespace nenenib::core
