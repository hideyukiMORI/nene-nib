#pragma once

#include <cstdint>

namespace nenenib::core
{
// Ex のタブの命令（ADR 0057 の決定 4 と #2191 の追補）。next は `:tabnext` と `:bnext`、previous は
// `:tabprevious` `:tabNext` `:bprevious` `:bNext`、open は `:tabnew` `:tabedit` `:enew`、close は
// `:tabclose`、list は `:tabs`、first は `:tabfirst` `:tabrewind` `:bfirst` `:brewind`、last は
// `:tablast` `:blast`、only は `:tabonly`、move は `:tabmove`、delete_buffer は `:bdelete`（今の
// タブを閉じる・未保存なら E89）。値が増えたら controller の写し先の switch がコンパイルで落ちる
// （CPP-002）。
enum class ExTabVerb : std::uint8_t
{
    next,
    previous,
    open,
    close,
    list,
    first,
    last,
    only,
    move,
    delete_buffer
};
} // namespace nenenib::core
