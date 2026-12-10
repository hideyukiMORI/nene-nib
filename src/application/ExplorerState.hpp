#pragma once

#include "ExplorerTree.hpp"
#include "VimSearchDirection.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace nenenib::application
{
// エクスプローラーの状態（ADR 0162 の決定 3）。窓に 1 つで、タブの切り替えでは変わらない。
// tree は設定 root から作った木、selected は見えている行（tree.visible_rows()）の位置、focused は
// 面に焦点があるか、first_visible は面の見えている行の先頭。hovered はマウスを載せた画面の行
// （見えている行の列の位置・ルート名の行は数えない・#1390）で、木の行ではなく画面の位置で持つ
// （ホイールで行が送られたら、ポインタの下の別の行が載った行になる）。出ているかは設定 explorer
// が決め、 ここには持たない。開いているフォルダと選択は保存しない。どの欄も単独で妥当な値なので公開
// aggregate（CPP-003）。
// 面の鍵の段 1（#2119・ADR 0162 の 2026-12-07 の追補）: g_pending は `g` の 1 打目を待っている印
// （面の鍵と使う人の操作でない意図のほかで消える・Vim の engine の待ちは使わない）。searched と
// searched_direction は最後に確定した `/` `?` の語と向き（`n` `N` が読む・空なら探さない）。
// search_origin_path と search_origin と search_origin_first は `/` `?` を開いたときの選択の経路・
// 行・先頭（打っている間に当たりへ動かした選択を Esc で戻す先。戻すのは経路で引き、経路の無い
// 「…」の行か見えなくなったときだけ行の番号を使う）。
// ファイル操作（#1014・ADR 0204 の決定 3・7）: naming_path は名前の入力行を開いたときの対象（新しい
// ファイル・フォルダは作るフォルダ、名前の変更は変える項目の経路・裏で行がずれても取り違えない）、
// wanted_path は操作の後の読み直しが届いたら選ぶ行の経路（作った行・名前を変えた後の行）。
struct ExplorerState
{
    core::ExplorerTree tree;
    std::optional<std::size_t> selected;
    bool focused = false;
    std::size_t first_visible = 0;
    std::optional<std::size_t> hovered = std::nullopt;
    bool g_pending = false;
    std::string searched{};
    core::VimSearchDirection searched_direction = core::VimSearchDirection::forward;
    std::optional<std::size_t> search_origin = std::nullopt;
    std::optional<core::FilePath> search_origin_path = std::nullopt;
    std::size_t search_origin_first = 0;
    std::optional<core::FilePath> naming_path = std::nullopt;
    std::optional<core::FilePath> wanted_path = std::nullopt;
};
} // namespace nenenib::application
