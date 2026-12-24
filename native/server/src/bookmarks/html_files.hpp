// Domain: memo-and-diary
#pragma once
//保存したページの HTML のファイル (<data>/html/)
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace memoria::server::bookmarks {

class HtmlFiles {
public:
	//ディレクトリが無ければ作る
	explicit HtmlFiles(std::filesystem::path directory);

	//新しい名前で書いて、その名前を返す
	[[nodiscard]] std::string save(std::string_view html) const;
	[[nodiscard]] bool exists(const std::string& name) const;
	//無い・ディレクトリの外・読めない・大きすぎるときは nullopt
	[[nodiscard]] std::optional<std::string> read(const std::string& name) const;
	//消せなくても失敗にしない (行はもう消えている)
	void remove(const std::string& name) const noexcept;

private:
	[[nodiscard]] std::filesystem::path path_of(const std::string& name) const;
	//ディレクトリの外を指していないか
	[[nodiscard]] bool is_inside(const std::string& name) const;

	std::filesystem::path directory_;
};

}
