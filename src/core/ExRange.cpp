#include "ExRange.hpp"

#include "ExAddressSearch.hpp"
#include "ExSubstituteCommand.hpp"
#include "VimSearchCommand.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

namespace nenenib::core
{
namespace
{
// 番地の足し算の飽和の端。行の数（size_t）より十分大きく、足しても溢れない。
constexpr std::int64_t offset_limit = std::int64_t{1} << 62;

[[nodiscard]] bool digit_at(std::string_view text, std::size_t at) noexcept
{
    return at < text.size() && text[at] >= '0' && text[at] <= '9';
}

[[nodiscard]] std::size_t digits_from(std::string_view text, std::size_t at) noexcept
{
    std::size_t end = at;
    while (digit_at(text, end))
    {
        ++end;
    }
    return end - at;
}

// 10 進の数字の列の値（大きすぎれば size_t の最大）。
[[nodiscard]] std::size_t number_of(std::string_view digits) noexcept
{
    std::size_t value = 0;
    const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    return parsed.ec == std::errc{} ? value : std::numeric_limits<std::size_t>::max();
}

[[nodiscard]] std::int64_t saturated(std::int64_t sum, std::size_t amount, bool minus) noexcept
{
    const auto step = static_cast<std::int64_t>(
        amount > static_cast<std::size_t>(offset_limit) ? offset_limit : amount);
    const std::int64_t next = minus ? sum - step : sum + step;
    return next > offset_limit ? offset_limit : (next < -offset_limit ? -offset_limit : next);
}

// at から続く空白と Tab の数（Vim の skipwhite）。
[[nodiscard]] std::size_t blanks_from(std::string_view text, std::size_t at) noexcept
{
    std::size_t end = at;
    while (end < text.size() && (text[end] == ' ' || text[end] == '\t'))
    {
        ++end;
    }
    return end - at;
}

// at が足し（`+` `-` か数字）の始まりか。
[[nodiscard]] bool offset_start(std::string_view text, std::size_t at) noexcept
{
    return at < text.size() && (text[at] == '+' || text[at] == '-' || digit_at(text, at));
}

// マークの名前の 1 文字（`'a` `'<`）。ASCII の印字できる文字だけを読む。
[[nodiscard]] bool is_mark_name(char letter) noexcept
{
    return letter > ' ' && letter <= '~';
}

// 基点の後ろの `+N` `-N` と数字の足し（Vim の get_address の後半）。読んだ長さを返す。足しの前の
// 空白と Tab は Vim と同じく読み飛ばす（`:1 2` は 3 行目・`:1 +2d`・#2019）。足しの続かない空白は
// 読まない（命令の前の空白として残す）。
[[nodiscard]] std::size_t offsets_read(std::string_view text, std::size_t at, std::int64_t &sum)
{
    const std::size_t start = at;
    while (offset_start(text, at + blanks_from(text, at)))
    {
        at += blanks_from(text, at);
        const char next = text[at];
        if (next == '+' || next == '-')
        {
            const std::size_t digits = digits_from(text, at + 1);
            const std::size_t amount = digits == 0 ? 1 : number_of(text.substr(at + 1, digits));
            sum = saturated(sum, amount, next == '-');
            at += 1 + digits;
            continue;
        }
        const std::size_t digits = digits_from(text, at);
        sum = saturated(sum, number_of(text.substr(at, digits)), false);
        at += digits;
    }
    return at - start;
}

// 覚えたパターンの検索（`\/` `\?` `\&`）の種類。text は `\` の後ろ。ほかの字は値なし（E10）。
[[nodiscard]] std::optional<ExAddressSearchKind> last_search_kind(std::string_view text) noexcept
{
    if (text.empty())
    {
        return std::nullopt;
    }
    if (text.front() == '/')
    {
        return ExAddressSearchKind::last_forward;
    }
    if (text.front() == '?')
    {
        return ExAddressSearchKind::last_backward;
    }
    return text.front() == '&' ? std::optional{ExAddressSearchKind::substitute} : std::nullopt;
}

[[nodiscard]] bool typed_search_start(std::string_view text) noexcept
{
    return !text.empty() && (text.front() == '/' || text.front() == '?');
}

// 閉じる区切りにぴったり続く行の足し 1 つ（Vim の do_search・`/pat/+1` `/pat/3`）を search に読み、
// 長さを返す。空白を挟んだ足しと 2 つ目の足しは番地の足し（offsets_read）。
[[nodiscard]] std::size_t line_offset_read(std::string_view text, ExAddressSearch &search)
{
    if (!offset_start(text, 0))
    {
        return 0;
    }
    const auto [amount, length] = vim_search_amount(text);
    search.line_offset = amount;
    return length;
}

// text の先頭の検索 1 つとその足しを searches へ足し、長さを返す。検索でなければ 0。
[[nodiscard]] std::size_t search_read(std::string_view text, std::vector<ExAddressSearch> &searches)
{
    std::size_t at = ex_address_search_length(text);
    if (at == 0)
    {
        return 0;
    }
    ExAddressSearch search{ExAddressSearchKind::forward, {}, true, std::nullopt, 0};
    if (typed_search_start(text))
    {
        const std::size_t end = 1 + ex_pattern_end(text.substr(1), text.front());
        search.kind =
            text.front() == '/' ? ExAddressSearchKind::forward : ExAddressSearchKind::backward;
        search.pattern = std::string(text.substr(1, end - 1));
        search.closed = end < text.size();
        at += line_offset_read(text.substr(at), search);
    }
    else
    {
        search.kind = last_search_kind(text.substr(1)).value_or(ExAddressSearchKind::substitute);
    }
    at += offsets_read(text, at, search.offset);
    searches.push_back(std::move(search));
    return at;
}

// 番地の後ろに続く打った検索（`5/a//b/`・Vim の get_address の繰り返しは `/` `?` だけ）を足し、
// 長さを返す。検索の前の空白は読み飛ばす。
[[nodiscard]] std::size_t searches_read(std::string_view text, std::size_t at, ExAddress &address)
{
    const std::size_t start = at;
    while (typed_search_start(text.substr(at + blanks_from(text, at))))
    {
        at += blanks_from(text, at);
        at += search_read(text.substr(at), address.searches);
    }
    return at - start;
}

// text の先頭の `%` でない基点（`.` `$` マーク 番号）を address に読み、長さを返す。基点を
// 省いた番地は omitted のままの 0。
[[nodiscard]] std::size_t base_read(std::string_view text, ExAddress &address)
{
    if (text.starts_with('.') || text.starts_with('$'))
    {
        address.base = text.front() == '.' ? ExAddressBase::current : ExAddressBase::last;
        return 1;
    }
    if (text.size() > 1 && text.front() == '\'' && is_mark_name(text[1]))
    {
        address.base = ExAddressBase::mark;
        address.mark = text[1];
        return 2;
    }
    const std::size_t digits = digits_from(text, 0);
    if (digits > 0)
    {
        address.base = ExAddressBase::number;
        address.number = number_of(text.substr(0, digits));
    }
    return digits;
}

// 空白で始まらない番地 1 つ（`%` は 2 つ）を range へ足し、長さを返す。基点も足しも無ければ omitted
// の 0 バイト。
[[nodiscard]] std::size_t based_address_read(std::string_view text, ExRange &range, bool semicolon)
{
    ExAddress address{ExAddressBase::omitted, 0, '\0', 0, semicolon};
    if (text.starts_with('%'))
    {
        // `%` の後ろの足しは読まない（Vim の parse_cmd_range は `%` の直後で番地を終える・
        // `:%2y` `:%+1y` は全体・#2019）。`5;%` の `;` が動かすのは 1 つ目の前だけ。
        range.addresses.push_back(ExAddress{ExAddressBase::number, 1, '\0', 0, semicolon});
        range.addresses.push_back(ExAddress{ExAddressBase::whole_last, 0, '\0', 0, false});
        return 1;
    }
    std::size_t at = base_read(text, address);
    // `\/` `\?` `\&` は基点の位置にだけ書ける（Vim の get_address）。
    if (at == 0 && text.starts_with('\\'))
    {
        at = search_read(text, address.searches);
    }
    if (address.searches.empty())
    {
        at += offsets_read(text, at, address.offset);
    }
    at += searches_read(text, at, address);
    range.addresses.push_back(std::move(address));
    return at;
}

// 番地 1 つを range へ足し、長さを返す。基点の前の空白と Tab は Vim の get_address と同じく
// 読み飛ばす（`:1, 3d`・#2019）。基点も足しも無ければ前の空白も読まない（0 バイト）。
[[nodiscard]] std::size_t address_read(std::string_view whole, ExRange &range, bool semicolon)
{
    const std::size_t lead = blanks_from(whole, 0);
    const std::size_t read = based_address_read(whole.substr(lead), range, semicolon);
    return read == 0 ? 0 : lead + read;
}

// at の後ろの区切り（`,` `;`）の位置。区切りの前の空白と Tab も Vim と同じく読み飛ばす
// （`:1 ,3d`・#2019）。`%` の後ろ（whole）は読み飛ばさない（Vim は `%` の直後を見る）。区切りが
// 無ければ text の長さ。
[[nodiscard]] std::size_t separator_at(std::string_view text, std::size_t at, bool whole) noexcept
{
    const std::size_t ahead = whole ? at : at + blanks_from(text, at);
    return ahead < text.size() && (text[ahead] == ',' || text[ahead] == ';') ? ahead : text.size();
}

// `%` の後ろで番地を終えたとき、命令の名前の前まで読み捨てる範囲の字（Vim の skip_range の
// 空白・Tab・数字・`. $ % - + , ;` とマークの名前と検索。検索は探さない）の長さ（`:% 2,4y` は
// 全体を写す・#2019）。
[[nodiscard]] std::size_t skipped_range(std::string_view text, std::size_t at) noexcept
{
    constexpr std::string_view range_letters = " \t0123456789.$%-+,;";
    std::size_t end = at;
    while (end < text.size())
    {
        if (text[end] == '\'' && end + 1 < text.size())
        {
            end += 2;
            continue;
        }
        if (const std::size_t search = ex_address_search_length(text.substr(end)); search > 0)
        {
            end += search;
            continue;
        }
        if (range_letters.find(text[end]) == std::string_view::npos)
        {
            break;
        }
        ++end;
    }
    return end - at;
}

// 番地の後ろの位置（区切りが続けば区切りの位置・`%` の後ろなら読み捨てた後）と、区切りが続くか。
[[nodiscard]] std::pair<std::size_t, bool> after_address(std::string_view text, std::size_t at,
                                                         bool whole) noexcept
{
    const std::size_t ahead = separator_at(text, at, whole);
    if (ahead < text.size())
    {
        return {ahead, true};
    }
    return {at + (whole ? skipped_range(text, at) : 0), false};
}
} // namespace

std::pair<ExRange, std::size_t> parsed_ex_range(std::string_view text)
{
    ExRange range;
    std::size_t at = 0;
    bool semicolon = false;
    while (true)
    {
        ExRange read;
        const std::size_t length = address_read(text.substr(at), read, semicolon);
        at += length;
        const auto [next, separated] = after_address(text, at, read.addresses.size() == 2);
        at = next;
        if (length > 0 || separated || !range.addresses.empty())
        {
            range.addresses.insert(range.addresses.end(), read.addresses.begin(),
                                   read.addresses.end());
        }
        if (!separated)
        {
            break;
        }
        semicolon = text[at] == ';';
        ++at;
    }
    return {at == 0 ? ExRange{} : std::move(range), at};
}

bool ex_range_walks(const ExRange &range, ExAddressKind kind) noexcept
{
    return std::ranges::any_of(range.addresses,
                               [kind](const ExAddress &address)
                               {
                                   return address.after_semicolon || !address.searches.empty() ||
                                          (kind != ExAddressKind::lines &&
                                           address.base == ExAddressBase::mark);
                               });
}

std::size_t ex_address_search_length(std::string_view text) noexcept
{
    if (typed_search_start(text))
    {
        const std::size_t end = 1 + ex_pattern_end(text.substr(1), text.front());
        return std::min(end + 1, text.size());
    }
    const bool last = text.starts_with('\\') && last_search_kind(text.substr(1)).has_value();
    return last ? 2 : 0;
}
} // namespace nenenib::core
