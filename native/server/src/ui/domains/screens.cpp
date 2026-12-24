// Domain: web-frontend
#include "ui/domains/screens.hpp"

#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/domains/domain_views.hpp"
#include "ui/format.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

using domain_screen::kPath;

Reply show(Visit& visit) {
	const Json found = visit.get(address("/api/domains", { { "q", visit.query("q") } }));
	return visit.show({
		.tab = "database", .sub = "domain", .body = domain_screen::list_view(visit, found), .detail = domain_screen::detail_view(visit, found, visit.query("open")), .styles = { "catalog.css" },
	});
}

std::string api_of(const Visit& visit) {
	return "/api/domains/" + path_part(visit.variable("domain"));
}

std::string opened_address(const Visit& visit) {
	return address(kPath, { { "open", visit.variable("domain") } });
}

Reply add(Visit& visit) {
	const Json added = visit.send("POST", "/api/domains/from-url", Json::object({ { "url", visit.form().trimmed("url") } }));
	return visit.back(kPath, (added.at("duplicate").as_bool() ? "もうあるので、分類し直します: " : "追加しました: ") + added.at("domain").as_string());
}

Reply classify_visited(Visit& visit) {
	const Json done = visit.send("POST", "/api/domains/recatalog-all", Json::object({ { "force", false } }));
	return visit.back(kPath, plain(done.at("queued")) + " 件を分類に回しました (アクセスのあった " + plain(done.at("unique_domains")) + " ドメインのうち、" + plain(done.at("skipped_existing")) + " 件はもう辞書にあります)");
}

Reply save(Visit& visit) {
	const Form& form = visit.form();
	Json changes = Json::object();
	for (const char* name : { "site_name", "description", "can_do", "kind", "notes" }) changes.set(name, form.text(name));
	visit.send("PATCH", api_of(visit), changes);
	return visit.back(opened_address(visit), "保存しました");
}

Reply set_private(Visit& visit) {
	const bool is_private = visit.form().text("private") == "1";
	visit.send("PATCH", api_of(visit), Json::object({ { "domain_private", is_private } }));
	return visit.back(opened_address(visit), is_private ? "日記では出さないようにしました" : "日記に出すようにしました");
}

Reply classify(Visit& visit) {
	visit.send("POST", api_of(visit) + "/regenerate");
	return visit.back(opened_address(visit), "分類をやり直します。自分で直した欄は、そのまま残ります");
}

Reply erase(Visit& visit) {
	visit.send("DELETE", api_of(visit));
	return visit.go(without_query(visit.opened_from(kPath), "open"), "削除しました");
}

}

void add_domain_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/add", add);
	screens.act(path + "/classify-visited", classify_visited);
	screens.act(path + "/{domain}/save", save);
	screens.act(path + "/{domain}/private", set_private);
	screens.act(path + "/{domain}/classify", classify);
	screens.act(path + "/{domain}/delete", erase);
}

}
