#pragma once

namespace nenenib::ui::win32
{
// #2301 の段 3 の実験 S3（D157 の (1)）: 文字の部品（DirectWrite）を
// worker の仕事の中で先に起こす。共有の factory・システムの字体の一覧・
// UI の字体と本文の字体の名前引き・起動画面の日本語の文の文字組み
// （字体の fallback と shaping）を 1 回ずつ通して捨てる。結果は渡さず、
// UI スレッドは待たない（共有の factory と字体の cache を温めるだけ）。
// stop が立っていれば何もしない。
void warm_text_stack(bool stop_requested);
} // namespace nenenib::ui::win32
