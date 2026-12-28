#pragma once

#include "DiskState.hpp"
#include "FileIdentity.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "IndentGuide.hpp"
#include "IndentOverride.hpp"
#include "IndentUnit.hpp"
#include "Language.hpp"
#include "LanguageTable.hpp"
#include "LineEnding.hpp"
#include "OpenedDocument.hpp"
#include "SaveState.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "WrittenFile.hpp"

#include <cstddef>
#include <optional>
#include <utility>

namespace nenenib::application
{
// いま開いている文書（経路・文字コード・保存時点の本文の位置・保存の形）。所有者は EditorState
// （ARC-004）。どの欄も互いに独立して妥当な値なので公開 aggregate（ADR 0007 / CPP-003）。
struct Document
{
    std::optional<core::FilePath> path;
    core::TextEncoding encoding;
    std::optional<std::size_t> saved_position;
    // 保存の改行の形（ADR 0010 の追補 #1049 の決定 1）。値なしは本文の改行の形（TextBuffer の値・
    // 読んだときの形で、Enter や `o` が挿す形）のまま。選ぶ操作が変えるのはこの値だけで、本文の
    // バイト列は変えず、undo にも載せない。
    std::optional<core::LineEnding> line_ending = std::nullopt;
    // 保存した時点の文字コードと改行の形（決定 1）。値なしは「今の値と同じ」。形だけを変えた文書の
    // 未保存の印はこの 2 つで決まり、保存が成功すると両方とも値なしに戻る。
    std::optional<core::TextEncoding> saved_encoding = std::nullopt;
    std::optional<core::LineEnding> saved_line_ending = std::nullopt;
    // インデントガイドの段の幅（ADR 0193 の決定 7）。入口 guessed_unit_of（開く道と自動退避からの
    // 復元）が本文の先頭から推し当てた値で、値なしは「当たらなかった・名前の無い文書」（設定の
    // indent_guide_width を使う）。表示だけの値で、編集・保存では推し当て直さず、設定にもタブの
    // 一覧にも入れない。
    std::optional<core::IndentUnit> indent_unit = std::nullopt;
    // 読んだとき・保存したときのファイルの印（ADR 0202 の決定 1）。値なしは「知らない」（無題・印を
    // 読めなかった・自動退避から戻した文書）で、保存の前の確かめをしない。書くのは opened_record・
    // saved_document・reloaded_document と、保存の前の確かめで中身が同じだったときの 4 か所だけ。
    std::optional<FileStamp> stamp = std::nullopt;
    // 外の様子（決定 1）。まだ 1 度も書いていない名前つきの文書は unwritten（#2251・印は値なし）。
    DiskState disk = DiskState::agreed;
    // 実体の名前（ADR 0056 の 2026-12-18 の追補・#2352）。値なしは「知らない」（無題・取れ
    // なかった・自動退避から戻した文書・まだ読んでいない文書）で、同じファイルかは経路の文字列の
    // 比べだけ。書くのは opened_record・saved_document・stamped_as・reloaded_as と、名前の変更
    // （EditorState::with_paths_moved）だけ。
    std::optional<FileIdentity> identity = std::nullopt;
    // 字下げの文書ごとの上書き（`:setlocal`・`:retab N`・#2463・ADR 0196 の 2026-12-24 の追補）。
    // 効く値は core::indent_for
    // が設定の既定と合わせて決める。保存・読み直し・タブの切り替えで保ち、
    // 設定・タブの一覧・自動退避には書かない。
    core::IndentOverride indent_override{};
};
// saved_position は保存時点の EditHistory::content_position（本文を変えたと
// 数える単位の数・ADR 0181 の決定 4）。履歴の位置ではないので、本文を変えない
// 空の単位（Vim の数字への `~`）は未保存にしない。

// 未保存かどうかは、本文の位置（EditHistory::content_position・ADR 0181 の
// 決定 4）と保存時点の一致と、保存の形と保存時点の形の一致で決まる（ADR 0010 の
// 決定 7・追補 #1049 の決定 1）。判定はこの 1 か所。
[[nodiscard]] inline core::SaveState save_state_of(const Document &document,
                                                   std::size_t position) noexcept
{
    if (document.saved_position.has_value() && document.saved_position.value() == position &&
        !document.saved_encoding.has_value() && !document.saved_line_ending.has_value())
    {
        return core::SaveState::saved;
    }
    return core::SaveState::modified;
}

// タブの一覧と閉じたファイルの履歴に覚える経路（ADR 0056 の 2026-12-28 の追補・#2251）。無題と、
// まだ 1 度も書いていない文書は値なし。
[[nodiscard]] inline std::optional<core::FilePath> remembered_path_of(const Document &document)
{
    return ever_on_disk(document.disk) ? document.path : std::nullopt;
}

// 保存の改行の形（決定 1）。本文の形は TextBuffer が持つので、呼び手が渡す。
[[nodiscard]] inline core::LineEnding save_line_ending_of(const Document &document,
                                                          core::LineEnding body) noexcept
{
    return document.line_ending.value_or(body);
}

// 文字コードを替えた文書（決定 1）。保存時点の値に戻したら形の未保存の印は消える。
[[nodiscard]] inline Document with_encoding(const Document &document, core::TextEncoding encoding)
{
    Document next = document;
    const core::TextEncoding saved = document.saved_encoding.value_or(document.encoding);
    next.encoding = encoding;
    next.saved_encoding = encoding == saved ? std::nullopt : std::optional{saved};
    return next;
}

// 保存の改行の形を替えた文書（決定 1）。body は本文の改行の形。
[[nodiscard]] inline Document with_line_ending(const Document &document, core::LineEnding body,
                                               core::LineEnding ending)
{
    Document next = document;
    const core::LineEnding saved =
        document.saved_line_ending.value_or(save_line_ending_of(document, body));
    next.line_ending = ending;
    next.saved_line_ending = ending == saved ? std::nullopt : std::optional{saved};
    return next;
}

// 保存の形の 1 つの選択を置いた文書（決定 2）。std::visit で選ぶ 2 つの口。
[[nodiscard]] inline Document with_format(const Document &document, core::LineEnding /*body*/,
                                          core::TextEncoding encoding)
{
    return with_encoding(document, encoding);
}

[[nodiscard]] inline Document with_format(const Document &document, core::LineEnding body,
                                          core::LineEnding ending)
{
    return with_line_ending(document, body, ending);
}

// 保存が成功した文書（ADR 0010 の決定 7・追補 #1049 の決定 1）。保存の改行の形は保ち、保存時点の
// 形は今の形になる。印は書いた後の印（ADR 0202 の決定 1・読めなければ値なし）で、外の様子は合う。
// 書いた後の印は stamped_as で添える（引数を 4 つまでに保つ）。
// 実体の名前は、同じ綴りへの保存なら読んだときの値を控えに残す（stamped_as が書いた後の値を
// 取れなかったときだけ使う・ADR 0056 の 2026-12-18 の追補）。綴りが替わる保存は値なし。
[[nodiscard]] inline Document saved_document(const Document &document, core::FilePath path,
                                             core::TextEncoding encoding, std::size_t position)
{
    const bool same_spelling = document.path.has_value() && document.path.value() == path;
    return Document{std::move(path),
                    encoding,
                    position,
                    document.line_ending,
                    std::nullopt,
                    std::nullopt,
                    document.indent_unit,
                    std::nullopt,
                    DiskState::agreed,
                    same_spelling ? document.identity : std::nullopt,
                    document.indent_override};
}

// ファイルと合った文書に、そのときの印を添える（ADR 0202 の決定 1・保存の後）。実体の名前は
// 書いた後の値を新しい覚えにし（開いた後にリンクの行き先が替わってもずれない）、取れなかった
// ときだけ saved_document が残した値を保つ（ADR 0056 の 2026-12-18 の追補）。
[[nodiscard]] inline Document stamped_as(Document document, const WrittenFile &written)
{
    document.stamp = written.stamp;
    document.disk = DiskState::agreed;
    if (written.identity.has_value())
    {
        document.identity = written.identity;
    }
    return document;
}

// 読み直した文書（ADR 0202 の決定 5）。保存時点は読み直した後の本文の位置、文字コードは読んだ値、
// 保存の改行の形と保存時点の形は値なし（本文の形のまま）、印は読んだ印で、外の様子は合う。未保存の
// 判定は save_state_of の 1 か所のまま（undo で戻すと位置が変わって未保存になる）。
[[nodiscard]] inline Document reloaded_document(const Document &document,
                                                core::TextEncoding encoding, std::size_t position,
                                                std::optional<FileStamp> stamp)
{
    return Document{document.path,
                    encoding,
                    position,
                    std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    document.indent_unit,
                    stamp,
                    DiskState::agreed,
                    document.identity,
                    document.indent_override};
}

// 読み直した本文の実体の名前を添える（ADR 0056 の 2026-12-18 の追補）。読めた値を先に使い、
// 取れなければ前の値を保つ（同じ経路を読み直したので）。
[[nodiscard]] inline Document reloaded_as(Document document,
                                          const std::optional<FileIdentity> &identity)
{
    if (identity.has_value())
    {
        document.identity = identity;
    }
    return document;
}

// 段の幅の推し当ての入口（ADR 0193 の決定 7 と 2026-11-23 の追補）。名前のある文書だけが本文の
// 先頭から推し当て、名前の無い文書は値なし（設定の indent_guide_width）。呼ぶのは開く道の
// opened_record と、自動退避から戻す道（restored_bundle）と、まだ書いていないタブへの着地の読み
// （adopt_landing・#2251）の 3 か所で、推し当ての規則はここの 1 本
// （機能のオン・オフに依らず毎回・先頭の 64 KiB の 1 回の歩き）。
[[nodiscard]] inline std::optional<core::IndentUnit>
guessed_unit_of(const std::optional<core::FilePath> &path, const core::TextBuffer &text)
{
    return path.has_value() ? core::guessed_indent_unit(text) : std::nullopt;
}

// 開いた本文から作る文書（ADR 0193 の決定 7）。開く道（open_read）とまだ読んでいない文書を読む道
// （loaded_tab）はどちらもここを通る。印と実体の名前は読みの結果の値（ADR 0202 の決定 1・ADR 0056
// の 2026-12-18 の追補）。
[[nodiscard]] inline Document opened_record(core::FilePath path, const OpenedDocument &opened)
{
    Document document{std::move(path), opened.encoding, std::size_t{0}};
    document.indent_unit = guessed_unit_of(document.path, opened.text);
    document.stamp = opened.stamp;
    document.identity = opened.identity;
    return document;
}

// 文書のパスから決まる言語（ADR 0154 の決定 5）。名前の無い文書は plain。開く・名前が変わる保存・
// まだ読んでいない文書を読むときの束はどれもここを通り、拡張子は core の表だけが見る（決定 2）。
[[nodiscard]] inline core::Language language_of(const Document &document) noexcept
{
    return document.path.has_value() ? core::language_of_path(document.path.value().text())
                                     : core::Language::plain;
}

// 新しい編集は redo の列を切る。保存時点がその先にあったら、もう戻れないので空にする（決定 7）。
// position は積む前の本文の位置（content_position）。切った列が本文を変えない単位だけなら保存時点の
// 本文は今と同じなので残る（ADR 0181 の決定 4）。
[[nodiscard]] inline Document after_edit_at(const Document &document, std::size_t position)
{
    if (document.saved_position.has_value() && document.saved_position.value() > position)
    {
        Document next = document;
        next.saved_position = std::nullopt;
        return next;
    }
    return document;
}

// 履歴の上の単位を 1 つの単位に畳んだ・置き換えた後の文書（ADR 0046 の追補 #1672）。畳む口は
// 再生の畳み（merge_replayed_edits）と矩形の INSERT の Esc（fold_block_into_insert）の 2 つで、
// どちらもこの 1 本を通す。保存時点は畳む前の履歴の本文の位置で覚えているので、畳んだ後の履歴で
// 同じ本文を指す位置へ写す。replayed は畳む前の本文の位置、folded は畳んだ後の位置、kept は
// そのまま残してよい位置の上限（畳んだ単位の下の位置。再生の中で再生の前の単位を戻した後に保存
// したときは値なし＝同じ位置の単位が畳んだ履歴の単位と違い得る）。
// - replayed と同じなら、ファイルは今の本文なので folded。保存より下で積んだ編集は after_edit_at が
//   保存時点を消すので、残っていれば保存の後の単位は今の本文へ続く。
// - kept 以下ならそのまま（畳んだ単位の下の履歴の本文）。
// - ほか（畳んだ単位の途中）は、どの位置とも一致しないので消す（必ず未保存と出る）。
[[nodiscard]] inline Document after_units_folded(const Document &document,
                                                 std::optional<std::size_t> kept,
                                                 std::size_t replayed, std::size_t folded)
{
    if (!document.saved_position.has_value())
    {
        return document;
    }
    const std::size_t saved = document.saved_position.value();
    Document next = document;
    if (saved == replayed)
    {
        next.saved_position = folded;
    }
    else if (!kept.has_value() || saved > kept.value())
    {
        next.saved_position = std::nullopt;
    }
    return next;
}
} // namespace nenenib::application
