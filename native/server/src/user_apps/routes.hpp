// Domain: plugin-packages
#pragma once
//「ユーザーアプリ」の画面が使う口 (/api/plugins*)。Node 版は TS のプラグインを読み込んでいたが、C++ 版のアプリは本体に入っているものだけ
#include <functional>
#include <string>
#include <vector>

#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::user_apps {

struct AppEntry {
	std::string id;
	std::string name;
	std::string icon;
	std::string description;
	std::function<bool()> is_open;		//起動してから使われたか
};

[[nodiscard]] http::Routes routes(db::SharedDatabase& database, std::vector<AppEntry> apps);

}
