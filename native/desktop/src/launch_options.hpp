// Domain: plugin-framework
#pragma once
//memoria-desktop の引数
#include <string>
#include <vector>

namespace memoria::desktop {

inline constexpr const char* kHiddenFlag = "--hidden";

struct LaunchOptions {
	bool is_hidden = false;			//--hidden: 窓を出さずに常駐する (ログインしたときの自動起動)
	bool has_devtools = false;		//--devtools: 開発者ツール・右クリック・再読み込みのキーを使えるようにする
	bool is_smoke = false;			//--smoke: 窓を出さずに一通り動かし、結果を終了コードで返す (CI 用)
};

//知らない引数は、Electron 版と同じく読み飛ばす
[[nodiscard]] LaunchOptions read_launch_options(const std::vector<std::string>& arguments);

}
