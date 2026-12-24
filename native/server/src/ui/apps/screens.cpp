// Domain: web-frontend
#include "ui/apps/screens.hpp"

#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/apps/app_views.hpp"

namespace memoria::server::ui {

using app_screen::AppPlace;
using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kApi = "/api/activity/applications";

Reply show(Visit& visit) {
	const AppPlace place{ .search = visit.query("q"), .opened = visit.query("open") };
	const Json apps = visit.get(kApi).at("items");
	return visit.show({ .tab = "database", .sub = "apps", .body = app_screen::list_view(apps, place), .detail = app_screen::detail_view(apps, place), .styles = { "apps.css" } });
}

//プロセス名には / や . も入るので、画面の番地ではなくフォームの欄で受ける
std::string process_of(Visit& visit) {
	return visit.form().text("process_name");
}

//API は、経路の名前をもう一度戻してから使う (Node 版と同じ)。% の入った名前が壊れないよう、2 回直して渡す
std::string api_of(const std::string& process) {
	return std::string(kApi) + "/" + path_part(path_part(process));
}

Reply save(Visit& visit) {
	const Form& form = visit.form();
	visit.send("PATCH", api_of(process_of(visit)), Json::object({
		{ "name", form.trimmed("name") }, { "kind", form.text("kind") }, { "description", form.trimmed("description") },
	}));
	return visit.back(AppPlace{ .search = "", .opened = process_of(visit) }.address(), "アプリを保存しました");
}

//分類は、AI の返事が来るまで待つ
Reply classify(Visit& visit) {
	visit.send("POST", api_of(process_of(visit)) + "/classify-now");
	return visit.back(AppPlace{ .search = "", .opened = process_of(visit) }.address(), "分類し直しました");
}

}

void add_app_screens(Screens& screens) {
	const std::string path = app_screen::kPath;
	screens.show(path, show);
	screens.act(path + "/save", save);
	screens.act(path + "/classify", classify);
}

}
