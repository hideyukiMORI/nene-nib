#pragma once

#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "TextBuffer.hpp"
#include "VimMotionLanding.hpp"
#include "VimWordClass.hpp"
#include "VimWordEndStop.hpp"
#include "VimWordStop.hpp"
#include "VimWordWalk.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// Vim の語の移動（ADR 0012 の決定 5）。語の切れ目は文字の種類（空白・記号・語の文字・
// ひらがな・カタカナ・漢字…）が変わるところで、空行そのものも 1 つの語として止まる。
// 既存の moved_caret の語は空白だけで切るので別物。あちらは通常モードのまま変えない。
// kind が big_word なら W B E gE（Vim の WORD・空白だけで切る）で、歩き方は同じ 1 本（Issue
// #222）。Vim の fwd_word の写しで、周の始めに本文の最後の文字（か終わり）にいて出られない
// ときだけ失敗つきの着地を返す。周の途中で本文が尽きたら成功で止まる（Issue #226 で実測）。
[[nodiscard]] VimMotionLanding vim_next_word(const TextBuffer &text, Offset caret, VimWordWalk walk,
                                             VimWordStop stop);
// b B（Vim の bck_word(count, bigword, stop=FALSE)）。周の始めに本文の先頭にいたら（空行で
// 止まった次の周を含む）失敗つきの着地を返す（Issue #224 で実測）。
[[nodiscard]] VimMotionLanding vim_previous_word(const TextBuffer &text, Offset caret,
                                                 VimWordWalk walk);

// e（Vim の end_word）。語の末尾の文字へ進み、空行は素通りして行をまたぐ。
// 走査が本文の終わりで尽きたときは、Vim と同じくそこで止まった位置をそのまま返す
// （オペレータの後ろでは、その位置までが範囲になる＝ $de が最後の 1 文字だけを消す理由）。
// Vim の end_word の写しで、周のどの歩でも本文の終わりの先へ出ようとしたら失敗つきの着地を返す
// （Issue #226 で実測）。オペレータの後ろは失敗を見ない（Vim の nv_wordcmd）。
[[nodiscard]] VimMotionLanding vim_word_end(const TextBuffer &text, Offset caret, VimWordWalk walk,
                                            VimWordEndStop stop);

// ge gE（Vim の bckend_word(count, bigword, eol=FALSE)）。手前の語の末尾の文字へ戻り、行を
// またぎ、空白を戻る途中の空行で止まる。周の途中で本文の先頭に当たったらそこで回数ごと終わり、
// 周の最初の 1 歩で当たったら失敗つきの着地を返す（Issue #224 で実測）。
[[nodiscard]] VimMotionLanding vim_previous_word_end(const TextBuffer &text, Offset caret,
                                                     VimWordWalk walk);

// 文字の種類（Vim の cls()）。語の表はここ 1 つで、テキストオブジェクトも同じ表を引く
// （ADR 0031 の決定 2）。0 は空白、1 は記号、2 は語の文字、それ以外はひらがな等の塊の印。
[[nodiscard]] std::uint32_t vim_character_class(char32_t code, VimWordClass kind) noexcept;

// `Ctrl-w` が消す範囲の左端（INSERT の #1040 と入力行の c_CTRL-W の #1550 の 1 本・ARC-001）。
// content の末尾から手前の空白（Vim の vim_isspace: 空白・Tab・改行の類）を消し、その手前の
// 文字の種類（vim_character_class の word・1 文字は vim_character_start）の連なりを消す。少なく
// とも 1 文字は消し、floor で止まる。呼ぶ側は content.size() > floor を守る。
[[nodiscard]] std::size_t vim_word_erase_begin(std::string_view content, std::size_t floor);

// キャレットの下、無ければ同じ行の後ろにある語の範囲（Issue #100 で実測）。
// `*` / `#` がこの範囲の本文を \<…\> のパターンにする（ADR 0032 の決定 3）。語は同じ種類の
// 文字の連なりで、空白と記号の上では同じ行の次の語を探し、行の中に語が無ければ nullopt。
[[nodiscard]] std::optional<OffsetRange> vim_word_at(const TextBuffer &text, Offset caret);

// 語が行の後ろに無いときの `*` / `#` の文字列（Vim の find_ident_under_cursor の FIND_STRING の周・
// Issue #961）。キャレットの下か後ろの最初の空白でない文字から、同じ種類の文字の連なりの先頭まで
// 戻り、空白の手前までを返す。行の後ろが空白だけなら nullopt（E348）。
[[nodiscard]] std::optional<OffsetRange> vim_string_at(const TextBuffer &text, Offset caret);
// 入力行の `Ctrl-R Ctrl-A` の文字列（Vim の find_ident_under_cursor の FIND_STRING だけ・#2192）。
// キャレットの下か後ろの最初の空白でない文字から、空白の後ろまで戻り、空白の手前までを返す
// （空白で切る WORD）。行の後ろが空白だけなら nullopt（E348）。
[[nodiscard]] std::optional<OffsetRange> vim_big_string_at(const TextBuffer &text, Offset caret);

// テキストオブジェクトが使う語の走査（ADR 0031 の決定 2）。どちらも 1 語ぶんだけ動く。
// vim_word_stop_forward は Vim の fwd_word(1, kind, eol=TRUE)。次の語の頭へ進み、行の終わりで
// 止まる（止まった位置をそのまま返す）。
[[nodiscard]] Offset vim_word_stop_forward(const TextBuffer &text, Offset caret, VimWordClass kind);
// vim_word_object_end は Vim の end_word(1, kind, stop=TRUE, empty=TRUE)。語の末尾へ進み、
// もう末尾にいるなら動かず、空白を飛ぶ途中の空行では空行で止まる。本文が尽きたら nullopt。
[[nodiscard]] std::optional<Offset> vim_word_object_end(const TextBuffer &text, Offset caret,
                                                        VimWordClass kind);

// 後ろ向きの走査（Issue #99 で実測。VISUAL で caret が anchor より小さいときだけ使う）。
// vim_word_object_begin は Vim の bck_word(1, kind, stop=TRUE)。同じ種類の連なりの先頭へ戻り、
// 1 つ手前が違う種類なら動かない。空行に着いたらそこで止まる。本文の先頭で尽きたら nullopt。
[[nodiscard]] std::optional<Offset> vim_word_object_begin(const TextBuffer &text, Offset caret,
                                                          VimWordClass kind);
// vim_word_object_previous_end は Vim の bckend_word(1, kind, eol=TRUE)。手前の語の末尾へ戻り、
// 行をまたいだらその行の内容の終わり（NUL の桁）で止まる。本文の先頭で尽きたら nullopt。
[[nodiscard]] std::optional<Offset> vim_word_object_previous_end(const TextBuffer &text,
                                                                 Offset caret, VimWordClass kind);
} // namespace nenenib::core
