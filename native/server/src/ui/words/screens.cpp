// Domain: web-frontend
#include "ui/words/screens.hpp"

#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/dictionary/entry_search.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kHome = "/ui/dig";

//語を下書きに入れて開く、ディグの画面。番地で渡された所へ戻るのは、ディグの画面のときだけ
std::string draft_address(const Visit& visit, const std::string& word) {
	const std::string opened = visit.query("dig");
	const std::string draft = with_query(opened.starts_with(std::string(kHome) + "?") ? opened : kHome, "word", word);
	const std::string source = visit.query("source");
	return source.empty() ? draft : with_query(draft, "source", source);
}

Reply show_word(Visit& visit) {
	const std::string word = visit.query("word");
	const std::string cloud = visit.query("cloud");
	const Html link_button = cloud.empty() ? Html() : action_button({ .action = "/ui/words/link", .label = "📖 この雲とつないで登録", .fields = { { "word", word }, { "cloud", cloud } }, .part = "popup" });
	const Html body = html(R"(<div class="actions"><a class="button" href="{}">🔎 ディグる</a>{}{}{}</div>)",
		Link(draft_address(visit, word)),
		action_button({ .action = "/ui/words/dictionary", .label = "📖 辞書に登録", .fields = { { "word", word } }, .part = "popup" }), link_button,
		action_button({ .action = "/ui/words/hide", .label = "🗑 今後出さない", .style = "danger", .question = "「" + word + "」を今後表示しないように設定しますか？", .fields = { { "word", word } } }));
	return visit.show({ .tab = "dig", .title = word, .popup = popup_box(word, kHome, body) });
}

Reply add_to_dictionary(Visit& visit) {
	const std::string word = visit.form().trimmed("word");
	const Json added = visit.send("POST", "/api/dictionary", Json::object({ { "term", word } }));
	return visit.back(kHome, added.at("existed").as_bool() ? "「" + word + "」は、もう辞書にあります" : "📖「" + word + "」を辞書に登録しました");
}

//語を、出どころの雲とつないで登録する。もうある語は、書いてあるメモを消さないよう、つなぐだけにする
Reply link_to_cloud(Visit& visit) {
	const std::string word = visit.form().trimmed("word");
	const std::string id = visit.form().trimmed("cloud");
	const Json cloud = visit.get("/api/wordcloud/" + path_part(id));
	if (const Json known = dictionary_screen::find_entry(visit, word); !known.at("notes").as_string().empty()) {
		visit.send("POST", "/api/dictionary/" + path_part(plain(known.at("id"))) + "/links", Json::object({ { "source_kind", "cloud" }, { "source_id", cloud.at("id") } }));
		return visit.back(kHome, "「" + word + "」は、もう辞書にあります。この雲とつなぎました");
	}
	const std::string& label = cloud.at("label").as_string();
	const Json added = visit.send("POST", "/api/dictionary/upsert-from-source", Json::object({
		{ "term", word }, { "source_kind", "cloud" }, { "source_id", cloud.at("id") }, { "notes", label.empty() ? Json() : Json("via cloud: " + label) },
	}));
	return visit.back(kHome, added.at("existed").as_bool() ? "「" + word + "」は、もう辞書にあります。この雲とつなぎました" : "📖「" + word + "」を辞書に登録しました");
}

Reply hide_word(Visit& visit) {
	const std::string word = visit.form().trimmed("word");
	visit.send("POST", "/api/stopwords", Json::object({ { "word", word } }));
	return visit.back(kHome, "🗑「" + word + "」を以後の表示から除きました");
}

}

void add_word_screens(Screens& screens) {
	screens.show("/ui/words", show_word);
	screens.act("/ui/words/dictionary", add_to_dictionary);
	screens.act("/ui/words/link", link_to_cloud);
	screens.act("/ui/words/hide", hide_word);
}

}
