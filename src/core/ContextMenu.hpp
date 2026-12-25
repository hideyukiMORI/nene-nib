#pragma once

#include "ContextMenuItem.hpp"
#include "ContextMenuKind.hpp"
#include "ContextMenuLayout.hpp"
#include "ContextMenuMode.hpp"
#include "ContextMenuRequest.hpp"
#include "ContextMenuShape.hpp"
#include "ContextMenuSituation.hpp"
#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "LayoutRect.hpp"
#include "TabMenuSituation.hpp"
#include "VimKeysChoice.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::core
{
// 本文の右クリックのメニューの項目の列（ADR 0078 の追補 #1051）。操作の表の列 context_menu の群と
// 順に並べ、群の変わり目の行に区切り線の印を立てる。使えるかは列の need と Vim の鍵の列と situation
// で決める。
[[nodiscard]] std::array<ContextMenuItem, context_menu_size>
context_menu_items(const ContextMenuSituation &situation) noexcept;

// タブの右クリックのメニューの項目の列（ADR 0078 の追補 #1790）。操作の表の列 tab_menu の群と順に
// 並べ、群の変わり目の行に区切り線の印を立てる。使えるかは列の need と situation で決める。
[[nodiscard]] std::array<ContextMenuItem, tab_menu_size>
tab_menu_items(const TabMenuSituation &situation) noexcept;

// 左の木の右クリックのメニューの項目の列（#1014・ADR 0204 の決定 4）。操作の表の列 explorer_menu の
// 群と順に並べる。entry
// はファイルかフォルダの行を選んでいるか（開く・名前の変更・ごみ箱へが要る）。
[[nodiscard]] std::array<ContextMenuItem, explorer_menu_size>
explorer_menu_items(bool entry) noexcept;

// 木のメニューの行の右端の鍵の表示（木の中の鍵・Enter a A F2 Delete）。
[[nodiscard]] std::string_view explorer_menu_key(EditorOperation operation) noexcept;

// タブのメニューの行の右端の鍵の表示。そのモードで鍵のある操作（保存・名前を付けて保存・閉じる）
// だけ shown_chord を key_chord_label で、ほかは空。
[[nodiscard]] std::string tab_menu_key(EditorOperation operation, EditMode mode,
                                       VimKeysChoice keys = VimKeysChoice::vim);

// 行の右端の鍵の表示。通常モードと全面プレビューは通常モードの shown_chord を key_chord_label で、
// Vim の INSERT は同じ鍵のうち INSERT で効くもの（クリップボードと全選択）、Vim の NORMAL と VISUAL
// は 表の Vim の鍵の列。無ければ空。Vim のモードで重なる鍵を Windows の側に合わせる答えなら、その
// 鍵がある操作はその鍵（windows_chord・ADR 0210）。
[[nodiscard]] std::string context_menu_key(EditorOperation operation, ContextMenuMode mode,
                                           VimKeysChoice keys = VimKeysChoice::vim);

// Vim の NORMAL と VISUAL でメニューから選ぶと engine に流す鍵の列（鍵の記法）。ほかの所と、列の
// 無い項目は空。Windows の側に合わせる答えの「すべて選択」は、鍵の Ctrl+A と同じ字単位の VISUAL の
// 列で、INSERT でも同じ列（先に INSERT を抜ける・ADR 0210 の決定 3）。
[[nodiscard]] std::string_view
context_menu_vim_keys(EditorOperation operation, ContextMenuMode mode,
                      VimKeysChoice keys = VimKeysChoice::vim) noexcept;

// F1 の一覧から選んだ操作を、Vim の鍵の列の道（メニューと同じ）へ流すか（追補 #1051）。Vim の
// NORMAL と VISUAL で、メニューに通常モードの条件を持って載る操作（切り取り・コピー・貼り付け・
// 削除・すべて選択）だけ。検索と置換は今までの一覧の道（`/` と `:%s/` の入力行）のまま。
[[nodiscard]] bool listed_vim_routed(EditorOperation operation, ContextMenuMode mode) noexcept;

// 面と行と区切り線の矩形（行と区切り線の並びは request.kind のメニュー）。幅は 左右の余白 ＋ 名前
// ＋ 空き ＋ 鍵（最小 200 DIP）。開く点から右下へ 開き、bounds
// の右端・下端に収まらなければ点から左・上へ開く。それでも出る分は bounds の左上に 寄せる。
[[nodiscard]] ContextMenuLayout context_menu_layout(const ContextMenuRequest &request) noexcept;

// 点が載っている項目の番号。区切り線と上下の空きと面の外は値なし。
[[nodiscard]] std::optional<std::size_t> context_menu_hit(const ContextMenuLayout &layout,
                                                          std::int32_t x, std::int32_t y) noexcept;

// 行の内側（左右 12 DIP）。名前は左寄せ、鍵の表示は右寄せでこの中に描く。
[[nodiscard]] LayoutRect context_menu_row_inside(const ContextMenuLayout &layout,
                                                 std::size_t index) noexcept;
} // namespace nenenib::core
