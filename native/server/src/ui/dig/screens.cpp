// Domain: web-frontend
#include "ui/dig/screens.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include <portus/json.hpp>
#include <portus/text.hpp>

#include "ui/address.hpp"
#include "ui/dictionary/entry_search.hpp"
#include "ui/dig/ask_view.hpp"
#include "ui/dig/cloud_view.hpp"
#include "ui/dig/dig_place.hpp"
#include "ui/dig/help.hpp"
#include "ui/dig/result_view.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

using dig_screen::DigPlace;
using dig_screen::kPath;

std::string session_api(const std::string& id) {
	return "/api/dig/" + path_part(id);
}

Json opened_session(const Visit& visit, const DigPlace& place) {
	return place.opened.empty() ? Json() : visit.find(session_api(place.opened)).value_or(Json());
}

Reply show_place(const Visit& visit, const DigPlace& place, const Html& popup = {}) {
	const Json session = opened_session(visit, place);
	const Json history = visit.get(address("/api/dig", { { "theme", place.theme } }));
	const Json& items = history.at("items");
	return visit.show({
		.tab = "dig",
		.body = html(R"(<div class="with-side">{}<div class="main">{}{}{}{}</div></div>)", dig_screen::theme_side(visit, place), dig_screen::ask_form(visit, place, session),
			dig_screen::history_part(visit, items, place), dig_screen::cloud_part(visit, place), dig_screen::result_part(visit, place, session, items)),
		.popup = popup, .styles = { "dig.css" }, .scripts = { "dig.js" }, .help = dig_screen::help(),
	});
}

Reply show(Visit& visit) {
	return show_place(visit, DigPlace::read(visit));
}

//調べ始めて、そのテーマの画面へ移る。parent_cloud と parent_word は、雲の語から掘ったときだけ
Reply begin(const Visit& visit, const std::string& query, const DigPlace& from) {
	Json body = Json::object({ { "query", query }, { "search_engine", from.engine.empty() ? "default" : from.engine } });
	if (!from.theme.empty()) body.set("theme", from.theme);
	const Json started = visit.send("POST", "/api/dig", body);
	DigPlace place = from.with_opened(plain(started.at("id")));
	place.theme = started.at("theme").as_string();
	return visit.go(place.address());
}

Reply start(Visit& visit) {
	const Form& form = visit.form();
	const std::string query = form.trimmed("query");
	if (query.empty()) throw std::invalid_argument("調べたいことを書いてください");
	DigPlace place;
	place.engine = form.text("engine");
	place.cloud = form.text("cloud");
	place.parent_cloud = form.text("parent");
	place.parent_word = form.text("via");
	if (!form.has("fresh")) place.theme = form.text("theme");
	return begin(visit, query, place);
}

Reply erase(Visit& visit) {
	const std::string id = visit.variable("id");
	visit.send("DELETE", session_api(id));
	const DigPlace place = DigPlace::read(visit);
	return visit.go((place.opened == id ? place.with_opened("") : place).address(), "削除しました");
}

Reply save_sources(Visit& visit) {
	Json urls = Json::array();
	for (const std::string& url : visit.form().all("urls")) urls.push_back(url);
	if (urls.items().empty()) throw std::invalid_argument("記事を選んでください");
	const Json saved = visit.send("POST", session_api(visit.variable("id")) + "/save", Json::object({ { "urls", std::move(urls) } }));
	const auto queued = std::ranges::count_if(saved.at("results").items(), [](const Json& result) { return result.at("status") == Json("queued"); });
	return visit.go(DigPlace::read(visit).address(), std::to_string(queued) + " 件をブックマークしました。要約ができるまで少し待ってください");
}

//ディグを、問いの言葉で辞書に残す。もうある語の説明は、聞いてから書き換える
Reply add_to_dictionary(Visit& visit) {
	const DigPlace place = DigPlace::read(visit);
	const std::string id = visit.variable("id");
	const Json session = visit.get(session_api(id));
	const std::string term(portus::ecma_trim(session.at("query").as_string()));
	const std::string& definition = session.at("result").at("summary").as_string();
	const std::string choice = visit.form().text("known");
	if (choice.empty()) {
		const std::string written = dictionary_screen::find_entry(visit, term).at("definition").as_string();
		if (!written.empty() && written != definition) {
			const std::string action = place.address("/" + id + "/dictionary");
			const Html body = html(R"(<p>「{}」は、もう辞書にあります。説明を、このディグのまとめで書き換えますか？</p><div class="actions">{}{}</div>)", term,
				action_button({ .action = action, .label = "書き換えてつなぐ", .style = "danger", .fields = { { "known", "replace" } }, .part = "popup" }),
				action_button({ .action = action, .label = "つなぐだけにする", .fields = { { "known", "keep" } }, .part = "popup" }));
			return show_place(visit, place, popup_box("辞書に追加", place.address(), body));
		}
	}
	if (choice == "keep") {
		const Json entry = dictionary_screen::find_entry(visit, term);
		visit.send("POST", "/api/dictionary/" + path_part(plain(entry.at("id"))) + "/links", Json::object({ { "source_kind", "dig" }, { "source_id", session.at("id") } }));
		return visit.go(place.address(), "「" + term + "」にディグをつなぎました");
	}
	const Json added = visit.send("POST", "/api/dictionary/upsert-from-source",
		Json::object({ { "term", term }, { "source_kind", "dig" }, { "source_id", session.at("id") }, { "definition", definition } }));
	return visit.go(place.address(), added.at("existed").as_bool() ? "「" + term + "」にディグをつなぎました" : "「" + term + "」を辞書に追加しました");
}

Reply make_cloud(Visit& visit) {
	const DigPlace place = DigPlace::read(visit);
	Json body = Json::object({ { "origin", "dig" }, { "digId", visit.get(session_api(visit.variable("id"))).at("id") } });
	if (!place.parent_cloud.empty()) {
		body.set("parentCloudId", visit.get("/api/wordcloud/" + path_part(place.parent_cloud)).at("id"));
		body.set("parentWord", place.parent_word);
	}
	const Json made = visit.send("POST", "/api/wordcloud", body);
	return visit.go(place.with_cloud(plain(made.at("id"))).address());
}

Reply merge_clouds(Visit& visit) {
	const DigPlace place = DigPlace::read(visit);
	const std::string api = "/api/wordcloud/" + path_part(place.cloud);
	Json ids = Json::array();
	ids.push_back(visit.get(api).at("id"));
	const Json siblings = visit.get(api + "/siblings");
	for (const Json& sibling : siblings.at("items").items()) ids.push_back(sibling.at("id"));
	if (ids.items().size() < 2) throw std::invalid_argument("まとめられる兄弟の雲がありません");
	const Json merged = visit.send("POST", "/api/wordcloud/merge", Json::object({ { "cloudIds", std::move(ids) } }));
	return visit.go(place.with_cloud(plain(merged.at("id"))).address(), "雲をまとめました");
}

//雲に無い語で掘る。雲と関係が薄いと AI が見たら、掘る前に聞く
Reply dig_own_word(Visit& visit) {
	const std::string word = visit.form().trimmed("word");
	if (word.empty()) throw std::invalid_argument("ワードを入れてください");
	DigPlace place = DigPlace::read(visit);
	const Json cloud = visit.get("/api/wordcloud/" + path_part(place.cloud));
	const std::string& summary = cloud.at("result").at("summary").as_string();
	const std::string& label = cloud.at("label").as_string();
	const std::string& context = !summary.empty() ? summary : label;
	const Json checked = visit.send("POST", "/api/wordcloud/validate-word", Json::object({ { "word", word }, { "context", context.empty() ? "general bookmarks" : context } }));
	if (checked.at("related").as_bool()) {
		place.parent_cloud = place.cloud;
		place.parent_word = word;
		return begin(visit, word, place);
	}
	const std::string& reason = checked.at("reason").as_string();
	const Html body = html(R"(<p>「{}」は、この雲との関係が薄いようです。</p><p class="muted">{}</p><div class="actions">{}</div>)", word, reason.empty() ? "理由は書かれていません" : reason,
		action_button({ .action = std::string(kPath) + "/start", .label = "それでも掘る", .style = "",
			.fields = { { "query", word }, { "theme", place.theme }, { "engine", place.engine }, { "cloud", place.cloud }, { "parent", place.cloud }, { "via", word } }, .part = dig_screen::kPlaceParts }));
	return show_place(visit, place, popup_box("関連のチェック", place.address(), body));
}

}

void add_dig_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/start", start);
	screens.act(path + "/cloud/merge", merge_clouds);
	screens.act(path + "/cloud/word", dig_own_word);
	screens.act(path + "/{id}/delete", erase);
	screens.act(path + "/{id}/save", save_sources);
	screens.act(path + "/{id}/dictionary", add_to_dictionary);
	screens.act(path + "/{id}/cloud", make_cloud);
}

}
