#include "ui/words/screens.hpp"

#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kHome = "/ui/dig";

Reply show_word(Visit& visit) {
	const std::string word = visit.query("word");
	const Html body = html(R"(<div class="actions"><a class="button" href="{}">🔎 ディグる</a>{}{}</div>)",
		Link(address(kHome, { { "word", word }, { "source", visit.query("source") } })),
		action_button({ .action = "/ui/words/dictionary", .label = "📖 辞書に登録", .fields = { { "word", word } }, .part = "popup" }),
		action_button({ .action = "/ui/words/hide", .label = "🗑 今後出さない", .style = "danger", .question = "「" + word + "」を今後表示しないように設定しますか？", .fields = { { "word", word } } }));
	return visit.show({ .tab = "dig", .title = word, .popup = popup_box(word, kHome, body) });
}

Reply add_to_dictionary(Visit& visit) {
	const std::string word = visit.form().trimmed("word");
	const Json added = visit.send("POST", "/api/dictionary", Json::object({ { "term", word } }));
	return visit.back(kHome, added.at("existed").as_bool() ? "「" + word + "」は、もう辞書にあります" : "📖「" + word + "」を辞書に登録しました");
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
	screens.act("/ui/words/hide", hide_word);
}

}
