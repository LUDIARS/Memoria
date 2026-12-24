// Domain: web-frontend
#include "ui/shopping/screens.hpp"

#include <array>
#include <stdexcept>
#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/refusal_words.hpp"
#include "ui/shopping/offer_view.hpp"
#include "ui/shopping/shop_settings_view.hpp"
#include "ui/source_settings/source_config.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;
using source_settings::IssueWord;

namespace {

using shopping_screen::kPath;
using shopping_screen::kSettingsPath;

constexpr std::array kIssueWords = std::to_array<IssueWord>({
	{ "refreshHour", "集める時刻は 0〜23 の整数で入力してください" }, { "sources", "店は 30 件までです" }, { "name", "店の名前を 80 文字までで入力してください" }, { "pageUrl", "チラシ・セールの URL が正しくありません" },
	{ "searchUrlTemplate", "検索の URL は http(s) で、商品の所を {query} にしてください" }, { "flatShippingYen", "決まった送料を 0〜1000000 の整数で入力してください" },
});
constexpr source_settings::ConfigApi kConfigApi{ "/api/shopping/config", kIssueWords };
constexpr RefusalWord kBusy{ "shopping crawl already running", "いま店を見に行っています。終わるまで待ってください" };

//一覧が読めなくても、検索と集め直しはできるようにする
Html deals_view(const Visit& visit) {
	try {
		return shopping_screen::today_deals(visit.get("/api/shopping/deals").at("digest"));
	} catch (const Refused& refused) {
		return html(R"(<p class="failure">お買い得の一覧を読めません。「今すぐ更新」で集め直してください: {}</p>)", refused.what());
	}
}

Reply show_with(const Visit& visit, const std::string& query, const Html& result) {
	return visit.show({
		.tab = "shopping",
		.body = html(R"(<section class="panel" id="shopping-search"><h2>商品の名前から、いちばん安い店を探す</h2><form method="post" action="{}" data-part="shopping-search">
<div class="toolbar"><input class="grow" type="search" name="query" value="{}" maxlength="120" placeholder="例: 無洗米 5kg" aria-label="商品の名前" required><button data-while="各店を見に行っています…">送料込みで比べる</button></div></form>{}</section>
<section class="panel" id="shopping-deals"><div class="toolbar"><h2>今日のお買い得ニュース</h2><span class="grow"></span><form class="inline" method="post" action="{}" data-part="shopping-deals"><button class="ghost" data-while="集めています…">↻ 今すぐ更新</button></form><a class="button ghost" href="{}">⚙ 見に行く店</a></div>
<p class="muted">登録したチラシと、Amazon・楽天などのセールを見に行きます。</p>{}</section>)",
			Link(std::string(kPath) + "/search"), query, result, Link(std::string(kPath) + "/refresh"), Link(std::string(kSettingsPath)), deals_view(visit)),
		.styles = { "shopping.css" },
	});
}

Reply show(Visit& visit) {
	return show_with(visit, "", Html());
}

//結果はどこにも残らないので、移らずに答える
Reply search(Visit& visit) {
	const std::string query = visit.form().trimmed("query");
	if (query.empty()) throw std::invalid_argument("商品の名前を入力してください");
	return show_with(visit, query, shopping_screen::search_result(send_in_words(visit, "POST", "/api/shopping/search", Json::object({ { "query", query } }), { kBusy })));
}

Reply refresh(Visit& visit) {
	send_in_words(visit, "POST", "/api/shopping/deals/refresh", {}, { kBusy });
	return visit.go(kPath, "集め直しました");
}

Reply show_settings(Visit& visit) {
	const Json config = visit.get(kConfigApi.address);
	const std::string id = visit.query("source");
	const Json blank = Json::object({ { "kind", "flyer" }, { "shippingMode", "in_store" }, { "enabled", true } });
	const Json opened = id.empty() ? Json() : source_settings::opened_source(config, id, blank);
	return visit.show({ .tab = "shopping", .body = shopping_screen::shop_settings(config), .detail = opened.is_null() ? Html() : shopping_screen::shop_editor(opened, id), .styles = { "shopping.css" } });
}

Reply save_settings(Visit& visit) {
	Json config = visit.get(kConfigApi.address);
	config.set("enabled", visit.form().has("enabled"));
	config.set("refreshHour", visit.form().number_or_null("hour"));
	source_settings::save_config(visit, kConfigApi, config);
	return visit.go(kSettingsPath, "保存しました");
}

Reply save_shop(Visit& visit) {
	const Form& form = visit.form();
	const std::string id = source_settings::id_to_save(visit.variable("id"));
	const Json shop = Json::object({
		{ "id", id }, { "name", form.trimmed("name") }, { "kind", form.text("kind") }, { "pageUrl", form.trimmed("page") }, { "searchUrlTemplate", form.text_or_null("search") },
		{ "shippingMode", form.text("shipping") }, { "flatShippingYen", form.number_or_null("flat") }, { "enabled", form.has("enabled") },
	});
	source_settings::save_config(visit, kConfigApi, source_settings::with_source(visit.get(kConfigApi.address), shop));
	return visit.go(address(kSettingsPath, { { "source", id } }), "保存しました");
}

Reply erase_shop(Visit& visit) {
	source_settings::save_config(visit, kConfigApi, source_settings::without_source(visit.get(kConfigApi.address), visit.variable("id")));
	return visit.go(kSettingsPath, "外しました");
}

}

void add_shopping_screens(Screens& screens) {
	const std::string path = kPath;
	const std::string settings = kSettingsPath;
	screens.show(path, show);
	screens.act(path + "/search", search);
	screens.act(path + "/refresh", refresh);
	screens.show(settings, show_settings);
	screens.act(settings, save_settings);
	screens.act(settings + "/sources/{id}/save", save_shop);
	screens.act(settings + "/sources/{id}/delete", erase_shop);
}

}
