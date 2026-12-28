#include "ExLineCommand.hpp"

#include "ExAddress.hpp"
#include "ExAddressBase.hpp"
#include "ExDocumentPath.hpp"
#include "ExRange.hpp"
#include "ExSortCommand.hpp"
#include "ExSubstituteCommand.hpp"
#include "VirtualColumn.hpp"

#include <charconv>
#include <cstddef>
#include <limits>
#include <string>
#include <system_error>
#include <utility>

namespace nenenib::core
{
namespace
{
constexpr std::string_view delete_name = "delete";
constexpr std::string_view yank_name = "yank";
constexpr std::string_view global_name = "global";
constexpr std::string_view vglobal_name = "vglobal";
constexpr std::string_view move_name = "move";
constexpr std::string_view copy_name = "copy";
constexpr std::string_view join_name = "join";
constexpr std::string_view put_name = "put";
constexpr std::string_view retab_name = "retab";
constexpr std::string_view mark_name = "mark";
constexpr std::string_view goto_name = "goto";
constexpr std::string_view center_name = "center";
constexpr std::string_view left_name = "left";
constexpr std::string_view right_name = "right";
constexpr std::string_view read_name = "read";
// Vim の setmark_pos が受ける英数字の外の名前（`:k` `:mark`・`"` は注釈なのでここへ来ない）。
constexpr std::string_view mark_marks = "'`[]<>";
// `:ce` `:ri` の幅の既定（Vim の ex_align・'textwidth' と 'wrapmargin' が 0 のとき）。
constexpr std::size_t default_align_width = 80;
// `:pu` の最短の名前の長さ（`:p` は print）。
constexpr std::size_t two_letters = 2;
// `:ret` の最短の名前の長さ（`:re` は read・`:r` も read）。
constexpr std::size_t three_letters = 3;
// 書けるレジスタの名前のうち英字の外のもの（Vim の valid_yank_reg の writing・`"` は注釈・
// 数字は回数）。
constexpr std::string_view register_marks = "-_+*";
// `:pu` が読むレジスタの英数字の外の名前（Vim の valid_yank_reg の reading・`:` は最後の Ex の行・
// #2192・`/` は最後の検索と `%` は文書の名前・#769）。数字は回数ではなくレジスタ（`:put` は
// EX_COUNT を持たない）。
constexpr std::string_view put_marks = "-_+*:/%";
// Vim が読めて Nib の `:pu` がまだ読まないレジスタ（`.` は Vim の do_put が挿入として流し直す）。
// `#` と式の `=` も同じ。
constexpr std::string_view unread_marks = ".#=";
// `:m` `:t` の番地の後ろで Nib がまだ読まない続き（`\` の知らない番地・`|` の後ろの命令）。
constexpr std::string_view unread_address_marks = "\\|";
// 表示のフラグ（Vim の get_flags・`:j l` は行を表示する）。Nib はまだ表示しない。
constexpr std::string_view print_flags = "lp#";

[[nodiscard]] bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

[[nodiscard]] bool is_digit(char letter) noexcept
{
    return letter >= '0' && letter <= '9';
}

// letter が set の 1 文字か（STL の検索は core の外へ memchr を出すので歩く・ARC-003）。
[[nodiscard]] bool one_of(std::string_view set, char letter) noexcept
{
    for (const char entry : set)
    {
        if (entry == letter)
        {
            return true;
        }
    }
    return false;
}

[[nodiscard]] std::string_view skipped_white(std::string_view text) noexcept
{
    std::size_t first = 0;
    while (first < text.size() && (text[first] == ' ' || text[first] == '\t'))
    {
        ++first;
    }
    return text.substr(first);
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

// name が full の省略（1 文字以上の頭）か。
[[nodiscard]] bool abbreviates(std::string_view full, std::string_view name) noexcept
{
    return !name.empty() && full.starts_with(name);
}

// `:dl` `:dp` `:dell` `:deletep` …（Vim の find_ex_command の特例・`:d` に表示のフラグが付く）。
[[nodiscard]] bool flagged_delete(std::string_view name) noexcept
{
    return name.size() >= 2 && (name.back() == 'l' || name.back() == 'p') &&
           abbreviates(delete_name, name.substr(0, name.size() - 1));
}

// 回数（先頭の数字・大きすぎれば size_t の最大）と、その長さ。
[[nodiscard]] std::pair<std::optional<std::size_t>, std::size_t>
count_read(std::string_view text) noexcept
{
    std::size_t digits = 0;
    while (digits < text.size() && is_digit(text[digits]))
    {
        ++digits;
    }
    if (digits == 0)
    {
        return {std::nullopt, 0};
    }
    std::size_t count = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + digits, count);
    return {parsed.ec == std::errc{} ? count : std::numeric_limits<std::size_t>::max(), digits};
}

// レジスタの名前（Vim の do_one_cmd の EX_REGSTR）。数字は回数なので読まない。読んだ名前と残り。
[[nodiscard]] std::expected<std::pair<std::optional<char>, std::string_view>, ExFailure>
register_read(std::string_view text) noexcept
{
    if (text.empty() || is_digit(text.front()))
    {
        return std::pair{std::optional<char>{}, text};
    }
    const char name = text.front();
    if (name == '#')
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    if (!is_letter(name) && !one_of(register_marks, name))
    {
        return std::pair{std::optional<char>{}, text};
    }
    return std::pair{std::optional<char>{name}, skipped_white(text.substr(1))};
}

// レジスタと回数の後ろ（Vim の do_one_cmd の separate_nextcmd）。空と注釈（`"`）は受け、`|`
// の後ろの 命令は Nib ではまだ流さない。
[[nodiscard]] std::optional<ExFailure> trailing_failure(std::string_view text) noexcept
{
    if (text.empty() || text.front() == '"')
    {
        return std::nullopt;
    }
    return text.front() == '|' ? ExFailure::unsupported_argument : ExFailure::trailing_characters;
}

// `:d` `:y` の引数（名前と `!` の後ろ）。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> lines_argument(std::string_view text,
                                                                      ExLineVerb verb)
{
    if (text.starts_with('!'))
    {
        return std::unexpected(ExFailure::no_bang_allowed);
    }
    const auto named = register_read(skipped_white(text));
    if (!named)
    {
        return std::unexpected(named.error());
    }
    ExLinesRequest request{std::nullopt, verb, named.value().first, std::nullopt};
    const std::string_view rest = named.value().second;
    const auto [count, digits] = count_read(rest);
    request.count = count;
    const auto failure = trailing_failure(skipped_white(rest.substr(digits)));
    if (failure.has_value())
    {
        return std::unexpected(failure.value());
    }
    return request;
}

// 回数の後ろ（`:j` `:>` `:<`・Vim の do_one_cmd の EX_FLAGS と separate_nextcmd）。空と注釈は受け、
// 表示のフラグ（`:j l`）と `|` の後ろの命令は Nib ではまだ受けない。ほかは E488。
[[nodiscard]] std::optional<ExFailure> flagged_trailing(std::string_view text) noexcept
{
    if (!text.empty() && one_of(print_flags, text.front()))
    {
        return ExFailure::unsupported_argument;
    }
    return trailing_failure(text);
}

// 回数とその後ろ（`:j` `:>` `:<`）を request に読む。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> counted_argument(std::string_view text,
                                                                        ExLinesRequest request)
{
    const std::string_view rest = skipped_white(text);
    const auto [count, digits] = count_read(rest);
    request.count = count;
    const auto failure = flagged_trailing(skipped_white(rest.substr(digits)));
    if (failure.has_value())
    {
        return std::unexpected(failure.value());
    }
    return request;
}

// `:m` `:t` `:co` の引数（名前の後ろ・Vim の ex_copymove の get_address）。番地は 1 つで、無ければ
// 値なしのまま（engine が E16）。番地の後ろは Vim と同じく読み捨てる（Vim は EX_EXTRA で余りを
// 問わない・`:2m0x` は動く・実測）が、`\` の知らない番地（E10）と `|` の後ろの命令は Nib
// がまだ受けない。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> destination_argument(std::string_view text,
                                                                            ExLineVerb verb)
{
    if (text.starts_with('!'))
    {
        return std::unexpected(ExFailure::no_bang_allowed);
    }
    const std::string_view argument = skipped_white(text);
    auto [destination, length] = parsed_ex_range(argument);
    const std::string_view rest = skipped_white(argument.substr(length));
    if (destination.addresses.size() > 1 ||
        (!rest.empty() && one_of(unread_address_marks, rest.front())))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    ExLinesRequest request{std::nullopt, verb, std::nullopt, std::nullopt};
    if (!destination.addresses.empty())
    {
        request.destination = std::move(destination);
    }
    return request;
}

// `:j[oin][!] [count]`（Vim の ex_join）。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> join_argument(std::string_view text)
{
    ExLinesRequest request{std::nullopt, ExLineVerb::join_lines, std::nullopt, std::nullopt};
    request.bang = text.starts_with('!');
    return counted_argument(text.substr(request.bang ? 1 : 0), request);
}

// `:>` `:<` の名前から後ろ（Vim の do_one_cmd: 名前の後ろの空白を 1 回だけ飛ばし、そこから空白を
// 挟まない同じ文字の続きを段に数える（`:> >` `:> >>` は 2 段と 3 段、`:> > >` `:>> >` は E488・
// 実測・#2193 のレビュー m1）・`!` は名前の直後だけ E477）。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> shift_argument(std::string_view text)
{
    const char letter = text.front();
    if (text.size() > 1 && text[1] == '!')
    {
        return std::unexpected(ExFailure::no_bang_allowed);
    }
    ExLinesRequest request{std::nullopt,
                           letter == '>' ? ExLineVerb::shift_right : ExLineVerb::shift_left,
                           std::nullopt, std::nullopt};
    request.amount = 1;
    std::string_view rest = skipped_white(text.substr(1));
    while (rest.starts_with(letter))
    {
        ++request.amount;
        rest.remove_prefix(1);
    }
    return counted_argument(rest, request);
}

// `:pu` の読むレジスタ（Vim の do_one_cmd の EX_REGSTR・reading）。読んだ名前と残り。`"` は注釈。
[[nodiscard]] std::expected<std::pair<std::optional<char>, std::string_view>, ExFailure>
put_register_read(std::string_view text) noexcept
{
    if (text.empty() || text.front() == '"')
    {
        return std::pair{std::optional<char>{}, text};
    }
    const char name = text.front();
    if (one_of(unread_marks, name))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    if (!is_letter(name) && !is_digit(name) && !one_of(put_marks, name))
    {
        return std::pair{std::optional<char>{}, text};
    }
    return std::pair{std::optional<char>{name}, skipped_white(text.substr(1))};
}

// `:pu[t][!] [x]`（Vim の ex_put）。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> put_argument(std::string_view text)
{
    ExLinesRequest request{std::nullopt, ExLineVerb::put_lines, std::nullopt, std::nullopt};
    request.bang = text.starts_with('!');
    const auto named = put_register_read(skipped_white(text.substr(request.bang ? 1 : 0)));
    if (!named)
    {
        return std::unexpected(named.error());
    }
    request.register_name = named.value().first;
    const auto failure = trailing_failure(named.value().second);
    if (failure.has_value())
    {
        return std::unexpected(failure.value());
    }
    return request;
}

// `:ret[ab][!] [N]`（Vim の ex_retab・#2231）。N は作り直す Tab の幅で、文書の tabstop も
// N になる（#2463・0 は今の幅のまま）。幅の列（`4,8`・Vim の 'vartabstop'）は Nib に無いので
// unsupported_argument。数でない値（`-1` `x` `8x`）と 10000 以上は invalid_argument（Vim は E487 と
// E475）。
// 後ろは注釈を受け、`|` の後ろの命令は Nib ではまだ流さない。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> retab_argument(std::string_view text)
{
    ExLinesRequest request{std::nullopt, ExLineVerb::retab_lines, std::nullopt, std::nullopt};
    request.bang = text.starts_with('!');
    const std::string_view rest = skipped_white(text.substr(request.bang ? 1 : 0));
    const auto [width, digits] = count_read(rest);
    const std::string_view after = rest.substr(digits);
    if (digits > 0 && after.starts_with(','))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    const std::string_view tail = skipped_white(after);
    if (!tail.empty() && tail.front() != '"' && tail.front() != '|')
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    if (width.has_value() && width.value() != 0)
    {
        request.tab_stop = TabStop::of(width.value());
        if (!request.tab_stop.has_value())
        {
            return std::unexpected(ExFailure::invalid_argument);
        }
    }
    const auto failure = trailing_failure(tail);
    if (failure.has_value())
    {
        return std::unexpected(failure.value());
    }
    return request;
}

// 引数を注釈（`"`）の前で切る（Vim の separate_nextcmd）。`|` の後ろの命令は Nib ではまだ流さない
// ので値なし。末尾の空白も落とす（Vim の del_trailing_spaces）。
[[nodiscard]] std::optional<std::string_view>
argument_before_comment(std::string_view text) noexcept
{
    std::size_t end = 0;
    while (end < text.size() && text[end] != '"')
    {
        if (text[end] == '|')
        {
            return std::nullopt;
        }
        ++end;
    }
    while (end > 0 && (text[end - 1] == ' ' || text[end - 1] == '\t'))
    {
        --end;
    }
    return text.substr(0, end);
}

// `:k{x}` `:ma[rk] {x}` の引数（Vim の ex_mark）。名前が無ければ E471、2 文字以上は E488、マークに
// ならない字は E191。名前が置けるかは engine の vim_mark_set（`m` と同じ 1 本）が決める。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> mark_argument(std::string_view text)
{
    if (text.starts_with('!'))
    {
        return std::unexpected(ExFailure::no_bang_allowed);
    }
    const auto argument = argument_before_comment(skipped_white(text));
    if (!argument.has_value())
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    const std::string_view name = argument.value();
    if (name.empty())
    {
        return std::unexpected(ExFailure::argument_required);
    }
    if (name.size() > 1)
    {
        return std::unexpected(ExFailure::trailing_characters);
    }
    const char letter = name.front();
    if (!is_letter(letter) && !is_digit(letter) && !one_of(mark_marks, letter))
    {
        return std::unexpected(ExFailure::mark_name_invalid);
    }
    ExLinesRequest request{std::nullopt, ExLineVerb::mark_line, std::nullopt, std::nullopt};
    request.mark = letter;
    return request;
}

// `:go[to] [count]`（Vim の ex_goto・EX_COUNT）。回数が無ければ値なし（範囲の最後の番地か 1・
// engine）。0 は engine が E939 で断る。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> goto_argument(std::string_view text)
{
    if (text.starts_with('!'))
    {
        return std::unexpected(ExFailure::no_bang_allowed);
    }
    const std::string_view rest = skipped_white(text);
    const auto [count, digits] = count_read(rest);
    const auto failure = trailing_failure(skipped_white(rest.substr(digits)));
    if (failure.has_value())
    {
        return std::unexpected(failure.value());
    }
    return ExLinesRequest{std::nullopt, ExLineVerb::goto_byte, std::nullopt, count};
}

// C の atoi と同じ読み（先頭の空白・符号・数字・続きは読み捨てる）。負かと大きさ（size_t
// の最大に飽和）。
[[nodiscard]] std::pair<bool, std::size_t> atoi_read(std::string_view text) noexcept
{
    const std::string_view rest = skipped_white(text);
    const bool negative = rest.starts_with('-');
    const std::size_t sign = rest.starts_with('-') || rest.starts_with('+') ? 1 : 0;
    const auto count = count_read(rest.substr(sign)).first;
    return {negative, count.value_or(0)};
}

// `:ce [width]` `:ri [width]` `:le [indent]` の引数（Vim の ex_align・EX_EXTRA なので数の後ろは
// 読み捨てる・`:ce 10x` は 10・`:ce x` は 0・実測）。`:ce` `:ri` の 0 以下は 80、`:le` の負は 0。
[[nodiscard]] std::expected<ExLinesRequest, ExFailure> align_argument(std::string_view text,
                                                                      ExLineVerb verb)
{
    if (text.starts_with('!'))
    {
        return std::unexpected(ExFailure::no_bang_allowed);
    }
    const auto argument = argument_before_comment(text);
    if (!argument.has_value())
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    const auto [negative, value] = atoi_read(argument.value());
    ExLinesRequest request{std::nullopt, verb, std::nullopt, std::nullopt};
    if (verb == ExLineVerb::left_lines)
    {
        request.columns = negative ? 0 : value;
    }
    else
    {
        request.columns = negative || value == 0 ? default_align_width : value;
    }
    return request;
}

// `:ma` `:go` `:ce` `:le` `:ri`（#2320・どれも 2 文字から・`:m` は move・`:g` は global・`:c` は
// change・`:l` は list・`:r` は read）。どれでもなければ値なし。
[[nodiscard]] std::optional<std::expected<ExLinesRequest, ExFailure>>
placing_command(std::string_view rest, std::string_view name)
{
    if (name.size() < two_letters)
    {
        return std::nullopt;
    }
    if (abbreviates(mark_name, name))
    {
        return mark_argument(rest);
    }
    if (abbreviates(goto_name, name))
    {
        return goto_argument(rest);
    }
    if (abbreviates(center_name, name))
    {
        return align_argument(rest, ExLineVerb::center_lines);
    }
    if (abbreviates(left_name, name))
    {
        return align_argument(rest, ExLineVerb::left_lines);
    }
    if (abbreviates(right_name, name))
    {
        return align_argument(rest, ExLineVerb::right_lines);
    }
    return std::nullopt;
}

// `:>` `:<`（名前が英字でない命令）。
[[nodiscard]] std::optional<std::expected<ExLinesRequest, ExFailure>>
shift_command(std::string_view text)
{
    if (text.starts_with('>') || text.starts_with('<'))
    {
        return shift_argument(text);
    }
    return std::nullopt;
}

// 名前の字（英字の名前と `>` `<`）から、`:m` `:t` `:co` `:j` `:>` `:<` `:pu` `:ret` と `:ma` `:go`
// `:ce` `:le` `:ri` と `:sor`（#2435）の引数を読む。どれでもなければ値なし（Vim の find_ex_command
// の省略・`:c` は change・`:p` は print で、どちらも Nib の外）。
[[nodiscard]] std::optional<std::expected<ExLinesRequest, ExFailure>>
moving_command(std::string_view text, std::string_view name)
{
    if (name.empty())
    {
        return shift_command(text);
    }
    const std::string_view rest = text.substr(name.size());
    if (abbreviates(move_name, name))
    {
        return destination_argument(rest, ExLineVerb::move_lines);
    }
    // `:cop` `:cope` は Vim の `:copen`（`:co` の次の省略は無い）。
    if (name == "t" || name == "co" || name == copy_name)
    {
        return destination_argument(rest, ExLineVerb::copy_lines);
    }
    if (abbreviates(join_name, name))
    {
        return join_argument(rest);
    }
    if (name.size() >= two_letters && abbreviates(put_name, name))
    {
        return put_argument(rest);
    }
    if (name.size() >= three_letters && abbreviates(retab_name, name))
    {
        return retab_argument(rest);
    }
    if (is_sort_command(name))
    {
        return sort_argument(rest);
    }
    return placing_command(rest, name);
}

// `:g` の中の `:m` `:t` の行き先（Vim の global_exe_one は命令を当たった行で流す）。段 1
// が受けるのは 足しの無い `0`（頭）・`$`（終わり）・`.`（その行）の 1 つだけ。
[[nodiscard]] bool global_destination(const std::optional<ExRange> &destination) noexcept
{
    if (!destination.has_value() || destination.value().addresses.size() != 1)
    {
        return false;
    }
    const ExAddress &address = destination.value().addresses.front();
    if (address.offset != 0 || !address.searches.empty())
    {
        return false;
    }
    switch (address.base)
    {
    case ExAddressBase::current:
    case ExAddressBase::omitted:
    case ExAddressBase::last:
        return true;
    case ExAddressBase::whole_last:
        return false;
    case ExAddressBase::number:
        return address.number == 0;
    case ExAddressBase::mark:
        return false;
    }
    std::unreachable();
}

// `:g` の中で受ける行の命令か（段 3a の `:d`・#2193 の段 1 の `:m` `:t`（行き先は
// global_destination）・
// `:j`・`:>` `:<`・#2320 の `:k` `:ma` `:ce` `:le` `:ri`）。`:y` と `:pu` と `:retab` と `:go` と
// `:sort`（#2435）はまだ受けない。
[[nodiscard]] bool global_lines(const ExLinesRequest &request) noexcept
{
    switch (request.verb)
    {
    case ExLineVerb::delete_lines:
    case ExLineVerb::join_lines:
    case ExLineVerb::shift_right:
    case ExLineVerb::shift_left:
    case ExLineVerb::mark_line:
    case ExLineVerb::center_lines:
    case ExLineVerb::left_lines:
    case ExLineVerb::right_lines:
        return true;
    case ExLineVerb::move_lines:
    case ExLineVerb::copy_lines:
        return global_destination(request.destination);
    case ExLineVerb::yank_lines:
    case ExLineVerb::put_lines:
    case ExLineVerb::retab_lines:
    case ExLineVerb::goto_byte:
    case ExLineVerb::sort_lines:
        return false;
    }
    std::unreachable();
}

// 当たった行に流す命令の頭の `:` と空白（Vim の do_one_cmd が飛ばす）を落とす。
[[nodiscard]] std::string_view command_head(std::string_view text) noexcept
{
    std::size_t first = 0;
    while (first < text.size() && (text[first] == ':' || text[first] == ' ' || text[first] == '\t'))
    {
        ++first;
    }
    return text.substr(first);
}

// `:s` の族のうち `:g` の中で受ける形か。範囲の回数（行ごとに範囲を広げる）と `n`（数えるだけ）は
// 段 3a ではまだ受けない。
[[nodiscard]] bool global_substitute(const ExSubstituteRequest &request) noexcept
{
    return !request.count.has_value() && !one_of(request.flags, 'n');
}

// 当たった行に流す命令（Vim の global_exe_one）。段 3a が受けるのは範囲の無い `:d` と `:s` の族。
[[nodiscard]] std::expected<ExGlobalCommand, ExFailure> global_command_of(std::string_view text)
{
    const std::string_view command = command_head(text);
    if (command.empty() || parsed_ex_range(command).second > 0)
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    if (auto substitute = substitute_command(command))
    {
        if (!substitute.value())
        {
            return std::unexpected(substitute.value().error());
        }
        if (!global_substitute(substitute.value().value()))
        {
            return std::unexpected(ExFailure::unsupported_argument);
        }
        return ExGlobalCommand{std::move(substitute).value().value()};
    }
    auto lines = lines_command(command);
    if (!lines.has_value())
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    if (!lines.value())
    {
        return std::unexpected(lines.value().error());
    }
    if (!global_lines(lines.value().value()))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return ExGlobalCommand{std::move(lines).value().value()};
}

// `:g` の引数（名前と `!` の後ろ・先頭の空白は落とした）。
[[nodiscard]] std::expected<ExGlobalRequest, ExFailure> global_argument(std::string_view text,
                                                                        bool inverted)
{
    if (text.empty())
    {
        return std::unexpected(ExFailure::global_pattern_missing);
    }
    const char delimiter = text.front();
    if (is_letter(delimiter))
    {
        return std::unexpected(ExFailure::letter_delimiter);
    }
    const auto byte = static_cast<unsigned char>(delimiter);
    constexpr unsigned char ascii_limit = 0x80;
    // `\/` `\?` `\&`（前の検索・前の置換のパターン）と、注釈・命令の区切りと紛れる文字は段 3a では
    // まだ受けない。
    if (delimiter == '\\' || delimiter == '"' || delimiter == '|' || byte >= ascii_limit)
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    text.remove_prefix(1);
    const std::size_t end = ex_pattern_end(text, delimiter);
    std::string pattern(text.substr(0, end));
    auto command = global_command_of(end < text.size() ? text.substr(end + 1) : std::string_view{});
    if (!command)
    {
        return std::unexpected(command.error());
    }
    return ExGlobalRequest{std::nullopt, inverted, delimiter, std::move(pattern),
                           std::move(command).value()};
}
} // namespace

std::optional<std::expected<ExLinesRequest, ExFailure>> lines_command(std::string_view text)
{
    // `:k{x}` は名前と引数の間の空白が要らない（Vim の find_ex_command の特例・`:kee`
    // で始まる名前は
    // `:keepmarks` などの別の命令・`:ke` は マーク e を置く）。
    if (text.starts_with('k') && !text.substr(1).starts_with("ee"))
    {
        return mark_argument(text.substr(1));
    }
    const std::size_t length = letters_of(text);
    const std::string_view name = text.substr(0, length);
    if (abbreviates(delete_name, name))
    {
        return lines_argument(text.substr(length), ExLineVerb::delete_lines);
    }
    if (abbreviates(yank_name, name))
    {
        return lines_argument(text.substr(length), ExLineVerb::yank_lines);
    }
    if (flagged_delete(name))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return moving_command(text, name);
}

std::optional<std::expected<ExReadRequest, ExFailure>> read_command(std::string_view text)
{
    const std::size_t length = letters_of(text);
    if (!abbreviates(read_name, text.substr(0, length)))
    {
        return std::nullopt;
    }
    const std::string_view rest = text.substr(length);
    const std::string_view argument = skipped_white(rest);
    // 名前の無い `:r`（今のファイル）と、外の命令の出力を読む `:r !{cmd}`
    // `:r!`（#2199）は受けない。
    if (argument.empty() || argument.size() == rest.size() || argument.starts_with('!'))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    auto path = ex_document_path(argument);
    if (!path)
    {
        return std::unexpected(path.error());
    }
    return ExReadRequest{std::nullopt, std::move(path).value()};
}

std::optional<std::expected<ExGlobalRequest, ExFailure>> global_command(std::string_view text)
{
    const std::size_t length = letters_of(text);
    const std::string_view name = text.substr(0, length);
    const bool global = abbreviates(global_name, name);
    if (!global && !(name.starts_with('v') && abbreviates(vglobal_name, name)))
    {
        return std::nullopt;
    }
    std::string_view rest = text.substr(length);
    const bool bang = rest.starts_with('!');
    if (bang && !global)
    {
        return std::unexpected(ExFailure::no_bang_allowed);
    }
    rest.remove_prefix(bang ? 1 : 0);
    return global_argument(skipped_white(rest), !global || bang);
}
} // namespace nenenib::core
