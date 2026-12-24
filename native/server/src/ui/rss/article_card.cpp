// Domain: web-frontend
#include "ui/rss/article_card.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "js/coerce.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"
#include "ui/rss/news_page.hpp"

namespace memoria::server::ui::rss_screen {

using portus::Json;

namespace {

constexpr double kHighScore = 0.7;
constexpr double kMiddleScore = 0.4;
constexpr double kPercent = 100;
constexpr std::size_t kMaxRelated = 3;

Html score_badge(const Json& article) {
	const Json& score = article.at("ai_score");
	if (!score.is_number()) return article.at("ai_status").as_string() == "pending" ? badge("採点待ち", "plain") : Html();
	const double value = score.as_number();
	return badge("★ " + fixed(std::floor(value * kPercent + 0.5), 0), value >= kHighScore ? "good" : value >= kMiddleScore ? "busy" : "plain");
}

Json parsed_object(const std::string& text) {
	try {
		return text.empty() ? Json() : Json::parse(text);
	} catch (const portus::JsonError&) {
		return {};		//壊れた列は、おまけを出さないだけにする
	}
}

//Google トレンドの、検索の数と関連の記事
Html trend_facts(const Json& article) {
	if (article.at("feed_kind").as_string() != "google_trends") return {};
	const Json facts = parsed_object(article.at("meta_json").as_string());
	const std::string traffic = facts.at("approx_traffic").is_null() ? "" : js::to_string(facts.at("approx_traffic"));
	const auto& news = facts.at("news").items();
	Html related;
	for (std::size_t i = 0; i < std::min(kMaxRelated, news.size()); ++i) {
		related += html(R"(<li>{} <span class="muted">{}</span></li>)", outside_link(news[i].at("url").as_string(), news[i].at("title").as_string()), news[i].at("source").as_string());
	}
	return html("{}{}", traffic.empty() ? Html() : html("<p>🔥 {} 検索</p>", traffic), related.empty() ? related : html(R"(<ul class="related">{}</ul>)", related));
}

Html line(std::string_view style, std::string_view mark, const Json& text) {
	return text.as_string().empty() ? Html() : html(R"(<p class="{}">{}{}</p>)", style, mark, text.as_string());
}

struct CardButton {
	std::string_view action;
	std::string_view label;
	std::string_view waiting;			//送っている間の文字
	std::string_view value = "1";
	std::string_view style = {};
	bool removes_card = false;			//押すと、この一覧から外れる
};

//どのボタンも、この札だけを差し替える。返ってきた画面に無ければ (続きのページの分など) 今のまま残す
Html card_button(const std::string& id, const CardPlace& place, const CardButton& button) {
	return html(R"(<form class="inline {}" method="post" action="/ui/rss/articles/{}/{}" data-part="article-{}{}">{}{}{}<button class="ghost small" data-while="{}">{}</button></form>)", button.style, id, button.action, id, button.removes_card ? "" : "?",
		hidden_field("view", place.view), hidden_field("offset", std::to_string(place.offset)), hidden_field("value", button.value), button.waiting, button.label);
}

Html card_buttons(const std::string& id, const CardPlace& place, bool is_starred, bool is_read) {
	const CardButton star = is_starred ? CardButton{ .action = "star", .label = "⭐ 外す", .waiting = "⭐ 外す", .value = "0", .removes_card = place.view == "starred" } : CardButton{ .action = "star", .label = "☆ スター", .waiting = "☆ スター" };
	const CardButton read = is_read ? CardButton{ .action = "read", .label = "既読を外す", .waiting = "既読を外す", .value = "0" } : CardButton{ .action = "read", .label = "既読にする", .waiting = "既読にする", .style = "mark-read" };
	return html(R"(<div class="actions">{}{}{}{}</div>)", card_button(id, place, star), card_button(id, place, read), card_button(id, place, { .action = "summarize", .label = "🧠 要約", .waiting = "要約中…" }),
		card_button(id, place, { .action = "score", .label = "★ 採点し直す", .waiting = "採点中…" }));
}

}

Html article_card(const Json& article, const CardPlace& place) {
	const std::string id = plain(article.at("id"));
	const bool is_read = !article.at("read_at").as_string().empty();
	const bool is_starred = article.at("starred").as_number() != 0;
	const std::string published = article.at("published_at").as_string().empty() ? "" : " · " + ago(article.at("published_at"), place.now_ms);
	const std::string& matched = article.at("ai_matched").as_string();
	return html(R"(<article id="article-{}" class="card news {}"><h3>{} {}</h3><p class="muted">{} {}{} {}</p>{}{}{}{}{}</article>)",
		id, is_read ? "read" : "", score_badge(article), outside_link(article.at("url").as_string(), article.at("title").as_string()),
		kind_label(article.at("feed_kind")), article.at("feed_title").as_string(), published, matched.empty() ? Html() : badge(matched),
		line("summary", "", article.at("summary")), line("ai-summary", "🧠 ", article.at("ai_summary")), line("muted", "💡 ", article.at("ai_reason")), trend_facts(article),
		card_buttons(id, place, is_starred, is_read));
}

}
