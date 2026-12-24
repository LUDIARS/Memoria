// Domain: web-frontend
#include "ui/dictionary/screens.hpp"

#include <stdexcept>
#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/dictionary/entry_views.hpp"
#include "ui/format.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

using dictionary_screen::kPath;

Reply show(Visit& visit) {
	return visit.show({
		.tab = "database", .sub = "dict", .body = dictionary_screen::list_view(visit), .detail = dictionary_screen::detail_view(visit, visit.query("open")), .styles = { "catalog.css" },
	});
}

std::string api_of(const Visit& visit) {
	return "/api/dictionary/" + path_part(visit.variable("id"));
}

std::string opened_address(const std::string& id) {
	return address(kPath, { { "open", id } });
}

Reply add(Visit& visit) {
	const std::string term = visit.form().trimmed("term");
	if (term.empty()) throw std::invalid_argument("単語を書いてください");
	const Json added = visit.send("POST", "/api/dictionary", Json::object({ { "term", term } }));
	return visit.go(opened_address(plain(added.at("id"))), added.at("existed").as_bool() ? "「" + term + "」は、もう辞書にあります" : "「" + term + "」を追加しました");
}

Reply save(Visit& visit) {
	const Form& form = visit.form();
	const std::string term = form.trimmed("term");
	if (term.empty()) throw std::invalid_argument("単語は必須です");
	visit.send("PATCH", api_of(visit), Json::object({ { "term", term }, { "definition", form.text("definition") }, { "notes", form.text("notes") } }));
	return visit.back(opened_address(visit.variable("id")), "保存しました");
}

Reply erase(Visit& visit) {
	visit.send("DELETE", api_of(visit));
	return visit.go(without_query(visit.opened_from(kPath), "open"), "削除しました");
}

Reply unlink(Visit& visit) {
	visit.send("DELETE", api_of(visit) + address("/links", { { "source_kind", visit.form().text("kind") }, { "source_id", visit.form().text("source") } }));
	return visit.back(opened_address(visit.variable("id")), "つながりを外しました");
}

Reply show_word_again(Visit& visit) {
	const std::string word = visit.form().text("word");
	visit.send("DELETE", "/api/stopwords/" + path_part(path_part(word)));		//API は、番地の語をもう一度戻して読む
	return visit.back(kPath, "「" + word + "」を、また出すようにしました");
}

}

void add_dictionary_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/add", add);
	screens.act(path + "/unhide", show_word_again);
	screens.act(path + "/{id}/save", save);
	screens.act(path + "/{id}/unlink", unlink);
	screens.act(path + "/{id}/delete", erase);
}

}
