#pragma once

#include "DisplayLanguage.hpp"

#include <string_view>

namespace nenenib::core
{
// 「保存しますか」の箱の文（ADR 0133 の追補 #1282）。ボタンの文言も OS に任せず自分で持つ。
// 文の名前の閉じた enum で、表示言語の表（#1019 の ui_texts）へはこの値ごと移す。
enum class SaveQuestionText
{
    // 使う人が閉じる・タブを閉じるときの問い（保存する／保存しない／キャンセル）。
    unsaved_question,
    // 描画を失った後の問い（保存する／保存しない・取消は無い・ADR 0133 の決定 3）。
    rendering_lost_question,
    save_button,
    discard_button,
    cancel_button,
    // 保存の前の確かめの問い（ADR 0202 の決定 6）。{0} はファイル名。開いた後に外で書き換わった
    // （閉じる確認の中からも同じ文）・外で消えた。
    outside_changed_question,
    outside_missing_question,
    // まだ書いていない名前で、外に先に同じ名前のファイルが出来ていた（D198・#2538）。
    outside_created_question,
    save_elsewhere_button,
    overwrite_button,
    reload_button,
    recreate_button,
    // 誤りが残った `.nibrc` のタブを閉じるときの問い（D175 の (5)・#2472）。{0} はファイル名。
    nibrc_errors_question,
    nibrc_fix_button,
    nibrc_discard_button,
    // 描画を失って、自動退避にも残せなかったときの問い（ADR 0206 の 2026-12-25 の追補 8）。
    nibrc_lost_question,
};

// 文は表示言語の文の表（UiTexts・#1019）から引く。ボタンの `&` は箱のアクセスキー（MessageBox の
// Y / N と同じ）。置き場 {0} は埋めずに返す（埋めるのは ask_save）。
[[nodiscard]] std::string_view save_question_text(SaveQuestionText text,
                                                  DisplayLanguage language) noexcept;
} // namespace nenenib::core
