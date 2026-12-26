#include "OperationBindings.hpp"

#include <algorithm>

namespace nenenib::core
{
std::optional<EditorOperation> operation_for(KeyChord chord, EditMode mode, VimKeysChoice keys,
                                             VimMode vim) noexcept
{
    const auto found = std::ranges::find_if(
        operation_bindings, [&](const OperationBinding &row)
        { return row.chord == chord && modes_cover(row.modes, mode, keys, vim); });
    if (found == operation_bindings.end())
    {
        return std::nullopt;
    }
    return found->operation;
}

std::optional<KeyChord> shown_chord(EditorOperation operation, EditMode mode, VimKeysChoice keys,
                                    VimMode vim) noexcept
{
    const auto found = std::ranges::find_if(
        operation_bindings, [&](const OperationBinding &row)
        { return row.operation == operation && modes_cover(row.modes, mode, keys, vim); });
    if (found == operation_bindings.end())
    {
        return std::nullopt;
    }
    return found->chord;
}

std::optional<EditorOperation> windows_operation_for(KeyChord chord, VimKeysChoice keys) noexcept
{
    if (!follows_windows_keys(keys))
    {
        return std::nullopt;
    }
    const auto found = std::ranges::find_if(
        operation_bindings, [&](const OperationBinding &row)
        { return row.modes == OperationModes::vim_windows && row.chord == chord; });
    return found == operation_bindings.end() ? std::nullopt : std::optional{found->operation};
}

std::optional<KeyChord> windows_chord(EditorOperation operation, VimKeysChoice keys) noexcept
{
    if (!follows_windows_keys(keys))
    {
        return std::nullopt;
    }
    const auto found = std::ranges::find_if(
        operation_bindings, [&](const OperationBinding &row)
        { return row.modes == OperationModes::vim_windows && row.operation == operation; });
    return found == operation_bindings.end() ? std::nullopt : found->chord;
}

// どの vim_windows の行にも同じ操作の Vim の行がある（契約）ので、答えに依らない。
bool operation_available(EditorOperation operation, EditMode mode) noexcept
{
    return std::ranges::any_of(operation_bindings,
                               [&](const OperationBinding &row)
                               {
                                   return row.operation == operation &&
                                          modes_cover(row.modes, mode, VimKeysChoice::vim,
                                                      VimMode::normal);
                               });
}
} // namespace nenenib::core
