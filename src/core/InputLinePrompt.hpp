#pragma once

#include <cstdint>

namespace nenenib::core
{
// 入力行の種類の閉じた一覧（ADR 0032 の決定 1）。プロンプトの文字はこの値から決まり、
// 描画はどの入力行でも 1 本の経路を通る（ARC-001）。増えたら renderer の switch が落ちる。
enum class InputLinePrompt : std::uint8_t
{
    // Ex（`:`）。
    ex,
    // Ctrl+P の設定一覧。入力行にプロンプトの文字を出さない。
    palette,
    // `/` の検索。
    search_forward,
    // `?` の検索。
    search_backward,
    // 通常モードの検索（「検索: 」・ADR 0174 の決定 3）。語は literal で照合器へ渡る。
    find,
    // 通常モードの行へ移動（「行: 」・ADR 0174 の決定 3・8）。
    go_to_line,
    // 通常モードの置換の 2 段目（「置換後 (語): 」・ADR 0174 の決定 3・7）。置換後の語は literal
    // で、 照合器へは渡らない。
    replace_with,
    // `:s///c` の問い（ADR 0168 の決定 6）。プロンプトの文字を出さず、文は Vim の
    // `replace with … (y/n/a/q/l)?`。文字は答えとしてだけ読む。
    substitute_confirm,
    // イージーモーションの `\\f` `\\F` `\\s` の 1 文字の入力行（ADR 0163 の決定 4）。確定した最初の
    // 1 文字を跳び先の文字として engine へ流す。
    jump_character,
    // 言語サーバーの名前の変更の「新しい名前: 」（#2004・ADR 0194 の決定 7）。初めの文字は今の
    // 名前で、Enter で頼み Esc でやめる。照合器へも履歴へも渡らない。
    rename,
    // エクスプローラーの面の `/` `?`（#2119 の段 1・ADR 0162 の 2026-12-07 の追補）。プロンプトの
    // 文字は Vim の `/` `?` と同じ。語は面の見えている行の名前の部分一致で、照合器へも履歴へも
    // 渡らない。
    explorer_forward,
    explorer_backward,
    // エクスプローラーのファイル操作の名前の入力行（#1014・ADR 0204 の決定 3）。「新しいファイル:
    // 」 「新しいフォルダ: 」「新しい名前: 」。語は照合器へも履歴へも渡らず、Enter で作る・名前を
    // 変え、Esc でやめる。名前の変更は今の名前を置いて開く。
    explorer_new_file,
    explorer_new_folder,
    explorer_rename,
    // ごみ箱へ送る前の問い（#1014・ADR 0204 の決定 9）。substitute_confirm と同じくプロンプトの
    // 文字を出さず、文は「「{0}」をごみ箱へ送りますか (y/n)」。文字は答え（y n）としてだけ読む。
    explorer_trash_confirm,
    // Emmet で包む省略記法（「包む省略記法: 」・#2473・ADR 0201 の 2026-12-25 の追補）。空で開き、
    // Enter で選択を包み Esc でやめる。照合器へも履歴へも渡らない。
    wrap_abbreviation
};

// エクスプローラーの面の `/` `?` の入力行か（#2119 の段 1）。
[[nodiscard]] constexpr bool explorer_search_prompt(InputLinePrompt prompt) noexcept
{
    return prompt == InputLinePrompt::explorer_forward ||
           prompt == InputLinePrompt::explorer_backward;
}

// エクスプローラーのファイル操作の名前の入力行か（#1014）。
[[nodiscard]] constexpr bool explorer_name_prompt(InputLinePrompt prompt) noexcept
{
    return prompt == InputLinePrompt::explorer_new_file ||
           prompt == InputLinePrompt::explorer_new_folder ||
           prompt == InputLinePrompt::explorer_rename;
}
} // namespace nenenib::core
