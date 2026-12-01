#pragma once

#include "CommandChoiceKind.hpp"
#include "CommandLine.hpp"
#include "DisplayLanguage.hpp"
#include "DisplayText.hpp"
#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "PaletteMode.hpp"
#include "PaletteOrigin.hpp"
#include "PaletteScope.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{
struct CommandChoice
{
    DisplayText label;
    std::string command;
    CommandChoiceKind kind;
    // 題名の後ろに muted で添える補足（ADR 0057 の決定 7）。タブの候補ではファイルのあるフォルダ
    // （無題は無し）、Ex の候補では無し。
    std::optional<DisplayText> detail = std::nullopt;
    // 候補の出どころの印（ADR 0060 の決定 3）。Ex のコマンドの候補は印なし。
    std::optional<PaletteOrigin> origin = std::nullopt;
    // 操作の一覧の候補の操作（ADR 0078 の決定 6）。ほかの候補は無し。作る所は必ず書く。
    std::optional<EditorOperation> operation;
    // 行の右端に見せる鍵の表示名（`Ctrl+S`）。鍵の無い操作とほかの候補は空。作る所は必ず書く。
    std::string key;
    // 焦点のとき字の大きさと字体を決める前に本文で見せる行か（生成した字の値の候補の行だけ・打った
    // 値の行は見せない・ADR 0150 の 2026-12-01 の追補の決定 3）。
    bool previews = false;
};

[[nodiscard]] std::vector<CommandChoice> palette_choices(const CommandLine &input);
// 入力行（Ex の行、または Ctrl+P の `:` で始まる行）が字体の名前の補完を求めているか（#597・D58）。
// 真のときだけ controller が字体の一覧を読む。
[[nodiscard]] bool completes_font_family(std::string_view input);
// 操作の一覧の候補（ADR 0078 の決定 6・11）。操作の表のうち mode で使える操作だけで、query が
// 空なら operation_texts の順、あれば名前・読み・鍵の表示名に match_score を当てた一番良い点の
// 小さい順（同点は表の順）。どれにも当たらない操作は外す。説明は照合しない。
// 名前と説明は language の文、照合は名前・読み（日本語のときだけ）か短い名前（英語・中国語）・鍵の
// 表示名（ADR 0123 の追補 2026-11-13 の決定 6）。
[[nodiscard]] std::vector<CommandChoice> operation_choices(std::string_view query, EditMode mode,
                                                           DisplayLanguage language);
// Vim の NORMAL / VISUAL では、切り取り・コピー・貼り付け・削除・すべて選択（右クリックのメニューで
// 通常モードの条件を持つ 5 つ）の鍵の表示を表の Vim
// の鍵の列にし、そのモードの列が無い操作は出さない （ADR 0078 の追補 #1051）。EditMode の口は
// palette_mode_of と同じ。
[[nodiscard]] std::vector<CommandChoice> operation_choices(std::string_view query, PaletteMode mode,
                                                           DisplayLanguage language);
// Ctrl+P の候補の列の絞り込みと順（ADR 0060 の決定 4）。scope に入る候補だけを残し（files は印の
// ある候補の全部・commands はこの関数の外なので空）、query が空なら列の順、あれば名前に
// match_score（大文字と小文字を区別しない部分列）、名前に当たらなければ「場所＋名前」に当てて
// 固定の罰点を足す。点の小さい順で、同点は列の順。結果は entries の中の位置の列で、候補の写しを
// 作らない（ADR 0062 の決定 1）。
[[nodiscard]] std::vector<std::size_t> listed_positions(const std::vector<CommandChoice> &entries,
                                                        PaletteScope scope, std::string_view query);
// 同じ候補列の有効な位置だけを、同じ採点と元位置の順で照合する（ADR 0091）。位置は保持しない。
[[nodiscard]] std::vector<std::size_t> listed_positions(const std::vector<CommandChoice> &entries,
                                                        PaletteScope scope, std::string_view query,
                                                        std::span<const std::size_t> positions);
} // namespace nenenib::core
