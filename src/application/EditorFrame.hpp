#pragma once

#include "Appearance.hpp"
#include "CaretMotionClock.hpp"
#include "CaretView.hpp"
#include "CommandLine.hpp"
#include "CommandPaletteView.hpp"
#include "CompletionView.hpp"
#include "CompositionView.hpp"
#include "ContextMenuView.hpp"
#include "DiagnosticCounts.hpp"
#include "DisplayForm.hpp"
#include "DisplayLanguage.hpp"
#include "DisplayText.hpp"
#include "DocumentView.hpp"
#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "EditorSettings.hpp"
#include "ExplorerView.hpp"
#include "GhostText.hpp"
#include "GridRowView.hpp"
#include "IdlePlayView.hpp"
#include "ImeStance.hpp"
#include "InputLineView.hpp"
#include "LineNumber.hpp"
#include "LineView.hpp"
#include "LinkCardView.hpp"
#include "LspSignature.hpp"
#include "MinimapFrame.hpp"
#include "OperationGuide.hpp"
#include "OtherFrame.hpp"
#include "Palette.hpp"
#include "PaneGutters.hpp"
#include "PaneSide.hpp"
#include "PreviewFrame.hpp"
#include "SettingsIssue.hpp"
#include "SettingsView.hpp"
#include "SplitLayout.hpp"
#include "SplitShare.hpp"
#include "StartScreenView.hpp"
#include "StatusItems.hpp"
#include "SyntaxPalette.hpp"
#include "TextDropView.hpp"
#include "TextLayoutFailure.hpp"
#include "TitleBarInput.hpp"
#include "TitleBarTarget.hpp"
#include "VimKeysQuestion.hpp"
#include "VimMode.hpp"
#include "ZenMode.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace nenenib::application
{
// UI が写すだけの表示値（ARC-011）。どのメンバーも検証済みの値なので公開 aggregate。
// lines は見えている行だけで、本文の全体は載らない（ADR 0009 の決定 6）。
struct EditorFrame
{
    std::vector<LineView> lines;
    CaretView caret;
    core::LineNumber first_visible;
    std::size_t total_lines;
    core::Appearance appearance;
    core::Palette palette;
    // 本文の構文の色（テーマの body・ADR 0156 の決定 10）。renderer は LineView の colors の役割を
    // core::syntax_color でここから引く。
    core::SyntaxPalette body;
    core::EditMode mode;
    // Vim のモード。窓は NORMAL のあいだ IME を切るのにこれを読む（ADR 0014 の決定 5）。
    // 通常モードのときは意味を持たない（mode_label にも出ない）。
    core::VimMode vim_mode;
    // IME の構え（ADR 0061 の決定 1）。ui はこの値の変わり目を実行するだけ。
    ImeStance ime;
    std::string_view mode_label;
    // 録画中のマクロの名前（`q{a-z}` から `q` まで・ADR 0046 の決定 8）。Vim モードのあいだ
    // だけ値を持ち、renderer がモード表示の隣に `recording @a` を muted で描く。
    std::optional<char> recording;
    // 本文の変換中の文字列。キャレットの位置に差し込んで描く（ADR 0014 の決定 2）。
    std::optional<CompositionView> composition;
    // 入力行（面・Ex の行・検索の行）の変換中の文字列（ADR 0061 の決定 4）。入力行が開いていれば
    // こちらに載り、composition は空。両方が同時に値を持つことは無い。
    std::optional<CompositionView> command_composition;
    DocumentView document;
    std::array<core::DisplayText, core::status_item_count> status_items;
    core::EditorSettings settings;
    // 起動時と設定変更時だけ告知する。本文の次のキーで繰り返し表示しない（ADR 0020）。
    std::optional<SettingsIssue> settings_failure;
    // 開いている入力行の見え方（Ex・設定一覧・検索の 1 本・ADR 0032 の決定 1）。
    std::optional<core::InputLineView> command_line;
    // 知らせの 1 行。裏で読み込み中の文書があれば「読み込み中: <題名> 37%」（ADR 0159 の決定 4）。
    std::optional<core::DisplayText> command_message;
    std::optional<CommandPaletteView> command_palette;
    // 帯の順のタブの表示値（ADR 0056 の決定 7）。アクティブの分は document と同じ値で、ほかは
    // 置いたときに作った値を並べるだけ。active_tab は帯の上のアクティブの位置（0 始まり）。
    std::vector<DocumentView> tabs;
    std::size_t active_tab;
    // 帯の送り量（DIP・アクティブなタブが見える所へ application が直した値）と、マウスを載せて
    // いる帯の要素（ADR 0056 の決定 7）。renderer は配置の入力にこの 2 つを渡す。
    std::int32_t tab_scroll;
    std::optional<core::TitleBarTarget> hovered;
    // 最後の 1 つのタブを閉じる意図の 1 回だけ立つ（D22）。ui はこれを見て窓を閉じる。
    bool closing;
    // Ex の `:tabclose` が閉じたいタブの帯の位置（ADR 0057 の決定 6）。closing と同じく 1 意図の
    // 1 回だけ立つ。ui は意図を送った結果を受ける 1 か所でこれを見て、× と同じ閉じる流れ
    // （未保存なら確認・最後の 1 本なら窓を閉じる）を呼ぶ。controller はタブを閉じない。
    std::optional<std::size_t> close_request;
    // 操作の一覧で選ばれた操作（ADR 0078 の決定 8）。close_request と同じく 1 意図の 1 回だけ立つ。
    // ui は意図を送った結果を受ける 1 か所でこれを見て run_operation を呼ぶ。controller は操作を
    // 実行しない。
    std::optional<core::EditorOperation> operation_request;
    // 開いた文書に格子表示を聞く（ADR 0140 の決定 2）。EditorDelivery と同じ値。
    bool display_question;
    core::OperationGuide guide;
    std::optional<TextLayoutFailure> layout_failure{};
    float horizontal = 0;
    // 現在の文書の表示形式（ADR 0140 の決定 3）。本文の文字組みの保持は表示形式ごとに意味が違うので
    // frame の鍵に入れる。renderer は読むだけ（ステータスバーの印）。
    core::DisplayForm display = core::DisplayForm::text;
    // 開いたときの問いの答えを待っている（ADR 0140 の決定 2）。lines は空で、renderer は本文を
    // 描かず背景と帯とステータスバーだけを描く（本文の文字組みを作らない）。
    bool display_pending = false;
    // 格子の見えている画面行（ADR 0140 の決定 5）。display が grid のときだけ値を持ち、lines は空。
    // 画面の下に半分かかる画面行も含む。
    std::vector<GridRowView> grid{};
    // grid を作るのに 1 文字ずつ歩いた塊の部分の数（GridCells::scanned・数える口）。ASCII の行は
    // 割り算だけなので 0。
    std::size_t grid_scanned = 0;
    // grid の検索の当たりを照合するのに本文から読んだバイト数（数える口・#556）。
    // 見えている画面行の範囲に、一致の長さの上限ぶんの余裕と文脈の 1 文字を
    // 前後に足した分だけで、行の全体ではない。
    std::size_t grid_searched = 0;
    // 操作中の枠の lines を作るのに字句器へ通した行の数（遡りと見えている行・数える口・ADR 0156 の
    // 決定 8・9）。字句器を持たない言語・格子・問いの間は 0。
    std::size_t syntax_lexed = 0;
    // 枠の配置・操作中の枠の側ともう 1 つの枠（ADR 0148 の決定 8）。1 枠では none・first・値なし。
    // 描く所は pane_layouts の first / second のうち active_side の側に操作中の枠を置く。
    core::SplitLayout layout = core::SplitLayout::none;
    // 境界の位置（ADR 0148 の 2026-11-22 の追補の決定 1）。描く所は PaneSplit{layout, share} で
    // pane_layouts を引く。
    core::SplitShare share{};
    // 枠ごとの行番号の欄の桁（#1936）。描く所は PaneSplit{layout, share, gutters} で pane_layouts
    // を 引く（窓の当たりと同じ EditorController::pane_gutters の値）。
    core::PaneGutters gutters{};
    core::PaneSide active_side = core::PaneSide::first;
    // 本文の枠かプレビューの枠（ADR 0155 の決定 1・11）。
    std::optional<OtherFrame> other{};
    // 全面の Markdown プレビュー（ADR 0155 の改訂 15）。値があれば renderer は gutter と本文と
    // もう 1 つの枠を描かず、本文の面の全部にこれを描く（タブの帯とステータスバーは残す）。lines と
    // grid は空で、other は値なし。
    std::optional<PreviewFrame> full_preview{};
    // エクスプローラーの面（ADR 0162 の決定 3・8）。設定 explorer が on のときだけ値を持つ。
    std::optional<ExplorerView> explorer{};
    // ミニマップ（ADR 0171 の決定 1〜4）。設定 minimap がオンで全面プレビューでないときだけ値を
    // 持つ（オフの frame は add_minimap が最初の 1 行で返り、既定の値なし）。renderer
    // は値が無ければ 面の配置も描画も最初の 1 行で返る。
    std::optional<MinimapFrame> minimap{};
    // アクティブな文書の診断の件数（ADR 0161 の決定 4）。renderer は core::diagnostic_count_item で
    // ステータスバーの右端の項目にし、status_bar_layout にも同じ値を渡す（ui は数え直さない）。
    core::DiagnosticCounts diagnostic_counts{0, 0, core::DiagnosticsCount::complete};
    // キャレットの上の診断の文（決定 4・core::diagnostic_notice）。command_message があれば値なし
    // （ほかの知らせが勝つ）で、renderer は知らせの欄に同じ描き方で書く。状態に積まない。
    std::optional<core::DisplayText> diagnostic_message{};
    // アクティブな文書を受ける言語サーバーの進み具合か起動中の 1 行
    // （ADR 0160 の 2026-11-22 の追補・EditorController::language_server_status と
    // 同じ値）。renderer は core::status_server_text で件数の後ろに並べて右端の欄へ書く
    // （#1950 のレビュー R2）。
    std::optional<core::DisplayText> language_server_status{};
    // 言語サーバーがアクティブな文書を受けているか（EditorController::language_server_served と
    // 同じ値・#1950 のレビュー R3）。真なら右端の欄は進み具合の有無を問わず一定の幅
    // （core::status_server_item が server）。
    bool language_server_served = false;
    // 起動画面（ADR 0172 の決定 1・2）。出る条件（start_screen_shown）が真のときだけ値を持つ。
    // renderer は値があれば本文の案内の代わりにこれを操作中の枠に描く（段 2・#1018）。
    std::optional<StartScreenView> start_screen{};
    // 解決済みの表示言語（ADR 0123 の追補 2026-11-13 の決定 3・#1019）。状態の display_language と
    // 同じ値で、ui は画面の文をこの言語で引く（ui は設定も OS も読まない）。
    core::DisplayLanguage language = core::DisplayLanguage::japanese;
    // Vim のモードで描かない最後の改行があるか（eol の旗・ADR 0188 の決定 4）。lines と total_lines
    // は除いた本文の行で、真なら最後の行の後ろに改行がもう 1 つある。renderer は読まない。
    bool hidden_line_break = false;
    // 本文の右クリックのメニュー（ADR 0078 の追補 #1051）。開いている間だけ値を持ち、renderer は
    // ほかの全部の上に描く。
    std::optional<ContextMenuView> context_menu{};
    // 札を出しているタブの帯の位置（#1789・ADR 0056 の #1789 の追補）。札の段が shown で、載せた
    // 要素がタブ（本体か ×）のときだけ値を持つ。renderer は帯の配置とこの位置のタブの経路から札を
    // 描く（文は core::tab_tip_text）。
    std::optional<std::size_t> tab_tip{};
    // 補完の面（ADR 0169 の決定 4・ADR 0190 の決定 5）。面が見えている間だけ値を持ち、renderer は
    // キャレットの下（入らなければ上）に描く（置き場は core::completion_face_layout）。
    std::optional<CompletionView> completion{};
    // hover の札の文（ADR 0190 の決定 6）。言語サーバーの答えの平文を core::hover_tip_text が
    // 12 行に切った値で、答えの文脈（文書・revision・キャレット）が今と同じ間だけ値を持つ。
    // renderer はキャレットの上（入らなければ下）に札を描く。
    std::optional<std::string> hover{};
    // 引数の情報の札（#1959・ADR 0191 の決定 6）。挿入中にキャレットが答えの行にある間だけ値を
    // 持つ。renderer はキャレットの行の上（入らなければ下）に hover
    // の札と同じ部品で描き、今の引数を 強める。
    std::optional<core::LspSignature> signature{};
    // プレビューのリンクの札（施主決定 D106・#1869 の段 L2）。札が開いていて、見せている結果の同じ
    // 要素に同じリンクがある間だけ値を持つ。renderer はリンクの下（入らなければ上）に札を描く
    // （置き場は core::link_card_rect・文は core::link_card_texts）。
    std::optional<LinkCardView> link_card{};
    // 設定の面（ADR 0170 の決定 5・2026-11-18 の追補 2・施主決定 D102）。開いている間だけ値を持つ。
    // renderer は値があれば右の引き出しに描く（配置は ui の工程）。
    std::optional<SettingsView> settings_panel{};
    // Vim のモードの鍵の問いの面（ADR 0210）。開いている間だけ値を持ち、renderer
    // は設定の面の上に描く。
    std::optional<VimKeysQuestion> vim_keys_question{};
    // キャレットの動きの進み（ADR 0192 の決定 3）。最後に届いた合図 CaretMotionTick の番号と経過。
    // renderer は設定の caret_motion がオンのときだけ読む（オフの道は欄を読まない）。
    core::CaretMotionClock caret_motion{};
    // 打ったときの粒（ADR 0192 の追補・#1979）。caret_sparks は最後に届いた合図の粒の時計、typed は
    // 使う人が打った文字が本文に入った打鍵の通し番号（設定の caret_sparks がオンの間だけ数える・貼
    // り付け・再生・`.`・undo・移動では増えない）。renderer は設定がオンのときだけ読み、番号が前の
    // frame と違えばキャレットの所に粒を散らす（向きと速さはこの番号から決まる）。
    core::CaretMotionClock caret_sparks{};
    std::uint32_t typed = 0;
    // ゴーストテキスト（ADR 0200 の決定 2・3・#2137）。`features=ghosttext` がオンで、補完の面が
    // 見えていて Tab の確定が字を足し、キャレットが行末にある間だけ値を持つ（格子・巨大な行の窓・
    // 変換中・Vim の engine の補完の中では値なし）。renderer は lines
    // の枠（操作中の枠）のキャレット の行にだけ描く。
    std::optional<GhostText> ghost{};
    // 起動画面を放置したときの遊びの演出（ADR 0203 の決定 3・#2205）。演出の最中と、止めてから元に
    // 戻るまでの約 0.15 秒だけ値を持つ。renderer
    // は起動画面を描いた後に、値があるときだけ絵を重ねる。
    std::optional<core::IdlePlayView> idle_play{};
    // 落とす位置の印（#2186 の段
    // 1）。選んだ文字を掴んで操作中の枠の上を動かしている間だけ値を持つ。 renderer
    // は操作中の枠の印の行に縦の線を描き、その間はふつうのキャレットを描かない。
    std::optional<TextDropView> text_drop{};
    // Zen か（ADR 0208 の決定 1）。renderer は on のとき帯・ステータスバー・行番号の地を描かず、
    // core の Zen の配置（zen_body・zen_status_bar）で本文と下の 1 行を描く。
    core::ZenMode zen = core::ZenMode::off;
    // Zen の下の 1 行の右の字数（決定 7・改行を除くコードポイント）。Zen でないときと 1 MiB を
    // 超える本文では値なし。
    std::optional<std::size_t> zen_characters{};
    // Vim の showcmd の字（#2356・D170 の (4)(5)・core::vim_shown_command）。Vim のモードの NORMAL
    // と VISUAL で、設定の showcmd がオンで入力行が開いていない間だけ字を持つ。空なら renderer
    // は欄も 文字組みも作らず、案内（guide）は字がある間だけ引っ込む。
    std::string shown_command{};
};

// 変換中か（本文と入力行のどちらかに変換がある・ADR 0061 の決定 4）。ui が変換中かを見るのは
// この 1 本。
[[nodiscard]] inline bool composing(const EditorFrame &frame) noexcept
{
    return frame.composition.has_value() || frame.command_composition.has_value();
}

// 表示値から作る帯の配置の入力（ADR 0056 の決定 8・9）。renderer の描画と窓の hit test・
// クリック・hover が同じ値を渡すための 1 本。width は帯の幅（物理画素）。
[[nodiscard]] inline core::TitleBarInput title_bar_input(const EditorFrame &frame,
                                                         std::int32_t width, std::uint32_t dpi)
{
    return core::TitleBarInput{
        width, dpi, frame.tabs.size(), frame.active_tab, frame.tab_scroll, frame.hovered};
}
} // namespace nenenib::application
