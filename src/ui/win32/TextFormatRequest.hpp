#pragma once

#include <dwrite.h>

namespace nenenib::ui::win32
{
// 画面の文字の書式 1 つの頼み（#2370）。字体の名前・大きさ（DIP・DPI は作る側が掛ける）・太さ・
// 斜体か。made_text_format が箱の factory と表示言語の locale で作る。
struct TextFormatRequest final
{
    const wchar_t *face;
    float size_dips;
    DWRITE_FONT_WEIGHT weight;
    DWRITE_FONT_STYLE style = DWRITE_FONT_STYLE_NORMAL;
};
} // namespace nenenib::ui::win32
