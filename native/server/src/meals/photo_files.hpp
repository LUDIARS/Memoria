// Domain: environment-sensing
#pragma once
//食事の写真のファイル (<data>/meals/)
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace memoria::server::meals {

class PhotoFiles {
public:
	//ディレクトリが無ければ作る
	explicit PhotoFiles(std::filesystem::path directory);

	//"<meal_id>-<乱数 8 桁><extension>" に書いて、その名前を返す。もうある名前には書かない。書けなければ std::runtime_error
	[[nodiscard]] std::string save(std::int64_t meal_id, std::string_view extension, std::string_view bytes) const;
	//ファイルがあれば、その絶対パス。ディレクトリの外を指す名前は、無いものとして扱う
	[[nodiscard]] std::optional<std::filesystem::path> find(const std::string& name) const;
	[[nodiscard]] std::optional<std::string> read(const std::string& name) const;
	//無ければ何もしない。消せなければ std::runtime_error
	void remove(const std::string& name) const;

private:
	std::filesystem::path directory_;
};

//写真の名前と種類から、保存する拡張子 (".jpg"・".png"・".heic"・".webp")。分からなければ ".jpg"
[[nodiscard]] std::string_view photo_extension(std::string_view file_name, std::string_view content_type);

//保存した名前から、配るときの種類
[[nodiscard]] std::string_view photo_content_type(std::string_view name);

}
