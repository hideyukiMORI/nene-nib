#pragma once

#include "DisplayLanguage.hpp"

#include <cstdint>
#include <string_view>

namespace nenenib::core
{
// Ctrl+P の候補の出どころの印（ADR 0060 の決定 3）。folder は同じフォルダの候補（ADR 0062 の
// 決定 11）。bookmark は登録、bookmarked_tab は登録済みのタブ（ADR 0063）。document_format は
// 保存の形の候補（ADR 0010 の追補 #1049 の決定 2）で、その面の候補の列はこの印の候補だけ。
// project_hit はプロジェクトの全文検索の当たり（ADR 0167 の決定 1）。diagnostic は開いている
// タブの診断（#1939）。Ex
// のコマンドの候補は印なし。値が増えたら 出どころで絞る関数と補足の文言の switch
// が落ちる（CPP-002）。
enum class PaletteOrigin : std::uint8_t
{
    tab,
    bookmarked_tab,
    bookmark,
    history,
    folder,
    document_format,
    project_hit,
    diagnostic,
    // 言語サーバーの参照の答え（#1947）。
    reference,
    // 言語サーバーの記号の答え（#1955）。
    symbol,
    // 言語サーバーのクイックフィックスの答え（#2005）。
    code_action,
    // 今の文書の Vim のマーク（#1932・ADR 0197 の決定 2）。
    mark,
    // 登録したフォルダ（root のブックマーク・ADR 0198 の決定 2）。`*` の出どころ（bookmarks）に
    // 混ぜ、files の検索にも出す。選ぶと root を切り替える。
    folder_bookmark,
    // 状態を見るだけの Vim の一覧の行（#2193 の段 2）。出どころは同じ名前の PaletteScope。
    register_line,
    jump_line,
    change_line,
    message_line,
    // `:e` に渡した、まだ無いファイルの名前（#2538・ADR 0064 の 2026-12-29 の追補）。files に
    // だけ、ほかの候補の後ろに出す。選ぶとその名前の空の文書を開く。
    new_file
};

// 行の右に添える補足の文言（ADR 0060 の決定 3）。文は表示言語の文の表（#1019）。
[[nodiscard]] std::string_view palette_origin_label(PaletteOrigin origin,
                                                    DisplayLanguage language) noexcept;
} // namespace nenenib::core
