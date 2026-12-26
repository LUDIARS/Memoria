// Domain: service-runtime
#pragma once
//起動の設定。環境変数の名前と既定値は Node 版 (server/index.ts) と同じ。MEMORIA_LISTEN_ADDRESS だけは C++ 版で足した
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
	std::string listen_address;				//MEMORIA_LISTEN_ADDRESS。空 (無いとき) は、すべてのアドレス (http/listening.hpp)
	std::filesystem::path server_dir;		//作業ディレクトリ (リポの server/)。版の番号の package.json をここから読む
	std::filesystem::path data_dir;			//MEMORIA_DATA。既定は <server_dir>/../data

	std::filesystem::path program_dir;		//実行ファイルのある所。画面のファイル (ui/) をここから読む
};

//MEMORIA_PORT が番号として、MEMORIA_LISTEN_ADDRESS が IP アドレスとして読めなければ std::invalid_argument (黙って既定に戻さない)
[[nodiscard]] ServerConfig load_server_config(const EnvLookup& env, const std::filesystem::path& working_dir);

}
