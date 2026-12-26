#pragma once

#include "CostTier.hpp"
#include "DisplayLanguage.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "FeatureCost.hpp"
#include "FeatureStorage.hpp"
#include "SettingsPreset.hpp"
#include "SpeedSummary.hpp"
#include "TypingSoundMaterial.hpp"
#include "UiMessage.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::core
{
// 基準の 1 打鍵（µs）。eng/perf-reference.json の `key-to-frame-single` の採用値 0.641 ms を写す
// （ADR 0170 の決定 5・機械ごとの実測は読まない・「見込み」の基準）。
inline constexpr std::uint16_t reference_single_key_us = 641;

// 機能の表（ADR 0170 の決定 1・2・2026-11-18 の追補 1・3）。EditorFeature の宣言の順に 1 行ずつ。
// 測った数字（single_key_delta_us・bench）は docs/quality/feature-costs.md の行を写したもので、
// 文書の行と表の一致は試験 `--feature-costs` が見る。数字を変えるときは文書と同じ PR で変える。
inline constexpr std::array<FeatureCost, 42> feature_costs{{
    {EditorFeature::wrap, "wrap", true, FeatureStorage::own_key, 0, "", false,
     UiMessage::settings_wrap_name, UiMessage::settings_wrap_description},
    {EditorFeature::guide, "guide", true, FeatureStorage::own_key, 0, "", false,
     UiMessage::settings_guide_name, UiMessage::settings_guide_description},
    {EditorFeature::autoindent, "autoindent", false, FeatureStorage::own_key, 0, "", false,
     UiMessage::settings_autoindent_name, UiMessage::settings_autoindent_description},
    {EditorFeature::matchparen, "matchparen", true, FeatureStorage::always_on, 17,
     "matchparen-single-key", false, UiMessage::settings_matchparen_name,
     UiMessage::settings_matchparen_description},
    {EditorFeature::easymotion, "easymotion", true, FeatureStorage::always_on, 0, "", false,
     UiMessage::settings_easymotion_name, UiMessage::settings_easymotion_description},
    {EditorFeature::explorer, "explorer", false, FeatureStorage::own_key, 0, "", false,
     UiMessage::settings_explorer_name, UiMessage::settings_explorer_description},
    {EditorFeature::minimap, "minimap", false, FeatureStorage::listed, 0, "", true,
     UiMessage::settings_minimap_name, UiMessage::settings_minimap_description},
    {EditorFeature::start_screen, "start_screen", true, FeatureStorage::always_on, 0, "", false,
     UiMessage::settings_start_screen_name, UiMessage::settings_start_screen_description},
    {EditorFeature::lsp, "lsp", false, FeatureStorage::own_key, 200, "lsp-single-key", true,
     UiMessage::settings_lsp_name, UiMessage::settings_lsp_description},
    {EditorFeature::syntax, "syntax", true, FeatureStorage::per_document, 0, "", false,
     UiMessage::settings_syntax_name, UiMessage::settings_syntax_description},
    {EditorFeature::caret_motion, "caretmotion", false, FeatureStorage::own_key, 0, "", false,
     UiMessage::settings_caret_motion_name, UiMessage::settings_caret_motion_description},
    {EditorFeature::caret_sparks, "caretsparks", false, FeatureStorage::own_key, 0, "", false,
     UiMessage::settings_caret_sparks_name, UiMessage::settings_caret_sparks_description},
    {EditorFeature::indent_guides, "indentguides", false, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_indent_guides_name, UiMessage::settings_indent_guides_description},
    {EditorFeature::list, "list", false, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_list_name, UiMessage::settings_list_description},
    {EditorFeature::bracket_colors, "bracketcolors", false, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_bracket_colors_name, UiMessage::settings_bracket_colors_description},
    // 既定（3 つ目の欄）はこの 1 か所。既定オンなので、切るときの `features=` の書き方は
    // `no_ghosttext`（D131 の (2)・2026-12-06 の hide の決め・測った増分 0.012〜0.020 ms・#2137）。
    {EditorFeature::ghost_text, "ghosttext", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_ghost_text_name, UiMessage::settings_ghost_text_description},
    // 既定オンなので、切るときの `features=` の書き方は `no_idleplay`（D135 の (4) の (b)）。測った
    // 数字は無い（打鍵に何も足さない・組はどれも触らない・ADR 0203 の決定 7.1）。
    {EditorFeature::idle_play, "idleplay", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_idle_play_name, UiMessage::settings_idle_play_description},
    // 案ごとの名前（甲・hide の決め 2026-12-07）。どれも既定オンで、切るときは `no_idleplay_ink`
    // など。オンの案が 1 つならその案、2 つ以上ならその中から選ぶ（ADR 0203 の決定 7.1・#2205 段
    // 2・C の絵は段 3）。
    {EditorFeature::idle_play_ink, "idleplay_ink", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_idle_play_ink_name, UiMessage::settings_idle_play_ink_description},
    {EditorFeature::idle_play_pen, "idleplay_pen", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_idle_play_pen_name, UiMessage::settings_idle_play_pen_description},
    {EditorFeature::idle_play_unravel, "idleplay_unravel", true, FeatureStorage::listed, 0, "",
     false, UiMessage::settings_idle_play_unravel_name,
     UiMessage::settings_idle_play_unravel_description},
    // 自分の鍵（`clipboard=unnamed` / `clipboard=`）。`:set clipboard=` と面のスイッチが同じ鍵を
    // 書く（ADR 0051 の 2026-12-09 の追補・#2232）。打鍵の道には何も足さない。
    {EditorFeature::clipboard, "clipboard", true, FeatureStorage::own_key, 0, "", false,
     UiMessage::settings_clipboard_name, UiMessage::settings_clipboard_description},
    // 既定オンなので、切るときの `features=` の書き方は `no_dragdrop`（#2186 の段 1・採用案の仮の
    // 決め 2）。押しと離しの道だけで、打鍵に何も足さない（測った数字は無い）。
    {EditorFeature::drag_drop, "dragdrop", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_drag_drop_name, UiMessage::settings_drag_drop_description},
    // 既定オンなので、切るときの `features=` の書き方は
    // `no_snippets`（#2258）。補完の確定と穴埋めの
    // 途中だけの道で、打鍵の道に何も足さない（測った数字は無い）。
    {EditorFeature::snippets, "snippets", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_snippets_name, UiMessage::settings_snippets_description},
    // 名前の打ち始めで開く面（ADR 0200 の決定 8・段 2・#2257・D131 の
    // (3)）。通常モードは既定オンで、 切るときは `no_quicksuggest`。Vim の INSERT
    // は既定オフで、入れるときは `quicksuggestvim`。 言語サーバーが running
    // の文書の打鍵の道だけで読む（オフの道に何も足さない・決定 10）。オンの 費用は任意のベンチ
    // `lsp-quick-suggest-key` で設計席が測る（測るまで段の印なし）。
    {EditorFeature::quick_suggest, "quicksuggest", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_quick_suggest_name, UiMessage::settings_quick_suggest_description},
    {EditorFeature::quick_suggest_vim, "quicksuggestvim", false, FeatureStorage::listed, 0, "",
     false, UiMessage::settings_quick_suggest_vim_name,
     UiMessage::settings_quick_suggest_vim_description},
    // 自分で登録するスニペットの prefix ＋ Tab（ADR 0205 の決定 8・#2264）。通常モードは既定オンで
    // 切るときは `no_snippettab`、Vim の INSERT は既定オフ。スニペットを 1 つも読んでいなければ Tab
    // の入口の 1 分岐で抜け、打鍵の道に何も足さない（測った数字は無い）。
    {EditorFeature::snippet_tab, "snippettab", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_snippet_tab_name, UiMessage::settings_snippet_tab_description},
    {EditorFeature::snippet_tab_vim, "snippettabvim", false, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_snippet_tab_vim_name, UiMessage::settings_snippet_tab_vim_description},
    // 補完の確定の自動の import（#2266）。既定オンなので、切るときは `no_autoimport`。確定の 1 回と
    // 答えを面の列に足す所だけで読み、打鍵の道に何も足さない（測った数字は無い）。
    {EditorFeature::auto_import, "autoimport", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_auto_import_name, UiMessage::settings_auto_import_description},
    // 外で変わったファイルの読み直し（ADR 0202 の決定 8・#2327）。既定オンなので、切るときは
    // `no_autoread`。窓が前面に戻った合図の後の確かめの答えでだけ読み、打鍵の道に何も足さない（測った
    // 数字は無い）。
    {EditorFeature::autoread, "autoread", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_autoread_name, UiMessage::settings_autoread_description},
    // showcmd（#2356）。既定オン（Vim と同じ・D159）なので、切るときは `no_showcmd`。打鍵の道には
    // 何も足さず、frame が待ちの状態から字を作る（待ちの無い frame は字も文字組みも作らない）。
    {EditorFeature::show_command, "showcmd", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_show_command_name, UiMessage::settings_show_command_description},
    // Emmet の鍵（#2366・ADR 0201 の 2026-12-18 の追補）。既定オンの 2 つを切るときは `no_emmet`
    // `no_emmettab`、既定オフの 3 つは入れるときに名前を書く。通常モードの Tab の 1
    // 分岐（鍵で広げる 言語の文書の Tab だけ）と、Vim
    // の鍵の入口の既存の言語の比べの後ろで読み、ふつうの字の打鍵に
    // 何も足さない（測った数字は無い）。
    {EditorFeature::emmet, "emmet", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_emmet_name, UiMessage::settings_emmet_description},
    {EditorFeature::emmet_tab, "emmettab", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_emmet_tab_name, UiMessage::settings_emmet_tab_description},
    {EditorFeature::emmet_markdown, "emmetmarkdown", false, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_emmet_markdown_name, UiMessage::settings_emmet_markdown_description},
    {EditorFeature::emmet_strict, "emmetstrict", false, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_emmet_strict_name, UiMessage::settings_emmet_strict_description},
    {EditorFeature::emmet_first, "emmetfirst", false, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_emmet_first_name, UiMessage::settings_emmet_first_description},
    // 閉じタグの自動挿入（#2419・ADR 0209 の決定 7）。既定オンなので、切るときは `no_closetag`。
    // 打った字がちょうど `>` か `/` の 1 字のときだけ読み、ほかの打鍵に足すのは字の比べだけ（測った
    // 数字は無い）。
    {EditorFeature::close_tag, "closetag", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_close_tag_name, UiMessage::settings_close_tag_description},
    // Emmet の鍵で広げる文書（#2321 の段 2f・D177 の (3)）。JSX・TSX は既定オフで、入れるときは
    // `emmetjsx`。Vue・Svelte は既定オンで、切るときは `no_emmetvue` `no_emmetsvelte`。読むのは鍵
    // （Tab・Ctrl+E・`Ctrl+Y ,`）の時だけ（測った数字は無い）。
    {EditorFeature::emmet_jsx, "emmetjsx", false, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_emmet_jsx_name, UiMessage::settings_emmet_jsx_description},
    {EditorFeature::emmet_vue, "emmetvue", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_emmet_vue_name, UiMessage::settings_emmet_vue_description},
    {EditorFeature::emmet_svelte, "emmetsvelte", true, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_emmet_svelte_name, UiMessage::settings_emmet_svelte_description},
    // タイプライターの音（ADR 0211・#2249）。既定オフで、入れるときは `typewriter`。種類の 2
    // 行の名前 は選ぶ欄の値の字と同じ。打鍵の道に足す読みは
    // docs/quality/feature-costs.md（測った数字は無い）。
    {EditorFeature::typewriter, "typewriter", false, FeatureStorage::listed, 0, "", false,
     UiMessage::settings_typewriter_name, UiMessage::settings_typewriter_description},
    {EditorFeature::typewriter_office, "typewriter_office", false, FeatureStorage::listed, 0, "",
     false, UiMessage::settings_typing_sound_office,
     UiMessage::settings_typing_sound_kind_description},
    {EditorFeature::typewriter_electric, "typewriter_electric", false, FeatureStorage::listed, 0,
     "", false, UiMessage::settings_typing_sound_electric,
     UiMessage::settings_typing_sound_kind_description},
}};

// 表の行が宣言の順に並んでいること（行が欠けた・入れ替わった表はここで落ちる）。
[[nodiscard]] consteval bool feature_costs_in_order() noexcept
{
    for (std::size_t index = 0; index < feature_costs.size(); ++index)
    {
        if (std::to_underlying(feature_costs.at(index).feature) != index)
        {
            return false;
        }
    }
    return std::to_underlying(EditorFeature::typewriter_electric) + 1U == feature_costs.size();
}
static_assert(feature_costs_in_order(), "feature_costs follows the EditorFeature declaration");

// 表の行（宣言の順で引く・ARC-001）。
[[nodiscard]] constexpr const FeatureCost &feature_cost(EditorFeature feature) noexcept
{
    return feature_costs.at(std::to_underlying(feature));
}

// 機能の名前（ASCII・`features=` と `:set` の名前）とその逆。表に無い名前は無し。
[[nodiscard]] std::string_view feature_name_of(EditorFeature feature) noexcept;
[[nodiscard]] std::optional<EditorFeature> feature_named(std::string_view name) noexcept;

// 段（決定 2）。delta_us が base_us の 1% 未満 none・5% 未満 low・20% 以下 medium・超えれば high。
// base_us が 0 なら high（割れない基準の上の増分は測れていないと読む）。
[[nodiscard]] CostTier tier_of(std::uint16_t delta_us, std::uint16_t base_us) noexcept;
// 表の行の段。測った行（bench が空でない）だけが値を持ち、background の行は high（追補 3）。
[[nodiscard]] std::optional<CostTier> feature_tier(EditorFeature feature) noexcept;

// 面のスイッチで切れるか（listed と own_key）。always_on と per_document は切れない。
[[nodiscard]] bool feature_switchable(EditorFeature feature) noexcept;
// 今の設定でオンか（追補 1）。listed は `features=` の名前の列、own_key は自分の鍵、always_on と
// per_document は表の既定。`features=` を読むのはこの 1 本と feature_set だけ。
[[nodiscard]] bool feature_enabled(const EditorSettings &settings, EditorFeature feature) noexcept;
// オン・オフを置いた設定。listed は名前と `no_<名前>` を外し、既定と違うときだけ末尾に書く（表に
// 無い名前とほかの名前の順は変えない）。切れない機能は設定をそのまま返す。
[[nodiscard]] EditorSettings feature_set(EditorSettings settings, EditorFeature feature, bool on);
// 使う人に見せる機能か（設定の行・`:set` の候補・「〜ですか」）。音の入っていないビルドでは、
// タイプライターの音の名前だけを出さない（ADR 0211・`:set` は受けて保存する）。
[[nodiscard]] bool feature_offered(EditorFeature feature, TypingSoundMaterial material) noexcept;

// 組を当てた設定（決定 5・追補 3）。段の印のある切れる機能だけを組の規則で置き、ほかは変えない。
[[nodiscard]] EditorSettings preset_applied(EditorSettings settings, SettingsPreset preset);
// 要約（決定 5・追補 3）。表の和で O(機能の数)。
[[nodiscard]] SpeedSummary speed_summary(const EditorSettings &settings);

// 段の語（「小」「中」「大」・none は「なし」）。行の印と要約の内訳が同じ語を引く。
[[nodiscard]] UiMessage cost_tier_title(CostTier tier) noexcept;
// 要約の 1 行目（採用案の形・#1836 の差し戻し）。「いまの設定での 1 打鍵の見込み: 0.64 ms ＋ 大 × 1
// （約 0.86 ms）」。基準の 1 打鍵に、オンの印のある機能の段ごとの数（小 → 中 → 大・0
// の段は書かない） と、足した見込みを添える。何も足さないときは基準の「0.64 ms」だけ。ms は小数 2
// 桁の四捨五入。
[[nodiscard]] std::string speed_estimate_text(const SpeedSummary &summary,
                                              DisplayLanguage language);
} // namespace nenenib::core
