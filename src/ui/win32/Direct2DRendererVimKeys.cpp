// Vim のモードの鍵の問いの面の描画と当たり（ADR 0210・#2476）。Direct2DRenderer.cpp の長さの上限
// （CNF-014）のため翻訳単位を分けた。
#include "Direct2DRenderer.hpp"

#include "EditorFrame.hpp"
#include "LayoutRect.hpp"
#include "VimKeysLayout.hpp"
#include "VimKeysPainter.hpp"

#include <optional>

namespace nenenib::ui::win32
{
const std::optional<core::VimKeysLayout> &Direct2DRenderer::vim_keys_layout() const noexcept
{
    return vim_keys_layout_;
}

// 面が開いていない frame は optional の比べ 2
// つで抜ける。閉じたら文字組みと配置を捨てる（設定の面と 同じ）。書式は設定の面の 7 つを使う。
void Direct2DRenderer::draw_vim_keys(const application::EditorFrame &frame,
                                     const core::LayoutRect &area)
{
    if (!frame.vim_keys_question.has_value())
    {
        if (vim_keys_layout_.has_value())
        {
            vim_keys_layouts_.clear();
            vim_keys_layout_.reset();
        }
        return;
    }
    if (!settings_formats_made())
    {
        return;
    }
    const auto &question = frame.vim_keys_question.value();
    VimKeysPainter painter(*context_.Get(), *brush_.Get(),
                           settings_formats_.text(formats_.factory.Get(), dpi_, frame.language),
                           vim_keys_layouts_);
    vim_keys_layout_ = painter.arranged(question, area);
    painter.paint(question, vim_keys_layout_.value(), frame.palette);
}
} // namespace nenenib::ui::win32
