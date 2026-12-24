// Domain: web-frontend
#include "ui/ai/tag_filter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <random>
#include <string_view>
#include <vector>

#include "js/lower_case.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;

namespace {

constexpr std::size_t kMaxPopular = 20;
constexpr std::size_t kMaxPicked = 6;
constexpr std::size_t kMaxFound = 12;
constexpr double kPopularShare = 0.1;		//記事のこの割合より多く付いていれば、よく使うタグ

//分類と、色のクラス。並びは画面に出す順
constexpr std::array kCategories = std::to_array<Choice>({
	{ "言語", "language" }, { "プロジェクト", "project" }, { "内容タイプ", "form" }, { "技術領域", "field" }, { "その他", "other" },
});

std::size_t category_order(std::string_view category) {
	const auto found = std::ranges::find(kCategories, category, &Choice::value);
	return static_cast<std::size_t>(std::distance(kCategories.begin(), found == kCategories.end() ? std::prev(kCategories.end()) : found));
}

std::string_view color_of(std::string_view category) {
	return kCategories[category_order(category)].label;
}

std::string key_of(const Json& tag) {
	return tag.at("category").as_string() + ":" + tag.at("value").as_string();
}

Html count_link(const ArticlePlace& place, const Json& tag, std::string_view mark) {
	const std::string key = key_of(tag);
	const bool is_chosen = place.has_tag(key);
	const std::string& category = tag.at("category").as_string();
	return html(R"(<a class="tag {} {}" href="{}" data-part="screen" title="{}: {} 件">{}{} <span class="count">{}</span></a>)", color_of(category), is_chosen ? "active" : "",
		Link((is_chosen ? place.without_tag(key) : place.with_tag(key)).address()), category, plain(tag.at("count")), mark, tag.at("value").as_string(), plain(tag.at("count")));
}

Html chosen_tags(const ArticlePlace& place) {
	Html chips;
	for (const std::string& tag : place.tags) {
		const std::size_t colon = tag.find(':');
		const std::string category = colon == std::string::npos ? "" : tag.substr(0, colon);
		chips += html(R"(<a class="tag active {}" href="{}" data-part="screen" title="{} を外す">{} ✕</a>)", color_of(category), Link(place.without_tag(tag).address()), tag, colon == std::string::npos ? tag : tag.substr(colon + 1));
	}
	return chips.empty() ? chips : html(R"(<div class="tags"><span class="muted">選択中</span>{}</div>)", chips);
}

//日付が変わるまでは同じものを選ぶ (絞り込むたびに並びが変わると、押しにくい)
std::vector<Json> picked_of_the_day(const std::vector<Json>& tags) {
	const std::string day = today();
	std::seed_seq seed(day.begin(), day.end());
	std::mt19937 random(seed);
	std::vector<Json> picked;
	std::ranges::sample(tags, std::back_inserter(picked), static_cast<std::ptrdiff_t>(kMaxPicked), random);
	return picked;
}

//tags は多い順に並んでいる
Html offered_tags(const ArticlePlace& place, const Json& counted) {
	const double enough = counted.at("total").as_number() * kPopularShare;
	std::vector<Json> rest;
	Html chips;
	std::size_t popular = 0;
	for (const Json& tag : counted.at("tags").items()) {
		const bool is_popular = popular < kMaxPopular && tag.at("count").as_number() >= enough;
		if (is_popular) {
			chips += count_link(place, tag, "★ ");
			++popular;
		} else {
			rest.push_back(tag);
		}
	}
	for (const Json& tag : picked_of_the_day(rest)) chips += count_link(place, tag, "🎲 ");
	return chips.empty() ? chips : html(R"(<div class="tags"><span class="muted">よく使う / 今日のおすすめ</span>{}</div>)", chips);
}

Html found_tags(const ArticlePlace& place, const Json& tags) {
	if (place.tag_search.empty()) return {};
	const std::string wanted = js::to_lower_case(place.tag_search);
	Html chips;
	std::size_t found = 0;
	for (const Json& tag : tags.items()) {
		if (found == kMaxFound) break;
		if (place.has_tag(key_of(tag)) || !js::to_lower_case(key_of(tag)).contains(wanted)) continue;
		chips += count_link(place, tag, "");
		++found;
	}
	return chips.empty() ? html(R"(<p class="muted">該当するタグはありません</p>)") : html(R"(<div class="tags">{}</div>)", chips);
}

Html kept_filters(const ArticlePlace& place, bool keeps_dates) {
	Html fields;
	if (keeps_dates && !place.from.empty()) fields += hidden_field("from", place.from);
	if (keeps_dates && !place.to.empty()) fields += hidden_field("to", place.to);
	for (const std::string& tag : place.tags) fields += hidden_field("tag", tag);
	return fields;
}

}

Html tag_links(const Json& tags) {
	std::vector<Json> sorted = tags.items();
	std::ranges::stable_sort(sorted, {}, [](const Json& tag) { return category_order(tag.at("category").as_string()); });
	Html links;
	for (const Json& tag : sorted) {
		const std::string& category = tag.at("category").as_string();
		links += html(R"(<a class="tag {}" href="{}" data-part="screen detail" title="{}">{}</a>)", color_of(category), Link(ArticlePlace{}.with_tag(key_of(tag)).address()), category, tag.at("value").as_string());
	}
	return links.empty() ? links : html(R"(<div class="tags">{}</div>)", links);
}

Html article_filter(const ArticlePlace& place, const Json& counted) {
	const Html clear = place.is_filtered() ? html(R"(<a class="button ghost" href="{}" data-part="screen">クリア</a>)", Link(std::string(kArticlePath))) : Html();
	return html(R"(<section class="panel article-filter"><div class="toolbar">
<form class="toolbar" method="get" action="{}" data-auto data-part="screen">{}<label>対象日 <input type="date" name="from" value="{}"></label><label>〜 <input type="date" name="to" value="{}"></label></form>{}
<form method="get" action="{}" data-auto data-part="found-tags">{}<input type="search" name="find" value="{}" placeholder="タグを探す" aria-label="タグを探す" autocomplete="off"></form></div>
{}<div id="found-tags">{}</div>{}</section>)",
		Link(std::string(kArticlePath)), kept_filters(place, false), place.from, place.to, clear, Link(std::string(kArticlePath)), kept_filters(place, true), place.tag_search,
		chosen_tags(place), found_tags(place, counted.at("tags")), offered_tags(place, counted));
}

}
