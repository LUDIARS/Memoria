// Domain: plugin-framework
#pragma once
//起こす本体 (memoria-server) と、その作業フォルダを探す
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace memoria::desktop {

using EnvLookup = std::function<std::optional<std::string>(const char*)>;

struct ServerLayout {
	std::filesystem::path program;
	std::filesystem::path working_dir;		//リポの server/ にあたる所。.env.secrets と ../data はここから見る
};

struct ServerSearch {
	std::optional<ServerLayout> found;
	std::string missing;			//見つからなかったときの、記録と画面に出す文
};

//desktop_program は自分の実行ファイル。
//  本体: MEMORIA_SERVER_BIN → 隣の memoria-server → ビルドのフォルダの server/
//  作業フォルダ: MEMORIA_SERVER_DIR → 隣の server/ → (リポの中で作ったとき) リポの server/
[[nodiscard]] ServerSearch find_server(const EnvLookup& env, const std::filesystem::path& desktop_program);

//本体へ、いまの環境に足して渡す変数。番号と、Claude の CLI が使う Git Bash の場所
[[nodiscard]] std::vector<std::pair<std::string, std::string>> server_environment(const EnvLookup& env, int port, const std::vector<std::filesystem::path>& git_bash_candidates);
[[nodiscard]] std::vector<std::filesystem::path> usual_git_bash_places(const EnvLookup& env);

}
