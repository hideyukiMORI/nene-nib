# ADR 0045 — 描画の Tab は空白 8 個ぶんの tab stop で、Vim の仮想桁と同じ位置に止まる

- 状態: 受理（設計席 2026-09-23・Issue #175。hide 未確認・引き継ぎの「次の順」の 3 番目）
- 日付: 2026-09-23
- Issue: #175
- 影響する規則: FR-003 / ARC-001 / QLT-001 / QLT-012
- 前提: [ADR 0034](0034-vim-virtual-column-one-table.md)（Tab は仮想桁で次の 8 の倍数へ・意味論専用の純関数）・[ADR 0040](0040-display-line-with-control-glyphs.md)（`display_line` は Tab を置き換えない・見た目は別 Issue と明記）・[ADR 0008](0008-adopted-look-tabs-titlebar-statusbar-mica.md)

## 文脈

本文の Tab は `display_line` を素通りして DirectWrite の layout に生の `\t` で渡り、tab stop は DirectWrite の既定（`SetIncrementalTabStop` の呼び出しは 0 件・Sonnet の probe `probe-tabwidth.md`）。キャレット・選択・検索の枠・矩形 VISUAL の x 座標はすべて layout の hit test 1 経路で、内部の食い違いは無いが、layout の tab stop と ADR 0034 の仮想桁（`tabstop=8` 固定）が別の規則なので、`j` `k` や `Ctrl-v` の矩形で「Vim の言う桁」と「見える位置」がずれる。Tab の見た目を守るテストは 0 件。

## 決定

**本文の `IDWriteTextFormat` に、空白 1 個の advance × 8 を `SetIncrementalTabStop` で設定する。Tab は行頭からの 8 桁ごとの位置に止まり、等幅フォントでは仮想桁と一致する。core の `display_line` と仮想桁は変えない。**

1. **設定の場所**: `Direct2DRenderer` が本文の `TextFormat` を作る 1 か所（フォント名・サイズ・DPI が変わって作り直すたび）で、空白 1 個の layout（`" "`）の `widthIncludingTrailingWhitespace` を測り、その 8 倍を `SetIncrementalTabStop` に渡す。値は DIP。
2. **等幅でない guifont**: 空白の advance × 8 で割り切る（Vim の GUI も `'guifont'` が等幅でないときは桁が揃わない）。
3. **`tabstop` の設定化はしない**: ADR 0034 の固定 8 のまま（`:set tabstop=` は後続。入れるなら core の仮想桁と renderer の両方が同じ値を読む 1 経路にする）。
4. **検証**: 実機の PNG（`verify-window --open <Tab を含むファイル> --capture`）で、`a\tb` の `b` が空白 8 個の `        b` の `b` と同じ x に描かれることを設計席が見る。等幅フォント（既定）で確かめる。unit は無い（renderer は ui/win32）。
5. **ARC-001**: tab stop の値は renderer の 1 か所。core は触れない。

## 強制

- PNG の受理: **planned**（設計席が Read で見る・#131 の形）。
- fixture・unit: 不変（renderer だけ）。

## 結果

得られるもの: Tab の見た目が Vim の桁と一致し、`Ctrl-v` の矩形と `j` `k` の着地が見たとおりになる。
失うもの・残る穴: 等幅でないフォントでは近似。`tabstop` は固定 8。`list` `expandtab` は無い。

## 却下した選択肢

| 選択肢 | 却下の理由 |
| --- | --- |
| `display_line` で Tab を空白に展開し `starts` で写す | `starts` は code point の数しか持たず仮想桁の計算が要る。仮想桁の計算が core に 2 本になる（ARC-001） |
| DirectWrite の既定のまま | 8 桁と一致せず、矩形と着地が見た目とずれる |

## 追補（2026-12-24・#2463・施主決定 D185）: Tab の止まりは layout ごとに当て、保持の鍵に入れる

決定 1 の「空白 1 個の advance × 8 を書式に」と決定 3 の「`tabstop` の設定化はしない」を改める。見た目（空白の幅 × 桁の数ごとの止まり・等幅でない字体では近似）は変えない。

1. **値は本文の `TabStop` の 1 経路**（ADR 0034 の同日の追補）。application が見える行 `LineView.tab_stop` と文字組みの求め `TextLayoutRequest.tab_stop` に本文の値を入れ、ui は渡された値だけを読む。2 つの枠が違う幅の文書を見せても、行ごとに正しい値が届く。
2. **当てるのは書式ではなく layout**（`IDWriteTextLayout::SetIncrementalTabStop`・`BodyTextLayouts` の `place_tab_stop` の 1 か所）。書式は空白 1 個の幅だけを持つ。
3. **保持の鍵（完全な表示文字列と幅・ADR 0148）に `tab_stop` を足し、書式の鍵には足さない。** 幅を変えても書式と保持を捨てず、使わなくなった幅の entry は frame の終わりに消える。2 つの枠が違う幅でも捨て合わない。
4. **根拠（実測・`D:/NeNeNib/temp/2463/probe/`）**: 同じ文字列を「書式に当ててから layout を作る」と「作った layout に当てる」の 2 通りで組み、幅 1・2・4・8・16・17・100・1000・9999、折り返しの有無の全部で、行の数・高さ・全部の文字の位置が一致した（失敗の HRESULT は 0 件）。折り返す欄より広い Tab（100〜9999）も、行に折れて壊れない。
5. **印刷**（`PrintJob.tab_stop`）とゴーストテキストも文書の幅で組む。Ctrl+P の面のプレビューの行は本文ではないので、今までどおり（`tabstop` は効かない）。

## 却下した選択肢（追補）

| 選択肢 | 却下の理由 |
| --- | --- |
| 書式の鍵に幅を足して作り直す | 違う幅の 2 つの枠を描くたびに書式と保持を捨て合い、打鍵のたびに全部の行を組み直す |
| 幅ごとに書式を持つ | 書式の数に上限が要り、4 の実測で layout に当てれば同じ結果になる |
