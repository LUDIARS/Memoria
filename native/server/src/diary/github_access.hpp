// Domain: memo-and-diary
#pragma once
//日記のコミットの取り方: 画面で保存した鍵と名前 (diary_settings)、無ければ環境変数。数えるリポは作業一覧のもの
#include <optional>
#include <string>
#include <vector>

#include "config.hpp"
#include "db/schema/schema.hpp"

namespace memoria::server::diary {

struct GithubAccess {
	std::string token;		//無ければ空
	std::string user;
	std::vector<std::string> repos;
};

[[nodiscard]] GithubAccess github_access(db::Database& db, const EnvLookup& env);

//入れたものだけを書き換える。空文字列は消す
void save_github_access(db::Database& db, const std::optional<std::string>& token, const std::optional<std::string>& user);

}
