#include "ExCommandAddress.hpp"

#include <algorithm>
#include <array>

namespace nenenib::core
{
namespace
{
// 番地が行でない命令の表（Vim 9.1 で `:/bar/{命令}` などを流した実測・#2343）。上から見て最初に
// 当たる行が勝つ。Nib に無い命令は置かない（Vim では行でない `:undo` なども、Nib では知らない命令
// なので行）。命令を足すときは、番地が行でなければここに 1 行足す。
constexpr std::array<ExCommandAddress, 78> command_addresses{{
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
}};

[[nodiscard]] bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}
} // namespace

ExAddressKind ex_address_kind(std::string_view command) noexcept
{
    const auto end = std::ranges::find_if_not(command, is_letter);
    const std::string_view name =
        command.substr(0, static_cast<std::size_t>(end - command.begin()));
    const auto row = std::ranges::find_if(
        command_addresses, [name](const ExCommandAddress &entry)
        { return name.size() >= entry.shortest && entry.name.starts_with(name); });
    return row == command_addresses.end() ? ExAddressKind::lines : row->kind;
}
} // namespace nenenib::core
