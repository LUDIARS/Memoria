// Domain: web-frontend
#include "ui/projects/screens.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/projects/repo_views.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;
using project_screen::kPath;

namespace {

constexpr const char* kApi = "/api/repos";

std::string api_of(const std::string& id) {
	return std::string(kApi) + "/" + path_part(id);
}

Reply show_place(const Visit& visit, const std::string& opened, const Html& commits) {
	const Json listed = visit.get(kApi);
	const std::vector<Json>& repos = listed.at("items").items();
	const auto found = std::ranges::find_if(repos, [&](const Json& repo) { return plain(repo.at("id")) == opened; });
	return visit.show({
		.tab = "database", .sub = "projects", .body = project_screen::list_view(listed),
		.detail = found == repos.end() ? Html() : project_screen::detail_view(*found, visit.get(api_of(opened) + "/items?limit=50").at("items"), commits),
		.styles = { "projects.css" },
	});
}

Reply show(Visit& visit) {
	const std::string opened = visit.query("open");
	return show_place(visit, opened, project_screen::commits_waiting(path_part(opened)));
}

Reply show_commits(Visit& visit) {
	const std::string id = visit.variable("id");
	return show_place(visit, id, project_screen::commits_view(visit.get(api_of(id) + "/commits?limit=10")));
}

Reply add(Visit& visit) {
	const std::string url = visit.form().trimmed("url");
	if (url.empty()) throw std::invalid_argument("リポの URL か owner/name を入力してください");
	visit.send("POST", kApi, Json::object({ { "url", url } }));
	return visit.go(kPath, "リポを追加しました");
}

Reply refresh_all(Visit& visit) {
	visit.send("POST", std::string(kApi) + "/refresh");
	return visit.back(kPath, "全部のリポを更新しました");
}

Reply refresh(Visit& visit) {
	visit.send("POST", api_of(visit.variable("id")) + "/refresh");
	return visit.back(kPath, "更新しました");
}

Reply erase(Visit& visit) {
	visit.send("DELETE", api_of(visit.variable("id")));
	return visit.go(kPath, "一覧から外しました");
}

}

void add_project_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.show(path + "/{id}/commits", show_commits);
	screens.act(path + "/add", add);
	screens.act(path + "/refresh", refresh_all);
	screens.act(path + "/{id}/refresh", refresh);
	screens.act(path + "/{id}/delete", erase);
}

}
