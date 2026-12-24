// Domain: plugin-framework
#pragma once
#include <filesystem>

namespace memoria::desktop {

//--smoke が使う一時フォルダ。server/ (本体の作業フォルダ。空)、data/ (DB)、WebView2/。破棄で消す
class SmokeFolder {
public:
	SmokeFolder();
	~SmokeFolder();
	SmokeFolder(const SmokeFolder&) = delete;
	SmokeFolder& operator=(const SmokeFolder&) = delete;

	[[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
	std::filesystem::path path_;
};

//いま空いている番号
[[nodiscard]] int free_port();

}
