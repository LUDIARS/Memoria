#pragma once
//起動の設定。環境変数の名前と既定値は Node 版 (server/index.ts) と同じ
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace memoria::server {

using EnvLookup = std::function<std::optional<std::string>(const char*)>;

//process.platform
#ifdef _WIN32
inline constexpr const char* kPlatform = "win32";
#elif defined(__APPLE__)
inline constexpr const char* kPlatform = "darwin";
#else
inline constexpr const char* kPlatform = "linux";
#endif

struct ServerConfig {
	int port = 5180;						//MEMORIA_PORT
	std::filesystem::path server_dir;		//作業ディレクトリ (リポの server/)。画面のファイルと package.json をここから読む
	std::filesystem::path data_dir;			//MEMORIA_DATA。既定は <server_dir>/../data

	std::filesystem::path program_dir;		//実行ファイルのある所。新しい画面の CSS と JS (ui/assets/) をここから読む

	std::filesystem::path public_dir() const { return server_dir / "public"; }
};

//MEMORIA_PORT が番号として読めなければ std::invalid_argument (黙って既定に戻さない)
[[nodiscard]] ServerConfig load_server_config(const EnvLookup& env, const std::filesystem::path& working_dir);

}
