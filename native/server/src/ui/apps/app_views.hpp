// Domain: web-frontend
#pragma once
//使ったアプリの辞書の、一覧と編集のフォーム
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::app_screen {

inline constexpr const char* kPath = "/ui/database/apps";

struct AppPlace {
	std::string search;
	std::string opened;		//詳細を開いているアプリのプロセス名

	[[nodiscard]] std::string address() const;
};

[[nodiscard]] Html list_view(const portus::Json& apps, const AppPlace& place);
//開いているものが無ければ空
[[nodiscard]] Html detail_view(const portus::Json& apps, const AppPlace& place);

}
