// Domain: web-frontend
#include "ui/bookmarks/screens.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <portus/json.hpp>

#include "bookmarks/transfer_routes.hpp"
#include "http/reply.hpp"
#include "ui/address.hpp"
#include "ui/bookmarks/detail_view.hpp"
#include "ui/bookmarks/help.hpp"
#include "ui/bookmarks/list_place.hpp"
#include "ui/bookmarks/list_view.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr int kFirstFailure = 400;

using bookmark_screen::kPath;
using bookmark_screen::ListPlace;

Reply show_place(const Visit& visit, const ListPlace& place, const Html& note = {}) {
	return visit.show({
		.tab = "database", .sub = "bookmarks", .body = bookmark_screen::list_view(visit, place), .detail = bookmark_screen::detail_view(visit, place, note),
		.styles = { "bookmarks.css" }, .help = bookmark_screen::help(),
	});
}

Reply show(Visit& visit) {
	return show_place(visit, ListPlace::read(visit));
}

ListPlace opened_place(const Visit& visit) {
	ListPlace place;
	place.opened = visit.variable("id");
	return place;
}

std::string api_of(const Visit& visit) {
	return "/api/bookmarks/" + path_part(visit.variable("id"));
}

Reply add(Visit& visit) {
	const Json saved = visit.send("POST", "/api/bookmarks/from-url", Json::object({ { "url", visit.form().trimmed("url") } }));
	return visit.back(kPath, saved.at("duplicate").as_bool() ? "もう登録してあります" : "追加しました。要約ができるまで少し待ってください");
}

Reply save(Visit& visit) {
	const Form& form = visit.form();
	visit.send("PATCH", api_of(visit), Json::object({ { "memo", form.text("memo") }, { "categories", comma_list(form.text("categories")) } }));
	return visit.back(opened_place(visit).address(), "保存しました");
}

Reply resummarize(Visit& visit) {
	visit.send("POST", api_of(visit) + "/resummarize");
	return visit.back(opened_place(visit).address());
}

Reply erase(Visit& visit) {
	visit.send("DELETE", api_of(visit));
	return visit.go(without_query(visit.opened_from(kPath), "open"), "削除しました");
}

Reply make_cloud(Visit& visit) {
	const Json made = visit.send("POST", api_of(visit) + "/wordcloud");
	return visit.go(with_query(visit.opened_from(opened_place(visit).address()), "cloud", plain(made.at("id"))));
}

//登録先へのリンクを中に出すので、移らずに答える
Reply send_to_tabula(Visit& visit) {
	const Json sent = visit.send("POST", api_of(visit) + "/reparse", Json::object());
	return show_place(visit, opened_place(visit), html(R"(<p>{}</p>)", outside_link(sent.at("url").as_string(), "登録済み — Tabulaで開く ↗")));
}

Reply export_file(Visit& visit) {
	Json body = Json::object();
	if (const std::vector<std::string> ids = visit.form().all("ids"); !ids.empty()) {
		Json wanted = Json::array();
		for (const std::string& id : ids) wanted.push_back(id);
		body.set("ids", std::move(wanted));
	}
	Reply file = visit.call("POST", "/api/export", body);
	if (file.status >= kFirstFailure) (void)accepted_json(file);		//断られたら、理由の画面にする
	http::set_header(file, "content-disposition", "attachment; filename=\"memoria-export-" + today() + ".json\"");
	return file;
}

Reply import_file(Visit& visit) {
	const std::optional<std::string> text = visit.form().file("file");
	if (!text) throw std::invalid_argument("ファイルを選んでください");
	Json file;
	try {
		file = Json::parse(*text);
	} catch (const portus::JsonError&) {
		throw std::invalid_argument("JSON が壊れています");
	}
	//並びだけのファイルも受ける
	const Json bookmarks = file.is_array() ? std::move(file) : file.at("bookmarks");
	if (!bookmarks.is_array()) throw std::invalid_argument("bookmarks 配列が見つかりません");
	const Json done = visit.send("POST", "/api/import", Json::object({ { "bookmarks", bookmarks } }));
	return visit.go(kPath, "取り込み完了: " + plain(done.at("imported")) + " 件 / スキップ " + plain(done.at("skipped")) + " 件");
}

}

void add_bookmark_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/add", add);
	screens.act(path + "/export", export_file);
	screens.act(path + "/import", import_file, bookmarks::kMaxImportBytes);
	screens.act(path + "/{id}/save", save);
	screens.act(path + "/{id}/resummarize", resummarize);
	screens.act(path + "/{id}/cloud", make_cloud);
	screens.act(path + "/{id}/tabula", send_to_tabula);
	screens.act(path + "/{id}/delete", erase);
}

}
