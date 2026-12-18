#pragma once

#include <cstdint>

namespace nenenib::core
{
// 操作の割り当ての表が使う鍵だけの閉じた一覧（ADR 0078 の決定 2）。主キーとテンキーの + - 0 は
// ui の写しが同じ値にする。鍵を足すと表示名の switch がコンパイルで落ちる（CPP-002）。
enum class OperationKey : std::uint8_t
{
    o,
    s,
    t,
    w,
    p,
    d,
    z,
    y,
    f1,
    f4,
    f6,
    tab,
    plus,
    minus,
    zero,
    space,
    // `\`（JIS の ¥ と ろ の 2 つの物理キーを ui が同じ値に写す・ADR 0148 の決定 6）。
    backslash,
    m,
    // Ctrl+Shift+V の文字だけの貼り付け（ADR 0157 の決定 2）。
    // Shift なしの Ctrl+V は表に行を置かない（ui の今の貼り付けの道のまま）。
    v,
    // Ctrl+Shift+E のエクスプローラー（ADR 0162 の決定 7）。Shift なしの Ctrl+E は通常モードの
    // Emmet の展開（#2366）で、Vim では表に行を置かない。
    e,
    // 修飾なしの F5 の日時の挿入（ADR 0175 の決定 3）。
    f5,
    // 通常モードの検索・置換・行へ移動の Ctrl+F・Ctrl+H・Ctrl+G と F3 / Shift+F3（ADR 0174 の
    // 決定 1）。Vim の `gg` の `g` とは関係が無い。
    f,
    h,
    g,
    f3,
    // 通常モードの Ctrl+N の新しいタブ（メモ帳の鍵・施主決定 D82・#1395）。Vim では表に行を
    // 置かない（Vim の Ctrl-n とは別のモード）。
    n,
    // Ctrl+Shift+R のルートのフォルダを選ぶ（施主決定 2026-11-11・#1495・ADR 0162 の追補）。
    // Shift なしの Ctrl+R は表に行を置かない（Vim の redo と INSERT・入力行のレジスタの挿入）。
    r,
    // 切り取り・コピー・すべて選択の Ctrl+X / C / A と、削除の Delete（ADR 0078 の追補 #1051）。
    // ui の operation_chord は写さない（鍵は今の道のまま・表示だけに使う）。
    x,
    c,
    a,
    delete_key,
    // 修飾なしの F12 の定義へ移動（ADR 0190 の決定 8・両モード）。
    f12,
    // Ctrl+, の設定（施主決定 D102・#1836）。両方のモードで効く。
    comma,
    // 通常モードの Ctrl+I の補完（2 つ目の鍵・施主決定 D104・IME が Ctrl+Space を取る環境の
    // 逃げ道）。Vim では表に行を置かない（Vim の Ctrl-I は Tab とジャンプ）。
    i,
    // 修飾なしの F8 と Shift+F8 の次・前の診断へ（#1939・VS Code と Visual Studio
    // の「次の問題へ」）。両モード。
    f8,
    // 修飾なしの F2 の名前を変更（#2004・ADR 0194 の決定 7・VS Code と同じ）。両モード。
    f2,
    // Ctrl+. のクイックフィックス（#2005・ADR 0194 の決定 8・VS Code と同じ）。両モード。
    period,
    // 通常モードの Ctrl+/ の行コメントの切り替え（#2150・ADR 0165 の追補 A4・VS Code と同じ）。ui
    // は 仮想キー VK_OEM_2（US と日本語の配列の `/` の鍵）を写す。
    slash,
    // 修飾なしの F11 の全画面表示の切り替え（#2234・ADR 0199 の 2026-12-10 の追補）。両モード。
    f11
};
} // namespace nenenib::core
