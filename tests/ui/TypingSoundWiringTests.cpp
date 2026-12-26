// #2505: 窓とタイプライターの音のつなぎ（ADR 0211 の決定 4）。窓が使う 2 つの関数そのものを替え玉の
// controller に当てる: frame の後に 1 回だけ、節目の後に鳴らす・押し続けの印を鍵ごとに置く。
#include "FrameSounds.hpp"
#include "HeldKeys.hpp"
#include "KeyPress.hpp"
#include "WindowChecks.hpp"

#include <cstdint>
#include <string>
#include <vector>
#include <windows.h>

namespace nenenib::tests::ui
{
namespace
{
using nenenib::application::KeyPress;

class RecordingController final
{
  public:
    explicit RecordingController(std::string &order) noexcept : order_(order) {}

    void play_typing_sounds()
    {
        order_ += 's';
    }
    void hold_key(KeyPress press, std::uint32_t pressed_at) noexcept
    {
        held_ = press;
        pressed_at_ = pressed_at;
    }
    [[nodiscard]] std::uint32_t pressed_at() const noexcept
    {
        return pressed_at_;
    }
    [[nodiscard]] KeyPress held() const noexcept
    {
        return held_;
    }

  private:
    std::string &order_;
    KeyPress held_ = KeyPress::first;
    std::uint32_t pressed_at_ = 0;
};

void verify_sound_after_frame()
{
    std::string order;
    RecordingController controller(order);
    nenenib::ui::win32::sound_after_frame(
        controller, [&order] { order += 'b'; }, [&order] { order += 'a'; });
    expect(order == "bsa", "the sounds play once, after the milestones of the presented frame");
}

void verify_held_key_wiring()
{
    std::string order;
    RecordingController controller(order);
    const auto held = [&controller](WPARAM word, LPARAM data)
    {
        nenenib::ui::win32::hold_pressed_key(controller, word, data, 0);
        return controller.held();
    };
    // 回数 1・走査符号・押す前の状態（bit 30）は OS が WM_KEYDOWN に載せる形。
    constexpr LPARAM pressed = 0x001E0001;
    constexpr LPARAM repeated = 0x401E0001;
    for (const WPARAM word :
         {WPARAM{'A'}, WPARAM{VK_RETURN}, WPARAM{VK_BACK}, WPARAM{VK_TAB}, WPARAM{VK_PROCESSKEY}})
    {
        expect(held(word, pressed) == KeyPress::first, "a new press is the first");
        expect(held(word, repeated) == KeyPress::repeated, "a held key is a repeat for the sounds");
    }
    expect(held(VK_ESCAPE, pressed) == KeyPress::first &&
               held(VK_ESCAPE, repeated) == KeyPress::repeated_escape,
           "a held Esc is told apart for leaving Zen");
    nenenib::ui::win32::hold_pressed_key(controller, WPARAM{'A'}, repeated, LONG{1234});
    expect(controller.pressed_at() == 1234U, "the time of the message goes with the key");
    nenenib::ui::win32::hold_pressed_key(controller, WPARAM{'A'}, repeated, LONG{-1});
    expect(controller.pressed_at() == 0xFFFFFFFFU,
           "a time past 31 bits keeps its bits, so the differences go round");
}
} // namespace

void verify_typing_sound_wiring()
{
    verify_sound_after_frame();
    verify_held_key_wiring();
}
} // namespace nenenib::tests::ui
