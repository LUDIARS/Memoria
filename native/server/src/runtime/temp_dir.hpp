// Domain: service-runtime
#pragma once
#include <filesystem>
#include <string_view>

namespace memoria::server::runtime {

//自分だけが読める一時ディレクトリ。破棄で中身ごと消す
class TempDir {
public:
	explicit TempDir(std::string_view prefix);
	~TempDir();
	TempDir(const TempDir&) = delete;
	TempDir& operator=(const TempDir&) = delete;

	[[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
	std::filesystem::path path_;
};

}
