#include "ImeStance.hpp"

#include <utility>
#include <variant>

namespace nenenib::application
{
namespace
{
// 入力の種類ごとの構え。写し先が足りなければ std::visit がコンパイルで落ちる（CPP-002）。
// Ex の行と検索の行は面と同じく入るときに 1 度だけ閉じる（施主決定 D57・#635・Vim の
// imcmdline / imsearch の既定と同じ）。
[[nodiscard]] ImeStance stance_of(const core::CommandLine &) noexcept
{
    return ImeStance::closed_once;
}

[[nodiscard]] ImeStance stance_of(const core::SearchLine &) noexcept
{
    return ImeStance::closed_once;
}

[[nodiscard]] ImeStance stance_of(const core::CommandPalette &) noexcept
{
    return ImeStance::closed_once;
}

// `:s///c` の問いは答えの文字だけを読むので、問いの間は IME を閉じたまま（ADR 0168 の決定 6）。
[[nodiscard]] ImeStance stance_of(const SubstituteQuestion &) noexcept
{
    return ImeStance::closed;
}

// イージーモーションの 1 文字の入力行は日本語の文字へも跳べるように IME を使う人に任せる（ADR 0163
// の決定 4）。
[[nodiscard]] ImeStance stance_of(const JumpCharacter &) noexcept
{
    return ImeStance::as_left;
}

// ごみ箱の問い（#1014）も答えの文字だけを読むので、問いの間は IME を閉じたまま。
[[nodiscard]] ImeStance stance_of(const TrashQuestion &) noexcept
{
    return ImeStance::closed;
}

// 入力が無いときはモードが決める（ADR 0014 の決定 5・今までの ui の ime_blocked と同じ表）。
[[nodiscard]] ImeStance stance_of(const ImeMode &situation) noexcept
{
    switch (situation.mode)
    {
    case core::EditMode::ordinary:
        return ImeStance::as_left;
    case core::EditMode::vim:
        break;
    }
    if (core::follows_windows_keys(situation.keys))
    {
        return ImeStance::as_left;
    }
    switch (situation.vim_mode)
    {
    case core::VimMode::insert:
        return ImeStance::as_left;
    case core::VimMode::normal:
    case core::VimMode::visual:
    case core::VimMode::visual_line:
    case core::VimMode::visual_block:
        return ImeStance::closed;
    }
    std::unreachable();
}
} // namespace

ImeStance ime_stance_of(const ImeMode &mode, const std::optional<CommandInput> &input,
                        bool explorer_focused)
{
    if (!input.has_value())
    {
        return explorer_focused ? ImeStance::closed : stance_of(mode);
    }
    return std::visit([](const auto &value) { return stance_of(value); }, input.value());
}

ImeStance ime_stance_in_settings(ImeStance decided) noexcept
{
    switch (decided)
    {
    case ImeStance::closed:
        return ImeStance::closed_once;
    case ImeStance::as_left:
    case ImeStance::closed_once:
        return decided;
    }
    std::unreachable();
}
} // namespace nenenib::application
