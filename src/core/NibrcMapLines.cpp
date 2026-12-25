#include "NibrcMapLines.hpp"

#include "ExMapCommand.hpp"
#include "ExMapVerb.hpp"
#include "NibrcLines.hpp"
#include "VimMapMode.hpp"
#include "VimModeSet.hpp"

#include <algorithm>
#include <array>
#include <ranges>
#include <span>
#include <utility>

namespace nenenib::core::detail
{
namespace
{
// `.nibrc` の map の 1 行（行の位置・要求・まだ後ろの行に上書きされていないモード）。leader の行は
// モードを持たない。
using MapLine = std::tuple<NibrcLine, ExMapRequest, VimModeSet>;
// 効いている割り当て（右辺と remap）。
using Mapping = std::pair<std::string, bool>;

constexpr std::array<VimMapMode, 4> map_modes{VimMapMode::normal, VimMapMode::insert,
                                              VimMapMode::visual, VimMapMode::operator_pending};

[[nodiscard]] std::optional<ExMapRequest> map_request(std::string_view command)
{
    const auto answer = map_command(command);
    if (!answer.has_value() || !answer.value().has_value())
    {
        return std::nullopt;
    }
    return answer.value().value().map;
}

// 後ろの行が決めるモードを、前の同じ左辺の行から外す。
void override_earlier(std::vector<MapLine> &lines, const ExMapRequest &request)
{
    const std::string lhs = canonical_map_lhs(request.lhs);
    for (auto &[line, earlier, modes] : lines)
    {
        if (earlier.verb != ExMapVerb::leader && canonical_map_lhs(earlier.lhs) == lhs)
        {
            modes = map_modes_removed(modes, request.modes);
        }
    }
}

[[nodiscard]] std::vector<MapLine> map_lines(std::string_view bytes,
                                             const std::set<std::size_t> &errors)
{
    std::vector<MapLine> lines;
    for (const NibrcLine &line : nibrc_lines(bytes).lines)
    {
        if (line.kind != NibrcLineKind::command || errors.contains(line.number))
        {
            continue;
        }
        auto request = map_request(nibrc_command(bytes, line));
        if (!request.has_value())
        {
            continue;
        }
        ExMapRequest &read = request.value();
        if (read.verb != ExMapVerb::leader)
        {
            override_earlier(lines, read);
        }
        const VimModeSet modes = read.modes;
        lines.emplace_back(line, std::move(read), modes);
    }
    return lines;
}

[[nodiscard]] std::optional<Mapping> effective(const std::vector<MapRow> &rows, VimMapMode mode,
                                               std::string_view lhs)
{
    const auto found = std::ranges::find_if(
        rows | std::views::reverse, [mode, lhs](const MapRow &row)
        { return mode_set_contains(row.modes, mode) && canonical_map_lhs(row.lhs) == lhs; });
    if (found == std::ranges::rend(rows))
    {
        return std::nullopt;
    }
    return Mapping{found->rhs, found->remap};
}

[[nodiscard]] OffsetRange placed(const NibrcLine &line, std::size_t begin, std::size_t end) noexcept
{
    return OffsetRange{Offset{line.command + begin}, Offset{line.command + end}};
}

// 行の中の命令の名前の終わり・左辺の終わり・右辺の頭・右辺の終わり（行の中身の頭から・区切りは
// 空白だけ）。右辺の無い `unmap` の行では後ろの 3 つが同じ。
[[nodiscard]] std::array<std::size_t, 4> map_parts(std::string_view command) noexcept
{
    const std::size_t end = command.find_last_not_of(' ') + 1;
    const std::size_t name = std::min(command.find(' '), end);
    const std::size_t lhs = std::min(command.find_first_not_of(' ', name), end);
    const std::size_t lhs_end = std::min(command.find(' ', lhs), end);
    return {name, lhs_end, std::min(command.find_first_not_of(' ', lhs_end), end), end};
}

// 1 行を新しい割り当てへ替える。名前は noremap の別か足す・外すの別が変わるときだけ替える。
void replace_mapping(std::vector<NibrcReplacement> &replacements, std::string_view command,
                     const MapLine &entry, const Mapping &now)
{
    const auto &[line, request, modes] = entry;
    const auto [name, lhs_end, rhs, end] = map_parts(command);
    const bool adds = request.verb == ExMapVerb::add;
    if (!adds || request.remap != now.second)
    {
        const std::string_view renamed = map_add_name(request.modes, now.second);
        replacements.emplace_back(line.number, placed(line, 0, name), std::string(renamed));
    }
    if (adds)
    {
        replacements.emplace_back(line.number, placed(line, rhs, end), now.first);
        return;
    }
    replacements.emplace_back(line.number, placed(line, lhs_end, end), " " + now.first);
}

void rewrite_mapping(std::vector<NibrcReplacement> &replacements, std::string_view command,
                     const MapLine &entry, const NibrcChange &change)
{
    const auto &[line, request, modes] = entry;
    const std::string lhs = canonical_map_lhs(request.lhs);
    bool changed = false;
    bool agreed = true;
    std::optional<Mapping> target;
    for (const VimMapMode mode : map_modes)
    {
        if (!mode_set_contains(modes, mode))
        {
            continue;
        }
        const auto now = effective(change.after.maps, mode, lhs);
        changed = changed || effective(change.before.maps, mode, lhs) != now;
        agreed = agreed && now.has_value() && (!target.has_value() || target == now);
        target = now;
    }
    if (!changed)
    {
        return;
    }
    if (!agreed || !target.has_value())
    {
        replacements.emplace_back(line.number, placed(line, 0, command.size()), std::nullopt);
        return;
    }
    replace_mapping(replacements, command, entry, target.value());
}

// `mapleader` の値（鍵の記法）を Vim の文字列で書いた字（`"\<Space>"` `","` `"\\"` `'"'`）。
[[nodiscard]] std::string leader_literal(std::string_view leader)
{
    if (leader == "\"")
    {
        return "'\"'";
    }
    const bool escaped = leader == "\\" || (leader.size() > 1 && leader.front() == '<');
    return std::string(escaped ? "\"\\" : "\"") + std::string(leader) + "\"";
}

void rewrite_leader(std::vector<NibrcReplacement> &replacements, std::string_view bytes,
                    const NibrcLine &line, const std::string &leader)
{
    const std::string_view command = nibrc_command(bytes, line);
    const std::size_t end = command.find_last_not_of(' ') + 1;
    const std::size_t value = std::min(command.find_first_not_of(' ', command.find('=') + 1), end);
    const std::string literal = leader_literal(leader);
    const auto read = map_request("let mapleader=" + literal);
    const bool holds = read.has_value() && read.value().rhs == leader;
    replacements.emplace_back(line.number, placed(line, value, end),
                              holds ? std::optional{literal} : std::nullopt);
}
} // namespace

std::vector<NibrcReplacement> nibrc_map_replacements(std::string_view bytes,
                                                     const std::set<std::size_t> &errors,
                                                     const NibrcChange &change)
{
    const bool leader_changed = change.before.mapleader != change.after.mapleader;
    std::vector<NibrcReplacement> replacements;
    if (!leader_changed && change.before.maps == change.after.maps)
    {
        return replacements;
    }
    std::optional<NibrcLine> leader;
    for (const MapLine &entry : map_lines(bytes, errors))
    {
        const NibrcLine &line = std::get<0>(entry);
        if (std::get<1>(entry).verb == ExMapVerb::leader)
        {
            leader = line;
            continue;
        }
        rewrite_mapping(replacements, nibrc_command(bytes, line), entry, change);
    }
    if (leader_changed && leader.has_value())
    {
        rewrite_leader(replacements, bytes, leader.value(), change.after.mapleader);
    }
    return replacements;
}

std::size_t nibrc_mapping_line_of(std::string_view bytes, const std::set<std::size_t> &errors,
                                  const ExMapRequest &request)
{
    const std::string lhs = canonical_map_lhs(request.lhs);
    std::size_t found = 0;
    for (const auto &[line, read, modes] : map_lines(bytes, errors))
    {
        if (read.verb == ExMapVerb::add && map_modes_share(modes, request.modes) &&
            canonical_map_lhs(read.lhs) == lhs)
        {
            found = line.number;
        }
    }
    return found;
}
} // namespace nenenib::core::detail
