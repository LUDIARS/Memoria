// Domain: plugin-framework
#pragma once
#include <filesystem>

namespace memoria::desktop {

//この利用者の、窓の覚えと WebView2 のデータの置き場 (%LOCALAPPDATA%\MemoriaDesktop)。無ければ作る
[[nodiscard]] std::filesystem::path user_folder();

}
