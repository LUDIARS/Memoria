// Domain: error-log
#pragma once
//失敗した HTTP の記録。本文・クエリ・秘密は残さず、件数にも上限を持つ (server/error-log/store.ts)
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "db/shared_database.hpp"

namespace memoria::server::error_log {

struct Entry {
	std::int64_t id = 0;
	std::string occurred_at;
	std::string method;
	std::string path;
	std::int64_t status = 0;
};

class Store {
public:
	explicit Store(db::SharedDatabase& database) : database_(database) {}

	void record(std::string_view method, std::string_view path, int status, const std::string& occurred_at);
	//新しい順に 200 件まで
	[[nodiscard]] std::vector<Entry> list();

private:
	db::SharedDatabase& database_;
};

//クエリを落とし、長すぎる分を切り、40 文字以上続く英数字 (トークンらしいもの) を ":id" にする
[[nodiscard]] std::string safe_path(std::string_view path);

}
