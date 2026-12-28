#pragma once

#include "ExAddressKind.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

namespace nenenib::core
{
// 命令の名前と番地の種類の表の 1 行（#2343・CPP-012）。name は完全な形、shortest は Vim 9.1
// の最短の 省略の長さ。
struct ExCommandAddress
{
    std::string_view name;
    std::size_t shortest;
    ExAddressKind kind;
};

// 名前の表に在る命令の全部と番地の種類（Vim 9.1 で `:/bar/{命令}` などを流した実測・#2343）。上から
// 見て最初に当たる行が勝つ。命令を足したらここにも 1 行足す（名前の表の横の static_assert
// が足し忘れと 最短のずれを落とす）。行を書き換える命令（line_edit_result の `:d` `:s` `:g`
// など）は書かない。 Vim では行でない `:undo` なども、Nib に無い間は知らない命令なので行。
inline constexpr std::array<ExCommandAddress, 87> ex_command_addresses{{
    {"nohlsearch", 3, ExAddressKind::none},
    {"set", 2, ExAddressKind::none},
    {"setlocal", 4, ExAddressKind::none},
    {"setglobal", 4, ExAddressKind::none},
    {"colorscheme", 4, ExAddressKind::none},
    {"syntax", 2, ExAddressKind::none},
    {"map", 3, ExAddressKind::none},
    {"noremap", 2, ExAddressKind::none},
    {"nmap", 2, ExAddressKind::none},
    {"nnoremap", 2, ExAddressKind::none},
    {"imap", 2, ExAddressKind::none},
    {"inoremap", 3, ExAddressKind::none},
    {"vmap", 2, ExAddressKind::none},
    {"vnoremap", 2, ExAddressKind::none},
    {"xmap", 2, ExAddressKind::none},
    {"xnoremap", 2, ExAddressKind::none},
    {"omap", 2, ExAddressKind::none},
    {"onoremap", 3, ExAddressKind::none},
    {"unmap", 3, ExAddressKind::none},
    {"nunmap", 3, ExAddressKind::none},
    {"iunmap", 2, ExAddressKind::none},
    {"vunmap", 2, ExAddressKind::none},
    {"xunmap", 2, ExAddressKind::none},
    {"ounmap", 2, ExAddressKind::none},
    {"tabs", 4, ExAddressKind::none},
    {"tabfirst", 6, ExAddressKind::none},
    {"tabrewind", 4, ExAddressKind::none},
    {"tablast", 4, ExAddressKind::none},
    {"enew", 3, ExAddressKind::none},
    {"vertical", 4, ExAddressKind::none},
    {"edit", 1, ExAddressKind::none},
    {"ls", 2, ExAddressKind::none},
    {"files", 5, ExAddressKind::none},
    {"buffers", 7, ExAddressKind::none},
    {"marks", 5, ExAddressKind::none},
    {"version", 2, ExAddressKind::none},
    {"delmarks", 4, ExAddressKind::none},
    {"registers", 3, ExAddressKind::none},
    {"display", 2, ExAddressKind::none},
    {"jumps", 2, ExAddressKind::none},
    {"changes", 7, ExAddressKind::none},
    {"ascii", 2, ExAddressKind::none},
    {"pwd", 2, ExAddressKind::none},
    {"saveas", 3, ExAddressKind::none},
    {"qall", 2, ExAddressKind::none},
    {"quitall", 5, ExAddressKind::none},
    {"wall", 2, ExAddressKind::none},
    {"wqall", 3, ExAddressKind::none},
    {"xall", 2, ExAddressKind::none},
    {"tabnext", 4, ExAddressKind::places},
    {"tabnew", 6, ExAddressKind::places},
    {"tabedit", 4, ExAddressKind::places},
    {"tabclose", 4, ExAddressKind::places},
    {"tabonly", 4, ExAddressKind::places},
    {"tabmove", 4, ExAddressKind::places},
    {"only", 2, ExAddressKind::places},
    {"quit", 1, ExAddressKind::places},
    {"close", 3, ExAddressKind::places},
    {"tabprevious", 4, ExAddressKind::relative_places},
    {"tabNext", 4, ExAddressKind::relative_places},
    {"goto", 2, ExAddressKind::numbers},
    {"bnext", 2, ExAddressKind::numbers},
    {"bNext", 2, ExAddressKind::numbers},
    {"bprevious", 2, ExAddressKind::numbers},
    {"bfirst", 2, ExAddressKind::numbers},
    {"brewind", 2, ExAddressKind::numbers},
    {"blast", 2, ExAddressKind::numbers},
    {"split", 2, ExAddressKind::numbers},
    {"vsplit", 2, ExAddressKind::numbers},
    {"new", 3, ExAddressKind::numbers},
    {"vnew", 3, ExAddressKind::numbers},
    {"resize", 3, ExAddressKind::numbers},
    {"messages", 3, ExAddressKind::numbers},
    {"checktime", 6, ExAddressKind::numbers},
    {"grep", 2, ExAddressKind::numbers},
    {"file", 1, ExAddressKind::numbers},
    {"buffer", 1, ExAddressKind::buffers},
    {"bdelete", 2, ExAddressKind::buffers},
    {"let", 3, ExAddressKind::none},
    {"write", 1, ExAddressKind::lines},
    {"wq", 2, ExAddressKind::lines},
    {"xit", 1, ExAddressKind::lines},
    {"exit", 3, ExAddressKind::lines},
    {"update", 2, ExAddressKind::lines},
    {"hardcopy", 2, ExAddressKind::lines},
    {"preview", 7, ExAddressKind::lines},
    {"LspLog", 6, ExAddressKind::lines},
}};

// 名前 name と最短の長さ shortest がどちらも同じ行が表に在るか。
[[nodiscard]] constexpr bool address_listed(std::string_view name, std::size_t shortest) noexcept
{
    return std::ranges::any_of(ex_command_addresses, [name, shortest](const ExCommandAddress &row)
                               { return row.name == name && row.shortest == shortest; });
}

// 名前の表 names（name と shortest を持つ行の列）の全部の行が在るか。
template <typename Names> [[nodiscard]] constexpr bool addresses_listed(const Names &names) noexcept
{
    return std::ranges::all_of(names, [](const auto &row)
                               { return address_listed(row.name, row.shortest); });
}

// 範囲の後ろの命令 command（名前と引数）の番地の種類。表に無い名前と英字で始まらない命令は行。
[[nodiscard]] ExAddressKind ex_address_kind(std::string_view command) noexcept;
} // namespace nenenib::core
