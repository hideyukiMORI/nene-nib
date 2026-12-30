#pragma once

#include "CommandChoice.hpp"
#include "CommandLine.hpp"
#include "EditMode.hpp"
#include "FontFamilies.hpp"
#include "PaletteMode.hpp"
#include "PaletteOrigin.hpp"
#include "PaletteScope.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

namespace nenenib::core
{
// Ctrl+P の面（ADR 0060 の決定 1・5）。候補の列は開くときに受け取って共有で持ち（1 打鍵で写すのは
// 参照だけ）、入力の先頭の記号がどの出どころを見せるかを決める。絞り込みの結果は入力が変わった
// ときに 1 回だけ作って共有で持ち、選択を動かす道は同じ結果を読む（ADR 0062 の決定 1）。
class CommandPalette final
{
  public:
    // 開くのはこの 1 本。input は最初の入力で、選択は先頭（最初の選択は selected_at で動かす）。
    // mode は開いたときの編集モードで、`?` の操作の一覧がモードで使える操作を選ぶのに読む
    // （ADR 0078 の決定 11）。empty は空の入力行で、テーマと字体の一覧を運ぶ（#597）。
    // 生の候補は rvalue でも一度防御コピーし、移管前の可変 alias を私有値へ持ち込まない。
    [[nodiscard]] static CommandPalette opened(const std::vector<CommandChoice> &entries,
                                               std::string_view input, EditMode mode,
                                               CommandLine empty = CommandLine::empty());
    // Vim の NORMAL / VISUAL を知る所（controller）の口。一覧の切り取り・コピー・貼り付け・削除・
    // すべて選択の鍵の表示を Vim の鍵の列にする（追補 #1051）。
    [[nodiscard]] static CommandPalette opened(const std::vector<CommandChoice> &entries,
                                               std::string_view input, PaletteMode mode,
                                               CommandLine empty = CommandLine::empty());
    [[nodiscard]] PaletteScope scope() const noexcept;
    [[nodiscard]] const CommandLine &input() const noexcept;
    // 絞り込みの結果の件数。
    [[nodiscard]] std::size_t count() const noexcept;
    // 結果の index 番目の候補。範囲の外は無し。
    [[nodiscard]] std::optional<CommandChoice> choice_at(std::size_t index) const;
    // 結果の first 番目から最大 limit 件の写し。範囲の外は切り詰める。
    [[nodiscard]] std::vector<CommandChoice> rows(std::size_t first, std::size_t limit) const;
    // 2 つの面が同じ絞り込みの結果を共有しているか（作り直していないことの観測の口・中身は
    // 出さない）。
    [[nodiscard]] bool shares_result_with(const CommandPalette &other) const noexcept;
    [[nodiscard]] std::size_t selected() const noexcept;
    // 見えている窓の先頭と行数（ADR 0150 の決定 1）。先頭は面の状態で、選択が窓を出るときだけ
    // list_window_first の規則で動く。絞り直すと 0 に戻る。renderer とクリックはこの値を frame で
    // 読み、計算し直さない。
    [[nodiscard]] std::size_t first() const noexcept;
    [[nodiscard]] std::size_t visible() const noexcept;
    // 見えている行数を替えた面。application が窓の寸法から決めて渡す（palette_row_limit と窓の
    // 高さの小さい方）。選択が見えるように先頭を寄せ直す。0 は 1 行とみなす。
    [[nodiscard]] CommandPalette with_visible(std::size_t rows) const;
    // 一覧だけを lines 行送った面（ホイール・ADR 0150 の決定 2）。正は下（後ろの候補）へ。先頭は
    // 0 から「末尾の候補が最下段」までに止まり、選択が窓の外へ出たら窓の近い端の行へ寄せる。
    [[nodiscard]] CommandPalette scrolled(std::int32_t lines) const;
    [[nodiscard]] std::expected<CommandPalette, ExFailure> inserted(std::string_view text) const;
    [[nodiscard]] CommandPalette edited(CommandEdit edit) const;
    [[nodiscard]] CommandPalette selected_at(std::size_t index) const;
    [[nodiscard]] std::expected<CommandPalette, ExFailure> filled(std::string_view command) const;
    // 同じ入力と候補の列で、字体の一覧を入れて結果を作り直した面（#597・D58）。選択は先頭。
    [[nodiscard]] CommandPalette with_fonts(FontFamilies fonts) const;
    // 候補の列の後ろへ more を足した面（ADR 0062 の決定 16）。前の列の順と位置は変えず、結果は
    // filtered の 1 本で作り直す。選択は伸ばす前に選んでいた候補と同じ候補（列の中の位置で探す）、
    // 伸ばす前の結果が空か「新しいファイル」の行だけなら先頭（#2538）、設定のコマンド（commands）は
    // 番号のまま。入力は変えない。
    // more が空なら同じ面を返す。新しい生の候補は一度防御コピーする（ADR 0091）。
    [[nodiscard]] CommandPalette extended(const std::vector<CommandChoice> &more) const;
    // 候補の列から出どころが origin の候補を外した面（ADR 0167 の決定 1・全文検索の検索語が変わった
    // とき前の当たりを捨てる）。ほかの候補の順は変えず、結果は filtered の 1 本で作り直し、選択と
    // 窓の先頭は先頭。入力は変えない。外す候補が無ければ同じ面を返す。
    [[nodiscard]] CommandPalette dropped(PaletteOrigin origin) const;

  private:
    using Entries = std::shared_ptr<const std::vector<CommandChoice>>;
    // 絞り込みの結果（ADR 0062 の決定 1）。ファイルの候補（files・tabs・history）は entries_ の
    // 中の位置の列で、候補の写しを作らない。設定のコマンド（commands）は palette_choices の値の列、
    // 操作の一覧（operations）は operation_choices の値の列。
    using Result = std::variant<std::vector<std::size_t>, std::vector<CommandChoice>>;
    CommandPalette(CommandLine input, std::size_t selected, std::size_t first, std::size_t visible,
                   PaletteMode mode, Entries entries, std::shared_ptr<const Result> result);
    // 新しい候補列は全件を一度照合する。選択と窓の先頭は先頭。
    [[nodiscard]] static CommandPalette filtered(CommandLine input, std::size_t visible,
                                                 PaletteMode mode, Entries entries);
    [[nodiscard]] static Result result_of(const CommandLine &input, PaletteMode mode,
                                          const std::vector<CommandChoice> &entries);
    // 同じ候補列での入力更新は一つの道。本文不変なら共有し、末尾延長なら前の位置だけを再採点する。
    [[nodiscard]] CommandPalette refiltered(CommandLine input) const;
    [[nodiscard]] Result updated_result(const CommandLine &input,
                                        const std::vector<std::size_t> &positions) const;
    [[nodiscard]] Result updated_result(const CommandLine &input,
                                        const std::vector<CommandChoice> &choices) const;
    // 選択だけを動かす道（moved・paged・selected_at・with_visible）はこの 1 本で、前の結果を
    // そのまま共有し、窓の先頭を list_window_first で寄せる。
    [[nodiscard]] CommandPalette reselected(std::size_t selected) const;
    // 前・次は両端で回り込む。
    [[nodiscard]] CommandPalette moved(CommandEdit direction) const;
    // 1 画面ぶん（visible 行）・先頭・末尾は端で止まる。
    [[nodiscard]] CommandPalette paged(CommandEdit direction) const;
    // 結果が「新しいファイル」の行 1 つだけか。使う人が選んだ行ではないので、後から届いた候補に
    // 選択を譲る（ADR 0064 の 2026-12-29 の追補の決定 4）。
    [[nodiscard]] bool lists_only_new_file() const;
    // 結果の index 番目（範囲の中であること）。
    [[nodiscard]] const CommandChoice &row(std::size_t index) const;
    CommandLine input_;
    std::size_t selected_;
    std::size_t first_;
    std::size_t visible_;
    // 開いたときの編集モード（面を開いている間は変わらない）。
    PaletteMode mode_;
    // 開くときに受け取った候補の列（ADR 0060 の決定 1）。入力が変わっても同じ列を指し、変わるのは
    // extended が後ろへ伸ばすときだけ（ADR 0062 の決定 16）。
    Entries entries_;
    std::shared_ptr<const Result> result_;
};
} // namespace nenenib::core
