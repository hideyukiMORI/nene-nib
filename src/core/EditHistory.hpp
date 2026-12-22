#pragma once

#include "Edit.hpp"
#include "EditBoundary.hpp"
#include "EditTrace.hpp"
#include "HistoryDirection.hpp"
#include "HistoryFailure.hpp"
#include "HistoryUnit.hpp"
#include "TextBuffer.hpp"
#include "VimChange.hpp"

#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
#include <vector>

namespace nenenib::core
{
// 直前のEditにeditを畳んだ結果（ADR 0015 / 0028）。inserted範囲内の編集と、その直前の
// 削除と、その終わりから後ろの削除（INSERT の `<Del>`・#1325）を合成する。範囲から離れていれば
// 空を返す。INSERTのundo単位を作る唯一の経路。
// 畳んだ結果の restore は previous の値（最初の編集の瞬間のキャレット・ADR 0052 の決定 3）。
[[nodiscard]] std::optional<Edit> absorbed(const Edit &previous, const Edit &edit);

// undo / redo の履歴（ADR 0009 の決定 3）。所有者は application の EditorState（ARC-004）。
// 公開状態は不変なので、履歴の位置を動かす undone / redone は次の履歴を返す（ARC-005）。
// undo / redo は「戻すべき編集」を見るだけで位置を動かさない。2 つを組で使う。
class EditHistory final
{
  public:
    [[nodiscard]] static EditHistory empty();
    // 本文を変えた編集を積む（change は changed）。通常モードと Vim の効果の置き換えが通る。
    [[nodiscard]] EditHistory pushed(const Edit &edit, EditBoundary boundary) const;
    // change の印つきで積む（ADR 0181 の決定 3）。edit が空なら本文に触れない「空の単位」で、前の
    // 単位に畳まれず（absorbed にも coalesce にも入れない）、必ず新しい単位を開く。空の単位の後ろに
    // INSERT の打鍵（absorb）が続けば、その打鍵は空の単位に畳まれて 1 単位になる（`C` の後の打鍵が
    // 1 回の `u` で戻るのと同じ・Vim の op_change の u_save と edit() は 1 単位）。
    // 畳んだ単位の change は、どちらかが changed なら changed。空の単位へ通常モードの
    // 打鍵（coalesce）は畳まない。
    [[nodiscard]] EditHistory pushed(const Edit &edit, EditBoundary boundary,
                                     VimChange change) const;
    // 列の形 trace つきで積む（#2384）。新しい単位を開いたときだけ件に trace を持たせ、前の単位へ
    // 畳んだ（coalesce・absorb）ときは畳んだ件に列を持たせない（前の件の列も捨てる）。trace
    // が空なら 上の pushed と同じ。
    [[nodiscard]] EditHistory pushed(const Edit &edit, EditBoundary boundary, VimChange change,
                                     std::shared_ptr<const EditTrace> trace) const;
    // INSERT の打鍵（boundary が
    // absorb）を積む前に、末尾の単位から離れた編集を単位の端まで延ばした編集 （#2128 の段
    // 1）。`<C-g>U` の左右の移動は INSERT を切らずに単位の外（入れた本文の前後の
    // 元の本文）へキャレットを運ぶので、間の元の本文（text は編集の前の本文）を両側に付けて
    // absorbed の「頭の前」「終わりの後ろ」の枝に届かせる。末尾が absorb の単位でない・空の単位・
    // 離れていない編集はそのまま返す。本文とマークに写すのは元の編集で、延ばすのは積む値だけ。
    // absorb でない編集もそのまま返す。
    [[nodiscard]] Edit bridged(const Edit &edit, EditBoundary boundary,
                               const TextBuffer &text) const;
    // bridged を通してから積む（controller の replace が本文の置き換えを積む 1 か所・text は
    // 編集の前の本文）。
    [[nodiscard]] EditHistory pushed(const Edit &edit, EditBoundary boundary,
                                     const TextBuffer &text) const;
    // bridged を通してから列の形 trace つきで積む（controller の replace
    // の列の単位・#2384）。bridged
    // が編集を延ばしたときは列と単位の区間が合わないので列を持たせない。
    [[nodiscard]] EditHistory pushed(const Edit &edit, EditBoundary boundary,
                                     const TextBuffer &text,
                                     std::shared_ptr<const EditTrace> trace) const;
    [[nodiscard]] std::expected<Edit, HistoryFailure> undo() const;
    [[nodiscard]] std::expected<Edit, HistoryFailure> redo() const;
    // undo / redo が返す単位の列の形（#2384）。列を持たない単位と、戻す・やり直す単位が無いときは
    // 空。列は件の中にあるので、同じ位置へ別の単位を積み直せば前の列は見えない（照合は要らない）。
    [[nodiscard]] std::shared_ptr<const EditTrace> undo_trace() const;
    [[nodiscard]] std::shared_ptr<const EditTrace> redo_trace() const;
    // 末尾の単位を閉じた次の履歴。保存の直後に呼ぶと、続く入力が保存時点の単位に混ざらない
    // （ADR 0010 の決定 7）。位置は動かさない。
    [[nodiscard]] EditHistory sealed() const;
    // 本文に適用済みの index 番目の編集。範囲の外なら空。再生が積んだ最初の編集の restore を
    // 畳んだ単位へ写すために読む（ADR 0052 の決定 3）。
    [[nodiscard]] std::optional<Edit> applied(std::size_t index) const;
    [[nodiscard]] EditHistory undone() const;
    [[nodiscard]] EditHistory redone() const;
    // direction の向きに続く saved_only の空の単位（本文も未保存の印も変えない単位）を全部飛ばした
    // 次の履歴（ADR 0181 の追補 9・#1535）。範囲が空の changed の単位は飛ばさない（戻すと未保存の
    // 印が変わるので、通常モードの 1 回の undo / redo として消費する）。その向きに saved_only の
    // 空の単位しか無ければ端の失敗（nothing_to_undo / nothing_to_redo）で何も動かさない。飛ばした
    // 件ごとに位置と改訂番号を動かし、本文の位置（content_position）は変えない。通常モード
    // （Vim でないモード）の Ctrl+Z / Ctrl+Y の入口だけが呼ぶ。Vim の `u` `<C-r>` は呼ばない。
    [[nodiscard]] std::expected<EditHistory, HistoryFailure>
    past_saved_only_units(HistoryDirection direction) const;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::size_t position() const noexcept;
    // 改訂番号（ADR 0137 の決定 2）。編集（前の単位にまとめられたときも）・undo・redo のたびに
    // 1 増え、減らない。sealed では変わらない。位置はまとめられた編集と undo の後の別の編集で
    // 同じ値に戻るので、「前に見たときから変わったか」は位置ではなくこれで比べる。
    [[nodiscard]] std::size_t revision() const noexcept;
    // 改訂番号だけを seen より大きくした次の履歴（seen 以下なら seen + 1・大きければそのまま）。
    // 意図をまたいで積んだ単位を前の履歴の上に畳み直す所（`:s///c` の問いの終わり・ADR 0168 の
    // 段 2a の追補 14）が、畳む前の今の改訂番号を渡す。畳み直しても改訂番号は減らず、途中で
    // 見せた値を別の本文に使わない。位置・区切り・本文の位置は変えない。
    [[nodiscard]] EditHistory revised_beyond(std::size_t seen) const;
    // 本文の位置（ADR 0181 の決定 4）。[0, position) にある changed の単位の数。saved_only の
    // 単位は数えない。保存時点と比べる値で、判定は application の save_state_of の 1 か所。
    // 値は件ごとに数え直さず、積む・畳む・戻す・やり直すの 4 つで足し引きして持つ（O(1)）。
    [[nodiscard]] std::size_t content_position() const noexcept;

  private:
    // 外部 Edit は push で防御コピーし、確定済み本文は私有の const 値として共有する（ADR 0085）。
    using Entry = std::shared_ptr<const HistoryUnit>;
    // 履歴は固定の件数の塊の不変の列（ADR 0180 の決定 2・ADR 0044 の chunk の列と同じ考え方）。
    // 値の写し（状態の with_* のたび）は束の参照を 1 つ増やすだけで、足すときに写すのは塊の列と
    // 末尾の塊だけ（件数に比例しない）。
    using Block = std::vector<Entry>;
    using Blocks = std::vector<std::shared_ptr<const Block>>;
    EditHistory(std::shared_ptr<const Blocks> blocks, std::size_t size, std::size_t position,
                EditBoundary tail, std::size_t revision, std::size_t content);
    // 0 から count 件を残し、その後ろに entry を足した次の束。
    [[nodiscard]] std::shared_ptr<const Blocks> kept_with(std::size_t count, Entry entry) const;
    [[nodiscard]] const HistoryUnit &entry_at(std::size_t index) const;
    // index 番目の件が saved_only の空の単位か（past_saved_only_units が飛ばす件）。
    [[nodiscard]] bool silent_at(std::size_t index) const;
    // direction の向きに続く saved_only の空の単位を飛ばした位置（past_saved_only_units の歩き）。
    [[nodiscard]] std::size_t past_silent(HistoryDirection direction) const;
    std::shared_ptr<const Blocks> blocks_;
    // 束の中の編集の数。塊の列は size_ 件ちょうどを持つ。
    std::size_t size_;
    // [0, position_) が本文に適用済み。position_ より後ろは redo で戻せる編集。
    std::size_t position_;
    // 末尾の単位がまだ続いているか。separate で閉じた単位には次の入力も混ざらない（ADR 0009）。
    EditBoundary tail_;
    std::size_t revision_;
    // [0, position_) の changed の単位の数（content_position）。
    std::size_t content_;
};
} // namespace nenenib::core
