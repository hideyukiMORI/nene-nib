#pragma once

#include "CommandEdit.hpp"
#include "DisplayLanguage.hpp"
#include "ExFailure.hpp"
#include "FontFamilies.hpp"
#include "FontSize.hpp"
#include "HistoryWalk.hpp"
#include "InputHistory.hpp"
#include "InputText.hpp"
#include "Offset.hpp"
#include "ThemeCatalog.hpp"
#include "TypingSoundMaterial.hpp"

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// 本文とは独立した、検証済みの一行入力。編集位置は既存の UTF-8 境界だけを通る。
class CommandLine final
{
  public:
    [[nodiscard]] static CommandLine empty(ThemeCatalog themes = ThemeCatalog::builtins());
    [[nodiscard]] const ThemeCatalog &catalog() const & noexcept;
    const ThemeCatalog &catalog() const && = delete;
    [[nodiscard]] const FontFamilies &fonts() const & noexcept;
    const FontFamilies &fonts() const && = delete;
    // 同じ入力・キャレット・補完の位置で、字体の一覧だけを入れた行（#597・D58）。
    [[nodiscard]] CommandLine with_fonts(FontFamilies fonts) const;
    // 音が入っているビルドか（ADR 0211・既定は入っていない）。補完と面の候補が読む。
    [[nodiscard]] CommandLine with_typing_sounds(TypingSoundMaterial material) const;
    [[nodiscard]] TypingSoundMaterial typing_sounds() const noexcept;
    // 今の字の大きさ。`set fontsize=` の最初の Tab が今の値を入れ、次の Tab から段を巡回する
    // （Vim の数の option の `=<Tab>` と同じ・ADR 0150 の 2026-12-01 の追補の決定 4）。編集の直前に
    // controller が置く。
    [[nodiscard]] CommandLine with_font_size(FontSize size) const;
    // 同じ入力で、候補の説明と操作の一覧の文の言語だけを替えた行（ADR 0123 の追補 2026-11-13）。
    // 既定は日本語。
    [[nodiscard]] CommandLine with_language(DisplayLanguage language) const;
    [[nodiscard]] DisplayLanguage language() const noexcept;
    [[nodiscard]] std::string_view text() const noexcept;
    [[nodiscard]] Offset caret() const noexcept;
    // 行があふれているか（上限 input_line_limit を超えている・差し込みを捨てた・#1568）。
    // あふれた行の確定は断る。
    [[nodiscard]] bool overflowed() const noexcept;
    [[nodiscard]] std::vector<std::string> completions() const;
    // 巡回で選ばれている候補（ADR 0150 の決定 3）。巡回していない・巡回が打った元の文字に
    // 戻っている間は空。
    [[nodiscard]] std::optional<std::size_t> completion_index() const noexcept;
    // Tab の巡回の途中で、候補が 2 つ以上あるか（Vim の c_CTRL-P / c_CTRL-N が履歴でなく前・次の
    // 候補を選ぶ間・#2192 の実測）。
    [[nodiscard]] bool cycles_completions() const;
    // 補完の面の見えている窓の先頭（ADR 0150 の決定 1・Ctrl+P の面と同じ list_window_first）。
    [[nodiscard]] std::size_t completion_first() const noexcept;
    [[nodiscard]] std::size_t completion_rows() const noexcept;
    // 補完の面の見えている行数を替えた行（application が窓の寸法から決めて渡す・上限は
    // command_completion_row_limit）。選ばれている候補が見えるように先頭を寄せ直す。
    [[nodiscard]] CommandLine with_completion_rows(std::size_t rows) const;
    [[nodiscard]] std::expected<CommandLine, ExFailure> inserted(std::string_view text) const;
    [[nodiscard]] CommandLine edited(CommandEdit edit) const;
    // 履歴の上下（#725・ADR 0022 決定 2 の追補）。歩きを始めたときの入力の接頭辞で history を
    // 歩き、補完の巡回は終える。動かなければ同じ行。ほかの編集（inserted / edited）は歩きを終える。
    [[nodiscard]] CommandLine recalled(const InputHistory &history, CommandEdit direction) const;
    // recalled が履歴を 1 歩動くか（Vim の c_<Up> c_<Down> は動けないと beep_flush で先読みを
    // 捨てる・ex_getln.c・#1528）。
    [[nodiscard]] bool recalls(const InputHistory &history, CommandEdit direction) const;

  private:
    CommandLine(std::string text, Offset caret, ThemeCatalog themes, FontFamilies fonts,
                DisplayLanguage language, TypingSoundMaterial typing_sounds);
    // Tab / Shift+Tab（ADR 0150 の決定 3）。巡回していなければ候補の共通の接頭辞まで埋め、
    // これ以上埋まらなければ巡回に入る。巡回の端の次は打った元の文字（completion_seed_）。
    [[nodiscard]] CommandLine completed(CommandEdit direction) const;
    [[nodiscard]] CommandLine cycled(const std::vector<std::string> &candidates,
                                     CommandEdit direction) const;
    // `set fontsize=` の最初の Tab（今の値を見せ、巡回の位置を今の値の段か、その下の段に置く）。
    [[nodiscard]] CommandLine current_font_size(const std::vector<std::string> &candidates,
                                                FontSize size) const;

    [[nodiscard]] InputText input() const;

    std::string text_;
    Offset caret_;
    // 差し込みを捨てた印（InputText::lost・#1568）。行を閉じるまで消えない。
    bool lost_ = false;
    // 巡回の元の入力。値があれば巡回の中で、候補はこの文字列から作る。
    std::optional<std::string> completion_seed_;
    std::optional<std::size_t> completion_index_;
    std::size_t completion_first_ = 0;
    std::size_t completion_rows_;
    // 履歴の歩き（値があれば歩いている）。
    std::optional<HistoryWalk> history_walk_;
    ThemeCatalog themes_;
    FontFamilies fonts_;
    DisplayLanguage language_;
    TypingSoundMaterial typing_sounds_;
    std::optional<FontSize> font_size_;
};
} // namespace nenenib::core
