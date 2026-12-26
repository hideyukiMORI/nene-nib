#pragma once

#include <cstdint>

namespace nenenib::core
{
// 設定の面に並ぶ機能（ADR 0170 の決定 1・2026-11-18 の追補 1）。今の製品に在る機能だけを値に
// する（まだ無い機能は作る PR が足す）。表 feature_costs はこの宣言の順に 1 行ずつで、値を足すと
// 表の static_assert と写し先の switch がコンパイルで落ちる（CPP-002）。
enum class EditorFeature : std::uint8_t
{
    wrap,
    guide,
    autoindent,
    matchparen,
    easymotion,
    explorer,
    minimap,
    start_screen,
    lsp,
    syntax,
    // キャレットの動き（ADR 0192・#1933・自分の鍵 caret_motion）。
    caret_motion,
    // 打ったときの粒（ADR 0192 の追補・#1979・自分の鍵 caret_sparks）。
    caret_sparks,
    // インデントガイド（ADR 0193 の決定 3・#1975・`features=indentguides`）。
    indent_guides,
    // 不可視文字（ADR 0193 の決定 3・#1977・`features=list`・`:set list`）。
    list,
    // 括弧の色分け（ADR 0193 の決定 3・11・#2093・`features=bracketcolors`）。
    bracket_colors,
    // ゴーストテキスト（ADR 0200 の決定 1〜3・8・#2137・`features=ghosttext`）。
    ghost_text,
    // 起動画面を放置したときの遊びの演出（ADR 0203
    // の決定 7.1・#2205・`features=idleplay`）。
    idle_play,
    // 演出の案ごとの名前（ADR 0203 の決定 7.1 の甲・#2205 段 2・`features=idleplay_ink` など）。
    // A「インクの雫」・B「ペン先が走る」・C「ほどけて組み直る」（段 3）。
    idle_play_ink,
    idle_play_pen,
    idle_play_unravel,
    // Vim のコピーと貼り付けで Windows のクリップボードを使うか（Vim の `clipboard=unnamed`・
    // ADR 0051 の 2026-12-09 の追補・#2232・settings.v8 の自分の鍵 clipboard・既定オン）。
    clipboard,
    // 選んだ文字をマウスで掴んで動かす（#2186 の段 1・`features=dragdrop`・既定オン）。
    drag_drop,
    // 言語サーバーの補完のスニペットを穴埋めとして入れ、Tab で場所を回る（ADR 0200 の 2026-12-11 の
    // 追補・#2258・`features=snippets`・既定オン）。
    snippets,
    // 名前の打ち始めで補完の面を開く（ADR 0200 の決定 7・8・段 2・#2257）。通常モードは
    // `features=quicksuggest`（既定オン）、Vim の INSERT は
    // `features=quicksuggestvim`（既定オフ）。
    quick_suggest,
    quick_suggest_vim,
    // 自分で登録するスニペットの prefix ＋ Tab の展開（ADR 0205 の決定 8・#2264）。通常モードは
    // `features=snippettab`（既定オン）、Vim の INSERT は `features=snippettabvim`（既定オフ）。
    snippet_tab,
    snippet_tab_vim,
    // 補完の確定で `additionalTextEdits`（自動の
    // import・後置の補完の受け手を消す編集）を一緒に当てる （ADR 0200 の 2026-12-11 の追補・段
    // 3・#2266・`features=autoimport`・既定オン）。オフの間は 追加の編集を持つ候補を面に出さない。
    auto_import,
    // 外で変わったファイルを、未保存の変更が無ければ聞かずに読み直す（Vim の `autoread`・ADR 0202
    // の決定 8・#2327・`features=autoread`・既定オン）。オフの間は読み直さずに印と 1 行だけ。保存の
    // 時の確かめと問いはこの切り替えに依らない。
    autoread,
    // Vim の打ちかけの鍵と VISUAL の大きさをステータスバーの右に出す（Vim の 'showcmd'・D159・
    // D170 の (4)(5)・#2356・`features=showcmd`・既定オン）。
    show_command,
    // Emmet の鍵（#2366・#2321 の段 2b・D133・D177・ADR 0201 の 2026-12-18 の追補）。`emmet`（既定
    // オン・HTML・XML・PHP で鍵で広げる）・`emmettab`（既定オン・通常モードの Tab でも広げる）・
    // `emmetmarkdown`（既定オフ・Markdown でも鍵で広げる）・`emmetstrict`（既定オフ・Tab で広げる
    // 場面を厳しい線にする・D177 の (1)）・`emmetfirst`（既定オフ・補完の面より記号を含む省略記法を
    // 先にする・D177 の (2)）。
    emmet,
    emmet_tab,
    emmet_markdown,
    emmet_strict,
    emmet_first,
    // 閉じタグの自動挿入（#2128 の段 3・#2419・ADR 0209 の決定 7・D181 の
    // (4)・`features=closetag`・ 既定オン）。`>` で閉じタグを入れるのと `</`
    // で名前を補うのの両方・通常モードと Vim の INSERT の両方を 1 つで切り替える。
    close_tag,
    // Emmet の鍵で広げる文書を足す（#2321 の段 2f・D177 の (3)・ADR 0201 の段 2f の追補）。
    // `emmetjsx`（既定オフ・`.jsx` `.tsx` で上流の jsx の形）・`emmetvue`（既定オン・`.vue` の
    // テンプレート）・`emmetsvelte`（既定オン・`.svelte` のマークアップ）。どれも `emmet`
    // もオンのとき。
    emmet_jsx,
    emmet_vue,
    emmet_svelte,
    // タイプライターの音（ADR 0211・#2249・既定オフ）。`typewriter` がオン・オフで、
    // `typewriter_office` `typewriter_electric` は 2 番目からの種類（どちらも無ければ 1 番目・1
    // つを オンにするとほかの種類は消える）。音の入っていないビルドでは設定の行と候補に出さない
    // （feature_offered）。
    typewriter,
    typewriter_office,
    typewriter_electric
};
} // namespace nenenib::core
